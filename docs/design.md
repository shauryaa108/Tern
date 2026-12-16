# Tern design notes

## Request flow

```
accept loop (main thread, poll 200 ms so it can notice shutdown)
   |  Socket moved into a shared_ptr
   v
ThreadPool::try_submit  --full-->  503 + Retry-After, close
   |
   v
worker: handle_connection(Socket)
   loop:
     wait for bytes (poll slices of <=500 ms, deadline-based)
     Parser::feed  -> Incomplete | Complete | Error
     Complete: Router::dispatch -> Response -> send (head + body or file stream)
     keep-alive? -> next request on the same socket : close
```

## Ownership

- `Socket` is move-only and closes its fd in the destructor. The accept loop creates it,
  moves it into a `shared_ptr` captured by the pool task (needed because `std::function`
  must be copyable in C++17). If the pool rejects the task, the accept loop still owns it
  and uses it to send the 503, then it closes automatically.
- Handlers never touch sockets: `Response` is data. File responses carry an open
  `std::ifstream` that the server streams.

## Parser (`http/parser.cpp`)

- Never reads from a socket. Input is bytes, output is a status, so it is unit-tested with strings.
- Limits: 8 KB for request line + headers (431), 100 header fields (431),
  `max_body` bytes (413).
- Strict: exactly three request-line tokens, upper-case method, `HTTP/1.0|1.1` only (505),
  target must start with `/`, no control chars/NUL, no obs-fold, token-only header names,
  `Host` required on 1.1, conflicting/duplicate `Content-Length` rejected, `Transfer-Encoding`
  refused with 501 (avoids request-smuggling ambiguity), body methods need `Content-Length` (411).
- Percent-decoding happens once, in the parser. Invalid escapes and `%00` are 400.
- Pipelining: leftover bytes stay buffered; `take()` returns the request and the next
  `feed({})` examines what remains.
- After any parse error the response carries `Connection: close` and the socket is closed,
  because the stream position can no longer be trusted.

## Static files (`static_files.cpp`)

1. Reject `\` in the decoded path (400) and any `..` component (403).
2. `fs::canonical(root / path)` resolves symlinks; the result must still have the canonical
   root as a path-component prefix (otherwise 403). This blocks symlink escapes.
3. Directories resolve to `index.html` (re-checked against the root).
4. `ETag` = size + mtime; `If-None-Match` wins over `If-Modified-Since`; matches return 304.

## Timeouts

| Phase | Limit | Result |
|---|---|---|
| Waiting for the first byte of a keep-alive request | `--idle-timeout` | silent close |
| Receiving one full request (header + body) | `--request-timeout`, measured from the first byte (so slowloris trickling does not reset it) | 408 |
| Sending | `SO_SNDTIMEO` | connection dropped |

## Concurrency

- Workers share only: the immutable `Router`/`StaticFiles`, `Stats` (atomics), the logger
  (one mutex), and the pool queue (mutex + condition variable).
- The queue is bounded, so overload becomes 503s, not unbounded memory/threads.
- Shutdown: signal handler sets an atomic flag; the accept loop exits; the pool drains queued
  connections (they answer once with `Connection: close`); idle keep-alive connections close
  within ~0.5 s; workers are joined.

## Known limitations / ideas

- One blocking thread per active connection: keep-alive clients can occupy all workers
  (idle ones are reaped by `--idle-timeout`). An `epoll` event loop would remove this limit.
- File responses are opened when the response is built; a file removed between open and send
  just keeps streaming from the open handle, and a truncated file closes the connection.
- No TLS, HTTP/2, `Range`, chunked decoding, compression, or auth.

# Benchmarks

Record every run with its full conditions. Numbers without conditions are not comparable.

## Environment (fill in)

| Item | Value |
|---|---|
| CPU / cores | |
| RAM | |
| OS / kernel | |
| Compiler + flags | e.g. g++ 13, `-O2` (CMake Release) |
| Server flags | e.g. `--threads 8 --queue 128` |
| Load tool + version | `hey` / `ab` / `wrk` |
| Client on same machine? | |

## Commands

```bash
./build/tern --root ./www --log-level error &

hey -n 20000 -c 1    http://127.0.0.1:8080/index.html
hey -n 20000 -c 10   http://127.0.0.1:8080/index.html
hey -n 50000 -c 50   http://127.0.0.1:8080/index.html
hey -n 50000 -c 200  http://127.0.0.1:8080/index.html
hey -n 2000  -c 10   http://127.0.0.1:8080/<large-file>
hey -n 20000 -c 50 -m POST -d "$(head -c 10240 /dev/zero | tr '\0' x)" http://127.0.0.1:8080/echo

hey -disable-keepalive -n 20000 -c 50 http://127.0.0.1:8080/index.html   # no keep-alive
```

## Results (fill in)

| Scenario | Concurrency | Req/s | p50 | p99 | Errors |
|---|---|---|---|---|---|
| Static `index.html` | 1 | | | | |
| Static `index.html` | 10 | | | | |
| Static `index.html` | 50 | | | | |
| Static `index.html` | 200 | | | | |
| Large file | 10 | | | | |
| POST `/echo` 10 KB | 50 | | | | |
| Static, keep-alive off | 50 | | | | |

Tip: check `GET /stats` after a run; `rejected_overload` > 0 means the queue filled and
clients got 503s (raise `--queue` / `--threads`, or lower concurrency).

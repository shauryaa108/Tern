#!/usr/bin/env bash
# End-to-end tests: starts the real server and checks behaviour with curl / nc.
# Usage: tests/integration.sh [path/to/tern]      (default: build/tern)
set -u
BIN="${1:-build/tern}"
PORT="${TERN_TEST_PORT:-18080}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)/www"
BASE="http://127.0.0.1:$PORT"
TMP="$(mktemp -d)"
PASS=0; FAIL=0

"$BIN" --port "$PORT" --root "$ROOT" --threads 4 --queue 64 --idle-timeout 2 \
       --request-timeout 3 --max-body 1048576 --log-level warn >"$TMP/server.log" 2>&1 &
SERVER_PID=$!
cleanup() { kill "$SERVER_PID" 2>/dev/null; wait "$SERVER_PID" 2>/dev/null; rm -rf "$TMP"; }
trap cleanup EXIT

for _ in $(seq 1 50); do curl -s -o /dev/null "$BASE/health" && break; sleep 0.1; done

check() { # name expected actual
  if [ "$2" == "$3" ]; then PASS=$((PASS+1)); echo "  ok   $1"
  else FAIL=$((FAIL+1)); echo "  FAIL $1 (expected '$2', got '$3')"; fi
}
status() { curl -s -o /dev/null -w '%{http_code}' "$@"; }
raw() { printf "$1" | timeout 5 nc -q1 127.0.0.1 "$PORT" 2>/dev/null; }   # raw bytes over TCP

check "GET /health"                    200 "$(status "$BASE/health")"
check "GET /hello body"   "Hello from the HTTP server!" "$(curl -s "$BASE/hello")"
check "POST /echo roundtrip" "ping-123" "$(curl -s -X POST --data-binary 'ping-123' "$BASE/echo")"
check "POST /hello"       "POST received: abc" "$(curl -s -X POST -d 'abc' "$BASE/hello")"
check "GET /"                          200 "$(status "$BASE/")"
check "index content-type" "text/html; charset=utf-8" "$(curl -sI "$BASE/" | tr -d '\r' | awk -F': ' 'tolower($1)=="content-type"{print $2}')"
check "static css type"    "text/css; charset=utf-8"  "$(curl -sI "$BASE/style.css" | tr -d '\r' | awk -F': ' 'tolower($1)=="content-type"{print $2}')"
check "missing file 404"               404 "$(status "$BASE/nope.html")"
HEADRAW="$(raw 'HEAD /index.html HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n')"
check "HEAD status 200"  "HTTP/1.1 200 OK" "$(echo "$HEADRAW" | head -1 | tr -d '\r')"
check "HEAD has Content-Length" 1 "$(echo "$HEADRAW" | grep -ci '^content-length: [1-9]')"
check "HEAD sends no body" 0 "$(echo "$HEADRAW" | grep -ci '<html\|<!doctype')"
check "DELETE /health -> 405"          405 "$(status -X DELETE "$BASE/health")"
check "Allow header" "GET, HEAD" "$(curl -si -X DELETE "$BASE/health" | tr -d '\r' | awk -F': ' 'tolower($1)=="allow"{print $2}')"
check "PUT static -> 405"              405 "$(status -X PUT -d x "$BASE/index.html")"

# --- path traversal ---
check "traversal ../"                  403 "$(status --path-as-is "$BASE/../../etc/passwd")"
check "traversal %2e%2e"               403 "$(status --path-as-is "$BASE/%2e%2e/%2e%2e/etc/passwd")"
check "traversal encoded slash"        403 "$(status --path-as-is "$BASE/..%2f..%2fetc/passwd")"
check "traversal backslash"            400 "$(status --path-as-is "$BASE/..%5csecret")"
check "NUL byte in path"               400 "$(status --path-as-is "$BASE/a%00b")"
check "bad percent escape"             400 "$(status --path-as-is "$BASE/%zz")"

# --- conditional requests ---
ETAG="$(curl -sI "$BASE/style.css" | tr -d '\r' | awk -F': ' 'tolower($1)=="etag"{print $2}')"
check "ETag present"                     1 "$([ -n "$ETAG" ] && echo 1 || echo 0)"
check "If-None-Match -> 304"           304 "$(status -H "If-None-Match: $ETAG" "$BASE/style.css")"

# --- malformed / hostile input ---
check "garbage request -> 400"   "HTTP/1.1 400 Bad Request" "$(raw 'NOT A REQUEST\r\n\r\n' | head -1 | tr -d '\r')"
check "missing Host -> 400"      "HTTP/1.1 400 Bad Request" "$(raw 'GET / HTTP/1.1\r\n\r\n' | head -1 | tr -d '\r')"
check "HTTP/2 -> 505"            "HTTP/1.1 505 HTTP Version Not Supported" "$(raw 'GET / HTTP/2.0\r\nHost: x\r\n\r\n' | head -1 | tr -d '\r')"
check "POST no length -> 411"    "HTTP/1.1 411 Length Required" "$(raw 'POST /echo HTTP/1.1\r\nHost: x\r\n\r\n' | head -1 | tr -d '\r')"
check "chunked -> 501"           "HTTP/1.1 501 Not Implemented" "$(raw 'POST /echo HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n' | head -1 | tr -d '\r')"
check "body over limit -> 413"   "HTTP/1.1 413 Payload Too Large" "$(raw 'POST /echo HTTP/1.1\r\nHost: x\r\nContent-Length: 99999999\r\n\r\n' | head -1 | tr -d '\r')"
big_header_status() {
  local big line=""
  big="$(head -c 20000 /dev/zero | tr '\0' 'a')"
  exec 3<>"/dev/tcp/127.0.0.1/$PORT" || return 1
  ( printf 'GET / HTTP/1.1\r\nHost: x\r\nX: %s\r\n\r\n' "$big" >&3 ) 2>/dev/null &
  read -r -t 5 line <&3
  exec 3<&- 3>&-
  wait 2>/dev/null
  echo "$line" | tr -d '\r'
}
check "huge header -> 431" "HTTP/1.1 431 Request Header Fields Too Large" "$(big_header_status)"
check "upload over limit (curl)" 413 "$(head -c 2000000 /dev/zero | status -X POST --data-binary @- "$BASE/echo")"
head -c 900000 /dev/urandom > "$TMP/blob.bin"
curl -s -X POST --data-binary @"$TMP/blob.bin" "$BASE/echo" -o "$TMP/blob.out"
check "900 KB echo is byte-exact"        0 "$(cmp -s "$TMP/blob.bin" "$TMP/blob.out"; echo $?)"
check "Expect: 100-continue upload"  "ping" "$(curl -s -H 'Expect: 100-continue' -X POST --data-binary ping "$BASE/echo")"

# --- keep-alive & pipelining ---
REUSE="$(curl -sv "$BASE/health" "$BASE/health" -o /dev/null -o /dev/null 2>&1 | grep -ci 're-using existing\|Reusing existing')"
check "keep-alive reuses connection"     1 "$([ "$REUSE" -ge 1 ] && echo 1 || echo 0)"
PIPE="$(raw 'GET /health HTTP/1.1\r\nHost: x\r\n\r\nGET /hello HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n' | grep -c '^HTTP/1.1 200')"
check "pipelined requests answered in order" 2 "$PIPE"
check "Connection: close honoured" "Connection: close" "$(curl -si -H 'Connection: close' "$BASE/health" | tr -d '\r' | grep -i '^connection:')"

# --- timeouts ---
# Send half a request and never finish it: the server must answer 408 on its own.
exec 3<>"/dev/tcp/127.0.0.1/$PORT"
printf 'GET / HTTP/1.1\r\nHost: x\r\n' >&3
START=$(date +%s)
read -r -t 8 SLOW <&3
ELAPSED=$(( $(date +%s) - START ))
exec 3<&- 3>&-
check "slow request -> 408"      "HTTP/1.1 408 Request Timeout" "$(echo "$SLOW" | tr -d '\r')"
check "408 arrives within 5 s"           1 "$([ "$ELAPSED" -le 5 ] && echo 1 || echo 0)"

# --- concurrency & stats ---
PIDS=""; for i in $(seq 1 40); do curl -s -o /dev/null "$BASE/index.html" & PIDS="$PIDS $!"; done; wait $PIDS
check "still healthy after 40 parallel"  200 "$(status "$BASE/health")"
check "/stats is JSON"  1 "$(curl -s "$BASE/stats" | grep -c '"total_requests"')"

# --- graceful shutdown ---
kill -TERM "$SERVER_PID"; wait "$SERVER_PID" 2>/dev/null; RC=$?
check "clean exit on SIGTERM"            0 "$RC"
trap - EXIT; rm -rf "$TMP"

echo; echo "integration: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]

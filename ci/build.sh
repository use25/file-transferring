#!/bin/bash
set -eu -o pipefail

#cd "$(dirname "$0")/.."
BUILD_DIR=generated/build-ci

rm -rf "$BUILD_DIR"
cmake -B "$BUILD_DIR" -DCMAKE_CXX_FLAGS="${EXTRA_FLAGS:-}"
cmake --build "$BUILD_DIR" -j"$(nproc)"

python scripts/gen_test_files.py

"$BUILD_DIR/tcp_server" > "$BUILD_DIR/server.log" 2>&1 &
SERVER_PID=$!
trap 'kill "$SERVER_PID" 2>/dev/null || true' EXIT

# wait for the port instead of guessing with sleep
for _ in $(seq 50); do
  (exec 3<>/dev/tcp/127.0.0.1/PORT) 2>/dev/null && break
  sleep 0.1
done

# Check whether server is still running
kill -0 "$SERVER_PID"

python scripts/tcp_client_tests.py

kill "$SERVER_PID"
wait "$SERVER_PID" || true
if grep -E "AddressSanitizer|ThreadSanitizer|runtime error" "$BUILD_DIR/server.log"; then
  echo "sanitizer reported an error"; exit 1
fi
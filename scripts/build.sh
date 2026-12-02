#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j "${JOBS:-4}"

echo
echo "AETHRYN built: $(pwd)/build/aethryn"
echo "Try: ./build/aethryn run examples/hello_world.ae"

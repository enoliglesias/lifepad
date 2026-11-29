#!/usr/bin/env sh
# Configures (first run only), builds, tests and launches the simulator on Linux and macOS.
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"

if [ ! -f build/build.ninja ]; then
    cmake -S sim -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
fi
cmake --build build
ctest --test-dir build --output-on-failure
./build/bin/lifepad_sim

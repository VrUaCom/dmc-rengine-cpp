#!/bin/sh
# Builds the clothes for the browser: asg/native/cloth.wasm. Needs zig (pip install ziglang==0.17.1).
#   ZIG=path/to/zig asg/native/build-cloth.sh
set -eu
cd "$(dirname "$0")/../.."
"${ZIG:-zig}" c++ -target wasm32-wasi -mexec-model=reactor -std=c++23 -O3 -msimd128 -ffast-math -fno-finite-math-only -fno-exceptions -include asg/native/nothrow.hpp -Iinclude asg/native/cloth.cpp src/garment.cpp -s -o asg/native/cloth.wasm

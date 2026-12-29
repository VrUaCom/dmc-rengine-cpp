#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
BIN=${LLVM_BIN:-$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin}
"$BIN/clang++" --target=wasm32 -std=c++20 -ffreestanding -ffp-contract=off -fno-exceptions -fno-rtti -O3 -nostdlib -Iinclude src/fascia.cpp asg/native/wasm.cpp -Wl,--no-entry,--export-memory,--export=offsets,--export=spacing,--export=triangles,--export=report,--export=solve -o asg/native/core.wasm

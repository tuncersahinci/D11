#!/bin/bash
# Checks the sound of the Android and iOS apps without a phone: bash mobile/test.sh      Uses clang++, or the Zig that tools/get_compiler.sh fetches.
set -e; cd "$(dirname "$0")"; mkdir -p build; Z="../toolchain/zig/ziglang/zig.exe"; if [ -x $Z ]; then C="$Z c++"; else C="clang++ -fsanitize=address,undefined"; export ASAN_OPTIONS=detect_leaks=0; fi
for t in midi rig; do $C -std=c++20 -O1 -Wno-c23-extensions -include cstring -I../src test/$t.cpp -o build/$t.exe; ./build/$t.exe; done

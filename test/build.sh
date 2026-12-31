#!/bin/bash
# Builds the two test programs next to the plugin.
set -e; cd "$(dirname "$0")/.."; mkdir -p build; Z="toolchain/zig/ziglang/zig.exe c++ -target x86_64-windows-gnu -std=c++20 -DNDEBUG -DRELEASE=1 -Ivst3 -Wno-deprecated-enum-float-conversion"
$Z -O2 test/render.cpp -o build/render.exe & a=$!
$Z -O1 test/host.cpp -o build/host.exe -lgdi32 -luser32 -lole32 & b=$!
wait $a; wait $b

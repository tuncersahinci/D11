#!/bin/bash
# Builds everything for Windows, Mac and Linux, on Windows: bash build.sh      Needs Python. Results in build/.
set -e; cd "$(dirname "$0")"; Z="toolchain/zig/ziglang/zig.exe"; C="$Z c++ -std=c++20 -O2 -DNDEBUG -DRELEASE=1 -DUNICODE -Ivst3 -Wno-c23-extensions -Wno-pragma-pack -Wno-four-char-constants -fvisibility=hidden"; W=build/work; mkdir -p $W/{l,a,x}; J=()
run() { "$@" & J+=($!); }; both() { for p in "${J[@]}"; do wait $p; done; J=(); }
WIN="$C -target x86_64-windows-gnu"; MAC="$C -s -target aarch64-macos.11.0"; INTEL="$C -s -target x86_64-macos.11.0"
run $WIN -c src/plugin.cpp -o $W/plugin.o; run $WIN -c src/windows.cpp -o $W/windows.o; run $WIN -DDD11_PROGRAM -c src/windows.cpp -o $W/windows_p.o; run $WIN -c src/main.cpp -o $W/main.o; run $Z rc res/icon.rc $W/icon.res; both
run $C -target x86_64-linux-gnu.2.28 -fPIC -shared -s src/plugin.cpp src/linux.cpp -o $W/l/DD11.so -ldl; run $WIN -shared -s $W/plugin.o $W/windows.o -o $W/DD11.dll -lole32 -lshell32 -lgdi32 -luser32; run $WIN -s -mwindows $W/main.o $W/windows_p.o $W/icon.res -o $W/DD11.exe -lole32 -lshell32 -lgdi32 -luser32 -lwinmm; both
run $MAC -shared src/plugin.cpp src/mac.cpp -o $W/a/DD11; run $INTEL -shared src/plugin.cpp src/mac.cpp -o $W/x/DD11; run $MAC -DDD11_PROGRAM src/main.cpp src/mac.cpp -o $W/a/program; run $INTEL -DDD11_PROGRAM src/main.cpp src/mac.cpp -o $W/x/program; both
python tools/pack.py

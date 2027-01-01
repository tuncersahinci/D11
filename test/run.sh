#!/bin/bash
# Every check, silent and without a window (Windows only; needs Python with NumPy and Pillow): bash test/run.sh
cd "$(dirname "$0")/.."; mkdir -p build/shots build/sounds; : > "build/sounds/my sounds.txt"; : > "build/sounds/my keys.txt"; export D11_SOUNDS="$(cygpath -w "$PWD/build/sounds")"
./build/render.exe build/r.f32; timeout 60 ./build/host.exe build/D11.vst3/Contents/x86_64-win/D11.vst3 build/host.f32 build/shots
timeout 30 "./build/D11.exe" --test && echo "ok   the program" || echo "BAD  the program"
python -I test/check.py

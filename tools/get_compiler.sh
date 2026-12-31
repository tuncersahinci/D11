#!/bin/bash
# Fetches the portable Zig compiler (about 100 MB) into toolchain/, which git ignores. Needs Python with pip.
set -e; cd "$(dirname "$0")/.."; mkdir -p toolchain/dl toolchain/zig
python -m pip download ziglang==0.17.1 --no-deps --only-binary=:all: --platform win_amd64 -d toolchain/dl
python -m zipfile -e toolchain/dl/ziglang-0.17.1-*.whl toolchain/zig

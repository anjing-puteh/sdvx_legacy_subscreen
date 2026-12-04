#!/bin/sh
# Cross-compile from Linux with mingw-w64 (posix threads).
set -e
cd "$(dirname "$0")"
mkdir -p dist
x86_64-w64-mingw32-g++-posix -std=c++17 -O2 -shared -municode -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN \
  -Wall -Wno-unknown-pragmas \
  src/main.cpp src/game.cpp src/search.cpp src/spiceapi.cpp src/ui.cpp src/log.cpp src/jackets.cpp \
  -o dist/sdvx_legacy_subscreen.dll \
  -static -static-libgcc -static-libstdc++ \
  -luser32 -lgdi32 -lws2_32 -lnormaliz -lgdiplus -lole32 -s
cp sdvx_legacy_subscreen.ini dist/
echo built dist/sdvx_legacy_subscreen.dll

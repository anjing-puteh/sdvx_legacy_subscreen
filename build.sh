#!/bin/sh
# Cross-compile from Linux with mingw-w64 (posix threads). Builds both DLLs:
#   dist/vivid_wave/       64-bit, for SOUND VOLTEX VIVID WAVE (KFC-2020122200), spice64.exe
#   dist/heavenly_haven/   32-bit, for SOUND VOLTEX HEAVENLY HAVEN (KFC-2019020600), spice.exe
set -e
cd "$(dirname "$0")"
SRC="src/main.cpp src/game.cpp src/search.cpp src/spiceapi.cpp src/ui.cpp src/log.cpp src/jackets.cpp src/ifs.cpp"
FLAGS="-std=c++17 -O2 -shared -municode -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN -Wall -Wno-unknown-pragmas"
LIBS="-static -static-libgcc -static-libstdc++ -luser32 -lgdi32 -lws2_32 -lnormaliz -lgdiplus -lole32 -s"
mkdir -p dist/vivid_wave dist/heavenly_haven
x86_64-w64-mingw32-g++-posix $FLAGS $SRC -o dist/vivid_wave/sdvx_legacy_subscreen.dll $LIBS
i686-w64-mingw32-g++-posix $FLAGS $SRC -o dist/heavenly_haven/sdvx_legacy_subscreen.dll $LIBS -Wl,--kill-at
cp sdvx_legacy_subscreen.ini dist/vivid_wave/
cp sdvx_legacy_subscreen.ini dist/heavenly_haven/
echo built dist/vivid_wave/sdvx_legacy_subscreen.dll and dist/heavenly_haven/sdvx_legacy_subscreen.dll

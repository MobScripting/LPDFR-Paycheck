#!/usr/bin/env bash
# Builds Paycheck.dll (for mods\lpdfr\plugins) with MinGW-w64 GCC (MSYS2: pacman -S mingw-w64-x86_64-gcc), against the ViceHook SDK in
# sdk/vicehook. With Visual Studio: build.bat.
set -euo pipefail
cd "$(dirname "$0")"
if [ -d /c/msys64/mingw64/bin ]; then export PATH=/c/msys64/mingw64/bin:$PATH; fi
VH=sdk/vicehook
mkdir -p build
dlltool -d "$VH/ViceHook.def" -l build/libViceHook.a -D ViceHook.dll
g++ -std=c++17 -O2 -Wall -Wno-class-memaccess -shared -static -static-libgcc -static-libstdc++ -I"$VH/inc" src/paycheck.cpp \
  -Lbuild -lViceHook -o build/Paycheck.dll
echo "Built build/Paycheck.dll"

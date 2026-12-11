#!/bin/sh
set -e
cd "$(dirname "$0")"
BUILD="${TMPDIR:-/tmp}/xrd_txt2dat_build"
mkdir -p "$BUILD"
LIBS="-lcomctl32 -lcomdlg32 -lshell32 -lole32 -luuid -lgdi32 -luser32 -lkernel32"

build_x64() {
    x86_64-w64-mingw32-windres app.rc -O coff -o "$BUILD/app-x64.res"
    x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -municode -mwindows -static \
        -finput-charset=UTF-8 \
        main.c "$BUILD/app-x64.res" -o ../XRD_txt2dat-x64.exe $LIBS
    x86_64-w64-mingw32-strip ../XRD_txt2dat-x64.exe
    ls -l ../XRD_txt2dat-x64.exe
}

build_arm64() {
    zig rc /fo "$BUILD/app-arm64.res" app.rc
    zig cc -target aarch64-windows-gnu -O2 -Wall -Wextra -municode \
        -Wl,--subsystem,windows -static -s \
        main.c "$BUILD/app-arm64.res" -o ../XRD_txt2dat-arm64.exe $LIBS
    rm -f ../XRD_txt2dat-arm64.pdb
    ls -l ../XRD_txt2dat-arm64.exe
}

case "${1:-all}" in
    x64) build_x64 ;;
    arm64) build_arm64 ;;
    all) build_x64; build_arm64 ;;
    *) echo "usage: build.sh [x64|arm64|all]" >&2; exit 2 ;;
esac

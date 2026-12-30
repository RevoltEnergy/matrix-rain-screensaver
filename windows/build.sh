#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
prefix=${MINGW_PREFIX-x86_64-w64-mingw32-}
"${prefix}windres" windows/MatrixRain.rc -O coff -o build/windows-resource.o
"${prefix}gcc" -std=c11 -O2 -Wall -Wextra -Werror -municode -mwindows -static-libgcc \
    windows/main.c common/rain.c build/windows-resource.o -o "build/Matrix Rain.scr" \
    -lgdi32 -lshell32 -luser32 -ladvapi32 -lcomctl32 -lcomdlg32

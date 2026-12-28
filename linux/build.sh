#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror $(pkg-config --cflags x11 xft) \
    linux/main.c common/rain.c -o build/matrix-rain \
    $(pkg-config --libs x11 xft) -lm

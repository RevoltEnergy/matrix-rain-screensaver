#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
bundle="build/Matrix Rain.saver"
mkdir -p "$bundle/Contents/MacOS" "$bundle/Contents/Resources"
cp macos/Info.plist "$bundle/Contents/Info.plist"
cp macos/thumbnail.png macos/thumbnail@2x.png "$bundle/Contents/Resources/"
xcrun clang -arch arm64 -arch x86_64 -bundle -fobjc-arc -O2 -Wall -Wextra -Werror \
    -mmacosx-version-min=13.0 -framework ScreenSaver -framework AppKit -framework CoreText \
    macos/MatrixRainView.m -o "$bundle/Contents/MacOS/MatrixRain"
codesign --force --sign - "$bundle"

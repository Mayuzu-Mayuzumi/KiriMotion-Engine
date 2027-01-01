#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
set -euo pipefail
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
c++ -std=c++17 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all LegacyDX.cpp dx_test.cpp -o "$tmp/test"
"$tmp/test"
sdk="$(xcrun --sdk iphoneos --show-sdk-path)"
args=(-std=c++17 -isysroot "$sdk" -target arm64-apple-ios18.0 -O2)
c++ "${args[@]}" -c LegacyDX.cpp -o "$tmp/math.o"
c++ "${args[@]}" -fobjc-arc -c Controller.mm -o "$tmp/controller.o"
c++ "${args[@]}" -fobjc-arc -c Audio.mm -o "$tmp/audio.o"
mkdir -p dx-dist/include
cp LegacyDX.h dx-dist/include/
echo 'module Kiri2DX { header "LegacyDX.h" export * }' > dx-dist/include/module.modulemap
xcrun libtool -static -o dx-dist/libKiri2DX.a "$tmp"/*.o
c++ "${args[@]}" -DK2_IOS dx_test.cpp dx-dist/libKiri2DX.a -framework AVFoundation -framework GameController -framework Foundation -o "$tmp/check"
xcrun vtool -show-build "$tmp/check" | grep -E 'platform[[:space:]]+IOS$'

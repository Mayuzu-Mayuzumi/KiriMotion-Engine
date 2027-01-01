#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
set -euo pipefail
cd "$(dirname "$0")"
rev=9b54995e19a8c8d6c17ef82a59b8174da995cbd6
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
if [[ -n "${K2_LOCAL_CORE:-}" ]]; then
 cp "$K2_LOCAL_CORE"/{tvpgl.c,tvpgl.h,tvpps.inc,WaveSegmentQueue.cpp,WaveSegmentQueue.h,tjsTypes.h} "$tmp/"
else
 git init -q "$tmp/up"
 git -C "$tmp/up" fetch -q --no-tags --depth 1 --filter=blob:none https://github.com/Mayuzu-Mayuzumi/kirikiri2.git "$rev"
 test "$(git -C "$tmp/up" rev-parse FETCH_HEAD)" = "$rev"
 git -C "$tmp/up" checkout FETCH_HEAD -- license.txt gpl-2e-plain.txt kirikiri2/src/core/{visual/tvpgl.c,visual/tvpgl.h,visual/tvpps.inc,tjs2/tjsTypes.h,sound/WaveSegmentQueue.cpp,sound/WaveSegmentQueue.h} kag3/template/startup.tjs kag3/template/system
 cp "$tmp/up/kirikiri2/src/core"/{visual/tvpgl.c,visual/tvpgl.h,visual/tvpps.inc,tjs2/tjsTypes.h,sound/WaveSegmentQueue.cpp,sound/WaveSegmentQueue.h} "$tmp/"
fi
python3 - "$tmp" <<'PY'
from pathlib import Path
import sys
p=Path(sys.argv[1])/'tvpgl.h'
s=p.read_bytes()
assert s.count(b'#ifdef _WIN32')==1
p.write_bytes(s.replace(b'#ifdef _WIN32', b'#if defined(_WIN32) || defined(K2_PORTABLE)'))
PY
printf '#include <string>\n#include "tjsTypes.h"\nusing ttstr=std::u16string;\n' > "$tmp/tjsCommHead.h"
build() {
 local obj="$1"; shift
 mkdir -p "$tmp/$obj"
 local opts=(-I"$tmp" -DK2_PORTABLE -D__cdecl= -include stddef.h -O2 -fwrapv -fno-strict-aliasing)
 cc "$@" "${opts[@]}" -std=c11 -c "$tmp/tvpgl.c" -o "$tmp/$obj/graphics.o"
 c++ "$@" "${opts[@]}" -std=c++17 -c "$tmp/WaveSegmentQueue.cpp" -o "$tmp/$obj/wave.o"
 c++ "$@" "${opts[@]}" -std=c++17 -c Kiri2.cpp -o "$tmp/$obj/core.o"
}
build host
c++ -std=c++17 test.cpp "$tmp"/host/*.o -o "$tmp/test"
"$tmp/test"
[[ -z "${K2_LOCAL_CORE:-}" ]] || exit 0
sdk="$(xcrun --sdk iphoneos --show-sdk-path)"
flags=(-isysroot "$sdk" -target arm64-apple-ios18.0)
build device "${flags[@]}"
dst="$PWD/dist"
mkdir -p "$dst/include" "$dst/licenses"
cp Kiri2.h "$dst/include/"
echo 'module Kiri2 { header "Kiri2.h" export * }' > "$dst/include/module.modulemap"
xcrun libtool -static -o "$dst/libKiri2.a" "$tmp"/device/*.o
xcrun lipo "$dst/libKiri2.a" -verify_arch arm64
xcrun --sdk iphoneos clang++ "${flags[@]}" -std=c++17 test.cpp "$dst/libKiri2.a" -o "$tmp/consumer"
xcrun vtool -show-build "$tmp/consumer" | grep -E 'platform[[:space:]]+IOS$'
printf 'import Kiri2\nfunc test() { let q = k2_create(); k2_destroy(q) }\n' > "$tmp/check.swift"
xcrun --sdk iphoneos swiftc -typecheck -sdk "$sdk" -target arm64-apple-ios18.0 -I "$dst/include" "$tmp/check.swift"
cp "$tmp/up/"{license.txt,gpl-2e-plain.txt} "$dst/licenses/"
echo "$rev" > "$dst/kirikiri2.rev"
# Separate reference scripts. Never install these over a project's files.
python3 - "$tmp/up/kag3/template" "$dst/KAG3-Scripts" <<'PY'
from pathlib import Path
import codecs,sys
src,dst=map(Path,sys.argv[1:])
files=[src/'startup.tjs',*sorted((src/'system').glob('*.tjs'))]
assert len(files)>15
for f in files:
 raw=f.read_bytes()
 enc='utf-16' if raw.startswith((codecs.BOM_UTF16_LE,codecs.BOM_UTF16_BE)) else 'utf-8-sig' if raw.startswith(codecs.BOM_UTF8) else 'cp932'
 text=raw.decode(enc)
 assert chr(0) not in text
 target=dst/f.relative_to(src)
 target.parent.mkdir(parents=True,exist_ok=True)
 target.write_bytes(codecs.BOM_UTF16_LE+text.encode('utf-16-le'))
 assert target.read_bytes().decode('utf-16')==text
assert (dst/'system/Initialize.tjs').exists()
print('KAG3 scripts',len(files))
PY
(cd "$dst"; shasum -a 256 libKiri2.a include/* KAG3-Scripts/*.tjs KAG3-Scripts/system/*.tjs > SHA256SUMS)

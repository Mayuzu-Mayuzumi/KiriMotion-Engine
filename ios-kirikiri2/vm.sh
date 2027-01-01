#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
set -euo pipefail
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
rev=9b54995e19a8c8d6c17ef82a59b8174da995cbd6
mkdir "$tmp/vm"
if [[ -n "${K2_VM_LOCAL:-}" ]]; then
 cp "$K2_VM_LOCAL"/*.{cpp,h,cc} "$tmp/vm/"
 cp "$K2_VM_LOCAL/KAGStart.h" "$tmp/"
else
 git init -q "$tmp/up"
 git -C "$tmp/up" fetch -q --no-tags --depth 1 --filter=blob:none https://github.com/Mayuzu-Mayuzumi/kirikiri2.git "$rev"
 git -C "$tmp/up" checkout FETCH_HEAD -- license.txt gpl-2e-plain.txt kirikiri2/src/core/tjs2 kag3/template/startup.tjs
 cp "$tmp/up/kirikiri2/src/core/tjs2/"*.{cpp,h,cc} "$tmp/vm/"
 python3 - "$tmp" <<'PY'
from pathlib import Path
import sys,json,codecs
p=Path(sys.argv[1])
b=(p/'up/kag3/template/startup.tjs').read_bytes()
enc='utf-16' if b.startswith((codecs.BOM_UTF16_LE,codecs.BOM_UTF16_BE)) else 'utf-8-sig' if b.startswith(codecs.BOM_UTF8) else 'cp932'
(p/'KAGStart.h').write_text('static const wchar_t startup[]=L'+json.dumps(b.decode(enc))+';\n')
PY
fi
python3 prepare_vm.py "$tmp/vm"
export VM="$tmp/vm" HEADER="$PWD/VMHeaders.h"
build(){
 export OBJ="$tmp/$1"
 mkdir "$OBJ"
 shift
 printf '%s\0' "$VM"/tjs*.cpp | xargs -0 -P 3 -n 1 bash -c '
   src="${!#}"
   [[ "$src" == */tjsRegExp.cpp ]] && exit 0
   set -- "${@:1:$#-1}"
   c++ -std=c++17 -DTJS_NO_REGEXP -Wno-register -fno-strict-aliasing -fwrapv -fvisibility=hidden -include "$HEADER" "$@" -c "$src" -o "$OBJ/$(basename "$src").o"
 ' vm "$@"
 c++ -std=c++17 -DTJS_NO_REGEXP -include "$HEADER" -I"$VM" -I"$tmp" "$@" vm_test.cpp "$OBJ"/*.o -o "$OBJ/test"
}
build host
"$OBJ/test"
[[ -z "${K2_VM_LOCAL:-}" ]] || exit 0
build ios -target arm64-apple-ios18.0 -isysroot "$(xcrun --sdk iphoneos --show-sdk-path)" -O1
xcrun vtool -show-build "$OBJ/test" | grep -E 'platform[[:space:]]+IOS$'
mkdir -p vm-dist/include
xcrun libtool -static -o vm-dist/libKiri2TJS.a "$OBJ"/*.o
xcrun lipo vm-dist/libKiri2TJS.a -verify_arch arm64
cp "$VM"/*.h VMHeaders.h vm-dist/include/
cp "$tmp/up/"{license.txt,gpl-2e-plain.txt} vm-dist/
echo "$rev" > vm-dist/revision

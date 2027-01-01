#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
base="$PWD"
out="$RUNNER_TEMP/out"
export VCPKG_ROOT="$RUNNER_TEMP/registry" GIT_TERMINAL_PROMPT=0
export VCPKG_DEFAULT_BINARY_CACHE="$HOME/.ios-core/packages" CCACHE_DIR="$HOME/.ios-core/ccache"
mkdir -p "$VCPKG_DEFAULT_BINARY_CACHE" "$CCACHE_DIR"
# Use the runner cache if available. Installing it from source also pulls
# the host LLVM/Rust toolchains, which are not used to compile the iOS SDK.
if command -v ccache >/dev/null; then
    export CMAKE_C_COMPILER_LAUNCHER=ccache CMAKE_CXX_COMPILER_LAUNCHER=ccache
fi
get() {
    git init -q "$1"
    git -C "$1" fetch --no-tags --depth 1 -q "https://github.com/$2.git" "$3"
    git -C "$1" checkout -q --detach FETCH_HEAD
    test "$(git -C "$1" rev-parse HEAD)" = "$3"
}
case "${1:-all}" in
    configure|build) cd "$RUNNER_TEMP/core" ;;
    prepare|all) ;;
    *) exit 2 ;;
esac
if [[ "${1:-all}" == prepare || "${1:-all}" == all ]]; then
get "$RUNNER_TEMP/core" Mayuzu-Mayuzumi/aether ef14f1e437a22257b502a754a112d3751506615e
cd "$RUNNER_TEMP/core"
test "$(git rev-parse HEAD:packages/AetherKrkr)" = 720ab7729c357bf2b160c99e5d1895c033089660
test "$(git rev-parse HEAD:packages/AetherUnzip)" = 01feda8db1c4b69c11cf8916ceb267ff2ec8dfd6
get packages/AetherKrkr AetherKiri/AetherKrkr 720ab7729c357bf2b160c99e5d1895c033089660
get packages/AetherUnzip AetherKiri/AetherUnzip 01feda8db1c4b69c11cf8916ceb267ff2ec8dfd6
python3 - <<'PY'
from pathlib import Path
import json
p=Path("vcpkg.json")
m=json.loads(p.read_text())
skip=set("godot-cpp llama-cpp ggml entis-loquaty-source entis-sdl3-source ymfm tinygltf sdl3 sdl3-ttf sdl3-mixer sdl2-ttf sdl2-mixer sdl2-image libsndfile libffi avcpp".split())
for k in ("dependencies","overrides"):
 m[k]=[x for x in m[k] if (x if isinstance(x,str) else x['name']) not in skip]
p.write_text(json.dumps(m,indent=2))
p=Path("packages/AetherKrkr/plugins/CMakeLists.txt")
s=p.read_text()
for line in ("add_subdirectory(Crypt/hxv4)", "        hxv4_decoder"):
 assert s.count(line)==1
 s=s.replace(line,"")
p.write_text(s)
# The standard-only target must register only modules in its link set.
p=p.with_name("pluginAnchors.cpp")
s=p.read_text()
anchor="TVPRegisterHxv4ProviderPluginAnchor"
for line in (f'extern "C" void {anchor}();',
             "    // Anchor for Hxv4 decoder to ensure it's statically linked",
             f"    {anchor}();"):
 if s.count(line+"\n") != 1: raise RuntimeError("Unexpected static plugin registry")
 s=s.replace(line+"\n","")
if anchor in s: raise RuntimeError("Unresolved optional plugin reference")
p.write_text(s)
PY
# Confirm the complete API headers are usable by a standalone iOS client.
mkdir -p "$RUNNER_TEMP/abi"
cp abi/include/engine_{api,options}.h "$RUNNER_TEMP/abi/"
( cd "$RUNNER_TEMP/abi"
  printf '#include "engine_api.h"\n#include "engine_options.h"\nstatic_assert(ENGINE_API_VERSION == 0x01060000u);\n' |
      xcrun --sdk iphoneos clang++ -target arm64-apple-ios18.0 -x c++ -std=c++17 -fsyntax-only -
)
git clone -q --no-checkout --filter=blob:none https://github.com/microsoft/vcpkg.git "$VCPKG_ROOT"
git -C "$VCPKG_ROOT" checkout -q --detach 9eec002df1cd109f8f104cd966a763daf9751489
"$VCPKG_ROOT/bootstrap-vcpkg.sh" -disableMetrics
# Build a single configuration for the iOS target; keep native host tools separate.
printf '\nset(VCPKG_BUILD_TYPE release)\n' >> vcpkg/triplets/arm64-ios.cmake
printf '\nadd_subdirectory("${IOS_CORE_DIR}" standalone)\n' >> CMakeLists.txt
fi
if [[ "${1:-all}" == configure || "${1:-all}" == all ]]; then
cmake --preset "iOS Release Config" -B "$out" -DIOS_CORE_DIR="$base/ios-krkr" \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
  -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_OSX_DEPLOYMENT_TARGET=18.0 \
  -DCMAKE_Swift_COMPILER_TARGET=arm64-apple-ios18.0 -DAETHERKIRI_RUNTIMES_DEFAULT=OFF \
  -DAETHERKIRI_ENABLE_KRKR2=ON -DAETHERKIRI_ENABLE_INTERNAL=OFF -DAETHERKIRI_BUILD_KRKR_AGENT_HOST=OFF \
  -DBUILD_NATIVE_HOST=OFF -DBUILD_ENGINE_API=ON -DBUILD_GODOT_EXTENSION=OFF \
  -DBUILD_GPU_BRIDGE=OFF -DBUILD_TOOLS=OFF -DENABLE_TESTS=OFF
fi
if [[ "${1:-all}" != build && "${1:-all}" != all ]]; then exit 0; fi
cmake --build "$out" --target AetherCore --parallel 3
mkdir -p "$base/dist"
dst="$base/dist/AetherCore.framework"
ditto "$out/standalone/AetherCore.framework" "$dst"
xcrun lipo "$dst/AetherCore" -verify_arch arm64
xcrun vtool -show-build "$dst/AetherCore" | grep 'platform.*IOS'
xcrun otool -D "$dst/AetherCore" | grep -Fx '@rpath/AetherCore.framework/AetherCore'
xcrun otool -L "$dst/AetherCore" | awk 'NR>1 && $1 !~ /^\/System\/Library\// && $1 !~ /^\/usr\/lib\// && $1!="@rpath/AetherCore.framework/AetherCore" {print; bad=1} END {exit bad+0}'
nm -gjU "$dst/AetherCore" > "$out/exports"
while read -r symbol; do grep -Fx "$symbol" "$out/exports"; done < "$base/ios-krkr/exports.txt"
mkdir -p "$dst/Licenses" "$base/dist/include"
cp abi/include/engine_{api,options}.h "$base/dist/include/"
cp LICENSE COPYING.iOS THIRD_PARTY_LICENSES.md "$dst/Licenses/"
cp packages/AetherKrkr/LICENSE "$dst/Licenses/AetherKrkr.txt"
cp packages/AetherUnzip/LICENSE "$dst/Licenses/AetherUnzip.txt"
for file in "$out/vcpkg_installed/arm64-ios/share/"*/copyright; do
 [[ -f "$file" ]] && cp "$file" "$dst/Licenses/$(basename "$(dirname "$file")").txt"
done
for dir in . packages/AetherKrkr packages/AetherUnzip; do git -C "$dir" rev-parse HEAD; done > "$dst/Licenses/Revisions.txt"
cd "$base/dist"
zip -qry AetherCore.zip AetherCore.framework include
shasum -a 256 AetherCore.zip > AetherCore.sha256

#!/usr/bin/env bash
# Independent pinned-source codec build. No engine or game data.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
out="$(mkdir -p "$1" && cd "$1" && pwd)"
pin() {
  python3 -c 'import json,sys; print(next(x["revision"] for x in json.load(open(sys.argv[1]))["forks"] if x["repository"].split("/")[-1]==sys.argv[2]))' "$root/forks.lock.json" "$1"
}
fetch() {
  local dir="$1" repo="$2" rev="$3"
  git init -q "$dir"
  git -C "$dir" remote add origin "https://github.com/Mayuzu-Mayuzumi/$repo.git"
  if [ "$repo" = icu ]; then
    git -C "$dir" sparse-checkout init --cone
    git -C "$dir" sparse-checkout set icu4c/source
    git -C "$dir" fetch --depth=1 --filter=blob:none origin "$rev"
  else
    git -C "$dir" fetch --depth=1 origin "$rev"
  fi
  git -C "$dir" checkout --quiet --detach FETCH_HEAD
  test "$(git -C "$dir" rev-parse HEAD)" = "$rev"
}
fetch "$out/ced" compact_enc_det "$(pin compact_enc_det)"
fetch "$out/icu" icu "$(pin icu)"
jobs="$(sysctl -n hw.logicalcpu)"
[ "$jobs" -le 6 ] || jobs=6
host_sdk="$(xcrun --sdk macosx --show-sdk-path)"
ios_sdk="$(xcrun --sdk iphoneos --show-sdk-path)"
clang="$(xcrun --sdk iphoneos --find clang)"
clangxx="$(xcrun --sdk iphoneos --find clang++)"
source="$out/icu/icu4c/source"
mkdir -p "$out/host" "$out/device" "$out/ced-host" "$out/bundle/lib" "$out/bundle/include" "$out/bundle/licenses"
# Host tools generate ICU data during the cross build.
(
  cd "$out/host"
  CC="$(xcrun --sdk macosx --find clang)" CXX="$(xcrun --sdk macosx --find clang++)" \
    CFLAGS="-O2 -isysroot $host_sdk" CXXFLAGS="-O2 -isysroot $host_sdk" \
    "$source/configure" --prefix="$out/host-install" --disable-shared --enable-static \
       --disable-tests --disable-samples --disable-extras --with-data-packaging=static
  make -j"$jobs"
  make install
)
(
  cd "$out/device"
  # pkgdata and the other generators execute on macOS, never on an iPhone.
  # --with-cross-build selects the host tools; --disable-tools only skips
  # building target executables. ICU still enables data when cross-compiling.
  test -x "$out/host/bin/pkgdata"
  test -s "$out/host/config/icucross.mk"
  flags="-O2 -target arm64-apple-ios17.0 -isysroot $ios_sdk"
  CC="$clang" CXX="$clangxx" CFLAGS="$flags" CXXFLAGS="$flags" LDFLAGS="$flags" \
    "$source/configure" --host=aarch64-apple-darwin --with-cross-build="$out/host" \
      --prefix="$out/device-install" --disable-shared --enable-static --disable-dyload \
      --disable-tools --disable-tests --disable-samples --disable-extras --with-data-packaging=static
  # Fail before compiling if this ICU revision disables target data too,
  # or unexpectedly still enables device-side command-line tools.
  if grep -Eq '^[[:space:]]*TOOLS[[:space:]]*=[[:space:]]*tools([[:space:]]|$)' Makefile; then
    echo "Unexpected ICU target tools enabled" >&2
    exit 1
  fi
  grep -Eq '^[[:space:]]*DATASUBDIR[[:space:]]*=[[:space:]]*data([[:space:]]|$)' Makefile
  echo "ICU cross build uses host pkgdata; iPhoneOS data remains enabled"
  make -j"$jobs"
  make install
)
for s in compact_enc_det/compact_enc_det compact_enc_det/compact_enc_det_hint_code util/encodings/encodings util/languages/languages; do
  xcrun --sdk macosx clang++ -std=c++11 -O2 -Wno-c++11-narrowing \
    -I"$out/ced" -c "$out/ced/$s.cc" -o "$out/ced-host/$(basename "$s").o"
  "$clangxx" -std=c++11 -O2 -Wno-c++11-narrowing -target arm64-apple-ios17.0 \
    -isysroot "$ios_sdk" -I"$out/ced" -c "$out/ced/$s.cc" -o "$out/device/$(basename "$s")-ced.o"
done
xcrun ar rcs "$out/ced-host/libced.a" "$out/ced-host/"*.o
xcrun ar rcs "$out/bundle/lib/libced.a" "$out/device/"*-ced.o
for lib in libicuuc.a libicudata.a; do
  cp "$out/device-install/lib/$lib" "$out/bundle/lib/"
  xcrun lipo "$out/bundle/lib/$lib" -verify_arch arm64
done
xcrun lipo "$out/bundle/lib/libced.a" -verify_arch arm64
cp -R "$out/device-install/include/unicode" "$out/bundle/include/"
mkdir -p "$out/bundle/include/compact_enc_det"
cp "$out/ced/compact_enc_det/compact_enc_det.h" "$out/bundle/include/compact_enc_det/"
cp -R "$out/ced/util" "$out/bundle/include/"
find "$out/bundle/include/util" -type f ! -name '*.h' ! -name '*.inc' -delete
cp "$root/include/ForkCodecObserve.hpp" "$out/bundle/include/"
cp "$out/ced/LICENSE" "$out/bundle/licenses/CED.txt"
cp "$out/icu/LICENSE" "$out/bundle/licenses/ICU.txt"
cp "$root/forks.lock.json" "$out/bundle/forks.lock.json"
xcrun --sdk macosx clang++ -std=c++20 -O2 -I"$root/include" -I"$out/ced" \
  -I"$out/host-install/include" "$root/tests/fork_codec_observe.cpp" \
  "$out/ced-host/libced.a" "$out/host-install/lib/libicuuc.a" \
  "$out/host-install/lib/libicudata.a" -o "$out/host-probe"
"$out/host-probe" | tee "$out/bundle/host-test.txt"
"$clangxx" -std=c++20 -O2 -target arm64-apple-ios17.0 -isysroot "$ios_sdk" \
  -DKM_DEVICE_LINK_PROBE -fvisibility=hidden -I"$out/bundle/include" \
  "$root/tests/fork_codec_observe.cpp" -dynamiclib \
  "$out/bundle/lib/libced.a" "$out/bundle/lib/libicuuc.a" "$out/bundle/lib/libicudata.a" \
  -Wl,-exported_symbol,_km_fork_codec_selftest -o "$out/device-probe.dylib"
xcrun lipo "$out/device-probe.dylib" -verify_arch arm64
xcrun vtool -show-build "$out/device-probe.dylib" | tee "$out/bundle/platform.txt"
grep -E 'platform[[:space:]]+IOS[[:space:]]*$' "$out/bundle/platform.txt"
xcrun nm -gU "$out/device-probe.dylib" | grep -E '[[:space:]]_km_fork_codec_selftest$'
otool -L "$out/device-probe.dylib" | tee "$out/bundle/linked-libraries.txt"
(
  cd "$out/bundle"
  find . -type f ! -name SHA256SUMS -print | LC_ALL=C sort | while IFS= read -r f; do shasum -a 256 "$f"; done > SHA256SUMS
  shasum -a 256 -c SHA256SUMS
)
echo "iPhoneOS arm64 link validated, no real-device execution"

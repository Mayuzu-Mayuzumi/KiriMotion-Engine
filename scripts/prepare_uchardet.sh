#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Use the official 0.0.8 release, not a changing GitLab-generated snapshot.
# SHA256 independently recorded by Homebrew and FreeBSD ports.
set -euo pipefail
root=$1
mkdir -p "$root"
root=$(cd "$root" && pwd)
mkdir -p "$root/downloads" "$root/overlay" "$root/upstream"
archive="$root/downloads/uchardet-0.0.8.tar.xz"
expected=e97a60cfc00a1c147a674b097bb1422abd9fa78a2d9ce3f3fdcc2e78a34ac5f0
check_archive() {
    printf '%s  %s\n' "$expected" "$1" | shasum -a 256 -c -
}
if ! { test -f "$archive" && check_archive "$archive"; }; then
    rm -f "$archive" "$archive.part"
    for url in \
        https://www.freedesktop.org/software/uchardet/releases/uchardet-0.0.8.tar.xz \
        https://deb.debian.org/debian/pool/main/u/uchardet/uchardet_0.0.8.orig.tar.xz
    do
        if curl --fail --silent --show-error --location --retry 1 --connect-timeout 15 --max-time 90 "$url" -o "$archive.part" && check_archive "$archive.part"; then
            mv "$archive.part" "$archive"
            break
        fi
        rm -f "$archive.part"
    done
fi
check_archive "$archive"
baseline=8e8dfb4ba483886936ded5ca201b500b8d8b0096
git -C "$root/upstream" init -q
git -C "$root/upstream" fetch -q --depth 1 https://github.com/microsoft/vcpkg.git "$baseline"
test "$(git -C "$root/upstream" rev-parse FETCH_HEAD)" = "$baseline"
test "$(git -C "$root/upstream" rev-parse FETCH_HEAD:ports/uchardet)" = a226a1e7f8682190fbfb778afe3659b55817e219
rm -rf "$root/overlay/uchardet"
git -C "$root/upstream" archive FETCH_HEAD:ports/uchardet | tar -xf - -C "$root/overlay"
# git archive on a subtree has no containing directory; move into the port directory.
mkdir -p "$root/overlay/uchardet"
for p in "$root/overlay"/*; do
    if [ "$p" != "$root/overlay/uchardet" ]; then mv "$p" "$root/overlay/uchardet/"; fi
done
git -C "$root/upstream" show FETCH_HEAD:LICENSE.txt > "$root/vcpkg-LICENSE.txt"
python3 - "$root/overlay/uchardet/portfile.cmake" "$archive" <<'PY'
import hashlib, pathlib, sys
port, archive = map(pathlib.Path, sys.argv[1:])
data = archive.read_bytes()
assert hashlib.sha256(data).hexdigest() == "e97a60cfc00a1c147a674b097bb1422abd9fa78a2d9ce3f3fdcc2e78a34ac5f0"
text = port.read_text()
start = text.index("vcpkg_from_gitlab(")
end = text.index("\n)", start) + 2
old = text[start:end]
assert "8d7a0abe1fcf7e92f9e264252eefa5810176603e3d3d825a23c3f5d23cd4f7cce9a0a9539e84bd70af5b66688394e48af00a00ce759a5a3d69b650f92351b6f2" in old
assert "fix-uwp-build.patch" in old and "fix-config-error.patch" in old
replacement = """vcpkg_download_distfile(ARCHIVE
    URLS
        https://www.freedesktop.org/software/uchardet/releases/uchardet-0.0.8.tar.xz
        https://deb.debian.org/debian/pool/main/u/uchardet/uchardet_0.0.8.orig.tar.xz
    FILENAME uchardet-0.0.8.tar.xz
    SHA512 """ + hashlib.sha512(data).hexdigest() + """
)
vcpkg_extract_source_archive(SOURCE_PATH
    ARCHIVE "${ARCHIVE}"
    PATCHES fix-uwp-build.patch fix-config-error.patch
)"""
text = text[:start] + replacement + text[end:]
assert text.count("-DBUILD_STATIC=${BUILD_STATIC}") == 1
text = text.replace("-DBUILD_STATIC=${BUILD_STATIC}", "-DBUILD_STATIC=${BUILD_STATIC}\n        -DCMAKE_POLICY_VERSION_MINIMUM=3.5")
port.write_text(text)
print("Verified official source SHA512:", hashlib.sha512(data).hexdigest())
PY
rm -rf "$root/source"
mkdir -p "$root/source"
tar -xJf "$archive" --strip-components=1 -C "$root/source"
for patch in fix-uwp-build.patch fix-config-error.patch; do
    file="$root/overlay/uchardet/$patch"
    # Normalize the port's CRLF patch files before applying to the LF release.
    python3 - "$file" <<'PY'
import pathlib, sys
p = pathlib.Path(sys.argv[1])
p.write_bytes(p.read_bytes().replace(b"\r\n", b"\n"))
PY
    if git -C "$root/source" apply --check "$file"; then
        git -C "$root/source" apply "$file"
    elif git -C "$root/source" apply --reverse --check "$file"; then
        # Only omit a patch when the exact change already exists in the release.
        python3 - "$root/overlay/uchardet/portfile.cmake" "$patch" <<'PY'
import pathlib, sys
p = pathlib.Path(sys.argv[1])
p.write_text(p.read_text().replace(" " + sys.argv[2], "", 1))
PY
        echo "Already applied in official release: $patch"
    else
        echo "Cannot establish equivalence for $patch" >&2
        if [ "$patch" = fix-config-error.patch ]; then sed -n '1,80p' "$root/source/src/tools/CMakeLists.txt"; fi
        exit 1
    fi
done
echo "PASS: release SHA256, pinned port tree, SHA512 and original patches"

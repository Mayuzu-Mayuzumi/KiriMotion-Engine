#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Compile real pinned index parsing methods against synthetic, unprotected input."""
from pathlib import Path
import subprocess
import sys
import tempfile
from fix_standard_xp3_index import transform, REPLACEMENTS

source = Path(sys.argv[1]).read_text(encoding="utf-8")
patched = transform(source)
for old, _ in REPLACEMENTS:
    try:
        transform(source.replace(old, "", 1))
    except ValueError:
        pass
    else:
        raise AssertionError("Missing source anchor accepted")
def section(start, end):
    assert patched.count(start) == patched.count(end) == 1
    a = patched.index(start)
    return patched[a:patched.index(end, a)]
init = section("void tTVPXP3Archive::Init(", "tTVPXP3Archive::tTVPXP3Archive(")
helpers = section("bool tTVPXP3Archive::FindChunk(", "#define TVP_SEGCACHE_ONE_LIMIT")
harness = Path(__file__).with_name("test_standard_xp3_index.cpp").read_text()
harness = harness.replace("// @UPSTREAM_INIT@", init).replace("// @UPSTREAM_HELPERS@", helpers)
segment = section("class tTVPSegmentData {", "typedef tTJSRefHolder<tTVPSegmentData>")
stream = section("tTVPXP3ArchiveStream::tTVPXP3ArchiveStream(", "tjs_uint tTVPXP3ArchiveStream::Write(")
stream_harness = Path(__file__).with_name("test_standard_xp3_stream.cpp").read_text()
# Keep the two harnesses' platform stubs separate. Both use the same headers.
start = stream_harness.index("using tjs_uint =")
end = stream_harness.index("// @UPSTREAM_STREAM@")
support = stream_harness[start:end].replace("// @UPSTREAM_SEGMENT@", segment)
harness = harness.replace("// @STREAM_READER@", support + stream)
license_header = source[:source.index('#include "tjsCommHead.h"')]
with tempfile.TemporaryDirectory() as td:
    cpp = Path(td) / "index.cpp"
    binary = Path(td) / "index"
    cpp.write_text(license_header + harness, encoding="utf-8")
    if len(sys.argv) > 2:
        import argparse
        parser = argparse.ArgumentParser()
        parser.add_argument("--verified", action="store_true")
        parser.add_argument("--tjs-root", type=Path)
        opts = parser.parse_args(sys.argv[2:])
        flags, libraries = [], []
        if opts.verified:
            flags.extend(["-DKM_TEST_VERIFIED", "-Iarchive/Sources"])
            libraries.extend(["-L.", "-lFixture", "-Wl,-rpath," + str(Path.cwd())])
        if opts.tjs_root:
            from build_test_tjs import build_vm
            flags.extend(["-DKM_TEST_TJS", "-I" + str(Path(__file__).resolve().parent)])
            libraries.extend(build_vm(opts.tjs_root.resolve(), Path(td).resolve(), opts.verified))
        subprocess.run(["c++", "-std=c++17", "-O1", *flags, str(cpp), "-lz",
                        *libraries, "-o", str(binary)], check=True)
        subprocess.run([str(binary)], check=True, timeout=90)
        if opts.tjs_root:
            from test_xp3_mount import compile_mounts
            compile_mounts(Path(sys.argv[1]).resolve().parent, Path(td).resolve(),
                           opts.tjs_root.resolve(), libraries, opts.verified)
        sys.exit(0)
    subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-O1",
                    "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                    str(cpp), "-lz", "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)

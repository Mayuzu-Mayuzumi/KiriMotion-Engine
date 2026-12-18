#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Compile pinned upstream XP3 stream methods against synthetic storage only.

This exercises seek/read, segment switching and upstream zlib decompression;
it does not test the XP3 index parser, real archive I/O, live cache or iOS ABI.
No external archive, game data or protected input is accepted.
"""
from pathlib import Path
from fix_standard_xp3_index import transform
import subprocess
import sys
import tempfile

def main():
    source = transform(Path(sys.argv[1]).read_text(encoding="utf-8"))
    # Extract the original class and method definitions without alteration.
    def section(start, end):
        assert source.count(start) == source.count(end) == 1
        a = source.index(start)
        return source[a:source.index(end, a)]
    segment = section("class tTVPSegmentData {", "typedef tTJSRefHolder<tTVPSegmentData>")
    stream = section("tTVPXP3ArchiveStream::tTVPXP3ArchiveStream(", "tjs_uint tTVPXP3ArchiveStream::Write(")
    harness = Path(__file__).with_name("test_standard_xp3_stream.cpp").read_text()
    harness = harness.replace("// @UPSTREAM_SEGMENT@", segment).replace("// @UPSTREAM_STREAM@", stream)
    # Preserve upstream attribution in the transient translation unit.
    license_header = source[:source.index('#include "tjsCommHead.h"')]
    with tempfile.TemporaryDirectory() as td:
        cpp = Path(td) / "test.cpp"
        binary = Path(td) / "test"
        cpp.write_text(license_header + harness, encoding="utf-8")
        subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-O1", "-g",
                        "-fsanitize=undefined", "-fno-sanitize-recover=all",
                        str(cpp), "-lz", "-o", str(binary)], check=True)
        subprocess.run([str(binary)], check=True)

if __name__ == "__main__":
    main()

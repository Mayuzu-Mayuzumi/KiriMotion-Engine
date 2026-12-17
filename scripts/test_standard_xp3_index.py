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
license_header = source[:source.index('#include "tjsCommHead.h"')]
with tempfile.TemporaryDirectory() as td:
    cpp = Path(td) / "index.cpp"
    binary = Path(td) / "index"
    cpp.write_text(license_header + harness, encoding="utf-8")
    subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-O1",
                    "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                    str(cpp), "-lz", "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)

#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Guard against silent truncation of decoded TJS script text.
Keep upstream source notices. No script content or protection data is logged.
"""
import argparse
from pathlib import Path

def transform(source: str) -> str:
    for indent in ("    ", "        "):
        old = indent + "stream->Read(buffer, 0);"
        if source.splitlines().count(old) != 1:
            raise ValueError("Unexpected pinned script read site")
        new = "\n".join(indent + line for line in (
            "const auto readUnits = stream->Read(buffer, 0);",
            "if(readUnits != static_cast<tjs_uint>(buffer.GetLen())) {",
            '    spdlog::info("KIRIMOTION_SCRIPT text-length-mismatch");',
            '    TVPThrowExceptionMessage(TJS_W("Script text truncated or contains an embedded NUL"));',
            "}",
        ))
        source = "\n".join(new if line == old else line for line in source.split("\n"))
    return source

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("source_root", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    path = args.source_root / "cpp/core/base/ScriptMgnIntf.cpp"
    result = transform(path.read_text(encoding="utf-8"))
    if not args.check:
        path.write_text(result, encoding="utf-8")
    print("Script text integrity: both pinned read sites verified")

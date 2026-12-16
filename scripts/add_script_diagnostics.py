#!/usr/bin/env python3
"""Stage read-only script execution diagnostics for pinned krkr2.
No script content, keys, or game data are exported. No execution behavior changes.
Retain upstream copyright and license notices.
"""
import argparse
from pathlib import Path

REPLACEMENTS = [
  [
    "        if(stream) {\n            bool isbytecode = TVPScriptEngine->LoadByteCode(",
    "        if(stream) {\n            spdlog::info(\"KIRIMOTION_SCRIPT binary-open: {} bytes={}\", shortname.AsStdString(), stream->GetSize());\n            bool isbytecode = TVPScriptEngine->LoadByteCode("
  ],
  [
    "                stream.get(), result, context, shortname.c_str());\n\n            if(isbytecode) {",
    "                stream.get(), result, context, shortname.c_str());\n            spdlog::info(\"KIRIMOTION_SCRIPT bytecode-result: {} recognized={}\", shortname.AsStdString(), isbytecode);\n\n            if(isbytecode) {"
  ],
  [
    "    std::unique_ptr<iTJSTextReadStream> stream{ TVPCreateTextStreamForRead(\n        place, modestr) };\n    ttstr buffer;\n    stream->Read(buffer, 0);",
    "    spdlog::info(\"KIRIMOTION_SCRIPT text-open: {}\", shortname.AsStdString());\n    std::unique_ptr<iTJSTextReadStream> stream{ TVPCreateTextStreamForRead(\n        place, modestr) };\n    ttstr buffer;\n    stream->Read(buffer, 0);\n    spdlog::info(\"KIRIMOTION_SCRIPT text-ready: {} units={}\", shortname.AsStdString(), buffer.GetLen());"
  ]
]

def transform(source):
    for old, new in REPLACEMENTS:
        if source.count(old) != 1:
            raise ValueError("Unexpected upstream source: " + old[:80])
        source = source.replace(old, new, 1)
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
    print("Script diagnostics: three source anchors verified")

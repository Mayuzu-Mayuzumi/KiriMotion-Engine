#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""XP3 index bounds checks and read-only integrity diagnostics for TJS streams.
No change to extraction filters, protected-file policy or game data.
"""
import argparse
from pathlib import Path

REPLACEMENTS = [
    ("        tjs_uint8 *indata = new tjs_uint8[insize];\n        try {\n            instream->Read(indata, insize);",
     """        if(insize > static_cast<tjs_uint>(-1))
            TVPThrowExceptionMessage(TVPReadError);
        tjs_uint8 *indata = new tjs_uint8[insize];
        try {
            instream->ReadBuffer(indata, static_cast<tjs_uint>(insize));"""),
    ('#include <zlib.h>', '#include <zlib.h>\n#include <spdlog/spdlog.h>'),
    ('                return write_size; // could not read more',
     '                goto read_finished; // also check complete reads ending at EOF'),
    ('\n    return write_size;\n}', '''
read_finished:
    // Compare only a complete, bounded single read. Do not log hashes or content.
    if(write_size && write_size == OrgSize && CurPos == OrgSize &&
       write_size <= 4u * 1024 * 1024) {
        const auto &name = Owner->GetName(StorageIndex);
        const auto len = name.GetLen();
        if(len >= 4) {
            const auto *ext = name.c_str() + len - 4;
            if(ext[0] == '.' && (ext[1] == 't' || ext[1] == 'T') &&
               (ext[2] == 'j' || ext[2] == 'J') && (ext[3] == 's' || ext[3] == 'S')) {
                const auto stored = Owner->GetFileHash(StorageIndex);
                const char *status = "unavailable";
                if(stored && !TVPXP3ArchiveExtractionFilter) {
                    const auto actual = adler32(1, static_cast<const Bytef *>(buffer), write_size);
                    status = actual == stored ? "match" : "different";
                }
                spdlog::info("KIRIMOTION_XP3 full-read bytes={} adlr={}", write_size, status);
            }
        }
    }
    return write_size;
}'''),
    ("            if(indexdata)\n                delete[] indexdata;",
     "            if(indexdata) {\n                delete[] indexdata;\n                indexdata = nullptr;\n            }"),
    ("                // read info sub-chunk\n                tArchiveItem item;",
     "                // read info sub-chunk\n                if(ch_info_size < 22)\n                    TVPThrowExceptionMessage(TVPReadError);\n                tArchiveItem item;"),
    ("                tjs_int len = ReadI16FromMem(indexdata + ch_info_start + 20);",
     "                tjs_int len = ReadI16FromMem(indexdata + ch_info_start + 20);\n                if(len < 0 || static_cast<tjs_uint>(len) > (ch_info_size - 22) / 2)\n                    TVPThrowExceptionMessage(TVPReadError);"),
    ("                tjs_int segment_count = ch_segm_size / 28;",
     "                if(ch_segm_size % 28 != 0)\n                    TVPThrowExceptionMessage(TVPReadError);\n                tjs_int segment_count = ch_segm_size / 28;"),
    ("                item.FileHash = ReadI32FromMem(indexdata + ch_adlr_start);",
     "                if(ch_adlr_size < 4)\n                    TVPThrowExceptionMessage(TVPReadError);\n                item.FileHash = ReadI32FromMem(indexdata + ch_adlr_start);"),
    ("    while(pos < size) {\n        bool found = !memcmp(data + start, name, 4);",
     "    while(pos < size) {\n        if(size - pos < 12)\n            TVPThrowExceptionMessage(TVPReadError);\n        bool found = !memcmp(data + start, name, 4);"),
    ("        if(size_chunk != r_size)\n            TVPThrowExceptionMessage(TVPReadError);",
     "        if(size_chunk != r_size || size_chunk > size - pos - 12)\n            TVPThrowExceptionMessage(TVPReadError);"),
]

def transform(source):
    for old, new in REPLACEMENTS:
        if source.count(old) != 1:
            raise ValueError("Unexpected pinned XP3 source: " + old[:80])
        source = source.replace(old, new, 1)
    return source

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("source_root", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    path = args.source_root / "cpp/core/base/XP3Archive.cpp"
    result = transform(path.read_text(encoding="utf-8"))
    if not args.check:
        path.write_text(result, encoding="utf-8")
    print("XP3 index: pinned bounds checks verified")

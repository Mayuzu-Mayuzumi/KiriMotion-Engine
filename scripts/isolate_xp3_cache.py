#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Keep standard XP3 segment and index caches scoped to one mount."""
import argparse
from pathlib import Path


def replace(text, key, new):
    if text.count(key) != 1:
        raise ValueError("Unexpected XP3 source: " + key[:64])
    return text.replace(key, new)


def bind(header, source):
    # A new owner may be allocated at exactly the same address. Cache keys
    # retain a tiny identity token, never the archive, stream or game data.
    header = replace(header, '#include "StorageIntf.h"',
                     '#include "StorageIntf.h"\n#include <memory>')
    at = "    tjs_int Count = 0;"
    header = replace(header, at, """    const std::shared_ptr<const char> ArchiveIdentity = std::make_shared<char>();
""" + at)
    source = replace(source, "    ttstr Name; // archive name",
                     "    ttstr Name; // archive name\n    std::shared_ptr<const char> ArchiveIdentity;")
    source = replace(source, "return Name == rhs.Name && StorageIndex == rhs.StorageIndex &&",
                     "return ArchiveIdentity == rhs.ArchiveIdentity && Name == rhs.Name &&\n"
                     "            StorageIndex == rhs.StorageIndex &&")
    source = replace(source, "            sdata.Name = Owner->GetName();",
                     "            sdata.ArchiveIdentity = Owner->ArchiveIdentity;\n"
                     "            sdata.Name = Owner->GetName();")
    return header, source

def bind_storage(source):
    """Patch native storage, including the cache above the XP3 reader."""
    if "void TVPShioriStorageChanged(" in source:
        at = "    void SetMaxCount(tjs_int maxcount) { ArchiveCache.SetMaxCount(maxcount); }"
        source = replace(source, at, at + """
    void ForgetReplacedXP3(const ttstr &name) {
        tTJSCSH csh(CS);
        ArchiveCache.Delete(name);
    }
""")
        at = '    bool listed = folder.IsEmpty() || ext == TJS_W(".xp3");'
        source = replace(source, at, """    // A replacement invalidates the index and cached file handles too.
    if(ext == TJS_W(".xp3"))
        TVPArchiveCache.ForgetReplacedXP3(normalized);
""" + at)
    return source

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("source_root", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    base = args.source_root/"cpp/core/base"
    h, cpp = base/"XP3Archive.h", base/"XP3Archive.cpp"
    result = bind(h.read_text(), cpp.read_text())
    storage = base/"StorageIntf.cpp"
    updated = bind_storage(storage.read_text())
    if not args.check:
        h.write_text(result[0])
        cpp.write_text(result[1])
        storage.write_text(updated)
    print("XP3 per-mount cache identity")

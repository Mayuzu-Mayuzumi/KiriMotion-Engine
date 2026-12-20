#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Keep decompressed XP3 segments local to one mount. Optional signed input
for a statically linked host that has already authorized the session.
Apply after fix_standard_xp3_index.py to the pinned engine sources.
"""
import argparse
from pathlib import Path


def replace(text, key, new):
    if text.count(key) != 1:
        raise ValueError("Unexpected XP3 source: " + key[:64])
    return text.replace(key, new)


def bind(header, source, verified=False):
    # A new owner may be allocated at exactly the same address. Cache keys
    # retain a tiny identity token, never the archive, stream or game data.
    header = replace(header, '#include "StorageIntf.h"',
                     '#include "StorageIntf.h"\n#include <memory>')
    at = "    tjs_int Count = 0;"
    header = replace(header, at, """    const std::shared_ptr<const char> KMCacheOwner = std::make_shared<char>();
""" + at)
    source = replace(source, "    ttstr Name; // archive name",
                     "    ttstr Name; // archive name\n    std::shared_ptr<const char> KMCacheOwner;")
    source = replace(source, "return Name == rhs.Name && StorageIndex == rhs.StorageIndex &&",
                     "return KMCacheOwner == rhs.KMCacheOwner && Name == rhs.Name &&\n"
                     "            StorageIndex == rhs.StorageIndex &&")
    source = replace(source, "            sdata.Name = Owner->GetName();",
                     "            sdata.KMCacheOwner = Owner->KMCacheOwner;\n"
                     "            sdata.Name = Owner->GetName();")
    if not verified:
        return header, source

    # The default framework needs no external verifier symbols. This second
    # mode is only for providers linked with the app's verified archive API.
    header = replace(header, '#include <memory>', '#include <memory>\n#include "VerifiedArchive.h"')
    at = "    ~tTVPXP3Archive() override;"
    header = replace(header, at, at + """
    // Borrowed until the host closes all streams and releases this mount.
    // The provider must authorize the title before calling this factory.
    static tTVPArchive *KMOpenVerified(const ttstr &name, const KMVerifiedArchive *archive);
private:
    friend class tTVPXP3ArchiveStream;
    const KMVerifiedArchive *KMInput = nullptr;
    void KMCheckInput() const;
    void KMReleaseInput(tTJSBinaryStream *stream);
public:""")
    source = replace(source, '#include "XP3Archive.h"',
                     '#include "XP3Archive.h"\n#include "VerifiedTJSStream.h"')
    at = "tTJSBinaryStream *tTVPXP3Archive::CreateStreamByIndex(tjs_uint idx) {"
    source = replace(source, at, """tTVPArchive *tTVPXP3Archive::KMOpenVerified(
    const ttstr &name, const KMVerifiedArchive *archive) {
    if(!archive || km_verified_status(archive))
        TVPThrowExceptionMessage(TVPReadError);
    auto mount = std::make_unique<tTVPXP3Archive>(name, 0);
    mount->KMInput = archive;
    // The native Init owns the stream, checks the header and parses the index.
    mount->Init(new KMVerifiedTJSStream(archive), -1, true);
    return mount.release();
}

void tTVPXP3Archive::KMCheckInput() const {
    if(KMInput && km_verified_status(KMInput))
        TVPThrowExceptionMessage(TVPReadError);
}

void tTVPXP3Archive::KMReleaseInput(tTJSBinaryStream *stream) {
    if(KMInput) delete stream;
    else TVPReleaseCachedArchiveHandle(this, stream);
}

""" + at + """
    KMCheckInput();""")
    source = replace(source, "    tTJSBinaryStream *stream = TVPGetCachedArchiveHandle(this, ArchiveName);",
                     """    tTJSBinaryStream *stream = KMInput
        ? new KMVerifiedTJSStream(KMInput)
        : TVPGetCachedArchiveHandle(this, ArchiveName);""")
    source = replace(source, "        TVPReleaseCachedArchiveHandle(this, stream);",
                     "        KMReleaseInput(stream);")
    source = replace(source, "    TVPReleaseCachedArchiveHandle(Owner, Stream);",
                     "    Owner->KMReleaseInput(Stream);")
    at = "tjs_uint tTVPXP3ArchiveStream::Read(void *buffer, tjs_uint read_size) {"
    source = replace(source, at, at + "\n    Owner->KMCheckInput(); // including warm compressed segments")
    return header, source


def bind_storage(source, verified=False):
    """Patch native storage, including the cache above the XP3 reader."""
    if "void TVPShioriStorageChanged(" in source:
        at = "    void SetMaxCount(tjs_int maxcount) { ArchiveCache.SetMaxCount(maxcount); }"
        source = replace(source, at, at + """
    void KMForget(const ttstr &name) {
        tTJSCSH csh(CS);
        ArchiveCache.Delete(name);
    }
""")
        at = '    bool listed = folder.IsEmpty() || ext == TJS_W(".xp3");'
        source = replace(source, at, """    // A replacement invalidates the index and cached file handles too.
    if(ext == TJS_W(".xp3"))
        TVPArchiveCache.KMForget(normalized);
""" + at)
    if not verified:
        return source

    at = "class tTVPArchiveCache {"
    source = replace(source, at, '#include "VerifiedStorage.h"\n' + at)
    at = "        tjs_uint32 hash = tTJSHashCache<ttstr, tHolder>::MakeHash(name);"
    source = replace(source, at, """        if(auto *bound = KMVerifiedXP3Scope::Acquire(name))
            return bound;
""" + at)
    at = "static void TVPClearArchiveCache() { TVPArchiveCache.Clear(); }"
    source = replace(source, at, at + """
KMVerifiedXP3Scope* KMVerifiedXP3Scope::current = nullptr;
void KMVerifiedXP3Scope::ResetCaches() {
    TVPClearStorageCaches();
    TVPClearArchiveCache();
}
KMVerifiedXP3Scope* KMVerifiedXP3Scope::Lookup(const ttstr& canonical) {
    if(!current || current->name != canonical) return nullptr;
    if(!current->mount || !current->input || km_verified_status(current->input))
        TVPThrowExceptionMessage(TVPReadError);
    return current;
}
""")
    at = "    return TVPStorageMediaManager.CheckExistentStorage(name);"
    source = replace(source, at, """    if(KMVerifiedXP3Scope::Contains(name))
        return true;
""" + at)
    at = "        stream = TVPStorageMediaManager.Open(name, flags);"
    return replace(source, at, """        if(access == TJS_BS_READ) {
            if(auto *raw = KMVerifiedXP3Scope::OpenRead(name))
                return raw;
        } else if(KMVerifiedXP3Scope::Contains(name)) {
            TVPThrowExceptionMessage(TVPCannotWriteToArchive);
        }
""" + at)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("source_root", type=Path)
    parser.add_argument("--verified", action="store_true")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    base = args.source_root/"cpp/core/base"
    h, cpp = base/"XP3Archive.h", base/"XP3Archive.cpp"
    result = bind(h.read_text(), cpp.read_text(), args.verified)
    storage = base/"StorageIntf.cpp"
    updated = bind_storage(storage.read_text(), args.verified)
    if not args.check:
        h.write_text(result[0])
        cpp.write_text(result[1])
        storage.write_text(updated)
    print("XP3 per-mount cache identity; signed stream binding:", args.verified)

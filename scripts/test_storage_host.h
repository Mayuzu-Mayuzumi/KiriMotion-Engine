// SPDX-License-Identifier: MPL-2.0
// Only the file medium is simulated. Use the pinned engine's path
// normalization, archive cache, member lookup, auto paths and stream dispatch.
#pragma once
#include "tjsError.h"
enum { TVPUnsupportedMediaName=20, TVPMediaNameHadAlreadyBeenRegistered,
       TVPMediaNameIsNotRegistered, TVPInvalidPathName, TVPMissingPathDelimiterAtLast,
       TVPCannotGetLocalName, TVPCannotFindStorage, TVPCannotOpenStorage,
       TVPCannotWriteToArchive, TVPFilenameContainsSharpWarn, TVP_ATEXIT_PRI_SHUTDOWN };
const tjs_char* TVPInfoRebuildingAutoPath = u"Rebuilding test auto paths";
tjs_uint64 TVPGetTickCount() { return 0; }
void TVPPreNormalizeStorageName(ttstr&) {}

namespace {
using Bytes = std::vector<uint8_t>;
unsigned pathReads = 0;
const Bytes* backing = nullptr;
const ttstr path(u"file://./test/data.xp3");
struct FixtureMedia final : iTVPStorageMedia {
    int refs = 1;
    void AddRef() override { ++refs; }
    void Release() override { if (!--refs) delete this; }
    void GetName(ttstr& name) override { name = u"file"; }
    void NormalizeDomainName(ttstr&) override {}
    void NormalizePathName(ttstr&) override {}
    bool CheckExistentStorage(const ttstr& name) override {
        return backing && name == u"./test/data.xp3";
    }
    tTJSBinaryStream* Open(const ttstr& name,tjs_uint32 flags) override {
        ++pathReads;
        if (!CheckExistentStorage(name) || flags != TJS_BS_READ)
            throw std::runtime_error("Unexpected path reopen");
        return new tTVPMemoryStream(backing->data(),backing->size());
    }
    void GetListAt(const ttstr&, iTVPStorageLister*) override {}
    void GetLocallyAccessibleName(ttstr& name) override { name.Clear(); }
};
}
iTVPStorageMedia* TVPCreateFileMedia() { return new FixtureMedia; }
tTVPArchive* TVPOpenArchive(const ttstr& name, bool normalize) {
    if (name != path) throw std::runtime_error("Unexpected archive");
    return tTVPXP3Archive::Create(name, nullptr, normalize);
}

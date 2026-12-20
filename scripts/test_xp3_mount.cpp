// SPDX-License-Identifier: MPL-2.0
// Host only: use real TJS2, the whole pinned XP3 translation unit, its two
// caches and the native archive lookup. Only generated, unprotected files.
#include <cstdint>
#include <cstddef>
#include <algorithm>
#include "tjsCommHead.h"
#include "tjsUtils.h"
#include "tjsMessage.h"
#include "XP3Archive.h"
#include "UtilStreams.h"
#include "test_startup_vm.h"
#include <iostream>
#include <cassert>
#include <memory>
#include <vector>
#include <stdexcept>
#include <zlib.h>
#ifdef NDEBUG
#error "Mount tests require assertions"
#endif

// Platform services not initialized by the standalone VM.
enum { TVPReadError=1, TVPUncompressionFailed, TVPInsufficientMemory,
       TVPWriteError, TVPCannotUnbindXP3EXE, TVPInfoDoneWithContains,
       TVPInfoTryingToReadXp3VirtualFileSystemInformationFrom,
       TVPSpecifiedStorageHadBeenProtected, TVPStorageInArchiveNotFound,
       TVP_ATEXIT_PRI_CLEANUP, TVP_COMPACT_LEVEL_DEACTIVATE };
const tjs_char* TVPTjsCharMustBeTwoOrFour=u"Unsupported character size";
const tjs_char* TVPInfoFailed = u"failed";
struct tTVPAtExit { tTVPAtExit(int, void (*)()) {} };
struct tTVPCompactEventCallbackIntf { virtual void OnCompact(tjs_int) = 0; };
void TVPAddCompactEventHook(tTVPCompactEventCallbackIntf*) {}
template<typename... A> void TVPAddLog(A&&...) {}
template<typename... A> ttstr TVPFormatMessage(A&&...) { return ttstr(); }
template<typename... A> [[noreturn]] void TVPThrowExceptionMessage(A&&...) {
    throw std::runtime_error("Native storage error");
}
#ifdef SHIORIKRKR
bool TVPShioriAutoPathsFindByHash = false;
#endif
#include "archive_bases.inc"
#include "XP3Archive.cpp"
#include "generated_mounts.inc"

namespace {
using Stream = std::unique_ptr<tTJSBinaryStream>;
struct Release { void operator()(tTVPArchive* p) const { p->Release(); } };
using Mount = std::unique_ptr<tTVPArchive,Release>;
using Bytes = std::vector<uint8_t>;
unsigned pathReads = 0;
const Bytes* backing = nullptr;
const ttstr path(u"test/data.xp3");
Bytes read(tTVPArchive& archive, const std::u16string& name) {
    ttstr key(name.c_str());
    tTVPArchive::NormalizeInArchiveStorageName(key);
    Stream member(archive.CreateStream(key));
    assert(member && member->GetSize() <= 32768);
    Bytes data(member->GetSize());
    member->ReadBuffer(data.data(),static_cast<tjs_uint>(data.size()));
    return data;
}
}

tTJSBinaryStream* TVPCreateStream(const ttstr& name, tjs_uint32 flags) {
    ++pathReads;
    if (!backing || flags != 0 || name != path)
        throw std::runtime_error("Unexpected path reopen");
    return new tTVPMemoryStream(backing->data(),backing->size());
}

// Fixture-only platform bindings for the pinned TVPExecuteStorage.
// The actual VM probes bytecode using an XP3 member stream. Only the test
// host's ASCII conversion is used. Never pass through any external paths.
tjs_char TVPArchiveDelimiter = u'>';
static TJS::tTJS* TVPScriptEngine = nullptr;
static tTVPArchive* mounted = nullptr;
static unsigned binaryOpens, textOpens;
static const std::u16string prefix = u"test/data.xp3>";
ttstr TVPSearchPlacedPath(const ttstr& name) {
    if(!mounted || !mounted->IsExistent(name)) throw std::runtime_error("fixture missing");
    return ttstr((prefix+name.c_str()).c_str());
}
static std::u16string memberKey(const ttstr& place) {
    std::u16string name(place.c_str());
    if(name.find(prefix)!=0) throw std::runtime_error("unexpected storage");
    return name.substr(prefix.size());
}
static tTJSBinaryStream* TVPCreateBinaryStreamForRead(const ttstr& place,const tjs_char*) {
    ++binaryOpens;
    return mounted->CreateStream(memberKey(place).c_str());
}
struct FixtureText final : iTJSTextReadStream {
    std::u16string text;
    explicit FixtureText(const Bytes& bytes) {
        for(auto c : bytes) {
            if(c>=128) throw std::runtime_error("Expected ASCII fixture");
            text.push_back(c);
        }
    }
    tjs_uint Read(tTJSString& dest,tjs_uint n) override {
        assert(!n);
        dest=ttstr(text.c_str());
        return static_cast<tjs_uint>(text.size());
    }
    void Destruct() override { delete this; }
};
static iTJSTextReadStream* TVPCreateTextStreamForRead(const ttstr& place,const tjs_char*) {
    ++textOpens;
    auto key=memberKey(place);
    auto bytes=read(*mounted,key);
    assert(bytes==(key==u"startup.tjs" ? linkedStartup : linkedInit));
    return new FixtureText(bytes);
}
#define TVPThrowInternalError throw std::runtime_error("Missing test VM")
#include "storage_call.inc"
#undef TVPThrowInternalError

static void exerciseLinkedIndex(tTVPXP3Archive& archive) {
    assert(archive.GetCount()==3220);
    assert(!archive.IsExistent(u"initialize.tjs"));
    unsigned members=0, different=0;
    for(const auto& item:archive.ItemVector) {
        assert(item.Segments.size()==1);
        const auto& seg=item.Segments[0];
        if(seg.OrgSize!=item.OrgSize || seg.ArcSize!=item.ArcSize) {
            assert(item.Name==u"assets/inconsistent.bin");
            ++different;
        }
        if(item.Name==u"startup.tjs" || item.Name==u"system/initialize.tjs") {
            const bool init=item.Name==u"system/initialize.tjs";
            const auto& bytes=init?linkedInit:linkedStartup;
            assert(seg.IsCompressed && item.ArcSize==packedSizes[init]);
            assert(item.OrgSize==bytes.size());
            assert(item.FileHash==adler32(1,bytes.data(),bytes.size()));
            ++members;
        }
    }
    assert(members==2 && different==1);
    binaryOpens=textOpens=0;
    mounted=&archive;
    struct Reset { ~Reset(){ mounted=nullptr; TVPScriptEngine=nullptr; } } reset;
    runStorageVM([&](TJS::tTJS* vm,const std::u16string& name) {
        TVPScriptEngine=vm;
        if(name==u"startup.tjs") {
            // Match the device host's initial open before binary dispatch.
            TVPCreateTextStreamForRead(TVPSearchPlacedPath(name.c_str()),u"")->Destruct();
        }
        TVPExecuteStorage(name.c_str(),nullptr,nullptr,false,u"");
    });
    assert(binaryOpens==2 && textOpens==3);
    std::cout << "PASS: linked empty/zlib index, unrelated size mismatch isolated, "
              << "native TVPExecuteStorage binary=2 text=3, packed="
              << packedSizes[0] << "/" << packedSizes[1] << "\n";
}

#ifdef KM_TEST_MOUNT_SIGNED
extern "C" KMVerifiedArchive* km_test_signed_fixture(const uint8_t*,size_t);
extern "C" KMVerifiedArchive* km_test_changed_mount(const uint8_t*,size_t);
using Handle = std::unique_ptr<KMVerifiedArchive,decltype(&km_verified_release)>;

void testSignedMounts() {
    const auto opens=pathReads;
    Handle signedLinked(km_test_signed_fixture(linkedArchive.data(),linkedArchive.size()),km_verified_release);
    assert(signedLinked);
    Mount verified(tTVPXP3Archive::KMOpenVerified(path,signedLinked.get()));
    exerciseLinkedIndex(*static_cast<tTVPXP3Archive*>(verified.get()));
    Handle old(km_test_signed_fixture(oldArchive.data(),oldArchive.size()),km_verified_release);
    Handle fresh(km_test_signed_fixture(newArchive.data(),newArchive.size()),km_verified_release);
    assert(old && fresh);
    Mount a(tTVPXP3Archive::KMOpenVerified(path,old.get()));
    Mount b(tTVPXP3Archive::KMOpenVerified(path,fresh.get()));
    assert(read(*a,u"startup.tjs")==oldScript);
    assert(read(*b,u"startup.tjs")==newScript);
    runStartupVM([&](const auto& key) { return read(*b,key); });
    assert(read(*a,u"startup.tjs")==oldScript);

    // A changed trailing block is first detected by a separate cursor.
    // Even a stream already holding cached compressed data must then stop.
    Handle bad(km_test_changed_mount(newArchive.data(),newArchive.size()),km_verified_release);
    assert(bad);
    Mount c(tTVPXP3Archive::KMOpenVerified(path,bad.get()));
    Stream warm(c->CreateStream(u"startup.tjs"));
    uint8_t one=0;
    assert(warm->Read(&one,1)==1 && one==newScript.front());
    assert(km_verified_read(bad.get(),km_verified_length(bad.get())-1,&one,1)==-18);
    bool rejected=false;
    try { warm->Read(&one,1); } catch (const std::runtime_error&) { rejected=true; }
    assert(rejected);
    rejected=false;
    try { read(*c,u"startup.tjs"); } catch (const std::runtime_error&) { rejected=true; }
    assert(rejected);
    assert(read(*b,u"startup.tjs")==newScript);
    const uint8_t invalid[16] = {};
    Handle malformed(km_test_signed_fixture(invalid,sizeof(invalid)),km_verified_release);
    assert(malformed);
    rejected=false;
    try { Mount invalidMount(tTVPXP3Archive::KMOpenVerified(path,malformed.get())); }
    catch (const std::runtime_error&) { rejected=true; }
    assert(rejected && opens==pathReads);
    std::cout << "PASS: signed native XP3, no path reopen, warm and new readers honor shared failure\n";
}
#endif

int main() {
    TVPAllowExtractProtectedStorage = false;
    backing = &linkedArchive;
    {
        Mount linked(tTVPXP3Archive::Create(path));
        assert(linked);
        exerciseLinkedIndex(*static_cast<tTVPXP3Archive*>(linked.get()));
    }
    TVPClearXP3SegmentCache();
    backing = &newArchive;
    {
        Mount cold(tTVPXP3Archive::Create(path));
        assert(cold && cold->GetCount()==3220);
        assert(read(*cold,u"startup.tjs")==newScript);
        assert(read(*cold,u"system/initialize.tjs").size()==27180);
        std::cout << "PASS: cold 3220-item/3220-segment mount, startup and init\n";
    }
    TVPClearXP3SegmentCache();
    backing = &oldArchive;
    Mount first(tTVPXP3Archive::Create(path));
    assert(first && first->GetCount()==3220);
    assert(read(*first,u"startup.tjs")==oldScript);
    const auto opened=pathReads;
    assert(read(*first,u"startup.tjs")==oldScript && pathReads==opened);
    backing = &newArchive;
    Mount second(tTVPXP3Archive::Create(path));
    assert(second && second->GetCount()==3220);
    auto current=read(*second,u"startup.tjs");
#ifdef KM_BASELINE
    if (current != oldScript || current==newScript) return 1;
    std::cout << "REPRO: distinct XP3 mounts with the same name returned stale compressed startup data\n";
#else
    assert(current == newScript);
    assert(read(*first,u"startup.tjs")==oldScript);
    std::cout << "PASS: distinct mounts retain independent compressed startup data\n";
#endif
    first.reset();
    second.reset();
#ifndef KM_BASELINE
    // Reopen after both prior mounts were destroyed, with hot segment cache.
    backing = &oldArchive;
    Mount third(tTVPXP3Archive::Create(path));
    assert(read(*third,u"startup.tjs")==oldScript);
    third.reset();
    backing = &newArchive;
    Mount finalMount(tTVPXP3Archive::Create(path));
    assert(read(*finalMount,u"startup.tjs")==newScript);
    runStartupVM([&](const auto& key) { return read(*finalMount,key); });
    finalMount.reset();
#endif
    backing=nullptr;
#ifdef KM_TEST_MOUNT_SIGNED
    testSignedMounts();
#endif
    TVPClearXP3SegmentCache();
    TVPShutdownArchiveHandleCache();
}

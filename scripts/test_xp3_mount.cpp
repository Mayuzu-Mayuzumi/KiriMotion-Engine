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
#include <iconv.h>
#include <uchardet/uchardet.h>
#include <boost/locale/encoding.hpp>
#include <boost/locale/encoding_utf.hpp>
#include <optional>
#ifdef NDEBUG
#error "Mount tests require assertions"
#endif

// Platform services not initialized by the standalone VM.
enum { TVPUnsupportedCipherMode=0, TVPReadError=1, TVPUncompressionFailed, TVPInsufficientMemory,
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
#include "test_storage_host.h"
#include "archive_bases.inc"
#include "XP3Archive.cpp"
#include "generated_mounts.inc"

namespace {
using Stream = std::unique_ptr<tTJSBinaryStream>;
struct Release { void operator()(tTVPArchive* p) const { p->Release(); } };
using Mount = std::unique_ptr<tTVPArchive,Release>;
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

static TJS::tTJS* TVPScriptEngine = nullptr;
static unsigned binaryOpens, textOpens;
#include "BinaryStream.h"
#include "native_read.inc"

// Count dispatches without changing the streams, decoding, or VM calls.
static tTJSBinaryStream* countedBinary(const ttstr& place,const tjs_char* mode) {
    ++binaryOpens;
    return TVPCreateBinaryStreamForRead(place,ttstr(mode));
}
static iTJSTextReadStream* countedText(const ttstr& place,const tjs_char* mode) {
    ++textOpens;
    return TVPCreateTextStreamForRead(place,ttstr(mode));
}
#define TVPCreateBinaryStreamForRead countedBinary
#define TVPCreateTextStreamForRead countedText
#define TVPThrowInternalError throw std::runtime_error("Missing test VM")
#include "storage_call.inc"
#undef TVPThrowInternalError
#undef TVPCreateBinaryStreamForRead
#undef TVPCreateTextStreamForRead

static Bytes readStartup() {
    Stream f(TVPCreateStream(u"startup.tjs"));
    assert(f && f->GetSize()<=32768);
    Bytes bytes(f->GetSize());
    f->ReadBuffer(bytes.data(),static_cast<tjs_uint>(bytes.size()));
    return bytes;
}

#ifdef SHIORIKRKR
static void exerciseReplacement() {
    TVPClearArchiveCache();
    TVPClearStorageCaches();
    backing = &oldArchive;
    assert(readStartup()==oldScript);
    const auto opened=pathReads;
    TVPShioriStorageChanged(u"file://./test/other.xp3");
    assert(readStartup()==oldScript && pathReads==opened);
    backing = &newArchive;
    TVPShioriStorageChanged(path);
    auto after=readStartup();
#ifdef KM_BASELINE
    assert(after==oldScript && pathReads==opened);
    std::cout << "REPRO: an XP3 change notice retained the old archive and file handle\n";
#else
    assert(after==newScript && pathReads>opened);
    Stream prior(TVPCreateStream(u"startup.tjs"));
    uint8_t byte;
    assert(prior->Read(&byte,1)==1);
    backing = nullptr;
    TVPShioriStorageChanged(path);
    bool missing = false;
    try { readStartup(); } catch (const std::runtime_error&) { missing = true; }
    assert(missing);
    // The previous reader owns its existing stream, not future lookups.
    Bytes rest(newScript.size()-1);
    prior->ReadBuffer(rest.data(),static_cast<tjs_uint>(rest.size()));
    assert(std::equal(rest.begin(),rest.end(),newScript.begin()+1));
    std::cout << "PASS: reopened replacement XP3 after storage notification\n";
#endif
    TVPClearArchiveCache();
    TVPClearStorageCaches();
}
#endif

static void exerciseText() {
    struct Case { const tjs_char *name, *expected, *setting; };
    const Case cases[] = {
        {u"cases/utf-8.tjs",u"空",u"UTF-8"},
        {u"cases/cp932.tjs",u"北",u"Shift_JIS"},
        {u"cases/utf-16le.tjs",u"駅",u"CP932"},
        {u"cases/utf-16be.tjs",u"朝",u"UTF-8"}
    };
    for (const auto& item:cases) {
        TVPSetDefaultReadEncoding(item.setting);
        const ttstr expectedEncoding = (ttstr(item.setting)==u"UTF-8") ? u"UTF-8" : u"cp932";
        assert(ttstr(TVPGetDefaultReadEncoding())==expectedEncoding);
        runStorageVM([&](TJS::tTJS* vm,const std::u16string& name) {
            TVPScriptEngine=vm;
            if (name!=u"startup.tjs") {
                TVPExecuteStorage(name.c_str(),nullptr,nullptr,false,u"");
                return;
            }
            TVPExecuteStorage(item.name,nullptr,nullptr,false,u"");
            TJS::tTJSVariant value;
            vm->EvalExpression(u"global.kmLabel",&value);
            assert(ttstr(value)==item.expected);
        });
        TVPScriptEngine=nullptr;
    }
    TVPSetDefaultReadEncoding(u"UTF-8");
    std::cout << "PASS: native UTF-8, CP932, UTF-16LE and UTF-16BE literals in TJS2\n";
    runStorageVM([&](TJS::tTJS* vm,const std::u16string& name) {
        TVPScriptEngine=vm;
        if (name==u"startup.tjs") {
            vm->ExecScript(u"global.kmPartial = 0;");
            const auto bad=u"cases/startup.tjs";
            std::unique_ptr<iTJSTextReadStream> reader(TVPCreateTextStreamForRead(bad,ttstr()));
            ttstr text;
            assert(reader->Read(text,0)==1300 && text.GetLen()==604);
            bool rejected=false;
            try { TVPExecuteStorage(bad,nullptr,nullptr,false,u""); }
            catch (const std::runtime_error&) { rejected=true; }
            TJS::tTJSVariant value;
            vm->EvalExpression(u"global.kmPartial",&value);
            assert(rejected && value.AsInteger()==0);
        }
        TVPExecuteStorage(name.c_str(),nullptr,nullptr,false,u"");
    });
    TVPScriptEngine=nullptr;
    std::cout << "PASS: embedded NUL rejected before execution, valid startup still runs\n";
}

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
    TVPAddAutoPath(u"file://./test/data.xp3>system/");
    assert(TVPSearchPlacedPath(u"initialize.tjs")==TVPSearchPlacedPath(u"system/initialize.tjs"));
    assert(TVPSearchPlacedPath(u"startup.tjs")==u"file://./test/data.xp3>startup.tjs");
    struct Reset { ~Reset(){ TVPScriptEngine=nullptr; TVPRemoveAutoPath(u"file://./test/data.xp3>system/"); } } reset;
    runStorageVM([&](TJS::tTJS* vm,const std::u16string& name) {
        TVPScriptEngine=vm;
        if(name==u"startup.tjs") {
            // Match the device host's initial open before binary dispatch.
            countedText(TVPSearchPlacedPath(name.c_str()),u"")->Destruct();
        }
        TVPExecuteStorage(name.c_str(),nullptr,nullptr,false,u"");
    });
    assert(binaryOpens==2 && textOpens==3);
    assert(read(archive,u"startup.tjs")==linkedStartup);
    assert(read(archive,u"system/initialize.tjs")==linkedInit);
    exerciseText();
    // Subdirectory discovery in the index does not register a search path.
    assert(TVPGetPlacedPath(u"start.ks").IsEmpty());
    assert(TVPGetPlacedPath(u"title.ks").IsEmpty());
    TVPAddAutoPath(u"file://./test/data.xp3>story/");
    for (const auto* leaf : {u"start.ks", u"title.ks"}) {
        const auto expected = ttstr(u"file://./test/data.xp3>story/") + ttstr(leaf);
        assert(TVPSearchPlacedPath(leaf)==expected);
        Stream stream(TVPCreateStream(leaf));
        char data[5];
        assert(stream->GetSize()==sizeof(data));
        stream->ReadBuffer(data,sizeof(data));
        assert(std::equal(data, data + sizeof(data), leaf));
    }
    TVPRemoveAutoPath(u"file://./test/data.xp3>story/");
    assert(TVPGetPlacedPath(u"start.ks").IsEmpty());
    assert(TVPGetPlacedPath(u"title.ks").IsEmpty());
    std::cout << "PASS: both metadata variants, nested KS lookup before/during/after registration\n";
    std::cout << "PASS: linked empty/zlib index, unrelated size mismatch isolated, "
              << "native TVPExecuteStorage binary=2 text=3, packed="
              << packedSizes[0] << "/" << packedSizes[1] << "\n";
}

#ifdef KM_TEST_MOUNT_SIGNED
extern "C" KMVerifiedArchive* km_test_signed_fixture(const uint8_t*,size_t);
extern "C" KMVerifiedArchive* km_test_changed_mount(const uint8_t*,size_t);
using Handle = std::unique_ptr<KMVerifiedArchive,decltype(&km_verified_release)>;

extern "C" int32_t km_test_signed_set(const uint8_t*,size_t,const uint8_t*,size_t,
                                       KMVerifiedArchive**,size_t);

static void testSignedSet() {
    constexpr size_t count=12;
    KMVerifiedArchive* raw[count]={};
    assert(km_test_signed_set(linkedArchive.data(),linkedArchive.size(),
                             oldArchive.data(),oldArchive.size(),raw,count)==0);
    std::vector<Handle> handles;
    std::vector<ttstr> paths{path};
    std::vector<KMVerifiedXP3Scope::Input> inputs;
    for(size_t i=0;i<count;++i) {
        assert(raw[i]);
        handles.emplace_back(raw[i],km_verified_release);
        if(i) paths.push_back(ttstr(u"file://./test/data")+ttstr(tjs_int(i+1))+ttstr(u".xp3"));
        inputs.push_back({paths[i],raw[i]});
    }
    std::reverse(inputs.begin(),inputs.end());
    const auto opened=pathReads;
    auto denied=[&](auto f) {
        bool rejected=false;
        try { f(); } catch(const std::exception&) { rejected=true; }
        assert(rejected && pathReads==opened);
    };
    denied([&]{ KMVerifiedXP3Scope duplicate(std::vector<ttstr>{path,path}); });
    const ttstr second=paths[1]+ttstr(u">startup.tjs");
    for(int mode=0;mode<4;++mode) {
        KMVerifiedXP3Scope scope(paths);
        auto invalid=inputs;
        if(mode==0) invalid.pop_back();
        if(mode==1) invalid[0].name=invalid[1].name;
        if(mode==2) invalid[0].archive=invalid[1].archive;
        if(mode==3) invalid[0].archive=nullptr;
        denied([&]{ scope.AttachAll(invalid); });
        denied([&]{ scope.AttachAll(inputs); });
        denied([&]{ readStartup(); });
        denied([&]{ Stream f(TVPCreateStream(second)); });
    }
    {
        KMVerifiedXP3Scope scope(paths);
        denied([&]{ Stream f(TVPCreateStream(second)); });
        scope.AttachAll(inputs);
        for(size_t i=1;i<count;++i) {
            Mount other(TVPArchiveCache.Get(paths[i]));
            assert(read(*other,u"startup.tjs")==oldScript);
        }
        Stream sibling(TVPCreateStream(second));
        Bytes bytes(oldScript.size());
        sibling->ReadBuffer(bytes.data(),static_cast<tjs_uint>(bytes.size()));
        assert(bytes==oldScript);
        assert(readStartup()==linkedStartup);
        denied([&]{ Stream out(TVPCreateStream(paths[1],TJS_BS_WRITE)); });
        TVPClearStorageCaches();
        TVPClearArchiveCache();
        Mount main(TVPArchiveCache.Get(path));
        exerciseLinkedIndex(*static_cast<tTVPXP3Archive*>(main.get()));
        assert(pathReads==opened);
    }
    std::cout << "PASS: 12 imported signed archives, reversed bindings, distinct startup, native VM return\n";

    // A failed secondary index must not expose an already parsed main index.
    const uint8_t invalid[16]={};
    Handle malformed(km_test_signed_fixture(invalid,sizeof(invalid)),km_verified_release);
    assert(malformed);
    std::vector<ttstr> pair{path,paths[1]};
    {
        KMVerifiedXP3Scope scope(pair);
        denied([&]{ scope.AttachAll({{path,raw[0]},{paths[1],malformed.get()}}); });
        TVPClearArchiveCache();
        TVPClearStorageCaches();
        denied([&]{ readStartup(); });
        denied([&]{ Stream f(TVPCreateStream(second)); });
    }
    Handle changed(km_test_changed_mount(oldArchive.data(),oldArchive.size()),km_verified_release);
    assert(changed);
    {
        KMVerifiedXP3Scope scope(pair);
        scope.AttachAll({{path,raw[0]},{paths[1],changed.get()}});
        Stream warm(TVPCreateStream(u"startup.tjs"));
        Stream cursor(TVPCreateStream(path));
        uint8_t byte=0;
        assert(warm->Read(&byte,1)==1 && byte==linkedStartup[0]);
        assert(cursor->Read(&byte,1)==1);
        assert(km_verified_read(changed.get(),km_verified_length(changed.get())-1,&byte,1)==-18);
        denied([&]{ warm->Read(&byte,1); });
        denied([&]{ cursor->Read(&byte,1); });
        denied([&]{ readStartup(); });
        denied([&]{ Stream f(TVPCreateStream(second)); });
    }
    std::cout << "PASS: no partial attachment, companion failure stops cached and raw reads\n";
}

void testSignedMounts() {
    Handle signedLinked(km_test_signed_fixture(linkedArchive.data(),linkedArchive.size()),km_verified_release);
    assert(signedLinked);
    // Warm an ordinary, different archive under the very same name.
    backing=&oldArchive;
    assert(readStartup()==oldScript);
    const auto opens=pathReads;
    auto denied=[&](auto f) {
        bool rejected=false;
        try { f(); } catch(const std::exception&) { rejected=true; }
        assert(rejected && pathReads==opens);
    };
    {
        KMVerifiedXP3Scope scope(path);
        denied([&]{ readStartup(); });
        denied([&]{ Stream raw(TVPCreateStream(path)); });
        denied([&]{ KMVerifiedXP3Scope other(path); });
        scope.Attach(signedLinked.get());
        denied([&]{ scope.Attach(signedLinked.get()); });
        denied([&]{ Stream out(TVPCreateStream(path,TJS_BS_WRITE)); });
        Stream raw(TVPCreateStream(path));
        assert(raw->GetSize()==linkedArchive.size());
        Bytes bytes(linkedArchive.size());
        raw->ReadBuffer(bytes.data(),static_cast<tjs_uint>(bytes.size()));
        assert(bytes==linkedArchive);
        TVPClearArchiveCache();
        TVPClearStorageCaches();
#ifdef SHIORIKRKR
        TVPShioriStorageChanged(path);
#endif
        Mount verified(TVPArchiveCache.Get(path));
        exerciseLinkedIndex(*static_cast<tTVPXP3Archive*>(verified.get()));
        assert(pathReads==opens);
    }
    std::cout << "PASS: verified XP3 through native storage cache, path resolution, raw and member reads\n";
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
    {
        KMVerifiedXP3Scope scope(path);
        scope.Attach(bad.get());
        Stream warm(TVPCreateStream(u"startup.tjs"));
        uint8_t one=0;
        assert(warm->Read(&one,1)==1 && one==newScript.front());
        assert(km_verified_read(bad.get(),km_verified_length(bad.get())-1,&one,1)==-18);
        denied([&]{ warm->Read(&one,1); });
        denied([&]{ readStartup(); });
        denied([&]{ Stream raw(TVPCreateStream(path)); });
    }
    assert(read(*b,u"startup.tjs")==newScript);
    const uint8_t invalid[16] = {};
    Handle malformed(km_test_signed_fixture(invalid,sizeof(invalid)),km_verified_release);
    assert(malformed);
    {
        KMVerifiedXP3Scope scope(path);
        denied([&]{ scope.Attach(malformed.get()); });
        denied([&]{ scope.Attach(signedLinked.get()); });
        denied([&]{ readStartup(); });
        denied([&]{ Stream raw(TVPCreateStream(path)); });
    }
    assert(opens==pathReads);
    backing=nullptr;
    std::cout << "PASS: signed native XP3, no path reopen, warm and new readers honor shared failure\n";
}
#endif

int main() {
    TVPAllowExtractProtectedStorage = false;
    TVPSetCurrentDirectory(u"file://./test/data.xp3>");
    backing = &linkedArchive;
    {
        Mount linked(tTVPXP3Archive::Create(path));
        assert(linked);
        exerciseLinkedIndex(*static_cast<tTVPXP3Archive*>(linked.get()));
    }
    TVPClearXP3SegmentCache();
    TVPClearArchiveCache();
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
#ifdef SHIORIKRKR
    exerciseReplacement();
#endif
    backing=nullptr;
#ifdef KM_TEST_MOUNT_SIGNED
    testSignedMounts();
    testSignedSet();
#endif
    TVPClearXP3SegmentCache();
    TVPShutdownArchiveHandleCache();
    return 0;
}

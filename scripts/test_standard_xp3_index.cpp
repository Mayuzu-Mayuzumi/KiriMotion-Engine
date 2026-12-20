// SPDX-License-Identifier: MPL-2.0
// Synthetic index harness; no game files or extraction filters are used.
#include <algorithm>
#ifdef NDEBUG
#error "This fixture requires assertions"
#endif
#include <cassert>
#include <cstdio>
#include <memory>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include <zlib.h>
#ifdef KM_TEST_TJS
#include "test_startup_vm.h"
#endif
#ifdef KM_TEST_VERIFIED
#include "VerifiedArchive.h"
extern "C" KMVerifiedArchive *km_test_signed_fixture(const uint8_t *, size_t);
#ifdef KM_TEST_TJS
void readFromVerifiedTJS(const KMVerifiedArchive*, uint64_t, void*, size_t);
void testVerifiedCursors(const KMVerifiedArchive*);
#endif
#endif
using tjs_uint = uint32_t;
using tjs_uint8 = uint8_t;
using tjs_uint16 = uint16_t;
using tjs_uint32 = uint32_t;
using tjs_uint64 = uint64_t;
using tjs_int = int;
using tjs_int16 = int16_t;
using tjs_int32 = int32_t;
using tjs_int64 = int64_t;
using tjs_char = char16_t;
struct ttstr {
    std::u16string value;
    ttstr() = default;
    explicit ttstr(int) {}
    bool operator<(const ttstr& rhs) const { return value < rhs.value; }
};
constexpr int TVPReadError = 1, TVPUncompressionFailed = 2, TVPSpecifiedStorageHadBeenProtected = 3;
constexpr int TVP_XP3_INDEX_ENCODE_METHOD_MASK=7, TVP_XP3_INDEX_ENCODE_ZLIB=1,
              TVP_XP3_INDEX_ENCODE_RAW=0, TVP_XP3_INDEX_CONTINUE=128;
constexpr int TVP_XP3_SEGM_ENCODE_METHOD_MASK=7, TVP_XP3_SEGM_ENCODE_RAW=0,
              TVP_XP3_SEGM_ENCODE_ZLIB=1;
constexpr uint32_t TVP_XP3_FILE_PROTECTED=0x80000000u;
constexpr bool TVPAllowExtractProtectedStorage=false;
constexpr int TVPInfoTryingToReadXp3VirtualFileSystemInformationFrom=0, TVPInfoDoneWithContains=0;
constexpr const char16_t* TVPInfoFailed=u"failed";
template<class... T> ttstr TVPFormatMessage(T...) { return {}; }
template<class T> void TVPAddLog(T) {}
[[noreturn]] void TVPThrowExceptionMessage(int code) { throw std::runtime_error(std::to_string(code)); }
ttstr TVPStringFromBMPUnicode(const uint16_t* p, int len) {
    ttstr name;
    // Stub only; byte-wise copy avoids imposing host alignment on fixture names.
    const auto* bytes=reinterpret_cast<const uint8_t*>(p);
    for(int i=0;i<len;++i) name.value.push_back(static_cast<char16_t>(bytes[2*i] | (bytes[2*i+1]<<8)));
    return name;
}
struct tTJSBinaryStream {
#ifdef KM_TEST_VERIFIED
    const KMVerifiedArchive *verified = nullptr;
#endif
    std::vector<uint8_t> bytes;
    std::FILE* disk = nullptr; // borrowed from the test
    size_t pos=0;
    void SetPosition(uint64_t p) {
#ifdef KM_TEST_VERIFIED
        if (verified) { assert(p <= km_verified_length(verified)); pos = p; return; }
#endif
        if (disk) { assert(std::fseek(disk, p, SEEK_SET) == 0); return; }
        if(p>bytes.size()) TVPThrowExceptionMessage(TVPReadError);
        pos=static_cast<size_t>(p);
    }
    void ReadBuffer(void* dst, size_t count) {
#ifdef KM_TEST_VERIFIED
        if (verified) {
#ifdef KM_TEST_TJS
            readFromVerifiedTJS(verified,pos,dst,count);
#else
            if (km_verified_read(verified,pos,dst,count)) TVPThrowExceptionMessage(TVPReadError);
#endif
            pos += count;
            return;
        }
#endif
        if (disk) {
            if (std::fread(dst, 1, count, disk) != count) TVPThrowExceptionMessage(TVPReadError);
            return;
        }
        if(count>bytes.size()-pos) TVPThrowExceptionMessage(TVPReadError);
        if(count) std::memcpy(dst,bytes.data()+pos,count);
        pos+=count;
    }
    uint64_t ReadI64LE() {
        uint8_t b[8]; ReadBuffer(b,8); uint64_t v=0;
        for(unsigned i=0;i<8;++i) v|=uint64_t(b[i])<<(8*i);
        return v;
    }
};
bool TVPGetXP3ArchiveOffset(tTJSBinaryStream*, const ttstr&, uint64_t&, bool) {
    throw std::logic_error("header search outside index test");
}
struct tTVPXP3ArchiveSegment {
    uint64_t Start,Offset,OrgSize,ArcSize; bool IsCompressed;
};
struct tTVPXP3Archive {
    struct tArchiveItem {
        ttstr Name; uint32_t FileHash{},InfoFlags{}; uint64_t OrgSize{},ArcSize{};
        std::vector<tTVPXP3ArchiveSegment> Segments;
        bool operator<(const tArchiveItem& rhs) const { return Name<rhs.Name; }
    };
    int Count=0; ttstr ArchiveName;
    std::vector<tArchiveItem> ItemVector;
    void NormalizeInArchiveStorageName(ttstr&) {} // not under test
    void Init(tTJSBinaryStream*, int64_t, bool);
    static bool FindChunk(const uint8_t*, const uint8_t*, uint32_t&, uint32_t&);
    static int16_t ReadI16FromMem(const uint8_t*);
    static int32_t ReadI32FromMem(const uint8_t*);
    static int64_t ReadI64FromMem(const uint8_t*);
};
// @UPSTREAM_INIT@
// @UPSTREAM_HELPERS@

using Bytes=std::vector<uint8_t>;
void append(Bytes& b,const Bytes& part) { b.insert(b.end(),part.begin(),part.end()); }
void le(Bytes& b,uint64_t n,unsigned width) {
    for(unsigned i=0;i<width;++i) b.push_back(static_cast<uint8_t>(n>>(8*i)));
}
Bytes chunk(const char* tag,const Bytes& payload,uint64_t override_size=UINT64_MAX) {
    Bytes b(tag,tag+4); le(b,override_size==UINT64_MAX?payload.size():override_size,8); append(b,payload); return b;
}
Bytes entry(unsigned info_length=22, unsigned name_count=3, bool short_segment=false, bool short_hash=false, uint32_t flags=0) {
    Bytes info; le(info,flags,4); le(info,7,8); le(info,7,8); le(info,name_count,2);
    if(info_length==22) {
        for(char16_t ch:std::u16string(u"a.t")) le(info,ch,2);
    } else info.resize(info_length);
    Bytes seg; le(seg,0,4); le(seg,19,8); le(seg,7,8); le(seg,7,8);
    if(short_segment) seg.pop_back();
    Bytes hash; le(hash,123,short_hash?3:4);
    Bytes sub=chunk("info",info); append(sub,chunk("segm",seg)); append(sub,chunk("adlr",hash));
    return chunk("File",sub);
}
tTJSBinaryStream* archive(const Bytes& index,bool compressed=false,bool continues=false,
                          const Bytes& payload=Bytes(7)) {
    auto* st=new tTJSBinaryStream;
    st->bytes.resize(11,0); // signature recognition is not under test
    le(st->bytes,19 + payload.size(),8);
    append(st->bytes,payload);
    st->bytes.push_back(static_cast<uint8_t>((compressed?1:0)|(continues?128:0)));
    if(compressed) {
        unsigned long n=compressBound(index.size());
        Bytes z(n); assert(compress2(z.data(),&n,index.data(),index.size(),Z_BEST_SPEED)==Z_OK);
        z.resize(n); le(st->bytes,n,8); le(st->bytes,index.size(),8); append(st->bytes,z);
    } else {
        le(st->bytes,index.size(),8); append(st->bytes,index);
    }
    return st;
}
void good(bool compressed) {
    tTVPXP3Archive a; a.Init(archive(entry(),compressed),0,false);
    assert(a.Count==1 && a.ItemVector.size()==1);
    const auto& item=a.ItemVector[0];
    assert(item.Name.value==u"a.t" && item.OrgSize==7 && item.FileHash==123);
    assert(item.Segments.size()==1 && item.Segments[0].Start==19 && item.Segments[0].OrgSize==7);
}
namespace reader {
// @STREAM_READER@
}

void checkStartupIndex(bool compressed) {
    const std::u16string name = u"startup.tjs";
    const std::string script = "Debug.message(\"KM_INDEX_STREAM_READY\");\n";
    Bytes expected(script.begin(), script.end());
    expected.resize(1300, ' ');
    Bytes payload, segments;
    size_t logical = 0;
    size_t stored = 0;
    for(size_t length : {37, 1, 1262}) {
        const bool packed = length != 1;
        Bytes part(expected.begin() + logical, expected.begin() + logical + length);
        if(packed) {
            unsigned long size = compressBound(length);
            part.resize(size);
            assert(compress2(part.data(), &size, expected.data() + logical, length, 1) == Z_OK);
            part.resize(size);
        }
        payload.insert(payload.end(), 5, 0xff);
        le(segments, packed, 4);
        le(segments, 19 + payload.size(), 8);
        le(segments, length, 8);
        le(segments, part.size(), 8);
        append(payload, part);
        logical += length;
        stored += part.size();
    }
    Bytes info, hash;
    le(info, 0, 4);
    le(info, expected.size(), 8);
    le(info, stored, 8);
    le(info, name.size(), 2);
    for(auto ch : name) le(info, ch, 2);
    le(hash, adler32(1, expected.data(), expected.size()), 4);
    Bytes sub = chunk("info", info);
    append(sub, chunk("segm", segments));
    append(sub, chunk("adlr", hash));
    auto* stream = archive(chunk("File", sub), compressed, false, payload);
#ifdef KM_TEST_VERIFIED
    const uint8_t magic[] = {0x58,0x50,0x33,13,10,32,10,26,139,103,1};
    std::copy(std::begin(magic),std::end(magic),stream->bytes.begin());
    std::unique_ptr<KMVerifiedArchive,decltype(&km_verified_release)> handle(
        km_test_signed_fixture(stream->bytes.data(),stream->bytes.size()),km_verified_release);
    assert(handle);
    stream->verified = handle.get();
    stream->bytes.clear();
#else
    const Bytes bytes = stream->bytes; // Init owns and deletes the stream.
#endif
    tTVPXP3Archive parsed;
    parsed.Init(stream, 0, false);
    assert(parsed.ItemVector.size() == 1);
    const auto& item = parsed.ItemVector.front();
    assert(item.Name.value == name && item.OrgSize == expected.size());
    assert(item.ArcSize == stored && item.Segments.size() == 3);
    reader::tTJSBinaryStream file;
#ifdef KM_TEST_VERIFIED
    file.verified = handle.get();
#else
    file.bytes = bytes;
#endif
    reader::tTVPXP3Archive owner;
    owner.entry = "startup.tjs";
    owner.checksum = item.FileHash;
    std::vector<reader::tTVPXP3ArchiveSegment> segmentsForRead;
    for(const auto& segment : item.Segments) {
        segmentsForRead.push_back({segment.IsCompressed, segment.Start, segment.Offset,
                                   segment.OrgSize, segment.ArcSize});
    }
    reader::tTVPXP3ArchiveStream input(&owner, 0, &segmentsForRead, &file, item.OrgSize);
    Bytes result(item.OrgSize);
    reader::spdlog::reports.clear();
    assert(input.Read(result.data(), result.size()) == result.size());
    assert(result == expected);
#ifdef KM_TEST_VERIFIED
    std::cout<<"PASS: signed startup.tjs bytes and index, compressed="<<compressed<<"\n";
#endif
    assert(reader::spdlog::reports == std::vector<std::string>{"match"});
    assert(adler32(1, result.data(), result.size()) == item.FileHash);
}

Bytes makeEntry(Bytes& payload, const std::u16string& name, const Bytes& expected) {
    Bytes segments;
    size_t logical = 0;
    size_t stored = 0;
    for(size_t length : std::vector<size_t>{37, 1, expected.size()-38}) {
        const bool packed = length != 1;
        Bytes part(expected.begin() + logical, expected.begin() + logical + length);
        if(packed) {
            unsigned long size = compressBound(length);
            part.resize(size);
            assert(compress2(part.data(), &size, expected.data() + logical, length, 1) == Z_OK);
            part.resize(size);
        }
        payload.insert(payload.end(), 5, 0xff);
        le(segments, packed, 4);
        le(segments, 19 + payload.size(), 8);
        le(segments, length, 8);
        le(segments, part.size(), 8);
        append(payload, part);
        logical += length;
        stored += part.size();
    }
    Bytes info, hash;
    le(info, 0, 4);
    le(info, expected.size(), 8);
    le(info, stored, 8);
    le(info, name.size(), 2);
    for(auto ch : name) le(info, ch, 2);
    le(hash, adler32(1, expected.data(), expected.size()), 4);
    Bytes sub = chunk("info", info);
    append(sub, chunk("segm", segments));
    append(sub, chunk("adlr", hash));
    return chunk("File", sub);
}

void checkPairedIndex(bool compressed, bool useDisk, bool runScripts = false) {
    Bytes index, payload;
    const std::u16string names[] = {u"startup.tjs",u"system/initialize.tjs"};
    Bytes expected[] = {Bytes(1300, 'A'), Bytes(27180, 'B')};
    for (auto& data : expected)
        for (size_t j=0; j<data.size(); ++j) data[j] += j%26;
    if (runScripts) {
        const std::string sources[] = {
            "global.kmResult = 6; Scripts.execStorage(\"system/initialize.tjs\"); global.kmResult += 1;\n",
            "global.kmResult *= 7;\n"
        };
        for (int i : {0,1}) {
            std::fill(expected[i].begin(), expected[i].end(), ' ');
            std::copy(sources[i].begin(), sources[i].end(), expected[i].begin());
        }
    }
    append(index,makeEntry(payload,names[1],expected[1]));
    for (int i=0;i<3218;++i) {
        auto n=std::to_string(i);
        append(index,makeEntry(payload,u"file/"+std::u16string(n.begin(),n.end()),Bytes(42, i%251)));
    }
    append(index,makeEntry(payload,names[0],expected[0]));
    auto* stream=archive(index,compressed,false,payload);
    reader::tTJSBinaryStream file;
    std::unique_ptr<std::FILE, int (*)(std::FILE*)> backing(
        useDisk ? std::tmpfile() : nullptr, &std::fclose);
#ifdef KM_TEST_VERIFIED
    std::unique_ptr<KMVerifiedArchive,decltype(&km_verified_release)> signedInput(
        nullptr,km_verified_release);
    if (runScripts) {
        const uint8_t magic[] = {0x58,0x50,0x33,13,10,32,10,26,139,103,1};
        std::copy(std::begin(magic),std::end(magic),stream->bytes.begin());
        signedInput.reset(km_test_signed_fixture(stream->bytes.data(),stream->bytes.size()));
        assert(signedInput);
#ifdef KM_TEST_TJS
        testVerifiedCursors(signedInput.get());
        std::cout << "PASS: signed archive TJS2 cursors, seek, EOF and write rejection\n";
#endif
        stream->verified = file.verified = signedInput.get();
        stream->bytes.clear();
    } else
#endif
    if (useDisk) {
        assert(backing);
        auto* fp = backing.get();
        const auto& bytes = stream->bytes;
        assert(std::fwrite(bytes.data(), 1, bytes.size(), fp) == bytes.size());
        assert(std::fflush(fp) == 0);
        std::rewind(fp);
        stream->disk = file.disk = fp;
        stream->bytes.clear();
    } else {
        file.bytes=stream->bytes;
    }
    tTVPXP3Archive parsed;
    parsed.Init(stream,0,false);
    assert(parsed.Count==3220 && parsed.ItemVector.size()==3220);
    auto readItem = [&](const std::u16string& name) {
        const int i = name == names[0] ? 0 : 1;
        assert(name == names[i]);
        auto it=std::find_if(parsed.ItemVector.begin(),parsed.ItemVector.end(),
            [&](const auto& item){return item.Name.value==names[i];});
        assert(it!=parsed.ItemVector.end());
        const auto& item=*it;
        assert(item.OrgSize==expected[i].size() && item.Segments.size()==3);
        reader::tTVPXP3Archive owner;
        owner.entry = i ? "system/initialize.tjs" : "startup.tjs";
        owner.checksum = item.FileHash;
        std::vector<reader::tTVPXP3ArchiveSegment> segmentsForRead;
        for(const auto& segment : item.Segments) {
            segmentsForRead.push_back({segment.IsCompressed, segment.Start, segment.Offset,
                                       segment.OrgSize, segment.ArcSize});
        }
        reader::tTVPXP3ArchiveStream input(&owner, int(it-parsed.ItemVector.begin()), &segmentsForRead, &file, item.OrgSize);
        Bytes result(item.OrgSize);
        assert(input.Read(result.data(),12)==12);
        assert(input.Seek(0,reader::TJS_BS_SEEK_SET)==0);
        reader::spdlog::reports.clear();
        assert(input.Read(result.data(), result.size()) == result.size());
        assert(result == expected[i]);
        assert(reader::spdlog::reports == std::vector<std::string>{"match"});
        assert(adler32(1, result.data(), result.size()) == item.FileHash);
        return result;
    };
#ifdef KM_TEST_TJS
    if (runScripts) {
        runStartupVM(readItem);
        std::cout << "PASS: VM read both members, compressed index=" << compressed << "\n";
        return;
    }
#endif
    for (int i : {0,1,0}) readItem(names[i]);
    std::cout<<"PASS: 3220 entries, startup/init/startup, compressed index="<<compressed<<", disk="<<useDisk<<"\n";

}

void good_continuation() {
    auto* st=archive(entry(),false,true);
    const auto idx=entry();
    le(st->bytes,st->bytes.size()+8,8);
    st->bytes.push_back(0);
    le(st->bytes,idx.size(),8);
    append(st->bytes,idx);
    tTVPXP3Archive a; a.Init(st,0,false);
    assert(a.Count==2 && a.ItemVector.size()==2);
}
void bad(const Bytes& b,bool continues=false) {
    tTVPXP3Archive a;
    try { a.Init(archive(b,false,continues),0,false); }
    catch(const std::runtime_error& e) { assert(std::string(e.what())=="1"); return; }
    throw std::logic_error("malformed index accepted");
}
// Synthetic flag only. Exercise the parser with the harness rejection policy.
void checkDeniedEntry(bool compressed) {
    tTVPXP3Archive parsed;
    auto index = entry(22, 3, false, false, TVP_XP3_FILE_PROTECTED);
    try {
        parsed.Init(archive(index, compressed), 0, false);
    } catch (const std::runtime_error& error) {
        assert(std::string(error.what()) == std::to_string(TVPSpecifiedStorageHadBeenProtected));
        assert(parsed.ItemVector.empty());
        return;
    }
    throw std::logic_error("restricted entry accepted");
}
int main() {
    checkDeniedEntry(false);
    checkDeniedEntry(true);
    std::cout << "PASS: policy rejected flagged entries in both index formats\n";
    for(bool disk : {false, true}) {
        checkPairedIndex(false, disk);
        checkPairedIndex(true, disk);
    }
#ifdef KM_TEST_TJS
    for (bool compressed : {false,true}) checkPairedIndex(compressed,false,true);
#endif
    checkStartupIndex(false);
    checkStartupIndex(true);
    good(false); good(true); good_continuation();
    bad({'F','i','l'}); // partial header
    bad(chunk("File",{},100)); // child extends past parent
    bad(chunk("File",{},0x100000000ULL)); // length exceeds 32-bit type
    bad(entry(21)); // truncated fixed info fields
    bad(entry(22,20)); // name exceeds info payload
    bad(entry(22,0xffff)); // negative name length
    bad(entry(22,3,true)); // incomplete segment record
    bad(entry(22,3,false,true)); // short hash
    bad(entry(),true); // missing continuation pointer
    std::cout<<"PASS: 5 valid index variants; 9 malformed-index rejections\n";
}

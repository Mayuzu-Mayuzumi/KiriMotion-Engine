// SPDX-License-Identifier: MPL-2.0
// Compile separately from the minimal XP3 parser harness to avoid colliding
// with the harness's platform stubs. Use the actual TJS2 stream base class.
#include "VerifiedTJSStream.h"
#ifdef NDEBUG
#error "This fixture requires assertions"
#endif
#include <cassert>
#include <limits>
#include <memory>
#include <vector>
#include <iostream>

extern "C" KMVerifiedArchive* km_test_large_fixture(int32_t);

static void testLargeRead(bool changed) {
    std::unique_ptr<KMVerifiedArchive,decltype(&km_verified_release)> input(
        km_test_large_fixture(changed),km_verified_release);
    assert(input);
    KMVerifiedTJSStream stream(input.get());
    std::vector<uint8_t> result(8388609,0);
    if (!changed) {
        assert(stream.Read(result.data(),result.size()) == result.size());
        assert(stream.GetPosition() == result.size());
        assert(std::all_of(result.begin(),result.end(),[](auto b){ return b == 0x55; }));
        return;
    }
    // Only the verified first slice was delivered before the second failed.
    // A failure before the first slice must not pass as a rollback.
    std::fill(result.begin(),result.end(),0xa5);
    bool rejected=false;
    try { stream.Read(result.data(),result.size()); }
    catch (const std::runtime_error&) { rejected=true; }
    assert(rejected && stream.GetPosition() == 0);
    assert(std::all_of(result.begin(),result.end()-1,[](auto b){ return b == 0; }));
    assert(result.back() == 0xa5);
    rejected=false;
    try { stream.Read(result.data(),1); }
    catch (const std::runtime_error&) { rejected=true; }
    assert(rejected);
    // Even opening a fresh TJS2 cursor on the same handle cannot resume.
    KMVerifiedTJSStream reopened(input.get());
    rejected=false;
    try { reopened.Read(result.data(),1); }
    catch (const std::runtime_error&) { rejected=true; }
    assert(rejected && !result[0]);
}

void readFromVerifiedTJS(const KMVerifiedArchive* handle, uint64_t offset,
                         void* dest, size_t count) {
    KMVerifiedTJSStream stream(handle);
    TJS::tTJSBinaryStream& base = stream;
    if (count > std::numeric_limits<tjs_uint>::max()) throw std::length_error("read");
    base.SetPosition(offset);
    base.ReadBuffer(dest,static_cast<tjs_uint>(count));
    assert(base.GetPosition() == offset + count);
}

void testVerifiedCursors(const KMVerifiedArchive* handle) {
    KMVerifiedTJSStream a(handle), b(handle);
    const auto size = a.GetSize();
    assert(size >= 11);
    assert(a.ReadI32LE() == 0x0d335058);
    assert(b.GetPosition() == 0 && a.GetPosition() == 4);
    assert(a.Seek(std::numeric_limits<tjs_int64>::min(),TJS_BS_SEEK_CUR)==4);
    assert(a.Seek(std::numeric_limits<tjs_int64>::max(),TJS_BS_SEEK_END)==4);
    assert(a.Seek(-1,TJS_BS_SEEK_END)==size-1);
    unsigned char last[2] = {};
    assert(a.Read(last,2)==1 && a.Read(last,1)==0);
    assert(b.Write(last,1)==0 && b.GetPosition()==0);
    bool denied=false;
    try { b.SetEndOfStorage(); } catch (const std::runtime_error&) { denied=true; }
    assert(denied);
    static bool tested=false;
    if (!tested) {
        testLargeRead(false);
        testLargeRead(true);
        tested=true;
        std::cout << "PASS: multi-read and prefix rollback and shared rejection on late mutation\n";
    }
}

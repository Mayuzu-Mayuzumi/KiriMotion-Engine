// SPDX-License-Identifier: MPL-2.0
#ifndef KM_VERIFIED_TJS_STREAM_H
#define KM_VERIFIED_TJS_STREAM_H
#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <cstring>
#include <stdexcept>
#include "tjsCommHead.h"
#include "VerifiedArchive.h"

// One cursor per archive open, including reopens by the XP3 member reader.
// The linked host must keep the verified handle alive until all cursors are
// gone and the runtime's caches are closed. No path or alternate data source.
class KMVerifiedTJSStream final : public TJS::tTJSBinaryStream {
    const KMVerifiedArchive* const archive;
    const tjs_uint64 length;
    void (*const checkSet)();
    tjs_uint64 position = 0;
    bool failed = false;
public:
    explicit KMVerifiedTJSStream(const KMVerifiedArchive* verified, void (*check)() = nullptr)
        : archive(verified), length(verified ? km_verified_length(verified) : 0), checkSet(check) {
        if (!length) throw std::invalid_argument("Missing verified archive");
    }

    tjs_uint64 GetSize() override { return length; }

    tjs_uint64 Seek(tjs_int64 delta, tjs_int origin) override {
        tjs_uint64 base;
        switch (origin) {
        case TJS_BS_SEEK_SET: base = 0; break;
        case TJS_BS_SEEK_CUR: base = position; break;
        case TJS_BS_SEEK_END: base = length; break;
        default: return position;
        }
        if (delta < 0) {
            const tjs_uint64 n = static_cast<tjs_uint64>(-(delta + 1)) + 1;
            if (n <= base) position = base - n;
        } else if (static_cast<tjs_uint64>(delta) <= length - base) {
            position = base + static_cast<tjs_uint64>(delta);
        }
        return position;
    }

    tjs_uint Read(void* dst, tjs_uint requested) override {
        if (checkSet) checkSet();
        if (failed) throw std::runtime_error("Verified archive stream invalidated");
        const auto size = static_cast<tjs_uint>(std::min<tjs_uint64>(requested, length - position));
        if (size && !dst) throw std::invalid_argument("Missing destination");
        auto* bytes = static_cast<unsigned char*>(dst);
        tjs_uint copied = 0;
        while (copied < size) {
            const auto n = std::min<tjs_uint>(8388608, size - copied);
            if (km_verified_read(archive, position + copied, bytes + copied, n)) {
                failed = true;
                if (copied) std::memset(dst, 0, copied);
                throw std::runtime_error("Verified archive read failed");
            }
            copied += n;
        }
        position += size;
        return size;
    }

    tjs_uint Write(const void*, tjs_uint) override { return 0; }
    void SetEndOfStorage() override { throw std::runtime_error("Read-only archive"); }
};
#endif

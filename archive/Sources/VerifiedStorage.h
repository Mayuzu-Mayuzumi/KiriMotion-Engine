// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "XP3Archive.h"
#include "VerifiedTJSStream.h"

// One already-authorized host session. Construct on the engine thread after
// media registration, before project discovery or any script. Attach only
// after the host has checked all original signatures and authorization.
// Quiesce all readers and release streams BEFORE destruction, then release
// the verified handle. No script bindings. Abort the session on any error.
//
// This routes the exact normalized virtual archive path. The host must
// restrict its file medium to authorized paths and deny alternate aliases.
// Other archives, loose files and game authentication remain host duties.
class KMVerifiedXP3Scope final {
    static KMVerifiedXP3Scope* current;
    static void ResetCaches();
    static KMVerifiedXP3Scope* Lookup(const ttstr& canonical);
    const ttstr name;
    const KMVerifiedArchive* input = nullptr;
    tTVPArchive* mount = nullptr;
    bool attempted = false;
public:
    explicit KMVerifiedXP3Scope(const ttstr& canonical) : name(canonical) {
        if (current || name.IsEmpty() || TJS_strchr(name.c_str(), TVPArchiveDelimiter) ||
            name != TVPNormalizeStorageName(name))
            throw std::invalid_argument("Invalid verified XP3 session");
        ResetCaches();
        current = this;
    }
    KMVerifiedXP3Scope(const KMVerifiedXP3Scope&) = delete;
    KMVerifiedXP3Scope& operator=(const KMVerifiedXP3Scope&) = delete;

    void Attach(const KMVerifiedArchive* verified) {
        if (attempted) throw std::logic_error("Duplicate verified XP3 mount");
        attempted = true;
        // Keep the path reserved even when parsing fails. Never retry it
        // through an ordinary file, even after a cache flush.
        mount = tTVPXP3Archive::KMOpenVerified(name, verified);
        input = verified;
    }
    ~KMVerifiedXP3Scope() {
        ResetCaches();
        if (mount) mount->Release();
        current = nullptr;
    }

    // Called by the native storage layer under its stream lock.
    // Only unrelated names may fall through to ordinary path handling.
    static bool Contains(const ttstr& canonical) { return Lookup(canonical) != nullptr; }
    static tTVPArchive* Acquire(const ttstr& canonical) {
        auto* scope = Lookup(canonical);
        if (!scope) return nullptr;
        scope->mount->AddRef();
        return scope->mount;
    }
    static tTJSBinaryStream* OpenRead(const ttstr& canonical) {
        auto* scope = Lookup(canonical);
        return scope ? new KMVerifiedTJSStream(scope->input) : nullptr;
    }
};

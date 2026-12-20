// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "XP3Archive.h"
#include "VerifiedTJSStream.h"
#include <vector>

// One authorized session. Reserve every required normalized path on the
// engine thread before project discovery. The host authenticates the game,
// binds each expected filename to its original verified handle, and denies
// alternate aliases via its file medium. No automatic directory discovery.
// Quiesce all readers before scope destruction, then release the handles.
class KMVerifiedXP3Scope final {
    struct Binding {
        ttstr name;
        const KMVerifiedArchive* input = nullptr;
        tTVPArchive* mount = nullptr;
    };
    std::vector<Binding> entries;
    bool attempted = false, ready = false;
    static KMVerifiedXP3Scope* current;
    static void ResetCaches();

    Binding* Find(const ttstr& name) {
        for (auto& entry : entries)
            if (entry.name == name) return &entry;
        return nullptr;
    }
    static void CheckSet() {
        if (!current || !current->ready)
            throw std::runtime_error("Verified XP3 set unavailable");
        // A handle's failure is permanent. Check even warm member streams.
        for (const auto& entry : current->entries)
            if (km_verified_status(entry.input))
                throw std::runtime_error("Verified XP3 set invalidated");
    }
    static Binding* Lookup(const ttstr& name) {
        auto* binding = current ? current->Find(name) : nullptr;
        if (binding) CheckSet();
        return binding;
    }
public:
    struct Input { ttstr name; const KMVerifiedArchive* archive; };

    explicit KMVerifiedXP3Scope(const std::vector<ttstr>& paths) {
        if (current || paths.empty())
            throw std::invalid_argument("Invalid verified XP3 session");
        entries.reserve(paths.size());
        for (const auto& name : paths) {
            if (name.IsEmpty() || TJS_strchr(name.c_str(), TVPArchiveDelimiter) ||
                name != TVPNormalizeStorageName(name) || Find(name))
                throw std::invalid_argument("Invalid or repeated XP3 path");
            entries.push_back({name});
        }
        ResetCaches();
        current = this;
    }
    explicit KMVerifiedXP3Scope(const ttstr& name)
        : KMVerifiedXP3Scope(std::vector<ttstr>{name}) {}
    KMVerifiedXP3Scope(const KMVerifiedXP3Scope&) = delete;
    KMVerifiedXP3Scope& operator=(const KMVerifiedXP3Scope&) = delete;

    // Do not publish a partial set or retry a failed attach via ordinary
    // files. Resolve associations by name, independent of input order.
    void AttachAll(const std::vector<Input>& inputs) {
        if (attempted) throw std::logic_error("Duplicate verified XP3 mount");
        attempted = true;
        if (inputs.size() != entries.size())
            throw std::invalid_argument("Incomplete verified XP3 set");
        for (const auto& input : inputs) {
            auto* slot = Find(input.name);
            if (!slot || slot->input || !input.archive || km_verified_status(input.archive))
                throw std::invalid_argument("Invalid verified XP3 binding");
            for (const auto& other : entries)
                if (other.input == input.archive)
                    throw std::invalid_argument("Repeated verified XP3 handle");
            slot->input = input.archive;
        }
        for (auto& entry : entries)
            entry.mount = tTVPXP3Archive::KMOpenVerified(entry.name, entry.input, CheckSet);
        ready = true;
    }
    void Attach(const KMVerifiedArchive* verified) {
        AttachAll({{entries.front().name, verified}});
    }
    ~KMVerifiedXP3Scope() {
        ResetCaches();
        for (auto& entry : entries)
            if (entry.mount) entry.mount->Release();
        current = nullptr;
    }

    // Only unrelated names may fall through to ordinary path handling.
    static bool Contains(const ttstr& canonical) { return Lookup(canonical) != nullptr; }
    static tTVPArchive* Acquire(const ttstr& canonical) {
        auto* entry = Lookup(canonical);
        if (!entry) return nullptr;
        entry->mount->AddRef();
        return entry->mount;
    }
    static tTJSBinaryStream* OpenRead(const ttstr& canonical) {
        auto* entry = Lookup(canonical);
        return entry ? new KMVerifiedTJSStream(entry->input, CheckSet) : nullptr;
    }
};

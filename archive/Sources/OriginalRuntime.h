// SPDX-License-Identifier: MPL-2.0
#ifndef KM_ORIGINAL_RUNTIME_H
#define KM_ORIGINAL_RUNTIME_H

#include "shiorikrkr.h"
#include "VerifiedArchive.h"

// Optional signed set, configured only by the statically linked adapter.
// Specify trusted basenames in order, starting with data.xp3. All signatures
// must use the adapter's pinned key. The session owns all handles through
// stop(). Enforce original game authentication and authorized path bindings
// before use, then attach the whole set with KMVerifiedXP3Scope::AttachAll.
// As with start_signed, quiesce readers on error and catch errors inside C++.
typedef struct {
    const char *const *names;
    size_t count;
    int (*start)(const char *, const char *, const char *, shiorikrkr_log_fn,
                 KMVerifiedArchive *const *, size_t);
} KMSignedSetRuntime;

// Only an app-linked adapter may implement this API. Never load game DLLs.
// Probe without executing the game. Return 1 if supported, 0 if unrelated,
// or a negative error on failure. Verification failures must never return 0.
typedef struct {
    int (*supports)(const char *source, const char *executable);
    // Keep source read-only. Use saves for writes. Preserve original signature
    // and authentication checks. Copy borrowed strings before returning.
    // Zero means started. On error the adapter must release partial state.
    int (*start)(const char *source, const char *executable, const char *saves,
                 shiorikrkr_log_fn log);
    int (*tick)(void);
    int (*frame)(shiorikrkr_frame_t *frame);
    void (*pointer)(int32_t phase, float x, float y, int32_t button);
    void (*stop)(void);
    // Signed path: pin a publisher PKCS#1 public key in the linked adapter.
    // Never treat a key supplied by the game folder as trusted. The archive
    // remains valid through stop(). A failed start must quiesce all readers.
    // Use this handle for all data.xp3 reads. Verify other files and enforce
    // all original authorization before game execution. Do not retry on error.
    // After authorization, hosts built with bind_xp3_streams.py --verified
    // can call tTVPXP3Archive::KMOpenVerified(name, handle). Use this mount
    // for the entire session. Release streams and the mount before stop
    // returns. Catch stream errors inside the host, never across C.
    int (*start_signed)(const char *, const char *, const char *, shiorikrkr_log_fn,
                        const KMVerifiedArchive *);
    const uint8_t *publisher_key;
    size_t publisher_key_size;
    // Takes precedence over both older entry points. No fallback on failure.
    const KMSignedSetRuntime *signed_set;
} KMOriginalRuntime;

#ifdef KM_ORIGINAL_RUNTIME
#ifdef __cplusplus
extern "C" {
#endif
extern const KMOriginalRuntime km_original_runtime;
#ifdef __cplusplus
}
#endif
#endif
#endif

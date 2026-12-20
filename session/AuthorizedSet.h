// SPDX-License-Identifier: MPL-2.0
#ifndef KM_AUTHORIZED_SET_H
#define KM_AUTHORIZED_SET_H
#include "VerifiedArchive.h"
// Supplied by the linked runtime only. Must bind the verified handles to
// authorized names and edition, enforce the original entitlement policy,
// and return exactly 1 for success. Never execute scripts during this check.
// Finish all reads before returning; keep authorization valid through start.
typedef int (*KMSetAuthorization)(const char *, const char *, const char *const *,
                                 KMVerifiedArchive *const *, size_t);
static inline int km_authorize_verified_set(KMSetAuthorization authorize,
    const char *source, const char *exe, const char *const *names,
    KMVerifiedArchive *const *handles, size_t count) {
    if (!authorize || !source || !exe || !names || !handles || !count) return -10;
    for (size_t i=0;i<count;i++) {
        if (!names[i] || !handles[i]) return -16;
        int status=km_verified_status(handles[i]);
        if (status) return status;
    }
    if (authorize(source,exe,names,handles,count)!=1) return -19;
    for (size_t i=0;i<count;i++) {
        int status=km_verified_status(handles[i]);
        if (status) return status;
    }
    return 0;
}
#endif

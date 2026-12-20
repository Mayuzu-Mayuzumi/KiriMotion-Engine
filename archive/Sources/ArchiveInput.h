// SPDX-License-Identifier: MPL-2.0
#ifndef KM_ARCHIVE_INPUT_H
#define KM_ARCHIVE_INPUT_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

// Borrowed during a linked runtime's start call. Bytes are untrusted until
// the runtime verifies the original signatures and authentication policy.
typedef struct {
    int fd;
    uint64_t length;
} KMArchiveFile;
typedef struct {
    KMArchiveFile archive, signature;
} KMArchiveInput;

// Borrow a pinned game directory descriptor. The name is a single XP3
// filename selected by the linked host. Opening the pair does not verify it.
int km_archive_open_at(KMArchiveInput *input, int directory, const char *name);
int km_archive_open(KMArchiveInput *input, const char *root);
int km_archive_read(const KMArchiveFile *file, uint64_t offset, void *dst, size_t count);
void km_archive_close(KMArchiveInput *input);
#ifdef __cplusplus
}
#endif
#endif

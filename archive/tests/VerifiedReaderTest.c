// SPDX-License-Identifier: MPL-2.0
#include "VerifiedReaderTest.h"
#include "VerifiedArchive.h"
#include <assert.h>
#include <string.h>

void *test_open(const char *root, const uint8_t *key, size_t n, int expected) {
    KMArchiveInput input;
    assert(!km_archive_open(&input,root));
    KMVerifiedArchive *stream = NULL;
    int result = km_verified_open(&input,key,n,&stream);
    km_archive_close(&input);
    assert(result == expected);
    assert((stream != NULL) == (result == 0));
    return stream;
}

// Read past the last block boundary after the original descriptors have closed.
void test_read(void *stream, int changed) {
    assert(km_verified_status(NULL) == -16);
    assert(km_verified_status(stream) == 0);
    uint64_t length = km_verified_length(stream);
    assert(length == 1048583);
    assert(!km_verified_read(stream,length,NULL,0));
    unsigned char buf[16];
    memset(buf,0,sizeof buf);
    assert(km_verified_read(stream,UINT64_MAX,buf,2) == -17);
    assert(km_verified_read(stream,length,buf,1) == -17);
    assert(km_verified_read(stream,0,buf,8388609) == -17);
    int result = km_verified_read(stream,length-sizeof buf,buf,sizeof buf);
    assert(result == (changed ? -18 : 0));
    assert(km_verified_status(stream) == result);
    for (size_t i=0; i<sizeof buf; i++) assert(buf[i] == (changed ? 0 : 'A'));
    if (changed) {
        // A different cursor reading an unchanged block must fail as well.
        memset(buf,0x5a,sizeof buf);
        assert(km_verified_read(stream,0,buf,sizeof buf) == -18);
        for (size_t i=0; i<sizeof buf; i++) assert(buf[i] == 0x5a);
        km_verified_release(stream);
    }
}

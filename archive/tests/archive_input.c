// SPDX-License-Identifier: MPL-2.0
#include "ArchiveInput.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int main(void) {
    char tmp[]="/tmp/km-input-XXXXXX";
    assert(mkdtemp(tmp) && !chdir(tmp));
    KMArchiveInput input;
    int f=open("data.xp3",O_CREAT|O_RDWR,0600);
    assert(f>=0 && write(f,"TEST",4)==4);
    assert(km_archive_open(&input,".")==ENOENT && input.archive.fd==-1);
    assert(!symlink("data.xp3","data.xp3.sig"));
    assert(km_archive_open(&input,".")!=0);
    assert(!unlink("data.xp3.sig"));
    int sig=open("data.xp3.sig",O_CREAT|O_RDWR,0600);
    assert(sig>=0 && km_archive_open(&input,".")==EINVAL);
    assert(write(sig,"SIG",3)==3);
    const off_t end=((off_t)1<<32)+128;
    assert(pwrite(f,"XYZ",3,end)==3);
    assert(!km_archive_open(&input,"."));
    assert(!rename("data.xp3","old") && !symlink("data.xp3.sig","data.xp3"));
    unsigned char b[70000];
    assert(!km_archive_read(&input.archive,end,b,3) && !memcmp(b,"XYZ",3));
    assert(!km_archive_read(&input.archive,0,b,sizeof b) && !memcmp(b,"TEST",4));
    assert(km_archive_read(&input.archive,UINT64_MAX,b,1)==EINVAL);
    assert(km_archive_read(&input.archive,end,b,4)==EINVAL);
    assert(!km_archive_read(&input.archive,end+3,NULL,0));
    assert(write(input.archive.fd,"!",1)==-1 && errno==EBADF);
    assert(!ftruncate(f,2) && km_archive_read(&input.archive,0,b,4)==EIO);
    km_archive_close(&input);
    assert(km_archive_read(&input.archive,0,b,1)==EBADF);
    assert(km_archive_open(&input,".")!=0);
    close(f); close(sig);
    assert(!unlink("old") && !unlink("data.xp3") && !unlink("data.xp3.sig"));
    assert(!chdir("/") && !rmdir(tmp));
    puts("PASS: read-only pair, identity, large offsets, bounds, short read, cleanup");
}

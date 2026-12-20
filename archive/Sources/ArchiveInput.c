// SPDX-License-Identifier: MPL-2.0
#include "ArchiveInput.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

void km_archive_close(KMArchiveInput *input) {
    if (input->archive.fd >= 0) close(input->archive.fd);
    if (input->signature.fd >= 0) close(input->signature.fd);
    *input = (KMArchiveInput){{-1,0},{-1,0}};
}

static int member(int dir, const char *name, KMArchiveFile *file) {
    file->fd = openat(dir,name,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if (file->fd < 0) return errno;
    struct stat st;
    if (fstat(file->fd,&st)) return errno;
    if (!S_ISREG(st.st_mode) || st.st_size <= 0) return EINVAL;
    file->length = (uint64_t)st.st_size;
    return 0;
}

int km_archive_open(KMArchiveInput *input, const char *root) {
    *input = (KMArchiveInput){{-1,0},{-1,0}};
    int dir = open(root,O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
    if (dir < 0) return errno;
    int err = member(dir,"data.xp3",&input->archive);
    if (!err) err = member(dir,"data.xp3.sig",&input->signature);
    close(dir);
    if (err) km_archive_close(input);
    return err;
}

// Exact positional I/O. Never consume the destination on a nonzero return.
int km_archive_read(const KMArchiveFile *file,uint64_t offset,void *dst,size_t count) {
    if (file->fd < 0) return EBADF;
    if (offset > file->length || count > file->length-offset || (!dst && count)) return EINVAL;
    unsigned char *p = dst;
    while (count) {
        size_t step = count > 65536 ? 65536 : count;
        ssize_t got = pread(file->fd,p,step,(off_t)offset);
        if (got < 0 && errno == EINTR) continue;
        if (got < 0) return errno;
        if (!got) return EIO;
        p += got;
        offset += got;
        count -= got;
    }
    return 0;
}

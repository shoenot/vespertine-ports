#ifndef VESPERTINE_COMPAT_SYS_MOUNT_H
#define VESPERTINE_COMPAT_SYS_MOUNT_H

#include <errno.h>
#include <limits.h>
#include <sys/statvfs.h>

/* only what openbsd tools read. vespertine has no mount table to report. */
struct statfs {
        unsigned long f_iosize;
        char f_mntonname[PATH_MAX];
};

static inline int
statfs(const char *path, struct statfs *buf)
{
        (void)path;
        (void)buf;
        errno = ENOSYS;
        return -1;
}

static inline int
fstatfs(int fd, struct statfs *buf)
{
        struct statvfs vfs;
        if (fstatvfs(fd, &vfs) == -1)
                return -1;
        buf->f_iosize = vfs.f_bsize;
        buf->f_mntonname[0] = '\0';
        return 0;
}


#endif

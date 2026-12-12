#ifndef VESPERTINE_COMPAT_SYS_MOUNT_H
#define VESPERTINE_COMPAT_SYS_MOUNT_H

#include <errno.h>
#include <limits.h>

/* only what openbsd tools read. vespertine has no mount table to report. */
struct statfs {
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

#endif

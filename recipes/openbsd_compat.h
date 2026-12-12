#ifndef VESPERTINE_OPENBSD_COMPAT_H
#define VESPERTINE_OPENBSD_COMPAT_H

#include <sys/types.h>
#include <sys/sysmacros.h>      /* OpenBSD gets major/minor from sys/types.h */
#include <string.h>
#include <sys/param.h>        /* howmany, MIN, MAX, ... */
#include <sys/sysmacros.h>    /* major, minor */
#include <errno.h>
#include <sys/stat.h>

#ifndef S_ISTXT
#define S_ISTXT S_ISVTX         /* BSD name for the sticky bit */
#endif

#ifndef __BEGIN_DECLS
# ifdef __cplusplus
#  define __BEGIN_DECLS extern "C" {
#  define __END_DECLS   }
# else
#  define __BEGIN_DECLS
#  define __END_DECLS
# endif
#endif


/* No file flags on Vespertine: clearing them succeeds, setting them doesn't. */
static inline int
fchflags(int fd, unsigned int flags)
{
        (void)fd;
        if (flags) { errno = EOPNOTSUPP; return -1; }
        return 0;
}

static inline int
chflagsat(int dirfd, const char *path, unsigned int flags, int atflags)
{
        (void)dirfd; (void)path; (void)atflags;
        if (flags) { errno = EOPNOTSUPP; return -1; }
        return 0;
}

extern char *__progname;        /* set by mlibc at startup */

static inline const char *
getprogname(void)
{
        return __progname;
}

static inline void
setprogname(const char *name)
{
        const char *slash = strrchr(name, '/');
        __progname = (char *)(slash ? slash + 1 : name);
}

/*
 * Vespertine's struct stat has no st_flags. Ignoring the argument means
 * `sp->st_flags` is dropped by the preprocessor before it is compiled.
 */
#ifndef fflagstostr
#define fflagstostr(flags) ((char *)"")
#endif

#ifndef __dead
#define __dead __attribute__((__noreturn__))
#endif

#endif /* VESPERTINE_OPENBSD_COMPAT_H */

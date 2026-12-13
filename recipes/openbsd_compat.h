#ifndef VESPERTINE_OPENBSD_COMPAT_H
#define VESPERTINE_OPENBSD_COMPAT_H

#include <sys/types.h>
#include <sys/sysmacros.h>      /* OpenBSD gets major/minor from sys/types.h */
#include <string.h>
#include <sys/param.h>        /* howmany, MIN, MAX, ... */
#include <sys/sysmacros.h>    /* major, minor */
#include <errno.h>
#include <sys/stat.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>     /* getentropy */
#include <limits.h>     /* GETENTROPY_MAX, if mlibc exposes it there */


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

static inline int
adjtime(const struct timeval *delta, struct timeval *olddelta)
{
        (void)delta; (void)olddelta;
        errno = EPERM;
        return -1;
}

static inline int
pledge(const char *promises, const char *execpromises)
{
        (void)promises; (void)execpromises;
        return 0;
}

static inline int
unveil(const char *path, const char *permissions)
{
        (void)path; (void)permissions;
        return 0;
}

/* Symbolic mode parsing (recipes/openbsd-compat/setmode.c). */
void   *setmode(const char *);
mode_t  getmode(const void *, mode_t);

#ifndef GETENTROPY_MAX
#define GETENTROPY_MAX 256
#endif

static inline void
arc4random_buf(void *buf, size_t n)
{
        unsigned char *p = buf;

        while (n) {
                size_t chunk = n < GETENTROPY_MAX ? n : GETENTROPY_MAX;
                if (getentropy(p, chunk) == -1)
                        abort();        /* arc4random can't fail; never hand back weak bytes */
                p += chunk;
                n -= chunk;
        }
}

static inline uint32_t
arc4random(void)
{
        uint32_t v;
        arc4random_buf(&v, sizeof v);
        return v;
}

static inline uint32_t
arc4random_uniform(uint32_t bound)
{
        uint32_t min, r;

        if (bound < 2)
                return 0;
        min = -bound % bound;   /* reject values that would bias the modulo */
        do
                r = arc4random();
        while (r < min);
        return r % bound;
}

/* BSD timespec helpers from OpenBSD <sys/time.h>; mlibc only has the timeval ones. */
#ifndef timespecclear
#define timespecclear(tsp)      ((tsp)->tv_sec = (tsp)->tv_nsec = 0)
#define timespecisset(tsp)      ((tsp)->tv_sec || (tsp)->tv_nsec)
#define timespeccmp(tsp, usp, cmp)                                      \
        (((tsp)->tv_sec == (usp)->tv_sec) ?                             \
            ((tsp)->tv_nsec cmp (usp)->tv_nsec) :                       \
            ((tsp)->tv_sec cmp (usp)->tv_sec))
#define timespecadd(tsp, usp, vsp)                                      \
        do {                                                            \
                (vsp)->tv_sec = (tsp)->tv_sec + (usp)->tv_sec;          \
                (vsp)->tv_nsec = (tsp)->tv_nsec + (usp)->tv_nsec;       \
                if ((vsp)->tv_nsec >= 1000000000L) {                    \
                        (vsp)->tv_sec++;                                \
                        (vsp)->tv_nsec -= 1000000000L;                  \
                }                                                       \
        } while (0)
#define timespecsub(tsp, usp, vsp)                                      \
        do {                                                            \
                (vsp)->tv_sec = (tsp)->tv_sec - (usp)->tv_sec;          \
                (vsp)->tv_nsec = (tsp)->tv_nsec - (usp)->tv_nsec;       \
                if ((vsp)->tv_nsec < 0) {                               \
                        (vsp)->tv_sec--;                                \
                        (vsp)->tv_nsec += 1000000000L;                  \
                }                                                       \
        } while (0)
#endif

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

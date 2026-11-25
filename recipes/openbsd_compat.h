#ifndef VESPERTINE_OPENBSD_COMPAT_H
#define VESPERTINE_OPENBSD_COMPAT_H

#include <sys/types.h>

#ifndef __dead
#define __dead __attribute__((__noreturn__))
#endif

#endif

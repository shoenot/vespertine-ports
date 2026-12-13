#ifndef VESPERTINE_LINUX_SYSINFO_H
#define VESPERTINE_LINUX_SYSINFO_H

#include <errno.h>
#include <time.h>
#include <unistd.h>

#ifdef __cplusplus
extern "C" {
#endif

struct sysinfo {
        long uptime;
        unsigned long loads[3];
        unsigned long totalram;
        unsigned long freeram;
        unsigned long sharedram;
        unsigned long bufferram;
        unsigned long totalswap;
        unsigned long freeswap;
        unsigned short procs;
        unsigned long totalhigh;
        unsigned long freehigh;
        unsigned int mem_unit;
};

static inline int sysinfo(struct sysinfo *info)
{
        long pages = sysconf(_SC_PHYS_PAGES);
        long avail = sysconf(_SC_AVPHYS_PAGES);
        long page_size = sysconf(_SC_PAGESIZE);
        struct timespec now;

        if (pages < 0 || page_size < 0) {
                errno = ENOSYS; /* memory size unknown in this view */
                return -1;
        }

        *info = (struct sysinfo){0};
        info->totalram = (unsigned long)pages;
        info->freeram = avail < 0 ? 0 : (unsigned long)avail;
        info->mem_unit = (unsigned int)page_size;
        if (clock_gettime(CLOCK_MONOTONIC, &now) == 0)
                info->uptime = now.tv_sec;
        return 0;
}

#ifdef __cplusplus
}
#endif

#endif

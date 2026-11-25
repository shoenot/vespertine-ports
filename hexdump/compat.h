#ifndef HEXDUMP_COMPAT_H
#define HEXDUMP_COMPAT_H

#include <err.h>
#include <stdio.h>

static inline char *
hexdump_fgetln(FILE *stream, size_t *length)
{
    static char *line;
    static size_t capacity;

    ssize_t count = getline(&line, &capacity, stream);
    if (count < 0) {
        if (ferror(stream) || !feof(stream))
            err(1, "reading hexdump format file");
        *length = 0;
        return NULL;
    }

    *length = (size_t)count;
    return line;
}

#define fgetln hexdump_fgetln

#endif

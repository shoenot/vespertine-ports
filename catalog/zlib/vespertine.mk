SONAME := libz.so.1

SRCS := \
        adler32.c \
        compress.c \
        crc32.c \
        deflate.c \
        gzclose.c \
        gzlib.c \
        gzread.c \
        gzwrite.c \
        infback.c \
        inffast.c \
        inflate.c \
        inftrees.c \
        trees.c \
        uncompr.c \
        zutil.c

OBJS := $(SRCS:.c=.o)

CC := $(VESPERTINE_CC)
CFLAGS += -O2 -fPIC -Wall

.PHONY: all install clean

all: $(SONAME)

$(SONAME): $(OBJS)
	$(CC) -shared -Wl,-soname,$(SONAME) -o $@ $(OBJS)

%.o: %.c zlib.h zconf.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

install: $(SONAME)
	install -Dm755 $(SONAME) "$(DESTDIR)/System/Libraries/$(SONAME)"
	printf 'INPUT(%s)\n' "$(SONAME)" > "$(DESTDIR)/System/Libraries/libz.so"
	install -Dm644 zlib.h "$(DESTDIR)/System/Headers/zlib.h"
	install -Dm644 zconf.h "$(DESTDIR)/System/Headers/zconf.h"

clean:
	rm -f $(OBJS) $(SONAME)

.PHONY: package
package: install

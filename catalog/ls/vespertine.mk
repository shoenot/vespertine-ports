APP_NAME    := ls
BINARY_PATH := ls

CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)

LS_CPPFLAGS := -D_DEFAULT_SOURCE -include $(abspath ../recipes/openbsd_compat.h)
# mlibc's fts_open takes `const FTSENT * const *`; OpenBSD passes `const FTSENT **`.
# The ABI is the same; only the C types differ.
LS_CFLAGS   := -Wno-incompatible-function-pointer-types

.PHONY: build clean
build:
	$(MAKE) -f GNUmakefile \
	        CC='clang --config $(CLANG_CONFIG)' \
	        CPPFLAGS='$(LS_CPPFLAGS)' \
	        CFLAGS='$(LS_CFLAGS)'

clean:
	$(MAKE) -f GNUmakefile clean

include ../recipes/application.mk

APP_NAME    := tail
BINARY_PATH := tail
CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)

CPPFLAGS += -D_DEFAULT_SOURCE \
        -include $(abspath ../recipes/openbsd_compat.h) \
        -idirafter $(abspath ../recipes/openbsd-include)

.PHONY: build clean
build:
	clang --config $(CLANG_CONFIG) $(CPPFLAGS) $(CFLAGS) -D__Vespertine__ -o $(BINARY_PATH) forward.c misc.c read.c reverse.c tail.c

clean:
	rm -f $(BINARY_PATH)

include ../recipes/application.mk

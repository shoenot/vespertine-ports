APP_NAME    := mv
BINARY_PATH := mv

CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)

CPPFLAGS += -D_DEFAULT_SOURCE \
        -include $(abspath ../recipes/openbsd_compat.h) \
        -idirafter $(abspath ../recipes/openbsd-include)

.PHONY: build clean
build:
	clang --config $(CLANG_CONFIG) $(CPPFLAGS) $(CFLAGS) -D__Vespertine__ -o $(BINARY_PATH) mv.c cp.c rm.c

clean:
	rm -f $(BINARY_PATH)

include ../recipes/application.mk

APP_NAME    := cp
BINARY_PATH := cp

CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)

CPPFLAGS += -D_DEFAULT_SOURCE -include ../recipes/openbsd_compat.h

.PHONY: build clean
build:
	clang --config $(CLANG_CONFIG) $(CPPFLAGS) $(CFLAGS) -D__Vespertine__ -o $(BINARY_PATH) cp.c utils.c

clean:
	rm -f $(BINARY_PATH)

include ../recipes/application.mk

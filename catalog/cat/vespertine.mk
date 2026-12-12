APP_NAME    := cat
BINARY_PATH := cat
CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)

CPPFLAGS += -D_DEFAULT_SOURCE -include ../recipes/openbsd_compat.h

.PHONY: build clean
build:
	clang --config $(CLANG_CONFIG) $(CPPFLAGS) $(CFLAGS) -D__Vespertine__ -o $(BINARY_PATH) cat.c

clean:
	rm -f $(BINARY_PATH)

include ../recipes/application.mk

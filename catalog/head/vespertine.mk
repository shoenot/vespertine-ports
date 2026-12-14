APP_NAME    := head
BINARY_PATH := head
CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)

CPPFLAGS += -D_DEFAULT_SOURCE -include ../recipes/openbsd_compat.h

.PHONY: build clean
build:
	clang --config $(CLANG_CONFIG) $(CPPFLAGS) $(CFLAGS) -D__Vespertine__ -o $(BINARY_PATH) head.c

clean:
	rm -f $(BINARY_PATH)

include ../recipes/application.mk

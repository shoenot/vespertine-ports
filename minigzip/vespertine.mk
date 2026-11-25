APP_NAME    := minigzip
BINARY_PATH := minigzip

CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)

.PHONY: build clean
build:
	clang --config $(CLANG_CONFIG) -o $(BINARY_PATH) minigzip.c -lz

clean:
	rm -f $(BINARY_PATH)

include ../recipes/application.mk

.DEFAULT_GOAL := all

APP_NAME := ctest
BINARY_PATH := ctest

CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)
SDK := $(SYSROOT)/System
LIBVESPERTINE := $(SDK)/Libraries/libvespertine.a

.PHONY: build clean
build: $(BINARY_PATH)

$(BINARY_PATH): ctest.c $(CLANG_CONFIG) $(LIBVESPERTINE) \
				$(SDK)/Headers/vespertine/vespertine.h
	clang --config "$(CLANG_CONFIG)" -o "$@" "$<" "$(LIBVESPERTINE)"

clean:
	rm -f "$(BINARY_PATH)"

include ../recipes/application.mk

.PHONY: $(BINARY_PATH)

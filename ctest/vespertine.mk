.DEFAULT_GOAL := all

APP_NAME := ctest
BINARY_PATH := ctest 

ASSETS_ROOT ?= $(abspath ../assets/disk)
CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)
SDK := $(ASSETS_ROOT)/System
LIBVESPERTINE := $(SDK)/Libraries/libvespertine.a

.PHONY: build clean
build: $(BINARY_PATH)

$(BINARY_PATH): ctest.c $(CLANG_CONFIG) $(LIBVESPERTINE) \
				$(SDK)/Headers/vespertine/pipeline.h \
				$(SDK)/Headers/vespertine/service.h \
				$(SDK)/Headers/vespertine/system.h 
	clang --config "$(CLANG_CONFIG)" -o "$@" "$<" "$(LIBVESPERTINE)"

clean:
	rm -f "$(BINARY_PATH)"

include ../recipes/application.mk

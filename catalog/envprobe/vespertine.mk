APP_NAME    := envprobe
BINARY_PATH := envprobe

CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)

.PHONY: build clean
build: $(BINARY_PATH)

$(BINARY_PATH): envprobe.c $(CLANG_CONFIG)
	clang --config "$(CLANG_CONFIG)" -o "$@" "$<"

clean:
	rm -f "$(BINARY_PATH)"

include ../recipes/application.mk

.PHONY: $(BINARY_PATH)

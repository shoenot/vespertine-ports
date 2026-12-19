APP_NAME    := hush
BINARY_PATH := busybox

CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)

BB_MAKE = $(MAKE) CC='clang --config $(CLANG_CONFIG)' LD=ld.lld HOSTCC=cc

.PHONY: build clean
build:
	KCONFIG_ALLCONFIG=hush.config $(BB_MAKE) allnoconfig
	$(BB_MAKE) busybox
	install -Dm755 busybox "$(DESTDIR)/bin/sh"

clean:
	$(MAKE) distclean

include ../recipes/application.mk

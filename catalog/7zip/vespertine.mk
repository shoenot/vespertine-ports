APP_NAME    := 7zip
BINARY_NAME := 7z
BUNDLE      := CPP/7zip/Bundles/Alone2
BINARY_PATH := $(BUNDLE)/_o/7zz

CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)

LINUX_COMPAT := -idirafter $(abspath ../recipes/linux-include)

SEVENZIP_MAKE = $(MAKE) -C $(BUNDLE) -f makefile.gcc \
        CC='clang --config $(CLANG_CONFIG) $(LINUX_COMPAT)' \
        CXX='clang++ --config $(CLANG_CONFIG) $(LINUX_COMPAT)' \
        CFLAGS_WARN_WALL= \
        LFLAGS_NOEXECSTACK='-z noexecstack'

.PHONY: build clean
build:
	$(SEVENZIP_MAKE)

clean:
	$(SEVENZIP_MAKE) clean

include ../recipes/application.mk

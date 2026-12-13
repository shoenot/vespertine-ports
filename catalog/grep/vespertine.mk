APP_NAME    := grep
BINARY_PATH := grep

CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)

CPPFLAGS += -D_DEFAULT_SOURCE \
        -include $(abspath ../recipes/openbsd_compat.h) \
        -idirafter $(abspath ../recipes/openbsd-include)

.PHONY: build clean
build:
	$(MAKE) -f Makefile \
		CC='clang --config $(CLANG_CONFIG) $(CPPFLAGS) $(CFLAGS) -D__Vespertine__'

clean:
	$(MAKE) -f Makefile clean

include ../recipes/application.mk

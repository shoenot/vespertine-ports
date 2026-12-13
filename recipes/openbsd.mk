OPENBSD_COMPAT := $(abspath ../recipes/openbsd-compat)
CPPFLAGS += -D_DEFAULT_SOURCE \
        -include $(abspath ../recipes/openbsd_compat.h) \
        -idirafter $(abspath ../recipes/openbsd-include)
COMPAT_SRCS ?= $(OPENBSD_COMPAT)/setmode.c

.PHONY: build clean
build:
	clang --config $(CLANG_CONFIG) $(CPPFLAGS) $(CFLAGS) -D__Vespertine__ \
		-o $(BINARY_PATH) $(SRCS) $(COMPAT_SRCS)
	
clean:
	rm -f $(BINARY_PATH)

include ../recipes/application.mk

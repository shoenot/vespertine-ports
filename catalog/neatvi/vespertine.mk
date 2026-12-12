APP_NAME := neatvi
BINARY_PATH := vi
BINARY_NAME := vi
CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)

SOURCES := vi.c ex.c lbuf.c mot.c sbuf.c ren.c dir.c syn.c reg.c led.c \
           uc.c term.c rset.c rstr.c regex.c cmd.c tag.c conf.c lsp.c json.c

.PHONY: build clean
build:
	clang --config "$(CLANG_CONFIG)" -Wall -O2 $(CFLAGS) \
		-o "$(BINARY_PATH)" $(SOURCES) $(LDFLAGS)

clean:
	rm -f "$(BINARY_PATH)"

include ../recipes/application.mk

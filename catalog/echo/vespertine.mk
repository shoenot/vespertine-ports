APP_NAME    := echo
BINARY_PATH := echo
CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)

.PHONY: build clean
build:
	clang --config $(CLANG_CONFIG) -D__Vespertine__ -o $(BINARY_PATH) echo.c

clean:
	rm -f $(BINARY_PATH)

include ../recipes/application.mk

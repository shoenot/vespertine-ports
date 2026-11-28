.DEFAULT_GOAL := package

APP_NAME := nano
ASSETS_ROOT ?= $(abspath ../../assets/disk)
PORTS_DIR := $(abspath ..)
BUILD := $(abspath ../../target/ports/nano-build)
NCURSES_SDK := $(abspath ../../target/ports/ncurses-sdk/System)
SOURCE := $(CURDIR)
TARGET_CC := $(PORTS_DIR)/vespertine-cc
HOST_TRIPLET := x86_64-vespertine-linux-gnu
BINARY_PATH := $(BUILD)/src/nano

.PHONY: build clean

$(BUILD)/config.status: configure vespertine.mk $(TARGET_CC) \
                        $(PORTS_DIR)/x86_64-vespertine-base.cfg \
                        $(PORTS_DIR)/x86_64-vespertine.cfg
	mkdir -p "$(BUILD)"
	@set -eu; \
	    header=$$(find "$(NCURSES_SDK)/Headers" -name curses.h -print -quit); \
	    test -n "$$header"; \
	    cd "$(BUILD)"; \
	    CC="$(TARGET_CC)" AR=llvm-ar RANLIB=llvm-ranlib \
	    LDFLAGS="-L$(NCURSES_SDK)/Libraries -Wl,-rpath-link,$(NCURSES_SDK)/Libraries" \
	    NCURSESW_CFLAGS="-I$$(dirname "$$header")" \
	    NCURSESW_LIBS="-L$(NCURSES_SDK)/Libraries -lncursesw" \
	    "$(SOURCE)/configure" \
	      --build="$$(sh "$(SOURCE)/config.guess")" --host="$(HOST_TRIPLET)" \
	      --prefix=/System \
	      --sysconfdir=/System/POSIX/etc \
	      --datadir=/System/POSIX/share \
	      --enable-utf8 --disable-nls --disable-libmagic

.PHONY: install-posix-data

package: install-posix-data

install-posix-data: $(BUILD)/config.status nanorc
	$(MAKE) -C "$(BUILD)/syntax" DESTDIR="$(ASSETS_ROOT)" install-data
	install -Dm644 "$(SOURCE)/nanorc" "$(ASSETS_ROOT)/System/POSIX/etc/nanorc"

build: $(BUILD)/config.status
	$(MAKE) -C "$(BUILD)"

clean:
	rm -rf "$(BUILD)"

include ../recipes/application.mk

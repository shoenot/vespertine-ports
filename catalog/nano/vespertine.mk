.DEFAULT_GOAL := package

APP_NAME := nano
BUILD ?= build-vespertine
SOURCE := $(CURDIR)
HOST_TRIPLET := x86_64-vespertine-linux-gnu
BINARY_PATH := $(BUILD)/src/nano

.PHONY: build clean install-posix-data

$(BUILD)/config.status: configure vespertine.mk
	mkdir -p "$(BUILD)"
	cd "$(BUILD)" && \
	    CC="$(VESPERTINE_CC)" AR=llvm-ar RANLIB=llvm-ranlib \
	    "$(SOURCE)/configure" \
	      --build="$$(sh "$(SOURCE)/config.guess")" --host="$(HOST_TRIPLET)" \
	      --prefix=/System \
	      --sysconfdir=/etc \
	      --datadir=/System/POSIX/share \
	      --enable-utf8 --disable-nls --disable-libmagic --disable-maintainer-mode

package: install-posix-data
install-posix-data: $(BUILD)/config.status
	$(MAKE) -C "$(BUILD)/syntax" DESTDIR="$(DESTDIR)" install-data

build: $(BUILD)/config.status
	$(MAKE) -C "$(BUILD)"

clean:
	rm -rf "$(BUILD)"

include ../recipes/application.mk

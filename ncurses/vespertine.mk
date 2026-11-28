.DEFAULT_GOAL := install

PORTS_DIR := $(abspath ..)
ASSETS_ROOT ?= $(abspath ../../assets/disk)
BUILD := $(abspath ../../target/ports/ncurses-build)
SDK := $(abspath ../../target/ports/ncurses-sdk)
SOURCE := $(CURDIR)
TARGET_CC := $(PORTS_DIR)/vespertine-cc
HOST_TRIPLET := x86_64-vespertine-linux-gnu
TERMINFO_DIR := /System/POSIX/share/terminfo

.PHONY: build install clean

$(BUILD)/config.status: configure vespertine.mk $(TARGET_CC) \
                        $(PORTS_DIR)/x86_64-vespertine-base.cfg \
                        $(PORTS_DIR)/x86_64-vespertine.cfg
	mkdir -p "$(BUILD)"
	cd "$(BUILD)" && \
	    CC="$(TARGET_CC)" AR=llvm-ar RANLIB=llvm-ranlib \
	    CPPFLAGS="-D_GNU_SOURCE" \
		cf_cv_working_poll=yes \
	    "$(SOURCE)/configure" \
	      --build="$$(sh "$(SOURCE)/config.guess")" --host="$(HOST_TRIPLET)" \
	      --prefix=/System --libdir=/System/Libraries \
	      --includedir=/System/Headers \
	      --enable-widec --with-shared --with-build-cc=cc \
	      --without-normal --without-debug --without-cxx --without-cxx-binding \
	      --without-ada --without-progs --without-tests --without-manpages \
	      --without-gpm --disable-db-install \
	      --with-default-terminfo-dir="$(TERMINFO_DIR)" \
	      --with-terminfo-dirs="$(TERMINFO_DIR)"

build: $(BUILD)/config.status
	$(MAKE) -C "$(BUILD)"

install: build
	$(MAKE) -C "$(BUILD)" DESTDIR="$(SDK)" install
	@set -eu; \
	    so="$(SDK)/System/Libraries/libncursesw.so"; \
	    soname=$$(llvm-readelf -d "$$so" | \
	        sed -n 's/.*(SONAME).*\[\(.*\)\].*/\1/p'); \
	    test -n "$$soname"; \
	    install -Dm755 "$$so" "$(ASSETS_ROOT)/System/Libraries/$$soname"
	mkdir -p "$(ASSETS_ROOT)$(TERMINFO_DIR)"
	awk '1; /^vt220[|]/ { print "\tsmcup=\\E[?1049h, rmcup=\\E[?1049l," }' \
	    "$(SOURCE)/misc/terminfo.src" > "$(BUILD)/vespertine-terminfo.src"
	cat "$(SOURCE)/vespertine.terminfo" >> "$(BUILD)/vespertine-terminfo.src"
	tic -x -e vt220,vespertine -o "$(ASSETS_ROOT)$(TERMINFO_DIR)" \
	    "$(BUILD)/vespertine-terminfo.src"

clean:
	rm -rf "$(BUILD)" "$(SDK)"

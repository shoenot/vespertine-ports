APP_NAME     := vim
BINARY_PATH  := src/vim
PORTS_DIR    ?= $(abspath ..)
TARGET_CC    := $(PORTS_DIR)/vespertine-cc
HOST_TRIPLET := x86_64-vespertine-linux-gnu
PREFIX       := /System/POSIX

# answers configure can't get by running test programs when cross-compiling
VIM_CACHE := \
	vim_cv_toupper_broken=no \
	vim_cv_terminfo=yes \
	vim_cv_tgetent=zero \
	vim_cv_getcwd_broken=no \
	vim_cv_stat_ignores_slash=no \
	vim_cv_memmove_handles_overlap=yes \
	vim_cv_bcopy_handles_overlap=yes \
	vim_cv_memcpy_handles_overlap=no \
	vim_cv_timer_create=no \
	vim_cv_timer_create_with_lrt=no \
	vim_cv_uname_output=Vespertine \
	vim_cv_uname_r_output=0 \
	vim_cv_uname_m_output=x86_64

.PHONY: build clean install-extra

src/auto/config.mk: src/configure src/configure.ac vespertine.mk
	cd src && $(VIM_CACHE) \
	    CC="$(TARGET_CC)" AR=llvm-ar RANLIB=llvm-ranlib \
	    CFLAGS="-O2 -DUSE_SYSTEM" \
	    LDFLAGS="-L$(SYSROOT)/System/Libraries" \
	    ./configure \
	      --build="$$(cc -dumpmachine)" --host="$(HOST_TRIPLET)" \
	      --prefix=$(PREFIX) \
	      --with-features=huge --with-tlib=ncursesw \
	      --enable-gui=no --without-x --without-wayland \
	      --disable-channel --disable-terminal --disable-netbeans \
	      --disable-nls --disable-gpm --disable-sysmouse \
	      --disable-libsodium --disable-canberra \
	      --disable-acl --disable-xattr --disable-selinux --disable-smack \
	      --disable-icon-cache-update --disable-desktop-database-update --disable-cscope

build: src/auto/config.mk
	$(MAKE) -C src

package: install-extra
install-extra: build
	$(MAKE) -C src DESTDIR="$(DESTDIR)" installruntime
	install -Dm755 src/xxd/xxd "$(DESTDIR)/bin/xxd"

clean:
	$(MAKE) -C src distclean

include ../recipes/application.mk

APP_NAME    := lua
BINARY_PATH := src/lua-shared
BINARY_NAME := lua

TARGET_CC  ?= $(VESPERTINE_CC)
LUA_SONAME := liblua.so.5.5
LUA_HEADERS := lua.h luaconf.h lualib.h lauxlib.h lua.hpp

.PHONY: build clean install-extras

build:
	test -n "$(TARGET_CC)"
	MAKEFLAGS= $(MAKE) -C src posix \
	        CC="$(TARGET_CC) -std=gnu99" \
	        MYCFLAGS=-fPIC \
	        AR="llvm-ar rcu" RANLIB=llvm-ranlib
	cd src && $(TARGET_CC) -shared -Wl,-soname,$(LUA_SONAME) -o $(LUA_SONAME) \
	        -Wl,--whole-archive liblua.a -Wl,--no-whole-archive -lm
	cd src && $(TARGET_CC) -o lua-shared lua.o $(LUA_SONAME) -lm

package: install-extras

install-extras: build
	install -Dm755 src/luac "$(DESTDIR)/bin/luac"
	install -Dm755 src/$(LUA_SONAME) "$(DESTDIR)/System/Libraries/$(LUA_SONAME)"
	printf 'INPUT(%s)\n' "$(LUA_SONAME)" > "$(DESTDIR)/System/Libraries/liblua.so"
	install -Dm644 src/liblua.a "$(DESTDIR)/System/Libraries/liblua.a"
	for header in $(LUA_HEADERS); do \
	        install -Dm644 "src/$$header" "$(DESTDIR)/System/Headers/$$header"; \
	done

clean:
	MAKEFLAGS= $(MAKE) -C src clean
	rm -f src/$(LUA_SONAME) src/lua-shared

include ../recipes/application.mk

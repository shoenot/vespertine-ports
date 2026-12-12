APP_NAME := fastfetch
BUILD ?= build-vespertine
BINARY_PATH := $(abspath $(BUILD))/fastfetch

CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)
VESPERTINE_BASE_CONFIG ?= $(dir $(CLANG_CONFIG))x86_64-vespertine-base.cfg

.PHONY: build
build:
	cmake -S . -B "$(BUILD)" -G Ninja \
		-DCMAKE_TOOLCHAIN_FILE="$(CURDIR)/vespertine-toolchain.cmake" \
		-DVESPERTINE_BASE_CONFIG="$(VESPERTINE_BASE_CONFIG)" \
		-DVESPERTINE_CLANG_CONFIG="$(CLANG_CONFIG)" \
        -DVESPERTINE_SYSROOT="$(SYSROOT)" \
		-DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_DISABLE_FIND_PACKAGE_PkgConfig=ON \
		-DBUILD_FLASHFETCH=OFF -DENABLE_IMAGE_LOGO=OFF \
		-DENABLE_THREADS=OFF -DENABLE_LTO=OFF -DENABLE_LUA=OFF \
		-DENABLE_ZLIB=OFF -DENABLE_LIBZFS=OFF -DENABLE_WORDEXP=OFF \
		-DHAVE_MALLOC_USABLE_SIZE=OFF \
        -DDEFAULT_STRUCTURE=OS:Kernel:Version:CPU:Uptime:Packages:Memory
	cmake --build "$(BUILD)" --target fastfetch

include ../recipes/application.mk

APP_NAME := fastfetch
BUILD ?= build-vespertine
BINARY_PATH := $(abspath $(BUILD))/fastfetch
VESPERTINE_TOOLCHAIN_DIR ?= $(HOME)/projects/vespertine/toolchain

.PHONY: build
build:
	cmake -S . -B "$(BUILD)" -G Ninja \
		-DCMAKE_TOOLCHAIN_FILE="$(VESPERTINE_TOOLCHAIN_DIR)/cmake/vespertine.cmake" \
		-DCMAKE_SYSROOT="$(SYSROOT)" \
		-DCMAKE_C_FLAGS=-D_GNU_SOURCE \
		-DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_DISABLE_FIND_PACKAGE_PkgConfig=ON \
		-DBUILD_FLASHFETCH=OFF -DENABLE_IMAGE_LOGO=OFF \
		-DENABLE_THREADS=OFF -DENABLE_LTO=OFF -DENABLE_LUA=OFF \
		-DENABLE_ZLIB=OFF -DENABLE_LIBZFS=OFF -DENABLE_WORDEXP=OFF \
		-DHAVE_MALLOC_USABLE_SIZE=OFF \
		-DDEFAULT_STRUCTURE=OS:Kernel:Version:CPU:Uptime:Packages:Memory
	cmake --build "$(BUILD)" --target fastfetch

include ../recipes/application.mk

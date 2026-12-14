APP_NAME    := ninja
BUILD       ?= build-vespertine
BINARY_PATH := $(abspath $(BUILD))/ninja
VESPERTINE_TOOLCHAIN_DIR ?= $(HOME)/projects/vespertine/toolchain

.PHONY: build
build:
	cmake -S . -B "$(BUILD)" -G Ninja \
	        -DCMAKE_TOOLCHAIN_FILE="$(VESPERTINE_TOOLCHAIN_DIR)/cmake/vespertine.cmake" \
	        -DCMAKE_SYSROOT="$(SYSROOT)" \
	        -DCMAKE_BUILD_TYPE=Release \
	        -DBUILD_TESTING=OFF \
	        -DHAVE_FORK=OFF
	cmake --build "$(BUILD)" --target ninja

include ../recipes/application.mk

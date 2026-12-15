LLVM_TARGETS := clang
include ../recipes/llvm.mk

RESOURCE    := System/Libraries/clang/$(LLVM_MAJOR)
# compiler-rt for Vespertine, from build.sh's second stage
COMPILER_RT ?= $(VESPERTINE_TOOLCHAIN_DIR)/prefix/lib/clang/$(LLVM_MAJOR)/lib

ifndef DESTDIR
$(error DESTDIR must name the package staging root)
endif

.PHONY: all build package
all: package
build: llvm-build

package: build
	install -Dm755 "$(LLVM_BUILD)/bin/clang-$(LLVM_MAJOR)" "$(DESTDIR)/bin/clang"
	ln -f "$(DESTDIR)/bin/clang" "$(DESTDIR)/bin/clang++"
	install -d "$(DESTDIR)/$(RESOURCE)"
	cp -R "$(LLVM_BUILD)/$(RESOURCE)/include" "$(DESTDIR)/$(RESOURCE)/"
	cp -R "$(COMPILER_RT)" "$(DESTDIR)/$(RESOURCE)/"

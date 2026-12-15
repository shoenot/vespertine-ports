LLVM_TARGETS := lld
include ../recipes/llvm.mk

ifndef DESTDIR
$(error DESTDIR must name the package staging root)
endif

.PHONY: all build package
all: package
build: llvm-build

# lld picks its flavour from argv[0], so it ships as ld.lld
package: build
	install -Dm755 "$(LLVM_BUILD)/bin/lld" "$(DESTDIR)/bin/ld.lld"

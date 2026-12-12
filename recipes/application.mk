# Shared packaging rules for launchable Vespertine port applications.

ifndef APP_NAME
$(error APP_NAME must be set before including ../recipes/application.mk)
endif

ifndef BINARY_PATH
$(error BINARY_PATH must be set before including ../recipes/application.mk)
endif

ifndef DESTDIR
$(error DESTDIR must name the package staging root)
endif

BINARY_NAME ?= $(APP_NAME)

.PHONY: all package
all: package

package: build
	install -Dm755 "$(BINARY_PATH)" "$(DESTDIR)/bin/$(BINARY_NAME)"

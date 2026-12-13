APP_NAME    := mkdir
BINARY_PATH := mkdir
SRCS := mkdir.c

CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)

include ../recipes/openbsd.mk

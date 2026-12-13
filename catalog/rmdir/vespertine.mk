APP_NAME    := rmdir
BINARY_PATH := rmdir
SRCS := rmdir.c

CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)

include ../recipes/openbsd.mk

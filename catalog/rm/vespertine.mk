APP_NAME    := rm
BINARY_PATH := rm
SRCS := rm.c

CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)

include ../recipes/openbsd.mk

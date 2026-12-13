APP_NAME    := sleep
BINARY_PATH := sleep
SRCS := sleep.c

CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)

include ../recipes/openbsd.mk

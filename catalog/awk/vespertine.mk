APP_NAME    := awk
BINARY_PATH := awk

CLANG_CONFIG ?= $(abspath ../x86_64-vespertine.cfg)
HOSTCC       ?= cc
YACC         ?= bison

AWK_DEFS := -I. -DHAS_ISBLANK -DNDEBUG
# OpenBSD-only; elsewhere srandom() is already deterministic.
CPPFLAGS += -D_DEFAULT_SOURCE $(AWK_DEFS) \
        -Dsrandom_deterministic=srandom \
        -include $(abspath ../recipes/openbsd_compat.h)

SRCS := awkgram.tab.c lex.c b.c main.c parse.c proctab.c tran.c lib.c run.c

.PHONY: build clean
build: $(BINARY_PATH)

$(BINARY_PATH): $(SRCS) awkgram.tab.h awk.h proto.h
	clang --config $(CLANG_CONFIG) $(CPPFLAGS) $(CFLAGS) -D__Vespertine__ \
	        -o $@ $(SRCS) -lm

awkgram.tab.c: awkgram.y
	$(YACC) -d -o $@ awkgram.y
awkgram.tab.h: awkgram.tab.c ;

# maketab runs on the host and turns the grammar's token numbers into proctab.c.
maketab: maketab.c awkgram.tab.h awk.h
	$(HOSTCC) $(AWK_DEFS) -o $@ maketab.c

proctab.c: maketab
	./maketab awkgram.tab.h > $@

clean:
	rm -f $(BINARY_PATH) maketab proctab.c awkgram.tab.c awkgram.tab.h

include ../recipes/application.mk

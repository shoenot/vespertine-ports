PROG := hexdump
SRCS := conv.c display.c hexdump.c hexsyntax.c odsyntax.c parse.c
OBJS := $(SRCS:.c=.o)

CFLAGS += -Wall
CPPFLAGS += -D_DEFAULT_SOURCE -include ../recipes/openbsd_compat.h

.PHONY: all clean

all: $(PROG)

parse.o: CPPFLAGS += -include compat.h
parse.o: compat.h

$(PROG): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $(OBJS) $(LDLIBS)

%.o: %.c hexdump.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(PROG) $(OBJS)

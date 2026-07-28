CROSS_COMPILE ?=
CC := $(CROSS_COMPILE)gcc
CFLAGS ?= -Wall -Wextra -Werror

.PHONY: all clean

all: writer

writer: writer.o
	$(CC) $(LDFLAGS) -o $@ $^

writer.o: writer.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

clean:
	$(RM) writer *.o

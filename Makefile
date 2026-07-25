CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra -std=c99
PREFIX  ?= /usr/local

all: bin2ihex

bin2ihex: bin2ihex.c
	$(CC) $(CFLAGS) -o $@ $<

install: bin2ihex
	install -d $(DESTDIR)$(PREFIX)/bin
	install -m 755 bin2ihex $(DESTDIR)$(PREFIX)/bin/bin2ihex

clean:
	rm -f bin2ihex

.PHONY: all install clean

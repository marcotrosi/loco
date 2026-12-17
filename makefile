.SILENT:
.PHONY: build clean test

CC      = cc
CFLAGS  = -Wall -Wextra -std=c11

build: bin/loco

bin/loco: src/loco.c
	mkdir -p bin
	$(CC) $(CFLAGS) -o bin/loco src/loco.c

clean:
	rm -rf bin

test: bin/loco
	sh tst/run.sh bin/loco


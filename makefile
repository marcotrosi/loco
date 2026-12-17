.SILENT:
.PHONY: all clean dirs test

DIRS=bin

all: clean dirs
	gcc -Wall -std=c89 -o bin/loco src/loco.c

clean:
	rm -rf ${DIRS}

dirs:
	mkdir -p ${DIRS}

test: all
	sh tst/run.sh bin/loco

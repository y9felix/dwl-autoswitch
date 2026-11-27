.POSIX:

CC      = cc
CFLAGS  = -std=c99 -Wpedantic -Wall -Wextra -Wdeclaration-after-statement -Werror=strict-prototypes -O2 -I.

all: test

test: tests/test_autoswitch.c autoswitch.h
	$(CC) $(CFLAGS) tests/test_autoswitch.c -o test_autoswitch
	./test_autoswitch
	rm -f test_autoswitch

clean:
	rm -f test_autoswitch

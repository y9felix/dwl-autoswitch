.POSIX:

VERSION  = 0.2.2
CC       = cc
CFLAGS   = -std=c99 -Wpedantic -Wall -Wextra -Wdeclaration-after-statement -Wshadow -Werror=strict-prototypes -O2 -I.
SANFLAGS ?= -fsanitize=address,undefined

all: test

test: tests/test_autoswitch.c tests/test_persistence.c tests/alloc_stub.c autoswitch.h dwl_autoswitch.h
	$(CC) $(CFLAGS) $(SANFLAGS) tests/test_autoswitch.c -o test_autoswitch
	$(CC) $(CFLAGS) $(SANFLAGS) -Drealloc=test_realloc tests/test_persistence.c -c -o test_persistence.o
	$(CC) $(CFLAGS) $(SANFLAGS) tests/alloc_stub.c -c -o alloc_stub.o
	$(CC) $(CFLAGS) $(SANFLAGS) test_persistence.o alloc_stub.o -o test_persistence
	./test_autoswitch
	./test_persistence
	rm -f test_autoswitch test_persistence test_persistence.o alloc_stub.o

bench: tests/test_words.c tests/test_sentences.c tests/test_realworld.c tests/words_common.c tests/words_common.h autoswitch.h
	$(CC) $(CFLAGS) tests/test_words.c tests/words_common.c -o test_words
	$(CC) $(CFLAGS) tests/test_sentences.c tests/words_common.c -o test_sentences
	$(CC) $(CFLAGS) tests/test_realworld.c tests/words_common.c -o test_realworld
	./test_words
	./test_sentences
	./test_realworld
	rm -f test_words test_sentences test_realworld

clean:
	rm -f test_autoswitch test_persistence test_words test_sentences test_realworld

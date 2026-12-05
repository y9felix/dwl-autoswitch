.POSIX:

CC       = cc
CFLAGS   = -std=c99 -Wpedantic -Wall -Wextra -Wdeclaration-after-statement -Wshadow -Werror=strict-prototypes -O2 -I.
SANFLAGS ?= -fsanitize=address,undefined
MOCKINC  = -isystem tests/mock

all: test

test: tests/test_autoswitch.c tests/test_persistence.c tests/alloc_stub.c tests/alloc_stub.h autoswitch.h dwl_autoswitch.h
	$(CC) $(CFLAGS) $(SANFLAGS) tests/test_autoswitch.c -o test_autoswitch
	$(CC) $(CFLAGS) $(SANFLAGS) -Itests -c tests/alloc_stub.c -o alloc_stub.o
	$(CC) $(CFLAGS) $(SANFLAGS) $(MOCKINC) -Itests -Drealloc=stub_realloc tests/test_persistence.c alloc_stub.o -o test_persistence
	./test_autoswitch
	./test_persistence
	rm -f test_autoswitch test_persistence alloc_stub.o

bench: tests/test_words.c tests/test_sentences.c tests/test_realworld.c tests/words_common.c tests/words_common.h autoswitch.h
	$(CC) $(CFLAGS) tests/test_words.c tests/words_common.c -o test_words
	$(CC) $(CFLAGS) tests/test_sentences.c tests/words_common.c -o test_sentences
	$(CC) $(CFLAGS) tests/test_realworld.c tests/words_common.c -o test_realworld
	./test_words
	./test_sentences
	./test_realworld
	rm -f test_words test_sentences test_realworld

clean:
	rm -f test_autoswitch test_persistence alloc_stub.o test_words test_sentences test_realworld

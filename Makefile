.POSIX:

CC       = cc
CFLAGS   = -std=c99 -Wpedantic -Wall -Wextra -Wdeclaration-after-statement -Werror=strict-prototypes -O2 -I.
SANFLAGS ?= -fsanitize=address,undefined

all: test

test: tests/test_autoswitch.c autoswitch.h
	$(CC) $(CFLAGS) $(SANFLAGS) tests/test_autoswitch.c -o test_autoswitch
	./test_autoswitch
	rm -f test_autoswitch

bench: tests/test_words.c tests/test_sentences.c tests/words_common.h autoswitch.h
	$(CC) $(CFLAGS) tests/test_words.c -o test_words
	$(CC) $(CFLAGS) tests/test_sentences.c -o test_sentences
	./test_words
	./test_sentences
	rm -f test_words test_sentences

clean:
	rm -f test_autoswitch test_words test_sentences

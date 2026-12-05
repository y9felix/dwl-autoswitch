#define _GNU_SOURCE

#include <stdlib.h>

#include "alloc_stub.h"

static int fail_realloc;

void
set_fail_realloc(int val)
{
	fail_realloc = val;
}

void *
test_realloc(void *ptr, size_t size)
{
	if (fail_realloc)
		return NULL;
	return realloc(ptr, size);
}

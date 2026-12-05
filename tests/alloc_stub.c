#define _GNU_SOURCE

#include <stdlib.h>

#include "alloc_stub.h"

int fail_realloc;

void *
stub_realloc(void *ptr, size_t size)
{
	if (fail_realloc)
		return NULL;
	return realloc(ptr, size);
}

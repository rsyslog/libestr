/* Exercise allocation boundaries without allocating multi-gigabyte buffers.
 * Only constructors and es_extendBuf touch this synthetic object's header;
 * the test allocator records requests and never promises usable payload.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include "libestr.h"

#define CHECK(c) do { if(!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while(0)

static struct {
	es_str_t header;
	unsigned char sentinel[8];
} object;
static size_t requested;
static unsigned calls;
static int fail;

static void *test_malloc(size_t size)
{
	++calls;
	requested = size;
	return fail ? NULL : &object.header;
}

static void *test_realloc(void *ptr, size_t size)
{
	CHECK(ptr == &object.header);
	return test_malloc(size);
}

#define malloc test_malloc
#define realloc test_realloc
#ifndef LIBESTR_SOURCE
#define LIBESTR_SOURCE "../src/string.c"
#endif
#include LIBESTR_SOURCE
#undef malloc
#undef realloc

static void reset(es_size_t capacity)
{
	object.header.lenStr = capacity;
	object.header.lenBuf = capacity;
	memset(object.sentinel, 0x5a, sizeof(object.sentinel));
	requested = 0;
	calls = 0;
	fail = 0;
}

static void grow(es_size_t capacity, es_size_t extra, es_size_t expected)
{
	es_str_t *s = &object.header;
	reset(capacity);
	CHECK(es_extendBuf(&s, extra) == 0);
	CHECK(calls == 1);
	CHECK(requested == (size_t)expected + sizeof(es_str_t));
	CHECK(s == &object.header);
	CHECK(s->lenBuf == expected);
	CHECK(s->lenStr == capacity);
	CHECK(object.sentinel[0] == 0x5a);
}

int main(void)
{
	es_str_t *s;
	es_size_t limit = (es_size_t)-8;
	size_t maxAlloc = (size_t)-1 - sizeof(es_str_t);
	if(maxAlloc < limit)
		limit = (es_size_t)(maxAlloc & ~(size_t)7);

	grow(0, 1, 1);
	grow(8, 1, 16);
	grow(8, 9, 17);
	grow(limit / 2, 1, 2 * (limit / 2));
	grow(limit / 2 + 1, 1, limit / 2 + 2);
	grow(limit - 1, 1, limit);
	/* This exact upper-half case failed before ever calling realloc. */
	if(UINT_MAX == 4294967295U)
		grow(2147483648U, 1, 2147483649U);

	reset(limit);
	s = &object.header;
	CHECK(es_extendBuf(&s, 1) == ENOMEM);
	CHECK(calls == 0 && s == &object.header && s->lenBuf == limit);
	reset(8);
	CHECK(es_extendBuf(&s, (es_size_t)-1) == ENOMEM);
	CHECK(calls == 0 && s->lenBuf == 8);

	reset(8);
	fail = 1;
	errno = 0;
	CHECK(es_extendBuf(&s, 1) == ENOMEM);
	CHECK(calls == 1 && requested == 16 + sizeof(es_str_t));
	CHECK(s == &object.header && s->lenBuf == 8 && s->lenStr == 8);
	CHECK(object.sentinel[0] == 0x5a);

	reset(0);
	CHECK(es_newStr(limit) == &object.header);
	CHECK(requested == (size_t)limit + sizeof(es_str_t));
	CHECK(object.header.lenStr == 0 && object.header.lenBuf == limit);
	calls = 0;
	CHECK(es_newStr(limit + 1) == NULL && calls == 0);
	CHECK(es_newStr((es_size_t)-1) == NULL && calls == 0);
	reset(0);
	CHECK(es_newStr(9) == &object.header);
	CHECK(requested == 16 + sizeof(es_str_t));
	/* The legacy result conversion is also tested without huge buffers. */
	errno = 0;
	CHECK(es_legacyOffset(1, (es_size_t)INT_MAX) == INT_MAX);
	CHECK(errno == 0);
	CHECK(es_legacyOffset(1, (es_size_t)INT_MAX + 1) == -1);
	CHECK(errno == EOVERFLOW);
	errno = 0;
	CHECK(es_legacyOffset(0, (es_size_t)-1) == -1 && errno == 0);
	CHECK(es_legacyOffset(1, (es_size_t)-1) == -1 && errno == EOVERFLOW);
	puts("Allocation and legacy offset boundary checks passed.");
	return 0;
}

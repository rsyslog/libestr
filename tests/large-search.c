/* Opt-in integration test: needs more than 2 GiB of virtual address space.
 * calloc provides a valid zero-filled string fixture; unlike a giant memset,
 * this can use demand-zero pages on hosts supporting them.
 */
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <errno.h>
#include "libestr.h"

#define CHECK(c) do { if(!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while(0)

int main(void)
{
	es_str_t *s, *needle, *upper;
	es_size_t n, target, offset;
	size_t total;
	int k, legacy;

	if(getenv("LIBESTR_TEST_LARGE") == NULL || UINT_MAX != 4294967295U
	   || sizeof(size_t) <= sizeof(es_size_t)) {
		puts("Set LIBESTR_TEST_LARGE=1 on a 64-bit host to run large-string checks.");
		return 77;
	}
	n = (es_size_t)INT_MAX + 2;
	total = sizeof(es_str_t) + (size_t)n;
	s = calloc(1, total);
	if(s == NULL) {
		puts("Unable to allocate large test fixture.");
		return 77;
	}
	s->lenStr = s->lenBuf = n;
	needle = es_newStrFromCStr("x", 1);
	upper = es_newStrFromCStr("X", 1);
	CHECK(needle != NULL && upper != NULL);
	for(k = 0; k < 2; ++k) {
		target = (es_size_t)INT_MAX + (es_size_t)k;
		es_getBufAddr(s)[target] = 'x';
		offset = 0;
		CHECK(es_strFind(s, needle, &offset) == 1 && offset == target);
		CHECK(es_strCaseFind(s, upper, &offset) == 1 && offset == target);
		errno = 0;
		legacy = es_strContains(s, needle);
		CHECK(legacy == (k == 0 ? INT_MAX : -1));
		CHECK(errno == (k == 0 ? 0 : EOVERFLOW));
		errno = 0;
		legacy = es_strCaseContains(s, upper);
		CHECK(legacy == (k == 0 ? INT_MAX : -1));
		CHECK(errno == (k == 0 ? 0 : EOVERFLOW));
		es_getBufAddr(s)[target] = 0;
	}
	/* Real realloc and append beyond 2 GiB, not only arithmetic stubs. */
	CHECK(es_addChar(&s, '!') == 0);
	CHECK(es_strlen(s) == n + 1);
	CHECK(es_getBufAddr(s)[0] == 0 && es_getBufAddr(s)[n - 1] == 0);
	CHECK(es_getBufAddr(s)[n] == '!');
	es_deleteStr(s);
	es_deleteStr(needle);
	es_deleteStr(upper);
	puts("Large search offsets and actual buffer growth passed.");
	return 0;
}

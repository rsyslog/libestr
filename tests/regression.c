/* Regression tests for the public API; checks remain enabled in release builds. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <ctype.h>
#include <errno.h>
#include "libestr.h"

#define CHECK(c) do { if(!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while(0)

static es_str_t *str(const char *p, es_size_t n)
{
	es_str_t *s = es_newStrFromCStr(p, n);
	CHECK(s != NULL);
	return s;
}

static void equal(es_str_t *s, const char *p, es_size_t n)
{
	CHECK(es_strlen(s) == n);
	CHECK(n == 0 || memcmp(es_getBufAddr(s), p, n) == 0);
}

static void escapes(void)
{
	static const struct { const char *in, *out; es_size_t n; } cases[] = {
		{"", "", 0}, {"abc", "abc", 3}, {"\\", "\\", 1},
		{"1234567\\", "1234567\\", 8}, {"\\n\\", "\n\\", 2},
		{"\\x", "\\x", 2}, {"\\n\\x", "\n\\x", 3},
		{"\\x4", "\\x4", 3}, {"\\x4z", "\\x4z", 4},
		{"\\x41", "A", 1}, {"\\x00", "\0", 1},
		{"\\x4142", "A42", 3}, {"\\q", "\\q", 2},
		{"\\0\\a\\b\\f\\n\\r\\t\\'\\\"\\?\\\\", "\0\a\b\f\n\r\t'\"?\\", 11}
	};
	size_t i;
	for(i = 0; i < sizeof(cases)/sizeof(cases[0]); ++i) {
		es_str_t *s = str(cases[i].in, (es_size_t)strlen(cases[i].in));
		es_unescapeStr(s);
		equal(s, cases[i].out, cases[i].n);
		es_deleteStr(s);
	}
}

static int sign(int n) { return (n > 0) - (n < 0); }

static void comparisons(void)
{
	unsigned char a[17], b[17];
	es_size_t na, nb, n, i;
	for(i = 0; i < sizeof(a); ++i) { a[i] = 'A'; b[i] = 'a'; }
	for(na = 0; na <= sizeof(a); ++na)
		for(nb = 0; nb <= sizeof(b); ++nb) {
			es_str_t *s = str((char*)a, na), *t = str((char*)b, nb);
			for(n = 0; n <= 18; ++n) {
				int expected = n <= na && n <= nb ? 0 : sign((int)na - (int)nb);
				CHECK(sign(es_strncasecmp(s,t,n)) == expected);
			}
			es_deleteStr(s); es_deleteStr(t);
		}
	for(i = 0; i <= UCHAR_MAX; ++i) {
		unsigned char x = (unsigned char)i, y = (unsigned char)tolower(x);
		es_str_t *s = str((char*)&x,1), *t = str((char*)&y,1);
		CHECK(es_strncasecmp(s,t,1) == 0);
		es_deleteStr(s); es_deleteStr(t);
	}
	{
		es_str_t *s = str("b",1), *t = str("A",1);
		CHECK(es_strncasecmp(s,t,1) > 0);
		CHECK(es_strncasecmp(t,s,1) < 0);
		es_deleteStr(s); es_deleteStr(t);
	}
}

static void appends(void)
{
	es_str_t *s = str("12345678",8), *old;
	CHECK(es_addStr(&s,s) == 0);
	equal(s,"1234567812345678",16);
	CHECK(es_addBuf(&s,(const char*)es_getBufAddr(s)+2,6) == 0);
	equal(s,"1234567812345678345678",22);
	es_deleteStr(s);
	s = es_newStr(32); CHECK(s != NULL);
	CHECK(es_addBuf(&s,"abc",3) == 0);
	CHECK(es_addStr(&s,s) == 0);
	equal(s,"abcabc",6);
	old = s;
	CHECK(es_addBuf(&s,"x",UINT_MAX) == ENOMEM);
	CHECK(s == old); equal(s,"abcabc",6);
	CHECK(es_addBuf(&s,(const char*)es_getBufAddr(s)+31,2) == EINVAL);
	CHECK(s == old); equal(s,"abcabc",6);
	es_deleteStr(s);
	s = es_newStr(0); CHECK(s != NULL);
	CHECK(es_addStr(&s,s) == 0);
	CHECK(es_addChar(&s,'x') == 0);
	equal(s,"x",1); es_deleteStr(s);
}

static void numbers(void)
{
	static const struct { const char *in; long long value; int ok; } cases[] = {
		{"",0,0}, {"-",0,0}, {"-0",0,1}, {"0",0,1},
		{"123",123,1}, {"-123",-123,1}, {"123x",123,0},
		{"0x",0,0}, {"0xFF",255,1}, {"077",63,1}, {"08",0,0},
		{"9223372036854775807",LLONG_MAX,1},
		{"9223372036854775808",LLONG_MAX,0},
		{"-9223372036854775808",LLONG_MIN,1},
		{"-9223372036854775809",LLONG_MIN,0},
		{"0x7fffffffffffffff",LLONG_MAX,1},
		{"0x8000000000000000",LLONG_MAX,0},
		{"0777777777777777777777",LLONG_MAX,1},
		{"01000000000000000000000",LLONG_MAX,0}
	};
	size_t i;
	for(i = 0; i < sizeof(cases)/sizeof(cases[0]); ++i) {
		int ok = -1;
		es_str_t *s = str(cases[i].in,(es_size_t)strlen(cases[i].in));
		CHECK(es_str2num(s,&ok) == cases[i].value); CHECK(ok == cases[i].ok);
		CHECK(es_str2num(s,NULL) == cases[i].value);
		es_deleteStr(s);
	}
	{
		const long long values[] = {0,1,-1,LLONG_MAX,LLONG_MIN};
		for(i = 0; i < sizeof(values)/sizeof(values[0]); ++i) {
			int ok;
			es_str_t *s = es_newStrFromNumber(values[i]); CHECK(s != NULL);
			CHECK(es_str2num(s,&ok) == values[i]); CHECK(ok == 1);
			es_deleteStr(s);
		}
	}
}

static void conversions(void)
{
	const char bytes[] = {'a',0,'b',0};
	const char *esc[] = {NULL,"","?","<NUL>"};
	const char *want[] = {"ab","ab","a?b?","a<NUL>b<NUL>"};
	es_str_t *s = str(bytes,4), *t;
	size_t i;
	for(i = 0; i < 4; ++i) {
		char *out = es_str2cstr(s,esc[i]); CHECK(out != NULL);
		CHECK(strcmp(out,want[i]) == 0); free(out);
	}
	es_deleteStr(s);
	s = str("abc",3);
	t = es_newStrFromSubStr(s,1,UINT_MAX); CHECK(t != NULL);
	equal(t,"bc",2); es_deleteStr(t);
	t = es_newStrFromSubStr(s,UINT_MAX,UINT_MAX); CHECK(t != NULL);
	equal(t,"",0); es_deleteStr(t);
	t = es_strdup(s); CHECK(t != NULL); equal(t,"abc",3); es_deleteStr(t);
	t = str("",0);
	CHECK(es_strContains(s,t) == 0); CHECK(es_strCaseContains(s,t) == 0);
	es_deleteStr(t);
	t = str("B",1);
	CHECK(es_strContains(s,t) == -1); CHECK(es_strCaseContains(s,t) == 1);
	es_deleteStr(t); es_deleteStr(s);
	CHECK(es_newStr(UINT_MAX) == NULL);
}


static void searches(void)
{
	static const struct {
		const char *haystack, *needle;
		es_size_t haylen, needlelen, offset;
		int exact, folded;
	} cases[] = {
		{"", "", 0, 0, 0, 1, 1},
		{"", "a", 0, 1, 0, 0, 0},
		{"abc", "", 3, 0, 0, 1, 1},
		{"abc", "abc", 3, 3, 0, 1, 1},
		{"abc", "AbC", 3, 3, 0, 0, 1},
		{"abc", "c", 3, 1, 2, 1, 1},
		{"abc", "C", 3, 1, 2, 0, 1},
		{"abc", "abcd", 3, 4, 0, 0, 0},
		{"abc", "x", 3, 1, 0, 0, 0},
		{"ababab", "bab", 6, 3, 1, 1, 1},
		{"a\0b\0", "\0b", 4, 2, 1, 1, 1},
		{"\xff\0\x80", "\x80", 3, 1, 2, 1, 1}
	};
	size_t i;
	for(i = 0; i < sizeof(cases)/sizeof(cases[0]); ++i) {
		es_str_t *s = str(cases[i].haystack, cases[i].haylen);
		es_str_t *t = str(cases[i].needle, cases[i].needlelen);
		es_size_t offset = (es_size_t)-1;
		errno = EDOM;
		CHECK(es_strFind(s, t, &offset) == cases[i].exact);
		CHECK(offset == (cases[i].exact ? cases[i].offset : (es_size_t)-1));
		CHECK(errno == EDOM);
		CHECK(es_strFind(s, t, NULL) == cases[i].exact);
		CHECK(es_strContains(s, t) == (cases[i].exact ? (int)cases[i].offset : -1));
		CHECK(errno == EDOM);
		offset = (es_size_t)-1;
		CHECK(es_strCaseFind(s, t, &offset) == cases[i].folded);
		CHECK(offset == (cases[i].folded ? cases[i].offset : (es_size_t)-1));
		CHECK(es_strCaseFind(s, t, NULL) == cases[i].folded);
		CHECK(es_strCaseContains(s, t) == (cases[i].folded ? (int)cases[i].offset : -1));
		CHECK(errno == EDOM);
		es_deleteStr(s);
		es_deleteStr(t);
	}
}

int main(void)
{
	escapes(); comparisons(); appends(); numbers(); conversions(); searches();
	puts("All regression checks passed.");
	return 0;
}

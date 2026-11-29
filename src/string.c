/**
 * @file string.c
 * Implements string handling
 *
 * @note: for efficiency reasons, later builds may spread the
 * individual functions across different source modules. I was a
 * bit lazy to do this right now and I am totally unsure if it
 * really is worth the effort.
 *//*
 * libestr - some essentials for string handling (and a bit more)
 * Copyright 2010 by Rainer Gerhards and Adiscon GmbH.
 *
 * This file is part of libestr.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *       http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include "config.h"
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>

#include "libestr.h"

#define ERR_ABORT {r = 1; goto done; }

#if 1 /* !defined(NDEBUG) TODO: decide if we want this or not! */
#	define CHECK_STR
#	define ASSERT_STR(s)
#else
#	define CHECK_STR
		if(s->objID != ES_STRING_OID) { \
			r = -1; \
			goto done; \
		}
#	define ASSERT_STR(s) assert((s)->objID == ES_STRING_OID)
#endif /* #if !defined(NDEBUG) */


/* ------------------------------ HELPERS ------------------------------ */

/**
 * Extend string buffer.
 * This is called if the size is insufficient. Note that the string
 * pointer will be changed.
 * @param[in/out] ps pointer to (pointo to) string to be extened
 * @param[in] minNeeded minimum number of additional bytes needed
 * @returns 0 on success, something else otherwise
 */
int
es_extendBuf(es_str_t **ps, es_size_t minNeeded)
{
	int r = 0;
	es_str_t *s = *ps;
	es_size_t newSize;
	es_size_t newAlloc;

	ASSERT_STR(s);
	/* first compute the new size needed */
	if(minNeeded > s->lenBuf) {
		newSize = s->lenBuf + minNeeded;
	} else {
		if (s->lenBuf > ((es_size_t)-1) / 2) {
			newSize = (es_size_t)-1;
		} else {
			newSize = 2 * s->lenBuf;
		}
	}
	if(newSize < minNeeded || newSize < s->lenBuf) { /* overflow? */
		r = ENOMEM;
		goto done;
	}

	newAlloc = newSize + sizeof(es_str_t);
	if(newAlloc < newSize) { /* overflow? */
		r = ENOMEM;
		goto done;
	}

	if((s = realloc(s, newAlloc)) == NULL) {
		r = ENOMEM;
		goto done;
	}
	s->lenBuf = newSize;
	*ps = s;

done:
	return r;
}


/* ------------------------------ END HELPERS ------------------------------ */

es_str_t *
es_newStr(es_size_t lenhint)
{
	es_str_t *s;
	/* we round length to a multiple of 8 in the hope to reduce
	 * memory fragmentation.
	 */
	if(lenhint > (es_size_t)-8) { /* overflow check for alignment */
		s = NULL;
		goto done;
	}
	if(lenhint & 0x07)
		lenhint = lenhint - (lenhint & 0x07) + 8;

	if(sizeof(es_str_t) + lenhint < lenhint) { /* overflow? */
		s = NULL;
		goto done;
	}
	if((s = malloc(sizeof(es_str_t) + lenhint)) == NULL)
		goto done;

#	ifndef NDEBUG
	/*s->objID = ES_STRING_OID;*/
#	endif
	s->lenBuf = lenhint;
	s->lenStr = 0;

done:
	return s;
}


es_str_t*
es_newStrFromCStr(const char *cstr, es_size_t len)
{
	es_str_t *s;
	
	if((s = es_newStr(len)) == NULL) goto done;
	memcpy(es_getBufAddr(s), cstr, len);
	s->lenStr = len;

done:
	return s;
}


es_str_t*
es_newStrFromBuf(char *buf, es_size_t len)
{
	es_str_t *s;
	
	if((s = es_newStr(len)) == NULL) goto done;

	memcpy(es_getBufAddr(s), buf, len);
	s->lenStr = len;

done:
	return s;
}


es_str_t*
es_newStrFromNumber(long long num)
{
	/* Digits are written from the end of the buffer towards its start.
	 * The magnitude is computed in unsigned arithmetic, so LLONG_MIN
	 * needs no special case. 64 bits give at most 19 digits plus sign.
	 */
	char out[24];
	es_size_t pos = sizeof(out);
	unsigned long long mag;
	es_str_t *s;

	mag = (num < 0) ? 0ULL - (unsigned long long)num : (unsigned long long)num;
	do {
		out[--pos] = (char)('0' + (int)(mag % 10));
		mag /= 10;
	} while(mag != 0);
	if(num < 0)
		out[--pos] = '-';

	s = es_newStrFromCStr(out + pos, (es_size_t)sizeof(out) - pos);
	return s;
}


es_str_t*
es_newStrFromSubStr(es_str_t *str, es_size_t start, es_size_t len)
{
	es_str_t *s;
	
	if(start > es_strlen(str))
		return es_newStr(0);
	if(len > es_strlen(str) - start)
		len = es_strlen(str) - start;
	if((s = es_newStr(len)) == NULL) goto done;

	memcpy(es_getBufAddr(s), es_getBufAddr(str)+start, len);
	s->lenStr = len;

done:
	return s;
}

void
es_deleteStr(es_str_t *s)
{
	ASSERT_STR(s);
#	if 0 /*!defined(NDEBUG)*/
	s->objID = ES_STRING_FREED;
#	endif
	free(s);
}


int
es_strbufcmp(es_str_t *s, const unsigned char *buf, es_size_t lenBuf)
{
	int r;
	es_size_t i;
	unsigned char *c;

	ASSERT_STR(s);
	assert(buf != NULL);
	c = es_getBufAddr(s);
	r = 0;	/* assume: strings equal, will be reset if not */
	for(i = 0 ; i < s->lenStr ; ++i) {
		if(i == lenBuf) {
			r = 1; /* strings are so far equal, but second string is smaller */
			break;
		}
		if(c[i] != buf[i]) {
			r = c[i] - buf[i];
			break;
		}
	}
	if(r == 0 && s->lenStr < lenBuf)
		r = -1; /* strings are so far equal, but first string is smaller */
	return r;
}


/* The following is the case-insensitive version of es_strbufcmp. It is
 * a separate function for speed puprposes. However, the code is almost
 * identical to es_strbufcmp, so when that one is updated, changes should
 * be copied over to here as well. The only difference is the tolower()
 * call, so change propagation is easy ;)
 */
int
es_strcasebufcmp(es_str_t *s, const unsigned char *buf, es_size_t lenBuf)
{
	int r;
	es_size_t i;
	unsigned char *c;

	ASSERT_STR(s);
	assert(buf != NULL);
	c = es_getBufAddr(s);
	r = 0;	/* assume: strings equal, will be reset if not */
	for(i = 0 ; i < s->lenStr ; ++i) {
		if(i == lenBuf) {
			r = 1;
			break;
		}
		if(tolower(c[i]) != tolower(buf[i])) {
			r = tolower(c[i]) - tolower(buf[i]);
			break;
		}
	}
	if(r == 0 && s->lenStr < lenBuf)
		r = -1;
	return r;
}
int
es_strncmp(es_str_t *s1, es_str_t *s2, es_size_t len)
{
	int r;
	es_size_t i;
	unsigned char *c1, *c2;

	ASSERT_STR(s1);
	ASSERT_STR(s2);
	c1 = es_getBufAddr(s1);
	c2 = es_getBufAddr(s2);
	r = 0;	/* assume: strings equal, will be reset if not */
	for(i = 0 ; i < len ; ++i) {
		if(i >= s1->lenStr) {
			if(i >= s2->lenStr) {
				break; /* we are done, match ready */
			} else {
				r = -1; /* first string smaller --> less */
				break;
			}
		} else {
			if(i >= s2->lenStr) {
				r = 1; /* first string smaller --> greater */
				break;
			} else {
				if(c1[i] != c2[i]) {
					r = c1[i] - c2[i];
					break;
				}
			}
		}
	}
	return r;
}


/* The following is the case-insensitive version of es_strContains. It is
 * a separate function for speed puprposes. However, the code is almost
 * identical to es_strContains, so when that one is updated, changes should
 * be copied over to here as well. The only difference is the tolower()
 * call, so change propagation is easy ;)
 */
int
es_strncasecmp(es_str_t *s1, es_str_t *s2, es_size_t len)
{
	int r;
	es_size_t i;
	unsigned char *c1, *c2;

	ASSERT_STR(s1);
	ASSERT_STR(s2);
	c1 = es_getBufAddr(s1);
	c2 = es_getBufAddr(s2);
	r = 0;	/* assume: strings equal, will be reset if not */
	for(i = 0 ; i < len ; ++i) {
		if(i >= s1->lenStr) {
			if(i >= s2->lenStr) {
				break; /* we are done, match ready */
			} else {
				r = -1; /* first string smaller --> less */
				break;
			}
		} else {
			if(i >= s2->lenStr) {
				r = 1; /* first string smaller --> greater */
				break;
			} else {
				if(tolower(c1[i]) != tolower(c2[i])) {
					r = tolower(c1[i]) - tolower(c2[i]);
					break;
				}
			}
		}
	}
	return r;
}


int
es_strContains(es_str_t *s1, es_str_t *s2)
{
	es_size_t i, j;
	es_size_t max;
	unsigned char *c1, *c2;
	int r;
	
	r = -1;
	if(s2->lenStr > s1->lenStr) {
		/* can not be contained ;) */
		goto done;
	}

	c1 = es_getBufAddr(s1);
	c2 = es_getBufAddr(s2);
	max = s1->lenStr - s2->lenStr + 1;
	for(i = 0 ; i < max ; ++i) {
		for(j = 0 ; j < s2->lenStr; ++j) {
			if(c1[i+j] != c2[j])
				break;
		}
		if(j == s2->lenStr) {
			r = i;
			break;
		}
	}

done:	return r;
}


/* The following is the case-insensitive version of es_strContains. It is
 * a separate function for speed puprposes. However, the code is almost
 * identical to es_strContains, so when that one is updated, changes should
 * be copied over to here as well. The only difference is the tolower()
 * call, so change propagation is easy ;)
 */
int
es_strCaseContains(es_str_t *s1, es_str_t *s2)
{
	es_size_t i, j;
	es_size_t max;
	unsigned char *c1, *c2;
	int r;
	
	r = -1;
	if(s2->lenStr > s1->lenStr) {
		/* can not be contained ;) */
		goto done;
	}

	c1 = es_getBufAddr(s1);
	c2 = es_getBufAddr(s2);
	max = s1->lenStr - s2->lenStr + 1;
	for(i = 0 ; i < max ; ++i) {
		for(j = 0 ; j < s2->lenStr; ++j) {
			if(tolower(c1[i+j]) != tolower(c2[j]))
				break;
		}
		if(j == s2->lenStr) {
			r = i;
			break;
		}
	}

done:	return r;
}


int
es_addChar(es_str_t **ps, const unsigned char c)
{
	int r = 0;

	if((*ps)->lenStr >= (*ps)->lenBuf) {
		if((r = es_extendBuf(ps, 1)) != 0) goto done;
	}

	/* ok, when we reach this, we have sufficient memory */
	*(es_getBufAddr(*ps) + (*ps)->lenStr++) = c;

done:
	return r;
}


int
es_addBuf(es_str_t **ps1, const char *buf, es_size_t lenBuf)
{
	int r;
	es_size_t newlen;
	es_str_t *s1 = *ps1;
	uintptr_t source, base;
	es_size_t offset = 0;
	int internal;

	ASSERT_STR(s1);
	if(lenBuf == 0) {
		r = 0;
		goto done;
	}

	newlen = s1->lenStr + lenBuf;
	if(newlen < s1->lenStr) {
		r = ENOMEM;
		goto done;
	}
	/* Preserve a source inside our own buffer across realloc. Comparing
	 * unrelated pointers directly would itself be undefined in C. */
	source = (uintptr_t)buf;
	base = (uintptr_t)es_getBufAddr(s1);
	internal = source >= base && source - base < s1->lenBuf;
	if(internal) {
		offset = (es_size_t)(source - base);
		if(lenBuf > s1->lenBuf - offset) {
			r = EINVAL;
			goto done;
		}
	}
	if(s1->lenBuf < newlen) {
		/* we need to extend */
		if((r = es_extendBuf(ps1, newlen - s1->lenBuf)) != 0) goto done;
		s1 = *ps1;
	}
	if(internal)
		buf = (const char*)es_getBufAddr(s1) + offset;
	
	/* do the actual copy, we now *have* the space required */
	memmove(es_getBufAddr(s1)+s1->lenStr, buf, lenBuf);
	s1->lenStr = newlen;
	r = 0; /* all well */

done:
	return r;
}


char *
es_str2cstr(es_str_t *s, const char *nulEsc)
{
	char *cstr;
	size_t lenEsc;
	size_t nbrNUL;
	es_size_t i;
	size_t iDst;
	unsigned char *c;

	/* detect number of NULs inside string */
	c = es_getBufAddr(s);
	nbrNUL = 0;
	for(i = 0 ; i < s->lenStr ; ++i) {
		if(c[i] == 0x00)
			++nbrNUL;
	}

	if(nbrNUL == 0) {
		/* no special handling needed */
		if((cstr = malloc((size_t)s->lenStr + 1)) == NULL) goto done;
		if(s->lenStr > 0)
			memcpy(cstr, c, s->lenStr);
		cstr[s->lenStr] = '\0';
	} else {
		/* we have NUL bytes present and need to process them
		 * during creation of the C string.
		 */
		lenEsc = (nulEsc == NULL) ? 0 : strlen(nulEsc);
		size_t nbrNUL_sz = (size_t)nbrNUL;
		size_t lenStr_sz = (size_t)s->lenStr;
		size_t allocSize = lenStr_sz + 1;
		if (lenEsc > 1) {
			if (nbrNUL_sz > (((size_t)-1) - allocSize) / (lenEsc - 1)) {
				cstr = NULL;
				goto done;
			}
			allocSize += nbrNUL_sz * (lenEsc - 1);
		}
		if((cstr = malloc(allocSize)) == NULL)
			goto done;
		for(i = iDst = 0 ; i < s->lenStr ; ++i) {
			if(c[i] == 0x00) {
				if(lenEsc == 1) {
					cstr[iDst++] = *nulEsc;
				} else if(lenEsc > 1) {
					memcpy(cstr + iDst, nulEsc, lenEsc);
					iDst += lenEsc;
				}
			} else {
				cstr[iDst++] = c[i];
			}
		}
		cstr[iDst] = '\0';
	}

done:
	return cstr;
}

/*helpers to es_str2num */
/* startindex is provided for decimal to cover '-' */
static inline long long
es_str2num_dec(es_str_t *s, unsigned i, int bNegative, int *bSuccess)
{
	long long num;
	unsigned char *c;
	int digit_val;
	long long max_div_10 = LLONG_MAX / 10;
	int max_mod_10 = LLONG_MAX % 10;
	long long min_div_10 = LLONG_MIN / 10;
	int min_mod_10 = LLONG_MIN % 10;

	num = 0;
	c = es_getBufAddr(s);
	while(i < s->lenStr && isdigit(c[i])) {
		digit_val = c[i] - '0';
		if (bNegative) {
			if (num < min_div_10 || (num == min_div_10 && -digit_val < min_mod_10)) {
				num = LLONG_MIN;
				if (bSuccess != NULL) *bSuccess = 0;
				while (++i < s->lenStr && isdigit(c[i]));
				break;
			}
			num = num * 10 - digit_val;
		} else {
			if (num > max_div_10 || (num == max_div_10 && digit_val > max_mod_10)) {
				num = LLONG_MAX;
				if (bSuccess != NULL) *bSuccess = 0;
				while (++i < s->lenStr && isdigit(c[i]));
				break;
			}
			num = num * 10 + digit_val;
		}
		++i;
	}
	if(bSuccess != NULL && *bSuccess != 0)
		*bSuccess = (i == s->lenStr && i > (unsigned)bNegative) ? 1 : 0;
	return num;
}
static inline long long
es_str2num_oct(es_str_t *s, int *bSuccess)
{
	long long num;
	unsigned char *c;
	unsigned i;
	int digit_val;
	long long max_div_8 = LLONG_MAX / 8;
	int max_mod_8 = LLONG_MAX % 8;

	i = 0;
	num = 0;
	c = es_getBufAddr(s);
	while(i < s->lenStr && (c[i] >= '0' && c[i] <= '7')) {
		digit_val = c[i] - '0';
		if (num > max_div_8 || (num == max_div_8 && digit_val > max_mod_8)) {
			num = LLONG_MAX;
			if (bSuccess != NULL) *bSuccess = 0;
			while (++i < s->lenStr && (c[i] >= '0' && c[i] <= '7'));
			break;
		}
		num = num * 8 + digit_val;
		++i;
	}
	if(bSuccess != NULL && *bSuccess != 0)
		*bSuccess = (i == s->lenStr) ? 1 : 0;
	return num;
}
static inline long long
es_str2num_hex(es_str_t *s, int *bSuccess)
{
	long long num;
	unsigned char *c;
	unsigned i;
	int digit_val;
	long long max_div_16 = LLONG_MAX / 16;
	int max_mod_16 = LLONG_MAX % 16;

	i = 2;
	num = 0;
	c = es_getBufAddr(s);
	while(i < s->lenStr && isxdigit(c[i])) {
		digit_val = isdigit(c[i]) ? (c[i] - '0') : (tolower(c[i]) - 'a' + 10);
		if (num > max_div_16 || (num == max_div_16 && digit_val > max_mod_16)) {
			num = LLONG_MAX;
			if (bSuccess != NULL) *bSuccess = 0;
			while (++i < s->lenStr && isxdigit(c[i]));
			break;
		}
		num = num * 16 + digit_val;
		++i;
	}
	if(bSuccess != NULL && *bSuccess != 0)
		*bSuccess = (i == s->lenStr && i > 2) ? 1 : 0;
	return num;
}
/*end helpers to es_str2num */

long long
es_str2num(es_str_t *s, int *bSuccess)
{
	long long num;
	unsigned char *c;
	if(s->lenStr == 0) {
		num = 0;
		if(bSuccess != NULL)
			*bSuccess = 0;
		goto done;
	}

	if (bSuccess != NULL)
		*bSuccess = 1; /* initialize as success */

	c = es_getBufAddr(s);
	if(c[0] == '-') {
		num = es_str2num_dec(s, 1, 1, bSuccess);
	} else if(c[0] == '0') {
		if(s->lenStr > 1 && c[1] == 'x') {
			num = es_str2num_hex(s, bSuccess);
		} else {
			num = es_str2num_oct(s, bSuccess);
		}
	} else { /* decimal */
		num = es_str2num_dec(s, 0, 0, bSuccess);
	}

done:	return num;
}


/**
 * Get numerical value of a hex digit. This is a helper function.
 * @param[in] c a character containing 0..9, A..Z, a..z anything else
 * is an (undetected) error.
 */
static inline int hexDigitVal(char c)
{
	int r;
	if(c < 'A')
		r = c - '0';
	else if(c < 'a')
		r = c - 'A' + 10;
	else
		r = c - 'a' + 10;
	return r;
}

/* Translate the letter after a backslash for the single-character
 * escapes. Returns 1 and stores the byte in *out if the letter is one
 * of them, 0 otherwise. Hex escapes are not handled here.
 */
static int
singleCharEscape(const unsigned char letter, unsigned char *const out)
{
	static const char letters[] = "0abfnrt'\"?\\";
	static const unsigned char bytes[] =
		{ '\0', '\a', '\b', '\f', '\n', '\r', '\t', '\'', '"', '?', '\\' };
	const char *hit;

	if(letter == '\0')
		return 0;
	hit = strchr(letters, letter);
	if(hit == NULL)
		return 0;
	*out = bytes[hit - letters];
	return 1;
}

/* Unescape the character at c[*iSrc] into c[iDst] (iDst <= *iSrc).
 * On return, *iSrc points to the last source byte consumed.
 * A backslash that does not start a valid escape (end of string,
 * unknown letter, short or malformed \x) is copied as a literal
 * backslash; the bytes after it are then processed as normal text.
 * This keeps es_unescapeStr() compatible with existing callers.
 */
static inline void
doUnescape(unsigned char *c, es_size_t lenStr, es_size_t *iSrc, es_size_t iDst)
{
	const es_size_t avail = lenStr - *iSrc; /* bytes left, incl. this one */
	unsigned char val;

	if(c[*iSrc] != '\\') {
		c[iDst] = c[*iSrc];
	} else if(avail >= 2 && singleCharEscape(c[*iSrc + 1], &val)) {
		c[iDst] = val;
		*iSrc += 1;
	} else if(avail >= 4 && c[*iSrc + 1] == 'x'
		  && isxdigit(c[*iSrc + 2]) && isxdigit(c[*iSrc + 3])) {
		c[iDst] = (unsigned char)((hexDigitVal(c[*iSrc + 2]) << 4)
					  + hexDigitVal(c[*iSrc + 3]));
		*iSrc += 3;
	} else {
		c[iDst] = '\\';
	}
}

void
es_unescapeStr(es_str_t *s)
{
	es_size_t iSrc, iDst;
	unsigned char *c;
	assert(s != NULL);

	c = es_getBufAddr(s);
	/* scan for first escape sequence (if we are luky, there is none!) */
	iSrc = 0;
	while(iSrc < s->lenStr && c[iSrc] != '\\')
		++iSrc;
	/* now we have a sequence or end of string. In any case, we process
	 * all remaining characters (maybe 0!) and unescape.
	 */
	if(iSrc != s->lenStr) {
		iDst = iSrc;
		while(iSrc < s->lenStr) {
			doUnescape(c, s->lenStr, &iSrc, iDst);
			++iSrc;
			++iDst;
		}
		s->lenStr = iDst;
	}
}

void
es_tolower(es_str_t *s)
{
	es_size_t i;

	for(i = 0 ; i < s->lenStr ; ++i)
		es_getBufAddr(s)[i] = tolower(es_getBufAddr(s)[i]);
}

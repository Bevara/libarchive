/*
 *  What libarchive takes from the C library and that the player does not
 *  export to its modules: the conversion of file names between character sets,
 *  and dates. Names are UTF-8 here, and the dates of an archive are not used.
 */
#ifdef __EMSCRIPTEN__

#include <langinfo.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>

size_t __ctype_get_mb_cur_max(void)
{
	return 4;
}

char *nl_langinfo(nl_item item)
{
	return item == CODESET ? "UTF-8" : "";
}

size_t mbrtowc(wchar_t *restrict wc, const char *restrict s, size_t n, mbstate_t *restrict state)
{
	const unsigned char *p = (const unsigned char *)s;
	unsigned int c, len, i;

	(void)state;
	if (!s)
		return 0;
	if (!n)
		return (size_t)-2;
	c = p[0];
	len = c < 0x80 ? 1 : (c >= 0xc2 && c < 0xe0) ? 2 : (c >= 0xe0 && c < 0xf0) ? 3 : (c >= 0xf0 && c < 0xf5) ? 4 : 0;
	if (!len)
		return (size_t)-1;
	if (len > 1)
		c &= 0x7f >> len;
	for (i = 1; i < len; i++)
	{
		if (i >= n)
			return (size_t)-2;
		if ((p[i] & 0xc0) != 0x80)
			return (size_t)-1;
		c = c << 6 | (p[i] & 0x3f);
	}
	if (wc)
		*wc = (wchar_t)c;
	return c ? len : 0;
}

size_t wcrtomb(char *restrict s, wchar_t wc, mbstate_t *restrict state)
{
	unsigned int c = (unsigned int)wc, len = c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4, i;

	(void)state;
	if (!s)
		return 1;
	if (c >= 0x110000)
		return (size_t)-1;
	if (len == 1)
	{
		s[0] = (char)c;
		return 1;
	}
	for (i = len - 1; i; i--, c >>= 6)
		s[i] = (char)(0x80 | (c & 0x3f));
	s[0] = (char)(0xf00 >> len | c);
	return len;
}

size_t wcslen(const wchar_t *s)
{
	const wchar_t *p = s;
	while (*p) p++;
	return (size_t)(p - s);
}

wchar_t *wcschr(const wchar_t *s, wchar_t c)
{
	for (; *s; s++)
		if (*s == c)
			return (wchar_t *)s;
	return c ? NULL : (wchar_t *)s;
}

wchar_t *wmemmove(wchar_t *d, const wchar_t *s, size_t n)
{
	return (wchar_t *)memmove(d, s, n * sizeof(wchar_t));
}

lldiv_t lldiv(long long a, long long b)
{
	lldiv_t r;
	r.quot = a / b;
	r.rem = a % b;
	return r;
}

struct tm *localtime_r(const time_t *restrict t, struct tm *restrict tm)
{
	(void)t;
	memset(tm, 0, sizeof(*tm));
	return tm;
}

struct tm *gmtime(const time_t *t)
{
	static struct tm tm;
	return localtime_r(t, &tm);
}

/* only called by libarchive on a misuse of its interface */
_Noreturn void exit(int status)
{
	(void)status;
	abort();
}

#endif

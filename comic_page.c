/*
 *			GPAC - Multimedia Framework C SDK
 *
 *  This file is part of GPAC / comic book demultiplexer filters.
 *
 *  Which files of a comic book are pages, and which page comes first: numbers
 *  are compared as numbers, as readers of comic books do.
 *
 *  This file and comic_page.h are the same in comiczip, libarchive and comic7z,
 *  and dmx_comic.c is but for what each one reads.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "comic_page.h"

static const char *picture_exts[] = {
	"jpg", "jpeg", "jpe", "jfif", "png", "webp", "gif", "bmp", "tif", "tiff",
	"jp2", "j2k", "avif", "jxl", "heic", "heif", "jxr", "wdp", "hdp",
	"pbm", "pgm", "ppm", "pnm", "pam", "tga", "pcx", "qoi", NULL
};

static int lower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

static int is_digit(int c)
{
	return c >= '0' && c <= '9';
}

static int same_word(const char *a, const char *b)
{
	while (*a && lower((unsigned char)*a) == lower((unsigned char)*b)) { a++; b++; }
	return !*a && !*b;
}

static const char *base_name(const char *path)
{
	const char *base = path, *p;
	for (p = path; *p; p++)
		if (*p == '/' || *p == '\\')
			base = p + 1;
	return base;
}

static int cba_is_page(const char *path)
{
	const char *base = base_name(path), *dot = strrchr(base, '.');
	int i;

	/* what macOS leaves in archives: "._" files that carry a picture's name */
	if (base[0] == '.' || !strncmp(path, "__MACOSX/", 9) || strstr(path, "/__MACOSX/"))
		return 0;
	if (!dot)
		return 0;
	for (i = 0; picture_exts[i]; i++)
		if (same_word(dot + 1, picture_exts[i]))
			return 1;
	return 0;
}

/* page2 before page10, and case ignored */
static int compare_names(const char *a, const char *b)
{
	while (*a && *b)
	{
		if (is_digit((unsigned char)*a) && is_digit((unsigned char)*b))
		{
			size_t la = 0, lb = 0;
			int d;
			while (*a == '0') a++;
			while (*b == '0') b++;
			while (is_digit((unsigned char)a[la])) la++;
			while (is_digit((unsigned char)b[lb])) lb++;
			if (la != lb)
				return la < lb ? -1 : 1;
			d = strncmp(a, b, la);
			if (d)
				return d;
			a += la;
			b += lb;
		}
		else
		{
			int ca = lower((unsigned char)*a), cb = lower((unsigned char)*b);
			/* a folder's own files come before those of longer names */
			if (ca == '/' || ca == '\\') ca = 1;
			if (cb == '/' || cb == '\\') cb = 1;
			if (ca != cb)
				return ca - cb;
			a++;
			b++;
		}
	}
	return (unsigned char)*a - (unsigned char)*b;
}

int cba_add(CBAPage *page, const char *name, double where)
{
	CBAName *list = page->list;
	size_t len = strlen(name) + 1;

	if (!cba_is_page(name))
		return CBA_OK;
	if (page->pages == page->room)
	{
		unsigned int room = page->room ? page->room * 2 : 64;
		list = (CBAName *)realloc(list, room * sizeof(CBAName));
		if (!list)
			return CBA_ERR_MEMORY;
		page->list = list;
		page->room = room;
	}
	list[page->pages].name = (char *)malloc(len);
	if (!list[page->pages].name)
		return CBA_ERR_MEMORY;
	memcpy(list[page->pages].name, name, len);
	list[page->pages++].where = where;
	return CBA_OK;
}

static int compare_pages(const void *a, const void *b)
{
	const CBAName *x = (const CBAName *)a, *y = (const CBAName *)b;
	int d = compare_names(x->name, y->name);
	return d ? d : x->where < y->where ? -1 : x->where > y->where;
}

double cba_choose(CBAPage *page, unsigned int item)
{
	if (item > page->pages)
		return -1;
	qsort(page->list, page->pages, sizeof(CBAName), compare_pages);
	page->item = item;
	snprintf(page->name, sizeof(page->name), "%s", page->list[item - 1].name);
	return page->list[item - 1].where;
}

void cba_free(CBAPage *page)
{
	unsigned int i;
	for (i = 0; page->list && i < page->pages; i++)
		free(page->list[i].name);
	free(page->list);
	page->list = NULL;
	free(page->data);
	page->data = NULL;
	page->size = 0;
}

/*
 *  A page of a comic book archive. Nothing of GPAC here, so that this part
 *  also builds natively, to be checked and fuzzed.
 */
#ifndef COMIC_PAGE_H
#define COMIC_PAGE_H

#include <stddef.h>

enum
{
	CBA_OK = 0,
	CBA_ERR_ARCHIVE,	/* not an archive, or a broken one */
	CBA_ERR_ENCRYPTED,	/* the pages need a password */
	CBA_ERR_NO_PAGE,	/* an archive without a picture */
	CBA_ERR_ITEM,		/* it has fewer pages than that */
	CBA_ERR_PAGE,		/* the page cannot be extracted */
	CBA_ERR_MEMORY
};

typedef struct
{
	char *name;
	double where;		/* for the filter: how it finds the file again */
} CBAName;

typedef struct
{
	unsigned char *data;	/* the picture file, as it was before archiving */
	size_t size;
	char name[256];		/* its path in the archive */
	unsigned int item;	/* its number, from 1 */
	unsigned int pages;	/* pictures found in the archive */
	CBAName *list;		/* them */
	unsigned int room;
	char message[256];	/* what is wrong with the archive, if anything */
} CBAPage;

/* a page is a picture file; more than this is no page */
#define MAX_PAGE_SIZE ((size_t)256 << 20)
/* an archive that announces more files than this is not a comic book */
#define MAX_ENTRIES 1000000u

/* A file of the archive, kept if it is a page. CBA_OK or CBA_ERR_MEMORY. */
int cba_add(CBAPage *page, const char *name, double where);
/* Once all are there: the page of this number, in reading order. Gives where it
 * is, or -1 if the archive does not have so many. */
double cba_choose(CBAPage *page, unsigned int item);

/* Given by each filter: extracts a page, from 1. The caller always frees page
 * with cba_free. */
int cba_read_page(const unsigned char *data, size_t size, unsigned int item, CBAPage *page);
void cba_free(CBAPage *page);

#endif

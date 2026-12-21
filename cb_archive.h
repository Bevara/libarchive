/*
 *  First page of a comic book archive, read with libarchive. Nothing of GPAC
 *  here, so that this part also builds natively, to be checked and fuzzed.
 */
#ifndef CB_ARCHIVE_H
#define CB_ARCHIVE_H

#include <stddef.h>

enum
{
	CBA_OK = 0,
	CBA_ERR_ARCHIVE,	/* not an archive, or a broken one */
	CBA_ERR_ENCRYPTED,	/* the pages need a password */
	CBA_ERR_NO_PAGE,	/* an archive without a picture */
	CBA_ERR_PAGE,		/* the first page cannot be extracted */
	CBA_ERR_MEMORY
};

typedef struct
{
	unsigned char *data;	/* the picture file, as it was before archiving */
	size_t size;
	char name[256];		/* its path in the archive */
	unsigned int pages;	/* pictures found in the archive */
	char message[256];	/* what libarchive had to say, if anything */
} CBAPage;

/* Extracts the picture whose name comes first. The caller always frees page
 * with cba_free. */
int cba_first_page(const unsigned char *data, size_t size, CBAPage *page);
void cba_free(CBAPage *page);

#endif

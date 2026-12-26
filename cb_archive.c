/*
 *			GPAC - Multimedia Framework C SDK
 *
 *  This file is part of GPAC / comic book archive demultiplexer filter.
 *
 *  Reads a RAR archive and extracts one of its pages, in the order of their
 *  names. An archive does not keep its files in reading order, so it is read
 *  twice: once for the names, once for the page.
 *
 *  Two libraries share the work. unarr (https://github.com/selmf/unarr) reads
 *  RAR up to version 4, solid archives and the compression of RAR 2.x
 *  included, which libarchive lacks; libarchive (https://libarchive.org/)
 *  reads RAR 5, which unarr lacks.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <archive.h>
#include <archive_entry.h>
#include <unarr.h>

#include "comic_page.h"

static const char *entry_name(struct archive_entry *entry)
{
	const char *name = archive_entry_pathname_utf8(entry);
	return name ? name : archive_entry_pathname(entry);
}

static void keep_message(CBAPage *page, struct archive *a)
{
	const char *text = archive_error_string(a);
	snprintf(page->message, sizeof(page->message), "%s", text ? text : "unknown error");
}

static struct archive *open_archive(const unsigned char *data, size_t size, CBAPage *page)
{
	struct archive *a = archive_read_new();
	if (!a)
		return NULL;
	archive_read_support_format_rar5(a);
	if (archive_read_open_memory(a, data, size) != ARCHIVE_OK)
	{
		keep_message(page, a);
		archive_read_free(a);
		return NULL;
	}
	return a;
}

/* ARCHIVE_WARN is a usable entry: a name in a character set of its own */
static int next_entry(struct archive *a, struct archive_entry **entry)
{
	int res;
	do
		res = archive_read_next_header(a, entry);
	while (res == ARCHIVE_RETRY);
	return res;
}

static int read_page(struct archive *a, CBAPage *page)
{
	size_t room = 0;

	for (;;)
	{
		la_ssize_t n;
		if (page->size == room)
		{
			unsigned char *p;
			if (room >= MAX_PAGE_SIZE)
			{
				snprintf(page->message, sizeof(page->message), "the page is larger than %u MB", (unsigned int)(MAX_PAGE_SIZE >> 20));
				return CBA_ERR_PAGE;
			}
			room = room ? room * 2 : (size_t)1 << 18;
			p = (unsigned char *)realloc(page->data, room);
			if (!p)
				return CBA_ERR_MEMORY;
			page->data = p;
		}
		n = archive_read_data(a, page->data + page->size, room - page->size);
		if (n == ARCHIVE_RETRY)
			continue;
		if (n < 0)
		{
			keep_message(page, a);
			return CBA_ERR_PAGE;
		}
		if (!n)
			return page->size ? CBA_OK : CBA_ERR_PAGE;
		page->size += (size_t)n;
	}
}

/* ------------------------------------------------- RAR up to version 4 */

#define RAR4_HEADERS_ENCRYPTED 0x0080	/* of the main header */
#define RAR4_FILE_ENCRYPTED 0x0004	/* of a file header */

static unsigned int rar4_flags(const unsigned char *data, size_t size, size_t header)
{
	/* CRC (2 bytes), type (1), flags (2), little endian */
	return header + 5 <= size ? data[header + 3] | (data[header + 4] << 8) : 0;
}

static int rar4_page(const unsigned char *data, size_t size, unsigned int item, CBAPage *page)
{
	ar_stream *stream;
	ar_archive *ar;
	double where = -1;
	size_t page_size = 0;
	unsigned int entries = 0;
	int res, encrypted = 0;

	if (rar4_flags(data, size, 7) & RAR4_HEADERS_ENCRYPTED)
		return CBA_ERR_ENCRYPTED;
	stream = ar_open_memory(data, size);
	if (!stream)
		return CBA_ERR_MEMORY;
	ar = ar_open_rar_archive(stream);
	if (!ar)
	{
		ar_close(stream);
		return CBA_ERR_ARCHIVE;
	}
	while (entries < MAX_ENTRIES && ar_parse_entry(ar))
	{
		const char *name = ar_entry_get_name(ar);
		entries++;
		if (!name)
			continue;
		if (rar4_flags(data, size, (size_t)ar_entry_get_offset(ar)) & RAR4_FILE_ENCRYPTED)
		{
			encrypted = 1;
			continue;
		}
		if (cba_add(page, name, (double)ar_entry_get_offset(ar)))
		{
			ar_close_archive(ar);
			ar_close(stream);
			return CBA_ERR_MEMORY;
		}
	}
	/* a damaged archive still has the pages listed before the damage */
	if (!ar_at_eof(ar))
		snprintf(page->message, sizeof(page->message), "the list of files is cut short");

	if (page->pages)
	{
		where = cba_choose(page, item);
		/* checks its header again */
		if (where >= 0 && ar_parse_entry_at(ar, (off64_t)where))
			page_size = ar_entry_get_size(ar);
	}
	if (!page->pages)
		res = encrypted ? CBA_ERR_ENCRYPTED : (entries || ar_at_eof(ar)) ? CBA_ERR_NO_PAGE : CBA_ERR_ARCHIVE;
	else if (where < 0)
		res = CBA_ERR_ITEM;
	else if (!page_size || page_size > MAX_PAGE_SIZE)
	{
		snprintf(page->message, sizeof(page->message), page_size ? "the page is larger than %u MB" : "the page is empty", (unsigned int)(MAX_PAGE_SIZE >> 20));
		res = CBA_ERR_PAGE;
	}
	else
	{
		page->data = (unsigned char *)malloc(page_size);
		if (!page->data)
			res = CBA_ERR_MEMORY;
		/* checks the CRC; in a solid archive, decodes what comes before */
		else if (!ar_parse_entry_at(ar, (off64_t)where) || !ar_entry_uncompress(ar, page->data, page_size))
		{
			snprintf(page->message, sizeof(page->message), "damaged data");
			res = CBA_ERR_PAGE;
		}
		else
		{
			page->size = page_size;
			res = CBA_OK;
		}
	}
	ar_close_archive(ar);
	ar_close(stream);
	return res;
}

/* ------------------------------------------------- RAR 5 */

int cba_read_page(const unsigned char *data, size_t size, unsigned int item, CBAPage *page)
{
	struct archive *a;
	struct archive_entry *entry;
	unsigned int index = 0;
	double where;
	int res, encrypted = 0;

	memset(page, 0, sizeof(*page));
	if (size >= 7 && !memcmp(data, "Rar!\x1a\x07\x00", 7))
		return rar4_page(data, size, item, page);

	a = open_archive(data, size, page);
	if (!a)
		return CBA_ERR_ARCHIVE;
	while (index < MAX_ENTRIES)
	{
		const char *name;
		res = next_entry(a, &entry);
		if (res != ARCHIVE_OK && res != ARCHIVE_WARN)
			break;
		index++;
		name = entry_name(entry);
		if (!name || archive_entry_filetype(entry) == AE_IFDIR)
			continue;
		if (archive_entry_is_encrypted(entry))
		{
			encrypted = 1;
			continue;
		}
		if (cba_add(page, name, index))
		{
			archive_read_free(a);
			return CBA_ERR_MEMORY;
		}
	}
	/* a damaged archive still has the pages listed before the damage */
	if (res != ARCHIVE_EOF)
		keep_message(page, a);
	if (!page->pages && archive_read_has_encrypted_entries(a) > 0)
		encrypted = 1;
	archive_read_free(a);
	if (!page->pages)
		return encrypted ? CBA_ERR_ENCRYPTED : (index || res == ARCHIVE_EOF) ? CBA_ERR_NO_PAGE : CBA_ERR_ARCHIVE;

	where = cba_choose(page, item);
	if (where < 0)
		return CBA_ERR_ITEM;
	a = open_archive(data, size, page);
	if (!a)
		return CBA_ERR_ARCHIVE;
	for (index = 0; index < where; index++)
	{
		res = next_entry(a, &entry);
		if (res != ARCHIVE_OK && res != ARCHIVE_WARN)
		{
			keep_message(page, a);
			archive_read_free(a);
			return CBA_ERR_PAGE;
		}
	}
	res = read_page(a, page);
	archive_read_free(a);
	return res;
}

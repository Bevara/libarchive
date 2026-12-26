/*
 *			GPAC - Multimedia Framework C SDK
 *
 *  This file is part of GPAC / comic book demultiplexer filters.
 *
 *  Takes a whole comic book archive and outputs a page, the first by default, as the picture
 *  file it is, for the decoder of its format: JPEG, PNG, WebP, GIF... Each kind
 *  of archive has its filter: comiczip for ZIP and TAR (.cbz, .cbt), libarchive
 *  for RAR (.cbr), comic7z for 7z (.cb7). Archives often have the name of
 *  another kind: such a file goes on, untouched, to the filter that reads it.
 *
 *  comic_format.h says which one this is.
 */

#include <gpac/filters.h>
#include <gpac/constants.h>
#include <string.h>

#include "comic_page.h"
#include "comic_format.h"
#include "meta_json.h"

typedef struct
{
	/* the argument: the page to show, from 1; 0 for the default, the first */
	u32 item;

	GF_FilterPid *ipid, *opid;
	Bool done;
} GF_ComicDmxCtx;

/* the picture formats, by what the file starts with: the name of a page says
 * .jpg for a WebP picture often enough */
static const struct
{
	u32 offset, size;
	const char *magic, *ext, *mime;
} pictures[] = {
	{0, 3, "\xff\xd8\xff", "jpg", "image/jpg"},
	{0, 8, "\x89PNG\r\n\x1a\n", "png", "image/png"},
	{8, 4, "WEBP", "webp", "image/webp"},
	{0, 4, "GIF8", "gif", "image/gif"},
	{0, 2, "BM", "bmp", "image/bmp"},
	{0, 4, "II*\0", "tif", "image/tiff"},
	{0, 4, "MM\0*", "tif", "image/tiff"},
	{4, 8, "ftypavif", "avif", "image/avif"},
	{4, 7, "ftyphei", "heic", "image/heic"},
	{4, 8, "ftypmif1", "heic", "image/heic"},
	{0, 2, "\xff\x0a", "jxl", "image/jxl"},
	{4, 8, "JXL \r\n\x87\n", "jxl", "image/jxl"},
	{4, 8, "jP  \r\n\x87\n", "jp2", "image/jp2"},
	{0, 4, "\xff\x4f\xff\x51", "j2k", "image/jp2"},
	{0, 3, "II\xbc", "jxr", "image/vnd.ms-photo"},
	{0, 4, "qoif", "qoi", "image/qoi"},
};

/* the archives, by what they start with */
static const char *archive_ext(const u8 *data, u32 size)
{
	if (size >= 7 && !memcmp(data, "Rar!\x1a\x07", 6))
		return "cbr";
	if (size >= 6 && !memcmp(data, "7z\xbc\xaf\x27\x1c", 6))
		return "cb7";
	if (size >= 4 && (!memcmp(data, "PK\3\4", 4) || !memcmp(data, "PK\5\6", 4)))
		return "cbz";
	if (size >= 512 && !memcmp(data + 257, "ustar", 5))
		return "cbt";
	return NULL;
}

/* The type is the one the next filter declares. Left out, the session would
 * take that of the archive, upstream, which no filter for pictures knows. */
static GF_FilterPid *comicdmx_output(GF_Filter *filter, const char *ext, const char *mime)
{
	GF_FilterPid *pid = gf_filter_pid_new(filter);
	if (pid)
	{
		gf_filter_pid_set_property(pid, GF_PROP_PID_STREAM_TYPE, &PROP_UINT(GF_STREAM_FILE));
		gf_filter_pid_set_property(pid, GF_PROP_PID_FILE_EXT, &PROP_STRING(ext));
		gf_filter_pid_set_property(pid, GF_PROP_PID_MIME, &PROP_STRING(mime));
	}
	return pid;
}

static GF_Err comicdmx_configure_pid(GF_Filter *filter, GF_FilterPid *pid, Bool is_remove)
{
	GF_ComicDmxCtx *ctx = (GF_ComicDmxCtx *)gf_filter_get_udta(filter);

	if (is_remove)
	{
		if (ctx->opid)
		{
			gf_filter_pid_remove(ctx->opid);
			ctx->opid = NULL;
		}
		ctx->ipid = NULL;
		return GF_OK;
	}
	if (!gf_filter_pid_check_caps(pid))
		return GF_NOT_SUPPORTED;
	ctx->ipid = pid;
	/* the whole file in one packet */
	gf_filter_pid_set_framing_mode(pid, GF_TRUE);
	return GF_OK;
}

static Bool comicdmx_process_event(GF_Filter *filter, const GF_FilterEvent *evt)
{
	/* nothing to seek in a still picture; let the source run */
	return GF_FALSE;
}

static const char *error_text(int res)
{
	switch (res)
	{
	case CBA_ERR_ENCRYPTED: return "The archive is protected by a password";
	case CBA_ERR_NO_PAGE: return "No picture in the archive";
	case CBA_ERR_PAGE: return "Cannot extract the page";
	case CBA_ERR_MEMORY: return "Out of memory";
	default: return "Not a comic book archive";
	}
}

/* For the page: how many pages there are, and which one this is, 0 for none. */
static void comicdmx_tell(GF_FilterPid *pid, const CBAPage *page)
{
	JSONText j;
	const char *name = page->name, *p;
	memset(&j, 0, sizeof(j));
	json_put(&j, "{\"common\":{");
	json_key(&j, "contents");
	json_number(&j, page->pages);
	json_put(&j, "}");
	json_contents(&j, "page", page->pages, page->item, 1);
	if (page->item)
	{
		for (p = name; *p; p++)
			if (*p == '/' || *p == '\\')
				name = p + 1;
		json_key(&j, "shown");
		json_put(&j, "{");
		json_key(&j, "name");
		json_string(&j, name, strlen(name), !json_is_utf8((const unsigned char *)name, strlen(name)));
		json_put(&j, "}");
	}
	json_put(&j, "}}");
	if (!j.failed)
		gf_filter_pid_set_property_str(pid, "Metadata", &PROP_STRING(j.text));
	json_free(&j);
}

static GF_Err comicdmx_process(GF_Filter *filter)
{
	GF_ComicDmxCtx *ctx = (GF_ComicDmxCtx *)gf_filter_get_udta(filter);
	GF_FilterPacket *pck, *dst;
	const u8 *data;
	u8 *output;
	u32 size, i, nb_pictures = sizeof(pictures) / sizeof(pictures[0]);
	const char *ext;
	CBAPage page;
	int res;

	if (ctx->done)
		return GF_EOS;
	pck = gf_filter_pid_get_packet(ctx->ipid);
	if (!pck)
	{
		if (gf_filter_pid_is_eos(ctx->ipid))
		{
			ctx->done = GF_TRUE;
			return GF_EOS;
		}
		return GF_OK;
	}
	data = gf_filter_pck_get_data(pck, &size);
	if (!data)
	{
		gf_filter_pid_drop_packet(ctx->ipid);
		return GF_IO_ERR;
	}

	ctx->done = GF_TRUE;
	ext = archive_ext(data, size);
	if (ext && !strstr(COMIC_EXTS, ext))
	{
		GF_LOG(GF_LOG_INFO, GF_LOG_CONTAINER, ("[ComicDmx] The file is a .%s\n", ext));
		ctx->opid = comicdmx_output(filter, ext, !strcmp(ext, "cbz") ? "application/x-cbz" : !strcmp(ext, "cbt") ? "application/x-cbt" : !strcmp(ext, "cbr") ? "application/x-cbr" : "application/x-cb7");
		dst = ctx->opid ? gf_filter_pck_new_ref(ctx->opid, 0, size, pck) : NULL;
		if (dst)
		{
			gf_filter_pck_set_framing(dst, GF_TRUE, GF_TRUE);
			gf_filter_pck_set_sap(dst, GF_FILTER_SAP_1);
			gf_filter_pck_send(dst);
		}
		gf_filter_pid_drop_packet(ctx->ipid);
		if (!dst)
			return GF_OUT_OF_MEM;
		gf_filter_pid_set_eos(ctx->opid);
		return GF_EOS;
	}
	res = cba_read_page(data, size, ctx->item ? ctx->item : 1, &page);
	gf_filter_pid_drop_packet(ctx->ipid);
	if (res == CBA_ERR_ITEM)
	{
		/* no picture, and the page is told why */
		GF_LOG(GF_LOG_WARNING, GF_LOG_CONTAINER, ("[ComicDmx] No page %u, the archive has %u\n", ctx->item, page.pages));
		ctx->opid = comicdmx_output(filter, "jpg", "image/jpg");
		if (ctx->opid)
		{
			comicdmx_tell(ctx->opid, &page);
			gf_filter_pid_set_eos(ctx->opid);
		}
		cba_free(&page);
		return GF_EOS;
	}
	if (res)
	{
		GF_Err e = (res == CBA_ERR_ENCRYPTED) ? GF_NOT_SUPPORTED : (res == CBA_ERR_MEMORY) ? GF_OUT_OF_MEM : GF_NON_COMPLIANT_BITSTREAM;
		GF_LOG(GF_LOG_ERROR, GF_LOG_CONTAINER, ("[ComicDmx] %s%s%s\n", error_text(res), page.message[0] ? ": " : "", page.message));
		cba_free(&page);
		/* no output pid yet: without this, the session waits for one */
		gf_filter_setup_failure(filter, e);
		return e;
	}
	if (page.message[0])
		GF_LOG(GF_LOG_WARNING, GF_LOG_CONTAINER, ("[ComicDmx] Damaged archive (%s): only the pages that can be read are counted\n", page.message));

	for (i = 0; i < nb_pictures; i++)
		if (page.size >= pictures[i].offset + pictures[i].size && !memcmp(page.data + pictures[i].offset, pictures[i].magic, pictures[i].size))
			break;
	if (i == nb_pictures)
	{
		GF_LOG(GF_LOG_ERROR, GF_LOG_CONTAINER, ("[ComicDmx] Unknown picture format: %s\n", page.name));
		cba_free(&page);
		gf_filter_setup_failure(filter, GF_NOT_SUPPORTED);
		return GF_NOT_SUPPORTED;
	}
	GF_LOG(GF_LOG_INFO, GF_LOG_CONTAINER, ("[ComicDmx] Page %u of %u, %s\n", page.item, page.pages, page.name));

	ctx->opid = comicdmx_output(filter, pictures[i].ext, pictures[i].mime);

	if (ctx->opid)
		comicdmx_tell(ctx->opid, &page);
	dst = ctx->opid ? gf_filter_pck_new_alloc(ctx->opid, (u32)page.size, &output) : NULL;
	if (!dst)
	{
		cba_free(&page);
		return GF_OUT_OF_MEM;
	}
	memcpy(output, page.data, page.size);
	cba_free(&page);
	gf_filter_pck_set_framing(dst, GF_TRUE, GF_TRUE);
	gf_filter_pck_set_sap(dst, GF_FILTER_SAP_1);
	gf_filter_pck_send(dst);
	gf_filter_pid_set_eos(ctx->opid);
	return GF_EOS;
}

#ifdef COMIC_PROBE_MIME
static const char *comicdmx_probe_data(const u8 *data, u32 size, GF_FilterProbeScore *score)
{
	const char *ext = archive_ext(data, size);
	if (!ext || !strstr(COMIC_EXTS, ext))
		return NULL;
	*score = GF_FPROBE_SUPPORTED;
	return COMIC_PROBE_MIME;
}
#endif

static const GF_FilterCapability ComicDmxCaps[] =
	{
		CAP_UINT(GF_CAPS_INPUT, GF_PROP_PID_STREAM_TYPE, GF_STREAM_FILE),
		CAP_STRING(GF_CAPS_INPUT, GF_PROP_PID_FILE_EXT, COMIC_EXTS),
		CAP_STRING(GF_CAPS_INPUT, GF_PROP_PID_MIME, COMIC_MIMES),
		CAP_UINT(GF_CAPS_OUTPUT, GF_PROP_PID_STREAM_TYPE, GF_STREAM_FILE),
};

#define OFFS(_n) #_n, offsetof(GF_ComicDmxCtx, _n)
static const GF_FilterArgs ComicDmxArgs[] =
	{
		{OFFS(item), "the page to show, from 1; 0 for the first", GF_PROP_UINT, "0", NULL, 0},
		{0}};

static GF_FilterRegister ComicDmxRegister = {
	.name = COMIC_NAME,
	GF_FS_SET_DESCRIPTION("Comic book demultiplexer (" COMIC_KIND ")")
		GF_FS_SET_HELP("This filter opens comic books in " COMIC_KIND " archives and outputs a page, the first unless item says otherwise, as it is stored, for the decoder of its picture format.")
			.private_size = sizeof(GF_ComicDmxCtx),
	.args = ComicDmxArgs,
	SETCAPS(ComicDmxCaps),
	.configure_pid = comicdmx_configure_pid,
	.process = comicdmx_process,
	.process_event = comicdmx_process_event,
#ifdef COMIC_PROBE_MIME
	.probe_data = comicdmx_probe_data,
#endif
};

/* static, as all that has the same name in the other two filters */
static const GF_FilterRegister *comicdmx_register(GF_FilterSession *session)
{
	return &ComicDmxRegister;
}

#include "filter_register.h"
__attribute__((constructor))
static void register_comicdmx(void)
{
	gf_filter_auto_register(COMIC_NAME, comicdmx_register);
}

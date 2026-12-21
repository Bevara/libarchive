/*
 *			GPAC - Multimedia Framework C SDK
 *
 *  This file is part of GPAC / comic book archive demultiplexer filter.
 *
 *  Takes a whole comic book archive - RAR (.cbr) or 7z (.cb7) - and outputs
 *  its first page as the picture file it is, for the decoder of its format:
 *  JPEG, PNG, WebP, GIF... The archive is read in cb_archive.c, which sees
 *  nothing of GPAC.
 */

#include <gpac/filters.h>
#include <gpac/constants.h>
#include <string.h>

#include "cb_archive.h"

typedef struct
{
	GF_FilterPid *ipid, *opid;
	Bool done;
} GF_ComicDmxCtx;

/* the picture formats, by what the file starts with: the name of a page says
 * .jpg for a WebP picture often enough */
static const struct
{
	u32 offset, size;
	const char *magic, *ext, *mime;
} formats[] = {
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
	case CBA_ERR_PAGE: return "Cannot extract the first page";
	case CBA_ERR_MEMORY: return "Out of memory";
	default: return "Not a RAR, 7z, ZIP or TAR archive";
	}
}

static GF_Err comicdmx_process(GF_Filter *filter)
{
	GF_ComicDmxCtx *ctx = (GF_ComicDmxCtx *)gf_filter_get_udta(filter);
	GF_FilterPacket *pck, *dst;
	const u8 *data;
	u8 *output;
	u32 size, i, nb_formats = sizeof(formats) / sizeof(formats[0]);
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
	res = cba_first_page(data, size, &page);
	gf_filter_pid_drop_packet(ctx->ipid);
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
		GF_LOG(GF_LOG_WARNING, GF_LOG_CONTAINER, ("[ComicDmx] Damaged archive (%s): the first of the pages that can be read is shown\n", page.message));

	for (i = 0; i < nb_formats; i++)
		if (page.size >= formats[i].offset + formats[i].size && !memcmp(page.data + formats[i].offset, formats[i].magic, formats[i].size))
			break;
	if (i == nb_formats)
	{
		GF_LOG(GF_LOG_ERROR, GF_LOG_CONTAINER, ("[ComicDmx] Unknown picture format: %s\n", page.name));
		cba_free(&page);
		gf_filter_setup_failure(filter, GF_NOT_SUPPORTED);
		return GF_NOT_SUPPORTED;
	}
	GF_LOG(GF_LOG_INFO, GF_LOG_CONTAINER, ("[ComicDmx] %u pages, showing %s\n", page.pages, page.name));

	ctx->opid = gf_filter_pid_new(filter);
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_STREAM_TYPE, &PROP_UINT(GF_STREAM_FILE));
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_FILE_EXT, &PROP_STRING(formats[i].ext));
	gf_filter_pid_set_property(ctx->opid, GF_PROP_PID_MIME, &PROP_STRING(formats[i].mime));

	dst = gf_filter_pck_new_alloc(ctx->opid, (u32)page.size, &output);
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

static const char *comicdmx_probe_data(const u8 *data, u32 size, GF_FilterProbeScore *score)
{
	if (size >= 7 && !memcmp(data, "Rar!\x1a\x07", 6))
	{
		*score = GF_FPROBE_SUPPORTED;
		return "application/vnd.comicbook-rar";
	}
	if (size >= 6 && !memcmp(data, "7z\xbc\xaf\x27\x1c", 6))
	{
		*score = GF_FPROBE_SUPPORTED;
		return "application/x-cb7";
	}
	return NULL;
}

static const GF_FilterCapability ComicDmxCaps[] =
	{
		CAP_UINT(GF_CAPS_INPUT, GF_PROP_PID_STREAM_TYPE, GF_STREAM_FILE),
		CAP_STRING(GF_CAPS_INPUT, GF_PROP_PID_FILE_EXT, "cbr|cb7"),
		CAP_STRING(GF_CAPS_INPUT, GF_PROP_PID_MIME, "application/vnd.comicbook-rar|application/x-cbr|application/x-cb7"),
		CAP_UINT(GF_CAPS_OUTPUT, GF_PROP_PID_STREAM_TYPE, GF_STREAM_FILE),
};

GF_FilterRegister ComicDmxRegister = {
	.name = "comicdmx",
	GF_FS_SET_DESCRIPTION("Comic book archive demultiplexer (CBR, CB7)")
		GF_FS_SET_HELP("This filter opens comic book archives in RAR (.cbr) and 7z (.cb7) and outputs their first page as it is stored, for the decoder of its picture format.")
			.private_size = sizeof(GF_ComicDmxCtx),
	SETCAPS(ComicDmxCaps),
	.configure_pid = comicdmx_configure_pid,
	.process = comicdmx_process,
	.process_event = comicdmx_process_event,
	.probe_data = comicdmx_probe_data,
};

const GF_FilterRegister *EMSCRIPTEN_KEEPALIVE comicdmx_register(GF_FilterSession *session)
{
	return &ComicDmxRegister;
}

#include "filter_register.h"
__attribute__((constructor))
void register_comicdmx(void)
{
	gf_filter_auto_register("comicdmx", comicdmx_register);
}

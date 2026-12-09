/* SPDX-License-Identifier: GPL-2.0-or-later */
/* image plugin: JPEG decoding via TJpgDec (ChaN R0.01d, baseline
 * YCbCr 4:4:4/4:2:2/4:2:0 only; progressive and grayscale JPEGs
 * report IMG_ERR_UNSUPPORTED). Output callbacks feed RGB565 MCU
 * rectangles straight into the view sink. Modified in this
 * repository; see Git history for details. */
#include <string.h>
#include "img_decoders.h"
#include "tjpgd.h"

typedef struct {
    ImgReader *r;
    ImgSink sink;
    void *ctx;
} JpgCtx;

static unsigned int jpg_infunc(JDEC *jd, uint8_t *buf, unsigned int len)
{
    JpgCtx *jc = (JpgCtx *)jd->device;
    if (!buf) {
        /* Skip len bytes of stream. */
        if (img_skip(jc->r, len) != 0) return 0;
        return len;
    }
    /* Short reads are legal (tjpgd checks the returned count); near
     * EOF a partial buffer must not be discarded. */
    {
        int n = img_read(jc->r, buf, len);
        return n > 0 ? (unsigned int)n : 0;
    }
}

static int jpg_outfunc(JDEC *jd, void *bitmap, JRECT *rect)
{
    JpgCtx *jc = (JpgCtx *)jd->device;
    int w = rect->right - rect->left + 1;
    int y;
    (void)jd;
    for (y = rect->top; y <= rect->bottom; y++) {
        /* tjpgd emits RGB565 (R in the high bits); the GBA
         * framebuffer is BGR555, so swap the 5-bit R/B fields and
         * narrow the 6-bit green. Convert in place. */
        uint16_t *row = (uint16_t *)bitmap + (y - rect->top) * w;
        int x;
        for (x = 0; x < w; x++) {
            uint16_t px = row[x];
            row[x] = (uint16_t)(((px >> 11) & 31) |
                                (((px >> 6) & 31) << 5) |
                                ((px & 31) << 10));
        }
        if (jc->sink(jc->ctx, rect->left, y, row, w)) return 0; /* abort */
    }
    return 1; /* tjpgd: nonzero = continue, zero = interrupt */
}

/* Pool carved from the shared scratch arena. */
#define jpg_pool (img_scratch + 0)
static JDEC jpg_jdec __attribute__((section(".sbss"), aligned(4)));
static JpgCtx jpg_ctx __attribute__((section(".sbss"), aligned(4)));

static int jpg_result_code(JRESULT res)
{
    switch (res) {
    case JDR_OK: return IMG_OK;
    case JDR_INTR: return IMG_ERR_ABORTED;
    case JDR_MEM1:
    case JDR_MEM2: return IMG_ERR_TOO_LARGE;
    case JDR_FMT2:
    case JDR_FMT3: return IMG_ERR_UNSUPPORTED;
    case JDR_INP: return IMG_ERR_IO;
    default: return IMG_ERR_FORMAT;
    }
}

int img_jpg_probe(ImgReader *r, ImgInfo *info)
{
    JRESULT res;
    memset(&jpg_ctx, 0, sizeof(jpg_ctx));
    jpg_ctx.r = r;
    if (img_seek(r, 0) != 0) return IMG_ERR_IO;
    res = jd_prepare(&jpg_jdec, jpg_infunc, jpg_pool, 8192, &jpg_ctx);
    img_seek(r, 0);
    if (res != JDR_OK) return jpg_result_code(res);
    if (img_dims_too_large(jpg_jdec.width, jpg_jdec.height))
        return IMG_ERR_TOO_LARGE;
    info->w = jpg_jdec.width;
    info->h = jpg_jdec.height;
    return IMG_OK;
}

int img_jpg_decode(ImgReader *r, ImgSink sink, void *ctx, ImgInfo *out)
{
    JRESULT res;
    memset(&jpg_ctx, 0, sizeof(jpg_ctx));
    jpg_ctx.r = r;
    jpg_ctx.sink = sink;
    jpg_ctx.ctx = ctx;
    if (img_seek(r, 0) != 0) return IMG_ERR_IO;
    res = jd_prepare(&jpg_jdec, jpg_infunc, jpg_pool, 8192, &jpg_ctx);
    if (res != JDR_OK) return jpg_result_code(res);
    if (img_dims_too_large(jpg_jdec.width, jpg_jdec.height))
        return IMG_ERR_TOO_LARGE;
    out->w = jpg_jdec.width;
    out->h = jpg_jdec.height;
    res = jd_decomp(&jpg_jdec, jpg_outfunc, 0);
    return jpg_result_code(res);
}

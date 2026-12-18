/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Original project: Image viewer in voluptuary/pogo.gba; GPL-2.0-or-later; TJpgDec retains its separate notice (see tjpgd-LICENSE.txt). DSSMM modification: preserve decoder error classification and view-aware rendering. Date: 2026-12-18. */
/* image plugin: JPEG decoding. Primary decoder is picojpeg (public
 * domain, Rich Geldreich; vendored in picojpeg.c — much faster than
 * the previous tjpgd-only path, and its reduce mode decodes one
 * pixel per 8x8 block for very large pictures). TJpgDec (ChaN R0.01d)
 * is kept as fallback for files picojpeg rejects at init (e.g.
 * arithmetic coding is rejected by both; progressive reports
 * IMG_ERR_UNSUPPORTED from both). Grayscale JPEGs decode via
 * picojpeg. Output callbacks feed RGB565 (BGR555 on the GBA FB)
 * MCU rectangles straight into the view sink. Modified in this
 * repository; see Git history for details. Date: 2026-12-18. */
#include <string.h>
#include "img_decoders.h"
#include "tjpgd.h"
#include "picojpeg.h"

typedef struct {
    ImgReader *r;
    ImgSink sink;
    void *ctx;
} JpgCtx;

/* ---------------- TJpgDec fallback path ---------------- */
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

static int jpg_tjpgd_probe(ImgReader *r, ImgInfo *info)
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

static int jpg_tjpgd_decode(ImgReader *r, ImgSink sink, void *ctx, ImgInfo *out)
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

/* ---------------- picojpeg primary path ---------------- */
/* Probe-memoized decoder choice (probe and decode are always paired
 * by the dispatch/view flow): 0 = tjpgd, 1 = picojpeg, 2 = picojpeg
 * reduce mode. Decode must match probe because the view layout is
 * computed from the probe's reported dimensions. */
#define JPG_PATH_TJPGD 0
#define JPG_PATH_PICO 1
#define JPG_PATH_PICO_REDUCE 2
static int jpg_path __attribute__((section(".sbss"), aligned(4)));

static unsigned char jpg_need_bytes(unsigned char *buf, unsigned char size,
                                    unsigned char *got, void *data)
{
    ImgReader *r = (ImgReader *)data;
    int n = img_read(r, buf, size);
    if (n < 0) n = 0;
    *got = (unsigned char)n;
    return 0;
}

static uint16_t jpg_rowpx[16] __attribute__((section(".sbss"), aligned(4)));

/* Reduce threshold: reduced image still at least screen size, so
 * fit display loses nothing beyond the view's own downscale. */
static int jpg_want_reduce(int w, int h)
{
    return w >= 1920 && h >= 1280;
}

static int jpg_pico_probe(ImgReader *r, ImgInfo *info)
{
    pjpeg_image_info_t pi;
    unsigned char st;
    int w, h, reduce, ew, eh;
    if (img_seek(r, 0) != 0) return IMG_ERR_IO;
    st = pjpeg_decode_init(&pi, jpg_need_bytes, r, 0);
    img_seek(r, 0);
    if (st) return IMG_ERR_FORMAT;
    w = pi.m_width;
    h = pi.m_height;
    reduce = jpg_want_reduce(w, h);
    ew = reduce ? (w + 7) / 8 : w;
    eh = reduce ? (h + 7) / 8 : h;
    if (img_dims_too_large(ew, eh)) return IMG_ERR_TOO_LARGE;
    jpg_path = reduce ? JPG_PATH_PICO_REDUCE : JPG_PATH_PICO;
    info->w = ew;
    info->h = eh;
    return IMG_OK;
}

static int jpg_pico_decode(ImgReader *r, ImgSink sink, void *ctx, ImgInfo *out)
{
    pjpeg_image_info_t pi;
    unsigned char st;
    int w, h, reduce, ow, oh, mw, mh, bw, bh, gray;
    unsigned my = 0, mx = 0;
    if (img_seek(r, 0) != 0) return IMG_ERR_IO;
    st = pjpeg_decode_init(&pi, jpg_need_bytes, r, 0);
    if (st) return IMG_ERR_FORMAT;
    w = pi.m_width;
    h = pi.m_height;
    reduce = jpg_want_reduce(w, h);
    if (reduce) {
        if (img_seek(r, 0) != 0) return IMG_ERR_IO;
        st = pjpeg_decode_init(&pi, jpg_need_bytes, r, 1);
        if (st) return IMG_ERR_FORMAT;
    }
    ow = reduce ? (w + 7) / 8 : w;
    oh = reduce ? (h + 7) / 8 : h;
    mw = pi.m_MCUWidth;
    mh = pi.m_MCUHeight;
    bw = mw >> 3;
    bh = mh >> 3;
    gray = (pi.m_scanType == PJPG_GRAYSCALE);
    out->w = ow;
    out->h = oh;
    for (;;) {
        st = pjpeg_decode_mcu();
        if (st == PJPG_NO_MORE_BLOCKS) break;
        if (st) {
            if (my == 0 && mx == 0) return IMG_ERR_FORMAT;
            break; /* partial image already delivered */
        }
        if (reduce) {
            unsigned by;
            for (by = 0; by < (unsigned)bh; by++) {
                unsigned y = my * (unsigned)bh + by;
                unsigned bx, cnt = 0;
                if (y >= (unsigned)oh) break;
                for (bx = 0; bx < (unsigned)bw; bx++) {
                    unsigned o;
                    uint32_t px;
                    if (mx * (unsigned)bw + bx >= (unsigned)ow) break;
                    o = bx * 64 + by * 128;
                    if (gray) {
                        uint32_t v = pi.m_pMCUBufR[o] >> 3;
                        px = (v << 10) | (v << 5) | v;
                    } else {
                        px = ((uint32_t)(pi.m_pMCUBufB[o] >> 3) << 10) |
                             ((uint32_t)(pi.m_pMCUBufG[o] >> 3) << 5) |
                             (uint32_t)(pi.m_pMCUBufR[o] >> 3);
                    }
                    jpg_rowpx[cnt++] = (uint16_t)px;
                }
                if (cnt && sink(ctx, (int)(mx * (unsigned)bw), (int)y,
                                jpg_rowpx, (int)cnt))
                    return IMG_ERR_ABORTED;
            }
        } else {
            unsigned y;
            for (y = 0; y < (unsigned)mh; y++) {
                unsigned ay = my * (unsigned)mh + y;
                unsigned x, cnt = 0;
                if (ay >= (unsigned)h) break;
                for (x = 0; x < (unsigned)mw; x++) {
                    unsigned o;
                    uint32_t px;
                    if (mx * (unsigned)mw + x >= (unsigned)w) break;
                    o = (x >> 3) * 64 + (y >> 3) * 128 + (y & 7) * 8 + (x & 7);
                    if (gray) {
                        uint32_t v = pi.m_pMCUBufR[o] >> 3;
                        px = (v << 10) | (v << 5) | v;
                    } else {
                        px = ((uint32_t)(pi.m_pMCUBufB[o] >> 3) << 10) |
                             ((uint32_t)(pi.m_pMCUBufG[o] >> 3) << 5) |
                             (uint32_t)(pi.m_pMCUBufR[o] >> 3);
                    }
                    jpg_rowpx[cnt++] = (uint16_t)px;
                }
                if (cnt && sink(ctx, (int)(mx * (unsigned)mw), (int)ay,
                                jpg_rowpx, (int)cnt))
                    return IMG_ERR_ABORTED;
            }
        }
        if (++mx == (unsigned)pi.m_MCUSPerRow) {
            mx = 0;
            my++;
            if (my >= (unsigned)pi.m_MCUSPerCol) break;
        }
    }
    return IMG_OK;
}

/* ---------------- entry points ---------------- */
int img_jpg_probe(ImgReader *r, ImgInfo *info)
{
    int rc = jpg_pico_probe(r, info);
    if (rc == IMG_OK) return IMG_OK;
    if (rc == IMG_ERR_TOO_LARGE) return rc;
    jpg_path = JPG_PATH_TJPGD;
    return jpg_tjpgd_probe(r, info);
}

int img_jpg_decode(ImgReader *r, ImgSink sink, void *ctx, ImgInfo *out)
{
    if (jpg_path == JPG_PATH_TJPGD)
        return jpg_tjpgd_decode(r, sink, ctx, out);
    {
        int rc = jpg_pico_decode(r, sink, ctx, out);
        if (rc == IMG_ERR_FORMAT && jpg_path == JPG_PATH_PICO) {
            /* Probe succeeded with picojpeg but decode init failed
             * (should not happen for the same file): fall back only
             * when dimensions match a full-res decode. */
            jpg_path = JPG_PATH_TJPGD;
            return jpg_tjpgd_decode(r, sink, ctx, out);
        }
        return rc;
    }
}

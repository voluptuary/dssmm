/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Original project: Image viewer in voluptuary/pogo.gba; GPL-2.0-or-later. DSSMM modification: initialize local palette entries before malformed GIF indices can reference them. Date: 2026-12-18. */
/* image plugin: GIF decoder (first frame only; transparent pixels
 * composite over black). Modified in this repository; see Git
 * history for details. */
#include <string.h>
#include "img_decoders.h"

typedef struct {
    ImgReader *r;
    ImgSink sink;
    void *ctx;
    int w, h;
    uint16_t gpal[256];
    int has_gct;
    int trans_idx; /* -1 = none */
    /* sub-block byte source */
    uint32_t block_left;
    uint8_t sbuf[256];
    uint32_t spos, slen;
    /* LZW */
    uint16_t prefix[4096];
    uint8_t suffix[4096];
    uint8_t stack[4096];
    int sp;
    uint32_t bitbuf;
    int bitcnt;
    int code_size;
    int clear_code, eoi_code, next_code, max_code;
    int prev_code;
    /* output position within the image descriptor */
    int img_x, img_y, img_w, img_h, interlace;
    int out_x, out_row;
    uint16_t rowpx[IMG_MAX_DIM];
} GifDec;

/* The whole decoder state overlays the shared scratch arena. */
static GifDec *gif_dec_ptr = (GifDec *)img_scratch;
#define gif_dec (*gif_dec_ptr)

static int __attribute__((section(".iwram"))) gif_next_byte(GifDec *d)
{
    if (d->spos >= d->slen) {
        int n;
        if (d->block_left == 0) {
            n = img_getc(d->r);
            if (n <= 0) return -1;
            d->block_left = (uint32_t)n;
        }
        {
            uint32_t take = d->block_left;
            if (take > sizeof(d->sbuf)) take = sizeof(d->sbuf);
            if (img_read_exact(d->r, d->sbuf, take) != 0) return -1;
            d->block_left -= take;
            d->spos = 0;
            d->slen = take;
        }
    }
    return d->sbuf[d->spos++];
}

static int __attribute__((section(".iwram"))) gif_getcode(GifDec *d)
{
    int code;
    while (d->bitcnt < d->code_size) {
        int c = gif_next_byte(d);
        if (c < 0) return -1;
        d->bitbuf |= (uint32_t)c << d->bitcnt;
        d->bitcnt += 8;
    }
    code = (int)(d->bitbuf & ((1u << d->code_size) - 1u));
    d->bitbuf >>= d->code_size;
    d->bitcnt -= d->code_size;
    return code;
}

static int gif_skip_subblocks(GifDec *d)
{
    for (;;) {
        int n = img_getc(d->r);
        if (n < 0) return -1;
        if (n == 0) return 0;
        if (img_skip(d->r, (uint32_t)n) != 0) return -1;
    }
}

static int gif_read_palette(ImgReader *r, uint16_t *pal, int count)
{
    int i;
    for (i = 0; i < count; i++) {
        uint8_t rgb[3];
        if (img_read_exact(r, rgb, 3) != 0) return IMG_ERR_FORMAT;
        pal[i] = img_rgb565(rgb[0], rgb[1], rgb[2]);
    }
    return IMG_OK;
}

static int gif_read_header(GifDec *d)
{
    uint8_t hdr[13];
    int packed, gct_size;
    if (img_seek(d->r, 0) != 0) return IMG_ERR_IO;
    if (img_read_exact(d->r, hdr, 13) != 0) return IMG_ERR_FORMAT;
    if (memcmp(hdr, "GIF87a", 6) != 0 && memcmp(hdr, "GIF89a", 6) != 0)
        return IMG_ERR_FORMAT;
    d->w = img_rd16le(hdr + 6);
    d->h = img_rd16le(hdr + 8);
    if (img_dims_too_large(d->w, d->h)) return IMG_ERR_TOO_LARGE;
    packed = hdr[10];
    d->has_gct = (packed >> 7) & 1;
    gct_size = 2 << (packed & 7);
    d->trans_idx = -1;
    if (d->has_gct) {
        int rc = gif_read_palette(d->r, d->gpal, gct_size);
        if (rc != IMG_OK) return rc;
    }
    return IMG_OK;
}

int img_gif_probe(ImgReader *r, ImgInfo *info)
{
    GifDec *d = &gif_dec;
    int rc;
    memset(d, 0, sizeof(*d));
    d->r = r;
    rc = gif_read_header(d);
    if (rc != IMG_OK) return rc;
    info->w = d->w;
    info->h = d->h;
    return IMG_OK;
}

/* Actual source y for the out_row-th row emitted in decode order. */
static int gif_row_y(const GifDec *d, int row)
{
    static const int start[4] = {0, 4, 2, 1};
    static const int step[4] = {8, 8, 4, 2};
    if (!d->interlace) return d->img_y + row;
    {
        int p, remaining = row;
        for (p = 0; p < 4; p++) {
            int cnt = 0, yy;
            for (yy = start[p]; yy < d->img_h; yy += step[p]) cnt++;
            if (remaining < cnt) return d->img_y + start[p] + remaining * step[p];
            remaining -= cnt;
        }
        return d->img_y + row;
    }
}

static int __attribute__((section(".iwram"))) gif_emit(GifDec *d, int index, const uint16_t *pal)
{
    uint16_t px = (index == d->trans_idx) ? 0 : pal[index];
    d->rowpx[d->out_x++] = px;
    if (d->out_x >= d->img_w) {
        int rc = d->sink(d->ctx, d->img_x, gif_row_y(d, d->out_row),
                         d->rowpx, d->img_w);
        d->out_x = 0;
        d->out_row++;
        return rc;
    }
    return 0;
}

static int __attribute__((section(".iwram"))) gif_decode_image_data(GifDec *d, const uint16_t *pal, int min_code)
{
    int total = d->img_w * d->img_h;
    int emitted = 0;
    int prev_code = -1;
    int prev_first = 0;
    d->clear_code = 1 << min_code;
    d->eoi_code = d->clear_code + 1;
    d->code_size = min_code + 1;
    d->next_code = d->eoi_code + 1;
    d->max_code = (1 << d->code_size) - 1;
    d->sp = 0;
    d->bitbuf = 0;
    d->bitcnt = 0;
    d->spos = d->slen = 0;
    d->block_left = 0;
    d->out_x = 0;
    d->out_row = 0;
    while (emitted < total) {
        int code = gif_getcode(d);
        int in_code, first_char;
        if (code < 0) return IMG_ERR_FORMAT;
        if (code == d->clear_code) {
            d->code_size = min_code + 1;
            d->next_code = d->eoi_code + 1;
            d->max_code = (1 << d->code_size) - 1;
            prev_code = -1;
            d->sp = 0;
            continue;
        }
        if (code == d->eoi_code) break;
        if (code > d->next_code) return IMG_ERR_FORMAT;
        if (prev_code < 0 && code >= d->clear_code) return IMG_ERR_FORMAT;
        /* Build this code's string on the stack (reversed). */
        d->sp = 0;
        in_code = code;
        if (code == d->next_code) {
            /* KwKwK: string is prev string + its first character. */
            d->stack[d->sp++] = (uint8_t)prev_first;
            in_code = prev_code;
        }
        while (in_code >= d->clear_code) {
            if (d->sp >= 4096) return IMG_ERR_FORMAT;
            d->stack[d->sp++] = d->suffix[in_code];
            in_code = d->prefix[in_code];
        }
        if (d->sp >= 4096) return IMG_ERR_FORMAT;
        d->stack[d->sp++] = (uint8_t)in_code;
        first_char = in_code;
        if (prev_code >= 0 && d->next_code < 4096) {
            d->prefix[d->next_code] = (uint16_t)prev_code;
            d->suffix[d->next_code] = (uint8_t)first_char;
            d->next_code++;
            if (d->next_code > d->max_code && d->code_size < 12) {
                d->code_size++;
                d->max_code = (1 << d->code_size) - 1;
            }
        }
        while (d->sp > 0) {
            if (gif_emit(d, d->stack[--d->sp], pal)) return IMG_ERR_ABORTED;
            emitted++;
            if (emitted >= total) break;
        }
        prev_first = first_char;
        prev_code = code;
    }
    return emitted >= total ? IMG_OK : IMG_ERR_FORMAT;
}

int img_gif_decode(ImgReader *r, ImgSink sink, void *ctx, ImgInfo *out)
{
    GifDec *d = &gif_dec;
    int rc;
    memset(d, 0, sizeof(*d));
    d->r = r;
    d->sink = sink;
    d->ctx = ctx;
    rc = gif_read_header(d);
    if (rc != IMG_OK) return rc;
    out->w = d->w;
    out->h = d->h;
    for (;;) {
        int marker = img_getc(r);
        if (marker < 0) return IMG_ERR_FORMAT;
        if (marker == 0x3B) return IMG_ERR_FORMAT; /* trailer, no frame */
        if (marker == 0x21) { /* extension */
            int label = img_getc(r);
            if (label < 0) return IMG_ERR_FORMAT;
            if (label == 0xF9) { /* graphic control */
                uint8_t blk[8];
                int n = img_getc(r);
                if (n != 4 || img_read_exact(r, blk, 4) != 0)
                    return IMG_ERR_FORMAT;
                if (blk[0] & 1) d->trans_idx = blk[3];
                else d->trans_idx = -1;
                if (img_getc(r) != 0) return IMG_ERR_FORMAT;
            } else {
                if (gif_skip_subblocks(d) != 0) return IMG_ERR_FORMAT;
            }
            continue;
        }
        if (marker == 0x2C) { /* image descriptor */
            uint8_t desc[9];
            uint16_t pal_local[256];
            memset(pal_local, 0, sizeof(pal_local)); /* codes may exceed a small local table */
            const uint16_t *pal;
            int packed, has_lct, interlace, min_code;
            if (img_read_exact(r, desc, 9) != 0) return IMG_ERR_FORMAT;
            d->img_x = img_rd16le(desc);
            d->img_y = img_rd16le(desc + 2);
            d->img_w = img_rd16le(desc + 4);
            d->img_h = img_rd16le(desc + 6);
            packed = desc[8];
            has_lct = (packed >> 7) & 1;
            interlace = (packed >> 6) & 1;
            d->interlace = interlace;
            if (d->img_w <= 0 || d->img_h <= 0) return IMG_ERR_FORMAT;
            if (d->img_x + d->img_w > IMG_MAX_DIM ||
                d->img_y + d->img_h > IMG_MAX_DIM)
                return IMG_ERR_TOO_LARGE;
            pal = d->gpal;
            if (has_lct) {
                int n = 2 << (packed & 7);
                rc = gif_read_palette(r, pal_local, n);
                if (rc != IMG_OK) return rc;
                pal = pal_local;
            }
            if (!d->has_gct && !has_lct) return IMG_ERR_FORMAT;
            min_code = img_getc(r);
            if (min_code < 2 || min_code > 8) return IMG_ERR_UNSUPPORTED;
            return gif_decode_image_data(d, pal, min_code);
        }
        return IMG_ERR_FORMAT;
    }
}

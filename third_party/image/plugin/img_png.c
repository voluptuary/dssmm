/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Original project: Image viewer in voluptuary/pogo.gba; GPL-2.0-or-later. DSSMM modification: align PNG scratch buffers for the word-copy fast path and retain bounded decode behavior. Date: 2026-12-18. */
/* image plugin: PNG decoder (zlib-inflate stream, all colour types,
 * 1/2/4/8/16-bit samples, Adam7 interlace). Transparency composites
 * over black. Modified in this repository; see Git history for
 * details. Date: 2026-12-18. */
#include <string.h>
#include "img_decoders.h"

typedef struct {
    ImgReader *r;
    ImgSink sink;
    void *ctx;
    ImgView *view;             /* sample plan target (planned) */
    int planned, nsamp;
    int w, h, depth, color, interlace;
    int channels;
    uint16_t pal565[256];
    uint8_t pal_alpha[256];
    int trns_valid;
    uint16_t trns_gray;
    uint16_t trns_r, trns_g, trns_b;
    /* IDAT byte source */
    uint32_t idat_left;
    int have_chunk;
    int idat_done;
    uint8_t ibuf[512];
    uint32_t ipos, ilen;
    uint32_t bitbuf;
    int bitcnt;
    /* row assembly */
    int pass_idx, pass_w, pass_rows, pass_dx, pass_dy, pass_x0, pass_y0;
    int row_in_pass, col, rowbytes;
} PngDec;

/* Big buffers live in the shared decoder scratch arena (see
 * img_reader.h): window 32K | cur 32K+1 | prev 32K | rowpx 8K.
 * cur is offset by 3 so raw (cur+1) and prev are both 4-byte aligned:
 * memcpy(prev, raw, rowbytes) then uses the word path instead of the
 * byte loop (cur 32771..65539, prev 65540..98307, rowpx at 98308). */
#define png_window (img_scratch + 0)
#define png_cur (img_scratch + 32771)
#define png_prev (img_scratch + 65540)
#define png_rowpx ((uint16_t *)(img_scratch + 98308))
/* Sample-plan xs sit right after rowpx (8K). */
#define png_xs ((int *)(img_scratch + 106500))
static uint32_t png_wpos;
static PngDec png_dec __attribute__((section(".sbss"), aligned(4)));

/* ---------------- IDAT byte source ---------------- */
/* Refills d->ibuf; returns 0 ok, -1 at stream end/error. */
static int png_idat_refill(PngDec *d)
{
    for (;;) {
        uint8_t hdr[8];
        uint32_t len, take;
        if (d->idat_done) return -1;
        if (d->idat_left > 0) {
            take = sizeof(d->ibuf);
            if (take > d->idat_left) take = d->idat_left;
            if (img_read_exact(d->r, d->ibuf, take) != 0) { d->idat_done = 1; return -1; }
            d->idat_left -= take;
            d->ipos = 0;
            d->ilen = take;
            return 0;
        }
        if (d->have_chunk) { /* consume the finished chunk's CRC */
            if (img_skip(d->r, 4) != 0) { d->idat_done = 1; return -1; }
            d->have_chunk = 0;
        }
        if (img_read_exact(d->r, hdr, 8) != 0) { d->idat_done = 1; return -1; }
        len = img_rd32be(hdr);
        if (memcmp(hdr + 4, "IDAT", 4) == 0) {
            if (len == 0) {
                if (img_skip(d->r, 4) != 0) { d->idat_done = 1; return -1; }
                continue;
            }
            d->idat_left = len;
            d->have_chunk = 1;
            continue;
        }
        if (memcmp(hdr + 4, "IEND", 4) == 0) { d->idat_done = 1; return -1; }
        if (img_skip(d->r, len + 4) != 0) { d->idat_done = 1; return -1; }
    }
}

static int png_inbyte(PngDec *d)
{
    if (d->ipos >= d->ilen) {
        if (png_idat_refill(d) != 0) return -1;
    }
    return d->ibuf[d->ipos++];
}

static inline int png_getbits(PngDec *d, int n)
{
    int v;
    while (d->bitcnt < n) {
        if (d->ipos >= d->ilen) {
            if (png_idat_refill(d) != 0) return -1;
        }
        d->bitbuf |= (uint32_t)d->ibuf[d->ipos++] << d->bitcnt;
        d->bitcnt += 8;
    }
    v = (int)(d->bitbuf & ((1u << n) - 1u));
    d->bitbuf >>= n;
    d->bitcnt -= n;
    return v;
}

static inline int png_getbit(PngDec *d)
{
    return png_getbits(d, 1);
}

/* ---------------- Huffman ---------------- */
typedef struct {
    uint16_t counts[16];
    uint16_t symbols[288];
    /* 9-bit peek table: (symbol << 4) | length, 0 = long code.
     * (Modified in this repository: fast path borrowed from
     * AGoodShell's media/png.c inflate.) */
    uint16_t fast[512];
} Huff;

static int huff_build(Huff *h, const uint8_t *lengths, int n)
{
    uint16_t offs[16];
    int i, len;
    memset(h->counts, 0, sizeof(h->counts));
    for (i = 0; i < n; i++) {
        if (lengths[i] > 15) return -1;
        h->counts[lengths[i]]++;
    }
    if (h->counts[0] == (uint16_t)n) return -1; /* no codes at all */
    offs[1] = 0;
    for (len = 1; len < 15; len++)
        offs[len + 1] = (uint16_t)(offs[len] + h->counts[len]);
    for (i = 0; i < n; i++)
        if (lengths[i]) h->symbols[offs[lengths[i]]++] = (uint16_t)i;
    /* Build 9-bit peek table (canonical codes, bit-reversed fill). */
    {
        unsigned code = 0, idx = 0;
        int len2, k;
        memset(h->fast, 0, sizeof(h->fast));
        for (len2 = 1; len2 <= 15; len2++) {
            for (k = 0; k < h->counts[len2]; k++, idx++, code++) {
                unsigned rev = 0, b, j;
                if (len2 > 9) continue;
                for (b = 0; b < (unsigned)len2; b++)
                    if (code & (1u << b)) rev |= 1u << (len2 - 1 - b);
                for (j = rev; j < 512u; j += 1u << len2)
                    h->fast[j] = (uint16_t)((h->symbols[idx] << 4) | (unsigned)len2);
            }
            code <<= 1;
        }
    }
    return 0;
}

static int __attribute__((section(".iwram"))) huff_decode(PngDec *d, const Huff *h)
{
    int code = 0, first = 0, index = 0, len, count;
    /* Fast path: 9-bit peek (every code <= 9 bits is one lookup).
     * On refill failure at EOF fall through to the bit-wise path,
     * which reports the error if bits truly run out. */
    while (d->bitcnt < 9) {
        if (d->ipos >= d->ilen) {
            if (png_idat_refill(d) != 0) break;
        }
        d->bitbuf |= (uint32_t)d->ibuf[d->ipos++] << d->bitcnt;
        d->bitcnt += 8;
    }
    if (d->bitcnt >= 9) {
        unsigned f = h->fast[d->bitbuf & 511u];
        if (f) {
            int l = (int)(f & 15u);
            d->bitbuf >>= l;
            d->bitcnt -= l;
            return (int)(f >> 4);
        }
    }
    for (len = 1; len <= 15; len++) {
        int b = png_getbit(d);
        if (b < 0) return -1;
        code |= b;
        count = h->counts[len];
        if (code - first < count) return h->symbols[index + (code - first)];
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    return -1;
}

/* ---------------- sample extraction / conversion ---------------- */
static int png_bits_per_pixel(const PngDec *d)
{
    return d->channels * d->depth;
}

static uint32_t png_sample(const PngDec *d, const uint8_t *row, int pixel, int ch)
{
    if (d->depth == 16) {
        const uint8_t *p = row + (pixel * d->channels + ch) * 2;
        return ((uint32_t)p[0] << 8) | p[1];
    }
    if (d->depth == 8) {
        return row[pixel * d->channels + ch];
    }
    /* sub-byte depths exist only for single-channel images */
    {
        int bitpos = pixel * d->depth;
        int shift = 8 - d->depth - (bitpos & 7);
        return (row[bitpos >> 3] >> shift) & ((1u << d->depth) - 1u);
    }
}

static uint32_t png_sample8(const PngDec *d, uint32_t v)
{
    if (d->depth == 16) return v >> 8;
    if (d->depth == 8) return v;
    return (v * 255u) / ((1u << d->depth) - 1u);
}

static uint16_t __attribute__((section(".iwram"))) png_pixel565(const PngDec *d, const uint8_t *row, int pixel)
{
    uint32_t s0, s1 = 0, s2 = 0, s3 = 0;
    /* Depth-8 fast path (the overwhelmingly common PNG form):
     * samples are raw bytes, no scaling calls or depth branches. */
    if (d->depth == 8) {
        const uint8_t *p = row + pixel * d->channels;
        if (d->color == 3) {
            uint32_t idx = p[0];
            if (d->pal_alpha[idx] < 128) return 0;
            return d->pal565[idx];
        }
        if (d->color == 0) {
            uint32_t g = p[0];
            if (d->trns_valid && g == d->trns_gray) return 0;
            return img_rgb565(g, g, g);
        }
        if (d->color == 4) {
            uint32_t g = p[0], a = p[1];
            if (a != 255u) g = (g * a) / 255u;
            return img_rgb565(g, g, g);
        }
        {
            uint32_t r = p[0], g = p[1], b = p[2];
            if (d->trns_valid && r == d->trns_r && g == d->trns_g && b == d->trns_b)
                return 0;
            if (d->channels == 4) {
                uint32_t a = p[3];
                if (a != 255u) {
                    r = (r * a) / 255u;
                    g = (g * a) / 255u;
                    b = (b * a) / 255u;
                }
            }
            return img_rgb565(r, g, b);
        }
    }
    s0 = png_sample(d, row, pixel, 0);
    if (d->color == 3) { /* palette */
        uint32_t idx = s0 & 255u;
        if (d->pal_alpha[idx] < 128) return 0;
        return d->pal565[idx];
    }
    if (d->channels > 1) s1 = png_sample(d, row, pixel, 1);
    if (d->channels > 2) s2 = png_sample(d, row, pixel, 2);
    if (d->channels > 3) s3 = png_sample(d, row, pixel, 3);
    if (d->color == 0 || d->color == 4) { /* gray / gray+alpha */
        uint32_t g;
        if (d->color == 0 && d->trns_valid && s0 == d->trns_gray) return 0;
        g = png_sample8(d, s0);
        if (d->channels == 2) { /* alpha composites over black */
            uint32_t a = png_sample8(d, s1);
            g = (g * a) / 255u;
        }
        return img_rgb565(g, g, g);
    }
    /* RGB or RGBA */
    {
        uint32_t r = png_sample8(d, s0), g = png_sample8(d, s1), b = png_sample8(d, s2);
        if (d->trns_valid && s0 == d->trns_r && s1 == d->trns_g && s2 == d->trns_b)
            return 0;
        if (d->channels == 4) {
            uint32_t a = png_sample8(d, s3);
            r = (r * a) / 255u;
            g = (g * a) / 255u;
            b = (b * a) / 255u;
        }
        return img_rgb565(r, g, b);
    }
}

/* ---------------- row processing ---------------- */
static const int png_pass_x0[7] = {0, 4, 0, 2, 0, 1, 0};
static const int png_pass_y0[7] = {0, 0, 4, 0, 2, 0, 1};
static const int png_pass_dx[7] = {8, 8, 4, 4, 2, 2, 1};
static const int png_pass_dy[7] = {8, 8, 8, 4, 4, 2, 2};

/* Advances to the next pass that actually has rows in the stream.
 * Returns 1 when all passes are done. Empty Adam7 passes contribute
 * no bytes to the inflate stream and must be skipped; passes with
 * rows but zero width still carry one filter byte per row. */
static int png_setup_pass(PngDec *d)
{
    int bpp_bits = png_bits_per_pixel(d);
    int npass = d->interlace ? 7 : 1;
    while (d->pass_idx < npass) {
        int p = d->pass_idx;
        d->pass_x0 = d->interlace ? png_pass_x0[p] : 0;
        d->pass_y0 = d->interlace ? png_pass_y0[p] : 0;
        d->pass_dx = d->interlace ? png_pass_dx[p] : 1;
        d->pass_dy = d->interlace ? png_pass_dy[p] : 1;
        d->pass_w = (d->w > d->pass_x0)
                        ? (d->w - d->pass_x0 + d->pass_dx - 1) / d->pass_dx : 0;
        d->pass_rows = (d->h > d->pass_y0)
                           ? (d->h - d->pass_y0 + d->pass_dy - 1) / d->pass_dy : 0;
        if (d->pass_rows > 0) break;
        d->pass_idx++;
    }
    if (d->pass_idx >= npass) return 1;
    d->rowbytes = (d->pass_w * bpp_bits + 7) / 8;
    d->row_in_pass = 0;
    d->col = 0;
    memset(png_prev, 0, 32768);
    return 0;
}

static inline int __attribute__((always_inline)) png_paeth(int a, int b, int c)
{
    int p = a + b - c;
    int pa = p > a ? p - a : a - p;
    int pb = p > b ? p - b : b - p;
    int pc = p > c ? p - c : c - p;
    if (pa <= pb && pa <= pc) return a;
    if (pb <= pc) return b;
    return c;
}

static int __attribute__((section(".iwram"))) png_row_complete(PngDec *d)
{
    uint8_t *raw = png_cur + 1;
    int filter = png_cur[0];
    int bpp = (png_bits_per_pixel(d) + 7) / 8;
    int i, y;
    if (filter > 4) return -1;
    /* Per-filter specialized loops (borrowed pattern from
     * AGoodShell media/png.c emit_row): the previous version
     * switched per byte and computed all predictors for every
     * filter type. */
    switch (filter) {
    case 0:
        break;
    case 1:
        for (i = bpp; i < d->rowbytes; i++) raw[i] += raw[i - bpp];
        break;
    case 2:
        for (i = 0; i < d->rowbytes; i++) raw[i] += png_prev[i];
        break;
    case 3:
        for (i = 0; i < d->rowbytes; i++) {
            int a = (i >= bpp) ? raw[i - bpp] : 0;
            raw[i] += (a + png_prev[i]) >> 1;
        }
        break;
    default:
        for (i = 0; i < d->rowbytes; i++) {
            int a = (i >= bpp) ? raw[i - bpp] : 0;
            int b = png_prev[i];
            int c = (i >= bpp) ? png_prev[i - bpp] : 0;
            raw[i] += png_paeth(a, b, c);
        }
        break;
    }
    memcpy(png_prev, raw, (size_t)d->rowbytes);
    y = d->pass_y0 + d->row_in_pass * d->pass_dy;
    if (d->planned) {
        /* View-aware path: the unfilter above ran for every row
         * (later rows reference it), but conversion/emit happen only
         * for sampled pixels of visible rows; progress accounting
         * covers skipped pixels exactly. */
        if (!img_view_row_visible(d->view, y)) {
            if (img_view_account_pixels(d->view, (uint32_t)d->pass_w))
                return -2;
        } else if (!d->interlace) {
            int i;
            for (i = 0; i < d->nsamp; i++)
                png_rowpx[i] = png_pixel565(d, raw, png_xs[i]);
            if (img_view_emit_samples(d->view, d->sink, png_xs, d->nsamp,
                                      y, png_rowpx, 0, d->pass_w))
                return -2;
        } else {
            int idx = 0, kept = 0, prev_px = 0, px;
            for (px = 0; px < d->pass_w; px++) {
                int ax = d->pass_x0 + px * d->pass_dx;
                while (idx < d->nsamp && png_xs[idx] < ax) idx++;
                if (idx < d->nsamp && png_xs[idx] == ax) {
                    if (px > prev_px &&
                        img_view_account_pixels(d->view,
                                                (uint32_t)(px - prev_px)))
                        return -2;
                    png_rowpx[kept] = png_pixel565(d, raw, px);
                    if (d->sink(d->ctx, ax, y, &png_rowpx[kept], 1))
                        return -2;
                    kept++;
                    prev_px = px + 1;
                }
            }
            if (d->pass_w > prev_px &&
                img_view_account_pixels(d->view,
                                        (uint32_t)(d->pass_w - prev_px)))
                return -2;
        }
    } else if (!d->interlace) {
        int px;
        for (px = 0; px < d->pass_w; px++)
            png_rowpx[px] = png_pixel565(d, raw, px);
        if (d->sink(d->ctx, 0, y, png_rowpx, d->pass_w)) return -2;
    } else {
        int px;
        for (px = 0; px < d->pass_w; px++)
            png_rowpx[px] = png_pixel565(d, raw, px);
        for (px = 0; px < d->pass_w; px++)
            if (d->sink(d->ctx, d->pass_x0 + px * d->pass_dx, y,
                        &png_rowpx[px], 1))
                return -2;
    }
    d->row_in_pass++;
    d->col = 0;
    if (d->row_in_pass >= d->pass_rows) {
        d->pass_idx++;
        if (png_setup_pass(d)) return 1; /* all passes done */
    }
    return 0;
}

static inline int __attribute__((always_inline)) png_putc(PngDec *d, uint8_t byte)
{
    png_window[png_wpos] = byte;
    png_wpos = (png_wpos + 1) & 32767u;
    png_cur[d->col++] = byte;
    if (d->col >= d->rowbytes + 1) return png_row_complete(d);
    return 0;
}

/* ---------------- inflate ---------------- */
static const uint16_t len_base[29] = {
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
    35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
};
static const uint8_t len_extra[29] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
};
static const uint16_t dist_base[30] = {
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
    257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
    8193, 12289, 16385, 24577
};
static const uint8_t dist_extra[30] = {
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
    7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
};
static const uint8_t clen_order[19] = {
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
};

static int __attribute__((section(".iwram"))) png_inflate_block(PngDec *d, const Huff *lit, const Huff *dist)
{
    for (;;) {
        int sym = huff_decode(d, lit);
        if (sym < 0) return -1;
        if (sym < 256) {
            int rc = png_putc(d, (uint8_t)sym);
            if (rc != 0) return rc;
        } else if (sym == 256) {
            return 0;
        } else {
            int length;
            int dsym, distance, i, start, rc;
            sym -= 257;
            if (sym >= 29) return -1;
            length = len_base[sym];
            if (len_extra[sym]) {
                int ex = png_getbits(d, len_extra[sym]);
                if (ex < 0) return -1;
                length += ex;
            }
            dsym = huff_decode(d, dist);
            if (dsym < 0 || dsym >= 30) return -1;
            distance = dist_base[dsym];
            if (dist_extra[dsym]) {
                int ex = png_getbits(d, dist_extra[dsym]);
                if (ex < 0) return -1;
                distance += ex;
            }
            start = (int)((png_wpos - (uint32_t)distance) & 32767u);
            for (i = 0; i < length; i++) {
                uint8_t byte = png_window[(start + i) & 32767];
                rc = png_putc(d, byte);
                if (rc != 0) return rc;
            }
        }
    }
}

static int png_inflate(PngDec *d)
{
    /* zlib header (2 bytes through the IDAT source) */
    int cmf = png_inbyte(d), flg = png_inbyte(d);
    if (cmf < 0 || flg < 0) return -1;
    if ((cmf & 15) != 8) return -1;
    if (flg & 0x20) return -1; /* preset dictionary unsupported */
    png_wpos = 0;
    for (;;) {
        int bfinal = png_getbit(d);
        int btype;
        static Huff lit, dist; /* static: 2x1.6KB tables off the stack */
        uint8_t lengths[288 + 32];
        if (bfinal < 0) return -1;
        btype = png_getbits(d, 2);
        if (btype < 0) return -1;
        if (btype == 0) {
            int len, nlen, i, drop;
            drop = d->bitcnt & 7; /* stored blocks start on a byte boundary */
            d->bitbuf >>= drop;
            d->bitcnt -= drop;
            {
                int b0 = png_getbits(d, 8), b1 = png_getbits(d, 8);
                int b2 = png_getbits(d, 8), b3 = png_getbits(d, 8);
                if (b0 < 0 || b1 < 0 || b2 < 0 || b3 < 0) return -1;
                len = b0 | (b1 << 8);
                nlen = b2 | (b3 << 8);
            }
            if (((len ^ 0xFFFF) != nlen)) return -1;
            for (i = 0; i < len; i++) {
                int c = png_getbits(d, 8);
                int rc;
                if (c < 0) return -1;
                rc = png_putc(d, (uint8_t)c);
                if (rc > 0) return 0; /* rows complete */
                if (rc < 0) return rc;
            }
        } else if (btype == 1 || btype == 2) {
            int nlit, ndist, i;
            if (btype == 1) {
                for (i = 0; i < 144; i++) lengths[i] = 8;
                for (; i < 256; i++) lengths[i] = 9;
                for (; i < 280; i++) lengths[i] = 7;
                for (; i < 288; i++) lengths[i] = 8;
                nlit = 288;
                for (i = 0; i < 30; i++) lengths[288 + i] = 5;
                ndist = 30;
            } else {
                Huff clen;
                uint8_t clen_lengths[19];
                int ncode, total, sym;
                nlit = png_getbits(d, 5);
                ndist = png_getbits(d, 5);
                ncode = png_getbits(d, 4);
                if (nlit < 0 || ndist < 0 || ncode < 0) return -1;
                nlit += 257;
                ndist += 1;
                ncode += 4;
                if (nlit > 288 || ndist > 32) return -1;
                memset(clen_lengths, 0, sizeof(clen_lengths));
                for (i = 0; i < ncode; i++) {
                    int v = png_getbits(d, 3);
                    if (v < 0) return -1;
                    clen_lengths[clen_order[i]] = (uint8_t)v;
                }
                if (huff_build(&clen, clen_lengths, 19) != 0) return -1;
                total = nlit + ndist;
                i = 0;
                while (i < total) {
                    sym = huff_decode(d, &clen);
                    if (sym < 0 || sym > 18) return -1;
                    if (sym < 16) {
                        lengths[i++] = (uint8_t)sym;
                    } else if (sym == 16) {
                        int rep, v;
                        if (i == 0) return -1;
                        rep = png_getbits(d, 2);
                        if (rep < 0) return -1;
                        rep += 3;
                        v = lengths[i - 1];
                        while (rep-- && i < total) lengths[i++] = (uint8_t)v;
                    } else if (sym == 17) {
                        int rep = png_getbits(d, 3);
                        if (rep < 0) return -1;
                        rep += 3;
                        while (rep-- && i < total) lengths[i++] = 0;
                    } else {
                        int rep = png_getbits(d, 7);
                        if (rep < 0) return -1;
                        rep += 11;
                        while (rep-- && i < total) lengths[i++] = 0;
                    }
                }
                if (i != total) return -1;
            }
            if (huff_build(&lit, lengths, nlit) != 0) return -1;
            if (huff_build(&dist, lengths + nlit, ndist) != 0) return -1;
            {
                int rc = png_inflate_block(d, &lit, &dist);
                if (rc < -1) return rc; /* aborted */
                if (rc < 0) return -1;
                if (rc > 0) return 0; /* image rows complete */
            }
        } else {
            return -1;
        }
        if (bfinal) break;
    }
    /* Final block ended without completing all rows: check completion.
     * png_putc returns 1 exactly when the last row completes, and the
     * inflate loop above returns early in that case, so reaching here
     * means the stream ended early. */
    return (d->pass_idx >= (d->interlace ? 7 : 1)) ? 0 : -1;
}

/* ---------------- header / chunks ---------------- */
static int png_read_sig(PngDec *d)
{
    static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    uint8_t buf[8];
    if (img_seek(d->r, 0) != 0) return IMG_ERR_IO;
    if (img_read_exact(d->r, buf, 8) != 0) return IMG_ERR_FORMAT;
    return memcmp(buf, sig, 8) == 0 ? IMG_OK : IMG_ERR_FORMAT;
}

static int png_read_ihdr(PngDec *d)
{
    uint8_t ihdr[13];
    uint32_t len;
    int rc = png_read_sig(d);
    if (rc != IMG_OK) return rc;
    for (;;) {
        uint8_t hdr[8];
        if (img_read_exact(d->r, hdr, 8) != 0) return IMG_ERR_FORMAT;
        len = img_rd32be(hdr);
        if (memcmp(hdr + 4, "IHDR", 4) == 0) {
            if (len != 13 || img_read_exact(d->r, ihdr, 13) != 0)
                return IMG_ERR_FORMAT;
            d->w = (int)img_rd32be(ihdr);
            d->h = (int)img_rd32be(ihdr + 4);
            d->depth = ihdr[8];
            d->color = ihdr[9];
            if (ihdr[10] != 0 || ihdr[11] != 0 ||
                ihdr[12] > 1)
                return IMG_ERR_UNSUPPORTED;
            d->interlace = ihdr[12];
            switch (d->color) {
            case 0: d->channels = 1; break;
            case 2: d->channels = 3; break;
            case 3: d->channels = 1; break;
            case 4: d->channels = 2; break;
            case 6: d->channels = 4; break;
            default: return IMG_ERR_UNSUPPORTED;
            }
            if (d->depth != 1 && d->depth != 2 && d->depth != 4 &&
                d->depth != 8 && d->depth != 16)
                return IMG_ERR_UNSUPPORTED;
            if ((d->color == 2 || d->color == 4 || d->color == 6) &&
                d->depth < 8)
                return IMG_ERR_UNSUPPORTED;
            if (d->color == 3 && d->depth > 8) return IMG_ERR_UNSUPPORTED;
            return IMG_OK;
        }
        if (memcmp(hdr + 4, "IEND", 4) == 0) return IMG_ERR_FORMAT;
        if (img_skip(d->r, len + 4) != 0) return IMG_ERR_FORMAT;
    }
}

int img_png_probe(ImgReader *r, ImgInfo *info)
{
    PngDec *d = &png_dec;
    int rc;
    memset(d, 0, sizeof(*d));
    d->r = r;
    rc = png_read_ihdr(d);
    if (rc != IMG_OK) return rc;
    if (img_dims_too_large(d->w, d->h)) return IMG_ERR_TOO_LARGE;
    info->w = d->w;
    info->h = d->h;
    return IMG_OK;
}

int img_png_decode(ImgReader *r, ImgSink sink, void *ctx, ImgInfo *out)
{
    PngDec *d = &png_dec;
    int rc, i;
    memset(d, 0, sizeof(*d));
    d->r = r;
    d->sink = sink;
    d->ctx = ctx;
    for (i = 0; i < 256; i++) d->pal_alpha[i] = 255;
    rc = png_read_ihdr(d);
    if (rc != IMG_OK) return rc;
    if (img_dims_too_large(d->w, d->h)) return IMG_ERR_TOO_LARGE;
    out->w = d->w;
    out->h = d->h;
    if (img_view_plan(ctx, (const ImgView **)&d->view) &&
        d->view->src_w == d->w && d->view->src_h == d->h) {
        d->planned = 1;
        d->nsamp = img_view_sample_xs(d->view, png_xs, 256);
    }
    /* Walk chunks up to the first IDAT, collecting PLTE/tRNS. The
     * reader sits right after the IHDR data; its CRC follows. */
    if (img_skip(r, 4) != 0) return IMG_ERR_FORMAT;
    for (;;) {
        uint8_t hdr[8];
        uint32_t len;
        if (img_read_exact(r, hdr, 8) != 0) return IMG_ERR_FORMAT;
        len = img_rd32be(hdr);
        if (memcmp(hdr + 4, "PLTE", 4) == 0) {
            uint32_t n = len / 3, k;
            if (n > 256) n = 256;
            for (k = 0; k < n; k++) {
                uint8_t rgb[3];
                if (img_read_exact(r, rgb, 3) != 0) return IMG_ERR_FORMAT;
                d->pal565[k] = img_rgb565(rgb[0], rgb[1], rgb[2]);
            }
            if (img_skip(r, (len - n * 3) + 4) != 0) return IMG_ERR_FORMAT;
        } else if (memcmp(hdr + 4, "tRNS", 4) == 0) {
            if (d->color == 3) {
                uint32_t n = len < 256 ? len : 256, k;
                for (k = 0; k < n; k++) {
                    int a = img_getc(r);
                    if (a < 0) return IMG_ERR_FORMAT;
                    d->pal_alpha[k] = (uint8_t)a;
                }
                if (img_skip(r, (len - n) + 4) != 0) return IMG_ERR_FORMAT;
            } else if (d->color == 0 && len >= 2) {
                uint8_t b[2];
                if (img_read_exact(r, b, 2) != 0) return IMG_ERR_FORMAT;
                d->trns_gray = (uint16_t)((b[0] << 8) | b[1]);
                d->trns_valid = 1;
                if (img_skip(r, (len - 2) + 4) != 0) return IMG_ERR_FORMAT;
            } else if (d->color == 2 && len >= 6) {
                uint8_t b[6];
                if (img_read_exact(r, b, 6) != 0) return IMG_ERR_FORMAT;
                d->trns_r = (uint16_t)((b[0] << 8) | b[1]);
                d->trns_g = (uint16_t)((b[2] << 8) | b[3]);
                d->trns_b = (uint16_t)((b[4] << 8) | b[5]);
                d->trns_valid = 1;
                if (img_skip(r, (len - 6) + 4) != 0) return IMG_ERR_FORMAT;
            } else {
                if (img_skip(r, len + 4) != 0) return IMG_ERR_FORMAT;
            }
        } else if (memcmp(hdr + 4, "IDAT", 4) == 0) {
            d->idat_left = len;
            d->have_chunk = 1;
            break;
        } else if (memcmp(hdr + 4, "IEND", 4) == 0) {
            return IMG_ERR_FORMAT;
        } else {
            if (img_skip(r, len + 4) != 0) return IMG_ERR_FORMAT;
        }
    }
    png_setup_pass(d);
    rc = png_inflate(d);
    if (rc == 0) return IMG_OK;
    return rc == -2 ? IMG_ERR_ABORTED : IMG_ERR_FORMAT;
}

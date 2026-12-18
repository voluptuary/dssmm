/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Original project: Image viewer in voluptuary/pogo.gba; GPL-2.0-or-later. DSSMM modification: reject malformed and overflowing BMP dimensions before decode. Date: 2026-12-18. */
/* image plugin: BMP decoder (uncompressed 1/4/8/16/24/32 bpp, plus
 * BI_BITFIELDS for 16/32 bpp; top-down and bottom-up). Modified in
 * this repository; see Git history for details. Date: 2026-12-18. */
#include <string.h>
#include "img_decoders.h"

typedef struct {
    uint32_t data_off;
    int32_t width;
    int32_t height;      /* negative = top-down */
    uint16_t bpp;
    uint32_t compression;
    int ncolors;
    uint16_t pal565[256];
    uint32_t mask_r, mask_g, mask_b;
    int std_kind;   /* 0=generic bitfields, 1=555, 2=565, 3=888 bytes */
} BmpHead;

static int bmp_read_head(ImgReader *r, BmpHead *bh)
{
    uint8_t hdr[54];
    uint32_t dibsize;
    if (img_seek(r, 0) != 0) return IMG_ERR_IO;
    if (img_read_exact(r, hdr, sizeof(hdr)) != 0) return IMG_ERR_FORMAT;
    if (hdr[0] != 'B' || hdr[1] != 'M') return IMG_ERR_FORMAT;
    dibsize = img_rd32le(hdr + 14);
    memset(bh, 0, sizeof(*bh));
    bh->data_off = img_rd32le(hdr + 10);
    bh->ncolors = -1;
    if (dibsize == 12) { /* BITMAPCOREHEADER */
        bh->width = img_rd16le(hdr + 18);
        bh->height = img_rd16le(hdr + 20);
        bh->bpp = img_rd16le(hdr + 24);
        bh->compression = 0;
    } else if (dibsize >= 40) {
        bh->width = (int32_t)img_rd32le(hdr + 18);
        bh->height = (int32_t)img_rd32le(hdr + 22);
        bh->bpp = img_rd16le(hdr + 28);
        bh->compression = img_rd32le(hdr + 30);
        bh->ncolors = (int)img_rd32le(hdr + 46);
    } else {
        return IMG_ERR_FORMAT;
    }
    /* width is unsigned in practice; height may be negative (top-down)
     * but INT32_MIN would overflow the negation in the callers. */
    if (bh->width <= 0 || bh->height == 0 ||
        bh->height == (int32_t)0x80000000u) return IMG_ERR_FORMAT;
    if (bh->bpp != 1 && bh->bpp != 4 && bh->bpp != 8 && bh->bpp != 16 &&
        bh->bpp != 24 && bh->bpp != 32)
        return IMG_ERR_UNSUPPORTED;
    if (bh->compression != 0 && bh->compression != 3)
        return IMG_ERR_UNSUPPORTED; /* RLE / JPEG-compressed BMP */
    if (bh->compression == 3) {
        uint8_t m[12];
        /* Bitfield masks always sit right after the 40-byte core
         * header (file offset 54): after a 40-byte DIB they're the
         * external masks, and V2-V5 headers embed them there too.
         * (Reading at 14+dibsize read pixel data for V4/V5 files and
         * inverted their colors.) */
        if (img_seek(r, 54) != 0 ||
            img_read_exact(r, m, sizeof(m)) != 0)
            return IMG_ERR_FORMAT;
        bh->mask_r = img_rd32le(m);
        bh->mask_g = img_rd32le(m + 4);
        bh->mask_b = img_rd32le(m + 8);
    } else if (bh->bpp == 16) {
        bh->mask_r = 0x7C00; bh->mask_g = 0x03E0; bh->mask_b = 0x001F;
    } else if (bh->bpp == 32) {
        bh->mask_r = 0x00FF0000u; bh->mask_g = 0x0000FF00u; bh->mask_b = 0x000000FFu;
    }
    /* Fast-path classification (standard masks only; anything else
     * keeps the exact generic chan5 division path). */
    bh->std_kind = 0;
    if (bh->bpp == 16 || bh->bpp == 32) {
        if (bh->mask_r == 0x7C00u && bh->mask_g == 0x03E0u && bh->mask_b == 0x001Fu)
            bh->std_kind = 1;
        else if (bh->mask_r == 0xF800u && bh->mask_g == 0x07E0u && bh->mask_b == 0x001Fu)
            bh->std_kind = 2;
        else if (bh->mask_r == 0x00FF0000u && bh->mask_g == 0x0000FF00u && bh->mask_b == 0x000000FFu)
            bh->std_kind = 3;
    }
    if (bh->bpp <= 8) {
        int count = (bh->ncolors > 0 && bh->ncolors <= 256)
                        ? bh->ncolors : (1 << bh->bpp);
        uint32_t pal_off = 14 + dibsize;
        int entry = (dibsize == 12) ? 3 : 4;
        uint8_t e[4];
        int i;
        bh->ncolors = count;
        for (i = 0; i < count; i++) {
            if (img_seek(r, pal_off + (uint32_t)i * entry) != 0 ||
                img_read_exact(r, e, entry) != 0)
                return IMG_ERR_FORMAT;
            bh->pal565[i] = img_rgb565(e[2], e[1], e[0]);
        }
    }
    return IMG_OK;
}

int img_bmp_probe(ImgReader *r, ImgInfo *info)
{
    BmpHead bh;
    int rc = bmp_read_head(r, &bh);
    int w, h;
    if (rc != IMG_OK) return rc;
    w = bh.width < 0 ? -bh.width : bh.width;
    h = bh.height < 0 ? -bh.height : bh.height;
    if (img_dims_too_large(w, h)) return IMG_ERR_TOO_LARGE;
    info->w = w;
    info->h = h;
    return IMG_OK;
}

static uint16_t bitfield565(uint32_t v, uint32_t mask)
{
    uint32_t c, maxv;
    int shift = 0;
    if (!mask) return 0;
    while (!((mask >> shift) & 1u)) shift++;
    maxv = mask >> shift;
    c = (v & mask) >> shift;
    return (uint16_t)((c * 255u) / maxv);
}

/* Split a bitfield channel into its 5-bit output contribution. */
static uint16_t chan5(uint32_t v, uint32_t mask)
{
    uint32_t c8 = bitfield565(v, mask);
    return (uint16_t)(c8 >> 3);
}

/* Shared scratch arena slices (see img_reader.h). */
#define bmp_row (img_scratch + 0)
#define bmp_rowpx ((uint16_t *)(img_scratch + 16384))
#define bmp_xs ((int *)(img_scratch + 32768))

/* Convert one pixel whose bytes start at p (for 1/4 bpp p points at
 * the byte containing pixel x). Shared by the full-row and sampled
 * paths. */
static uint16_t bmp_pixel565(const BmpHead *bh, const uint8_t *p, int x)
{
    switch (bh->bpp) {
    case 1: {
        int idx = (p[0] >> (7 - (x & 7))) & 1;
        return bh->pal565[idx & 255];
    }
    case 4: {
        uint8_t byte = p[0];
        int idx = (x & 1) ? (byte & 15) : (byte >> 4);
        return bh->pal565[idx];
    }
    case 8:
        return bh->pal565[p[0]];
    case 16: {
        uint32_t v = img_rd16le(p);
        if (bh->std_kind == 1) {
            /* 555 -> BGR555 field swap, no division. */
            return (uint16_t)(((v & 0x001Fu) << 10) | (v & 0x03E0u) |
                              ((v & 0x7C00u) >> 10));
        } else if (bh->std_kind == 2) {
            /* 565 -> BGR555 (green 6->5 bits). */
            return (uint16_t)(((v & 0x001Fu) << 10) | ((v >> 1) & 0x03E0u) |
                              ((v & 0xF800u) >> 11));
        }
        return (uint16_t)(chan5(v, bh->mask_r) |
                          (chan5(v, bh->mask_g) << 5) |
                          (chan5(v, bh->mask_b) << 10));
    }
    case 24:
        return img_rgb565(p[2], p[1], p[0]);
    default: { /* 32: alpha byte ignored (often unused) */
        if (bh->compression == 3 && bh->std_kind != 3) {
            uint32_t v = img_rd32le(p);
            return (uint16_t)(chan5(v, bh->mask_r) |
                              (chan5(v, bh->mask_g) << 5) |
                              (chan5(v, bh->mask_b) << 10));
        }
        return img_rgb565(p[2], p[1], p[0]);
    }
    }
}

/* Byte offset of pixel x within a stride row. */
static uint32_t bmp_byteoff(const BmpHead *bh, int x)
{
    if (bh->bpp == 1) return (uint32_t)(x >> 3);
    if (bh->bpp == 4) return (uint32_t)(x >> 1);
    if (bh->bpp == 8) return (uint32_t)x;
    if (bh->bpp == 16) return (uint32_t)x * 2u;
    if (bh->bpp == 24) return (uint32_t)x * 3u;
    return (uint32_t)x * 4u;
}

/* Bytes to read for one sampled pixel (packed modes share a byte). */
static int bmp_pxbytes(const BmpHead *bh)
{
    if (bh->bpp <= 8) return 1;
    if (bh->bpp == 16) return 2;
    if (bh->bpp == 24) return 3;
    return 4;
}

int img_bmp_decode(ImgReader *r, ImgSink sink, void *ctx, ImgInfo *out)
{
    BmpHead bh;
    int rc = bmp_read_head(r, &bh);
    int w, h, topdown, row;
    uint32_t stride;
    /* Sample plan (view-aware fast path): when the sink ctx is an
     * ImgView laid out for this image, rows mapping to no screen row
     * are seeked over unread and only sampled columns are converted
     * (sparse downscale views read only the sampled pixels' bytes,
     * skipping most of the file's SD transfer). Otherwise the plain
     * full-row path below runs unchanged. */
    ImgView *view = NULL;
    int planned, nsamp = 0, sparse = 0, i;
    if (rc != IMG_OK) return rc;
    w = bh.width < 0 ? -bh.width : bh.width;
    h = bh.height < 0 ? -bh.height : bh.height;
    if (img_dims_too_large(w, h)) return IMG_ERR_TOO_LARGE;
    out->w = w;
    out->h = h;
    topdown = bh.height < 0;
    stride = (((uint32_t)w * bh.bpp + 31u) / 32u) * 4u;
    planned = img_view_plan(ctx, (const ImgView **)&view) &&
              view->src_w == w && view->src_h == h;
    if (planned) {
        nsamp = img_view_sample_xs(view, bmp_xs, 256);
        for (i = 1; i < nsamp; i++)
            if (bmp_xs[i] != bmp_xs[i - 1] + 1) { sparse = 1; break; }
    }
    if (!planned && img_seek(r, bh.data_off) != 0) return IMG_ERR_FORMAT;
    for (row = 0; row < h; row++) {
        int sy = topdown ? row : (h - 1 - row);
        if (planned && !img_view_row_visible(view, sy)) {
            if (img_view_account_pixels(view, (uint32_t)w))
                return IMG_ERR_ABORTED;
            continue;
        }
        if (!planned) {
            int x;
            if (img_read_exact(r, bmp_row, stride) != 0)
                return IMG_ERR_FORMAT;
            for (x = 0; x < w; x++)
                bmp_rowpx[x] = bmp_pixel565(&bh,
                                            bmp_row + bmp_byteoff(&bh, x), x);
            if (sink(ctx, 0, sy, bmp_rowpx, w)) return IMG_ERR_ABORTED;
            continue;
        }
        if (sparse) {
            int nb = bmp_pxbytes(&bh);
            for (i = 0; i < nsamp; i++) {
                uint8_t pb[4];
                uint32_t off = bh.data_off + (uint32_t)row * stride +
                               bmp_byteoff(&bh, bmp_xs[i]);
                if (img_seek(r, off) != 0 ||
                    img_read_exact(r, pb, (uint32_t)nb) != 0)
                    return IMG_ERR_FORMAT;
                bmp_rowpx[i] = bmp_pixel565(&bh, pb, bmp_xs[i]);
            }
        } else {
            if (img_seek(r, bh.data_off + (uint32_t)row * stride) != 0 ||
                img_read_exact(r, bmp_row, stride) != 0)
                return IMG_ERR_FORMAT;
            for (i = 0; i < nsamp; i++)
                bmp_rowpx[i] = bmp_pixel565(&bh,
                                            bmp_row + bmp_byteoff(&bh, bmp_xs[i]),
                                            bmp_xs[i]);
        }
        if (img_view_emit_samples(view, sink, bmp_xs, nsamp, sy,
                                  bmp_rowpx, 0, w))
            return IMG_ERR_ABORTED;
    }
    return IMG_OK;
}

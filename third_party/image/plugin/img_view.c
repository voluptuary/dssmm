/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Original project: Image viewer in voluptuary/pogo.gba; GPL-2.0-or-later. DSSMM modification: retain clipped fixed-point view mapping and bounded image dimensions. Date: 2026-12-18. */
/* image plugin: fit/stretch/zoom/scroll view mapping. Modified in this
 * repository; see Git history for details. Date: 2026-12-18. */
#include <string.h>
#include "img_view.h"

#define Q16 65536

static int32_t base_steps(int src_w, int src_h, int stretch,
                          int32_t *step_x, int32_t *step_y)
{
    int32_t sx = (int32_t)(((int64_t)src_w << 16) / IMG_SCREEN_W);
    int32_t sy = (int32_t)(((int64_t)src_h << 16) / IMG_SCREEN_H);
    if (sx < 1) sx = 1;
    if (sy < 1) sy = 1;
    if (stretch) {
        *step_x = sx;
        *step_y = sy;
        return 0;
    }
    *step_x = *step_y = (sx > sy ? sx : sy);
    if (*step_x < Q16) *step_x = *step_y = Q16; /* fit never upscales */
    return 0;
}

static void zoom_steps(int32_t base, int zoom, int32_t *out)
{
    int32_t s = base;
    int i;
    for (i = 0; i < zoom; i++) {
        s >>= 1;
        if (base >= Q16 && s < Q16) s = Q16; /* rounded to native */
        if (s < 4096) s = 4096;              /* finite zoom on upscales */
    }
    *out = s;
}

int img_view_max_zoom(int src_w, int src_h, int stretch)
{
    int32_t bx, by, ax, ay, zx, zy;
    int z = 0;
    base_steps(src_w, src_h, stretch, &bx, &by);
    for (;;) {
        zoom_steps(bx, z, &ax);
        zoom_steps(by, z, &ay);
        zoom_steps(bx, z + 1, &zx);
        zoom_steps(by, z + 1, &zy);
        if (zx == ax && zy == ay) break;
        z++;
        if (z > 24) break;
    }
    return z;
}

void img_view_layout(ImgView *v, int src_w, int src_h, int stretch, int zoom,
                     int32_t scroll_x, int32_t scroll_y,
                     uint16_t *fb, uint16_t bg)
{
    int32_t bx, by;
    int64_t vis_x, vis_y, max_x, max_y, x0, y0;
    int cw, ch;

    memset(v, 0, sizeof(*v));
    v->magic = IMG_VIEW_MAGIC;
    v->src_w = src_w;
    v->src_h = src_h;
    v->stretch = stretch;
    v->zoom = zoom;
    v->fb = fb;
    v->bg = bg;

    base_steps(src_w, src_h, stretch, &bx, &by);
    zoom_steps(bx, zoom, &v->step_x_q16);
    zoom_steps(by, zoom, &v->step_y_q16);

    cw = (int)(((int64_t)src_w << 16) + v->step_x_q16 - 1) / v->step_x_q16;
    ch = (int)(((int64_t)src_h << 16) + v->step_y_q16 - 1) / v->step_y_q16;
    if (cw > IMG_SCREEN_W) cw = IMG_SCREEN_W;
    if (ch > IMG_SCREEN_H) ch = IMG_SCREEN_H;
    if (cw < 1) cw = 1;
    if (ch < 1) ch = 1;
    v->content_w = cw;
    v->content_h = ch;
    v->off_x = (IMG_SCREEN_W - cw) / 2;
    v->off_y = (IMG_SCREEN_H - ch) / 2;

    vis_x = (int64_t)cw * v->step_x_q16;
    vis_y = (int64_t)ch * v->step_y_q16;
    max_x = ((int64_t)src_w << 16) - vis_x;
    if (max_x < 0) max_x = 0;
    max_y = ((int64_t)src_h << 16) - vis_y;
    if (max_y < 0) max_y = 0;

    x0 = (int64_t)scroll_x << 16;
    y0 = (int64_t)scroll_y << 16;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x0 > max_x) x0 = max_x;
    if (y0 > max_y) y0 = max_y;
    v->src_x0_q16 = (int32_t)x0;
    v->src_y0_q16 = (int32_t)y0;
    v->scroll_x = (int32_t)(x0 >> 16);
    v->scroll_y = (int32_t)(y0 >> 16);
    v->pixels_total = (uint32_t)src_w * (uint32_t)src_h;
    v->report_step = v->pixels_total / 200u;
    if (v->report_step < 1) v->report_step = 1;
    v->last_sy_y = -1;
    v->seg_y = -1;
    v->seg_x = 0;
    v->seg_sx = 0;
    v->seg_next_q16 = 0;
}

void img_view_center(const ImgView *v, int32_t *cx, int32_t *cy)
{
    *cx = v->src_x0_q16 + (int32_t)(((int64_t)v->content_w * v->step_x_q16) / 2);
    *cy = v->src_y0_q16 + (int32_t)(((int64_t)v->content_h * v->step_y_q16) / 2);
    *cx >>= 16;
    *cy >>= 16;
}

void img_view_clear(const ImgView *v)
{
    int i;
    for (i = 0; i < IMG_SCREEN_W * IMG_SCREEN_H; i++) v->fb[i] = v->bg;
}

/* floor((a - b) / step) for a possibly negative numerator (b is the
 * view origin). Implemented via explicit sign handling. */
static int64_t floor_div(int64_t num, int64_t den)
{
    if (num >= 0) return num / den;
    return -((-num + den - 1) / den);
}

int img_view_plan(const void *ctx, const ImgView **out)
{
    const ImgView *v = (const ImgView *)ctx;
    if (out) *out = NULL;
    if (!v || v->magic != IMG_VIEW_MAGIC) return 0;
    if (out) *out = v;
    return 1;
}

__attribute__((section(".iwram")))
int img_view_account_pixels(ImgView *v, uint32_t count)
{
    if (!count) return 0;
    v->pixels_seen += count;
    if (v->progress &&
        v->pixels_seen - v->last_reported >= v->report_step) {
        v->last_reported = v->pixels_seen;
        v->progress(v->progress_ctx, v->pixels_seen, v->pixels_total);
        if (v->abort) return 1;
    }
    return 0;
}

int img_view_row_visible(const ImgView *v, int src_y)
{
    int64_t yrel = ((int64_t)src_y << 16) - v->src_y0_q16;
    int64_t ylim = (int64_t)v->content_h * v->step_y_q16;
    int64_t a, b;
    if (yrel + Q16 <= 0 || yrel >= ylim) return 0;
    a = floor_div(yrel, v->step_y_q16);
    b = floor_div(yrel + Q16, v->step_y_q16);
    if (a < 0) a = 0;
    if (b > v->content_h) b = v->content_h;
    return b > a;
}

int img_view_sample_xs(const ImgView *v, int *xs, int max_xs)
{
    int n = 0, sx;
    if (v->step_x_q16 >= Q16) {
        /* Downscale/native: position sampled for each screen column. */
        for (sx = 0; sx < v->content_w && n < max_xs; sx++) {
            int64_t xq = (int64_t)v->src_x0_q16 +
                         (int64_t)sx * v->step_x_q16;
            int x = (int)(xq >> 16);
            if (x < 0 || x >= v->src_w) continue;
            xs[n++] = x;
        }
    } else {
        /* Upscale: every source x whose interval overlaps the view. */
        int64_t lo = v->src_x0_q16 >> 16;
        int64_t hi = (v->src_x0_q16 +
                      (int64_t)v->content_w * v->step_x_q16 + Q16 - 1) >> 16;
        int x;
        if (lo < 0) lo = 0;
        if (hi > v->src_w) hi = v->src_w;
        for (x = (int)lo; x < (int)hi && n < max_xs; x++)
            xs[n++] = x;
    }
    return n;
}

__attribute__((section(".iwram")))
int img_view_emit_samples(ImgView *v, ImgSink sink, const int *xs, int n,
                          int src_y, const uint16_t *px,
                          int x_base, int total_w)
{
    int prev_end = x_base;
    int run_start = 0;
    int i;
    for (i = 0; i < n; i++) {
        if (xs[i] > prev_end &&
            img_view_account_pixels(v, (uint32_t)(xs[i] - prev_end)))
            return 1;
        if (i == n - 1 || xs[i + 1] != xs[i] + 1) {
            if (sink(v, xs[run_start], src_y, &px[run_start],
                     i - run_start + 1))
                return 1;
            run_start = i + 1;
        }
        prev_end = xs[i] + 1;
    }
    if (x_base + total_w > prev_end &&
        img_view_account_pixels(v, (uint32_t)(x_base + total_w - prev_end)))
        return 1;
    return 0;
}

__attribute__((section(".iwram")))
int img_view_segment(void *ctx, int src_x, int src_y,
                     const uint16_t *px, int count)
{
    ImgView *v = (ImgView *)ctx;
    int64_t sy0, sy1;
    int sy, i;

    /* Progress/abort accounting first: every delivered pixel counts,
     * even rows outside the visible window (decode work progress). */
    if (img_view_account_pixels(v, (uint32_t)count)) return 1;

    /* Row interval, cached per source row (segments arrive in long
     * runs of the same src_y, notably JPG MCU strips). */
    if (src_y != v->last_sy_y) {
        int64_t yrel = ((int64_t)src_y << 16) - v->src_y0_q16;
        int64_t ylim = (int64_t)v->content_h * v->step_y_q16;
        v->last_sy_y = src_y;
        if (yrel + Q16 <= 0 || yrel >= ylim) {
            v->last_sy0 = v->last_sy1 = 0;
        } else {
            int64_t a = floor_div(yrel, v->step_y_q16);
            int64_t b = floor_div(yrel + Q16, v->step_y_q16);
            if (a < 0) a = 0;
            if (b > v->content_h) b = v->content_h;
            v->last_sy0 = (int32_t)a;
            v->last_sy1 = (int32_t)b;
        }
    }
    sy0 = v->last_sy0;
    sy1 = v->last_sy1;
    if (sy1 <= sy0) return 0;

    if (v->step_x_q16 == Q16 && v->step_y_q16 == Q16) {
        /* Native 1:1: segment slice is contiguous in source and dest;
         * one clipped word copy per output row (the common case for
         * screenshots/boxart at native size). src_x0 is a multiple of
         * Q16 here (scroll steps are whole pixels at step Q16). */
        int64_t xrel0 = ((int64_t)src_x << 16) - v->src_x0_q16;
        int dstx = (int)(xrel0 >> 16);
        int soff = 0;
        int cnt2 = count;
        if (dstx < 0) { soff = -dstx; cnt2 -= soff; dstx = 0; }
        if (dstx + cnt2 > v->content_w) cnt2 = v->content_w - dstx;
        if (cnt2 > 0) {
            int sy;
            const uint16_t *spx = px + soff;
            for (sy = (int)sy0; sy < (int)sy1; sy++) {
                uint16_t *row = &v->fb[(v->off_y + sy) * IMG_SCREEN_W +
                                       v->off_x + dstx];
                int j;
                for (j = 0; j < cnt2; j++) row[j] = spx[j];
            }
        }
        return 0;
    }

    if (v->step_x_q16 >= Q16) {
        /* Downscale/native: one division per segment, then an
         * accumulator walk emits each sampled source pixel once.
         * Integer steps (the common fit case) take a plain-int
         * stride walk; general steps use int32 fixed point
         * (coordinates here are bounded by src_w<=4096, so Q16
         * values fit in 32 bits). */
        if ((v->step_x_q16 & (Q16 - 1)) == 0) {
            int k = v->step_x_q16 >> 16;
            int src_x0i = v->src_x0_q16 >> 16;
            int sx;
            if (src_y == v->seg_y && src_x >= v->seg_x) {
                sx = v->seg_sx;
                while (sx < v->content_w && src_x0i + sx * k < src_x) sx++;
            } else {
                sx = 0;
                if (src_x > src_x0i) sx = (src_x - src_x0i + k - 1) / k;
            }
            for (; sx < v->content_w; sx++) {
                int spos = src_x0i + sx * k;
                int ii = spos - src_x;
                uint16_t *row;
                int sy;
                if (ii >= count) break;
                if (ii < 0) continue;
                row = &v->fb[(v->off_y) * IMG_SCREEN_W + v->off_x + sx];
                for (sy = (int)sy0; sy < (int)sy1; sy++)
                    row[sy * IMG_SCREEN_W] = px[ii];
            }
            v->seg_y = src_y;
            v->seg_x = src_x + count;
            v->seg_sx = sx;
            return 0;
        }
        {
            int32_t sx, next_q16;
            if (src_y == v->seg_y && src_x >= v->seg_x) {
                sx = v->seg_sx;
                next_q16 = v->seg_next_q16;
            } else {
                int32_t xrel0 = ((int32_t)src_x << 16) - v->src_x0_q16;
                sx = (int32_t)floor_div(xrel0, v->step_x_q16);
                if (sx < 0) sx = 0;
                next_q16 = v->src_x0_q16 + sx * v->step_x_q16;
            }
            if (sx >= v->content_w) {
                v->seg_y = src_y;
                v->seg_x = src_x + count;
                v->seg_sx = sx;
                v->seg_next_q16 = next_q16;
                return 0;
            }
            for (i = 0; i < count; i++) {
                int x = src_x + i;
                int32_t nx = next_q16 >> 16;
                if (x < nx) continue;
                while (x > nx && sx < v->content_w) {
                    sx++;
                    next_q16 += v->step_x_q16;
                    nx = next_q16 >> 16;
                }
                if (sx >= v->content_w) break;
                if (x != nx) continue;
                {
                    uint16_t *row = &v->fb[(v->off_y) * IMG_SCREEN_W + v->off_x + sx];
                    for (sy = (int)sy0; sy < (int)sy1; sy++)
                        row[sy * IMG_SCREEN_W] = px[i];
                }
                sx++;
                next_q16 += v->step_x_q16;
            }
            v->seg_y = src_y;
            v->seg_x = src_x + count;
            v->seg_sx = sx;
            v->seg_next_q16 = next_q16;
            return 0;
        }
    }

    /* Upscale (step < 1, stretch of a small image): interval fill. */
    {
        int64_t xlim = (int64_t)v->content_w * v->step_x_q16;
        for (i = 0; i < count; i++) {
            int64_t xrel = ((int64_t)(src_x + i) << 16) - v->src_x0_q16;
            int64_t sx0, sx1;
            int sx;
            if (xrel + Q16 <= 0 || xrel >= xlim) continue;
            sx0 = floor_div(xrel, v->step_x_q16);
            sx1 = floor_div(xrel + Q16, v->step_x_q16);
            if (sx0 < 0) sx0 = 0;
            if (sx1 > v->content_w) sx1 = v->content_w;
            for (sx = (int)sx0; sx < (int)sx1; sx++) {
                uint16_t *row = &v->fb[(v->off_y) * IMG_SCREEN_W + v->off_x + sx];
                for (sy = (int)sy0; sy < (int)sy1; sy++)
                    row[sy * IMG_SCREEN_W] = px[i];
            }
        }
    }
    return 0;
}

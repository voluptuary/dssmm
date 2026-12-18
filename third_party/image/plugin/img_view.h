/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Original project: Image viewer in voluptuary/pogo.gba; GPL-2.0-or-later. DSSMM modification: expose checked view clipping and dimension helpers to plugin and host tests. Date: 2026-12-18. */
/* image plugin: fit/stretch/zoom/scroll view mapping from streamed
 * source pixels into the 240x160 framebuffer. Pure fixed-point logic
 * (no hardware access), so the host tests in ../tests exercise the
 * exact code the plugin runs. */
#ifndef IMG_VIEW_H
#define IMG_VIEW_H

#include <stdint.h>

#define IMG_SCREEN_W 240
#define IMG_SCREEN_H 160

enum {
    IMG_OK = 0,
    IMG_ERR_FORMAT = -1,       /* not a supported image / corrupt */
    IMG_ERR_TOO_LARGE = -2,    /* exceeds GBA processing limits */
    IMG_ERR_UNSUPPORTED = -3,  /* valid format, unsupported variant */
    IMG_ERR_IO = -4,
    IMG_ERR_ABORTED = -5       /* user interrupted the decode (menu key) */
};

/* Hard processing limits (see ../README.md): files up to the standard
 * 14 MiB PogoShell payload bound; dimensions and pixel count bounded
 * so per-row decode buffers and decode time stay within the GBA. */
#define IMG_MAX_FILE_SIZE (14u * 1024u * 1024u)
#define IMG_MAX_DIM 4096
#define IMG_MAX_PIXELS 6000000u

/* Pixel segment sink: count RGB565 pixels starting at (src_x, src_y).
 * Returns 0 to continue decoding, 1 to abort it (user pressed the
 * menu combo mid-render; decoders propagate IMG_ERR_ABORTED). */
typedef int (*ImgSink)(void *ctx, int src_x, int src_y,
                       const uint16_t *px, int count);

/* First-field discriminant so decoders can tell whether the sink ctx
 * is an ImgView (and thus may be queried for a sample plan). */
#define IMG_VIEW_MAGIC 0x49564731u /* 'IGV1' */

typedef struct {
    uint32_t magic;              /* IMG_VIEW_MAGIC when layout is set */
    int src_w, src_h;
    int stretch;               /* 0 = fit (aspect preserved), 1 = fill */
    int zoom;                  /* 2x steps above the base view */
    int32_t step_x_q16;        /* source px per screen px, <<16 */
    int32_t step_y_q16;
    int content_w, content_h;  /* on-screen size of the image rect */
    int off_x, off_y;          /* top-left of the rect on screen */
    int32_t src_x0_q16;        /* source coord at the rect's left edge */
    int32_t src_y0_q16;
    int32_t scroll_x, scroll_y; /* clamped source offsets actually used */
    uint16_t *fb;              /* 240x160 framebuffer */
    uint16_t bg;
    /* Decode progress reporting (optional, set after layout). The
     * sink calls progress() with accumulated delivered pixels every
     * ~0.5% of the image; the GBA viewer uses it for its rendering
     * popup. pixels_seen counts every pixel the decoder delivers,
     * including rows outside the visible window. */
    void (*progress)(void *ctx, uint32_t done, uint32_t total);
    void *progress_ctx;
    int abort;                 /* set by the progress callback */
    uint32_t pixels_seen;
    uint32_t pixels_total;
    uint32_t report_step;
    uint32_t last_reported;
    int last_sy_y;             /* src_y of the cached row interval */
    int32_t last_sy0, last_sy1;
    /* Continuation cache for downscale segments in one row: the
     * next screen column / sample position for src_x >= seg_x, so
     * back-to-back segment streams (sampled decoders emit per-pixel
     * segments) skip the per-segment division. */
    int seg_y, seg_x;
    int32_t seg_sx, seg_next_q16;
} ImgView;

/* Recompute all view geometry for stretch/zoom/scroll (src px offsets,
 * clamped). Stores the clamped scroll back into v->scroll_x/y. */
void img_view_layout(ImgView *v, int src_w, int src_h, int stretch, int zoom,
                     int32_t scroll_x, int32_t scroll_y,
                     uint16_t *fb, uint16_t bg);

/* Highest zoom level that still changes the view (stops at native). */
int img_view_max_zoom(int src_w, int src_h, int stretch);

void img_view_clear(const ImgView *v);

/* ImgSink implementation mapping a streamed segment into the fb. */
int img_view_segment(void *ctx, int src_x, int src_y,
                     const uint16_t *px, int count);

/* Center of the currently visible source rect, in source px. */
void img_view_center(const ImgView *v, int32_t *cx, int32_t *cy);

/* ---- Decoder sample plan (optional fast path) ----
 * When the sink ctx is an ImgView (img_view_plan returns 1), decoders
 * may skip work the view would discard: rows mapping to no screen row
 * and, for downscale views, source columns that are never sampled.
 * Skipped pixels must still be accounted via img_view_account_pixels
 * (or img_view_emit_samples) so progress/abort reporting stays exact.
 * Returns 1 and sets *out when ctx is a laid-out ImgView. */
int img_view_plan(const void *ctx, const ImgView **out);
/* Progress/abort accounting for count pixels not emitted via the sink.
 * Returns 1 when the progress callback requested abort. */
int img_view_account_pixels(ImgView *v, uint32_t count);
/* 1 when source row src_y maps to at least one screen row. */
int img_view_row_visible(const ImgView *v, int src_y);
/* Source x coordinates the view samples, increasing, within
 * [0,src_w); returns the count (at most max_xs). Downscale/native:
 * the sampled positions. Upscale: every visible source x. */
int img_view_sample_xs(const ImgView *v, int *xs, int max_xs);
/* Emit gathered px[i] for source xs[i] (increasing) in runs of
 * consecutive x, accounting every source pixel in
 * [x_base, x_base+total_w): sampled ones through the sink, the rest
 * here. Returns 1 on abort. sink's ctx must be v itself. */
int img_view_emit_samples(ImgView *v, ImgSink sink, const int *xs, int n,
                          int src_y, const uint16_t *px,
                          int x_base, int total_w);

static inline int img_dims_too_large(int w, int h)
{
    if (w <= 0 || h <= 0) return 1; /* unusable dims: never decode them */
    if (w > IMG_MAX_DIM || h > IMG_MAX_DIM) return 1;
    if ((uint32_t)w * (uint32_t)h > IMG_MAX_PIXELS) return 1;
    return 0;
}

/* GBA framebuffer colour: BGR555 (red in the low bits, as in the
 * RGB15 macro the other plugins use). */
static inline uint16_t img_rgb565(uint32_t r, uint32_t g, uint32_t b)
{
    return (uint16_t)((r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10));
}

#endif

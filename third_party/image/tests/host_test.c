/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Original project: Image viewer in voluptuary/pogo.gba; GPL-2.0-or-later. DSSMM modification: host regressions for malformed BMP dimensions and left-clipped view segments. Date: 2026-12-18. */
/* Host tests for the image plugin decoders + view mapper.
 * Build/run via image/tests/run-host-tests.sh. Test images come from
 * image/make-test-images.py (default dir work/image-test). Date: 2026-12-18. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "img_decoders.h"
#include "img_view.h"

static int checks, failures;
static uint16_t fb[IMG_SCREEN_W * IMG_SCREEN_H];

#define CHECK(cond, ...) do { \
    checks++; \
    if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
                   printf(__VA_ARGS__); printf("\n"); } \
} while (0)

static uint8_t *read_file(const char *path, uint32_t *size)
{
    FILE *f = fopen(path, "rb");
    uint8_t *buf;
    long n;
    if (!f) { printf("cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = malloc((size_t)n);
    if (fread(buf, 1, (size_t)n, f) != (size_t)n) { printf("short read %s\n", path); exit(2); }
    fclose(f);
    *size = (uint32_t)n;
    return buf;
}

static uint16_t px565_at(int x, int y) { return fb[y * IMG_SCREEN_W + x]; }

static int chan_diff(uint16_t a, uint16_t b, int shift)
{
    int d = (int)((a >> shift) & 31) - (int)((b >> shift) & 31);
    return d < 0 ? -d : d;
}

static void check_px(const char *what, int x, int y, uint16_t want, int tol)
{
    uint16_t got = px565_at(x, y);
    CHECK(chan_diff(got, want, 10) <= tol && chan_diff(got, want, 5) <= tol &&
          chan_diff(got, want, 0) <= tol,
          "%s fb(%d,%d)=%04x want %04x tol %d", what, x, y, got, want, tol);
}

/* GBA BGR555 values: R in bits 0-4, G in 5-9, B in 10-14. */
enum { RED = 0x001F, GREEN = 0x03E0, BLUE = 0x7C00, YELLOW = 0x03FF, BLACK = 0x0000 };

/* Decode file into fb with the given view; returns decode rc. */
static int decode_view(const char *path, int stretch, int zoom,
                       int32_t sx, int32_t sy, ImgInfo *info_out, ImgView *view_out)
{
    uint32_t size;
    uint8_t *data = read_file(path, &size);
    ImgReader r;
    ImgInfo info;
    ImgView view;
    int rc;
    img_reader_init_mem(&r, data, size);
    rc = img_probe(&r, &info);
    if (rc != IMG_OK) { free(data); return rc; }
    if (info_out) *info_out = info;
    img_view_layout(&view, info.w, info.h, stretch, zoom, sx, sy, fb, BLACK);
    if (view_out) *view_out = view;
    img_view_clear(&view);
    rc = img_decode(&r, img_view_segment, &view, &info);
    free(data);
    return rc;
}

static char pbuf[512];
static const char *tp(const char *name)
{
    snprintf(pbuf, sizeof(pbuf), "work/image-test/%s", name);
    return pbuf;
}

static void test_quadrants(const char *file, uint16_t tol)
{
    ImgInfo info;
    ImgView view;
    int rc = decode_view(tp(file), 0, 0, 0, 0, &info, &view);
    CHECK(rc == IMG_OK, "%s fit decode rc=%d", file, rc);
    if (rc != IMG_OK) return;
    CHECK(info.w == 320 && info.h == 240, "%s dims %dx%d", file, info.w, info.h);
    /* fit: step 1.5, content 214x160 (ceil(320/1.5)=214), off_x 13 */
    CHECK(view.content_w >= 212 && view.content_w <= 214 && view.content_h == 160,
          "%s fit content %dx%d", file, view.content_w, view.content_h);
    check_px(file, view.off_x + 20, 20, RED, tol);
    check_px(file, view.off_x + view.content_w - 20, 20, GREEN, tol);
    check_px(file, view.off_x + 20, 140, BLUE, tol);
    check_px(file, view.off_x + view.content_w - 20, 140, YELLOW, tol);
    CHECK(px565_at(0, 0) == BLACK, "%s fit letterbox bg", file);
}

static void test_stretch_zoom_scroll(const char *file)
{
    ImgInfo info;
    ImgView view;
    int rc = decode_view(tp(file), 1, 0, 0, 0, &info, &view);
    CHECK(rc == IMG_OK, "%s stretch rc=%d", file, rc);
    if (rc == IMG_OK) {
        CHECK(view.content_w == 240 && view.content_h == 160,
              "%s stretch content %dx%d", file, view.content_w, view.content_h);
        check_px(file, 30, 20, RED, 0);
        check_px(file, 210, 20, GREEN, 0);
        check_px(file, 30, 140, BLUE, 0);
        check_px(file, 210, 140, YELLOW, 0);
    }
    /* zoom 1 from fit: step rounds to native 1.0, content clamped 240x160 */
    rc = decode_view(tp(file), 0, 1, 0, 0, &info, &view);
    CHECK(rc == IMG_OK, "%s zoom rc=%d", file, rc);
    if (rc == IMG_OK) {
        CHECK(view.step_x_q16 == 65536 && view.step_y_q16 == 65536,
              "%s zoom native step %ld", file, (long)view.step_x_q16);
        check_px(file, 10, 10, RED, 0);
        check_px(file, 230, 10, GREEN, 0); /* src x=230 is in the right half */
        check_px(file, 10, 150, BLUE, 0);
    }
    /* scroll to the far corner at native zoom */
    rc = decode_view(tp(file), 0, 1, 80, 80, &info, &view);
    CHECK(rc == IMG_OK, "%s scroll rc=%d", file, rc);
    if (rc == IMG_OK) {
        CHECK(view.scroll_x == 80 && view.scroll_y == 80,
              "%s scroll clamp %ld,%ld", file, (long)view.scroll_x, (long)view.scroll_y);
        check_px(file, 10, 10, RED, 0);      /* src (90,90) */
        check_px(file, 230, 10, GREEN, 0);   /* src (310,90) */
        check_px(file, 10, 150, BLUE, 0);    /* src (90,230) */
        check_px(file, 230, 150, YELLOW, 0); /* src (310,230) */
    }
    /* scroll clamp: requesting way past the edge clamps to the same */
    rc = decode_view(tp(file), 0, 1, 9999, 9999, &info, &view);
    CHECK(rc == IMG_OK && view.scroll_x == 80 && view.scroll_y == 80,
          "%s scroll over-clamp rc=%d %ld,%ld", file, rc,
          (long)view.scroll_x, (long)view.scroll_y);
}

static int null_sink(void *c, int x, int y, const uint16_t *p, int n)
{
    (void)c; (void)x; (void)y; (void)p; (void)n;
    return 0;
}

/* Regression: BMP width INT_MIN must be rejected, not UB-wrapped past
 * the dimension cap into a giant row read. */
static void test_bmp_intmin_rejected(void)
{
    size_t sz = 62 + 200000;
    uint8_t *buf = calloc(1, sz);
    ImgReader r;
    ImgInfo info;
    int rc;
    CHECK(buf != NULL, "intmin bmp alloc");
    if (!buf) return;
    buf[0] = 'B'; buf[1] = 'M';
    buf[10] = 62;                 /* data_off: 54 header + 2-entry palette */
    buf[14] = 40;                 /* DIB size */
    buf[18] = 0; buf[19] = 0; buf[20] = 0; buf[21] = 0x80; /* width = INT_MIN */
    buf[22] = 1;                  /* height = 1 */
    buf[28] = 1;                  /* bpp = 1 */
    memset(buf + 62, 0xFF, sz - 62);
    img_reader_init_mem(&r, buf, (uint32_t)sz);
    rc = img_bmp_probe(&r, &info);
    CHECK(rc != IMG_OK, "INT_MIN width probe rc=%d (must reject)", rc);
    img_reader_init_mem(&r, buf, (uint32_t)sz);
    rc = img_bmp_decode(&r, null_sink, NULL, &info);
    CHECK(rc != IMG_OK, "INT_MIN width decode rc=%d (must reject)", rc);
    free(buf);
}

/* Regression: native 1:1 view left-clip must subtract the skipped source
 * pixels from the copy count, not read past the delivered segment. */
static void test_view_left_clip(void)
{
    uint16_t px[16];
    ImgView v;
    int i, rc;
    for (i = 0; i < 16; i++) px[i] = (uint16_t)(0x1000 + i);
    memset(fb, 0, sizeof(fb));
    img_view_layout(&v, 480, 320, 0, 1, 100, 0, fb, BLACK);
    /* Segment fully left of the scrolled view: nothing drawn. */
    rc = img_view_segment(&v, 0, 0, px, 16);
    CHECK(rc == 0, "left-clip fully-off rc=%d", rc);
    CHECK(px565_at(0, 0) == BLACK && px565_at(8, 0) == BLACK,
          "left-clip fully-off drew fb(%d)=%04x", 0, px565_at(0, 0));
    /* Segment partially visible: src x=90..105 at scroll 100 -> dst 0..5
     * must come from px[10..15], and nothing past dst 5. */
    rc = img_view_segment(&v, 90, 0, px, 16);
    CHECK(rc == 0, "left-clip partial rc=%d", rc);
    CHECK(px565_at(0, 0) == 0x100A && px565_at(5, 0) == 0x100F,
          "left-clip partial fb0=%04x fb5=%04x want 100a/100f",
          px565_at(0, 0), px565_at(5, 0));
    CHECK(px565_at(6, 0) == BLACK, "left-clip partial overran at fb6=%04x",
          px565_at(6, 0));
}


int main(void)
{
    ImgInfo info;
    ImgView view;
    int rc;

    test_quadrants("quad.png", 0);
    test_quadrants("quad.bmp", 0);
    test_quadrants("quad16_555.bmp", 0);
    test_quadrants("quad16_565bf.bmp", 0);
    test_quadrants("quad32v5.bmp", 0);
    test_quadrants("quad24td.bmp", 0);
    test_quadrants("quad.gif", 0);
    test_quadrants("quad.jpg", 2);
    test_stretch_zoom_scroll("quad.png");
    test_stretch_zoom_scroll("quad.bmp");
    test_stretch_zoom_scroll("quad.gif");
    test_bmp_intmin_rejected();
    test_view_left_clip();

    /* small image: fit stays native, centered */
    rc = decode_view(tp("small.png"), 0, 0, 0, 0, &info, &view);
    CHECK(rc == IMG_OK && info.w == 100 && info.h == 80, "small.png rc=%d", rc);
    if (rc == IMG_OK) {
        CHECK(view.content_w == 100 && view.content_h == 80 &&
              view.off_x == 70 && view.off_y == 40,
              "small fit content %dx%d off %d,%d", view.content_w,
              view.content_h, view.off_x, view.off_y);
        check_px("small", 75, 45, RED, 0);
        check_px("small", 165, 115, YELLOW, 0);
        CHECK(px565_at(0, 0) == BLACK, "small letterbox bg");
    }

    /* tall image: pillarboxed fit */
    rc = decode_view(tp("tall.png"), 0, 0, 0, 0, &info, &view);
    CHECK(rc == IMG_OK && info.w == 120 && info.h == 480, "tall.png rc=%d", rc);
    if (rc == IMG_OK) {
        CHECK(view.content_w == 40 && view.content_h == 160,
              "tall fit content %dx%d", view.content_w, view.content_h);
        check_px("tall", view.off_x + 5, 20, RED, 0);
        check_px("tall", view.off_x + 35, 140, YELLOW, 0);
    }

    /* gradient JPG/PNG: center pixel near the analytic gradient color */
    rc = decode_view(tp("grad.png"), 0, 0, 0, 0, &info, &view);
    CHECK(rc == IMG_OK, "grad.png rc=%d", rc);
    if (rc == IMG_OK) {
        /* fit step = max(640/240, 480/160) = 3 -> content 214x160;
         * screen center samples src ~(320,240) -> (128,128,128). */
        uint16_t got = px565_at(120, 80);
        CHECK(chan_diff(got, img_rgb565(128, 128, 128), 10) <= 1 &&
              chan_diff(got, img_rgb565(128, 128, 128), 5) <= 1 &&
              chan_diff(got, img_rgb565(128, 128, 128), 0) <= 1,
              "grad.png center %04x", got);
    }
    rc = decode_view(tp("grad.jpg"), 0, 0, 0, 0, &info, &view);
    CHECK(rc == IMG_OK, "grad.jpg rc=%d", rc);
    if (rc == IMG_OK) {
        uint16_t got = px565_at(120, 80);
        CHECK(chan_diff(got, img_rgb565(128, 128, 128), 10) <= 3 &&
              chan_diff(got, img_rgb565(128, 128, 128), 5) <= 3 &&
              chan_diff(got, img_rgb565(128, 128, 128), 0) <= 3,
              "grad.jpg center %04x", got);
    }

    /* interlaced PNG if the generator produced one */
    {
        FILE *f = fopen(tp("quad_interlaced.png"), "rb");
        if (f) {
            fclose(f);
            test_quadrants("quad_interlaced.png", 0);
        } else {
            printf("SKIP quad_interlaced.png (not generated)\n");
        }
    }

    /* extra PNG color types */
    test_quadrants("quad_pal.png", 0);
    rc = decode_view(tp("quad_rgba.png"), 0, 0, 0, 0, &info, &view);
    CHECK(rc == IMG_OK, "quad_rgba.png rc=%d", rc);
    if (rc == IMG_OK) {
        check_px("rgba TL opaque red", view.off_x + 20, 20, RED, 0);
        /* TR green at alpha 128 composites over black -> half green */
        check_px("rgba TR half green", view.off_x + view.content_w - 20, 20,
                 img_rgb565(0, 128, 0), 0);
        check_px("rgba BL opaque blue", view.off_x + 20, 140, BLUE, 0);
        check_px("rgba BR clear -> black", view.off_x + view.content_w - 20, 140,
                 BLACK, 0);
    }
    rc = decode_view(tp("gray16.png"), 0, 0, 0, 0, &info, &view);
    CHECK(rc == IMG_OK && info.w == 256 && info.h == 256, "gray16.png rc=%d", rc);
    if (rc == IMG_OK) {
        /* fit: step max(256/240,256/160)=1.6 -> content 160x160 off 40,0;
         * screen x=120 -> src x=(120-40)*1.6=128 -> value 128*257=32896,
         * high byte 128 -> gray 128. */
        uint16_t got = px565_at(120, 80);
        CHECK(chan_diff(got, img_rgb565(128, 128, 128), 10) <= 1 &&
              chan_diff(got, img_rgb565(128, 128, 128), 5) <= 1 &&
              chan_diff(got, img_rgb565(128, 128, 128), 0) <= 1,
              "gray16 center %04x", got);
    }

    /* limits and unsupported variants */
    rc = decode_view(tp("huge.png"), 0, 0, 0, 0, &info, &view);
    CHECK(rc == IMG_ERR_TOO_LARGE, "huge.png rc=%d want TOO_LARGE", rc);
    rc = decode_view(tp("quad_prog.jpg"), 0, 0, 0, 0, &info, &view);
    CHECK(rc == IMG_ERR_UNSUPPORTED, "quad_prog.jpg rc=%d want UNSUPPORTED", rc);
    /* Grayscale JPEGs decode via the picojpeg path. */
    rc = decode_view(tp("gray.jpg"), 0, 0, 0, 0, &info, &view);
    CHECK(rc == IMG_OK, "gray.jpg rc=%d want OK", rc);

    /* zoom caps */
    CHECK(img_view_max_zoom(320, 240, 0) == 1, "maxzoom fit 320x240");
    CHECK(img_view_max_zoom(4000, 3000, 0) >= 4, "maxzoom fit 4000x3000");
    CHECK(img_view_max_zoom(100, 80, 0) == 0, "maxzoom small fit");

    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

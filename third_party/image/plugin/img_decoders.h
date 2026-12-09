/* SPDX-License-Identifier: GPL-2.0-or-later */
/* image plugin: format decoders. Each decoder streams pixels to an
 * ImgSink in RGB565 segments and only needs sequential reader access
 * (plus seeks for BMP row order). Probe functions read just the
 * header (for dimension/limit checks) and restore the reader to 0. */
#ifndef IMG_DECODERS_H
#define IMG_DECODERS_H

#include "img_reader.h"
#include "img_view.h"

typedef struct {
    int w, h;
} ImgInfo;

/* Magic dispatch: PNG / GIF / BMP / JPEG by header bytes. */
int img_probe(ImgReader *r, ImgInfo *info);
/* Full decode with reader positioned anywhere (it seeks to 0). */
int img_decode(ImgReader *r, ImgSink sink, void *ctx, ImgInfo *out);

int img_bmp_probe(ImgReader *r, ImgInfo *info);
int img_bmp_decode(ImgReader *r, ImgSink sink, void *ctx, ImgInfo *out);
int img_gif_probe(ImgReader *r, ImgInfo *info);
int img_gif_decode(ImgReader *r, ImgSink sink, void *ctx, ImgInfo *out);
int img_png_probe(ImgReader *r, ImgInfo *info);
int img_png_decode(ImgReader *r, ImgSink sink, void *ctx, ImgInfo *out);
int img_jpg_probe(ImgReader *r, ImgInfo *info);
int img_jpg_decode(ImgReader *r, ImgSink sink, void *ctx, ImgInfo *out);

#endif

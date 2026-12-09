/* SPDX-License-Identifier: GPL-2.0-or-later */
/* image plugin: format dispatch by magic bytes. Modified in this
 * repository; see Git history for details. */
#include <string.h>
#include "img_decoders.h"

static int magic_is(const uint8_t *m, const void *ref, int n)
{
    return memcmp(m, ref, (size_t)n) == 0;
}

int img_probe(ImgReader *r, ImgInfo *info)
{
    uint8_t m[4];
    int rc;
    if (img_seek(r, 0) != 0) return IMG_ERR_IO;
    if (img_read_exact(r, m, 4) != 0) return IMG_ERR_FORMAT;
    if (img_seek(r, 0) != 0) return IMG_ERR_IO;
    if (m[0] == 0x89 && m[1] == 'P' && m[2] == 'N' && m[3] == 'G')
        rc = img_png_probe(r, info);
    else if (magic_is(m, "GIF8", 4))
        rc = img_gif_probe(r, info);
    else if (m[0] == 'B' && m[1] == 'M')
        rc = img_bmp_probe(r, info);
    else if (m[0] == 0xFF && m[1] == 0xD8)
        rc = img_jpg_probe(r, info);
    else
        rc = IMG_ERR_FORMAT;
    img_seek(r, 0);
    return rc;
}

int img_decode(ImgReader *r, ImgSink sink, void *ctx, ImgInfo *out)
{
    ImgInfo info;
    int rc = img_probe(r, &info);
    if (rc != IMG_OK) return rc;
    if (img_seek(r, 0) != 0) return IMG_ERR_IO;
    /* Dispatch again on the same magic (probe left the reader at 0). */
    {
        uint8_t m[4];
        if (img_read_exact(r, m, 4) != 0) return IMG_ERR_FORMAT;
        if (img_seek(r, 0) != 0) return IMG_ERR_IO;
        if (m[0] == 0x89 && m[1] == 'P' && m[2] == 'N' && m[3] == 'G')
            rc = img_png_decode(r, sink, ctx, out);
        else if (magic_is(m, "GIF8", 4))
            rc = img_gif_decode(r, sink, ctx, out);
        else if (m[0] == 'B' && m[1] == 'M')
            rc = img_bmp_decode(r, sink, ctx, out);
        else if (m[0] == 0xFF && m[1] == 0xD8)
            rc = img_jpg_decode(r, sink, ctx, out);
        else
            rc = IMG_ERR_FORMAT;
    }
    return rc;
}

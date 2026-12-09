/* SPDX-License-Identifier: GPL-2.0-or-later */
/* image plugin: sequential image-file reader over the DSSMM appended
 * ROM window (memory) or a FatFs SD file. Modified in this repository;
 * see Git history for details. */
#include <string.h>
#include "img_reader.h"

#ifndef IMG_HOST_TEST
#include "ff.h"
#endif

/* 110 KiB: sized for the PNG decoder's window(32K)+cur(32K)+prev(32K)
 * +rowpx(8K); BMP/GIF/JPEG carve smaller slices from offset 0. */
uint8_t img_scratch[110 * 1024] __attribute__((section(".sbss"), aligned(4)));

void img_reader_init_mem(ImgReader *r, const uint8_t *mem, uint32_t size)
{
    memset(r, 0, sizeof(*r));
    r->mem = mem;
    r->size = size;
}

#ifndef IMG_HOST_TEST
void img_reader_init_fil(ImgReader *r, void *fil, uint32_t size)
{
    memset(r, 0, sizeof(*r));
    r->fil = fil;
    r->size = size;
}
#endif

uint32_t img_tell(const ImgReader *r)
{
    return r->pos;
}

int img_seek(ImgReader *r, uint32_t pos)
{
    if (pos > r->size) return -1;
    r->pos = pos;
    r->cache_len = 0;
    r->cache_pos = pos;
#ifndef IMG_HOST_TEST
    if (!r->mem && r->fil) {
        if (f_lseek((FIL *)r->fil, (FSIZE_t)pos) != FR_OK) return -1;
    }
#endif
    return 0;
}

int img_read(ImgReader *r, uint8_t *buf, uint32_t len)
{
    uint32_t avail, done = 0;
    (void)done; /* used only by the SD branch below */
    if (r->pos >= r->size) return 0;
    avail = r->size - r->pos;
    if (len > avail) len = avail;
    if (r->mem) {
        memcpy(buf, r->mem + r->pos, len);
        r->pos += len;
        return (int)len;
    }
#ifndef IMG_HOST_TEST
    while (done < len) {
        uint32_t off, take;
        if (r->pos < r->cache_pos || r->pos >= r->cache_pos + r->cache_len) {
            UINT got = 0;
            if (f_lseek((FIL *)r->fil, (FSIZE_t)r->pos) != FR_OK) return -1;
            if (f_read((FIL *)r->fil, r->cache, sizeof(r->cache), &got) != FR_OK)
                return -1;
            r->cache_pos = r->pos;
            r->cache_len = got;
            if (!got) break;
        }
        off = r->pos - r->cache_pos;
        take = r->cache_len - off;
        if (take > len - done) take = len - done;
        memcpy(buf + done, r->cache + off, take);
        r->pos += take;
        done += take;
    }
    return (int)done;
#else
    (void)buf;
    return -1;
#endif
}

int img_read_exact(ImgReader *r, uint8_t *buf, uint32_t len)
{
    uint32_t done = 0;
    while (done < len) {
        int n = img_read(r, buf + done, len - done);
        if (n <= 0) return -1;
        done += (uint32_t)n;
    }
    return 0;
}

int img_getc(ImgReader *r)
{
    uint8_t b;
    if (img_read(r, &b, 1) != 1) return -1;
    return b;
}

int img_skip(ImgReader *r, uint32_t len)
{
    if (len > r->size - (r->pos <= r->size ? r->pos : r->size)) return -1;
    return img_seek(r, r->pos + len);
}

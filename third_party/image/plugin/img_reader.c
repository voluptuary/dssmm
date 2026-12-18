/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Original project: Image viewer in voluptuary/pogo.gba; GPL-2.0-or-later. DSSMM modification: read appended PogoShell ROM-window data and selected SD files through the common reader. Date: 2026-12-18. */
/* image plugin: sequential image-file reader over the DSSMM appended
 * ROM window (memory) or a FatFs SD file. Modified in this repository;
 * see Git history for details. Date: 2026-12-18. */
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
    /* Seeking within the cached window is free: the FatFs file pointer
     * stays at cache_end (invariant maintained by img_read), and reads
     * hit the cache until pos reaches cache_end. This makes the
     * per-sample seeks of the BMP downscale fast path cheap. */
    if (r->cache_len && pos >= r->cache_pos &&
        pos < r->cache_pos + r->cache_len) {
        r->pos = pos;
        return 0;
    }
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
        /* File pointer invariant: after a cache fill or a bypass read
         * it sits at cache_pos+cache_len (img_seek also leaves it at
         * the seek target with cache_len==0), so a sequential refill
         * needs no f_lseek. Decoders read overwhelmingly sequentially;
         * reseeking per KiB was pure overhead. */
        uint32_t cache_end = r->cache_pos + r->cache_len;
        if (r->pos >= r->cache_pos && r->pos < cache_end) {
            off = r->pos - r->cache_pos;
            take = cache_end - r->pos;
            if (take > len - done) take = len - done;
            memcpy(buf + done, r->cache + off, take);
            r->pos += take;
            done += take;
            continue;
        }
        if (len - done >= sizeof(r->cache)) {
            /* Large read on a cache miss: straight into the caller's
             * buffer, no cache memcpy round-trip. */
            UINT got = 0;
            if (r->pos != cache_end &&
                f_lseek((FIL *)r->fil, (FSIZE_t)r->pos) != FR_OK) return -1;
            if (f_read((FIL *)r->fil, buf + done, len - done, &got) != FR_OK)
                return -1;
            r->pos += got;
            done += got;
            r->cache_pos = r->pos;
            r->cache_len = 0;
            if (!got) break;
            continue;
        }
        {
            UINT got = 0;
            if (r->pos != cache_end &&
                f_lseek((FIL *)r->fil, (FSIZE_t)r->pos) != FR_OK) return -1;
            if (f_read((FIL *)r->fil, r->cache, sizeof(r->cache), &got) != FR_OK)
                return -1;
            r->cache_pos = r->pos;
            r->cache_len = got;
            if (!got) break;
        }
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

/* SPDX-License-Identifier: GPL-2.0-or-later */
/* image plugin: sequential image-file reader over the DSSMM appended
 * ROM window (memory) or a FatFs SD file. Decoders use only this
 * interface, which also lets the host tests in ../tests drive them
 * from plain memory buffers. */
#ifndef IMG_READER_H
#define IMG_READER_H

#include <stdint.h>

typedef struct {
    const uint8_t *mem;      /* non-NULL: appended-window memory source */
    void *fil;               /* FIL* (SD source; GBA builds only) */
    uint32_t pos;            /* logical position of the next byte delivered */
    uint32_t size;           /* total source size in bytes */
    uint8_t cache[1024];
    uint32_t cache_pos;      /* file offset of cache[0] */
    uint32_t cache_len;
} ImgReader;

/* Shared decoder scratch arena (EWRAM .sbss): only one decoder runs
 * at a time, so the format decoders carve their big buffers out of
 * this one region instead of each owning static buffers. The viewer
 * framebuffer cache in main.c is deliberately separate (it must
 * survive across decodes). */
extern uint8_t img_scratch[];

void img_reader_init_mem(ImgReader *r, const uint8_t *mem, uint32_t size);
#ifndef IMG_HOST_TEST
void img_reader_init_fil(ImgReader *r, void *fil, uint32_t size);
#endif

/* Returns bytes read (short only at EOF), or -1 on error. */
int img_read(ImgReader *r, uint8_t *buf, uint32_t len);
/* Reads exactly len bytes; 0 on success, -1 on EOF/error. */
int img_read_exact(ImgReader *r, uint8_t *buf, uint32_t len);
int img_getc(ImgReader *r); /* -1 at EOF */
/* Absolute seek; 0 on success, -1 if beyond the source size. */
int img_seek(ImgReader *r, uint32_t pos);
uint32_t img_tell(const ImgReader *r);
/* Skip len bytes forward (via seek when possible); 0 on success. */
int img_skip(ImgReader *r, uint32_t len);

static inline uint16_t img_rd16le(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}
static inline uint32_t img_rd32le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline uint32_t img_rd32be(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

#endif

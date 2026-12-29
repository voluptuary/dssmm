/* SPDX-License-Identifier: GPL-2.0-or-later */
/* gbavid: AGV video player plugin for DSSMM (PogoShell) kernels.
 * Frame decode, audio ring/DMA pacing and the menu font are adapted from
 * the upstream argie EZ-FLASH .AGV SD player (gbavideo.github.io
 * @325dbdbd, copies in gbavid/upstream-player/player_sd.c); entry,
 * streaming abstraction, browser and DSSMM exit paths are original
 * code for this repository. Modified in this repository; see Git
 * history for details. AGV format: 40-byte header, u32 frame index
 * (bit31 = keyframe), frames of 600-byte mode map + u16 payload,
 * 8-bit PCM audio region at audio_offset (see upstream-player/). */
#include <stdint.h>
#include <stddef.h>
#include "ff.h"
#include "diskio.h"
#include "cart_io.h"

#ifndef GBAVID_VERSION_STRING
/* Keep in sync with the gbavid-v<version> release tag so the About
 * screen never lags the published build. */
#define GBAVID_VERSION_STRING "1.0.6"
#endif
#ifndef GBAVID_BUILD_NUMBER
#define GBAVID_BUILD_NUMBER 0
#endif


#define REG_DISPCNT   (*(volatile uint16_t *)0x04000000)
#define REG_DISPSTAT  (*(volatile uint16_t *)0x04000004)
#define REG_VCOUNT    (*(volatile uint16_t *)0x04000006)
#define REG_KEYINPUT  (*(volatile uint16_t *)0x04000130)
#define REG_SOUNDCNT_L (*(volatile uint16_t *)0x04000080)
#define REG_SOUNDCNT_H (*(volatile uint16_t *)0x04000082)
#define REG_SOUNDCNT_X (*(volatile uint16_t *)0x04000084)
#define REG_SOUNDBIAS  (*(volatile uint16_t *)0x04000088)
#define REG_FIFO_A     (*(volatile uint32_t *)0x040000A0)
#define REG_DMA1SAD    (*(volatile uint32_t *)0x040000BC)
#define REG_DMA1DAD    (*(volatile uint32_t *)0x040000C0)
#define REG_DMA1CNT    (*(volatile uint32_t *)0x040000C4)
#define REG_TM0CNT_L   (*(volatile uint16_t *)0x04000100)
#define REG_TM0CNT_H   (*(volatile uint16_t *)0x04000102)
#define REG_TM1CNT_L   (*(volatile uint16_t *)0x04000104)
#define REG_TM1CNT_H   (*(volatile uint16_t *)0x04000106)

#define VRAM_FB ((uint16_t *)0x06000000)
#define KEY_A      (1 << 0)
#define KEY_B      (1 << 1)
#define KEY_SELECT (1 << 2)
#define KEY_START  (1 << 3)
#define KEY_RIGHT  (1 << 4)
#define KEY_LEFT   (1 << 5)
#define KEY_UP     (1 << 6)
#define KEY_DOWN   (1 << 7)
#define KEY_R      (1 << 8)
#define KEY_L      (1 << 9)
#define RGB15(r, g, b) ((uint16_t)((r) | ((g) << 5) | ((b) << 10)))
/* PocketNES palette 4 normal and palette 5 highlight (0x7fff/0x7ff7),
 * the exact text colours the verified a26 and PocketNES menus use. */
#define TEXT_NORMAL RGB15(31, 31, 31)
#define TEXT_HILITE RGB15(23, 31, 31)

/* Freestanding memory/string helpers (same pattern as upstream player). */
void *memcpy(void *dst, const void *src, size_t n)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    if ((((uintptr_t)d | (uintptr_t)s) & 3) == 0) {
        while (n >= 4) {
            *(uint32_t *)d = *(const uint32_t *)s;
            d += 4; s += 4; n -= 4;
        }
    } else if ((((uintptr_t)d | (uintptr_t)s) & 1) == 0) {
        while (n >= 2) {
            *(uint16_t *)d = *(const uint16_t *)s;
            d += 2; s += 2; n -= 2;
        }
    }
    while (n--) *d++ = *s++;
    return dst;
}
void *memset(void *dst, int c, size_t n)
{
    uint8_t *d = (uint8_t *)dst;
    uint8_t v = (uint8_t)c;
    while (n--) *d++ = v;
    return dst;
}
int memcmp(const void *s1, const void *s2, size_t n)
{
    const uint8_t *p1 = (const uint8_t *)s1;
    const uint8_t *p2 = (const uint8_t *)s2;
    while (n--) {
        if (*p1 != *p2) return (int)*p1 - (int)*p2;
        p1++; p2++;
    }
    return 0;
}
size_t strlen(const char *s)
{
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

typedef struct {
    uint32_t magic;
    uint32_t total_frames;
    uint32_t vblanks_per_frame;
    uint32_t audio_rate;
    uint32_t audio_per_vblank;
    uint32_t audio_offset;
    uint32_t keyframe_interval;
    uint32_t seek_15s_frames;
    uint32_t seek_30s_frames;
    uint32_t timer0_reload;
} AgvHeader;

/* ---------------- streams (appended window or SD file) ---------------- */
typedef struct {
    int is_sd;
    const uint8_t *base;      /* appended mode: ROM-window pointer */
    uint32_t base_size;
    FIL fil;                  /* SD mode */
    uint64_t file_size;
} Stream;

static int stream_read(Stream *s, uint64_t off, void *dst, uint32_t len)
{
    if (!s->is_sd) {
        if (off > s->base_size || len > s->base_size - (uint32_t)off) return -1;
        memcpy(dst, s->base + (size_t)off, len);
        return 0;
    }
    if (f_lseek(&s->fil, (FSIZE_t)off) != FR_OK) return -1;
    UINT br = 0;
    if (f_read(&s->fil, dst, len, &br) != FR_OK || br != len) return -1;
    return 0;
}

/* ---------------- small helpers / drawing ---------------- */
static void wait_vblank(void)
{
    while (REG_VCOUNT >= 160) {}
    while (REG_VCOUNT < 160) {}
}
static uint16_t keys_now(void) { return (uint16_t)(~REG_KEYINPUT & 0x03FF); }

static void fill_rect(int x, int y, int w, int h, uint16_t color)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > 240) w = 240 - x;
    if (y + h > 160) h = 160 - y;
    if (w <= 0 || h <= 0) return;
    for (int ry = y; ry < y + h; ry++) {
        uint16_t *row = &VRAM_FB[ry * 240 + x];
        for (int rx = 0; rx < w; rx++) row[rx] = color;
    }
}

/* PocketNES 8x8 font (this repo's pocketnes/src/font2.lz77
 * decompressed; REDUCED_FONT tile mapping), kept as 4bpp
 * nibbles so glyphs render with their original gradient
 * shading per pixel instead of flat 1bpp. */
static const uint8_t font8x8n[86][32] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x60,0x01,0x00,0x00,0x80,0x01,0x00,0x00,0x80,0x01,0x00,0x77,0x77,0x77,0x14,0x11,0x61,0x11,0x11,0x00,0x50,0x01,0x00,0x00,0x50,0x01,0x00,0x00,0x10,0x01,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x60,0x26,0x00,0x00,0x70,0x27,0x00,0x00,0x10,0x15,0x00,0x00,0x50,0x13,0x00,0x00,0x10,0x01,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x77,0x77,0x77,0x14,0x11,0x11,0x11,0x11,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x50,0x15,0x00,0x00,0x40,0x14,0x00,0x00,0x10,0x11,0x00},
    {0x00,0x00,0x00,0x88,0x00,0x00,0x80,0x38,0x00,0x00,0x88,0x23,0x00,0x70,0x37,0x01,0x00,0x66,0x13,0x00,0x50,0x35,0x01,0x00,0x55,0x13,0x00,0x00,0x10,0x01,0x00,0x00},
    {0x00,0x88,0x18,0x00,0x80,0x11,0x88,0x01,0x88,0x01,0x81,0x18,0x77,0x01,0x70,0x17,0x66,0x01,0x60,0x16,0x51,0x15,0x50,0x14,0x10,0x55,0x35,0x01,0x00,0x11,0x11,0x00},
    {0x00,0x60,0x18,0x00,0x00,0x86,0x18,0x00,0x00,0x80,0x18,0x00,0x00,0x70,0x17,0x00,0x00,0x60,0x16,0x00,0x00,0x50,0x15,0x00,0x00,0x50,0x15,0x00,0x00,0x10,0x11,0x00},
    {0x80,0x88,0x68,0x00,0x48,0x11,0x84,0x16,0x11,0x00,0x80,0x16,0x00,0x40,0x47,0x12,0x40,0x46,0x12,0x01,0x54,0x13,0x01,0x00,0x55,0x55,0x55,0x15,0x11,0x11,0x11,0x11},
    {0x80,0x88,0x88,0x16,0x10,0x21,0x68,0x01,0x00,0x80,0x18,0x00,0x00,0x77,0x77,0x01,0x00,0x10,0x62,0x12,0x35,0x00,0x53,0x14,0x51,0x55,0x45,0x12,0x10,0x11,0x11,0x01},
    {0x00,0x00,0x88,0x01,0x00,0x80,0x88,0x01,0x00,0x48,0x88,0x01,0x70,0x13,0x77,0x01,0x36,0x01,0x66,0x01,0x55,0x55,0x55,0x15,0x11,0x11,0x55,0x11,0x00,0x00,0x11,0x01},
    {0x86,0x88,0x88,0x01,0x86,0x11,0x11,0x01,0x88,0x88,0x68,0x00,0x47,0x12,0x73,0x14,0x11,0x01,0x60,0x16,0x35,0x00,0x50,0x14,0x51,0x55,0x45,0x12,0x10,0x11,0x11,0x01},
    {0x00,0x86,0x88,0x01,0x80,0x48,0x11,0x00,0x86,0x88,0x68,0x00,0x77,0x13,0x72,0x14,0x46,0x01,0x40,0x16,0x54,0x03,0x50,0x14,0x41,0x55,0x45,0x11,0x10,0x11,0x11,0x01},
    {0x88,0x88,0x88,0x18,0x11,0x11,0x82,0x18,0x00,0x00,0x88,0x14,0x00,0x40,0x37,0x01,0x00,0x60,0x26,0x00,0x00,0x50,0x15,0x00,0x00,0x50,0x15,0x00,0x00,0x10,0x11,0x00},
    {0x60,0x88,0x68,0x00,0x86,0x14,0x82,0x06,0x86,0x02,0x80,0x16,0x40,0x77,0x47,0x11,0x66,0x12,0x61,0x06,0x55,0x03,0x50,0x15,0x51,0x55,0x55,0x11,0x10,0x11,0x11,0x01},
    {0x60,0x88,0x68,0x00,0x86,0x14,0x82,0x06,0x68,0x01,0x60,0x18,0x74,0x13,0x70,0x17,0x40,0x66,0x66,0x14,0x00,0x31,0x55,0x13,0x50,0x55,0x24,0x01,0x10,0x11,0x11,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x80,0x18,0x00,0x00,0x60,0x16,0x00,0x00,0x10,0x11,0x00,0x00,0x60,0x16,0x00,0x00,0x40,0x14,0x00,0x00,0x10,0x11,0x00,0x00,0x00,0x00,0x00},
    {0x80,0x18,0x88,0x01,0x80,0x18,0x88,0x01,0x60,0x16,0x66,0x01,0x00,0x11,0x11,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x88,0x02,0x00,0x80,0x48,0x01,0x00,0x88,0x14,0x00,0x70,0x37,0x01,0x00,0x10,0x66,0x02,0x00,0x00,0x51,0x25,0x00,0x00,0x10,0x55,0x02,0x00,0x00,0x11,0x01},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x88,0x88,0x88,0x16,0x11,0x11,0x11,0x11,0x66,0x66,0x66,0x14,0x11,0x11,0x11,0x11,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x80,0x28,0x00,0x00,0x10,0x88,0x02,0x00,0x00,0x81,0x28,0x00,0x00,0x10,0x77,0x02,0x00,0x60,0x36,0x01,0x00,0x55,0x13,0x00,0x50,0x35,0x01,0x00,0x20,0x11,0x00,0x00},
    {0x00,0x88,0x88,0x00,0x80,0x48,0x81,0x08,0x80,0x18,0x80,0x18,0x00,0x11,0x77,0x13,0x00,0x60,0x36,0x01,0x00,0x00,0x11,0x00,0x00,0x50,0x25,0x00,0x00,0x00,0x11,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x80,0x01,0x80,0x88,0x88,0x18,0x10,0x17,0x71,0x11,0x00,0x16,0x60,0x01,0x50,0x55,0x55,0x15,0x10,0x15,0x51,0x11,0x00,0x11,0x10,0x01},
    {0x40,0x88,0x48,0x01,0x80,0x46,0x86,0x01,0x80,0x14,0x84,0x02,0x74,0x02,0x72,0x14,0x64,0x66,0x66,0x14,0x55,0x11,0x51,0x15,0x45,0x01,0x40,0x15,0x11,0x01,0x10,0x11},
    {0x88,0x88,0x68,0x00,0x88,0x11,0x84,0x16,0x88,0x01,0x80,0x18,0x77,0x77,0x77,0x12,0x66,0x11,0x61,0x16,0x55,0x01,0x52,0x14,0x55,0x55,0x45,0x12,0x11,0x11,0x11,0x01},
    {0x40,0x88,0x88,0x02,0x84,0x28,0x41,0x28,0x88,0x12,0x00,0x10,0x77,0x01,0x00,0x00,0x66,0x02,0x00,0x00,0x53,0x15,0x30,0x25,0x31,0x55,0x55,0x13,0x10,0x11,0x11,0x01},
    {0x88,0x88,0x46,0x00,0x88,0x21,0x88,0x04,0x88,0x01,0x81,0x18,0x77,0x01,0x70,0x17,0x66,0x01,0x60,0x16,0x55,0x21,0x55,0x13,0x55,0x55,0x34,0x01,0x11,0x11,0x11,0x00},
    {0x88,0x88,0x88,0x18,0x88,0x11,0x11,0x11,0x88,0x01,0x00,0x00,0x77,0x77,0x47,0x01,0x66,0x11,0x11,0x01,0x55,0x01,0x00,0x00,0x55,0x55,0x55,0x05,0x11,0x11,0x11,0x11},
    {0x88,0x88,0x88,0x18,0x88,0x11,0x11,0x11,0x88,0x01,0x00,0x00,0x77,0x77,0x47,0x01,0x66,0x11,0x11,0x01,0x55,0x01,0x00,0x00,0x55,0x01,0x00,0x00,0x11,0x01,0x00,0x00},
    {0x40,0x88,0x88,0x02,0x84,0x28,0x41,0x28,0x88,0x12,0x00,0x10,0x77,0x01,0x77,0x17,0x66,0x02,0x61,0x16,0x53,0x15,0x50,0x15,0x31,0x55,0x55,0x13,0x10,0x11,0x11,0x01},
    {0x88,0x01,0x80,0x18,0x88,0x01,0x80,0x18,0x88,0x01,0x80,0x18,0x77,0x77,0x77,0x17,0x66,0x11,0x61,0x16,0x55,0x01,0x50,0x15,0x55,0x01,0x40,0x14,0x11,0x01,0x10,0x11},
    {0x00,0x80,0x18,0x00,0x00,0x80,0x18,0x00,0x00,0x80,0x18,0x00,0x00,0x70,0x17,0x00,0x00,0x60,0x16,0x00,0x00,0x50,0x15,0x00,0x00,0x40,0x14,0x00,0x00,0x10,0x11,0x00},
    {0x00,0x00,0x88,0x18,0x00,0x00,0x84,0x18,0x00,0x00,0x80,0x18,0x00,0x00,0x70,0x17,0x66,0x01,0x60,0x16,0x55,0x04,0x54,0x14,0x51,0x55,0x45,0x11,0x10,0x11,0x11,0x01},
    {0x88,0x01,0x80,0x04,0x88,0x01,0x68,0x01,0x88,0x81,0x16,0x00,0x77,0x47,0x01,0x00,0x66,0x61,0x24,0x00,0x55,0x11,0x45,0x02,0x44,0x01,0x51,0x24,0x11,0x01,0x10,0x11},
    {0x88,0x01,0x00,0x00,0x88,0x01,0x00,0x00,0x88,0x01,0x00,0x00,0x77,0x01,0x00,0x00,0x66,0x01,0x00,0x00,0x55,0x01,0x00,0x00,0x55,0x55,0x55,0x14,0x11,0x11,0x11,0x11},
    {0x48,0x01,0x40,0x18,0x88,0x14,0x84,0x18,0x88,0x68,0x88,0x18,0x77,0x74,0x74,0x17,0x46,0x62,0x42,0x16,0x45,0x11,0x41,0x15,0x45,0x01,0x40,0x14,0x11,0x01,0x10,0x11},
    {0x88,0x00,0x80,0x18,0x88,0x08,0x80,0x18,0x88,0x86,0x80,0x18,0x77,0x42,0x77,0x17,0x66,0x11,0x64,0x16,0x55,0x01,0x51,0x15,0x55,0x01,0x40,0x14,0x11,0x01,0x00,0x11},
    {0x62,0x88,0x68,0x02,0x86,0x12,0x82,0x16,0x88,0x01,0x81,0x18,0x77,0x01,0x70,0x17,0x66,0x01,0x60,0x16,0x54,0x12,0x52,0x14,0x42,0x55,0x45,0x12,0x10,0x11,0x11,0x01},
    {0x88,0x88,0x88,0x04,0x88,0x11,0x81,0x18,0x88,0x01,0x80,0x18,0x77,0x77,0x77,0x13,0x66,0x11,0x11,0x01,0x55,0x01,0x00,0x00,0x55,0x01,0x00,0x00,0x11,0x01,0x00,0x00},
    {0x62,0x88,0x68,0x02,0x86,0x12,0x82,0x16,0x88,0x01,0x81,0x18,0x77,0x01,0x70,0x17,0x66,0x51,0x62,0x14,0x54,0x12,0x55,0x12,0x42,0x55,0x24,0x15,0x10,0x11,0x11,0x01},
    {0x88,0x88,0x88,0x04,0x88,0x11,0x81,0x18,0x88,0x01,0x80,0x18,0x77,0x77,0x77,0x13,0x66,0x11,0x64,0x01,0x55,0x01,0x51,0x14,0x55,0x01,0x50,0x14,0x11,0x01,0x10,0x11},
    {0x84,0x88,0x88,0x00,0x88,0x12,0x41,0x18,0x88,0x01,0x00,0x11,0x73,0x77,0x77,0x03,0x10,0x11,0x62,0x16,0x45,0x03,0x50,0x15,0x51,0x55,0x55,0x13,0x10,0x11,0x11,0x01},
    {0x88,0x88,0x88,0x68,0x11,0x81,0x18,0x11,0x00,0x80,0x18,0x00,0x00,0x70,0x17,0x00,0x00,0x60,0x16,0x00,0x00,0x50,0x15,0x00,0x00,0x50,0x15,0x00,0x00,0x10,0x11,0x00},
    {0x88,0x01,0x60,0x16,0x88,0x01,0x80,0x18,0x88,0x01,0x80,0x18,0x77,0x01,0x70,0x17,0x66,0x01,0x60,0x16,0x54,0x13,0x53,0x14,0x41,0x55,0x45,0x12,0x10,0x11,0x11,0x01},
    {0x48,0x01,0x60,0x18,0x68,0x01,0x80,0x18,0x86,0x01,0x80,0x14,0x71,0x14,0x77,0x01,0x40,0x16,0x36,0x01,0x10,0x55,0x15,0x00,0x00,0x54,0x13,0x00,0x00,0x11,0x01,0x00},
    {0x68,0x01,0x60,0x18,0x68,0x01,0x60,0x18,0x68,0x81,0x60,0x18,0x47,0x47,0x47,0x17,0x66,0x26,0x64,0x16,0x55,0x12,0x41,0x15,0x25,0x01,0x10,0x14,0x11,0x00,0x00,0x11},
    {0x68,0x00,0x00,0x68,0x81,0x06,0x80,0x16,0x10,0x68,0x68,0x01,0x00,0x71,0x14,0x00,0x00,0x46,0x46,0x00,0x50,0x14,0x51,0x04,0x45,0x01,0x10,0x45,0x12,0x00,0x00,0x11},
    {0x86,0x00,0x00,0x80,0x61,0x08,0x00,0x48,0x10,0x86,0x84,0x14,0x00,0x71,0x37,0x01,0x00,0x60,0x16,0x00,0x00,0x50,0x15,0x00,0x00,0x50,0x15,0x00,0x00,0x10,0x11,0x00},
    {0x88,0x88,0x88,0x16,0x11,0x11,0x68,0x11,0x00,0x80,0x16,0x01,0x00,0x47,0x11,0x00,0x60,0x14,0x01,0x00,0x45,0x11,0x00,0x00,0x55,0x55,0x55,0x15,0x11,0x11,0x11,0x11},
    {0x00,0x88,0x68,0x01,0x00,0x68,0x11,0x01,0x00,0x68,0x01,0x00,0x00,0x47,0x01,0x00,0x00,0x46,0x01,0x00,0x00,0x45,0x01,0x00,0x00,0x55,0x45,0x01,0x00,0x11,0x11,0x01},
    {0x00,0x80,0x01,0x00,0x80,0x88,0x88,0x00,0x48,0x81,0x41,0x18,0x70,0x74,0x12,0x11,0x00,0x62,0x64,0x00,0x35,0x51,0x31,0x15,0x51,0x55,0x55,0x12,0x10,0x51,0x11,0x01},
    {0x00,0x88,0x68,0x01,0x00,0x11,0x68,0x01,0x00,0x00,0x68,0x01,0x00,0x00,0x47,0x01,0x00,0x00,0x46,0x01,0x00,0x00,0x45,0x01,0x00,0x55,0x45,0x01,0x00,0x11,0x11,0x01},
    {0x00,0x48,0x00,0x00,0x80,0x80,0x14,0x00,0x20,0x48,0x11,0x00,0x70,0x73,0x01,0x27,0x36,0x01,0x46,0x13,0x15,0x00,0x54,0x01,0x51,0x45,0x13,0x25,0x10,0x11,0x01,0x11},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x55,0x55,0x55,0x14,0x11,0x11,0x11,0x11},
    {0x00,0x80,0x48,0x01,0x00,0x00,0x48,0x01,0x00,0x80,0x14,0x00,0x00,0x10,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x88,0x68,0x00,0x00,0x10,0x81,0x04,0x00,0x77,0x77,0x14,0x60,0x14,0x61,0x14,0x00,0x55,0x55,0x15,0x00,0x10,0x11,0x11},
    {0x80,0x08,0x00,0x00,0x80,0x18,0x00,0x00,0x80,0x88,0x88,0x00,0x70,0x17,0x41,0x07,0x60,0x16,0x00,0x16,0x50,0x15,0x30,0x15,0x50,0x55,0x55,0x13,0x00,0x11,0x11,0x01},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x86,0x88,0x02,0x40,0x28,0x31,0x18,0x70,0x17,0x00,0x11,0x40,0x26,0x00,0x16,0x10,0x54,0x55,0x13,0x00,0x11,0x11,0x01},
    {0x00,0x00,0x80,0x18,0x00,0x00,0x80,0x18,0x00,0x88,0x88,0x18,0x70,0x14,0x71,0x17,0x60,0x01,0x60,0x16,0x50,0x03,0x50,0x15,0x20,0x55,0x55,0x15,0x00,0x11,0x11,0x11},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x87,0x78,0x00,0x40,0x18,0x11,0x14,0x70,0x77,0x77,0x17,0x40,0x16,0x11,0x11,0x20,0x54,0x55,0x01,0x00,0x11,0x11,0x01},
    {0x00,0x20,0x86,0x16,0x00,0x60,0x18,0x11,0x80,0x88,0x88,0x16,0x10,0x71,0x17,0x11,0x00,0x60,0x16,0x00,0x00,0x50,0x15,0x00,0x00,0x50,0x15,0x00,0x00,0x10,0x11,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x88,0x68,0x01,0x80,0x13,0x81,0x14,0x70,0x03,0x70,0x17,0x10,0x66,0x66,0x16,0x00,0x11,0x51,0x14,0x00,0x55,0x45,0x13},
    {0x80,0x18,0x00,0x00,0x80,0x18,0x00,0x00,0x80,0x88,0x88,0x00,0x70,0x17,0x41,0x17,0x60,0x16,0x00,0x16,0x50,0x15,0x00,0x15,0x50,0x15,0x00,0x15,0x10,0x11,0x00,0x11},
    {0x00,0x80,0x18,0x00,0x00,0x20,0x12,0x00,0x00,0x70,0x17,0x00,0x00,0x70,0x17,0x00,0x00,0x60,0x16,0x00,0x00,0x50,0x15,0x00,0x00,0x50,0x15,0x00,0x00,0x10,0x11,0x00},
    {0x00,0x80,0x18,0x00,0x00,0x20,0x12,0x00,0x00,0x70,0x17,0x00,0x00,0x70,0x17,0x00,0x00,0x60,0x16,0x00,0x00,0x50,0x15,0x00,0x00,0x50,0x14,0x00,0x40,0x55,0x12,0x00},
    {0x80,0x18,0x00,0x00,0x80,0x18,0x00,0x00,0x80,0x18,0x80,0x16,0x70,0x17,0x47,0x11,0x60,0x66,0x14,0x01,0x50,0x15,0x45,0x00,0x50,0x15,0x51,0x04,0x10,0x11,0x10,0x11},
    {0x00,0x88,0x16,0x00,0x00,0x80,0x18,0x00,0x00,0x80,0x18,0x00,0x00,0x70,0x17,0x00,0x00,0x60,0x16,0x00,0x00,0x50,0x15,0x00,0x00,0x50,0x15,0x00,0x00,0x10,0x11,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x84,0x82,0x02,0x80,0x48,0x48,0x18,0x70,0x14,0x17,0x17,0x60,0x14,0x16,0x16,0x50,0x14,0x15,0x15,0x10,0x11,0x11,0x11},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x86,0x88,0x00,0x80,0x18,0x41,0x18,0x70,0x14,0x10,0x17,0x60,0x14,0x00,0x16,0x50,0x14,0x00,0x15,0x10,0x11,0x00,0x11},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x86,0x88,0x00,0x40,0x38,0x31,0x17,0x70,0x17,0x00,0x17,0x40,0x36,0x00,0x16,0x10,0x54,0x55,0x13,0x00,0x11,0x11,0x01},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x88,0x88,0x04,0x80,0x18,0x31,0x18,0x70,0x17,0x30,0x17,0x60,0x66,0x66,0x13,0x50,0x15,0x11,0x01,0x50,0x15,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x40,0x88,0x88,0x18,0x80,0x13,0x81,0x18,0x70,0x03,0x70,0x17,0x30,0x66,0x66,0x16,0x00,0x11,0x51,0x15,0x00,0x00,0x50,0x15},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x68,0x84,0x18,0x00,0x88,0x38,0x11,0x00,0x47,0x11,0x00,0x00,0x46,0x01,0x00,0x00,0x45,0x01,0x00,0x00,0x11,0x01,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x86,0x88,0x01,0x40,0x18,0x11,0x01,0x00,0x74,0x77,0x03,0x00,0x10,0x61,0x16,0x50,0x55,0x55,0x13,0x10,0x11,0x11,0x01},
    {0x00,0x00,0x00,0x00,0x00,0x80,0x18,0x00,0x80,0x88,0x88,0x18,0x10,0x71,0x17,0x11,0x00,0x60,0x16,0x00,0x00,0x40,0x15,0x00,0x00,0x20,0x54,0x05,0x00,0x00,0x11,0x11},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x01,0x80,0x18,0x80,0x01,0x80,0x18,0x70,0x01,0x70,0x17,0x60,0x04,0x60,0x14,0x10,0x55,0x45,0x13,0x00,0x11,0x11,0x11},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x01,0x80,0x18,0x60,0x04,0x80,0x14,0x30,0x16,0x77,0x13,0x00,0x25,0x46,0x11,0x00,0x53,0x35,0x01,0x00,0x10,0x11,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x15,0x00,0x18,0x80,0x16,0x18,0x18,0x60,0x17,0x17,0x17,0x30,0x36,0x36,0x16,0x10,0x53,0x53,0x11,0x00,0x11,0x11,0x01},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x04,0x80,0x14,0x10,0x38,0x48,0x11,0x00,0x71,0x14,0x01,0x00,0x46,0x36,0x00,0x50,0x13,0x51,0x03,0x10,0x11,0x10,0x11},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x01,0x80,0x18,0x80,0x01,0x80,0x18,0x70,0x04,0x70,0x16,0x10,0x66,0x66,0x14,0x00,0x11,0x54,0x13,0x50,0x55,0x34,0x11},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x88,0x88,0x16,0x10,0x11,0x48,0x11,0x00,0x70,0x14,0x01,0x00,0x46,0x11,0x00,0x50,0x55,0x55,0x15,0x10,0x11,0x11,0x11},
    {0x00,0x80,0x48,0x01,0x00,0x78,0x14,0x00,0x00,0x68,0x01,0x00,0x00,0x47,0x01,0x00,0x00,0x46,0x01,0x00,0x00,0x45,0x02,0x00,0x00,0x51,0x35,0x01,0x00,0x10,0x11,0x01},
    {0x00,0x80,0x18,0x00,0x00,0x80,0x16,0x00,0x00,0x80,0x16,0x00,0x00,0x70,0x13,0x00,0x00,0x10,0x11,0x00,0x00,0x50,0x15,0x00,0x00,0x40,0x14,0x00,0x00,0x10,0x11,0x00},
    {0x00,0x88,0x04,0x00,0x00,0x81,0x17,0x00,0x00,0x80,0x17,0x00,0x00,0x70,0x16,0x00,0x00,0x60,0x14,0x00,0x00,0x50,0x14,0x00,0x00,0x45,0x12,0x00,0x00,0x11,0x01,0x00},
    {0x00,0x00,0x00,0x00,0x80,0x18,0x00,0x28,0x60,0x16,0x80,0x14,0x10,0x11,0x37,0x01,0x00,0x60,0x13,0x00,0x00,0x35,0x51,0x15,0x50,0x13,0x40,0x14,0x20,0x01,0x10,0x11},
    {0x00,0x80,0x01,0x00,0x80,0x81,0x81,0x02,0x10,0x68,0x28,0x01,0x00,0x71,0x12,0x00,0x00,0x46,0x26,0x00,0x50,0x52,0x51,0x02,0x10,0x51,0x11,0x01,0x00,0x10,0x01,0x00}
};

/* Luminance ramp of PocketNES palette 4 (pocketnes/src/fontpal.bin,
 * identical to 2600gba/font/goomba-fontpal.bin), the palette the verified
 * a26 and PocketNES menus use: 1 is the black anti-alias edge and
 * 2..8 step up to white. Scaling by 15 (the nibble type's range) rather
 * than 8 made every glyph render at ~half brightness, which read as a
 * dark grey-green against the menu background. */
static uint16_t shade15(uint16_t c, unsigned n)
{
    static const uint8_t ramp[16] = {
        0, 0, 15, 18, 22, 25, 28, 30, 31, 31, 31, 31, 31, 31, 31, 31
    };
    unsigned k = ramp[n & 15];
    return RGB15(((c & 31) * k) / 31, (((c >> 5) & 31) * k) / 31,
                 (((c >> 10) & 31) * k) / 31);
}

/* Full Goomba/PocketNES font tile lookup (standardized):
 * distinct lowercase glyphs, same mapping as a26's
 * goomba_lookup. Tiles are the decompressed font2 set. */
static int font_tile_of(unsigned char c)
{
    if (c < 32) return 0;
    if (c < 43) {
        static const char map[] = {'*','|',';','@','\\','~','^','`','{','}','\x7f'};
        c = (unsigned char)map[c - 32];
    }
    {
        int t = (int)c - 42;
        if (t > 85 || t < 0) t = 0;
        return t;
    }
}

static void draw_char(int x, int y, char c, uint16_t fg, int scale)
{
    const uint8_t *glyph = font8x8n[font_tile_of((unsigned char)c)];
    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 8; col++) {
            unsigned nib = (glyph[row * 4 + (col >> 1)] >> (4 * (col & 1))) & 0xFu;
            if (nib)
                fill_rect(x + col * scale, y + row * scale, scale, scale, shade15(fg, nib));
        }
    }
}
static void draw_str(int x, int y, const char *s, uint16_t fg, int scale)
{
    while (*s) {
        draw_char(x, y, *s++, fg, scale);
        x += 8 * scale;
    }
}

/* ---------------- AGV frame decoder (adapted from upstream) ---------------- */
/* Payload reads are bounds-checked byte reads: frame_len is validated by
 * fetch_frame, but a mode map claiming more payload than the frame holds
 * must degrade to zeroes instead of reading past the frame/stream. */
static inline uint16_t agv_rd16(const uint8_t *p, uint32_t len, uint32_t *pos)
{
    uint16_t v = 0;
    if (*pos + 1 < len)
        v = (uint16_t)(p[*pos] | ((uint16_t)p[*pos + 1] << 8));
    *pos += 2;
    return v;
}

__attribute__((section(".iwram"), noinline))
static void decode_agv_frame(const uint8_t *frame_ptr, uint32_t frame_len, int is_keyframe)
{
    const uint8_t *modes = frame_ptr;
    uint32_t pos = 600;
    uint16_t last_color = 0;
    int mode_idx = 0;
    for (int cy = 0; cy < 160; cy += 4) {
        uint16_t *row_base = &VRAM_FB[cy * 240];
        for (int cx = 0; cx < 240; cx += 4, mode_idx++) {
            uint8_t m = (modes[mode_idx >> 2] >> ((mode_idx & 3) << 1)) & 3;
            uint32_t *dst32 = (uint32_t *)(row_base + cx);
            if (m == 0) {
                if (is_keyframe) {
                    uint32_t pair = (uint32_t)last_color | ((uint32_t)last_color << 16);
                    dst32[0] = pair; dst32[1] = pair;
                    dst32[120] = pair; dst32[121] = pair;
                    dst32[240] = pair; dst32[241] = pair;
                    dst32[360] = pair; dst32[361] = pair;
                }
                continue;
            } else if (m == 1) {
                uint16_t c = agv_rd16(frame_ptr, frame_len, &pos);
                last_color = c;
                uint32_t pair = (uint32_t)c | ((uint32_t)c << 16);
                dst32[0] = pair; dst32[1] = pair;
                dst32[120] = pair; dst32[121] = pair;
                dst32[240] = pair; dst32[241] = pair;
                dst32[360] = pair; dst32[361] = pair;
            } else if (m == 2) {
                uint32_t c0 = agv_rd16(frame_ptr, frame_len, &pos);
                uint32_t c1 = agv_rd16(frame_ptr, frame_len, &pos);
                uint32_t mask = agv_rd16(frame_ptr, frame_len, &pos);
                last_color = (uint16_t)c0;
                uint32_t lut[4] = {
                    c0 | (c0 << 16),
                    c1 | (c0 << 16),
                    c0 | (c1 << 16),
                    c1 | (c1 << 16)
                };
                dst32[0] = lut[mask & 3];         dst32[1] = lut[(mask >> 2) & 3];
                dst32[120] = lut[(mask >> 4) & 3]; dst32[121] = lut[(mask >> 6) & 3];
                dst32[240] = lut[(mask >> 8) & 3]; dst32[241] = lut[(mask >> 10) & 3];
                dst32[360] = lut[(mask >> 12) & 3]; dst32[361] = lut[(mask >> 14) & 3];
            } else {
                uint32_t c4[4];
                c4[0] = agv_rd16(frame_ptr, frame_len, &pos);
                c4[1] = agv_rd16(frame_ptr, frame_len, &pos);
                c4[2] = agv_rd16(frame_ptr, frame_len, &pos);
                c4[3] = agv_rd16(frame_ptr, frame_len, &pos);
                uint32_t m0 = agv_rd16(frame_ptr, frame_len, &pos);
                uint32_t m1 = agv_rd16(frame_ptr, frame_len, &pos);
                last_color = (uint16_t)c4[3];
                dst32[0] = c4[m0 & 3] | (c4[(m0 >> 2) & 3] << 16);
                dst32[1] = c4[(m0 >> 4) & 3] | (c4[(m0 >> 6) & 3] << 16);
                dst32[120] = c4[(m0 >> 8) & 3] | (c4[(m0 >> 10) & 3] << 16);
                dst32[121] = c4[(m0 >> 12) & 3] | (c4[(m0 >> 14) & 3] << 16);
                dst32[240] = c4[m1 & 3] | (c4[(m1 >> 2) & 3] << 16);
                dst32[241] = c4[(m1 >> 4) & 3] | (c4[(m1 >> 6) & 3] << 16);
                dst32[360] = c4[(m1 >> 8) & 3] | (c4[(m1 >> 10) & 3] << 16);
                dst32[361] = c4[(m1 >> 12) & 3] | (c4[(m1 >> 14) & 3] << 16);
            }
        }
    }
}

/* ---------------- player state ---------------- */
#define AUDIO_RING_PERIOD 65536u
#define AUDIO_MIRROR_SIZE 8192u
#define IDX_CACHE_SIZE 1024u
#define FRAME_BUF_SIZE 32768u

static int8_t audio_ring[AUDIO_RING_PERIOD + AUDIO_MIRROR_SIZE]
    __attribute__((section(".sbss"), aligned(16)));
static uint8_t frame_buf[FRAME_BUF_SIZE] __attribute__((section(".sbss"), aligned(4)));
static uint32_t idx_cache[IDX_CACHE_SIZE];
static uint32_t idx_cache_base = 0xFFFFFFFFu;
static DWORD clmt[1024];

typedef struct {
    Stream *st;
    AgvHeader hdr;
    uint32_t total_frames;
    uint32_t vpf;
    uint32_t fps;
    uint32_t kf_int;
    uint32_t seek15;
    uint32_t seek30;
    uint16_t tm0_reload;
    uint32_t audio_base;
    uint32_t total_audio;
    uint32_t frame_len;
    const char *title;
    uint64_t stream_size;
    uint32_t video_hash;
    int video_hash_ok;
} Player;

static int frame_index_ex(Player *p, uint32_t idx, uint32_t *out)
{
    if (idx >= p->total_frames) idx = p->total_frames - 1;
    if (idx_cache_base == 0xFFFFFFFFu || idx < idx_cache_base ||
        idx >= idx_cache_base + IDX_CACHE_SIZE) {
        uint32_t new_base = idx & ~511u;
        uint32_t count = p->total_frames - new_base;
        if (count > IDX_CACHE_SIZE) count = IDX_CACHE_SIZE;
        if (stream_read(p->st, 40 + (uint64_t)new_base * 4, idx_cache, count * 4) != 0)
            return -1;
        idx_cache_base = new_base;
    }
    *out = idx_cache[idx - idx_cache_base];
    return 0;
}

/* Fetch frame bytes; returns pointer (appended: window ptr; SD: frame_buf)
 * and keyframe flag, or NULL on error. */
static const uint8_t *fetch_frame(Player *p, uint32_t fidx, int *out_kf)
{
    uint32_t raw, next_raw = 0;
    if (frame_index_ex(p, fidx, &raw) != 0) return NULL;
    *out_kf = (raw & 0x80000000u) ? 1 : 0;
    uint32_t f_start = raw & 0x7FFFFFFFu;
    uint32_t f_end;
    if (fidx + 1 < p->total_frames) {
        if (frame_index_ex(p, fidx + 1, &next_raw) != 0) return NULL;
        f_end = next_raw & 0x7FFFFFFFu;
    } else
        f_end = p->audio_base;
    /* Frame data sits after header+index and before the audio region;
     * every frame holds at least the 600-byte mode map. */
    if ((uint64_t)f_start < 40 + (uint64_t)p->total_frames * 4 ||
        f_end < f_start || f_end > p->audio_base) return NULL;
    uint32_t f_len = f_end - f_start;
    if (f_len < 600) return NULL;
    if (!p->st->is_sd) {
        p->frame_len = f_len;
        return p->st->base + f_start;
    }
    if (f_len > FRAME_BUF_SIZE) return NULL;
    if (stream_read(p->st, f_start, frame_buf, f_len) != 0) return NULL;
    p->frame_len = f_len;
    return frame_buf;
}

/* ---------------- audio ring (adapted from upstream) ---------------- */
static void fill_ring_chunk(Player *p, uint32_t write_pos, uint32_t stream_pos, uint32_t len)
{
    uint32_t ring_off = write_pos & (AUDIO_RING_PERIOD - 1);
    while (len > 0) {
        uint32_t step = AUDIO_RING_PERIOD - ring_off;
        if (step > len) step = len;
        if (stream_pos < p->total_audio) {
            uint32_t avail = p->total_audio - stream_pos;
            uint32_t to_read = (step <= avail) ? step : avail;
            if (stream_read(p->st, p->audio_base + stream_pos,
                            &audio_ring[ring_off], to_read) != 0)
                memset(&audio_ring[ring_off], 0, to_read);
            if (to_read < step)
                memset(&audio_ring[ring_off + to_read], 0, step - to_read);
        } else {
            memset(&audio_ring[ring_off], 0, step);
        }
        if (ring_off < AUDIO_MIRROR_SIZE) {
            uint32_t mlen = AUDIO_MIRROR_SIZE - ring_off;
            if (mlen > step) mlen = step;
            memcpy(&audio_ring[AUDIO_RING_PERIOD + ring_off], &audio_ring[ring_off], mlen);
        }
        ring_off = (ring_off + step) & (AUDIO_RING_PERIOD - 1);
        stream_pos += step;
        len -= step;
    }
}

static uint32_t start_ring_audio(Player *p, uint32_t frame,
                                 uint32_t *out_stream_start,
                                 uint32_t *out_write_head,
                                 uint32_t *out_dma_base)
{
    REG_DMA1CNT = 0;
    REG_TM0CNT_H = 0;
    REG_TM1CNT_H = 0;
    REG_SOUNDCNT_X = 0x0000;
    __asm__ volatile("nop; nop; nop; nop");

    uint32_t sample_off = (uint32_t)(((uint64_t)frame * p->hdr.audio_rate) / p->fps);
    uint32_t aligned_off = sample_off & ~15u;
    *out_stream_start = aligned_off;
    *out_write_head = 0;
    *out_dma_base = 0;

    fill_ring_chunk(p, 0, aligned_off, 49152);
    *out_write_head = 49152;

    REG_SOUNDCNT_X = 0x0080;
    REG_SOUNDCNT_L = 0;
    REG_SOUNDCNT_H = 0x0B0E;
    REG_DMA1SAD = (uint32_t)&audio_ring[0];
    REG_DMA1DAD = 0x040000A0;
    REG_DMA1CNT = 0xB6400004;

    REG_TM1CNT_L = 0;
    REG_TM1CNT_H = 0x0084;
    REG_TM0CNT_L = p->tm0_reload;
    REG_TM0CNT_H = 0x0080;
    return aligned_off;
}

static void stop_audio(void)
{
    REG_DMA1CNT = 0;
    REG_TM0CNT_H = 0;
    REG_TM1CNT_H = 0;
    REG_SOUNDCNT_H = 0;
}

/* ---------------- text helpers ---------------- */
static void fmt_mmss(char *out, uint32_t sec)
{
    uint32_t m = sec / 60, s = sec % 60;
    char tmp[12];
    int n = 0;
    if (m == 0) { tmp[n++] = '0'; }
    while (m) { tmp[n++] = (char)('0' + m % 10); m /= 10; }
    int o = 0;
    while (n > 0) out[o++] = tmp[--n];
    out[o++] = ':';
    out[o++] = (char)('0' + s / 10);
    out[o++] = (char)('0' + s % 10);
    out[o] = 0;
}

static void draw_hud(Player *p, uint32_t cur_frame)
{
    char a[16], b[16], line[40];
    fmt_mmss(a, p->fps ? (cur_frame / p->fps) : 0);
    fmt_mmss(b, p->fps ? (p->total_frames / p->fps) : 0);
    int o = 0;
    for (const char *s = a; *s; s++) line[o++] = *s;
    line[o++] = ' '; line[o++] = '/'; line[o++] = ' ';
    for (const char *s = b; *s; s++) line[o++] = *s;
    line[o] = 0;
    draw_str(9, 9, line, RGB15(0, 0, 0), 1);
    draw_str(8, 8, line, TEXT_NORMAL, 1);
}

/* Silent-decode frames [from, to) without pacing (seek/pause restore). */
static void silent_decode(Player *p, uint32_t from, uint32_t to)
{
    for (uint32_t f = from; f < to; f++) {
        int kf;
        const uint8_t *fp = fetch_frame(p, f, &kf);
        if (!fp) break;
        decode_agv_frame(fp, p->frame_len, kf);
    }
}

static uint32_t keyframe_at_or_before(Player *p, uint32_t target)
{
    /* Header-controlled kf_int (and cleared keyframe bits) must not make
     * this scan the whole index: reads go through frame_index_ex (an SD
     * read error is "not a keyframe", never a synthetic keyframe), and
     * the downward scan is bounded. Giving up returns the scan position;
     * decoding from a non-keyframe can glitch the picture but the
     * decoder stays in bounds (fetch_frame checks each frame). */
    uint32_t raw;
    uint32_t step = p->kf_int ? p->kf_int : 1;
    uint32_t aligned = (target / step) * step;
    uint32_t f = target;
    uint32_t probes = 0;
    if (frame_index_ex(p, aligned, &raw) == 0 && (raw & 0x80000000u))
        return aligned;
    while (f > 0 && probes < 65536u) {
        f--;
        probes++;
        if (frame_index_ex(p, f, &raw) == 0 && (raw & 0x80000000u)) return f;
    }
    return f;
}

static void gbavid_exit(void);

/* ---------------- PocketNES-style text menu (L+R) ---------------- */
static int menu_lr_combo(uint16_t keys, uint16_t prev)
{
    return ((keys & (KEY_L | KEY_R)) == (KEY_L | KEY_R)) &&
           ((prev & (KEY_L | KEY_R)) != (KEY_L | KEY_R));
}

/* PocketNES-style bottom line: plugin name, version and build
 * (standardized across this repository's plugins). */
static void menu_bottom(void)
{
    /* Standardized bottom line: plugin name and release
     * version, centered (no git build number). */
    const char *s = "GBAvid v" GBAVID_VERSION_STRING;
    int len = 0;
    while (s[len]) len++;
    draw_str((240 - len * 8) / 2, 152, s, TEXT_NORMAL, 1);
}

static void menu_frame(const char *title)
{
    fill_rect(0, 0, 240, 160, RGB15(1, 2, 6));
    if (title) draw_str(8, 6, title, TEXT_NORMAL, 1);
    menu_bottom();
}

/* PocketNES-style list line (standardized): '*' indicator at
 * x=8 when selected, text at x=16, no selection bar. Cached so
 * navigation repaints only changed lines (no full redraw). */
static char menu_linecache[8][32];
static uint8_t menu_linecache_sel[8];
static uint8_t menu_linecache_ok[8];

static int menu_streq(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static void menu_lines_invalidate(void)
{
    int i;
    for (i = 0; i < 8; i++) menu_linecache_ok[i] = 0;
}

static void menu_line(int idx, int y, const char *s, int sel)
{
    int li;
    if (menu_linecache_ok[idx] && menu_linecache_sel[idx] == (uint8_t)sel &&
        menu_streq(menu_linecache[idx], s))
        return;
    fill_rect(0, y - 2, 240, 11, RGB15(1, 2, 6));
    if (sel) draw_str(0, y, "*", TEXT_HILITE, 1);
    draw_str(8, y, s, sel ? TEXT_HILITE : TEXT_NORMAL, 1);
    for (li = 0; li < 31 && s[li]; li++) menu_linecache[idx][li] = s[li];
    menu_linecache[idx][li] = 0;
    menu_linecache_sel[idx] = (uint8_t)sel;
    menu_linecache_ok[idx] = 1;
}

static int controls_framed;

static void draw_controls_page(int page)
{
    /* Two columns drawn separately (keys x=8, actions x=104), mixed
     * case like the rest of the menus; same layout on all pages. */
    static const char *const cp1[][2] = {
        { "Start/A", "Pause / resume" },
        { "Select", "HUD on/off" },
        { "Left", "Seek -15 sec" },
        { "Right", "Seek +15 sec" },
        { "L", "Seek -30 sec" },
        { "R", "Seek +30 sec" },
        { "L+R", "Open menu" },
    };
    static const char *const cp2[][2] = {
        { "Up/Down", "Select" },
        { "A", "Confirm" },
        { "B or L+R", "Back / close" },
        { "", "" },
        { "While paused:", "" },
        { "Left/Right", "Seek -/+15 sec" },
        { "L/R", "Seek -/+30 sec" },
    };
    static const char *const cp3[][2] = {
        { "Up/Down", "Select video" },
        { "L/R", "Page by 11" },
        { "A", "Play" },
        { "B", "Exit" },
    };
    static const char *const (*const pages[3])[2] = { cp1, cp2, cp3 };
    static const char *const heads[3] = {
        "While playing:",
        "Menu / paused:",
        "File browser:",
    };
    static const int counts[3] = { 7, 7, 4 };
    char pb[9];
    int i;
    {
        if (!controls_framed) { menu_frame("Controls"); controls_framed = 1; }
        else {
            fill_rect(168, 6, 64, 8, RGB15(1, 2, 6));
            fill_rect(8, 36, 224, 100, RGB15(1, 2, 6));
        }
    }
    pb[0] = 'P'; pb[1] = 'a'; pb[2] = 'g'; pb[3] = 'e'; pb[4] = ' ';
    pb[5] = (char)('1' + page); pb[6] = '/'; pb[7] = '3'; pb[8] = 0;
    draw_str(172, 6, pb, TEXT_NORMAL, 1);
    draw_str(8, 38, heads[page], TEXT_HILITE, 1);
    for (i = 0; i < counts[page]; i++) {
        /* A left-only row after the first is an in-page sub-heading. */
        uint16_t col = (i > 0 && pages[page][i][1][0] == 0 && pages[page][i][0][0])
                           ? TEXT_HILITE : TEXT_NORMAL;
        draw_str(8, 54 + i * 10, pages[page][i][0], col, 1);
        if (pages[page][i][1][0])
            draw_str(104, 54 + i * 10, pages[page][i][1], TEXT_NORMAL, 1);
    }
}

static void run_controls_menu(void)
{
    int page = 0;
    uint16_t prev = keys_now();
    controls_framed = 0;
    draw_controls_page(page);
    for (;;) {
        uint16_t keys, pressed;
        wait_vblank();
        keys = keys_now();
        if (menu_lr_combo(keys, prev)) return;
        pressed = (uint16_t)(keys & ~(uint16_t)prev);
        prev = keys;
        if (pressed & KEY_B) return;
        if (pressed & (KEY_RIGHT | KEY_DOWN | KEY_A)) {
            page = (page + 1) % 3;
            draw_controls_page(page);
        } else if (pressed & (KEY_LEFT | KEY_UP)) {
            page = (page + 2) % 3;
            draw_controls_page(page);
        }
    }
}

static void run_about_menu(void)
{
    int y = 44;
    uint16_t prev;
    menu_frame("About");
    draw_str(8, y, "Version ", TEXT_NORMAL, 1);
    draw_str(8 + 8 * 8, y, GBAVID_VERSION_STRING, TEXT_HILITE, 1);
    y += 14;
    draw_str(8, y, "AGV player for DSSMM kernels", TEXT_NORMAL, 1); y += 10;
    draw_str(8, y, "Player base: ARGIE GBAVIDEO", TEXT_NORMAL, 1); y += 10;
    draw_str(8, y, "SD core: gbaSD by Xinon232", TEXT_NORMAL, 1); y += 10;
    draw_str(8, y, "EZ driver: Jarrar", TEXT_NORMAL, 1); y += 10;
    draw_str(8, y, "SC driver: Guillen Fandos", TEXT_NORMAL, 1); y += 10;
    draw_str(8, y, "FatFs: Chan", TEXT_NORMAL, 1); y += 10;
    draw_str(8, y, "Plugin port: Merkin", TEXT_NORMAL, 1);
    prev = keys_now();
    for (;;) {
        uint16_t keys, pressed;
        wait_vblank();
        keys = keys_now();
        if (menu_lr_combo(keys, prev)) return;
        pressed = (uint16_t)(keys & ~(uint16_t)prev);
        prev = keys;
        if (pressed & KEY_B) return;
    }
}

/* Returns 1 if EXIT was selected, 0 to resume playback/browser. */
static int run_gbavid_menu(void)
{
    static const char *const items[] = { "Resume", "Controls->", "About->", "Exit" };
    int sel = 0;
    uint16_t prev = keys_now();
    menu_frame(0);
    menu_lines_invalidate();
    for (;;) {
        int i, chosen = 0, done = 0;
        for (i = 0; i < 4; i++)
            menu_line(i, 61 + i * 10, items[i], i == sel);
        while (!done) {
            uint16_t keys, pressed;
            wait_vblank();
            keys = keys_now();
            if (menu_lr_combo(keys, prev)) return 0;
            pressed = (uint16_t)(keys & ~(uint16_t)prev);
            prev = keys;
            if (pressed & KEY_B) return 0;
            if (pressed & KEY_UP) { sel = (sel + 3) & 3; done = 1; }
            else if (pressed & KEY_DOWN) { sel = (sel + 1) & 3; done = 1; }
            else if (pressed & KEY_A) { chosen = 1; done = 1; }
        }
        if (!chosen) continue;
        if (sel == 0) return 0;
        if (sel == 1) { run_controls_menu(); prev = keys_now(); menu_frame(0); menu_lines_invalidate(); continue; }
        if (sel == 2) { run_about_menu(); prev = keys_now(); menu_frame(0); menu_lines_invalidate(); continue; }
        return 1;
    }
}


/* ---------------- playback session (cart SRAM) ---------------- */
/* Single saved playback location in the 64 KiB cart SRAM window the
 * DSSMM kernel flushes to this plugin's .sav on return. Byte-wise
 * access only (8-bit SRAM bus). Layout at 0x0E000000, 72 bytes:
 *   [0..3]   "AGVS"
 *   [4]      version = 1
 *   [5..7]   reserved = 0
 *   [8..11]  saved frame (little-endian)
 *   [12..15] reserved = 0
 *   [16..23] stream size (little-endian)
 *   [24..63] AGV header (40 bytes, raw)
 *   [64..67] video content hash (little-endian)
 *   [68..71] CRC-32 of bytes 0..67 (little-endian)
 * A valid record is matched against the reopened stream's size, AGV
 * header and sampled-content hash, so a different video is never
 * offered another video's frame position. */
#define SESSION_SRAM ((volatile uint8_t *)0x0E000000u)
#define SESSION_SIZE 72u
#define SESSION_MAGIC0 'A'
#define SESSION_MAGIC1 'G'
#define SESSION_MAGIC2 'V'
#define SESSION_MAGIC3 'S'
#define SESSION_VERSION 1u

static uint32_t rd_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t rd_le64(const uint8_t *p)
{
    return (uint64_t)rd_le32(p) | ((uint64_t)rd_le32(p + 4) << 32);
}

static void wr_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static void wr_le64(uint8_t *p, uint64_t v)
{
    wr_le32(p, (uint32_t)v);
    wr_le32(p + 4, (uint32_t)(v >> 32));
}

static uint32_t session_crc32(const uint8_t *p, uint32_t n)
{
    uint32_t crc = 0xFFFFFFFFu;
    while (n--) {
        crc ^= *p++;
        for (int i = 0; i < 8; i++)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

static uint32_t video_hash_update(uint32_t h, const void *data, uint32_t n)
{
    const uint8_t *p = (const uint8_t *)data;
    while (n--) {
        h ^= *p++;
        h *= 16777619u;
    }
    return h;
}

/* FNV-1a over size + AGV header + fixed 64-byte windows at structural
 * positions (index, frame data, audio). Same bytes -> same identity
 * whether launched appended or streamed from SD. */
static int video_hash_compute(Player *p, uint32_t *out)
{
    uint64_t size = p->st->is_sd ? p->st->file_size : (uint64_t)p->st->base_size;
    uint64_t index_end = 40ull + (uint64_t)p->hdr.total_frames * 4ull;
    uint64_t audio_off = p->hdr.audio_offset;
    uint64_t offs[7];
    uint8_t size_le[8];
    uint8_t buf[64];
    uint32_t h = 2166136261u;
    if (size < 40ull || index_end > size || audio_off < index_end ||
        audio_off > size)
        return -1;
    wr_le64(size_le, size);
    h = video_hash_update(h, size_le, sizeof(size_le));
    h = video_hash_update(h, &p->hdr, sizeof(p->hdr));
    offs[0] = 40ull;                         /* frame-index start */
    offs[1] = index_end;                     /* frame data start */
    offs[2] = index_end + (audio_off - index_end) / 2;
    offs[3] = (audio_off > index_end + 64ull) ? audio_off - 64ull : index_end;
    offs[4] = audio_off;                     /* audio start */
    offs[5] = audio_off + (size - audio_off) / 2;
    offs[6] = (size > 64ull) ? size - 64ull : 0ull;
    for (unsigned i = 0; i < sizeof(offs) / sizeof(offs[0]); i++) {
        uint64_t off = offs[i];
        if (off > size) off = size;
        uint32_t len = (size - off >= sizeof(buf)) ? (uint32_t)sizeof(buf)
                                                   : (uint32_t)(size - off);
        if (len && stream_read(p->st, off, buf, len) != 0) return -1;
        h = video_hash_update(h, buf, len);
    }
    *out = h;
    return 0;
}

static int session_load(uint32_t *frame, uint64_t *size, AgvHeader *hdr,
                        uint32_t *hash)
{
    volatile uint8_t *s = SESSION_SRAM;
    uint8_t b[SESSION_SIZE];
    for (unsigned i = 0; i < SESSION_SIZE; i++) b[i] = s[i];
    if (b[0] != SESSION_MAGIC0 || b[1] != SESSION_MAGIC1 ||
        b[2] != SESSION_MAGIC2 || b[3] != SESSION_MAGIC3)
        return 0;
    if (b[4] != SESSION_VERSION) return 0;
    if (session_crc32(b, 68) != rd_le32(b + 68)) return 0;
    *frame = rd_le32(b + 8);
    *size = rd_le64(b + 16);
    memcpy(hdr, b + 24, 40);
    *hash = rd_le32(b + 64);
    if (hdr->magic != 0x31564741u || hdr->total_frames == 0 ||
        *frame >= hdr->total_frames)
        return 0;
    return 1;
}

static int session_match(Player *p, uint32_t *frame_out)
{
    uint32_t frame, hash;
    uint64_t size;
    AgvHeader hdr;
    if (!p->video_hash_ok) return 0;
    if (!session_load(&frame, &size, &hdr, &hash)) return 0;
    if (size != p->stream_size) return 0;
    if (memcmp(&hdr, &p->hdr, sizeof(hdr)) != 0) return 0;
    if (hash != p->video_hash) return 0;
    if (frame >= p->total_frames) return 0;
    *frame_out = frame;
    return 1;
}

static void session_save(Player *p, uint32_t frame)
{
    volatile uint8_t *s = SESSION_SRAM;
    uint8_t b[SESSION_SIZE];
    if (!p->video_hash_ok || frame >= p->total_frames) return;
    memset(b, 0, sizeof(b));
    b[0] = SESSION_MAGIC0; b[1] = SESSION_MAGIC1;
    b[2] = SESSION_MAGIC2; b[3] = SESSION_MAGIC3;
    b[4] = SESSION_VERSION;
    wr_le32(b + 8, frame);
    wr_le64(b + 16, p->stream_size);
    memcpy(b + 24, &p->hdr, sizeof(p->hdr));
    wr_le32(b + 64, p->video_hash);
    wr_le32(b + 68, session_crc32(b, 68));
    /* Invalidate first, write the body, then commit magic byte 0 last so
     * a power cut mid-write never exposes a half-written valid record. */
    s[0] = 0;
    for (unsigned i = 1; i < SESSION_SIZE; i++) s[i] = b[i];
    s[0] = b[0];
}

static void session_clear(void)
{
    volatile uint8_t *s = SESSION_SRAM;
    for (unsigned i = 0; i < SESSION_SIZE; i++) s[i] = 0;
}

static int run_resume_prompt(const Player *p, uint32_t frame)
{
    static const char *const choices[2] = {
        "Resume last session",
        "Start over",
    };
    char tm[12], line[40];
    int o = 0, sel = 0;
    uint16_t prev;
    fmt_mmss(tm, p->fps ? frame / p->fps : 0);
    for (const char *s = "Saved position: "; *s && o < 39; s++) line[o++] = *s;
    for (const char *s = tm; *s && o < 39; s++) line[o++] = *s;
    line[o] = 0;
    menu_frame("Resume last session?");
    draw_str(8, 44, line, TEXT_NORMAL, 1);
    menu_lines_invalidate();
    prev = keys_now();
    for (;;) {
        int i;
        for (i = 0; i < 2; i++)
            menu_line(i, 68 + i * 16, choices[i], i == sel);
        wait_vblank();
        uint16_t keys = keys_now();
        uint16_t pressed = keys & ~(uint16_t)prev;
        prev = keys;
        /* D-pad moves the PocketNES '*' highlight between the two
         * choices and wraps in both directions. A activates the
         * highlighted choice. */
        if (pressed & (KEY_UP | KEY_DOWN)) { sel ^= 1; continue; }
        if (pressed & KEY_A) return sel == 0;
    }
}


/* ---------------- playback loop ---------------- */
/* Returns on B (exit plugin) — caller decides browser vs kernel exit. */
static void play_stream(Player *p, uint32_t init_frame)
{
    uint32_t total = p->total_frames;
    uint32_t cur_frame = init_frame;
    uint32_t audio_stream_start = 0, audio_write_head = 0, audio_dma_base = 0;
    int show_hud = 0;

    if (cur_frame == 0) {
        uint32_t saved_frame;
        if (session_match(p, &saved_frame)) {
            if (run_resume_prompt(p, saved_frame)) cur_frame = saved_frame;
            else session_clear();
        }
    }

    REG_SOUNDCNT_X = 0x0080;
    REG_SOUNDCNT_L = 0;
    REG_SOUNDBIAS = (uint16_t)((REG_SOUNDBIAS & 0x3FFFu) | 0x4000u);

    idx_cache_base = 0xFFFFFFFFu;
    if (cur_frame >= total) cur_frame = 0;
    uint32_t kf0 = keyframe_at_or_before(p, cur_frame);
    if (kf0 < cur_frame) silent_decode(p, kf0, cur_frame);
    uint32_t samples_played = start_ring_audio(p, cur_frame,
                                               &audio_stream_start,
                                               &audio_write_head,
                                               &audio_dma_base);
    uint16_t prev_tm1 = REG_TM1CNT_L;
    uint16_t prev_keys = keys_now();

    for (;;) {
        int is_kf;
        const uint8_t *fp = fetch_frame(p, cur_frame, &is_kf);
        if (!fp) { stop_audio(); return; }

        uint16_t now_tm1 = REG_TM1CNT_L;
        samples_played += (uint16_t)(now_tm1 - prev_tm1);
        prev_tm1 = now_tm1;
        uint32_t samples_since_start = samples_played - audio_stream_start;
        if ((int32_t)(audio_write_head - samples_since_start) < 16384) {
            fill_ring_chunk(p, audio_write_head,
                            audio_stream_start + audio_write_head, 32768);
            audio_write_head += 32768;
        }
        if (samples_since_start - audio_dma_base >= AUDIO_RING_PERIOD + 128) {
            now_tm1 = REG_TM1CNT_L;
            samples_played += (uint16_t)(now_tm1 - prev_tm1);
            prev_tm1 = now_tm1;
            samples_since_start = samples_played - audio_stream_start;
            uint32_t ring_pos = ((samples_since_start + 16) & ~15u) - audio_dma_base;
            uint32_t wrapped_off = ring_pos & (AUDIO_RING_PERIOD - 1u);
            REG_TM0CNT_H = 0;
            REG_DMA1CNT = 0;
            REG_SOUNDCNT_H = 0x0B0E;
            REG_DMA1SAD = (uint32_t)&audio_ring[wrapped_off];
            REG_DMA1DAD = 0x040000A0;
            REG_DMA1CNT = 0xB6400004;
            REG_TM0CNT_H = 0x0080;
            audio_dma_base = samples_since_start - wrapped_off;
        }

        uint32_t next_frame_sample =
            (uint32_t)(((uint64_t)(cur_frame + 1) * p->hdr.audio_rate) / p->fps);
        int seek_delta = 0;
        int menu_was_paused = 0;
        for (;;) {
            wait_vblank();
            uint16_t cur_tm1 = REG_TM1CNT_L;
            samples_played += (uint16_t)(cur_tm1 - prev_tm1);
            prev_tm1 = cur_tm1;
            uint16_t keys = keys_now();
            uint16_t pressed = keys & ~(uint16_t)prev_keys;
            if (menu_lr_combo(keys, prev_keys)) { menu_was_paused = 0; goto menu_now; }
            prev_keys = keys;
            if (pressed & KEY_SELECT) show_hud = !show_hud;
            if (pressed & (KEY_START | KEY_A)) goto pause_now;
            if (pressed & KEY_RIGHT) { seek_delta = (int)p->seek15; break; }
            if (pressed & KEY_R) { seek_delta = (int)p->seek30; break; }
            if (pressed & KEY_LEFT) { seek_delta = -(int)p->seek15; break; }
            if (pressed & KEY_L) { seek_delta = -(int)p->seek30; break; }
            if (samples_played >= next_frame_sample) break;
            continue;
        pause_now:
            stop_audio();
            fill_rect(52, 66, 136, 26, RGB15(3, 3, 4));
            draw_str(60, 71, "PAUSED (A:PLAY)", TEXT_NORMAL, 1);
            draw_str(60, 81, "L+R: MENU", TEXT_HILITE, 1);
            for (;;) {
                wait_vblank();
                uint16_t pk = keys_now();
                uint16_t pn = pk & ~(uint16_t)prev_keys;
                if (menu_lr_combo(pk, prev_keys)) { menu_was_paused = 1; goto menu_now; }
                prev_keys = pk;
                if (pn & (KEY_RIGHT | KEY_R)) { seek_delta = (int)((pn & KEY_RIGHT) ? p->seek15 : p->seek30); break; }
                if (pn & (KEY_LEFT | KEY_L)) { seek_delta = -(int)((pn & KEY_LEFT) ? p->seek15 : p->seek30); break; }
                if (pn & (KEY_START | KEY_A)) break;
            }
            if (seek_delta == 0) {
                uint32_t kf = keyframe_at_or_before(p, cur_frame);
                if (kf < cur_frame) silent_decode(p, kf, cur_frame);
                /* silent_decode overwrote frame_buf (SD): refetch current. */
                fp = fetch_frame(p, cur_frame, &is_kf);
                if (!fp) { stop_audio(); return; }
                samples_played = start_ring_audio(p, cur_frame,
                                                  &audio_stream_start,
                                                  &audio_write_head,
                                                  &audio_dma_base);
                prev_tm1 = REG_TM1CNT_L;
            }
            break;
        menu_now:
            stop_audio();
            if (run_gbavid_menu()) {
                session_save(p, cur_frame);
                gbavid_exit();
            }
            prev_keys = keys_now();
            if (menu_was_paused) {
                menu_was_paused = 0;
                /* The menu drew over the paused frame; restore it before
                 * pause_now redraws only the pause box. */
                uint32_t kf = keyframe_at_or_before(p, cur_frame);
                if (kf < cur_frame) silent_decode(p, kf, cur_frame);
                fp = fetch_frame(p, cur_frame, &is_kf);
                if (!fp) return;
                decode_agv_frame(fp, p->frame_len, is_kf);
                goto pause_now;
            }
            {
                uint32_t kf = keyframe_at_or_before(p, cur_frame);
                if (kf < cur_frame) silent_decode(p, kf, cur_frame);
            }
            fp = fetch_frame(p, cur_frame, &is_kf);
            if (!fp) { stop_audio(); return; }
            samples_played = start_ring_audio(p, cur_frame,
                                              &audio_stream_start,
                                              &audio_write_head,
                                              &audio_dma_base);
            prev_tm1 = REG_TM1CNT_L;
            break;
        }

        if (seek_delta != 0) {
            stop_audio();
            int32_t tgt = (int32_t)cur_frame + seek_delta;
            if (tgt < 0) tgt = 0;
            if ((uint32_t)tgt >= total) tgt = (int32_t)(total - 1);
            uint32_t kf = keyframe_at_or_before(p, (uint32_t)tgt);
            if (kf < (uint32_t)tgt) silent_decode(p, kf, (uint32_t)tgt);
            cur_frame = (uint32_t)tgt;
            samples_played = start_ring_audio(p, cur_frame,
                                              &audio_stream_start,
                                              &audio_write_head,
                                              &audio_dma_base);
            prev_tm1 = REG_TM1CNT_L;
            continue;
        }

        decode_agv_frame(fp, p->frame_len, is_kf);
        if (show_hud) draw_hud(p, cur_frame);

        cur_frame++;
        if (cur_frame >= total) {
            cur_frame = 0;
            samples_played = start_ring_audio(p, 0,
                                              &audio_stream_start,
                                              &audio_write_head,
                                              &audio_dma_base);
            prev_tm1 = REG_TM1CNT_L;
        }
    }
}

static int player_init(Player *p, Stream *st, const char *title)
{
    memset(p, 0, sizeof(*p));
    p->st = st;
    p->title = title;
    if (stream_read(st, 0, &p->hdr, sizeof(p->hdr)) != 0) return -1;
    if (p->hdr.magic != 0x31564741u || p->hdr.total_frames == 0) return -1;
    {
        /* Structural validation: every field below is file-controlled. */
        uint64_t stream_size = st->is_sd ? st->file_size : st->base_size;
        uint64_t index_end = 40 + (uint64_t)p->hdr.total_frames * 4;
        uint32_t seek15_raw, derived_reload;
        uint64_t seek30_raw;
        if (index_end > stream_size) return -1;
        if ((uint64_t)p->hdr.audio_offset < index_end) return -1;
        if ((uint64_t)p->hdr.audio_offset > stream_size) return -1;
        if (p->hdr.audio_rate < 1000 || p->hdr.audio_rate > 48000) return -1;
        if (p->hdr.vblanks_per_frame > 60) return -1;
        p->total_frames = p->hdr.total_frames;
        p->vpf = p->hdr.vblanks_per_frame ? p->hdr.vblanks_per_frame : 3;
        p->kf_int = p->hdr.keyframe_interval ? p->hdr.keyframe_interval : 20;
        if (p->kf_int > p->total_frames) p->kf_int = p->total_frames;
        seek15_raw = p->hdr.seek_15s_frames ? p->hdr.seek_15s_frames : 300;
        seek30_raw = p->hdr.seek_30s_frames ? p->hdr.seek_30s_frames
                                            : (uint64_t)seek15_raw * 2;
        p->seek15 = seek15_raw > p->total_frames ? p->total_frames : seek15_raw;
        p->seek30 = seek30_raw > p->total_frames ? p->total_frames : (uint32_t)seek30_raw;
        p->fps = (seek15_raw >= 75) ? (seek15_raw / 15) : (60 / p->vpf);
        if (p->fps == 0 || p->fps > 60) return -1;
        /* Timer-0 reload derived from the audio rate; accept the header
         * value only when its implied rate is within 25% of audio_rate. */
        derived_reload = 65536u - (16777216u + p->hdr.audio_rate / 2) / p->hdr.audio_rate;
        p->tm0_reload = (uint16_t)derived_reload;
        if (p->hdr.timer0_reload != 0 && p->hdr.timer0_reload <= 0xFFFFu) {
            uint64_t prod = (uint64_t)(65536u - p->hdr.timer0_reload) * p->hdr.audio_rate;
            if (prod * 4 >= 16777216ULL * 3 && prod * 4 <= 16777216ULL * 5)
                p->tm0_reload = (uint16_t)p->hdr.timer0_reload;
        }
    }
    p->audio_base = p->hdr.audio_offset;
    uint64_t computed_audio = ((uint64_t)p->total_frames * p->hdr.audio_rate) / p->fps + 4096;
    uint64_t avail = 0;
    if (st->is_sd) {
        if ((uint64_t)p->audio_base < st->file_size)
            avail = st->file_size - p->audio_base;
    } else {
        if (p->audio_base < st->base_size) avail = st->base_size - p->audio_base;
    }
    if (computed_audio > avail) computed_audio = avail;
    if (computed_audio > 0xFFFFFFFFu) computed_audio = 0xFFFFFFFFu;
    p->total_audio = (uint32_t)computed_audio;
    p->stream_size = st->is_sd ? st->file_size : (uint64_t)st->base_size;
    p->video_hash_ok = (video_hash_compute(p, &p->video_hash) == 0);
    idx_cache_base = 0xFFFFFFFFu;
    return 0;
}

/* ---------------- kernel exit ---------------- */
/* EZ-Flash: map the kernel NOR page back at 0x08000000 (unlock sequence
 * and page value from gbaSD's ezfo driver) and jump to its entry. Runs
 * from IWRAM because the PSRAM mapping changes underneath the PC. */
__attribute__((section(".iwram"), target("arm"), noinline))
static void ez_return_to_kernel(void)
{
    volatile uint16_t *reg16;
    reg16 = (volatile uint16_t *)0x04000208; *reg16 = 0;      /* IME */
    reg16 = (volatile uint16_t *)0x04000200; *reg16 = 0;      /* IE */
    reg16 = (volatile uint16_t *)0x040000BA; *reg16 = 0;      /* DMA0CNT_H */
    reg16 = (volatile uint16_t *)0x040000C6; *reg16 = 0;      /* DMA1CNT_H */
    reg16 = (volatile uint16_t *)0x040000D2; *reg16 = 0;      /* DMA2CNT_H */
    reg16 = (volatile uint16_t *)0x040000DE; *reg16 = 0;      /* DMA3CNT_H */
    reg16 = (volatile uint16_t *)0x09FE0000; *reg16 = 0xD200;
    reg16 = (volatile uint16_t *)0x08000000; *reg16 = 0x1500;
    reg16 = (volatile uint16_t *)0x08020000; *reg16 = 0xD200;
    reg16 = (volatile uint16_t *)0x08040000; *reg16 = 0x1500;
    reg16 = (volatile uint16_t *)0x09880000; *reg16 = 0x8002; /* kernel page */
    reg16 = (volatile uint16_t *)0x09FC0000; *reg16 = 0x1500;
    ((void (*)(void))0x08000000)();
    for (;;) {}
}

/* SuperCard last-resort return: map the firmware NOR back at
 * 0x08000000 and jump to its entry. Runs in IWRAM because the mapping
 * changes under the PC; the mode-register sequence mirrors gbaSD's
 * write_supercard_mode (magic x2, value x2; value 0 = firmware,
 * read-only, SD interface unmapped). Only reached when the DSSMM
 * return stub/backup checks fail (firmware-version drift), where the
 * previous behavior was a dead "power off" screen. */
__attribute__((section(".iwram"), target("arm"), noinline))
static void sc_return_via_firmware_map(void)
{
    volatile uint16_t *reg16;
    reg16 = (volatile uint16_t *)0x04000208; *reg16 = 0;      /* IME */
    reg16 = (volatile uint16_t *)0x04000200; *reg16 = 0;      /* IE */
    reg16 = (volatile uint16_t *)0x040000BA; *reg16 = 0;      /* DMA0CNT_H */
    reg16 = (volatile uint16_t *)0x040000C6; *reg16 = 0;      /* DMA1CNT_H */
    reg16 = (volatile uint16_t *)0x040000D2; *reg16 = 0;      /* DMA2CNT_H */
    reg16 = (volatile uint16_t *)0x040000DE; *reg16 = 0;      /* DMA3CNT_H */
    reg16 = (volatile uint16_t *)0x09FFFFFE;                  /* SC mode register */
    *reg16 = 0xA55A; *reg16 = 0xA55A;
    *reg16 = 0x0000; *reg16 = 0x0000;
    ((void (*)(void))0x08000000)();
    for (;;) {}
}

static void gbavid_exit(void)
{
    stop_audio();
    /* SuperCard kernels: DSSMM firmware return stub (same checked
     * pattern as a26; the magic/size checks are the guard, and the
     * stub re-validates before restoring the firmware snapshot). */
    {
        const volatile uint32_t *image = (const volatile uint32_t *)0x09800000;
        const volatile uint32_t *stub = (const volatile uint32_t *)0x09a00000;
        uint32_t size = image[0xcc / 4];
        if (image[0xa0 / 4] == 0x45505553 && image[0xa4 / 4] == 0x00574652 &&
            size >= 256 && size <= 0x200000 && !(size & 511) && stub[1] == 0x54525344)
            ((void (*)(void))0x09a00000)();
    }
    /* EZ-Flash kernels: page the kernel back in and jump to its entry.
     * The return never touches the SD card, so it also applies when the
     * card is missing/failed (EZFO_NO_CARD) instead of trapping. */
    if (cart_kind == CART_EZFO || cart_kind == CART_EZFO_NO_CARD ||
        (cart_kind == CART_UNKNOWN &&
         (cart_detect() == CART_EZFO || cart_detect() == CART_EZFO_NO_CARD)))
        ez_return_to_kernel();
    /* SuperCard fallback when the stub checks fail: remap firmware. */
    if (cart_kind == CART_SUPERCARD ||
        (cart_kind == CART_UNKNOWN && cart_detect() == CART_SUPERCARD))
        sc_return_via_firmware_map();
    fill_rect(0, 0, 240, 160, RGB15(0, 0, 0));
    draw_str(44, 76, "POWER OFF TO RETURN", TEXT_NORMAL, 1);
    for (;;) wait_vblank();
}
/* ---------------- SD browser ---------------- */
#define MAX_ENTRIES 48
typedef struct {
    char name[48];
    char path[128];
    uint64_t size;
} BrowserEntry;

static FATFS g_fs;
static BrowserEntry entries[MAX_ENTRIES];
static int entry_count;

static int ends_with_ci(const char *s, const char *ext)
{
    int sl = (int)strlen(s), el = (int)strlen(ext);
    if (sl < el) return 0;
    s += sl - el;
    while (*s) {
        char a = *s++, b = *ext++;
        if (a >= 'a' && a <= 'z') a -= 32;
        if (b >= 'a' && b <= 'z') b -= 32;
        if (a != b) return 0;
    }
    return 1;
}

static int name_equal_ci(const char *a, const char *b)
{
    while (*a && *b) {
        char ca = *a++, cb = *b++;
        if (ca >= 'a' && ca <= 'z') ca -= 32;
        if (cb >= 'a' && cb <= 'z') cb -= 32;
        if (ca != cb) return 0;
    }
    return *a == 0 && *b == 0;
}

static int prefix_equal_ci(const char *s, const char *prefix, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        char a = s[i], b = prefix[i];
        if (!a || !b) return 0;
        if (a >= 'a' && a <= 'z') a -= 32;
        if (b >= 'a' && b <= 'z') b -= 32;
        if (a != b) return 0;
    }
    return 1;
}

/* Match an actual basename against the kernel ABI file string. The
 * DSSMM 8.5.0 kernel caps the basename at 47 raw characters with no
 * extension preservation, so a 47-character ABI name is a prefix of a
 * longer name (its .agv suffix can be cut off). Older kernels used a
 * 31-char short_name that preserved the extension with the head cut
 * to fit; accept that shape as well when the entry is longer. */
static int selected_base_matches(const char *entry, const char *abi)
{
    size_t al = strlen(abi), el = strlen(entry);
    if (name_equal_ci(entry, abi)) return 1;
    if (el <= al) return 0;
    if (al == 47 && prefix_equal_ci(entry, abi, al))
        return 1;
    if (al == 31) {
        const char *aext = 0, *eext = 0;
        for (size_t i = 0; i < al; i++) if (abi[i] == '.') aext = abi + i;
        for (size_t i = 0; i < el; i++) if (entry[i] == '.') eext = entry + i;
        if (!aext || !eext || !name_equal_ci(eext, aext)) return 0;
        size_t head = al - (size_t)(aext - abi);
        return head <= el && prefix_equal_ci(entry, abi, head);
    }
    return 0;
}

static const char *path_basename(const char *path)
{
    const char *base = path;
    for (const char *s = path; *s; s++)
        if (*s == '/' || *s == '\\') base = s + 1;
    return base;
}

/* Validate an exact candidate path against the selected-file ABI
 * strings and confirm it exists. The ABI path (when present) is a
 * prefix of the original path (possibly truncated by the 96-byte block);
 * the basename must match the ABI basename under the truncation rules. */
static int validate_selected_path(const char *path, const char *abi_file,
                                  const char *abi_path, char *name_out,
                                  int name_cap)
{
    size_t len = strlen(path);
    if (!abi_file[0] || !path[0] || path[0] != '/' || len > 126) return 0;
    if (!ends_with_ci(path, ".agv")) return 0;
    const char *base = path_basename(path);
    if (!base[0]) return 0;
    if (!selected_base_matches(base, abi_file)) return 0;
    if (abi_path[0]) {
        size_t pl = strlen(abi_path);
        if (len < pl || !prefix_equal_ci(path, abi_path, pl)) return 0;
    }
    FILINFO fno;
    if (f_stat(path, &fno) != FR_OK || (fno.fattrib & AM_DIR)) return 0;
    if (name_out) {
        int o = 0;
        while (base[o] && o < name_cap - 1) { name_out[o] = base[o]; o++; }
        name_out[o] = 0;
    }
    return 1;
}

/* The DSSMM kernel calls insert_recent_flush() before launching a file
 * (launch aborts if the flush fails), so line 0 of /SYSTEM/RECENT.TXT is
 * the exact selected path. Read and sanity-check that first line; it is
 * only used to disambiguate ABI strings truncated to the 96-byte block. */
static int recent_selected_path(char *out, int cap)
{
    FIL f;
    char buf[256];
    UINT got = 0;
    if (f_open(&f, "/SYSTEM/RECENT.TXT", FA_READ) != FR_OK) return 0;
    FRESULT fr = f_read(&f, buf, sizeof(buf), &got);
    f_close(&f);
    if (fr != FR_OK || got == 0) return 0;
    int n = 0;
    while (n < (int)got && buf[n] != '\n') n++;
    if (n == (int)got) return 0; /* unterminated or overlong line */
    while (n > 0 && buf[n - 1] == '\r') n--;
    if (n <= 0 || n >= cap || n > 126) return 0;
    for (int i = 0; i < n; i++) {
        unsigned char c = (unsigned char)buf[i];
        if (c < 0x20 || c == 0x7f) return 0;
        out[i] = (c == '\\') ? '/' : (char)c;
    }
    out[n] = 0;
    if (out[0] != '/' || out[n - 1] == '/') return 0;
    /* Reject empty and dot segments (malformed/non-canonical lines). */
    for (int i = 1; i < n; ) {
        int start = i;
        while (i < n && out[i] != '/') i++;
        int len = i - start;
        if (len == 0 || (len == 1 && out[start] == '.') ||
            (len == 2 && out[start] == '.' && out[start + 1] == '.'))
            return 0;
        i++; /* skip '/' */
    }
    return 1;
}

static int scan_budget;
static char scan_stack[128][128] __attribute__((section(".sbss")));

/* Direct-location exact-name lookup (root and conventional video folders):
 * a handful of f_stat calls, no scan. Only used on older kernels that do
 * not pass a full path in the ABI (no third string). */
static int try_direct_paths(const char *name, char *out_path, int path_cap,
                            char *out_name, int name_cap)
{
    static const char *const prefixes[] = {
        "/", "/ROMS/", "/VIDEOS/", "/VIDEO/", "/MEDIA/", "/MOVIES/",
    };
    for (unsigned i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); i++) {
        char path[128], base_name[48];
        int o = 0;
        for (const char *s = prefixes[i]; *s && o < 120; s++) path[o++] = *s;
        for (const char *s = name; *s && o < 126; s++) path[o++] = *s;
        path[o] = 0;
        if (!validate_selected_path(path, name, "", base_name,
                                    sizeof(base_name)))
            continue;
        o = 0;
        while (path[o] && o < path_cap - 1) { out_path[o] = path[o]; o++; }
        out_path[o] = 0;
        o = 0;
        while (base_name[o] && o < name_cap - 1) {
            out_name[o] = base_name[o];
            o++;
        }
        out_name[o] = 0;
        return 1;
    }
    return 0;
}

static int copy_path(char *out, int cap, const char *src)
{
    int o = 0;
    while (src[o] && o < cap - 1) { out[o] = src[o]; o++; }
    out[o] = 0;
    return o;
}

/* Resolve the kernel-selected .agv to one exact SD path, or return 0 to
 * show the browser without auto-playing anything. Priority: validated
 * ABI full path (exact, one f_stat), validated /SYSTEM/RECENT.TXT line
 * 0 (disambiguates ABI strings truncated by the 96-byte block), then
 * legacy conventional-folder lookup when the kernel passes no path.
 * Never performs a full-card scan or a same-prefix sibling fallback. */
static int resolve_selected_file(const char *abi_file, const char *abi_path,
                                 char *out_path, int path_cap,
                                 char *out_name, int name_cap)
{
    char candidate[128];
    if (abi_path[0] &&
        validate_selected_path(abi_path, abi_file, abi_path,
                               out_name, name_cap)) {
        copy_path(out_path, path_cap, abi_path);
        return 1;
    }
    if (recent_selected_path(candidate, sizeof(candidate)) &&
        validate_selected_path(candidate, abi_file, abi_path,
                               out_name, name_cap)) {
        copy_path(out_path, path_cap, candidate);
        return 1;
    }
    if (!abi_path[0] && ends_with_ci(abi_file, ".agv") &&
        try_direct_paths(abi_file, out_path, path_cap,
                         out_name, name_cap))
        return 1;
    return 0;
}

/* Depth-first card walk: collects .agv entries (up to MAX_ENTRIES)
 * for the browser. Children are collected into the stack and the
 * directory closed before descending -- FatFs DIRs share the FS
 * sector window, so nested iteration would corrupt the parent
 * listing. DFS with a 128-entry stack replaces the previous
 * 24-entry breadth-first queue, which filled with root-level
 * folders on many-folder cards before deep album folders were
 * enqueued (files there were invisible to both search and
 * browser; same failure class as GBAmp3 issue #2). /SYSTEM is
 * skipped at the root and the examined-dirent budget bounds the
 * worst case. The current directory is shown while scanning.
 * Selected-file launches never use this walk for name matching. */
static void scan_dfs(void)
{
    int sp = 0, visited = 0;
    scan_stack[sp][0] = '/';
    scan_stack[sp][1] = 0;
    sp++;
    while (sp > 0 && visited < 4096) {
        char dir[128];
        const char *s0 = scan_stack[--sp];
        int o = 0;
        while (s0[o] && o < 127) { dir[o] = s0[o]; o++; }
        dir[o] = 0;
        visited++;
        fill_rect(8, 84, 224, 10, RGB15(2, 2, 6));
        draw_str(8, 84, dir, TEXT_NORMAL, 1);
        int slashes = 0;
        for (const char *s = dir; *s; s++) if (*s == '/') slashes++;
        int is_root = (dir[0] == '/' && dir[1] == 0);
        DIR d;
        if (f_opendir(&d, dir) != FR_OK) continue;
        FILINFO fno; /* gbaSD FatFs: fname[] holds the LFN when FF_USE_LFN > 0 */
        for (;;) {
            FRESULT fr;
            if (scan_budget-- <= 0) { f_closedir(&d); return; }
            fr = f_readdir(&d, &fno);
            if (fr != FR_OK || fno.fname[0] == 0) break;
            if (fno.fattrib & AM_DIR) {
                int is_dot = fno.fname[0] == '.' &&
                             (fno.fname[1] == 0 || (fno.fname[1] == '.' && fno.fname[2] == 0));
                int is_system = (is_root && name_equal_ci(fno.fname, "SYSTEM"));
                if (!is_dot && !is_system && slashes <= 3 && sp < 128) {
                    char *sub = scan_stack[sp];
                    int oo = 0;
                    for (const char *s = dir; *s && oo < 120; s++) sub[oo++] = *s;
                    if (oo && sub[oo - 1] != '/') sub[oo++] = '/';
                    for (const char *s = fno.fname; *s && oo < 126; s++) sub[oo++] = *s;
                    sub[oo] = 0;
                    if (strlen(sub) < 126) sp++;
                }
                continue;
            }
            const char *name = fno.fname;
            if (!ends_with_ci(name, ".agv")) continue;
            if (entry_count >= MAX_ENTRIES) continue;
            {
                size_t dirlen = strlen(dir);
                size_t need = dirlen + ((dirlen && dir[dirlen - 1] != '/') ? 1u : 0u) + strlen(name);
                if (need >= 126) continue; /* would truncate path[128] */
            }
            BrowserEntry *e = &entries[entry_count];
            int oo = 0;
            for (const char *s = dir; *s && oo < 120; s++) e->path[oo++] = *s;
            if (oo && e->path[oo - 1] != '/') e->path[oo++] = '/';
            for (const char *s = name; *s && oo < 126; s++) e->path[oo++] = *s;
            e->path[oo] = 0;
            oo = 0;
            for (const char *s = name; *s && oo < 46; s++) e->name[oo++] = *s;
            e->name[oo] = 0;
            e->size = fno.fsize;
            entry_count++;
        }
        f_closedir(&d);
    }
}

static void scan_card(void)
{
    entry_count = 0;
    scan_budget = 200000;
    scan_dfs();
}
static void draw_scanning(void)
{
    fill_rect(0, 0, 240, 160, RGB15(2, 2, 6));
    draw_str(8, 6, "GBAvid", TEXT_NORMAL, 2);
    draw_str(8, 26, "SCANNING SD CARD...", TEXT_NORMAL, 1);
}
static void draw_browser(int sel, int top)
{
    fill_rect(0, 0, 240, 160, RGB15(2, 2, 6));
    draw_str(8, 6, "GBAvid", TEXT_NORMAL, 2);
    draw_str(8, 26, "SELECT VIDEO", TEXT_NORMAL, 1);
    if (entry_count == 0) {
        draw_str(8, 48, "NO .AGV FILES FOUND", RGB15(31, 18, 18), 1);
        draw_str(8, 60, "PUT .AGV FILES ON THE CARD", TEXT_NORMAL, 1);
    }
    for (int i = 0; i < 11 && top + i < entry_count; i++) {
        int idx = top + i;
        int y = 40 + i * 11;
        if (idx == sel) fill_rect(4, y - 2, 232, 10, RGB15(10, 18, 26));
        char buf[40];
        int o = 0;
        const char *n = entries[idx].name;
        while (n[o] && o < 26) { buf[o] = n[o]; o++; }
        buf[o] = 0;
        draw_str(idx == sel ? 16 : 8, y, buf,
                 idx == sel ? TEXT_HILITE : TEXT_NORMAL, 1);
        if (idx == sel) draw_str(6, y, ">", TEXT_HILITE, 1);
    }
    draw_str(8, 150, "A PLAY  B EXIT  L+R MENU", TEXT_NORMAL, 1);
}

/* Play one SD file through the streaming backend (FatFs + gbaSD).
 * Returns 1 when playback actually started. */
static int play_sd_entry(const char *path, const char *name)
{
    Stream st;
    memset(&st, 0, sizeof(st));
    st.is_sd = 1;
    clmt[0] = 1024;
    if (f_open(&st.fil, path, FA_READ) != FR_OK) return 0;
    st.fil.cltbl = clmt;
    if (f_lseek(&st.fil, CREATE_LINKMAP) != FR_OK) st.fil.cltbl = NULL;
    st.file_size = f_size(&st.fil);
    Player p;
    int played = 0;
    if (player_init(&p, &st, name) == 0) {
        play_stream(&p, 0);
        played = 1;
    }
    f_close(&st.fil);
    return played;
}

/* Browser loop; returns only via gbavid_exit(). */
static void run_browser(void)
{
    /* entries[] was populated by the caller's scan_card pass. */
    int sel = 0, top = 0;
    uint16_t prev = keys_now();
    draw_browser(sel, top);
    for (;;) {
        wait_vblank();
        uint16_t keys = keys_now();
        uint16_t pressed = keys & ~(uint16_t)prev;
        if (menu_lr_combo(keys, prev)) {
            if (run_gbavid_menu()) gbavid_exit();
            prev = keys_now();
            draw_browser(sel, top);
            continue;
        }
        prev = keys;
        if (pressed & KEY_B) gbavid_exit();
        if (pressed & KEY_UP) { if (sel > 0) sel--; }
        else if (pressed & KEY_DOWN) { if (sel < entry_count - 1) sel++; }
        else if (pressed & KEY_L) { sel -= 11; if (sel < 0) sel = 0; }
        else if (pressed & KEY_R) { sel += 11; if (sel >= entry_count) sel = entry_count - 1; if (sel < 0) sel = 0; }
        else if ((pressed & KEY_A) && entry_count > 0) {
            play_sd_entry(entries[sel].path, entries[sel].name);
            prev = keys_now();
            draw_browser(sel, top);
            continue;
        } else {
            continue;
        }
        if (sel < top) top = sel;
        if (sel >= top + 11) top = sel - 10;
        draw_browser(sel, top);
    }
}

/* ---------------- entry ---------------- */
int main(void)
{
    REG_DISPCNT = 0x0403; /* Mode 3 + BG2 */
    REG_SOUNDCNT_X = 0;
    REG_SOUNDCNT_L = 0;
    REG_SOUNDCNT_H = 0;
    memset((void *)VRAM_FB, 0, 240 * 160 * 2);

    /* Selected-file strings from the kernel ABI ("/plugin\0/file\0/path\0"
     * in the 96-byte block at 0x0203FBF8; magic at +8). The block holds
     * at most 80 bytes of strings: DSSMM 8.5.0 caps the raw basename at
     * 47 chars (extension can be lost) and the full path at the
     * remaining room, so either can be truncated. The selected file is
     * resolved by exact path validation against /SYSTEM/RECENT.TXT line
     * 0 when needed, never by a fuzzy card scan. */
    char abi_file[48];
    char abi_path[128];
    abi_file[0] = 0;
    abi_path[0] = 0;
    {
        const volatile uint32_t *abi = (const volatile uint32_t *)0x0203FBF8;
        if (abi[2] == 0xFAB0BABE && abi[3] == 2) {
            const volatile char *s = (const volatile char *)(abi + 4);
            char buf[80];
            int i;
            for (i = 0; i < 80; i++) buf[i] = s[i];
            const char *end = buf + 80;
            const char *p = buf;
            while (p < end && *p) p++;
            if (p < end) p++; /* past the NUL: file string starts here */
            const char *base = p;
            const char *q = p;
            while (q < end && *q) {
                if (*q == '/' || *q == '\\') base = q + 1;
                q++;
            }
            int o = 0;
            while (base + o < q && o < 47) {
                char ch = base[o];
                if (!ch) break;
                abi_file[o++] = ch;
            }
            abi_file[o] = 0;
            /* Third string (newer kernels): the file's full path, bounded
             * by the 96-byte block. It may be truncated mid-name; exact
             * validation + RECENT.TXT line 0 resolve it without guessing. */
            if (q < end) {
                const char *full = q + 1;
                o = 0;
                while (o < 126 && full + o < end && full[o]) {
                    char ch = full[o];
                    abi_path[o] = (ch == '\\') ? '/' : ch;
                    o++;
                }
                abi_path[o] = 0;
            }
        }
    }

    /* DSSMM appended-file autoplay: kernel appends the selected ROM
     * after the plugin in the ROM window (same ABI as a26 loadCart).
     * The SD-autplay test variant skips this to force SD streaming. */
#ifndef GBAVID_SD_AUTOPLAY_LARGEST
    const volatile uint32_t *abi = (const volatile uint32_t *)0x0203FBF8;
    uint32_t size = abi[0], addr = abi[1];
    if (abi[2] == 0xFAB0BABE && abi[3] == 2 && size >= 40 && (addr & 3) == 0 &&
        addr >= 0x08000000 && (uint64_t)addr + size <= 0x08e00000 &&
        *(const volatile uint32_t *)addr == 0x31564741u) {
        Stream st;
        memset(&st, 0, sizeof(st));
        st.is_sd = 0;
        st.base = (const uint8_t *)(uintptr_t)addr;
        st.base_size = size;
        Player p;
        if (player_init(&p, &st, "APPENDED") == 0) {
            play_stream(&p, 0);
            gbavid_exit();
        }
    }
#endif

    /* SD streaming (large files): gbaSD cart detection + FatFs. */
    if (cart_sd_init() == 0 && f_mount(&g_fs, "", 0) == FR_OK) {
#ifdef GBAVID_SD_AUTOPLAY_LARGEST
        /* Test-only: play the largest .agv on the card (streaming proof
         * without menu navigation). Not built into the shipped plugin. */
        draw_scanning();
        scan_card();
        {
            int best = -1;
            uint64_t best_size = 0;
            for (int i = 0; i < entry_count; i++)
                if (entries[i].size > best_size) { best_size = entries[i].size; best = i; }
            if (best >= 0) play_sd_entry(entries[best].path, entries[best].name);
        }
        gbavid_exit();
#else
        /* A kernel-selected .agv has an ABI basename ending in .agv or
         * truncated to 47 raw chars (extension possibly lost). Resolve
         * that exact file and open it directly with no scan; if it
         * cannot be validated, fall through to the browser without
         * auto-playing any same-prefix sibling. Plugin-only launches
         * (no video ABI) keep single-entry browser autoplay. */
        int selected = abi_file[0] &&
            (ends_with_ci(abi_file, ".agv") || strlen(abi_file) == 47);
        if (selected) {
            char sel_path[128], sel_name[48];
            if (resolve_selected_file(abi_file, abi_path, sel_path,
                                      sizeof(sel_path), sel_name,
                                      sizeof(sel_name)))
                play_sd_entry(sel_path, sel_name);
        }
        draw_scanning();
        scan_card();
        if (!selected && entry_count == 1)
            play_sd_entry(entries[0].path, entries[0].name);
        run_browser();
#endif
    }

    fill_rect(0, 0, 240, 160, RGB15(0, 0, 0));
    draw_str(48, 70, "NO SD CARD", RGB15(31, 18, 18), 2);
    draw_str(56, 92, "B TO EXIT", TEXT_NORMAL, 1);
    {
        uint16_t prev = keys_now();
        for (;;) {
            wait_vblank();
            uint16_t keys = keys_now();
            if ((keys & ~prev) & KEY_B) gbavid_exit();
            prev = keys;
        }
    }
    return 0;
}

/* SPDX-License-Identifier: GPL-2.0-or-later */
/* image: PogoShell (DSSMM) image viewer plugin. Loads JPG/BMP/GIF/PNG
 * files (appended at kernel launch like the other plugins, or from
 * the built-in SD browser / kernel-selected path for oversize files)
 * and renders them on the GBA screen with fit/stretch, 2x zoom to
 * native resolution, d-pad scrolling, and an L+R menu (Controls /
 * About / Exit back to the kernel).
 *
 * Entry, SD browser, kernel-exit paths and the menu/font rendering
 * are adapted from gbavid/plugin/main.c in this repository (itself
 * adapted from the upstream argie EZ-FLASH player); the decoders in
 * img_*.c are original code for this repository except TJpgDec
 * (see tjpgd.c / THIRD_PARTY_NOTICES.md). Modified in this
 * repository; see Git history for details. */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "ff.h"
#include "diskio.h"
#include "cart_io.h"
#include "img_decoders.h"
#include "img_view.h"

#ifndef IMAGE_VERSION_STRING
/* Keep in sync with the image-v<version> release tag. */
#define IMAGE_VERSION_STRING "1.0.0"
#endif
#ifndef IMAGE_BUILD_NUMBER
#define IMAGE_BUILD_NUMBER 0
#endif

#define REG_DISPCNT   (*(volatile uint16_t *)0x04000000)
#define REG_VCOUNT    (*(volatile uint16_t *)0x04000006)
#define REG_KEYINPUT  (*(volatile uint16_t *)0x04000130)
#define REG_SOUNDCNT_L (*(volatile uint16_t *)0x04000080)
#define REG_SOUNDCNT_H (*(volatile uint16_t *)0x04000082)
#define REG_SOUNDCNT_X (*(volatile uint16_t *)0x04000084)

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
#define MENU_BG RGB15(1, 2, 6)

/* Freestanding memory/string helpers (same pattern as gbavid). */
void *memcpy(void *dst, const void *src, size_t n)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    if ((((uintptr_t)d | (uintptr_t)s) & 3) == 0) {
        while (n >= 4) {
            *(uint32_t *)d = *(uint32_t *)s;
            d += 4; s += 4; n -= 4;
        }
    } else if ((((uintptr_t)d | (uintptr_t)s) & 1) == 0) {
        while (n >= 2) {
            *(uint16_t *)d = *(uint16_t *)s;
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

static const uint8_t font8x8n[64][32] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x80,0x18,0x00,0x00,0x80,0x16,0x00,0x00,0x80,0x16,0x00,0x00,0x70,0x13,0x00,0x00,0x10,0x11,0x00,0x00,0x50,0x15,0x00,0x00,0x40,0x14,0x00,0x00,0x10,0x11,0x00},
    {0x80,0x18,0x88,0x01,0x80,0x18,0x88,0x01,0x60,0x16,0x66,0x01,0x00,0x11,0x11,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x80,0x01,0x80,0x88,0x88,0x18,0x10,0x17,0x71,0x11,0x00,0x16,0x60,0x01,0x50,0x55,0x55,0x15,0x10,0x15,0x51,0x11,0x00,0x11,0x10,0x01},
    {0x00,0x80,0x01,0x00,0x80,0x88,0x88,0x00,0x48,0x81,0x41,0x18,0x70,0x74,0x12,0x11,0x00,0x62,0x64,0x00,0x35,0x51,0x31,0x15,0x51,0x55,0x55,0x12,0x10,0x51,0x11,0x01},
    {0x00,0x00,0x00,0x00,0x80,0x18,0x00,0x28,0x60,0x16,0x80,0x14,0x10,0x11,0x37,0x01,0x00,0x60,0x13,0x00,0x00,0x35,0x51,0x15,0x50,0x13,0x40,0x14,0x20,0x01,0x10,0x11},
    {0x00,0x48,0x00,0x00,0x80,0x80,0x14,0x00,0x20,0x48,0x11,0x00,0x70,0x73,0x01,0x27,0x36,0x01,0x46,0x13,0x15,0x00,0x54,0x01,0x51,0x45,0x13,0x25,0x10,0x11,0x01,0x11},
    {0x00,0x80,0x48,0x01,0x00,0x00,0x48,0x01,0x00,0x80,0x14,0x00,0x00,0x10,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x80,0x48,0x01,0x00,0x78,0x14,0x00,0x00,0x68,0x01,0x00,0x00,0x47,0x01,0x00,0x00,0x46,0x01,0x00,0x00,0x45,0x02,0x00,0x00,0x51,0x35,0x01,0x00,0x10,0x11,0x01},
    {0x00,0x88,0x04,0x00,0x00,0x81,0x17,0x00,0x00,0x80,0x17,0x00,0x00,0x70,0x16,0x00,0x00,0x60,0x14,0x00,0x00,0x50,0x14,0x00,0x00,0x45,0x12,0x00,0x00,0x11,0x01,0x00},
    {0x00,0x80,0x01,0x00,0x80,0x81,0x81,0x02,0x10,0x68,0x28,0x01,0x00,0x71,0x12,0x00,0x00,0x46,0x26,0x00,0x50,0x52,0x51,0x02,0x10,0x51,0x11,0x01,0x00,0x10,0x01,0x00},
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
};

/* Luminance ramp of PocketNES palette 4 (pocketnes/src/fontpal.bin,
 * identical to a26/font/goomba-fontpal.bin), the palette the verified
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

static void draw_char(int x, int y, char c, uint16_t fg, int scale)
{
    const uint8_t *glyph;
    if (c >= 'a' && c <= 'z') c -= 32;
    /* The reduced PocketNES font has no backslash glyph (tile 50 is
     * '$') and '|' (124) is outside the 64-glyph table; draw both as
     * simple strokes (the rendering spinner uses them). */
    if (c == '|') {
        fill_rect(x + 3 * scale, y, scale, 8 * scale, shade15(fg, 8));
        return;
    }
    if (c == '\\') {
        int row;
        for (row = 0; row < 8; row++)
            fill_rect(x + row * scale, y + row * scale, scale, scale,
                      shade15(fg, 8));
        return;
    }
    if (c < 32 || c > 95) c = '?';
    glyph = font8x8n[c - 32];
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

static void img_exit(void);

/* ---------------- PocketNES-style text menu (L+R) ---------------- */
static int menu_lr_combo(uint16_t keys, uint16_t prev)
{
    return ((keys & (KEY_L | KEY_R)) == (KEY_L | KEY_R)) &&
           ((prev & (KEY_L | KEY_R)) != (KEY_L | KEY_R));
}

static void menu_draw_u32(int x, int y, uint32_t v, uint16_t fg)
{
    char tmp[11];
    char rev[11];
    int n = 0, i;
    if (v == 0) rev[n++] = '0';
    while (v) { rev[n++] = (char)('0' + v % 10); v /= 10; }
    for (i = 0; i < n; i++) tmp[i] = rev[n - 1 - i];
    tmp[n] = 0;
    draw_str(x, y, tmp, fg, 1);
}

static void menu_frame(const char *title)
{
    fill_rect(0, 0, 240, 160, MENU_BG);
    draw_str(8, 6, "IMAGE", TEXT_NORMAL, 2);
    draw_str(8, 26, title, TEXT_NORMAL, 1);
}

static void menu_footer(const char *s)
{
    draw_str(8, 150, s, TEXT_NORMAL, 1);
}

static void draw_controls_page(void)
{
    static const char *const lines[] = {
        "SELECT   FIT / STRETCH",
        "A        ZOOM IN (2X)",
        "B        ZOOM OUT",
        "DPAD     SCROLL IMAGE",
        "L+R      MENU",
    };
    int i;
    menu_frame("CONTROLS");
    draw_str(16, 38, "WHILE VIEWING:", TEXT_HILITE, 1);
    for (i = 0; i < 5; i++)
        draw_str(16, 54 + i * 11, lines[i], TEXT_NORMAL, 1);
    menu_footer("B BACK");
}

static void run_controls_menu(void)
{
    uint16_t prev = keys_now();
    draw_controls_page();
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

static void run_about_menu(void)
{
    int y = 44;
    uint16_t prev;
    menu_frame("ABOUT");
    draw_str(16, y, "VERSION ", TEXT_NORMAL, 1);
    draw_str(16 + 8 * 8, y, IMAGE_VERSION_STRING, TEXT_HILITE, 1);
    y += 10;
    draw_str(16, y, "BUILD ", TEXT_NORMAL, 1);
    menu_draw_u32(16 + 6 * 8, y, (uint32_t)IMAGE_BUILD_NUMBER, TEXT_HILITE);
    y += 14;
    draw_str(16, y, "IMAGE VIEWER FOR DSSMM", TEXT_NORMAL, 1); y += 10;
    draw_str(16, y, "FORMATS: JPG BMP GIF PNG", TEXT_NORMAL, 1); y += 10;
    draw_str(16, y, "JPEG: BASELINE (TJPGDEC)", TEXT_NORMAL, 1); y += 10;
    draw_str(16, y, "SD CORE: GBASD BY XINON232", TEXT_NORMAL, 1); y += 10;
    draw_str(16, y, "FATFS: CHAN", TEXT_NORMAL, 1); y += 10;
    draw_str(16, y, "PLUGIN PORT: MERKIN", TEXT_NORMAL, 1);
    menu_footer("B OR L+R BACK");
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

/* Returns 1 if EXIT was selected, 0 to resume. */
static int run_image_menu(void)
{
    static const char *const items[] = { "RESUME", "CONTROLS", "ABOUT", "EXIT" };
    int sel = 0;
    uint16_t prev = keys_now();
    for (;;) {
        int i, chosen = 0, done = 0;
        menu_frame("MENU");
        for (i = 0; i < 4; i++) {
            int y = 54 + i * 16;
            if (i == sel) {
                fill_rect(50, y - 2, 140, 11, RGB15(10, 16, 28));
                draw_str(52, y, ">", TEXT_HILITE, 1);
            }
            draw_str(64, y, items[i],
                     (i == sel) ? TEXT_HILITE : TEXT_NORMAL, 1);
        }
        menu_footer("UP/DN SELECT  A OK  B BACK");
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
        if (sel == 1) { run_controls_menu(); prev = keys_now(); continue; }
        if (sel == 2) { run_about_menu(); prev = keys_now(); continue; }
        return 1;
    }
}

/* ---------------- kernel exit (adapted from gbavid) ---------------- */
__attribute__((section(".iwram"), target("arm"), noinline))
static void ez_return_to_kernel(void)
{
    volatile uint16_t *reg16;
    reg16 = (volatile uint16_t *)0x04000208; *reg16 = 0;
    reg16 = (volatile uint16_t *)0x04000200; *reg16 = 0;
    reg16 = (volatile uint16_t *)0x040000BA; *reg16 = 0;
    reg16 = (volatile uint16_t *)0x040000C6; *reg16 = 0;
    reg16 = (volatile uint16_t *)0x040000D2; *reg16 = 0;
    reg16 = (volatile uint16_t *)0x040000DE; *reg16 = 0;
    reg16 = (volatile uint16_t *)0x09FE0000; *reg16 = 0xD200;
    reg16 = (volatile uint16_t *)0x08000000; *reg16 = 0x1500;
    reg16 = (volatile uint16_t *)0x08020000; *reg16 = 0xD200;
    reg16 = (volatile uint16_t *)0x08040000; *reg16 = 0x1500;
    reg16 = (volatile uint16_t *)0x09880000; *reg16 = 0x8002;
    reg16 = (volatile uint16_t *)0x09FC0000; *reg16 = 0x1500;
    ((void (*)(void))0x08000000)();
    for (;;) {}
}

__attribute__((section(".iwram"), target("arm"), noinline))
static void sc_return_via_firmware_map(void)
{
    volatile uint16_t *reg16;
    reg16 = (volatile uint16_t *)0x04000208; *reg16 = 0;
    reg16 = (volatile uint16_t *)0x04000200; *reg16 = 0;
    reg16 = (volatile uint16_t *)0x040000BA; *reg16 = 0;
    reg16 = (volatile uint16_t *)0x040000C6; *reg16 = 0;
    reg16 = (volatile uint16_t *)0x040000D2; *reg16 = 0;
    reg16 = (volatile uint16_t *)0x040000DE; *reg16 = 0;
    reg16 = (volatile uint16_t *)0x09FFFFFE;
    *reg16 = 0xA55A; *reg16 = 0xA55A;
    *reg16 = 0x0000; *reg16 = 0x0000;
    ((void (*)(void))0x08000000)();
    for (;;) {}
}

static void img_exit(void)
{
    REG_SOUNDCNT_H = 0;
    {
        const volatile uint32_t *image = (const volatile uint32_t *)0x09800000;
        const volatile uint32_t *stub = (const volatile uint32_t *)0x09a00000;
        uint32_t size = image[0xcc / 4];
        if (image[0xa0 / 4] == 0x45505553 && image[0xa4 / 4] == 0x00574652 &&
            size >= 256 && size <= 0x200000 && !(size & 511) && stub[1] == 0x54525344)
            ((void (*)(void))0x09a00000)();
    }
    if (cart_kind == CART_EZFO || cart_kind == CART_EZFO_NO_CARD ||
        (cart_kind == CART_UNKNOWN &&
         (cart_detect() == CART_EZFO || cart_detect() == CART_EZFO_NO_CARD)))
        ez_return_to_kernel();
    if (cart_kind == CART_SUPERCARD ||
        (cart_kind == CART_UNKNOWN && cart_detect() == CART_SUPERCARD))
        sc_return_via_firmware_map();
    fill_rect(0, 0, 240, 160, RGB15(0, 0, 0));
    draw_str(44, 76, "POWER OFF TO RETURN", TEXT_NORMAL, 1);
    for (;;) wait_vblank();
}

/* ---------------- viewer ---------------- */
static ImgView g_view __attribute__((section(".sbss"), aligned(4)));
static int g_from_browser;

static void show_message_screen(const char *line1, const char *line2)
{
    fill_rect(0, 0, 240, 160, MENU_BG);
    draw_str(8, 6, "IMAGE", TEXT_NORMAL, 2);
    draw_str(16, 70, line1, TEXT_HILITE, 1);
    if (line2) draw_str(16, 84, line2, TEXT_NORMAL, 1);
    draw_str(88, 110, "B TO EXIT", TEXT_NORMAL, 1);
    menu_footer("L+R MENU");
}

/* Error screen loop. Returns only when leaving back to the SD
 * browser (from_browser); otherwise exits to the kernel. */
static void show_error_and_wait(int rc)
{
    if (rc == IMG_ERR_TOO_LARGE)
        show_message_screen("IMAGE TOO LARGE TO DISPLAY", 0);
    else if (rc == IMG_ERR_UNSUPPORTED)
        show_message_screen("UNSUPPORTED IMAGE FORMAT", "JPEG: BASELINE COLOR ONLY");
    else
        show_message_screen("IMAGE COULD NOT BE LOADED", "CORRUPT OR TRUNCATED FILE");
    {
        uint16_t prev = keys_now();
        for (;;) {
            uint16_t keys, pressed;
            wait_vblank();
            keys = keys_now();
            if (menu_lr_combo(keys, prev)) {
                if (run_image_menu()) img_exit();
                /* Resume redraws the message screen. */
                if (rc == IMG_ERR_TOO_LARGE)
                    show_message_screen("IMAGE TOO LARGE TO DISPLAY", 0);
                else if (rc == IMG_ERR_UNSUPPORTED)
                    show_message_screen("UNSUPPORTED IMAGE FORMAT", "JPEG: BASELINE COLOR ONLY");
                else
                    show_message_screen("IMAGE COULD NOT BE LOADED", "CORRUPT OR TRUNCATED FILE");
                prev = keys_now();
                continue;
            }
            pressed = (uint16_t)(keys & ~(uint16_t)prev);
            prev = keys;
            if (pressed & KEY_B) {
                if (g_from_browser) return;
                img_exit();
            }
        }
    }
}

/* Decode target + fit-view cache. Decoding streams into RAM (never
 * straight to VRAM) so the Rendering popup can draw over a blank
 * screen without damaging image pixels; the finished frame is then
 * blitted. The fit view (zoom 0, aspect preserved) stays cached in
 * g_fb and serves SELECT stretch toggles and zoom-out-to-fit with
 * no re-decode; any other decode invalidates it. */
static uint16_t g_fb[240 * 160] __attribute__((section(".sbss"), aligned(4)));
static int g_fit_cache_valid;
static int g_cache_cw, g_cache_ch, g_cache_ox, g_cache_oy;
static uint16_t g_render_prev;
static int g_last_pct;
static int g_spin;

static void draw_rendering_popup(int pct)
{
    static const char spin_chars[] = "-\\|/-\\|/";
    char sp[2];
    int digits = (pct >= 100) ? 3 : (pct >= 10) ? 2 : 1;
    fill_rect(45, 60, 150, 40, MENU_BG);
    fill_rect(45, 60, 150, 1, TEXT_NORMAL);
    fill_rect(45, 99, 150, 1, TEXT_NORMAL);
    fill_rect(45, 60, 1, 40, TEXT_NORMAL);
    fill_rect(194, 60, 1, 40, TEXT_NORMAL);
    draw_str(53, 64, "RENDERING", TEXT_NORMAL, 1);
    sp[0] = spin_chars[(g_spin >> 1) & 7];
    sp[1] = 0;
    draw_str(125, 64, sp, TEXT_HILITE, 1);
    menu_draw_u32(150, 64, (uint32_t)pct, TEXT_HILITE);
    draw_str(150 + digits * 8, 64, "%", TEXT_HILITE, 1);
    fill_rect(53, 82, 134, 1, TEXT_NORMAL);
    fill_rect(53, 90, 134, 1, TEXT_NORMAL);
    fill_rect(53, 82, 1, 9, TEXT_NORMAL);
    fill_rect(186, 82, 1, 9, TEXT_NORMAL);
    if (pct > 0)
        fill_rect(55, 84, (130 * pct) / 100, 5, TEXT_HILITE);
}

/* Called from the view sink during decode (~every 0.5% of pixels):
 * redraws the popup and polls for the L+R menu combo so the menu
 * stays responsive while a large image is rendering. */
static void render_progress(void *ctx, uint32_t done, uint32_t total)
{
    uint16_t keys;
    int pct;
    (void)ctx;
    keys = keys_now();
    if (menu_lr_combo(keys, g_render_prev)) g_view.abort = 1;
    g_render_prev = keys;
    pct = total ? (int)(((uint64_t)done * 100u) / total) : 100;
    g_spin++;
    if (pct != g_last_pct || (g_spin & 7) == 0) {
        g_last_pct = pct;
        draw_rendering_popup(pct);
    }
}

static void stretch_blit_from_cache(void)
{
    int sx, sy;
    for (sy = 0; sy < 160; sy++) {
        int cy = (sy * g_cache_ch) / 160;
        const uint16_t *src = &g_fb[(g_cache_oy + cy) * 240 + g_cache_ox];
        uint16_t *dst = &VRAM_FB[sy * 240];
        for (sx = 0; sx < 240; sx++)
            dst[sx] = src[(sx * g_cache_cw) / 240];
    }
}

/* Render the current view. Returns IMG_OK, IMG_ERR_ABORTED (user hit
 * L+R mid-render), or a decoder error. */
static int view_render(ImgReader *r, int src_w, int src_h)
{
    ImgInfo info;
    int rc;
    if (g_fit_cache_valid && g_view.zoom == 0) {
        if (!g_view.stretch) {
            memcpy((void *)VRAM_FB, g_fb, sizeof(g_fb));
        } else {
            stretch_blit_from_cache();
        }
        return IMG_OK;
    }
    g_fit_cache_valid = 0;
    img_view_layout(&g_view, src_w, src_h, g_view.stretch, g_view.zoom,
                    g_view.scroll_x, g_view.scroll_y, g_fb, MENU_BG);
    g_view.progress = render_progress;
    g_view.progress_ctx = NULL;
    g_view.abort = 0;
    img_view_clear(&g_view);
    fill_rect(0, 0, 240, 160, MENU_BG);
    g_last_pct = -1;
    g_spin = 0;
    g_render_prev = keys_now();
    draw_rendering_popup(0);
    if (img_seek(r, 0) != 0) return IMG_ERR_IO;
    rc = img_decode(r, img_view_segment, &g_view, &info);
    if (rc != IMG_OK) return rc;
    memcpy((void *)VRAM_FB, g_fb, sizeof(g_fb));
    if (!g_view.stretch && g_view.zoom == 0) {
        g_fit_cache_valid = 1;
        g_cache_cw = g_view.content_w;
        g_cache_ch = g_view.content_h;
        g_cache_ox = g_view.off_x;
        g_cache_oy = g_view.off_y;
    }
    return IMG_OK;
}

/* view_render with the mid-render menu: an aborted render opens the
 * menu; Resume re-renders from scratch. */
static int render_with_menu(ImgReader *r, int src_w, int src_h)
{
    int rc = view_render(r, src_w, src_h);
    while (rc == IMG_ERR_ABORTED) {
        if (run_image_menu()) img_exit();
        rc = view_render(r, src_w, src_h);
    }
    return rc;
}

/* Re-layout keeping the visible center (zoom transitions). */
static void view_recenter(int new_zoom)
{
    int32_t cx, cy;
    ImgView tmp;
    img_view_center(&g_view, &cx, &cy);
    g_view.zoom = new_zoom;
    img_view_layout(&tmp, g_view.src_w, g_view.src_h, g_view.stretch,
                    new_zoom, 0, 0, g_fb, MENU_BG);
    g_view.scroll_x = cx - (int32_t)(((int64_t)tmp.content_w * tmp.step_x_q16) / (2 * 65536));
    g_view.scroll_y = cy - (int32_t)(((int64_t)tmp.content_h * tmp.step_y_q16) / (2 * 65536));
}

/* Runs the viewer for the reader's image. Never returns except from
 * an error screen back to the browser (see show_error_and_wait). */
static void run_viewer(ImgReader *r, int from_browser)
{
    ImgInfo info;
    int rc;
    g_from_browser = from_browser;
    g_fit_cache_valid = 0;
    if (r->size > IMG_MAX_FILE_SIZE) {
        show_error_and_wait(IMG_ERR_TOO_LARGE);
        return;
    }
    rc = img_probe(r, &info);
    if (rc == IMG_ERR_TOO_LARGE || rc == IMG_ERR_UNSUPPORTED) {
        show_error_and_wait(rc);
        return;
    }
    if (rc != IMG_OK) {
        show_error_and_wait(rc);
        return;
    }
    memset(&g_view, 0, sizeof(g_view));
    g_view.src_w = info.w;
    g_view.src_h = info.h;
    rc = render_with_menu(r, info.w, info.h);
    if (rc != IMG_OK) {
        show_error_and_wait(rc);
        return;
    }
    {
        uint16_t prev = keys_now();
        for (;;) {
            uint16_t keys, pressed;
            int changed = 0;
            wait_vblank();
            keys = keys_now();
            if (menu_lr_combo(keys, prev)) {
                if (run_image_menu()) img_exit();
                prev = keys_now();
                rc = render_with_menu(r, info.w, info.h);
                if (rc != IMG_OK) { show_error_and_wait(rc); return; }
                continue;
            }
            pressed = (uint16_t)(keys & ~(uint16_t)prev);
            prev = keys;
            if (pressed & KEY_SELECT) {
                g_view.stretch = !g_view.stretch;
                g_view.zoom = 0;
                g_view.scroll_x = 0;
                g_view.scroll_y = 0;
                changed = 1;
            } else if (pressed & KEY_A) {
                int maxz = img_view_max_zoom(info.w, info.h, g_view.stretch);
                if (g_view.zoom < maxz) {
                    view_recenter(g_view.zoom + 1);
                    changed = 1;
                }
            } else if (pressed & KEY_B) {
                if (g_view.zoom > 0) {
                    view_recenter(g_view.zoom - 1);
                    changed = 1;
                }
            } else if (pressed & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN)) {
                int32_t vis_w = (int32_t)(((int64_t)g_view.content_w * g_view.step_x_q16) >> 16);
                int32_t vis_h = (int32_t)(((int64_t)g_view.content_h * g_view.step_y_q16) >> 16);
                int32_t step_x = vis_w / 8, step_y = vis_h / 8;
                if (step_x < 1) step_x = 1;
                if (step_y < 1) step_y = 1;
                if (pressed & KEY_RIGHT) g_view.scroll_x += step_x;
                if (pressed & KEY_LEFT) g_view.scroll_x -= step_x;
                if (pressed & KEY_DOWN) g_view.scroll_y += step_y;
                if (pressed & KEY_UP) g_view.scroll_y -= step_y;
                changed = 1;
            }
            if (changed) {
                rc = render_with_menu(r, info.w, info.h);
                if (rc != IMG_OK) { show_error_and_wait(rc); return; }
            }
        }
    }
}

/* Probe-only check used for the appended path: returns IMG_OK when
 * the appended bytes are a displayable image, the probe error code
 * for recognised-but-unusable matches (too large / unsupported),
 * IMG_ERR_FORMAT when the magic matches nothing (caller falls
 * through to the SD browser). */
static int appended_probe(ImgReader *r)
{
    ImgInfo info;
    int rc;
    if (r->size > IMG_MAX_FILE_SIZE) return IMG_ERR_TOO_LARGE;
    rc = img_probe(r, &info);
    return rc;
}

/* ---------------- SD browser (adapted from gbavid) ---------------- */
#define MAX_ENTRIES 48
typedef struct {
    char name[48];
    char path[128];
    uint64_t size;
} BrowserEntry;

static FATFS g_fs __attribute__((section(".sbss"), aligned(4)));
static BrowserEntry entries[MAX_ENTRIES] __attribute__((section(".sbss"), aligned(4)));
static int entry_count;
static DWORD clmt[1024] __attribute__((section(".sbss"), aligned(4)));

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

static int is_image_name(const char *name)
{
    return ends_with_ci(name, ".jpg") || ends_with_ci(name, ".jpeg") ||
           ends_with_ci(name, ".png") || ends_with_ci(name, ".gif") ||
           ends_with_ci(name, ".bmp");
}

static int name_match_kernel(const char *entry, const char *abi)
{
    if (name_equal_ci(entry, abi)) return 1;
    size_t al = strlen(abi), el = strlen(entry);
    if (al != 31 || el <= 31) return 0;
    const char *aext = 0, *eext = 0;
    for (size_t i = 0; i < al; i++) if (abi[i] == '.') aext = abi + i;
    for (size_t i = 0; i < el; i++) if (entry[i] == '.') eext = entry + i;
    if (!aext || !eext) return 0;
    if (!name_equal_ci(eext, aext)) return 0;
    size_t head = al - (size_t)(aext - abi);
    for (size_t i = 0; i < head; i++) {
        char a = entry[i], b = abi[i];
        if (a >= 'a' && a <= 'z') a -= 32;
        if (b >= 'a' && b <= 'z') b -= 32;
        if (a != b) return 0;
    }
    return 1;
}

static BrowserEntry found_entry __attribute__((section(".sbss"), aligned(4)));
static int scan_budget;
static char scan_queue[24][128] __attribute__((section(".sbss"), aligned(4)));

static int try_direct_paths(const char *name)
{
    static const char *const prefixes[] = {
        "/", "/IMAGES/", "/PHOTOS/", "/PICTURES/", "/DCIM/",
        "/ROMS/", "/MEDIA/",
    };
    for (unsigned i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); i++) {
        char path[128];
        int o = 0;
        for (const char *s = prefixes[i]; *s && o < 120; s++) path[o++] = *s;
        for (const char *s = name; *s && o < 126; s++) path[o++] = *s;
        path[o] = 0;
        FILINFO fno;
        if (f_stat(path, &fno) == FR_OK && !(fno.fattrib & AM_DIR)) {
            int j = 0;
            for (const char *s = name; *s && j < 46; s++) found_entry.name[j++] = *s;
            found_entry.name[j] = 0;
            j = 0;
            for (const char *s = path; *s && j < 126; s++) found_entry.path[j++] = *s;
            found_entry.path[j] = 0;
            found_entry.size = fno.fsize;
            return 1;
        }
    }
    return 0;
}

static int scan_bfs(const char *want)
{
    int qh = 0, qt = 0;
    scan_queue[qt][0] = '/';
    scan_queue[qt][1] = 0;
    qt++;
    for (int depth = 0; depth <= 3; depth++) {
        int level_end = qt;
        while (qh < level_end) {
            const char *dir = scan_queue[qh++];
            fill_rect(8, 84, 224, 10, MENU_BG);
            draw_str(8, 84, dir, TEXT_NORMAL, 1);
            DIR d;
            if (f_opendir(&d, dir) != FR_OK) continue;
            FILINFO fno;
            for (;;) {
                FRESULT fr;
                if (scan_budget-- <= 0) break;
                fr = f_readdir(&d, &fno);
                if (fr != FR_OK || fno.fname[0] == 0) break;
                if (fno.fattrib & AM_DIR) {
                    int is_dot = fno.fname[0] == '.' &&
                                 (fno.fname[1] == 0 || (fno.fname[1] == '.' && fno.fname[2] == 0));
                    int is_system = (depth == 0 && name_equal_ci(fno.fname, "SYSTEM"));
                    if (!is_dot && !is_system && depth < 3 && qt < 24) {
                        char *sub = scan_queue[qt];
                        int o = 0;
                        for (const char *s = dir; *s && o < 120; s++) sub[o++] = *s;
                        if (o && sub[o - 1] != '/') sub[o++] = '/';
                        for (const char *s = fno.fname; *s && o < 126; s++) sub[o++] = *s;
                        sub[o] = 0;
                        if (strlen(sub) < 126) qt++;
                    }
                    continue;
                }
                const char *name = fno.fname;
                if (!is_image_name(name)) continue;
                {
                    size_t dirlen = strlen(dir);
                    size_t need = dirlen + ((dirlen && dir[dirlen - 1] != '/') ? 1u : 0u) + strlen(name);
                    if (need >= 126) continue;
                }
                int is_match = (want && name_match_kernel(name, want));
                if (!is_match && entry_count >= MAX_ENTRIES) continue;
                BrowserEntry *e = is_match ? &found_entry : &entries[entry_count];
                int o = 0;
                for (const char *s = dir; *s && o < 120; s++) e->path[o++] = *s;
                if (o && e->path[o - 1] != '/') e->path[o++] = '/';
                for (const char *s = name; *s && o < 126; s++) e->path[o++] = *s;
                e->path[o] = 0;
                o = 0;
                for (const char *s = name; *s && o < 46; s++) e->name[o++] = *s;
                e->name[o] = 0;
                e->size = fno.fsize;
                if (!is_match) entry_count++;
                else { f_closedir(&d); return 1; }
            }
            f_closedir(&d);
        }
    }
    return 0;
}

static int scan_card(const char *want)
{
    entry_count = 0;
    scan_budget = 200000;
    return scan_bfs(want);
}

static void draw_scanning(void)
{
    fill_rect(0, 0, 240, 160, MENU_BG);
    draw_str(8, 6, "IMAGE", TEXT_NORMAL, 2);
    draw_str(8, 26, "SCANNING SD CARD...", TEXT_NORMAL, 1);
}

static void draw_browser(int sel, int top)
{
    fill_rect(0, 0, 240, 160, MENU_BG);
    draw_str(8, 6, "IMAGE", TEXT_NORMAL, 2);
    draw_str(8, 26, "SELECT IMAGE", TEXT_NORMAL, 1);
    if (entry_count == 0) {
        draw_str(8, 48, "NO IMAGE FILES FOUND", RGB15(31, 18, 18), 1);
        draw_str(8, 60, "PUT IMAGE FILES ON THE CARD", TEXT_NORMAL, 1);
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
    draw_str(8, 150, "A VIEW  B EXIT  L+R MENU", TEXT_NORMAL, 1);
}

/* Viewer never returns on success (menu Exit goes to the kernel);
 * it returns only from an error screen back to this browser. A file
 * that does not probe as an image at all returns 0 here so callers
 * fall back to scanning/the browser (gbavid does the same when its
 * player init fails); too-large/unsupported files still get their
 * error screens inside the viewer. */
static int view_sd_entry(const char *path, int from_browser)
{
    FIL fil;
    ImgReader r;
    ImgInfo info;
    clmt[0] = 1024;
    if (f_open(&fil, path, FA_READ) != FR_OK) {
        if (from_browser) show_error_and_wait(IMG_ERR_IO);
        return 0;
    }
    fil.cltbl = clmt;
    if (f_lseek(&fil, CREATE_LINKMAP) != FR_OK) fil.cltbl = NULL;
    img_reader_init_fil(&r, &fil, (uint32_t)f_size(&fil));
    if (r.size <= IMG_MAX_FILE_SIZE &&
        img_probe(&r, &info) == IMG_ERR_FORMAT) {
        f_close(&fil);
        return 0;
    }
    run_viewer(&r, from_browser);
    f_close(&fil);
    return 1;
}

/* Browser loop; returns only via img_exit(). */
static void run_browser(void)
{
    int sel = 0, top = 0;
    uint16_t prev = keys_now();
    draw_browser(sel, top);
    for (;;) {
        wait_vblank();
        uint16_t keys = keys_now();
        uint16_t pressed = keys & ~(uint16_t)prev;
        if (menu_lr_combo(keys, prev)) {
            if (run_image_menu()) img_exit();
            prev = keys_now();
            draw_browser(sel, top);
            continue;
        }
        prev = keys;
        if (pressed & KEY_B) img_exit();
        if (pressed & KEY_UP) { if (sel > 0) sel--; }
        else if (pressed & KEY_DOWN) { if (sel < entry_count - 1) sel++; }
        else if (pressed & KEY_L) { sel -= 11; if (sel < 0) sel = 0; }
        else if (pressed & KEY_R) { sel += 11; if (sel >= entry_count) sel = entry_count - 1; if (sel < 0) sel = 0; }
        else if ((pressed & KEY_A) && entry_count > 0) {
            view_sd_entry(entries[sel].path, 1);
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
    char abi_file[40];
    char abi_path[96];
    abi_file[0] = 0;
    abi_path[0] = 0;

    REG_DISPCNT = 0x0403; /* Mode 3 + BG2 */
    REG_SOUNDCNT_X = 0;
    REG_SOUNDCNT_L = 0;
    REG_SOUNDCNT_H = 0;
    memset((void *)VRAM_FB, 0, 240 * 160 * 2);

    {
        const volatile uint32_t *abi = (const volatile uint32_t *)0x0203FBF8;
        if (abi[2] == 0xFAB0BABE && abi[3] == 2) {
            const volatile char *s = (const volatile char *)(abi + 4);
            char buf[80];
            int i;
            for (i = 0; i < 80; i++) buf[i] = s[i];
            const char *p = buf;
            while (p < buf + 79 && *p) p++;
            if (p < buf + 79) p++;
            const char *base = p;
            const char *q = p;
            while (q < buf + 79 && *q) {
                if (*q == '/' || *q == '\\') base = q + 1;
                q++;
            }
            int o = 0;
            while (base[o] && o < 39) { abi_file[o] = base[o]; o++; }
            abi_file[o] = 0;
            /* Third string (newer kernels): the file's full path. */
            if (q < buf + 79) {
                const char *full = q + 1;
                o = 0;
                while (full[o] && o < 95) {
                    char ch = full[o];
                    abi_path[o] = (ch == '\\') ? '/' : ch;
                    o++;
                }
                abi_path[o] = 0;
            }
        }
    }

    /* Appended-file launch: recognised images (and recognised-but-
     * unusable ones, for their error screens) display immediately;
     * anything else falls through to the SD browser. */
    {
        const volatile uint32_t *abi = (const volatile uint32_t *)0x0203FBF8;
        uint32_t size = abi[0], addr = abi[1];
        if (size >= 8 && (addr & 3) == 0 &&
            addr >= 0x08000000 && (uint64_t)addr + size <= 0x08e00000) {
            ImgReader r;
            int prc;
            img_reader_init_mem(&r, (const uint8_t *)(uintptr_t)addr, size);
            prc = appended_probe(&r);
            if (prc == IMG_OK || prc == IMG_ERR_TOO_LARGE ||
                prc == IMG_ERR_UNSUPPORTED) {
                run_viewer(&r, 0);
                img_exit();
            }
        }
    }

    /* SD path (oversize files + own browser): gbaSD cart detection
     * + FatFs, same flow as gbavid. */
    if (cart_sd_init() == 0 && f_mount(&g_fs, "", 0) == FR_OK) {
        /* Kernel passed the selected file's full path (oversize
         * plugin-only launch): open it directly, no scanning. */
        if (abi_path[0] && is_image_name(abi_file)) {
            view_sd_entry(abi_path, 0);
            /* The viewer exits to the kernel from here (menu Exit or
             * an error screen's B); it does not return on success. */
        }
        draw_scanning();
        entry_count = 0;
        int found = 0;
        if (abi_file[0] && is_image_name(abi_file))
            found = try_direct_paths(abi_file);
        if (!found) found = scan_card(abi_file[0] ? abi_file : NULL);
        if (found) {
            view_sd_entry(found_entry.path, 0);
            draw_scanning();
            scan_card(NULL);
        }
        if (!found && entry_count == 1)
            view_sd_entry(entries[0].path, 1);
        run_browser();
    }

    fill_rect(0, 0, 240, 160, RGB15(0, 0, 0));
    draw_str(48, 70, "NO SD CARD", RGB15(31, 18, 18), 2);
    draw_str(56, 92, "B TO EXIT", TEXT_NORMAL, 1);
    {
        uint16_t prev = keys_now();
        for (;;) {
            wait_vblank();
            uint16_t keys = keys_now();
            if ((keys & ~prev) & KEY_B) img_exit();
            prev = keys;
        }
    }
    return 0;
}

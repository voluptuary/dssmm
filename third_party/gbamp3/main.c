/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Original project: GBAmp3 (voluptuary/pogo.gba; GPL-2.0-or-later;
 * decoder notices are in helix/LICENSE). DSSMM modification: PogoShell
 * integration and card-specific playback adaptations. Date: 2026-12-18. */
/* gbamp3: MP3 player plugin for DSSMM (PogoShell) kernels.
 * Skeleton adapted from gbavid/plugin/main.c in this repository (PocketNES
 * 8x8 font/menu helpers, DirectSound DMA ring pacing, FatFs/gbaSD SD
 * streaming, ABI selected-file handling and DSSMM kernel-exit paths);
 * browser-to-player flow, ID3 metadata and media controls are original
 * code for this repository. Modified in this repository; see Git history
 * for details. MP3 decoding: vendored fixed-point Helix decoder
 * (helix/, Lefucjusz wrapper over libhelix; GPL-3.0, see helix/LICENSE).
 * Includes DSSMM-local fixes adopted upstream 2026-12-15 (overflow-safe
 * ID3 frame clamp, first-failure skip status, checked Xing seek restore). */
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <math.h>
#include "ff.h"
#include "diskio.h"
#include "cart_io.h"
#include "font8x8n.h"

#include "helix_mp3.h"
/* Album art is displayed only from the small BMP thumbnail the
 * GBAmp3 Re-encoder embeds (APIC image/bmp): instant decode, no
 * entropy coding, no big buffers. Files without it show no art. */

#ifndef GBAMP3_VERSION_STRING
#define GBAMP3_VERSION_STRING "1.0.10"
#endif

#define REG_DISPCNT   (*(volatile uint16_t *)0x04000000)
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
#define REG_TM2CNT_L   (*(volatile uint16_t *)0x04000108)
#define REG_TM2CNT_H   (*(volatile uint16_t *)0x0400010A)
#define REG_TM3CNT_L   (*(volatile uint16_t *)0x0400010C)
#define REG_TM3CNT_H   (*(volatile uint16_t *)0x0400010E)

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
#define TEXT_NORMAL RGB15(31, 31, 31)
#define TEXT_HILITE RGB15(23, 31, 31)
#define MENU_BG     RGB15(1, 2, 6)

/* Freestanding memory/string helpers (same pattern as gbavid plugin). */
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
void *memmove(void *dst, const void *src, size_t n)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    if (d < s) return memcpy(dst, src, n);
    while (n--) d[n] = s[n];
    return dst;
}
void *memset(void *dst, int c, size_t n)
{
    uint8_t *d = (uint8_t *)dst;
    uint8_t v = (uint8_t)c;
    if (n >= 4 && (((uintptr_t)d & 3) == 0)) {
        uint32_t w = (uint32_t)v * 0x01010101u;
        while (n >= 4) { *(uint32_t *)d = w; d += 4; n -= 4; }
    }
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
static int strcmp_n(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}
static void str_copy(char *dst, const char *src, int cap)
{
    int i = 0;
    if (cap <= 0) return;
    while (src[i] && i < cap - 1) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}
static void str_append(char *dst, int cap, const char *src)
{
    int o = (int)strlen(dst);
    int i = 0;
    while (src[i] && o < cap - 1) dst[o++] = src[i++];
    dst[o] = 0;
}

/* ---------------- drawing (PocketNES font, gbavid pattern) ---------------- */
static void wait_vblank(void)
{
    while (REG_VCOUNT >= 160) {}
    while (REG_VCOUNT < 160) {}
}
static uint16_t keys_now(void) { return (uint16_t)(~REG_KEYINPUT & 0x03FF); }

/* Polling key latch: the player loop can go several vblanks without
 * reaching its key check (decode bursts: one 1152-sample chunk is
 * ~90 ms of decode on a 16 kHz file at high load), so a tap that
 * starts and ends between loop polls was silently dropped -- buttons
 * felt like they needed repeat presses. key_poll() samples the keys
 * and accumulates press edges; it is called between decode chunks
 * and from hx_read (the decoder's file-read callback, several times
 * per frame decode), shrinking the blind window to the gaps between
 * decoder input reads. Loops consume the accumulated edges each
 * iteration (ORed with the polled edge) and reset the latch on
 * screen transitions so menu-time presses cannot leak elsewhere. */
static uint16_t key_poll_prev;
static uint16_t key_edge_acc;
static void key_poll(void)
{
    uint16_t cur = keys_now();
    key_edge_acc |= (uint16_t)(cur & ~key_poll_prev);
    key_poll_prev = cur;
}
static uint16_t take_key_edges(void)
{
    uint16_t e = key_edge_acc;
    key_edge_acc = 0;
    return e;
}
static void key_poll_reset(void)
{
    key_poll_prev = keys_now();
    key_edge_acc = 0;
}

static void fill_rect(int x, int y, int w, int h, uint16_t color)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > 240) w = 240 - x;
    if (y + h > 160) h = 160 - y;
    if (w <= 0 || h <= 0) return;
    uint32_t color2 = ((uint32_t)color << 16) | color;
    for (int ry = y; ry < y + h; ry++) {
        uint16_t *row = &VRAM_FB[ry * 240 + x];
        int n = w;
        if ((uintptr_t)row & 2) { *row++ = color; n--; }
        while (n >= 2) { *(uint32_t *)row = color2; row += 2; n -= 2; }
        if (n) *row = color;
    }
}

static uint16_t shade15(uint16_t c, unsigned n)
{
    static const uint8_t ramp[16] = {
        0, 0, 15, 18, 22, 25, 28, 30, 31, 31, 31, 31, 31, 31, 31, 31
    };
    unsigned k = ramp[n & 15];
    /* (v * k * 2115) >> 16 == (v * k) / 31 exactly for v,k in 0..31
     * (exhaustively verified); avoids three software divides per pixel. */
    return RGB15((((c & 31) * k * 2115u) >> 16),
                 ((((c >> 5) & 31) * k * 2115u) >> 16),
                 ((((c >> 10) & 31) * k * 2115u) >> 16));
}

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
    uint16_t pal[16];
    for (int i = 1; i < 16; i++) pal[i] = shade15(fg, (unsigned)i);
    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 8; col++) {
            unsigned nib = (glyph[row * 4 + (col >> 1)] >> (4 * (col & 1))) & 0xFu;
            if (nib)
                fill_rect(x + col * scale, y + row * scale, scale, scale, pal[nib]);
        }
    }
}
static void draw_str(int x, int y, const char *s, uint16_t fg, int scale)
{
    while (*s) {
        if (x < 240) draw_char(x, y, *s, fg, scale);
        s++;
        x += 8 * scale;
    }
}
static int str_width_px(const char *s) { return (int)strlen(s) * 8; }
static void draw_str_right(int right_x, int y, const char *s, uint16_t fg)
{
    draw_str(right_x - str_width_px(s), y, s, fg, 1);
}

/* ---------------- PocketNES-style menu helpers ---------------- */
static void menu_bottom(void)
{
    const char *s = "GBAmp3 v" GBAMP3_VERSION_STRING;
    int len = (int)strlen(s);
    draw_str((240 - len * 8) / 2, 152, s, TEXT_NORMAL, 1);
}
static void menu_frame(const char *title)
{
    fill_rect(0, 0, 240, 160, MENU_BG);
    if (title) draw_str(8, 6, title, TEXT_NORMAL, 1);
    menu_bottom();
}
#define MENU_CACHE_LINES 16
static char menu_linecache[MENU_CACHE_LINES][40] __attribute__((section(".sbss")));
static uint8_t menu_linecache_sel[MENU_CACHE_LINES];
static uint8_t menu_linecache_ok[MENU_CACHE_LINES];
static void menu_lines_invalidate(void)
{
    for (int i = 0; i < MENU_CACHE_LINES; i++) menu_linecache_ok[i] = 0;
}
/* Standardized list line: '*' marker in column 0 when selected, text at
 * x=8, light-blue selected / gray normal, no selection bar. Cached so
 * navigation repaints only changed lines. clear_w limits the background
 * wipe so the player's controls list cannot erase the album art that
 * shares its scanlines on the right. */
static void menu_line_w(int idx, int y, const char *s, int sel, int clear_w)
{
    if (idx < 0 || idx >= MENU_CACHE_LINES) idx = MENU_CACHE_LINES - 1;
    if (menu_linecache_ok[idx] && menu_linecache_sel[idx] == (uint8_t)sel &&
        strcmp_n(menu_linecache[idx], s) == 0)
        return;
    fill_rect(0, y - 2, clear_w, 11, MENU_BG);
    if (sel) draw_str(0, y, "*", TEXT_HILITE, 1);
    draw_str(8, y, s, sel ? TEXT_HILITE : TEXT_NORMAL, 1);
    str_copy(menu_linecache[idx], s, 40);
    menu_linecache_sel[idx] = (uint8_t)sel;
    menu_linecache_ok[idx] = 1;
}
static void menu_line(int idx, int y, const char *s, int sel)
{
    menu_line_w(idx, y, s, sel, 240);
}
static int menu_lr_combo(uint16_t keys, uint16_t prev)
{
    return ((keys & (KEY_L | KEY_R)) == (KEY_L | KEY_R)) &&
           ((prev & (KEY_L | KEY_R)) != (KEY_L | KEY_R));
}
static void fmt_mmss(char *out, int cap, uint32_t sec)
{
    char tmp[16];
    uint32_t m = sec / 60, s = sec % 60;
    int n = 0, o = 0;
    if (m == 0) tmp[n++] = '0';
    while (m && n < 10) { tmp[n++] = (char)('0' + m % 10); m /= 10; }
    while (n > 0 && o < cap - 1) out[o++] = tmp[--n];
    if (o < cap - 1) out[o++] = ':';
    if (o < cap - 1) out[o++] = (char)('0' + s / 10);
    if (o < cap - 1) out[o++] = (char)('0' + s % 10);
    out[o] = 0;
}
static void fmt_u32(char *out, int cap, uint32_t v)
{
    char rev[12];
    int n = 0, o = 0;
    if (v == 0) rev[n++] = '0';
    while (v) { rev[n++] = (char)('0' + v % 10); v /= 10; }
    while (n > 0 && o < cap - 1) out[o++] = rev[--n];
    out[o] = 0;
}

/* ---------------- settings / state ---------------- */
static int opt_auto_next = 1;    /* Other Settings: advance on track end */
static int opt_volume = 80;      /* percent, player Volume control */

static void gbamp3_exit(void);
static void stop_audio(void)
{
    REG_DMA1CNT = 0;
    REG_TM0CNT_H = 0;
    REG_TM1CNT_H = 0;
    REG_SOUNDCNT_H = 0;
}

/* ---------------- ID3 metadata ---------------- */
typedef struct {
    char title[64];
    char artist[64];
    char album[64];
    char year[8];
    char genre[24];
} Meta;

/* Transliterate a Latin letter codepoint to ASCII base letter(s)
 * (ñ->n, ë->e, Æ->AE, Œ->OE, ß->ss, Þ->TH, ...). Writes 1-2 chars
 * into out2 and returns the count, or 0 when unmapped. */
static int translit_cp(uint32_t cp, char *out2)
{
    char up = 0;
    const char *pair = NULL;
    if (cp >= 0xC0 && cp <= 0xC5) up = 'A';
    else if (cp == 0xC6) pair = "AE";
    else if (cp == 0xC7) up = 'C';
    else if (cp >= 0xC8 && cp <= 0xCB) up = 'E';
    else if (cp >= 0xCC && cp <= 0xCF) up = 'I';
    else if (cp == 0xD0) up = 'D';
    else if (cp == 0xD1) up = 'N';
    else if ((cp >= 0xD2 && cp <= 0xD6) || cp == 0xD8) up = 'O';
    else if (cp >= 0xD9 && cp <= 0xDC) up = 'U';
    else if (cp == 0xDD) up = 'Y';
    else if (cp == 0xDE) pair = "TH";
    else if (cp == 0xDF) pair = "ss";
    else if (cp >= 0xE0 && cp <= 0xE5) up = 'a';
    else if (cp == 0xE6) pair = "ae";
    else if (cp == 0xE7) up = 'c';
    else if (cp >= 0xE8 && cp <= 0xEB) up = 'e';
    else if (cp >= 0xEC && cp <= 0xEF) up = 'i';
    else if (cp == 0xF0) up = 'd';
    else if (cp == 0xF1) up = 'n';
    else if ((cp >= 0xF2 && cp <= 0xF6) || cp == 0xF8) up = 'o';
    else if (cp >= 0xF9 && cp <= 0xFC) up = 'u';
    else if (cp == 0xFD || cp == 0xFF) up = 'y';
    else if (cp == 0xFE) pair = "th";
    else if (cp == 0x130) up = 'I';
    else if (cp == 0x131) up = 'i';
    else if (cp == 0x132) pair = "IJ";
    else if (cp == 0x133) pair = "ij";
    else if (cp == 0x138) up = 'k';
    else if (cp == 0x149) up = 'n';
    else if (cp == 0x152) pair = "OE";
    else if (cp == 0x153) pair = "oe";
    else if (cp == 0x17F) up = 's';
    else if (cp == 0x192) up = 'f';
    else if (cp >= 0x100 && cp <= 0x17E) {
        static const struct { uint16_t lo, hi; char base; } ranges[] = {
            {0x100, 0x105, 'A'}, {0x106, 0x10D, 'C'}, {0x10E, 0x111, 'D'},
            {0x112, 0x11B, 'E'}, {0x11C, 0x123, 'G'}, {0x124, 0x127, 'H'},
            {0x128, 0x12F, 'I'}, {0x134, 0x137, 'J'}, {0x139, 0x142, 'L'},
            {0x143, 0x14B, 'N'}, {0x14C, 0x151, 'O'}, {0x154, 0x159, 'R'},
            {0x15A, 0x161, 'S'}, {0x162, 0x167, 'T'}, {0x168, 0x173, 'U'},
            {0x174, 0x175, 'W'}, {0x176, 0x178, 'Y'}, {0x179, 0x17E, 'Z'},
        };
        size_t q;
        for (q = 0; q < sizeof(ranges) / sizeof(ranges[0]); q++) {
            if (cp >= ranges[q].lo && cp <= ranges[q].hi) {
                char b = ranges[q].base;
                up = (cp & 1) ? (char)(b - 'A' + 'a') : b;
                break;
            }
        }
    }
    if (pair) { out2[0] = pair[0]; out2[1] = pair[1]; return 2; }
    if (up) { out2[0] = up; return 1; }
    return 0;
}

/* Sanitize a byte string for the ASCII-only font: UTF-8 sequences and
 * Latin-1 bytes are decoded to codepoints and transliterated to their
 * base letters (unmapped -> '?'). src/dst may overlap via tmp use by
 * callers (dst must not alias src here). */
static void sanitize_to_ascii(char *dst, size_t dstcap, const char *src)
{
    const unsigned char *s = (const unsigned char *)src;
    size_t o = 0, i = 0, len = strlen(src);
    if (!dstcap) return;
    while (s[i] && o + 1 < dstcap) {
        unsigned char c = s[i];
        uint32_t cp;
        int adv;
        char tmp2[2];
        int n;
        if (c < 0x80) {
            dst[o++] = (c >= 32 && c < 127) ? (char)c : (c == '\t' ? ' ' : '?');
            i++;
            continue;
        }
        if (c >= 0xC2 && c <= 0xDF && i + 1 < len && (s[i + 1] & 0xC0) == 0x80) {
            cp = ((uint32_t)(c & 0x1F) << 6) | (s[i + 1] & 0x3F);
            adv = 2;
        } else if (c >= 0xE0 && c <= 0xEF && i + 2 < len &&
                   (s[i + 1] & 0xC0) == 0x80 && (s[i + 2] & 0xC0) == 0x80) {
            cp = ((uint32_t)(c & 0x0F) << 12) | ((uint32_t)(s[i + 1] & 0x3F) << 6) |
                 (s[i + 2] & 0x3F);
            adv = 3;
        } else if (c >= 0xF0 && c <= 0xF4 && i + 3 < len &&
                   (s[i + 1] & 0xC0) == 0x80 && (s[i + 2] & 0xC0) == 0x80 &&
                   (s[i + 3] & 0xC0) == 0x80) {
            cp = ((uint32_t)(c & 0x07) << 18) | ((uint32_t)(s[i + 1] & 0x3F) << 12) |
                 ((uint32_t)(s[i + 2] & 0x3F) << 6) | (s[i + 3] & 0x3F);
            adv = 4;
        } else {
            cp = c;   /* Latin-1 byte */
            adv = 1;
        }
        if (cp < 128) {
            if (o + 1 < dstcap) dst[o++] = (char)cp;
        } else if ((n = translit_cp(cp, tmp2)) > 0) {
            int q;
            for (q = 0; q < n && o + 1 < dstcap; q++) dst[o++] = tmp2[q];
        } else if (o + 1 < dstcap) {
            dst[o++] = '?';
        }
        i += adv;
    }
    dst[o] = 0;
}

/* Decode an ID3v2 text frame body (first byte = encoding) to ASCII. */
static void id3_text_decode(const uint8_t *p, uint32_t len, char *out, int cap)
{
    int o = 0;
    if (len == 0 || cap <= 1) { if (cap > 0) out[0] = 0; return; }
    uint8_t enc = p[0];
    p++; len--;
    if (enc == 1 || enc == 2) { /* UTF-16 with/without BOM */
        int be = (enc == 2);
        if (enc == 1 && len >= 2) {
            if (p[0] == 0xFF && p[1] == 0xFE) be = 0;
            else if (p[0] == 0xFE && p[1] == 0xFF) be = 1;
            p += 2; len -= 2;
        }
        for (uint32_t i = 0; i + 1 < len && o < cap - 1; i += 2) {
            uint32_t u = be ? ((p[i] << 8) | p[i + 1]) : (p[i] | (p[i + 1] << 8));
            char tmp2[2];
            int n;
            if (u == 0) break;
            if (u >= 0xD800 && u <= 0xDBFF && i + 3 < len) {
                uint32_t u2 = be ? ((p[i + 2] << 8) | p[i + 3]) : (p[i + 2] | (p[i + 3] << 8));
                if (u2 >= 0xDC00 && u2 <= 0xDFFF) {
                    out[o++] = '?';   /* astral plane: single replacement */
                    i += 2;
                    continue;
                }
            }
            if (u >= 32 && u < 127) {
                out[o++] = (char)u;
            } else if (u >= 127 && (n = translit_cp(u, tmp2)) > 0) {
                int q;
                for (q = 0; q < n && o < cap - 1; q++) out[o++] = tmp2[q];
            } else if (o < cap - 1) {
                out[o++] = '?';
            }
        }
    } else { /* Latin-1 (0) or UTF-8 (3): transliterate to ASCII */
        uint32_t i = 0;
        while (i < len && o < cap - 1) {
            uint8_t c = p[i];
            uint32_t cp;
            int adv;
            char tmp2[2];
            int n;
            if (c == 0) break;
            if (enc == 3 && c >= 0xC2 && c <= 0xDF && i + 1 < len && (p[i + 1] & 0xC0) == 0x80) {
                cp = ((uint32_t)(c & 0x1F) << 6) | (p[i + 1] & 0x3F);
                adv = 2;
            } else if (enc == 3 && c >= 0xE0 && c <= 0xEF && i + 2 < len &&
                       (p[i + 1] & 0xC0) == 0x80 && (p[i + 2] & 0xC0) == 0x80) {
                cp = ((uint32_t)(c & 0x0F) << 12) | ((uint32_t)(p[i + 1] & 0x3F) << 6) |
                     (p[i + 2] & 0x3F);
                adv = 3;
            } else if (enc == 3 && c >= 0xF0 && c <= 0xF4 && i + 3 < len &&
                       (p[i + 1] & 0xC0) == 0x80 && (p[i + 2] & 0xC0) == 0x80 &&
                       (p[i + 3] & 0xC0) == 0x80) {
                cp = ((uint32_t)(c & 0x07) << 18) | ((uint32_t)(p[i + 1] & 0x3F) << 12) |
                     ((uint32_t)(p[i + 2] & 0x3F) << 6) | (p[i + 3] & 0x3F);
                adv = 4;
            } else {
                cp = c;
                adv = 1;
            }
            if (cp >= 32 && cp < 127) {
                out[o++] = (char)cp;
            } else if (cp >= 127 && (n = translit_cp(cp, tmp2)) > 0) {
                int q;
                for (q = 0; q < n && o < cap - 1; q++) out[o++] = tmp2[q];
            } else if (o < cap - 1) {
                out[o++] = '?';
            }
            i += (uint32_t)adv;
        }
    }
    out[o] = 0;
    while (o > 0 && out[o - 1] == ' ') out[--o] = 0;
    /* Trim trailing NUL-pad artifacts already handled by breaks. */
}
static const char *const id3_genres[] = {
    "Blues","Classic Rock","Country","Dance","Disco","Funk","Grunge",
    "Hip-Hop","Jazz","Metal","New Age","Oldies","Other","Pop","R&B",
    "Rap","Reggae","Rock","Techno","Industrial",
};
static void id3_genre_name(const char *raw, char *out, int cap)
{
    out[0] = 0;
    if (!raw[0]) return;
    /* "(17)" or "17" numeric reference (ID3v1 genre index). */
    const char *s = raw;
    if (*s == '(') s++;
    char num[8];
    int n = 0;
    while (*s >= '0' && *s <= '9' && n < 7) num[n++] = *s++;
    num[n] = 0;
    if (n > 0 && (*s == 0 || *s == ')')) {
        int idx = 0;
        for (int i = 0; num[i]; i++) idx = idx * 10 + (num[i] - '0');
        if (idx >= 0 && idx < (int)(sizeof(id3_genres) / sizeof(id3_genres[0])))
            str_copy(out, id3_genres[idx], cap);
        return;
    }
    str_copy(out, raw, cap);
}
/* Minimal ID3v1 genre byte -> name (same small table). */
static void id3v1_genre_name(uint8_t g, char *out, int cap)
{
    out[0] = 0;
    if (g == 255) return;
    if (g < (int)(sizeof(id3_genres) / sizeof(id3_genres[0])))
        str_copy(out, id3_genres[g], cap);
    else {
        str_copy(out, "Genre ", cap);
        char tmp[8];
        fmt_u32(tmp, sizeof(tmp), g);
        str_append(out, cap, tmp);
    }
}

/* ---------------- browser entries ---------------- */
#define MAX_ENTRIES 64
#define PATH_CAP 128
typedef struct {
    char name[48];
    char path[PATH_CAP];
    uint64_t size;
} BrowserEntry;

static FATFS g_fs __attribute__((section(".sbss")));
static BrowserEntry entries[MAX_ENTRIES] __attribute__((section(".sbss")));
static int entry_count;
static char cur_dir[PATH_CAP] __attribute__((section(".sbss")));
static char browser_status[40] __attribute__((section(".sbss")));

/* ---------------- loading indicator ---------------- */
/* Shown from the first SD access until the browser is ready. Directory
 * searches on big cards can run for a long time with nothing on screen
 * (the initial black frame looked like a hang). loading_anim() is called
 * from the scan loops and redraws only every LOAD_ANIM_STEPS calls, so
 * the indicator never dominates the scan cost. */
#define LOAD_ANIM_STEPS 24
static uint8_t load_anim_count;
static uint8_t load_spin;
static char load_dir_shown[PATH_CAP] __attribute__((section(".sbss")));
static int load_dir_valid;

static void loading_screen(void)
{
    fill_rect(0, 0, 240, 160, MENU_BG);
    draw_str(72, 44, "GBAmp3", TEXT_NORMAL, 2);
    draw_str(92, 84, "LOADING", TEXT_NORMAL, 1);
}

/* Spinner drawn as explicit strokes: the reduced font has no
 * backslash glyph (its tile renders '$'), so the fourth frame is
 * drawn directly. 16x16 cell, 2px strokes; frames '-', '\', '|', '/'. */
static void draw_spinner(int x, int y, int frame, uint16_t fg)
{
    int i;
    switch (frame & 3) {
    case 0: /* '-' */
        fill_rect(x, y + 6, 16, 4, fg);
        break;
    case 1: /* '\' */
        for (i = 0; i < 8; i++) {
            fill_rect(x + i * 2, y + i * 2, 2, 2, fg);
            if (i < 7) fill_rect(x + i * 2, y + i * 2 + 2, 2, 2, fg);
        }
        break;
    case 2: /* '|' */
        fill_rect(x + 6, y, 4, 16, fg);
        break;
    default: /* '/' */
        for (i = 0; i < 8; i++) {
            fill_rect(x + i * 2, y + 14 - i * 2, 2, 2, fg);
            if (i < 7) fill_rect(x + i * 2, y + 12 - i * 2, 2, 2, fg);
        }
        break;
    }
}

static void loading_anim(const char *dir)
{
    if (++load_anim_count < LOAD_ANIM_STEPS) return;
    load_anim_count = 0;
    load_spin = (uint8_t)((load_spin + 1) & 3);
    fill_rect(112, 107, 16, 16, MENU_BG);
    draw_spinner(112, 107, load_spin, TEXT_HILITE);
    if (dir && (!load_dir_valid || strcmp_n(dir, load_dir_shown) != 0)) {
        char tmp[30];
        sanitize_to_ascii(tmp, sizeof(tmp), dir);
        fill_rect(0, 136, 240, 11, MENU_BG);
        draw_str(8, 138, tmp, TEXT_NORMAL, 1);
        str_copy(load_dir_shown, dir, sizeof(load_dir_shown));
        load_dir_valid = 1;
    }
}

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
/* Match a directory entry against the wanted filename from the kernel ABI.
 * Kernels truncate the filename string (historically to 31 bytes; issue #2),
 * so a truncated want can be a pure prefix of the real name, or the real
 * prefix with ".mp3" kept ("head+ext" truncation). Accept those only when
 * the shared prefix is long enough to be specific (>= 8 chars). */
static int name_matches_want(const char *fname, const char *want)
{
    if (!want[0]) return 0;
    if (name_equal_ci(fname, want)) return 1;
    int wl = (int)strlen(want);
    if (wl >= 4 && ends_with_ci(want, ".mp3")) wl -= 4;
    if (wl < 8) return 0;
    for (int i = 0; i < wl; i++) {
        char ca = fname[i], cb = want[i];
        if (!ca) return 0;
        if (ca >= 'a' && ca <= 'z') ca -= 32;
        if (cb >= 'a' && cb <= 'z') cb -= 32;
        if (ca != cb) return 0;
    }
    return 1;
}
/* Scan one directory for .mp3 files into entries[] (sorted by name).
 * Returns count added. dir must be "/..." form (leading slash). */
static int scan_dir(const char *dir)
{
    DIR d;
    entry_count = 0;
    if (f_opendir(&d, dir) != FR_OK) return 0;
    FILINFO fno;
    for (;;) {
        loading_anim(dir);
        FRESULT fr = f_readdir(&d, &fno);
        if (fr != FR_OK || fno.fname[0] == 0) break;
        if (fno.fattrib & AM_DIR) continue;
        if (!ends_with_ci(fno.fname, ".mp3")) continue;
        if (entry_count >= MAX_ENTRIES) continue;
        BrowserEntry *e = &entries[entry_count];
        char path[PATH_CAP];
        int o = 0;
        const char *s = dir;
        while (*s && o < PATH_CAP - 2) path[o++] = *s++;
        if (*s) continue; /* directory path does not fit */
        if (o == 0 || path[o - 1] != '/') path[o++] = '/';
        s = fno.fname;
        while (*s && o < PATH_CAP - 1) path[o++] = *s++;
        path[o] = 0;
        if (*s) continue; /* name would be truncated */
        str_copy(e->name, fno.fname, sizeof(e->name));
        str_copy(e->path, path, sizeof(e->path));
        e->size = fno.fsize;
        entry_count++;
    }
    f_closedir(&d);
    /* Insertion sort by name (case-insensitive-ish via byte order fine). */
    for (int i = 1; i < entry_count; i++) {
        BrowserEntry tmp = entries[i];
        int j = i - 1;
        while (j >= 0 && strcmp_n(entries[j].name, tmp.name) > 0) {
            entries[j + 1] = entries[j];
            j--;
        }
        entries[j + 1] = tmp;
    }
    str_copy(cur_dir, dir, sizeof(cur_dir));
    return entry_count;
}

/* Check one directory for the wanted file (or any .mp3 when want is
 * empty) without staging it. Used only when the kernel passed no path,
 * so the selected file's directory is unknown. */
static int dir_has_mp3(const char *dir, const char *want)
{
    DIR d;
    FILINFO fno;
    if (f_opendir(&d, dir) != FR_OK) return 0;
    for (;;) {
        loading_anim(dir);
        FRESULT fr = f_readdir(&d, &fno);
        if (fr != FR_OK || fno.fname[0] == 0) break;
        if (fno.fattrib & AM_DIR) continue;
        if (!ends_with_ci(fno.fname, ".mp3")) continue;
        if (!want[0] || name_matches_want(fno.fname, want)) { f_closedir(&d); return 1; }
    }
    f_closedir(&d);
    return 0;
}

/* ---------------- MP3 player ---------------- */
#define AUDIO_RING_PERIOD 65536u
#define AUDIO_MIRROR_SIZE 8192u
#define INBUF_SIZE        65536u
#define PCM_FRAME_MAX     (1152*2)

static int8_t audio_ring[AUDIO_RING_PERIOD + AUDIO_MIRROR_SIZE]
    __attribute__((section(".sbss"), aligned(16)));
static uint8_t inbuf[INBUF_SIZE] __attribute__((section(".sbss"), aligned(4)));
static int16_t pcm_frame[PCM_FRAME_MAX] __attribute__((section(".sbss"), aligned(4)));

/* Album art: scaled RGB555 cache (box right of the controls list,
 * below the progress bar, above the bottom line). */
#define ART_BOX_W 64
#define ART_BOX_H 60
#define ART_X1 232          /* right-justified edge */
#define ART_Y0 88
#define ART_MAX_LEN (8u * 1024u * 1024u)
static uint16_t art_scaled[ART_BOX_W * ART_BOX_H]
    __attribute__((section(".sbss"), aligned(4)));

typedef struct {
    FIL fil;
    int open;
    uint64_t fsize;
    uint32_t audio_start;      /* first MP3 frame byte (after ID3v2) */
    int has_id3v1;
    Meta meta;
    uint32_t art_off;       /* BMP thumbnail offset in file (streamed) */
    uint32_t art_len;         /* BMP thumbnail length, 0 = none captured */
    int art_has;
    uint16_t art_w, art_h;  /* scaled dimensions in art_scaled */
    helix_mp3_t hx;
    int hx_open;
    int dec_eof;
    uint32_t rate;
    int channels;
    int kbps;
    uint32_t br_sum;           /* decoded-frame bitrate sum (bps) */
    uint32_t br_count;         /* decoded frames sampled for average */
    uint32_t duration_sec;     /* estimated, 0 = unknown */
    /* ring / playback counters (ring coordinates restart on seek) */
    uint32_t write_head;       /* mono samples written to ring */
    uint32_t dma_base;
    uint32_t samples_played;   /* TM1-derived since ring (re)start */
    uint16_t prev_tm1;
    uint64_t base_sample;      /* display elapsed offset (seek target) */
    uint64_t decoded_total;    /* all samples decoded since load (seek ratio) */
    uint64_t meter_session_samples; /* decoded_total at meter start (load/seek baseline) */
    int playing;
    int ended;
    uint16_t tm0_reload;
    /* decode-load measurement (TM2/TM3 free-run at 16.7 MHz) */
    uint64_t decode_cycles;
    uint16_t meter_prev;
    uint32_t load_permille;
} Mp3;

static Mp3 mp3 __attribute__((section(".sbss")));

/* Decode-load meter: TM3 free-run at 1024-cycle prescaler (single timer;
 * deltas of <67M cycles per decode call are exact). */
static uint16_t meter_now(void) { return REG_TM3CNT_L; }
static void load_meter_start(void)
{
    REG_TM3CNT_H = 0;
    REG_TM3CNT_L = 0;
    REG_TM3CNT_H = 0x0083; /* enable, prescaler 1024 */
    mp3.decode_cycles = 0;
    mp3.meter_session_samples = mp3.decoded_total; /* meter baseline (load) */
    mp3.meter_prev = meter_now();
    mp3.load_permille = 0;
}
static void load_meter_update(uint64_t decoded_samples)
{
    /* Measure load on samples/cycles decoded since meter start (load or
     * seek), not on the absolute decoded_total which would include
     * pre-seek samples and read roughly half-true right after a seek. */
    uint64_t session_samples = decoded_samples > mp3.meter_session_samples
        ? decoded_samples - mp3.meter_session_samples : 0;
    if (session_samples > 0 && mp3.rate > 0) {
        uint64_t audio_cycles = session_samples * 16777216ull / mp3.rate;
        if (audio_cycles > 0) {
            uint64_t v = mp3.decode_cycles * 1000ull / audio_cycles;
            mp3.load_permille = v > 9999ull ? 9999u : (uint32_t)v;
        }
    }
}

/* Helix wrapper I/O over the FatFs file (sequential read + absolute seek). */
static int hx_seek(void *ud, int offset)
{
    Mp3 *m = (Mp3 *)ud;
    return f_lseek(&m->fil, (FSIZE_t)offset) != FR_OK;
}
static size_t hx_read(void *ud, void *buf, size_t size)
{
    Mp3 *m = (Mp3 *)ud;
    UINT br = 0;
    key_poll(); /* sample keys between decoder input reads (see key latch) */
    if (f_read(&m->fil, buf, (UINT)size, &br) != FR_OK) return 0;
    return br;
}
static helix_mp3_io_t hx_io_inst;
static void hx_setup_io(Mp3 *m)
{
    hx_io_inst.seek = hx_seek;
    hx_io_inst.read = hx_read;
    hx_io_inst.user_data = m;
}
/* Convert one decoded stereo frame (wrapper always outputs 2 channels;
 * mono sources are duplicated, so averaging is correct for both) into
 * mono u8 samples at ring write_head. */
/* Convert decoded stereo-layout frames (decoder runs forced-mono, so
 * L==R already) to mono u8 samples in the ring at write_head. */
static void write_ring(Mp3 *m, const int16_t *pcm, int nframes)
{
    /* Optimized (2026-12-11): the previous per-sample division by
     * 100 cost ~23% of total CPU on real-music files (measured),
     * starving the ring into silence bursts. Volume scale is now
     * fixed-point applied once per chunk, and the copy loops are
     * pointer-based segments without per-sample indexing/masking.
     * Samples are stored SIGNED int8 (silence = 0): the GBA
     * DirectSound FIFO interprets 8-bit samples as signed, so the
     * previous unsigned (+128) encoding folded/clipped audibly
     * on hardware (owner report: over-amplified clipping). */
    int vol_q = (opt_volume * 128) / 100;
    uint32_t off = m->write_head & (AUDIO_RING_PERIOD - 1);
    const int16_t *p = pcm;
    int done = 0;
    while (done < nframes) {
        int n = (int)(AUDIO_RING_PERIOD - off);
        int8_t *d = &audio_ring[off];
        int8_t *mir = (off < AUDIO_MIRROR_SIZE)
                           ? &audio_ring[AUDIO_RING_PERIOD + off] : NULL;
        int mleft = mir ? (int)(AUDIO_MIRROR_SIZE - off) : 0;
        int i;
        if (n > nframes - done) n = nframes - done;
        if (mleft > n) mleft = n;
        for (i = 0; i < n; i++) {
            int32_t s = ((int32_t)p[0] + (int32_t)p[1]) >> 1;
            int32_t u;
            p += 2;
            u = (s * vol_q) >> 7 >> 8;
            if (u < -128) u = -128;
            if (u > 127) u = 127;
            *d++ = (int8_t)u;
            if (i < mleft) *mir++ = (int8_t)u;
        }
        done += n;
        off = 0;
    }
    m->write_head += (uint32_t)nframes;
    m->decoded_total += (uint32_t)nframes;
}
/* Decode ONE chunk (up to 1152 stereo frames from the wrapper, always
 * 2-channel layout with mono duplicated by the forced-mono decoder)
 * into the ring at native rate. Returns samples produced (0 at EOF). */
static int mp3_decode_one(Mp3 *m)
{
    if (!m->hx_open || m->dec_eof) return 0;
    uint16_t t0 = meter_now();
    size_t n = helix_mp3_read_pcm_frames_s16(&m->hx, pcm_frame, 1152);
    uint16_t t1 = meter_now();
    m->decode_cycles += (uint64_t)(uint16_t)(t1 - t0) << 10;
    if (n == 0) { m->dec_eof = 1; return 0; }
    {
        MP3FrameInfo fi;
        MP3GetLastFrameInfo(m->hx.dec, &fi);
        if (fi.bitrate > 0) { m->br_sum += (uint32_t)fi.bitrate; m->br_count++; }
        if (m->rate == 0) {
            m->channels = fi.nChans; /* Helix reports 1 (mono) or 2 (stereo); sanity-checked below */
        }
    }
    if (m->rate == 0) {
        m->rate = helix_mp3_get_sample_rate(&m->hx);
        m->kbps = (int)(helix_mp3_get_bitrate(&m->hx) / 1000u);
    }
    write_ring(m, pcm_frame, (int)n);
    if (m->playing) {
        uint16_t now1 = REG_TM1CNT_L;
        m->samples_played += (uint16_t)(now1 - m->prev_tm1);
        m->prev_tm1 = now1;
    }
    return (int)n;
}


static void mp3_fill_ring(Mp3 *m)
{
    /* Bounded bursts keep key polling responsive even when a decode
     * chunk takes several emulated frames (long bursts starve input
     * polling and make taps get missed between iterations). The
     * first two chunks are unconditional (when below target); extra
     * chunks only fire when the ring is nearly empty, where losing
     * a key tap beats losing audio continuity. */
    for (int i = 0; i < 6; i++) {
        key_poll(); /* poll between decode chunks (see key latch) */
        /* Signed: when starved, samples_played runs ahead of write_head
         * (timers keep counting) and unsigned ahead would wrap huge and
         * permanently stall refill. Fill target is most of the ring:
         * at >90% total load the small deficit drains a shallow buffer
         * in seconds (audible chop), while a deep buffer stretches
         * the same deficit into rare, brief pauses. */
        int32_t ahead = (int32_t)(m->write_head - m->samples_played);
        if (ahead >= 49152) return;
        /* Beyond 2 chunks only when nearly empty: long bursts delay
         * key polling and EQ updates by their whole duration
         * (input lag / choppy analyzer on hardware). */
        if (i >= 2 && ahead >= 8192) return;
        if (mp3_decode_one(m) == 0) return;
    }
}

static void audio_start_dma_at(Mp3 *m)
{
    uint32_t ring_pos = ((m->samples_played + 16) & ~15u) - m->dma_base;
    uint32_t wrapped = ring_pos & (AUDIO_RING_PERIOD - 1u);
    REG_TM0CNT_H = 0;
    REG_DMA1CNT = 0;
    REG_SOUNDCNT_H = 0x0B0E;
    REG_DMA1SAD = (uint32_t)&audio_ring[wrapped];
    REG_DMA1DAD = 0x040000A0;
    REG_DMA1CNT = 0xB6400004u;
    REG_TM0CNT_H = 0x0080;
    m->dma_base = m->samples_played - wrapped;
}
static void audio_hardware_start(Mp3 *m)
{
    /* Fresh ring start (load/seek): DMA begins at ring buffer base,
     * mirroring gbavid start_ring_audio. */
    REG_DMA1CNT = 0;
    REG_TM0CNT_H = 0;
    REG_TM1CNT_H = 0;
    REG_SOUNDCNT_X = 0x0080;
    REG_SOUNDCNT_L = 0;
    REG_SOUNDBIAS = (uint16_t)((REG_SOUNDBIAS & 0x3FFFu) | 0x4000u);
    REG_SOUNDCNT_H = 0x0B0E;
    REG_DMA1SAD = (uint32_t)&audio_ring[0];
    REG_DMA1DAD = 0x040000A0;
    REG_DMA1CNT = 0xB6400004u;
    REG_TM0CNT_L = m->tm0_reload;
    REG_TM1CNT_L = 0;
    REG_TM1CNT_H = 0x0084;
    REG_TM0CNT_H = 0x0080;
    m->dma_base = 0;
    m->prev_tm1 = REG_TM1CNT_L;
    m->playing = 1;
}
static void audio_restart_at_current(Mp3 *m)
{
    /* Resume after pause/menu: timers/DMA restart at current played pos. */
    if (m->samples_played == 0) { audio_hardware_start(m); return; }
    REG_TM0CNT_L = m->tm0_reload;
    REG_TM1CNT_H = 0x0084;
    audio_start_dma_at(m);
    REG_TM0CNT_H = 0x0080;
    m->prev_tm1 = REG_TM1CNT_L;
    m->playing = 1;
}

static uint64_t elapsed_samples(Mp3 *m)
{
    return m->base_sample + m->samples_played;
}
static void samples_account(Mp3 *m)
{
    uint16_t now = REG_TM1CNT_L;
    m->samples_played += (uint16_t)(now - m->prev_tm1);
    m->prev_tm1 = now;
}

/* Record an APIC/PIC frame's embedded BMP thumbnail (body at
 * body_off, frame size fsize) for streamed decoding. Only BMP
 * thumbnails (the kind the GBAmp3 Re-encoder embeds) are captured;
 * JPEG/PNG covers are ignored by design. Nothing is copied to RAM.
 * v22 = ID3v2.2 PIC layout (enc + 3-char format + type), else
 * ID3v2.3+ APIC layout (enc + MIME string + type). */
static void capture_apic(Mp3 *m, uint32_t body_off, uint32_t fsize, int v22)
{
    if (m->art_len || fsize < 12) return;
    static uint8_t hdr_storage[512] __attribute__((section(".sbss")));
    uint8_t *hdr = hdr_storage;
    uint32_t hlen = fsize < sizeof(hdr_storage) ? fsize : (uint32_t)sizeof(hdr_storage);
    UINT br = 0;
    uint32_t img_len;
    if (f_lseek(&m->fil, body_off) != FR_OK) return;
    if (f_read(&m->fil, hdr, hlen, &br) != FR_OK || br < 8) return;
    uint8_t enc = hdr[0];
    uint32_t i;
    if (v22) {
        i = 5; /* enc + format(3) + type(1) */
        if (i >= br) return;
    } else {
        i = 1;
        while (i < br && hdr[i]) i++;
        if (i >= br) return;
        i += 2; /* NUL + picture type */
        if (i >= br) return;
    }
    /* skip description terminator (encoding dependent) */
    if (enc == 1 || enc == 2) {
        uint32_t d = i;
        int found = 0;
        while (d + 1 < br) {
            if (hdr[d] == 0 && hdr[d + 1] == 0) { found = 1; d += 2; break; }
            d += 2;
        }
        if (!found) return;
        i = d;
    } else {
        while (i < br && hdr[i]) i++;
        if (i >= br) return;
        i++; /* past NUL */
    }
    if (i >= fsize) return;
    img_len = fsize - i;
    if (img_len == 0 || img_len > ART_MAX_LEN) return;
    /* sniff BMP magic at the image start */
    {
        uint8_t magic[2] = {0, 0};
        UINT mr = 0;
        if (i + 2 <= br) {
            magic[0] = hdr[i];
            magic[1] = hdr[i + 1];
        } else {
            if (f_lseek(&m->fil, body_off + i) != FR_OK) return;
            if (f_read(&m->fil, magic, 2, &mr) != FR_OK || mr < 2) return;
        }
        if (magic[0] != 'B' || magic[1] != 'M') return;
    }
    m->art_off = body_off + i;
    m->art_len = img_len;
}

static int id_is_frame_id(const uint8_t *p)
{
    int i;
    for (i = 0; i < 4; i++)
        if (!((p[i] >= 'A' && p[i] <= 'Z') || (p[i] >= '0' && p[i] <= '9')))
            return 0;
    return 1;
}

/* Parse ID3v2 (minimal) + ID3v1 into m->meta. Sets m->audio_start. */
static void parse_id3(Mp3 *m)
{
    memset(&m->meta, 0, sizeof(m->meta));
    m->audio_start = 0;
    m->has_id3v1 = 0;
    uint8_t hdr[10];
    UINT br = 0;
    if (f_lseek(&m->fil, 0) != FR_OK) return;
    if (f_read(&m->fil, hdr, 10, &br) != FR_OK || br < 10) return;
    uint32_t tag_size = 0;
    if (hdr[0] == 'I' && hdr[1] == 'D' && hdr[2] == '3') {
        tag_size = ((uint32_t)(hdr[6] & 0x7F) << 21) | ((uint32_t)(hdr[7] & 0x7F) << 14) |
                   ((uint32_t)(hdr[8] & 0x7F) << 7) | (uint32_t)(hdr[9] & 0x7F);
        m->audio_start = 10 + tag_size + ((hdr[5] & 0x10) ? 10 : 0);
        uint32_t ver_major = hdr[3];
        uint32_t to_read = tag_size;
        if (to_read > 16384) to_read = 16384;
        /* Parse frames from a bounded tag read (inbuf front). */
        if (f_lseek(&m->fil, 10) == FR_OK &&
            f_read(&m->fil, inbuf, to_read, &br) == FR_OK) {
            /* Extended header (v2.3/v2.4 flag 0x40): frames start after
             * it. v2.4 size is synchsafe including the size field; v2.3
             * size excludes it — accept either when a frame id follows. */
            uint32_t frames_start = 0;
            if ((hdr[5] & 0x40) && ver_major >= 3 && br >= 4) {
                if (ver_major >= 4) {
                    uint32_t v = ((uint32_t)(inbuf[0] & 0x7F) << 21) | ((uint32_t)(inbuf[1] & 0x7F) << 14) |
                                 ((uint32_t)(inbuf[2] & 0x7F) << 7) | (uint32_t)(inbuf[3] & 0x7F);
                    if (v >= 10 && v <= br) frames_start = v;
                } else {
                    uint32_t v = ((uint32_t)inbuf[0] << 24) | ((uint32_t)inbuf[1] << 16) |
                                 ((uint32_t)inbuf[2] << 8) | inbuf[3];
                    /* v <= br first: a crafted v near 0xFFFFFFFF made
                     * c2 + 4 wrap and inbuf[c2] read out of bounds. */
                    if (v <= br) {
                        uint32_t c1 = 4 + v, c2 = v;
                        if (c1 + 4 <= br && (inbuf[c1] == 0 || id_is_frame_id(inbuf + c1)))
                            frames_start = c1;
                        else if (c2 + 4 <= br && (inbuf[c2] == 0 || id_is_frame_id(inbuf + c2)))
                            frames_start = c2;
                    }
                }
            }
            uint32_t hdrlen = (ver_major == 2) ? 6 : 10;
            uint32_t pos = frames_start;
            while (pos + hdrlen <= br) {
                /* Padding between frame groups: skip zero bytes to the
                 * next frame header instead of ending the parse (a TIT2
                 * after padding was missed, falling back to ID3v1). */
                while (pos < br && inbuf[pos] == 0) pos++;
                if (pos + hdrlen > br) break;
                const uint8_t *fh = inbuf + pos;
                uint32_t fsize;
                if (ver_major == 2)
                    fsize = ((uint32_t)fh[3] << 16) | ((uint32_t)fh[4] << 8) | fh[5];
                else if (ver_major >= 4)
                    fsize = ((uint32_t)(fh[4] & 0x7F) << 21) | ((uint32_t)(fh[5] & 0x7F) << 14) |
                            ((uint32_t)(fh[6] & 0x7F) << 7) | (uint32_t)(fh[7] & 0x7F);
                else
                    fsize = ((uint32_t)fh[4] << 24) | ((uint32_t)fh[5] << 16) |
                            ((uint32_t)fh[6] << 8) | (uint32_t)fh[7];
                const uint8_t *body = fh + hdrlen;
                /* Overflow-safe clamp: a crafted frame size near 0xFFFFFFFF
                   wrapped pos+hdrlen+blen past the tag end and re-entered
                   the loop reading before inbuf (adopted from DSSMM). */
                uint32_t avail = br - (pos + hdrlen);
                uint32_t blen = fsize < avail ? fsize : avail;
                if (!m->art_len && fsize > 0) {
                    if (ver_major == 2 && memcmp(fh, "PIC", 3) == 0)
                        capture_apic(m, 10 + pos + hdrlen, fsize, 1);
                    else if (ver_major >= 3 && memcmp(fh, "APIC", 4) == 0)
                        capture_apic(m, 10 + pos + hdrlen, fsize, 0);
                }
                char *dst = NULL;
                int cap = 0;
                if (memcmp(fh, "TIT2", 4) == 0) { dst = m->meta.title; cap = sizeof(m->meta.title); }
                else if (memcmp(fh, "TPE1", 4) == 0) { dst = m->meta.artist; cap = sizeof(m->meta.artist); }
                else if (memcmp(fh, "TALB", 4) == 0) { dst = m->meta.album; cap = sizeof(m->meta.album); }
                else if (memcmp(fh, "TYER", 4) == 0 || memcmp(fh, "TDRC", 4) == 0) {
                    dst = m->meta.year; cap = sizeof(m->meta.year);
                } else if (memcmp(fh, "TCON", 4) == 0) {
                    char raw[32];
                    id3_text_decode(body, blen, raw, sizeof(raw));
                    char g[24];
                    id3_genre_name(raw, g, sizeof(g));
                    str_copy(m->meta.genre, g, sizeof(m->meta.genre));
                }
                if (!dst && ver_major == 2) {
                    if (!memcmp(fh, "TT2", 3)) { dst = m->meta.title; cap = sizeof(m->meta.title); }
                    else if (!memcmp(fh, "TP1", 3)) { dst = m->meta.artist; cap = sizeof(m->meta.artist); }
                    else if (!memcmp(fh, "TAL", 3)) { dst = m->meta.album; cap = sizeof(m->meta.album); }
                    else if (!memcmp(fh, "TYE", 3)) { dst = m->meta.year; cap = sizeof(m->meta.year); }
                    else if (!memcmp(fh, "TCO", 3)) {
                        char raw[32];
                        char g[24];
                        id3_text_decode(body, blen, raw, sizeof(raw));
                        id3_genre_name(raw, g, sizeof(g));
                        str_copy(m->meta.genre, g, sizeof(m->meta.genre));
                    }
                }
                if (dst && blen > 0) id3_text_decode(body, blen, dst, cap);
                if (fsize == 0) { pos += hdrlen; continue; } /* skip, don't end parse */
                if (fsize > avail) break; /* would advance past the tag end (wrap-safe) */
                pos += hdrlen + fsize;
            }
            /* Beyond the bounded window: seek-scan frame headers for a
             * BMP thumbnail and for text frames the first pass could not
             * reach. Tags over 16 KB with cover art before TIT2 (e.g.
             * aMOTION originals: ~37 KB JPEG in a ~46 KB tag) were missed
             * entirely, falling back to the 30-char ID3v1 title. */
            if (tag_size > to_read &&
                (!m->art_len || !m->meta.title[0] || !m->meta.artist[0] || !m->meta.album[0])) {
                static uint8_t tbuf[1024] __attribute__((section(".sbss")));
                uint32_t pos2 = frames_start;
                for (int iter = 0; iter < 512 && pos2 + hdrlen <= tag_size; iter++) {
                    uint8_t fh2[10];
                    UINT br2 = 0;
                    if (f_lseek(&m->fil, 10 + pos2) != FR_OK) break;
                    if (f_read(&m->fil, fh2, hdrlen, &br2) != FR_OK || br2 < hdrlen) break;
                    if (fh2[0] == 0) break;
                    uint32_t fs2;
                    if (ver_major == 2)
                        fs2 = ((uint32_t)fh2[3] << 16) | ((uint32_t)fh2[4] << 8) | fh2[5];
                    else if (ver_major >= 4)
                        fs2 = ((uint32_t)(fh2[4] & 0x7F) << 21) | ((uint32_t)(fh2[5] & 0x7F) << 14) |
                              ((uint32_t)(fh2[6] & 0x7F) << 7) | (uint32_t)(fh2[7] & 0x7F);
                    else
                        fs2 = ((uint32_t)fh2[4] << 24) | ((uint32_t)fh2[5] << 16) |
                              ((uint32_t)fh2[6] << 8) | (uint32_t)fh2[7];
                    if (fs2 == 0) { pos2 += hdrlen; continue; }
                    if (ver_major == 2) {
                        if (memcmp(fh2, "PIC", 3) == 0)
                            capture_apic(m, 10 + pos2 + 6, fs2, 1);
                    } else if (memcmp(fh2, "APIC", 4) == 0) {
                        capture_apic(m, 10 + pos2 + 10, fs2, 0);
                    }
                    /* Text harvest: field still empty, or this frame was
                     * cut by the first-pass window (re-decode it whole). */
                    {
                        char *dst = NULL;
                        int cap = 0;
                        if (ver_major == 2) {
                            if (!memcmp(fh2, "TT2", 3)) { dst = m->meta.title; cap = sizeof(m->meta.title); }
                            else if (!memcmp(fh2, "TP1", 3)) { dst = m->meta.artist; cap = sizeof(m->meta.artist); }
                            else if (!memcmp(fh2, "TAL", 3)) { dst = m->meta.album; cap = sizeof(m->meta.album); }
                        } else {
                            if (!memcmp(fh2, "TIT2", 4)) { dst = m->meta.title; cap = sizeof(m->meta.title); }
                            else if (!memcmp(fh2, "TPE1", 4)) { dst = m->meta.artist; cap = sizeof(m->meta.artist); }
                            else if (!memcmp(fh2, "TALB", 4)) { dst = m->meta.album; cap = sizeof(m->meta.album); }
                        }
                        if (dst && fs2 > 0 && (!dst[0] || pos2 + hdrlen + fs2 > to_read)) {
                            UINT want = fs2 < sizeof(tbuf) ? fs2 : (UINT)sizeof(tbuf);
                            UINT br3 = 0;
                            if (f_lseek(&m->fil, 10 + pos2 + hdrlen) == FR_OK &&
                                f_read(&m->fil, tbuf, want, &br3) == FR_OK && br3 > 0)
                                id3_text_decode(tbuf, br3, dst, cap);
                        }
                    }
                    if (m->art_len && m->meta.title[0] && m->meta.artist[0] && m->meta.album[0]) break;
                    pos2 += hdrlen + fs2;
                }
            }
        }
    }
    /* ID3v1 at EOF. */
    if (m->fsize >= 128) {
        uint8_t tag[128];
        if (f_lseek(&m->fil, (FSIZE_t)(m->fsize - 128)) == FR_OK &&
            f_read(&m->fil, tag, 128, &br) == FR_OK && br == 128 &&
            tag[0] == 'T' && tag[1] == 'A' && tag[2] == 'G') {
            m->has_id3v1 = 1;
            if (!m->meta.title[0]) { str_copy(m->meta.title, (const char *)tag + 3, 31); m->meta.title[30] = 0; }
            if (!m->meta.artist[0]) { str_copy(m->meta.artist, (const char *)tag + 33, 31); m->meta.artist[30] = 0; }
            if (!m->meta.album[0]) { str_copy(m->meta.album, (const char *)tag + 63, 31); m->meta.album[30] = 0; }
            if (!m->meta.year[0]) { str_copy(m->meta.year, (const char *)tag + 93, 5); m->meta.year[4] = 0; }
            /* Trim trailing spaces. */
            char *fields[4] = { m->meta.title, m->meta.artist, m->meta.album, m->meta.year };
            for (int f = 0; f < 4; f++) {
                int L = (int)strlen(fields[f]);
                while (L > 0 && fields[f][L - 1] == ' ') fields[f][--L] = 0;
            }
            if (!m->meta.genre[0]) id3v1_genre_name(tag[127], m->meta.genre, sizeof(m->meta.genre));
        }
    }
    /* Transliterate any remaining non-ASCII (ID3v1 Latin-1 fields) so
     * accented letters render as their base letters (ñ->n, Æ->AE...). */
    {
        char tmp[96];
        sanitize_to_ascii(tmp, sizeof(tmp), m->meta.title);
        str_copy(m->meta.title, tmp, sizeof(m->meta.title));
        sanitize_to_ascii(tmp, sizeof(tmp), m->meta.artist);
        str_copy(m->meta.artist, tmp, sizeof(m->meta.artist));
        sanitize_to_ascii(tmp, sizeof(tmp), m->meta.album);
        str_copy(m->meta.album, tmp, sizeof(m->meta.album));
        sanitize_to_ascii(tmp, sizeof(tmp), m->meta.year);
        str_copy(m->meta.year, tmp, sizeof(m->meta.year));
        sanitize_to_ascii(tmp, sizeof(tmp), m->meta.genre);
        str_copy(m->meta.genre, tmp, sizeof(m->meta.genre));
    }
    if (!m->meta.title[0]) {
        /* Fallback: filename without extension (filled by caller via entry). */
    }
}

/* --- album art (embedded BMP thumbnail in APIC, scaled to the box) --- */
/* Buffered file reader shared by capture/decode. */
typedef struct {
    FIL *fil;
    uint8_t buf[4096];
    int have, pos;
} ArtFileRd;
static ArtFileRd art_frd __attribute__((section(".sbss")));
static int art_file_read(void *ctx, uint8_t *dst, int n)
{
    ArtFileRd *r = (ArtFileRd *)ctx;
    int done = 0;
    while (done < n) {
        int chunk;
        if (r->pos >= r->have) {
            UINT br = 0;
            if (f_read(r->fil, r->buf, sizeof(r->buf), &br) != FR_OK || br == 0) break;
            r->have = (int)br;
            r->pos = 0;
        }
        chunk = r->have - r->pos;
        if (chunk > n - done) chunk = n - done;
        memcpy(dst + done, r->buf + r->pos, (size_t)chunk);
        r->pos += chunk;
        done += chunk;
    }
    return done;
}
static uint16_t art_rd16le(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}
static uint32_t art_rd32le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
/* Decode the BMP thumbnail at m->art_off into art_scaled. BMP rows are
 * bottom-up (negative height = top-down) and padded to 4 bytes; only
 * sampled rows/columns are read, one row at a time. */
static uint8_t bmp_row[2048 * 4] __attribute__((section(".sbss")));
static void art_decode_scaled(Mp3 *m)
{
    uint8_t hdr[54];
    int w, h, step, ow, oh, topdown, bpp_bytes, oy;
    uint32_t data_off, stride;
    uint16_t bitcount;
    m->art_has = 0;
    if (!m->art_len) return;
    if (f_lseek(&m->fil, m->art_off) != FR_OK) return;
    art_frd.fil = &m->fil;
    art_frd.have = 0;
    art_frd.pos = 0;
    if (art_file_read(&art_frd, hdr, 54) != 54) return;
    if (hdr[0] != 'B' || hdr[1] != 'M') return;
    data_off = art_rd32le(hdr + 10);
    if (art_rd32le(hdr + 14) != 40) return;              /* BITMAPINFOHEADER */
    w = (int)(int32_t)art_rd32le(hdr + 18);
    {
        int hraw = (int)(int32_t)art_rd32le(hdr + 22);
        topdown = hraw < 0;
        h = topdown ? -hraw : hraw;
    }
    if (art_rd16le(hdr + 26) != 1) return;                /* planes */
    bitcount = art_rd16le(hdr + 28);
    if (bitcount != 24 && bitcount != 32) return;
    if (art_rd32le(hdr + 30) != 0) return;                /* BI_RGB only */
    if (w < 1 || h < 1 || w > 2048 || h > 2048) return;
    bpp_bytes = bitcount / 8;
    stride = (((uint32_t)w * bitcount) + 31) / 32 * 4;
    step = 1;
    while ((w + step - 1) / step > ART_BOX_W || (h + step - 1) / step > ART_BOX_H)
        step++;
    ow = (w + step - 1) / step;
    oh = (h + step - 1) / step;
    for (oy = 0; oy < oh; oy++) {
        int y = oy * step;
        int srow = topdown ? y : (h - 1 - y);
        int x, rowbytes = w * bpp_bytes;
        if (f_lseek(&m->fil, (FSIZE_t)(m->art_off + data_off +
                    (uint32_t)srow * stride)) != FR_OK) return;
        art_frd.have = 0;
        art_frd.pos = 0;
        if (art_file_read(&art_frd, bmp_row, rowbytes) != rowbytes) return;
        for (x = 0; x < w; x += step) {
            const uint8_t *px = bmp_row + x * bpp_bytes;
            int ox = x / step;
            if (ox >= ART_BOX_W) break;
            art_scaled[oy * ART_BOX_W + ox] =
                (uint16_t)(((px[0] >> 3) << 10) | ((px[1] >> 3) << 5) | (px[2] >> 3));
        }
    }
    m->art_w = (uint16_t)ow;
    m->art_h = (uint16_t)oh;
    m->art_has = 1;
}
static void draw_album_art(Mp3 *m)
{
    int x0, y0, x, y;
    if (!m->art_has || !m->art_w || !m->art_h) return;
    x0 = ART_X1 - (int)m->art_w;
    y0 = ART_Y0 + (ART_BOX_H - (int)m->art_h) / 2;
    fill_rect(x0 - 1, y0 - 1, m->art_w + 2, 1, RGB15(16, 20, 28));
    fill_rect(x0 - 1, y0 + m->art_h, m->art_w + 2, 1, RGB15(16, 20, 28));
    fill_rect(x0 - 1, y0, 1, m->art_h, RGB15(16, 20, 28));
    fill_rect(x0 + m->art_w, y0, 1, m->art_h, RGB15(16, 20, 28));
    for (y = 0; y < m->art_h; y++) {
        uint16_t *row = &VRAM_FB[(y0 + y) * 240 + x0];
        const uint16_t *src = &art_scaled[y * ART_BOX_W];
        for (x = 0; x < m->art_w; x++) row[x] = src[x];
    }
}

static inline uint32_t rd32be_(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | p[3];
}

/* Exact duration from a Xing/Info or VBRI header in the first audio
 * frame (present in most VBR files); also sets m->kbps to the file
 * average bitrate. Returns 0 when no usable header. The decoder's
 * file position is preserved (seek there and back). */
static uint32_t xing_duration_sec(Mp3 *m)
{
    uint32_t spf = (m->rate == 22050 || m->rate == 24000 || m->rate == 16000 ||
                    m->rate == 11025 || m->rate == 12000 || m->rate == 8000)
                       ? 576u : 1152u;
    FSIZE_t saved = f_tell(&m->fil);
    UINT br = 0;
    uint32_t dur = 0;
    uint64_t bytes = 0; /* >4 GiB files must not truncate the average */
    if (f_lseek(&m->fil, m->audio_start) != FR_OK) return 0;
    if (f_read(&m->fil, inbuf, 2048, &br) == FR_OK && br >= 32) {
        for (uint32_t i = 0; i + 18 <= br && i <= 80; i++) {
            if (memcmp(inbuf + i, "Xing", 4) == 0 ||
                memcmp(inbuf + i, "Info", 4) == 0) {
                uint32_t flags = rd32be_(inbuf + i + 4);
                uint32_t q = i + 8, frames = 0;
                if (flags & 1u) { if (q + 4 <= br) frames = rd32be_(inbuf + q); q += 4; }
                if (flags & 2u) { if (q + 4 <= br) bytes = rd32be_(inbuf + q); q += 4; }
                if (frames) dur = (uint32_t)(((uint64_t)frames * spf) / m->rate);
                break;
            }
            if (memcmp(inbuf + i, "VBRI", 4) == 0) {
                bytes = rd32be_(inbuf + i + 10);
                uint32_t frames = rd32be_(inbuf + i + 14);
                if (frames) dur = (uint32_t)(((uint64_t)frames * spf) / m->rate);
                break;
            }
        }
    }
    if (f_lseek(&m->fil, saved) != FR_OK) {
        m->dec_eof = 1; /* position lost: decoder must not read mid-buffer */
        return 0;
    }
    if (dur) {
        if (!bytes && m->fsize > m->audio_start) {
            bytes = m->fsize - m->audio_start;
            if (m->has_id3v1 && bytes >= 128) bytes -= 128;
        }
        if (bytes) {
            int avg = (int)(((uint64_t)bytes * 8ull / dur) / 1000ull);
            if (avg > 0) m->kbps = avg;
        }
    }
    return dur;
}

/* Open and prime a track. Returns 0 on success (first frame decoded,
 * rate/channels sane); -1 if the file is not playable MP3 audio.
 * This is the playability check used for manual and automatic advance:
 * unplayable candidates are rejected here and skipped by the caller. */
static int load_track(Mp3 *m, BrowserEntry *e)
{
    memset(m, 0, sizeof(*m));
    if (f_open(&m->fil, e->path, FA_READ) != FR_OK) return -1;
    m->open = 1;
    m->fsize = f_size(&m->fil);
    if (m->fsize < 512) { f_close(&m->fil); m->open = 0; return -1; }
    parse_id3(m);
    if (!m->meta.title[0]) {
        char tmp[96];
        sanitize_to_ascii(tmp, sizeof(tmp), e->name);
        str_copy(m->meta.title, tmp, sizeof(m->meta.title));
        int L = (int)strlen(m->meta.title);
        if (L > 4 && ends_with_ci(m->meta.title, ".mp3")) m->meta.title[L - 4] = 0;
    }
    /* Decode art now, before the MP3 decoder allocates its state:
     * the PNG path mallocs ~48KB of work RAM and the heap must hold
     * either that or Helix's buffers, never both at once. */
    art_decode_scaled(m);
    if (f_lseek(&m->fil, m->audio_start) != FR_OK) { f_close(&m->fil); m->open = 0; return -1; }
    hx_setup_io(m);
    if (helix_mp3_init(&m->hx, &hx_io_inst) != 0) { f_close(&m->fil); m->open = 0; return -1; }
    m->hx_open = 1;
    m->dec_eof = 0;
    load_meter_start();
    /* Probe/prime: decode until format known and prefill started; fail
     * if no valid frame is found (unplayable-file check). */
    for (int tries = 0; tries < 64 && m->write_head == 0; tries++) {
        if (mp3_decode_one(m) == 0) break;
    }
    if (m->rate < 8000 || m->rate > 48000 || (m->channels != 1 && m->channels != 2)) {
        helix_mp3_deinit(&m->hx); m->hx_open = 0;
        f_close(&m->fil); m->open = 0; return -1;
    }
    m->tm0_reload = (uint16_t)(65536u - (16777216u + m->rate / 2u) / m->rate);
    /* Prefill ring to ~16K samples (or EOF). Prime frames also give
     * an average-bitrate sample for the fallback duration estimate. */
    while (m->write_head < 4096u) /* prime: small prefill = fast load/seek response; fill_ring tops up during playback */ {
        if (mp3_decode_one(m) == 0) break;
    }
    /* Duration: Xing/Info/VBRI header exact when present (the norm
     * for VBR files); otherwise average bitrate over the decoded
     * prime frames -- never the first frame alone (VBR intro/Xing
     * frames are far from the file average: a Xing header frame
     * reports its own 256k placeholder bitrate). */
    m->duration_sec = xing_duration_sec(m);
    if (!m->duration_sec) {
        if (m->br_count) {
            int avg = (int)(m->br_sum / m->br_count / 1000u);
            if (avg > 0) m->kbps = avg;
        }
        if (m->kbps > 0) {
            uint64_t abits = (m->fsize > m->audio_start) ? (m->fsize - m->audio_start) : 0;
            if (m->has_id3v1 && abits >= 128) abits -= 128;
            m->duration_sec = (uint32_t)((abits * 8ull) / ((uint64_t)m->kbps * 1000ull));
        }
    }
    return 0;
}
static void unload_track(Mp3 *m)
{
    stop_audio();
    m->art_len = 0;
    m->art_has = 0;
    if (m->hx_open) { helix_mp3_deinit(&m->hx); m->hx_open = 0; }
    if (m->open) { f_close(&m->fil); m->open = 0; }
}

/* Seek by kbps byte estimate (exact for CBR, approximate for VBR):
 * stop, deinit, jump, reinit, reset counters, prime. */
static void seek_to_sample(Mp3 *m, uint64_t target)
{
    stop_audio();
    m->playing = 0;
    uint64_t bytepos = m->audio_start;
    if (m->kbps > 0 && m->rate > 0)
        bytepos = m->audio_start + (target * (uint64_t)m->kbps * 1000ull) / 8ull / m->rate;
    if (bytepos < m->audio_start) bytepos = m->audio_start;
    if (bytepos > m->fsize) bytepos = m->fsize;
    if (m->hx_open) { helix_mp3_deinit(&m->hx); m->hx_open = 0; }
    /* Reset ring/DMA counters before the seek/init attempt so a failed
     * seek leaves no stale ring data that audio_hardware_start would
     * replay on the next play/resume. */
    m->write_head = 0;
    m->samples_played = 0;
    m->dma_base = 0;
    m->ended = 0;
    if (f_lseek(&m->fil, (FSIZE_t)bytepos) != FR_OK) { m->dec_eof = 1; return; }
    hx_setup_io(m);
    if (helix_mp3_init(&m->hx, &hx_io_inst) != 0) { m->dec_eof = 1; return; }
    m->hx_open = 1;
    m->dec_eof = 0;
    m->base_sample = target;
    m->decoded_total = target;
    m->meter_session_samples = target; /* meter baseline (seek) */
    m->decode_cycles = 0; /* load meter baseline reset (see load_track) */
    while (m->write_head < 4096u) /* prime: small prefill = fast load/seek response; fill_ring tops up during playback */ {
        if (mp3_decode_one(m) == 0) break;
    }
}

/* ---------------- EQ (8-band Goertzel at the playback position) ---------------- */
/* 8 bands, same count as the original layout but respaced
 * (owner rebalance): the low region is spread over five
 * sub-bands (40-230 Hz, longer windows for selectivity), and
 * the old top three are rolled into one wide 2.4 kHz band. */
#define EQ_BANDS 8
static float eq_mag[EQ_BANDS] __attribute__((section(".sbss")));
static float eq_disp[EQ_BANDS] __attribute__((section(".sbss")));
static float eq_peak[EQ_BANDS] __attribute__((section(".sbss")));
static int32_t eq_coeff_q12[EQ_BANDS] __attribute__((section(".sbss")));
static int8_t eq_last_h[EQ_BANDS] __attribute__((section(".sbss")));
static int8_t eq_last_pk[EQ_BANDS] __attribute__((section(".sbss")));
static uint32_t eq_coeff_rate;
static uint64_t eq_last_played; /* samples_played at last eq_update (smoothing clock) */
static void eq_update(Mp3 *m)
{
    /* Fixed-point Goertzel (Q12 coefficients, input prescaled >>6,
     * int32-only inner loop). Low bands (40-230 Hz) are decimated 4x
     * with a boxcar average: same selectivity at 1/4 the MACs, and
     * the 230 Hz top low-band stays far below the decimated Nyquist
     * even at 8 kHz source rate. The analyzed window starts at the
     * playback position (samples_played, the samples being heard now)
     * in the ring -- NOT the latest decoded chunk, which the fill
     * target keeps up to ~49k samples ahead of playback and made the
     * bars lead the audio by up to ~1-3 s. Display smoothing (eq_disp)
     * and peak decay are driven by samples played since the last
     * update, so motion looks the same at any poll rate and new data
     * arrives every vblank instead of stepping at decode-chunk pace. */
    static const uint16_t band_hz[EQ_BANDS] = { 40, 65, 100, 150, 230, 400, 800, 2400 };
    float alpha, decayf;
    uint64_t dt64;
    uint32_t pos;
    int b;
    if (m->rate == 0 || !m->playing) return;
    /* The 512-sample window at the playback position must already be
     * written (near EOF / starved: hold the last bars instead). */
    if ((int32_t)(m->write_head - m->samples_played) < 512) return;
    pos = m->samples_played & (AUDIO_RING_PERIOD - 1u);
    dt64 = (m->samples_played >= eq_last_played)
               ? (m->samples_played - eq_last_played) : 8192u; /* seek reset */
    if (dt64 > 8192u) dt64 = 8192u;
    eq_last_played = m->samples_played;
    if (dt64 == 0) { alpha = 0.55f; decayf = 0.97f; }
    else {
        alpha = (float)dt64 / ((float)dt64 + 1024.0f);
        decayf = expf(-(float)dt64 * 2.64e-5f); /* 0.97 per 1152 samples */
    }
    if (eq_coeff_rate != m->rate) {
        eq_coeff_rate = m->rate;
        for (b = 0; b < EQ_BANDS; b++) {
            float eff_rate = (b < 5) ? (float)m->rate * 0.25f : (float)m->rate;
            float w = 6.283185307f * (float)band_hz[b] / eff_rate;
            eq_coeff_q12[b] = (int32_t)lrintf(2.0f * cosf(w) * 4096.0f);
        }
    }
    for (b = 0; b < EQ_BANDS; b++) {
        int32_t cq = eq_coeff_q12[b];
        int32_t q0 = 0, q1 = 0, q2 = 0;
        float mag;
        int i;
        if (b < 5) {
            const int N = 512;
            for (i = 0; i < N; i += 4) {
                /* ring samples (int8, volume applied) scaled to s16 range */
                int32_t s = ((int32_t)audio_ring[(pos + i) & (AUDIO_RING_PERIOD - 1u)] +
                             (int32_t)audio_ring[(pos + i + 1) & (AUDIO_RING_PERIOD - 1u)] +
                             (int32_t)audio_ring[(pos + i + 2) & (AUDIO_RING_PERIOD - 1u)] +
                             (int32_t)audio_ring[(pos + i + 3) & (AUDIO_RING_PERIOD - 1u)]) << 8;
                q0 = (s >> 8) + ((cq * q1) >> 12) - q2;
                q2 = q1; q1 = q0;
            }
            {
                float fq1 = (float)q1, fq2 = (float)q2;
                float pw = fq1 * fq1 + fq2 * fq2 -
                           ((float)cq * (1.0f / 4096.0f)) * fq1 * fq2;
                mag = sqrtf(pw > 0.0f ? pw : 0.0f) * (2.0f / (float)(N / 4)) * 64.0f;
            }
        } else {
            const int N = (b < 7) ? 256 : 128;
            for (i = 0; i < N; i++) {
                int32_t v = (int32_t)audio_ring[(pos + i) & (AUDIO_RING_PERIOD - 1u)] << 8;
                q0 = (v >> 6) + ((cq * q1) >> 12) - q2;
                q2 = q1; q1 = q0;
            }
            {
                float fq1 = (float)q1, fq2 = (float)q2;
                float pw = fq1 * fq1 + fq2 * fq2 -
                           ((float)cq * (1.0f / 4096.0f)) * fq1 * fq2;
                mag = sqrtf(pw > 0.0f ? pw : 0.0f) * (2.0f / (float)N) * 64.0f;
            }
        }
        eq_mag[b] = mag;
        eq_disp[b] += (mag - eq_disp[b]) * alpha;
        if (eq_disp[b] > eq_peak[b]) eq_peak[b] = eq_disp[b];
        else eq_peak[b] *= decayf;
    }
}
static void eq_draw(void)
{
    float mx = 1.0f;
    int b;
    for (b = 0; b < EQ_BANDS; b++) if (eq_disp[b] > mx) mx = eq_disp[b];
    if (mx < 1.0f) mx = 1.0f;
    {
        const int base_y = 64;
        const int max_h = 22;
        /* Sqrt compression: the lowest band otherwise pegs at max
         * (it sets mx) while upper bands stay invisible. */
        for (b = 0; b < EQ_BANDS; b++) {
            int x = 10 + b * 28;
            int h = (int)(sqrtf(eq_disp[b] / mx) * (float)max_h);
            int pk = (int)(sqrtf(eq_peak[b] / mx) * (float)max_h);
            if (h > max_h) h = max_h;
            if (pk > max_h) pk = max_h;
            if (h == eq_last_h[b] && pk == eq_last_pk[b]) continue;
            fill_rect(x, base_y - max_h - 1, 20, max_h + 2, MENU_BG);
            if (h > 0) fill_rect(x, base_y - h, 20, h, RGB15(10, 26, 22));
            if (h >= 3) fill_rect(x, base_y - h, 20, 3, TEXT_HILITE);
            fill_rect(x, base_y - pk - 1, 20, 1, TEXT_NORMAL);
            eq_last_h[b] = (int8_t)h;
            eq_last_pk[b] = (int8_t)pk;
        }
        fill_rect(0, base_y, 240, 1, RGB15(8, 12, 16));
    }
}

/* ---------------- player screen ---------------- */
static void draw_player_info(Mp3 *m)
{
    char line[48];
    char num[12];
    int o = 0;
    fmt_u32(num, sizeof(num), (uint32_t)(m->kbps > 0 ? m->kbps : 0));
    for (const char *s = num; *s; s++) line[o++] = *s;
    const char *parts = "kbps ";
    for (const char *s = parts; *s; s++) line[o++] = *s;
    fmt_u32(num, sizeof(num), m->rate / 1000);
    for (const char *s = num; *s; s++) line[o++] = *s;
    line[o++] = '.'; line[o++] = (char)('0' + ((m->rate + 50) / 100) % 10); /* rounded */
    const char *p2 = "kHz ";
    for (const char *s = p2; *s; s++) line[o++] = *s;
    const char *ch = (m->channels == 2) ? "Stereo" : "Mono";
    for (const char *s = ch; *s; s++) line[o++] = *s;
    line[o] = 0;
    fill_rect(0, 29, 240, 10, MENU_BG);
    draw_str(8, 31, line, TEXT_NORMAL, 1);
    {
        char cpu[16];
        cpu[0] = 0;
        str_append(cpu, sizeof(cpu), "CPU ");
        fmt_u32(num, sizeof(num), m->load_permille / 10);
        str_append(cpu, sizeof(cpu), num);
        str_append(cpu, sizeof(cpu), "%");
        if (8 + str_width_px(line) + str_width_px(cpu) <= 232)
            draw_str_right(232, 31, cpu, TEXT_NORMAL);
    }
}
/* Long metadata lines marquee-scroll while playing: hold at the
 * start, step one character every ~150 ms, hold at the end, wrap.
 * Only the line band is repainted, and only when its offset changes. */
#define META_FIT 29        /* chars that fit from x=8 on 240px screen */
#define META_HOLD 8        /* scroll ticks to hold at each end */
static char meta_shown[3][64] __attribute__((section(".sbss")));
static int meta_last_off[3] = { -1, -1, -1 };
static uint64_t meta_base_samp;
static void draw_meta_line(int idx, int y, const char *s, uint32_t tick)
{
    int len = (int)strlen(s);
    int off = 0;
    if (len > META_FIT) {
        int maxoff = len - META_FIT;
        uint32_t cyc = (uint32_t)(maxoff + 2 * META_HOLD);
        uint32_t pos = cyc ? tick % cyc : 0;
        if (pos >= (uint32_t)META_HOLD)
            off = (int)(pos - META_HOLD);
        if (off > maxoff) off = maxoff;
    }
    if (meta_last_off[idx] == off && strcmp_n(meta_shown[idx], s) == 0)
        return;
    fill_rect(0, y - 2, 240, 11, MENU_BG);
    if (len > META_FIT) {
        char tmp[META_FIT + 1];
        int i;
        for (i = 0; i < META_FIT && s[off + i]; i++) tmp[i] = s[off + i];
        tmp[i] = 0;
        draw_str(8, y, tmp, TEXT_NORMAL, 1);
    } else if (len) {
        draw_str(8, y, s, TEXT_NORMAL, 1);
    }
    str_copy(meta_shown[idx], s, sizeof(meta_shown[idx]));
    meta_last_off[idx] = off;
}
static void player_meta_scroll_update(Mp3 *m)
{
    static const int ys[3] = { 4, 13, 22 };
    int i;
    if (!m->playing) return; /* scroll only while playing */
    /* Pace by elapsed playback samples (~150 ms per step), not loop
     * iterations: under decode load one loop iteration spans several
     * vblanks, so iteration-counted ticks crawled (a long title sat at
     * offset 0/1 for many seconds on hardware). */
    uint32_t tick = 0;
    if (m->rate) {
        uint64_t d = elapsed_samples(m) - meta_base_samp;
        tick = (uint32_t)((d * 7ull) / m->rate);
    }
    for (i = 0; i < 3; i++)
        draw_meta_line(i, ys[i], meta_shown[i], tick);
}
static void draw_player_meta(Mp3 *m)
{
    fill_rect(0, 0, 240, 160, MENU_BG);
    meta_base_samp = elapsed_samples(m);
    meta_last_off[0] = meta_last_off[1] = meta_last_off[2] = -1;
    /* Line order: title, album name only (no year/genre), artist. */
    draw_meta_line(0, 4, m->meta.title, 0);
    draw_meta_line(1, 13, m->meta.album, 0);
    draw_meta_line(2, 22, m->meta.artist, 0);
    draw_player_info(m);
    menu_bottom();
    draw_album_art(m);
}
static void draw_player_progress(Mp3 *m)
{
    char a[16], b[16];
    uint64_t disp_samp = elapsed_samples(m);
    uint64_t dec_samp = m->base_sample + m->write_head;
    if (disp_samp > dec_samp) disp_samp = dec_samp;
    uint32_t el = m->rate ? (uint32_t)(disp_samp / m->rate) : 0;
    if (m->duration_sec && el > m->duration_sec) el = m->duration_sec;
    uint32_t rem = 0;
    int have_dur = m->duration_sec > 0;
    if (have_dur) rem = (el < m->duration_sec) ? (m->duration_sec - el) : 0;
    fmt_mmss(a, sizeof(a), el);
    if (have_dur) {
        char t[16];
        fmt_mmss(t, sizeof(t), rem);
        b[0] = '-'; b[1] = 0;
        str_append(b, sizeof(b), t);
    } else {
        str_copy(b, "--:--", sizeof(b));
    }
    fill_rect(0, 68, 240, 16, MENU_BG);
    draw_str(8, 70, a, TEXT_NORMAL, 1);
    draw_str_right(232, 70, b, TEXT_NORMAL);
    fill_rect(8, 81, 224, 3, RGB15(4, 6, 10));
    if (have_dur && m->duration_sec > 0) {
        uint32_t w = (uint32_t)(((uint64_t)el * 224ull) / m->duration_sec);
        if (w > 224) w = 224;
        if (w) fill_rect(8, 81, (int)w, 3, TEXT_HILITE);
    }
}

/* ---------------- menus (L+R), PocketNES style ---------------- */
static int controls_framed;
static void draw_controls_page(int page)
{
    /* Two columns drawn separately: keys at x=8, actions at x=104, so
     * the longest key (Left/Right, ends x=88) never flows into the
     * action column. Text is mixed case like the rest of the menus. */
    static const char *const cp1[][2] = {
        { "While playing:", "" },
        { "Up/Down", "Select control" },
        { "A", "Confirm" },
        { "Left/Right", "Seek 10 sec" },
        { "L", "Previous track" },
        { "R", "Next track" },
        { "Start", "Pause / resume" },
        { "B", "Back to browser" },
    };
    static const char *const cp2[][2] = {
        { "Browser / menu:", "" },
        { "Up/Down", "Select" },
        { "A", "Play / confirm" },
        { "L/R", "Page (browser)" },
        { "L+R", "Menu" },
        { "B", "Back / exit" },
    };
    static const char *const (*const pages[2])[2] = { cp1, cp2 };
    static const int counts[2] = { 8, 6 };
    char pb[9];
    if (!controls_framed) { menu_frame("Controls"); controls_framed = 1; }
    else fill_rect(8, 36, 224, 110, MENU_BG);
    pb[0] = 'P'; pb[1] = 'a'; pb[2] = 'g'; pb[3] = 'e'; pb[4] = ' ';
    pb[5] = (char)('1' + page); pb[6] = '/'; pb[7] = '2'; pb[8] = 0;
    fill_rect(168, 6, 64, 8, MENU_BG);
    draw_str(172, 6, pb, TEXT_NORMAL, 1);
    for (int i = 0; i < counts[page]; i++) {
        uint16_t col = i == 0 ? TEXT_HILITE : TEXT_NORMAL;
        draw_str(8, 38 + i * 10, pages[page][i][0], col, 1);
        if (pages[page][i][1][0])
            draw_str(104, 38 + i * 10, pages[page][i][1], col, 1);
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
        if (pressed & (KEY_RIGHT | KEY_DOWN | KEY_A)) { page = (page + 1) & 1; draw_controls_page(page); }
        else if (pressed & (KEY_LEFT | KEY_UP)) { page = (page + 1) & 1; draw_controls_page(page); }
    }
}
static void run_other_settings(void)
{
    uint16_t prev = keys_now();
    menu_frame("Other Settings");
    menu_lines_invalidate();
    for (;;) {
        char line[40];
        str_copy(line, "Auto Next Track: ", sizeof(line));
        str_append(line, sizeof(line), opt_auto_next ? "ON" : "OFF");
        menu_line(0, 40, line, 1);
        uint16_t keys, pressed;
        wait_vblank();
        keys = keys_now();
        if (menu_lr_combo(keys, prev)) return;
        pressed = (uint16_t)(keys & ~(uint16_t)prev);
        prev = keys;
        if (pressed & KEY_B) return;
        if (pressed & (KEY_A | KEY_LEFT | KEY_RIGHT)) opt_auto_next = !opt_auto_next;
    }
}
static void run_about_menu(void)
{
    int y = 44;
    uint16_t prev;
    menu_frame("About");
    draw_str(8, y, "Version ", TEXT_NORMAL, 1);
    draw_str(8 + 8 * 8, y, GBAMP3_VERSION_STRING, TEXT_HILITE, 1);
    y += 14;
    draw_str(8, y, "MP3 player for DSSMM kernels", TEXT_NORMAL, 1); y += 10;
    draw_str(8, y, "Base: GBAvid skeleton", TEXT_NORMAL, 1); y += 10;
    draw_str(8, y, "Decoder: Helix by Lefucjusz", TEXT_NORMAL, 1); y += 10;
    draw_str(8, y, "SD core: gbaSD by Xinon232", TEXT_NORMAL, 1); y += 10;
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
/* Returns 1 if EXIT was selected, 0 to resume caller screen. */
static int run_main_menu(void)
{
    static const char *const items[] = {
        "Resume", "Controls->", "Other Settings->", "About->", "Exit"
    };
    int sel = 0;
    uint16_t prev = keys_now();
    menu_frame(0);
    menu_lines_invalidate();
    for (;;) {
        int chosen = 0, done = 0;
        for (int i = 0; i < 5; i++)
            menu_line(i, 61 + i * 10, items[i], i == sel);
        while (!done) {
            uint16_t keys, pressed;
            wait_vblank();
            keys = keys_now();
            if (menu_lr_combo(keys, prev)) return 0;
            pressed = (uint16_t)(keys & ~(uint16_t)prev);
            prev = keys;
            if (pressed & KEY_B) return 0;
            if (pressed & KEY_UP) { sel = (sel + 4) % 5; done = 1; }
            else if (pressed & KEY_DOWN) { sel = (sel + 1) % 5; done = 1; }
            else if (pressed & KEY_A) { chosen = 1; done = 1; }
        }
        if (!chosen) continue;
        if (sel == 0) return 0;
        if (sel == 1) { run_controls_menu(); prev = keys_now(); menu_frame(0); menu_lines_invalidate(); continue; }
        if (sel == 2) { run_other_settings(); prev = keys_now(); menu_frame(0); menu_lines_invalidate(); continue; }
        if (sel == 3) { run_about_menu(); prev = keys_now(); menu_frame(0); menu_lines_invalidate(); continue; }
        return 1;
    }
}

/* ---------------- player loop ---------------- */
#define PA_BROWSER 0
#define PA_NEXT    1
#define PA_PREV    2
#define CTRL_COUNT 7
static void player_seek_rel(int seconds)
{
    uint64_t cur = elapsed_samples(&mp3);
    int64_t tgt = (int64_t)cur + (int64_t)seconds * (int64_t)mp3.rate;
    uint64_t mx = mp3.duration_sec ? (uint64_t)mp3.duration_sec * mp3.rate : UINT64_MAX;
    if (tgt < 0) tgt = 0;
    if ((uint64_t)tgt > mx && mx != UINT64_MAX) tgt = (int64_t)mx;
    {
        int was_playing = mp3.playing;
        seek_to_sample(&mp3, (uint64_t)tgt);
        if (was_playing) audio_hardware_start(&mp3);
    }
}
static int player_loop(void)
{
    int sel = 0;
    int starved = 0;
    uint16_t prev = keys_now();
    uint16_t prev_eff = prev;
    key_poll_reset(); /* discard presses made before entering */
    uint32_t frame_no = 0;
    uint32_t last_load_shown = 0xFFFFFFFFu;
    draw_player_meta(&mp3);
    menu_lines_invalidate();
    for (int b = 0; b < EQ_BANDS; b++) { eq_mag[b] = 0; eq_disp[b] = 0; eq_peak[b] = 0; eq_last_h[b] = -1; eq_last_pk[b] = -1; }
    eq_last_played = 0;
    eq_draw();
    draw_player_progress(&mp3);
    if (!mp3.playing && !mp3.ended) audio_hardware_start(&mp3);
    for (;;) {
        mp3_fill_ring(&mp3);
        wait_vblank();
        frame_no++;
        if (mp3.playing) samples_account(&mp3);
        if (mp3.playing &&
            (int32_t)(mp3.samples_played - mp3.dma_base) >= (int32_t)(AUDIO_RING_PERIOD + 128u))
            audio_start_dma_at(&mp3);
        /* Ring starvation: samples_played is timer-derived and free-runs
         * ahead of decode under sustained >100% load; DMA then reads
         * unwritten ring (DC silence with burst garbage). Freeze the
         * playback clock instead: stop DMA/timers until the ring is
         * refilled at full decode pace, then resume in place. Playback
         * pauses briefly rather than emitting silence/noise. */
        if (!mp3.playing) starved = 0;
        if (mp3.playing && !starved && !mp3.dec_eof &&
            (int32_t)(mp3.write_head - mp3.samples_played) < 2048) {
            stop_audio();
            starved = 1;
        }
        if (starved) {
            for (int i = 0; i < 4; i++) {
                key_poll();
                if (mp3_decode_one(&mp3) == 0) break;
            }
            if (mp3.dec_eof ||
                (int32_t)(mp3.write_head - mp3.samples_played) >= 24576) {
                audio_restart_at_current(&mp3);
                starved = 0;
            }
        }
        /* Track end: input exhausted and every decoded sample played. */
        if (mp3.playing && mp3.dec_eof &&
            mp3.samples_played >= mp3.write_head) {
            stop_audio();
            mp3.playing = 0;
            mp3.ended = 1;
            if (opt_auto_next) return PA_NEXT;
        }
        uint16_t keys = keys_now();
        key_poll();
        uint16_t latched = take_key_edges();
        uint16_t eff = (uint16_t)(keys | latched);
        int combo = menu_lr_combo(eff, prev_eff);
        uint16_t pressed = (uint16_t)((keys & ~(uint16_t)prev) | latched);
        if (combo) {
            int was_playing = mp3.playing;
            stop_audio();
            mp3.playing = 0;
            if (run_main_menu()) gbamp3_exit();
            prev = keys_now();
            prev_eff = prev;
            key_poll_reset(); /* discard menu-time presses */
            if (was_playing) audio_restart_at_current(&mp3);
            /* Menu painted over the screen: redraw player. */
            draw_player_meta(&mp3);
            menu_lines_invalidate();
            eq_draw();
            draw_player_progress(&mp3);
            continue;
        }
        prev = keys;
        prev_eff = eff;
        if (pressed & KEY_B) { stop_audio(); mp3.playing = 0; return PA_BROWSER; }
        if (pressed & KEY_L) { stop_audio(); mp3.playing = 0; return PA_PREV; }
        if (pressed & KEY_R) { stop_audio(); mp3.playing = 0; return PA_NEXT; }
        if (pressed & KEY_UP) sel = (sel + CTRL_COUNT - 1) % CTRL_COUNT;
        else if (pressed & KEY_DOWN) sel = (sel + 1) % CTRL_COUNT;
        else if (pressed & KEY_LEFT) {
            if (sel == 6) { opt_volume -= 5; if (opt_volume < 0) opt_volume = 0; }
            else player_seek_rel(-10);
        } else if (pressed & KEY_RIGHT) {
            if (sel == 6) { opt_volume += 5; if (opt_volume > 100) opt_volume = 100; }
            else player_seek_rel(+10);
        } else if (pressed & KEY_START) {
            if (mp3.playing) { stop_audio(); mp3.playing = 0; }
            else if (mp3.ended) { seek_to_sample(&mp3, 0); audio_hardware_start(&mp3); }
            else audio_restart_at_current(&mp3);
        } else if (pressed & KEY_A) {
            if (sel == 0) { /* Play / Pause */
                if (mp3.playing) { stop_audio(); mp3.playing = 0; }
                else if (mp3.ended) { seek_to_sample(&mp3, 0); audio_hardware_start(&mp3); }
                else audio_restart_at_current(&mp3);
            } else if (sel == 1) { /* Stop */
                stop_audio(); mp3.playing = 0;
                seek_to_sample(&mp3, 0);
            } else if (sel == 2) { stop_audio(); mp3.playing = 0; return PA_PREV; }
            else if (sel == 3) { stop_audio(); mp3.playing = 0; return PA_NEXT; }
            else if (sel == 4) player_seek_rel(-10);
            else if (sel == 5) player_seek_rel(+10);
            else if (sel == 6) { opt_volume += 10; if (opt_volume > 100) opt_volume = 10; }
        }
        /* Controls list (cached lines; dynamic labels repaint on change). */
        {
            char items[CTRL_COUNT][32];
            str_copy(items[0], mp3.playing ? "Pause" : "Play", sizeof(items[0]));
            str_copy(items[1], "Stop", sizeof(items[1]));
            str_copy(items[2], "Previous Track", sizeof(items[2]));
            str_copy(items[3], "Next Track", sizeof(items[3]));
            str_copy(items[4], "Seek Back 10s", sizeof(items[4]));
            str_copy(items[5], "Seek Forward 10s", sizeof(items[5]));
            str_copy(items[6], "Volume: ", sizeof(items[6]));
            char num[8];
            fmt_u32(num, sizeof(num), (uint32_t)opt_volume);
            str_append(items[6], sizeof(items[6]), num);
            str_append(items[6], sizeof(items[6]), "%");
            for (int i = 0; i < CTRL_COUNT; i++)
                menu_line_w(4 + i, 88 + i * 9, items[i], i == sel, 168);
        }
        /* Album art is static while playing: it is drawn by
         * draw_player_meta() (on load and after the menu repaints the
         * screen), not copied to VRAM every frame. */
        /* EQ Goertzel is software-float heavy on ARM7; at high decode
         * load it alone can push total CPU over 100% and starve the
         * ring, so drop it under load (bars simply stop updating). */
        /* Analyzer scheduling by elapsed timer ticks (1 tick ~61 us),
         * not loop iterations: iterations stretch under decode load,
         * which made the old every-6th-iteration update crawl at
         * exactly the moments it should stay fluid. ~60 fps when load
         * is low, ~30 fps mid-range, off above 85% (fixed-point
         * Goertzel keeps the cost small in either case). */
        /* Analyzer reads the ring at the playback position, so every
         * vblank brings genuinely new samples (no chunk-rate stepping).
         * Update every vblank while decode load is low, every 2nd
         * vblank (~30 fps) up to 95% load, off only near saturation
         * where the fixed-point Goertzel could starve the ring. */
        if (mp3.playing && mp3.load_permille < 950u) {
            int every2 = mp3.load_permille >= 800u;
            if (!every2 || (frame_no & 1u) == 0) {
                eq_update(&mp3);
                eq_draw();
            }
        }
        player_meta_scroll_update(&mp3);
        if ((frame_no % 15u) == 0) {
            load_meter_update(mp3.decoded_total);
            if (mp3.load_permille / 10u != last_load_shown) {
                last_load_shown = mp3.load_permille / 10u;
                draw_player_info(&mp3);
            }
            draw_player_progress(&mp3);
        }
    }
}

/* Play starting at entry idx; L/R/auto advance skips entries whose
 * load_track probe fails (not playable MP3). Returns the browser index
 * to show afterwards, or -1 when nothing playable was found. */
static int play_from(int start_idx)
{
    int dir = 1;
    int cur = start_idx;
    int tried = 0;
    while (tried < entry_count) {
        if (load_track(&mp3, &entries[cur]) == 0) {
            int act = player_loop();
            unload_track(&mp3);
            if (act == PA_BROWSER) return cur;
            dir = (act == PA_PREV) ? -1 : 1;
            cur += dir;
            if (cur < 0) cur = entry_count - 1;
            if (cur >= entry_count) cur = 0;
            tried = 0;
            continue;
        }
        /* Not playable: skip in current direction, and tell the user
           the file they picked was skipped (first failure only, so the
           footer is not overwritten by later automatic skips). */
        if (tried == 0)
            str_copy(browser_status, "SKIPPED: NOT PLAYABLE MP3", sizeof(browser_status));
        cur += dir;
        if (cur < 0) cur = entry_count - 1;
        if (cur >= entry_count) cur = 0;
        tried++;
    }
    return -1;
}

/* ---------------- kernel exit (patterns from gbavid plugin) ---------------- */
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
static void gbamp3_exit(void)
{
    stop_audio();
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

/* ---------------- browser ---------------- */
/* Last-drawn browser state for incremental redraws: only rows whose
 * content/selection actually changed are repainted (menu_line cache
 * per row). A full draw (entry, or returning from the main menu or
 * the player, which overwrote the screen) clears once. */
static int br_last_sel = -1, br_last_top = -1, br_last_count = -1;
static int br_last_zero;
static char br_last_dir[PATH_CAP] __attribute__((section(".sbss")));
static char br_last_status[40] __attribute__((section(".sbss")));
static void draw_browser(int sel, int top, int full)
{
    const char *status = browser_status[0] ? browser_status
                                           : "A PLAY  B EXIT  L+R MENU";
    if (!full && sel == br_last_sel && top == br_last_top &&
        entry_count == br_last_count &&
        strcmp_n(br_last_dir, cur_dir) == 0 &&
        strcmp_n(br_last_status, status) == 0)
        return; /* nothing changed: repaint nothing */
    if (full) {
        char dtmp[PATH_CAP];
        menu_lines_invalidate();
        fill_rect(0, 0, 240, 160, MENU_BG);
        sanitize_to_ascii(dtmp, sizeof(dtmp), cur_dir);
        draw_str(8, 6, dtmp, TEXT_NORMAL, 1);
        menu_bottom();
    } else if (strcmp_n(br_last_dir, cur_dir) != 0) {
        char dtmp[PATH_CAP];
        fill_rect(0, 4, 240, 11, MENU_BG);
        sanitize_to_ascii(dtmp, sizeof(dtmp), cur_dir);
        draw_str(8, 6, dtmp, TEXT_NORMAL, 1);
    }
    for (int i = 0; i < 11; i++) {
        if (top + i < entry_count) {
            char ntmp[96];
            sanitize_to_ascii(ntmp, sizeof(ntmp), entries[top + i].name);
            menu_line(i, 20 + i * 10, ntmp, top + i == sel);
        }
        else
            menu_line(i, 20 + i * 10, "", 0); /* clear stale rows */
    }
    if (entry_count == 0 && (full || !br_last_zero)) {
        draw_str(8, 40, "NO .MP3 FILES FOUND", TEXT_NORMAL, 1);
        draw_str(8, 52, "PUT .MP3 FILES ON THE CARD", TEXT_NORMAL, 1);
    }
    if (full || strcmp_n(br_last_status, status) != 0) {
        int sx = (240 - str_width_px(status)) / 2;
        if (sx < 0) sx = 0;
        fill_rect(0, 138, 240, 11, MENU_BG);
        draw_str(sx, 140, status,
                 browser_status[0] ? TEXT_HILITE : TEXT_NORMAL, 1);
    }
    br_last_sel = sel;
    br_last_top = top;
    br_last_count = entry_count;
    br_last_zero = entry_count == 0;
    str_copy(br_last_dir, cur_dir, sizeof(br_last_dir));
    str_copy(br_last_status, status, sizeof(br_last_status));
}
/* Browser loop. Returns selected entry index on A; B exits to kernel. */
static int run_browser(int sel)
{
    int top = 0;
    if (sel >= 11) top = sel - 10;
    uint16_t prev = keys_now();
    uint16_t prev_eff = prev;
    key_poll_reset(); /* discard presses made before entering */
    draw_browser(sel, top, 1);
    for (;;) {
        wait_vblank();
        uint16_t keys = keys_now();
        key_poll();
        uint16_t latched = take_key_edges();
        uint16_t eff = (uint16_t)(keys | latched);
        int combo = menu_lr_combo(eff, prev_eff);
        uint16_t pressed = (uint16_t)((keys & ~(uint16_t)prev) | latched);
        if (combo) {
            if (run_main_menu()) gbamp3_exit();
            prev = keys_now();
            prev_eff = prev;
            key_poll_reset(); /* discard menu-time presses */
            draw_browser(sel, top, 1);
            continue;
        }
        prev = keys;
        prev_eff = eff;
        browser_status[0] = 0;
        if (pressed & KEY_B) gbamp3_exit();
        else if (entry_count == 0) { /* nothing to navigate */ }
        else if (pressed & KEY_UP) { if (sel > 0) sel--; }
        else if (pressed & KEY_DOWN) { if (sel < entry_count - 1) sel++; }
        else if (pressed & KEY_L) { sel -= 11; if (sel < 0) sel = 0; }
        else if (pressed & KEY_R) { sel += 11; if (sel >= entry_count) sel = entry_count - 1; if (sel < 0) sel = 0; }
        else if ((pressed & KEY_A) && entry_count > 0) return sel;
        else continue;
        if (sel < top) top = sel;
        if (sel >= top + 11) top = sel - 10;
        draw_browser(sel, top, 0);
    }
}

/* ---------------- entry ---------------- */
int main(void)
{
    REG_DISPCNT = 0x0403;
    REG_SOUNDCNT_X = 0;
    REG_SOUNDCNT_L = 0;
    REG_SOUNDCNT_H = 0;
    memset((void *)VRAM_FB, 0, 240 * 160 * 2);
    key_poll_reset();
    loading_screen();

    /* Selected-file strings from the kernel ABI ("plugin\0file\0path\0"
     * after the magic at 0x0203FBF8+8), same pattern as gbavid. */
    char abi_file[48];
    char abi_path[128];
    abi_file[0] = 0;
    abi_path[0] = 0;
    {
        const volatile uint32_t *abi = (const volatile uint32_t *)0x0203FBF8;
        if (abi[2] == 0xFAB0BABE && abi[3] == 2) {
            const volatile char *s = (const volatile char *)(abi + 4);
            char buf[160];
            int i;
            for (i = 0; i < 160; i++) buf[i] = s[i];
            buf[159] = 0; /* force termination: the ABI strings may fill the window */
            const char *p = buf;
            while (p < buf + 159 && *p) p++;
            if (p < buf + 159) p++;
            const char *base = p;
            const char *q = p;
            while (q < buf + 159 && *q) {
                if (*q == '/' || *q == '\\') base = q + 1;
                q++;
            }
            int o = 0;
            while (base[o] && o < 47) { abi_file[o] = base[o]; o++; }
            abi_file[o] = 0;
            if (q < buf + 159) {
                const char *full = q + 1;
                o = 0;
                while (full[o] && o < 126) {
                    char ch = full[o];
                    abi_path[o] = (ch == '\\') ? '/' : ch;
                    o++;
                }
                abi_path[o] = 0;
            }
        }
    }

    if (cart_sd_init() == 0 && f_mount(&g_fs, "", 0) == FR_OK) {
        /* Browser staged in the selected file's directory when the
         * kernel passed a path; otherwise root. No card-wide search:
         * the initial load only ever walks this one directory. */
        char start_dir[PATH_CAP];
        str_copy(start_dir, "/", sizeof(start_dir));
        if (abi_path[0]) {
            FILINFO fi;
            if (f_stat(abi_path, &fi) == FR_OK && (fi.fattrib & AM_DIR)) {
                /* Some kernels pass the file's directory, not the
                 * full file path: use it as-is. */
                str_copy(start_dir, abi_path, sizeof(start_dir));
            } else {
                const char *slash = NULL;
                for (const char *s = abi_path; *s; s++) if (*s == '/') slash = s;
                if (slash && slash != abi_path) {
                    int n = (int)(slash - abi_path);
                    if (n >= (int)sizeof(start_dir)) n = (int)sizeof(start_dir) - 1;
                    for (int i = 0; i < n; i++) start_dir[i] = abi_path[i];
                    start_dir[n] = 0;
                } else if (slash == abi_path) {
                    str_copy(start_dir, "/", sizeof(start_dir));
                }
            }
            if (start_dir[0] != '/') {
                char tmp[PATH_CAP];
                tmp[0] = '/'; tmp[1] = 0;
                str_append(tmp, sizeof(tmp), start_dir);
                str_copy(start_dir, tmp, sizeof(start_dir));
            }
        }
        scan_dir(start_dir);
        const char *path_base = "";
        if (abi_path[0]) {
            path_base = abi_path;
            for (const char *s = abi_path; *s; s++)
                if (*s == '/') path_base = s + 1;
        }
        const char *want = abi_file[0] ? abi_file : path_base;
        int have_sel = 0;
        for (int i = 0; i < entry_count && !have_sel; i++)
            if (name_matches_want(entries[i].name, abi_file) ||
                name_matches_want(entries[i].name, path_base)) have_sel = 1;
        /* No card-wide walk. With a kernel path, probe only the immediate
         * subdirectories of the staged directory (the path can point one
         * level above the file, or be truncated); without one, try the
         * standard music roots. Both are bounded. */
        if (!have_sel && abi_path[0]) {
            DIR d;
            FILINFO fno;
            if (f_opendir(&d, start_dir) == FR_OK) {
                int checked = 0;
                while (checked < 64) {
                    loading_anim(start_dir);
                    if (f_readdir(&d, &fno) != FR_OK || fno.fname[0] == 0) break;
                    if (!(fno.fattrib & AM_DIR) || fno.fname[0] == '.') continue;
                    char sub[PATH_CAP];
                    str_copy(sub, start_dir, sizeof(sub));
                    if (sub[0] == 0 || sub[strlen(sub) - 1] != '/')
                        str_append(sub, sizeof(sub), "/");
                    str_append(sub, sizeof(sub), fno.fname);
                    checked++;
                    if (dir_has_mp3(sub, want)) { scan_dir(sub); break; }
                }
                f_closedir(&d);
            }
        } else if (!have_sel) {
            static const char *const roots[] = { "/MUSIC", "/MP3", "/MEDIA", "/AUDIO", "/ROMS" };
            for (unsigned r = 0; r < sizeof(roots) / sizeof(roots[0]); r++)
                if (dir_has_mp3(roots[r], want)) { scan_dir(roots[r]); break; }
        }
        const char *cands[2] = { abi_file, path_base };
        int sel = -1;
        for (int t = 0; t < 2 && sel < 0; t++)
            if (cands[t][0])
                for (int i = 0; i < entry_count; i++)
                    if (name_equal_ci(entries[i].name, cands[t])) { sel = i; break; }
        for (int t = 0; t < 2 && sel < 0; t++)
            for (int i = 0; i < entry_count; i++)
                if (name_matches_want(entries[i].name, cands[t])) { sel = i; break; }
        if (sel < 0) sel = 0;
        for (;;) {
            int idx = run_browser(sel);
            int back = play_from(idx);
            if (back >= 0) sel = back;
            else {
                str_copy(browser_status, "NO PLAYABLE MP3 FILE", sizeof(browser_status));
                sel = idx;
            }
        }
    }

    fill_rect(0, 0, 240, 160, RGB15(0, 0, 0));
    draw_str(48, 70, "NO SD CARD", RGB15(31, 18, 18), 2);
    draw_str(56, 92, "B TO EXIT", TEXT_NORMAL, 1);
    {
        uint16_t prev = keys_now();
        for (;;) {
            wait_vblank();
            uint16_t keys = keys_now();
            if ((keys & ~prev) & KEY_B) gbamp3_exit();
            prev = keys;
        }
    }
    return 0;
}

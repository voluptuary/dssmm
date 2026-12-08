/* SPDX-License-Identifier: GPL-2.0-or-later */
/* gbavid: AGV video player plugin for DSSMM (PogoShell) kernels.
 * Frame decode, audio ring/DMA pacing and the 5x7 font are adapted from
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
#define GBAVID_VERSION_STRING "1.0"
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

/* Compact 5x7 ASCII font (from upstream player_sd.c, chars 32..95). */
static const uint8_t font5x7[64][5] = {
    {0x00,0x00,0x00,0x00,0x00}, // ' '
    {0x00,0x00,0x5F,0x00,0x00}, // '!'
    {0x00,0x07,0x00,0x07,0x00}, // '"'
    {0x14,0x7F,0x14,0x7F,0x14}, // '#'
    {0x24,0x2A,0x7F,0x2A,0x12}, // '$'
    {0x23,0x13,0x08,0x64,0x62}, // '%'
    {0x36,0x49,0x55,0x22,0x50}, // '&'
    {0x00,0x05,0x03,0x00,0x00}, // '\''
    {0x00,0x1C,0x22,0x41,0x00}, // '('
    {0x00,0x41,0x22,0x1C,0x00}, // ')'
    {0x14,0x08,0x3E,0x08,0x14}, // '*'
    {0x08,0x08,0x3E,0x08,0x08}, // '+'
    {0x00,0x50,0x30,0x00,0x00}, // ','
    {0x08,0x08,0x08,0x08,0x08}, // '-'
    {0x00,0x60,0x60,0x00,0x00}, // '.'
    {0x20,0x10,0x08,0x04,0x02}, // '/'
    {0x3E,0x51,0x49,0x45,0x3E}, // '0'
    {0x00,0x42,0x7F,0x40,0x00}, // '1'
    {0x42,0x61,0x51,0x49,0x46}, // '2'
    {0x21,0x41,0x45,0x4B,0x31}, // '3'
    {0x18,0x14,0x12,0x7F,0x10}, // '4'
    {0x27,0x45,0x45,0x45,0x39}, // '5'
    {0x3C,0x4A,0x49,0x49,0x30}, // '6'
    {0x01,0x71,0x09,0x05,0x03}, // '7'
    {0x36,0x49,0x49,0x49,0x36}, // '8'
    {0x06,0x49,0x49,0x29,0x1E}, // '9'
    {0x00,0x36,0x36,0x00,0x00}, // ':'
    {0x00,0x56,0x36,0x00,0x00}, // ';'
    {0x08,0x14,0x22,0x41,0x00}, // '<'
    {0x14,0x14,0x14,0x14,0x14}, // '='
    {0x00,0x41,0x22,0x14,0x08}, // '>'
    {0x02,0x01,0x51,0x09,0x06}, // '?'
    {0x32,0x49,0x79,0x41,0x3E}, // '@'
    {0x7E,0x11,0x11,0x11,0x7E}, // 'A'
    {0x7F,0x49,0x49,0x49,0x36}, // 'B'
    {0x3E,0x41,0x41,0x41,0x22}, // 'C'
    {0x7F,0x41,0x41,0x22,0x1C}, // 'D'
    {0x7F,0x49,0x49,0x49,0x41}, // 'E'
    {0x7F,0x09,0x09,0x09,0x01}, // 'F'
    {0x3E,0x41,0x49,0x49,0x7A}, // 'G'
    {0x7F,0x08,0x08,0x08,0x7F}, // 'H'
    {0x00,0x41,0x7F,0x41,0x00}, // 'I'
    {0x20,0x40,0x41,0x3F,0x01}, // 'J'
    {0x7F,0x08,0x14,0x22,0x41}, // 'K'
    {0x7F,0x40,0x40,0x40,0x40}, // 'L'
    {0x7F,0x02,0x0C,0x02,0x7F}, // 'M'
    {0x7F,0x04,0x08,0x10,0x7F}, // 'N'
    {0x3E,0x41,0x41,0x41,0x3E}, // 'O'
    {0x7F,0x09,0x09,0x09,0x06}, // 'P'
    {0x3E,0x41,0x51,0x21,0x5E}, // 'Q'
    {0x7F,0x09,0x19,0x29,0x46}, // 'R'
    {0x46,0x49,0x49,0x49,0x31}, // 'S'
    {0x01,0x01,0x7F,0x01,0x01}, // 'T'
    {0x3F,0x40,0x40,0x40,0x3F}, // 'U'
    {0x1F,0x20,0x40,0x20,0x1F}, // 'V'
    {0x3F,0x40,0x38,0x40,0x3F}, // 'W'
    {0x63,0x14,0x08,0x14,0x63}, // 'X'
    {0x07,0x08,0x70,0x08,0x07}, // 'Y'
    {0x61,0x51,0x49,0x45,0x43}, // 'Z'
    {0x00,0x7F,0x41,0x41,0x00}, // '['
    {0x02,0x04,0x08,0x10,0x20}, // '\\'
    {0x00,0x41,0x41,0x7F,0x00}, // ']'
    {0x18,0x30,0x60,0x18,0x06}, // '^' (5x7 checkmark)
    {0x40,0x40,0x40,0x40,0x40}, // '_'
};

static void draw_char(int x, int y, char c, uint16_t fg, int scale)
{
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c < 32 || c > 95) c = '?';
    const uint8_t *glyph = font5x7[c - 32];
    for (int col = 0; col < 5; col++) {
        uint8_t bits = glyph[col];
        for (int row = 0; row < 7; row++) {
            if (bits & (1 << row))
                fill_rect(x + col * scale, y + row * scale, scale, scale, fg);
        }
    }
}
static void draw_str(int x, int y, const char *s, uint16_t fg, int scale)
{
    while (*s) {
        draw_char(x, y, *s++, fg, scale);
        x += 6 * scale;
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
    draw_str(8, 8, line, RGB15(31, 31, 31), 1);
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
    fill_rect(0, 0, 240, 160, RGB15(1, 2, 6));
    draw_str(8, 6, "GBAVID", RGB15(31, 28, 10), 2);
    draw_str(8, 26, title, RGB15(18, 24, 24), 1);
}

static void menu_footer(const char *s)
{
    draw_str(8, 150, s, RGB15(14, 14, 14), 1);
}

static void draw_controls_page(int page)
{
    static const char *const cp1[] = {
        "START/A  PAUSE / RESUME",
        "SELECT   HUD ON/OFF",
        "LEFT     SEEK -15 SEC",
        "RIGHT    SEEK +15 SEC",
        "L        SEEK -30 SEC",
        "R        SEEK +30 SEC",
        "B        EXIT PLAYER",
        "L+R      OPEN MENU",
    };
    static const char *const cp2[] = {
        "UP/DOWN  SELECT VIDEO",
        "L/R      PAGE BY 11",
        "A        PLAY",
        "B        EXIT",
        "",
        "ONE .AGV ON CARD AUTO-PLAYS",
        "LARGE FILES STREAM FROM SD",
    };
    static const char *const cp3[] = {
        "UP/DOWN  SELECT",
        "A        CONFIRM",
        "B OR L+R BACK / CLOSE",
        "",
        "WHILE PAUSED:",
        "LEFT/RIGHT SEEK -/+15 SEC",
        "L/R        SEEK -/+30 SEC",
    };
    static const char *const *const pages[3] = { cp1, cp2, cp3 };
    static const int counts[3] = { 8, 7, 7 };
    char pb[9];
    int i;
    menu_frame("CONTROLS");
    pb[0] = 'P'; pb[1] = 'A'; pb[2] = 'G'; pb[3] = 'E'; pb[4] = ' ';
    pb[5] = (char)('1' + page); pb[6] = '/'; pb[7] = '3'; pb[8] = 0;
    draw_str(186, 26, pb, RGB15(14, 14, 14), 1);
    for (i = 0; i < counts[page]; i++)
        draw_str(16, 48 + i * 11, pages[page][i], RGB15(22, 22, 22), 1);
    menu_footer("L/R/A NEXT  B BACK");
}

static void run_controls_menu(void)
{
    int page = 0;
    uint16_t prev = keys_now();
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
    menu_frame("ABOUT");
    draw_str(16, y, "VERSION ", RGB15(22, 22, 22), 1);
    draw_str(16 + 8 * 6, y, GBAVID_VERSION_STRING, RGB15(31, 31, 31), 1);
    y += 10;
    draw_str(16, y, "BUILD ", RGB15(22, 22, 22), 1);
    menu_draw_u32(16 + 6 * 6, y, (uint32_t)GBAVID_BUILD_NUMBER, RGB15(31, 31, 31));
    y += 14;
    draw_str(16, y, "AGV PLAYER FOR DSSMM KERNELS", RGB15(22, 22, 22), 1); y += 10;
    draw_str(16, y, "PLAYER BASE: ARGIE EZ-FLASH", RGB15(22, 22, 22), 1); y += 10;
    draw_str(16, y, "AGV SOURCES (GBAVIDEO)", RGB15(22, 22, 22), 1); y += 10;
    draw_str(16, y, "SD CORE: GBASD BY XINON232", RGB15(22, 22, 22), 1); y += 10;
    draw_str(16, y, "EZ DRIVER: JARRAR", RGB15(22, 22, 22), 1); y += 10;
    draw_str(16, y, "SC DRIVER: GUILLEN FANDOS", RGB15(22, 22, 22), 1); y += 10;
    draw_str(16, y, "FATFS: CHAN", RGB15(22, 22, 22), 1); y += 10;
    draw_str(16, y, "PLUGIN PORT: THIS REPO", RGB15(22, 22, 22), 1);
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

/* Returns 1 if EXIT was selected, 0 to resume playback/browser. */
static int run_gbavid_menu(void)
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
                draw_str(52, y, ">", RGB15(31, 31, 10), 1);
            }
            draw_str(64, y, items[i],
                     (i == sel) ? RGB15(31, 31, 10) : RGB15(22, 22, 22), 1);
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


/* ---------------- playback loop ---------------- */
/* Returns on B (exit plugin) — caller decides browser vs kernel exit. */
static void play_stream(Player *p, uint32_t init_frame)
{
    uint32_t total = p->total_frames;
    uint32_t cur_frame = init_frame;
    uint32_t audio_stream_start = 0, audio_write_head = 0, audio_dma_base = 0;
    int show_hud = 0;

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
            if (pressed & KEY_B) { stop_audio(); return; }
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
            fill_rect(64, 66, 112, 26, RGB15(3, 3, 4));
            draw_str(70, 71, "PAUSED (A:PLAY)", RGB15(30, 30, 28), 1);
            draw_str(70, 81, "B:EXIT  L+R:MENU", RGB15(18, 28, 18), 1);
            for (;;) {
                wait_vblank();
                uint16_t pk = keys_now();
                uint16_t pn = pk & ~(uint16_t)prev_keys;
                if (menu_lr_combo(pk, prev_keys)) { menu_was_paused = 1; goto menu_now; }
                prev_keys = pk;
                if (pn & KEY_B) { return; }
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
            if (run_gbavid_menu()) gbavid_exit();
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

static void gbavid_exit(void)
{
    stop_audio();
    /* SuperCard kernels: firmware return stub (pattern from a26/ui.c).
     * Skipped entirely on known EZ-Flash carts: the probe reads the
     * 0x09800000 window, which is PSRAM there, not an SC firmware image. */
    if (cart_kind != CART_EZFO && cart_kind != CART_EZFO_NO_CARD) {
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
    fill_rect(0, 0, 240, 160, RGB15(0, 0, 0));
    draw_str(44, 76, "POWER OFF TO RETURN", RGB15(31, 31, 31), 1);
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

static void scan_dir(const char *dir)
{
    DIR d;
    if (f_opendir(&d, dir) != FR_OK) return;
    FILINFO fno; /* gbaSD FatFs: fname[] holds the LFN when FF_USE_LFN > 0 */
    for (;;) {
        FRESULT fr = f_readdir(&d, &fno);
        if (fr != FR_OK || fno.fname[0] == 0) break;
        if (fno.fattrib & AM_DIR) continue;
        const char *name = fno.fname;
        if (!ends_with_ci(name, ".agv")) continue;
        {
            size_t dirlen = strlen(dir);
            size_t need = dirlen + ((dirlen && dir[dirlen - 1] != '/') ? 1u : 0u) + strlen(name);
            if (need >= 126) continue; /* would truncate path[128] */
        }
        if (entry_count >= MAX_ENTRIES) break;
        BrowserEntry *e = &entries[entry_count++];
        int o = 0;
        for (const char *s = dir; *s && o < 120; s++) e->path[o++] = *s;
        if (o && e->path[o - 1] != '/') e->path[o++] = '/';
        for (const char *s = name; *s && o < 126; s++) e->path[o++] = *s;
        e->path[o] = 0;
        o = 0;
        for (const char *s = name; *s && o < 46; s++) e->name[o++] = *s;
        e->name[o] = 0;
        e->size = fno.fsize;
    }
    f_closedir(&d);
}

static void draw_browser(int sel, int top)
{
    fill_rect(0, 0, 240, 160, RGB15(2, 2, 6));
    draw_str(8, 6, "GBAVID", RGB15(31, 28, 10), 2);
    draw_str(8, 26, "SELECT VIDEO", RGB15(18, 24, 18), 1);
    if (entry_count == 0) {
        draw_str(8, 48, "NO .AGV FILES FOUND", RGB15(31, 18, 18), 1);
        draw_str(8, 60, "PUT VIDEOS IN /ROMS", RGB15(20, 20, 20), 1);
    }
    for (int i = 0; i < 11 && top + i < entry_count; i++) {
        int idx = top + i;
        int y = 40 + i * 11;
        if (idx == sel) fill_rect(4, y - 2, 232, 10, RGB15(10, 18, 26));
        char buf[40];
        int o = 0;
        const char *n = entries[idx].name;
        while (n[o] && o < 34) { buf[o] = n[o]; o++; }
        buf[o] = 0;
        draw_str(idx == sel ? 16 : 8, y, buf,
                 idx == sel ? RGB15(31, 31, 31) : RGB15(20, 22, 20), 1);
        if (idx == sel) draw_str(6, y, ">", RGB15(31, 31, 10), 1);
    }
    draw_str(8, 150, "A PLAY  B EXIT  L+R MENU", RGB15(16, 16, 16), 1);
}

/* Play one SD file through the streaming backend (FatFs + gbaSD). */
static void play_sd_entry(const char *path, const char *name)
{
    Stream st;
    memset(&st, 0, sizeof(st));
    st.is_sd = 1;
    clmt[0] = 1024;
    if (f_open(&st.fil, path, FA_READ) != FR_OK) return;
    st.fil.cltbl = clmt;
    if (f_lseek(&st.fil, CREATE_LINKMAP) != FR_OK) st.fil.cltbl = NULL;
    st.file_size = f_size(&st.fil);
    Player p;
    if (player_init(&p, &st, name) == 0)
        play_stream(&p, 0);
    f_close(&st.fil);
}

/* Browser loop; returns only via gbavid_exit(). */
static void run_browser(void)
{
    entry_count = 0;
    scan_dir("/");
    scan_dir("/ROMS");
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

    /* Selected-file name from the kernel ABI strings ("plugin\0file\0"
     * after the magic at 0x0203FBF8+8). When the selected file was too
     * large to append, the kernel still passes its name (game size 0);
     * the SD browser below then plays the same-named entry directly. */
    char abi_file[40];
    abi_file[0] = 0;
    {
        const volatile uint32_t *abi = (const volatile uint32_t *)0x0203FBF8;
        if (abi[2] == 0xFAB0BABE && abi[3] == 2) {
            const volatile char *s = (const volatile char *)(abi + 4);
            char buf[128];
            int i;
            for (i = 0; i < 127; i++) {
                buf[i] = s[i];
                if (!s[i]) break;
            }
            buf[127] = 0;
            const char *p = buf;
            while (*p && p < buf + 127) p++;
            if (p < buf + 127) p++; /* past the NUL: file string starts here */
            const char *base = p;
            for (const char *q = p; *q; q++)
                if (*q == '/') base = q + 1;
            int o = 0;
            while (base[o] && o < 39) { abi_file[o] = base[o]; o++; }
            abi_file[o] = 0;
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
        entry_count = 0;
        scan_dir("/");
        scan_dir("/ROMS");
#ifdef GBAVID_SD_AUTOPLAY_LARGEST
        /* Test-only: play the largest .agv on the card (streaming proof
         * without menu navigation). Not built into the shipped plugin. */
        {
            int best = -1;
            uint64_t best_size = 0;
            for (int i = 0; i < entry_count; i++)
                if (entries[i].size > best_size) { best_size = entries[i].size; best = i; }
            if (best >= 0) play_sd_entry(entries[best].path, entries[best].name);
        }
        gbavid_exit();
#else
        {
            int played_named = 0;
            if (abi_file[0]) {
                for (int i = 0; i < entry_count; i++) {
                    if (name_equal_ci(entries[i].name, abi_file)) {
                        play_sd_entry(entries[i].path, entries[i].name);
                        played_named = 1;
                        break;
                    }
                }
            }
            if (!played_named && entry_count == 1)
                play_sd_entry(entries[0].path, entries[0].name);
        }
        run_browser();
#endif
    }

    fill_rect(0, 0, 240, 160, RGB15(0, 0, 0));
    draw_str(48, 70, "NO SD CARD", RGB15(31, 18, 18), 2);
    draw_str(56, 92, "B TO EXIT", RGB15(20, 20, 20), 1);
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

/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Original project: GBAtxt in voluptuary/pogo.gba; GPL-2.0-or-later, see LICENSES/. DSSMM modification: preserve edits on save failure and block overwriting files truncated at the editor cap. Date: 2026-12-18. */
/* GBAtxt: extremely lightweight text/.md viewer+editor plugin for DSSMM
 * (PogoShell) kernels. Skeleton adapted from gbamp3/gbavid in this
 * repository (GBAvid/GBAmp3 menu helpers, baked DSSMM font, FatFs/gbaSD SD access,
 * ABI selected-file handling, DSSMM kernel-exit paths); the editor,
 * browser and undo model are original code for this repository.
 * Modified in this repository; see Git history for details. */
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "ff.h"
#include "diskio.h"
#include "cart_io.h"
#include "font_dssmm.h"
#include "font8x8n.h"  /* PocketNES font: menus only (editor text uses DSSMM) */

#ifndef GBATXT_VERSION_STRING
#define GBATXT_VERSION_STRING "1.0.3"
#endif

#define REG_DISPCNT   (*(volatile uint16_t *)0x04000000)
#define REG_VCOUNT    (*(volatile uint16_t *)0x04000006)
#define REG_KEYINPUT  (*(volatile uint16_t *)0x04000130)
#define REG_DMA1CNT   (*(volatile uint32_t *)0x040000C4)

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
/* Resolved palette (Options menu): background black/white; text is
 * always the opposite of the background unless a font color other
 * than Default is selected. Highlight contrasts either way. */
static uint16_t col_bg = RGB15(1, 2, 6);
static uint16_t col_fg = RGB15(31, 31, 31);
static uint16_t col_hilite = RGB15(23, 31, 31);
static int opt_fontcolor; /* 0=Default 1=Green 2=Blue 3=Purple 4=Red 5=Yellow */
static int opt_white_bg;
static const char *const fontcolor_names[6] = {
    "Default", "Green", "Blue", "Purple", "Red", "Yellow"
};
static uint16_t fontcolor_rgb(int i)
{
    static const uint16_t c[6] = {
        0, RGB15(0, 31, 0), RGB15(0, 0, 31),
        RGB15(31, 0, 31), RGB15(31, 0, 0), RGB15(31, 31, 0)
    };
    return i ? c[i] : col_fg;
}
/* Settings persistence in cart SRAM: the DSSMM kernel flushes the
 * 64K SRAM window to this plugin's .sav file on return (the same
 * mechanism PocketNES game/config saves rely on). Byte-wise access
 * only (GBA SRAM bus is 8-bit). Layout at 0x0E000000:
 * [0..3] "GBTX" [4] version=1 [5] fontcolor [6] whitebg [7] checksum
 * (sum of bytes 0..6, mod 256). Invalid content -> defaults. */
#define SRAM_SETTINGS ((volatile uint8_t *)0x0E000000u)
static void settings_load(void)
{
    volatile uint8_t *s = SRAM_SETTINGS;
    uint8_t b[8];
    for (int i = 0; i < 8; i++) b[i] = s[i];
    if (b[0] != 'G' || b[1] != 'B' || b[2] != 'T' || b[3] != 'X') return;
    if (b[4] != 1) return;
    uint8_t sum = 0;
    for (int i = 0; i < 7; i++) sum += b[i];
    if (sum != b[7] || b[5] > 5 || b[6] > 1) return;
    opt_fontcolor = b[5];
    opt_white_bg = b[6];
}
static void settings_save(void)
{
    volatile uint8_t *s = SRAM_SETTINGS;
    uint8_t b[8];
    b[0] = 'G'; b[1] = 'B'; b[2] = 'T'; b[3] = 'X'; b[4] = 1;
    b[5] = (uint8_t)opt_fontcolor;
    b[6] = (uint8_t)opt_white_bg;
    uint8_t sum = 0;
    for (int i = 0; i < 7; i++) sum += b[i];
    b[7] = sum;
    for (int i = 0; i < 8; i++) s[i] = b[i];
}
static void opt_apply(void)
{
    col_bg = opt_white_bg ? RGB15(31, 31, 31) : RGB15(1, 2, 6);
    uint16_t def_fg = opt_white_bg ? RGB15(0, 0, 0) : RGB15(31, 31, 31);
    col_fg = opt_fontcolor ? fontcolor_rgb(opt_fontcolor) : def_fg;
    col_hilite = opt_fontcolor ? def_fg
                 : (opt_white_bg ? RGB15(0, 0, 20) : RGB15(23, 31, 31));
}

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
/* DSSMM font: 12 rows, advance 6 px (tilde 7). Callers keep glyphs on
 * screen; draw_char clips defensively at the right/bottom edges. */
static int glyph_w(unsigned char c) { return c == '~' ? 7 : 6; }
static void draw_char(int x, int y, char c, uint16_t fg)
{
    unsigned char uc = (unsigned char)c;
    if (uc < 32 || uc >= 127) uc = '?';
    const uint8_t *gl = font_dssmm[uc - 32];
    int w = glyph_w(uc);
    if (x < 0 || y < 0) return;
    if (w > 240 - x) w = 240 - x;
    for (int row = 0; row < 12; row++) {
        if (y + row >= 160) break;
        uint8_t bits = gl[row];
        uint16_t *dst = &VRAM_FB[(y + row) * 240 + x];
        for (int col = 0; col < w; col++)
            if (bits & (0x80u >> col)) dst[col] = fg;
    }
}
static void draw_str(int x, int y, const char *s, uint16_t fg)
{
    while (*s) {
        if (x < 240) draw_char(x, y, *s, fg);
        x += glyph_w((unsigned char)*s);
        s++;
    }
}
static int str_width_px(const char *s)
{
    int w = 0;
    while (*s) { w += glyph_w((unsigned char)*s); s++; }
    return w;
}

/* PocketNES 8x8 font (menus/browser/messages, as in GBAvid/GBAmp3):
 * 4bpp nibble glyphs with shade15 ramp, fixed 8 px advance. */
/* Blend fg toward bg by glyph nibble (ramp). Scaling fg toward black
 * (the old shade15) made black-on-white text look bloated: every
 * anti-alias edge pixel went solid black. Blending to bg gives proper
 * gray edges on any background; identical on the near-black default. */
static uint16_t shade_px(uint16_t fg, uint16_t bg, unsigned n)
{
    static const uint8_t ramp[16] = {
        0, 0, 15, 18, 22, 25, 28, 30, 31, 31, 31, 31, 31, 31, 31, 31
    };
    int k = ramp[n & 15];
    int r = (((bg & 31) * (31 - k)) + ((fg & 31) * k)) / 31;
    int g = ((((bg >> 5) & 31) * (31 - k)) + (((fg >> 5) & 31) * k)) / 31;
    int b = ((((bg >> 10) & 31) * (31 - k)) + (((fg >> 10) & 31) * k)) / 31;
    return RGB15(r, g, b);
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
static void draw_char_pn(int x, int y, char c, uint16_t fg)
{
    const uint8_t *glyph = font8x8n[font_tile_of((unsigned char)c)];
    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 8; col++) {
            unsigned nib = (glyph[row * 4 + (col >> 1)] >> (4 * (col & 1))) & 0xFu;
            if (nib)
                fill_rect(x + col, y + row, 1, 1, shade_px(fg, col_bg, nib));
        }
    }
}
static void draw_str_pn(int x, int y, const char *s, uint16_t fg)
{
    while (*s) {
        if (x < 240) draw_char_pn(x, y, *s, fg);
        s++;
        x += 8;
    }
}
static int str_width_pn(const char *s) { return (int)strlen(s) * 8; }

/* ---------------- PocketNES-style menu helpers ---------------- */
static void menu_bottom(void)
{
    const char *s = "GBAtxt v" GBATXT_VERSION_STRING;
    draw_str_pn((240 - str_width_pn(s)) / 2, 152, s, col_fg);
}
static void menu_frame(const char *title)
{
    fill_rect(0, 0, 240, 160, col_bg);
    if (title) draw_str_pn(8, 6, title, col_fg);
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
static void menu_line(int idx, int y, const char *s, int sel)
{
    if (idx < 0 || idx >= MENU_CACHE_LINES) idx = MENU_CACHE_LINES - 1;
    if (menu_linecache_ok[idx] && menu_linecache_sel[idx] == (uint8_t)sel &&
        strcmp_n(menu_linecache[idx], s) == 0)
        return;
    fill_rect(0, y - 2, 240, 11, col_bg);
    if (sel) draw_str_pn(0, y, "*", col_hilite);
    draw_str_pn(8, y, s, sel ? col_hilite : col_fg);
    str_copy(menu_linecache[idx], s, 40);
    menu_linecache_sel[idx] = (uint8_t)sel;
    menu_linecache_ok[idx] = 1;
}
static int menu_lr_combo(uint16_t keys, uint16_t prev)
{
    return ((keys & (KEY_L | KEY_R)) == (KEY_L | KEY_R)) &&
           ((prev & (KEY_L | KEY_R)) != (KEY_L | KEY_R));
}
/* Generic list menu: returns chosen index, or -1 on B/L+R cancel. */
static int run_list_menu(const char *title, const char *const *items, int count, int sel)
{
    uint16_t prev = keys_now();
    menu_frame(title);
    menu_lines_invalidate();
    for (;;) {
        for (int i = 0; i < count; i++)
            menu_line(i, 40 + i * 10, items[i], i == sel);
        wait_vblank();
        uint16_t keys = keys_now();
        if (menu_lr_combo(keys, prev)) return -1;
        uint16_t pressed = (uint16_t)(keys & ~(uint16_t)prev);
        prev = keys;
        if (pressed & KEY_B) return -1;
        if (pressed & KEY_UP) { sel = (sel + count - 1) % count; continue; }
        if (pressed & KEY_DOWN) { sel = (sel + 1) % count; continue; }
        if (pressed & KEY_A) return sel;
    }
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
static void gbatxt_exit(void)
{
    REG_DMA1CNT = 0;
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
    draw_str_pn(0, 76, "POWER OFF TO RETURN", col_fg);
    for (;;) wait_vblank();
}

/* ---------------- text buffer model ---------------- */
#define TXT_COLS 40
#define TXT_ROWS 11
#define ROW_Y0 16
#define ROW_PITCH 12
#define HDR_H 16
#define STATUS_Y 148
#define TXT_MAX_BYTES 131072u  /* 128 KiB; EWRAM .sbss budget-checked */
#define TXT_MAX_LINES 8192u
static char txt_buf[TXT_MAX_BYTES + 1] __attribute__((section(".sbss")));
static unsigned txt_len;
static uint32_t line_off[TXT_MAX_LINES] __attribute__((section(".sbss")));
static uint32_t line_len[TXT_MAX_LINES] __attribute__((section(".sbss")));
static unsigned nlines;
static unsigned cur_line, cur_col;
static unsigned scroll_vr;
static int txt_dirty;
static int txt_truncated;
static char cur_path[128] __attribute__((section(".sbss")));
static char cur_name[48] __attribute__((section(".sbss")));
static char status_msg[40] __attribute__((section(".sbss")));

static void rebuild_lines(void)
{
    unsigned n = 0, start = 0;
    for (unsigned i = 0; i <= txt_len; i++) {
        if (i == txt_len || txt_buf[i] == '\n') {
            if (n < TXT_MAX_LINES) {
                line_off[n] = start;
                line_len[n] = i - start;
                n++;
            }
            start = i + 1;
        }
    }
    nlines = n ? n : 1;
    if (cur_line >= nlines) cur_line = nlines - 1;
    if (cur_col > line_len[cur_line]) cur_col = line_len[cur_line];
}
/* Visual segments of a line (soft wrap at TXT_COLS, break at last space
 * or hard-break). Iterator form: seg_at walks from col 0. */
static unsigned seg_len_at(unsigned line, unsigned s)
{
	unsigned len = line_len[line];
	unsigned off = line_off[line];
	if (s >= len) return 0;
	if (len - s <= TXT_COLS) return len - s;
	for (unsigned k = s + TXT_COLS; k > s; k--) {
		if (txt_buf[off + k] == ' ') return k - s;
	}
	return TXT_COLS;
}
static unsigned seg_next_start(unsigned line, unsigned s, unsigned seglen)
{
	unsigned len = line_len[line];
	unsigned off = line_off[line];
	unsigned n = s + seglen;
	if (n < len && txt_buf[off + n] == ' ') n++;
	return n;
}
/* Absolute visual row + visual col of the cursor. */
static void cursor_vr(unsigned *out_vr, unsigned *out_vc)
{
	unsigned vr = 0;
	for (unsigned ln = 0; ln < cur_line; ln++) {
		unsigned s = 0;
		if (line_len[ln] == 0) { vr++; continue; }
		while (s < line_len[ln]) {
			unsigned sl = seg_len_at(ln, s);
			vr++;
			s = seg_next_start(ln, s, sl);
		}
	}
	{
		unsigned s = 0;
		unsigned len = line_len[cur_line];
		if (len == 0) { *out_vr = vr; *out_vc = 0; return; }
		while (s < len) {
			unsigned sl = seg_len_at(cur_line, s);
			unsigned nxt = seg_next_start(cur_line, s, sl);
			if (cur_col >= s && cur_col < nxt) {
				unsigned vc = cur_col - s;
				if (vc > sl) vc = sl;
				*out_vr = vr; *out_vc = vc;
				return;
			}
			vr++;
			s = nxt;
		}
		*out_vr = vr; *out_vc = 0;
	}
}
/* Map absolute visual row to (line, col), preserving visual column vc. */
static void vr_to_pos(unsigned tvr, unsigned vc, unsigned *oline, unsigned *ocol)
{
	unsigned vr = 0;
	for (unsigned ln = 0; ln < nlines; ln++) {
		unsigned s = 0;
		unsigned len = line_len[ln];
		if (len == 0) {
			if (vr == tvr) { *oline = ln; *ocol = 0; return; }
			vr++;
			continue;
		}
		while (s < len) {
			unsigned sl = seg_len_at(ln, s);
			if (vr == tvr) {
				unsigned c = s + vc;
				if (c > s + sl) c = s + sl;
				if (c > len) c = len;
				*oline = ln; *ocol = c;
				return;
			}
			vr++;
			s = seg_next_start(ln, s, sl);
		}
	}
	*oline = nlines - 1;
	*ocol = line_len[nlines - 1];
}
static unsigned line_offset(unsigned line, unsigned col)
{
    return (unsigned)line_off[line] + col;
}
/* Undo stack: flat-offset inverse ops. kind: 1=INS 2=DEL 3=REP */
typedef struct {
    uint8_t kind;
    uint8_t ch;
    uint32_t line;
    uint32_t col;
} UndoOp;
#define UNDO_MAX 128
static UndoOp undo_stack[UNDO_MAX] __attribute__((section(".sbss")));
static unsigned undo_count;
static void undo_push(unsigned kind, unsigned line, unsigned col, unsigned ch)
{
    if (undo_count >= UNDO_MAX) {
        memmove(&undo_stack[0], &undo_stack[1], sizeof(UndoOp) * (UNDO_MAX - 1));
        undo_count = UNDO_MAX - 1;
    }
    undo_stack[undo_count].kind = (uint8_t)kind;
    undo_stack[undo_count].ch = (uint8_t)ch;
    undo_stack[undo_count].line = line;
    undo_stack[undo_count].col = col;
    undo_count++;
}
static void apply_insert(unsigned line, unsigned col, unsigned char ch)
{
    unsigned off = line_offset(line, col);
    if (txt_len >= TXT_MAX_BYTES) return;
    memmove(&txt_buf[off + 1], &txt_buf[off], txt_len - off);
    txt_buf[off] = (char)ch;
    txt_len++;
    rebuild_lines();
}
static unsigned char apply_delete(unsigned line, unsigned col)
{
    unsigned off = line_offset(line, col);
    unsigned char ch = (unsigned char)txt_buf[off];
    memmove(&txt_buf[off], &txt_buf[off + 1], txt_len - off - 1);
    txt_len--;
    rebuild_lines();
    return ch;
}
static void do_undo(void)
{
    if (undo_count == 0) {
        str_copy(status_msg, "Nothing to undo", sizeof(status_msg));
        return;
    }
    UndoOp op = undo_stack[--undo_count];
    unsigned line = op.line, col = op.col;
    if (line >= nlines || col > line_len[line]) {
        str_copy(status_msg, "Nothing to undo", sizeof(status_msg));
        return;
    }
    if (op.kind == 1) {          /* INS -> DEL */
        apply_delete(line, col);
    } else if (op.kind == 2) {   /* DEL -> INS */
        apply_insert(line, col, op.ch);
    } else {                     /* REP -> REP old */
        txt_buf[line_offset(line, col)] = (char)op.ch;
        rebuild_lines();
    }
    cur_line = line; cur_col = col;
    if (cur_line >= nlines) cur_line = nlines - 1;
    if (cur_col > line_len[cur_line]) cur_col = line_len[cur_line];
    txt_dirty = 1;
    str_copy(status_msg, "Undid change", sizeof(status_msg));
}
/* Character cycle set (typing order): space, lower, upper, digits,
 * punctuation. No newline entry: cycling must never split a line
 * (owner hardware reports, both directions). */
static const char cycle_set[] =
    " abcdefghijklmnopqrstuvwxyz"
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    "0123456789"
    ".,;:!?'-\"()[]{}@#$%^&*+=/\\|<>~`_";
#define CYCLE_LEN ((unsigned)(sizeof(cycle_set) - 1))
static void cycle_char(int dir)
{
    unsigned len = line_len[cur_line];
    unsigned off = line_offset(cur_line, cur_col);
    int idx = -1;
    unsigned char cur = ' ';
    if (cur_col < len) {
        cur = (unsigned char)txt_buf[off];
        for (unsigned i = 0; i < CYCLE_LEN; i++)
            if ((unsigned char)cycle_set[i] == cur) { idx = (int)i; break; }
    }
    int nidx;
    if (idx < 0) nidx = (dir > 0) ? 1 : 0;
    else {
        /* Clamp at the ends instead of wrapping (space <-> last char). */
        nidx = idx + dir;
        if (nidx < 0) nidx = 0;
        if (nidx >= (int)CYCLE_LEN) nidx = (int)CYCLE_LEN - 1;
    }
    unsigned char nc = (unsigned char)cycle_set[nidx];
    if (cur_col < len && nc == cur) { status_msg[0] = 0; return; } /* at end: no-op */
    if (cur_col < len) {
        undo_push(3, cur_line, cur_col, cur);
        txt_buf[off] = (char)nc;
        rebuild_lines();
    } else {
        if (txt_len >= TXT_MAX_BYTES) {
            str_copy(status_msg, "File full (128K)", sizeof(status_msg));
            return;
        }
        undo_push(1, cur_line, cur_col, 0);
        apply_insert(cur_line, cur_col, nc);
        cur_col++;
    }
    txt_dirty = 1;
    status_msg[0] = 0;
}
static void insert_space(void)
{
    if (txt_len >= TXT_MAX_BYTES) {
        str_copy(status_msg, "File full (128K)", sizeof(status_msg));
        return;
    }
    undo_push(1, cur_line, cur_col, 0);
    apply_insert(cur_line, cur_col, ' ');
    cur_col++;
    txt_dirty = 1;
    status_msg[0] = 0;
}
/* A+Right: insert a line break at the cursor (the explicit split
 * gesture; cycling never splits). Undoable as a plain insert. */
static void insert_newline(void)
{
    if (txt_len >= TXT_MAX_BYTES) {
        str_copy(status_msg, "File full (128K)", sizeof(status_msg));
        return;
    }
    undo_push(1, cur_line, cur_col, 0);
    apply_insert(cur_line, cur_col, '\n');
    cur_line++;
    if (cur_line >= nlines) cur_line = nlines - 1; /* split past the 8192-line index cap */
    cur_col = 0;
    txt_dirty = 1;
    status_msg[0] = 0;
}
static void delete_char(void)
{
    unsigned len = line_len[cur_line];
    if (cur_col < len) {
        unsigned char ch = (unsigned char)txt_buf[line_offset(cur_line, cur_col)];
        undo_push(2, cur_line, cur_col, ch);
        apply_delete(cur_line, cur_col);
    } else if (cur_line + 1 < nlines) {
        undo_push(2, cur_line, cur_col, '\n');
        apply_delete(cur_line, cur_col); /* deletes the newline: joins lines */
    } else {
        str_copy(status_msg, "End of file", sizeof(status_msg));
        return;
    }
    txt_dirty = 1;
    status_msg[0] = 0;
}
/* ---------------- file load/save ---------------- */
static FATFS g_fs;
static int load_file(const char *path)
{
    FIL fil;
    txt_len = 0;
    txt_truncated = 0;
    if (f_open(&fil, path, FA_READ) != FR_OK) return -1;
    unsigned col = 0;
    int prev_cr = 0;
    for (;;) {
        char chunk[256];
        UINT nr = 0;
        FRESULT fr = f_read(&fil, chunk, sizeof(chunk), &nr);
        if (fr != FR_OK) { f_close(&fil); return -1; }
        if (nr == 0) break;
        for (UINT i = 0; i < nr; i++) {
            unsigned char c = (unsigned char)chunk[i];
            if (prev_cr) {
                prev_cr = 0;
                if (c == '\n') continue; /* CRLF folded to LF */
            }
            if (c == '\r') { prev_cr = 1; c = '\n'; }
            if (c == '\t') {
                unsigned spaces = 4 - (col & 3);
                while (spaces--) {
                    if (txt_len >= TXT_MAX_BYTES) { txt_truncated = 1; break; }
                    txt_buf[txt_len++] = ' ';
                    col++;
                }
                continue;
            }
            if (txt_len >= TXT_MAX_BYTES) { txt_truncated = 1; break; }
            txt_buf[txt_len++] = (char)c;
            col = (c == '\n') ? 0 : col + 1;
        }
        if (txt_truncated) break;
    }
    f_close(&fil);
    txt_buf[txt_len] = 0;
    cur_line = 0; cur_col = 0; scroll_vr = 0;
    txt_dirty = 0;
    undo_count = 0;
    status_msg[0] = 0;
    rebuild_lines();
    return 0;
}
/* Load from a staged memory copy (kernel ABI size+address form, as in
 * a26's loadCart): same CRLF/tab normalization as load_file. */
static int load_from_memory(const volatile uint8_t *src, unsigned len)
{
	unsigned col = 0;
	int prev_cr = 0;
	txt_len = 0;
	txt_truncated = 0;
	for (unsigned i = 0; i < len; i++) {
		unsigned char c = src[i];
		if (prev_cr) {
			prev_cr = 0;
			if (c == '\n') continue;
		}
		if (c == '\r') { prev_cr = 1; c = '\n'; }
		if (c == '\t') {
			unsigned spaces = 4 - (col & 3);
			while (spaces--) {
				if (txt_len >= TXT_MAX_BYTES) { txt_truncated = 1; break; }
				txt_buf[txt_len++] = ' ';
				col++;
			}
			continue;
		}
		if (txt_len >= TXT_MAX_BYTES) { txt_truncated = 1; break; }
		txt_buf[txt_len++] = (char)c;
		col = (c == '\n') ? 0 : col + 1;
	}
	txt_buf[txt_len] = 0;
	cur_line = 0; cur_col = 0; scroll_vr = 0;
	txt_dirty = 0;
	undo_count = 0;
	status_msg[0] = 0;
	rebuild_lines();
	return 0;
}
static int save_file(void)
{
    FIL fil;
    UINT nw = 0;
    /* A load stopped at the 128K cap has no copy of the file's tail:
     * saving over the original would destroy it silently. */
    if (txt_truncated) {
        str_copy(status_msg, "SAVE BLOCKED: FILE TRUNCATED", sizeof(status_msg));
        return -1;
    }
    if (f_open(&fil, cur_path, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return -1;
    FRESULT ok = f_write(&fil, txt_buf, txt_len, &nw);
    FRESULT cok = f_close(&fil);
    if (ok != FR_OK || nw != txt_len || cok != FR_OK) return -1;
    txt_dirty = 0;
    str_copy(status_msg, "Saved", sizeof(status_msg));
    return 0;
}
/* ---------------- editor screen ---------------- */
static char display_char(unsigned char c)
{
    if (c >= 32 && c < 127) return (char)c;
    return '?';
}
/* Editor screen, incremental redraw (Satoru-style only-changed-diff):
 * row/header/status repaint only when their content (or the cursor's
 * cell in that row) changed; full redraw on entry, on scroll change,
 * and after menus overwrite the screen (ed_cache_invalidate). */
static char ed_row_cache[TXT_ROWS][TXT_COLS + 2] __attribute__((section(".sbss")));
static int8_t ed_row_cursor[TXT_ROWS] __attribute__((section(".sbss")));
static char ed_rows_work[TXT_ROWS][TXT_COLS + 2] __attribute__((section(".sbss")));
static int8_t ed_rows_cur[TXT_ROWS]; /* per-row cursor vc, -1 = none (work copy) */
static uint8_t ed_cache_valid;
static unsigned ed_cache_scroll;
static char ed_hdr_cache[48] __attribute__((section(".sbss")));
static char ed_status_cache[40] __attribute__((section(".sbss")));
static void ed_cache_invalidate(void) { ed_cache_valid = 0; }
static void draw_text_row(int y, const char *text, int cursor_vc)
{
    fill_rect(0, y, 240, ROW_PITCH, col_bg);
    int x = 0;
    int cursor_x = -1;
    for (int ci = 0; text[ci]; ci++) {
        if (ci == cursor_vc) cursor_x = x;
        draw_char(x, y, text[ci], col_fg);
        x += glyph_w((unsigned char)text[ci]);
    }
    if (cursor_vc >= 0) {
        if (cursor_x < 0) cursor_x = x; /* cursor past last char: block */
        unsigned char cc = ' ';
        int cw = 6;
        if (text[cursor_vc]) { cc = (unsigned char)text[cursor_vc]; cw = glyph_w(cc); }
        /* Cursor past the last char of a full-width segment lands at
         * x=240 (off-screen): clamp the block to the right edge. */
        if (cursor_x > 240 - cw) cursor_x = 240 - cw;
        fill_rect(cursor_x, y, cw, 12, col_hilite);
        if (text[cursor_vc]) draw_char(cursor_x, y, (char)cc, col_bg);
    }
}
static void draw_editor(void)
{
    unsigned vr0, vc0;
    cursor_vr(&vr0, &vc0);
    if (vr0 < scroll_vr) scroll_vr = vr0;
    if (vr0 >= scroll_vr + TXT_ROWS) scroll_vr = vr0 - TXT_ROWS + 1;

    /* Header strings */
    char hdr[48];
    char nm[32];
    {
        int o = 0;
        const char *s = cur_name;
        while (s[o] && o < 24) { nm[o] = s[o]; o++; }
        if (txt_dirty && o < 31) nm[o++] = '*';
        nm[o] = 0;
    }
    char pos[24];
    char tmp[12];
    str_copy(pos, "L", sizeof(pos));
    {
        unsigned v = cur_line + 1; int n = 0;
        while (v) { tmp[n++] = (char)('0' + v % 10); v /= 10; }
        if (!n) tmp[n++] = '0';
        while (n) str_append(pos, sizeof(pos), (char[]){tmp[--n], 0});
    }
    str_append(pos, sizeof(pos), " C");
    {
        unsigned v = cur_col + 1; int n = 0;
        while (v) { tmp[n++] = (char)('0' + v % 10); v /= 10; }
        if (!n) tmp[n++] = '0';
        while (n) str_append(pos, sizeof(pos), (char[]){tmp[--n], 0});
    }
    str_copy(hdr, nm, sizeof(hdr));
    str_append(hdr, sizeof(hdr), "|");
    str_append(hdr, sizeof(hdr), pos);

    /* Collect visible rows */
    int nrows = 0;
    unsigned vr = 0;
    for (unsigned ln = 0; ln < nlines; ln++) {
        unsigned s = 0;
        unsigned len = line_len[ln];
        if (len == 0) {
            if (vr >= scroll_vr && nrows < TXT_ROWS) {
                ed_rows_work[nrows][0] = 0;
                ed_rows_cur[nrows] = (ln == cur_line && vr == vr0) ? (int8_t)vc0 : -1;
                nrows++;
            }
            vr++;
            continue;
        }
        while (s < len) {
            unsigned sl = seg_len_at(ln, s);
            if (vr >= scroll_vr && nrows < TXT_ROWS) {
                int o = 0;
                for (unsigned ci = 0; ci < sl; ci++)
                    ed_rows_work[nrows][o++] = display_char(
                        (unsigned char)txt_buf[line_off[ln] + s + ci]);
                ed_rows_work[nrows][o] = 0;
                ed_rows_cur[nrows] = (ln == cur_line && vr == vr0) ? (int8_t)vc0 : -1;
                nrows++;
            }
            vr++;
            s = seg_next_start(ln, s, sl);
        }
        if (nrows >= TXT_ROWS && vr >= scroll_vr + TXT_ROWS) break;
    }

    int full = !ed_cache_valid || ed_cache_scroll != scroll_vr;
    if (full) fill_rect(0, 0, 240, 160, col_bg);
    if (full || strcmp_n(hdr, ed_hdr_cache) != 0) {
        if (!full) fill_rect(0, 0, 240, HDR_H, col_bg);
        draw_str(0, 2, nm, col_fg);
        draw_str(240 - str_width_px(pos) - 8, 2, pos, col_fg);
        str_copy(ed_hdr_cache, hdr, sizeof(ed_hdr_cache));
    }
    for (int i = 0; i < TXT_ROWS; i++) {
        const char *tx = i < nrows ? ed_rows_work[i] : "";
        int8_t cur = i < nrows ? ed_rows_cur[i] : -1;
        if (full || cur != ed_row_cursor[i] || strcmp_n(tx, ed_row_cache[i]) != 0) {
            draw_text_row(ROW_Y0 + i * ROW_PITCH, tx, cur);
            str_copy(ed_row_cache[i], tx, TXT_COLS + 2);
            ed_row_cursor[i] = cur;
        }
    }
    /* Status line: transient messages only (no permanent control tip). */
    if (full || strcmp_n(status_msg, ed_status_cache) != 0) {
        fill_rect(0, STATUS_Y, 240, 12, col_bg);
        if (status_msg[0]) draw_str(0, STATUS_Y, status_msg, col_fg);
        str_copy(ed_status_cache, status_msg, sizeof(ed_status_cache));
    }
    ed_cache_scroll = scroll_vr;
    ed_cache_valid = 1;
}
/* ---------------- menus (PocketNES style, mirrored from GBAvid/GBAmp3) ---------------- */
/* Single Controls page (editing keys only; owner-directed: no separate
 * browser/menu page). B or L+R returns. */
static void run_controls_menu(void)
{
    static const char *const rows[][2] = {
        { "While editing:", "" },
        { "Up/Down", "Move cursor" },
        { "Left/Right", "Move cursor" },
        { "A+Up/Down", "Cycle character" },
        { "A+Right", "Insert line break" },
        { "B (tap)", "Insert space" },
        { "B (hold)", "Delete character" },
        { "L/R", "Page up/down" },
        { "SELECT", "Undo" },
        { "START", "Save menu" },
    };
    uint16_t prev;
    menu_frame("Controls");
    for (int i = 0; i < 10; i++) {
        uint16_t col = i == 0 ? col_hilite : col_fg;
        draw_str_pn(8, 38 + i * 10, rows[i][0], col);
        if (rows[i][1][0])
            draw_str_pn(104, 38 + i * 10, rows[i][1], col);
    }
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
/* Options submenu: font color + black/white background, applied live.
 * Text auto-contrasts with the background unless a non-Default font
 * color is selected (see opt_apply). Persisted to SRAM (settings_save). */
static void draw_options(int sel)
{
    menu_frame("Options");
    /* Row 0: font color (value shown in its own color) */
    if (sel == 0) draw_str_pn(0, 40, "*", col_hilite);
    draw_str_pn(8, 40, "Font color", sel == 0 ? col_hilite : col_fg);
    draw_str_pn(104, 40, fontcolor_names[opt_fontcolor],
                fontcolor_rgb(opt_fontcolor));
    /* Row 1: background */
    if (sel == 1) draw_str_pn(0, 54, "*", col_hilite);
    draw_str_pn(8, 54, "Background", sel == 1 ? col_hilite : col_fg);
    draw_str_pn(104, 54, opt_white_bg ? "White" : "Black", col_fg);
}
static void run_options_menu(void)
{
    int sel = 0;
    uint16_t prev = keys_now();
    draw_options(sel);
    for (;;) {
        uint16_t keys, pressed;
        wait_vblank();
        keys = keys_now();
        if (menu_lr_combo(keys, prev)) return;
        pressed = (uint16_t)(keys & ~(uint16_t)prev);
        prev = keys;
        if (pressed & KEY_B) return;
        if ((pressed & (KEY_UP | KEY_DOWN))) {
            sel ^= 1;
            draw_options(sel);
        } else if (pressed & (KEY_LEFT | KEY_RIGHT | KEY_A)) {
            int dir = (pressed & KEY_LEFT) ? -1 : 1;
            if (sel == 0) {
                opt_fontcolor += dir;
                if (opt_fontcolor < 0) opt_fontcolor = 5;
                if (opt_fontcolor > 5) opt_fontcolor = 0;
            } else {
                opt_white_bg ^= 1;
            }
            opt_apply();
            settings_save();
            draw_options(sel);
        }
    }
}
static void run_about_menu(void)
{
    int y = 44;
    uint16_t prev;
    menu_frame("About");
    draw_str_pn(8, y, "Version ", col_fg);
    draw_str_pn(8 + 8 * 8, y, GBATXT_VERSION_STRING, col_hilite);
    y += 14;
    draw_str_pn(8, y, "Text editor for DSSMM kernels", col_fg); y += 10;
    draw_str_pn(8, y, "SD core: gbaSD by Xinon232", col_fg); y += 10;
    draw_str_pn(8, y, "FatFs: Chan", col_fg); y += 10;
    draw_str_pn(8, y, "Plugin: Merkin", col_fg);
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
static int do_save(void)
{
    if (save_file() != 0) {
        str_copy(status_msg, "SAVE FAILED", sizeof(status_msg));
        return -1;
    }
    return 0;
}
/* Main menu. Returns 1 to exit plugin, 0 to resume caller screen.
 * No Resume item (owner-directed): B backs out. */
static int run_main_menu(int in_editor)
{
    static const char *const items_ed[] = {
        "Save", "Options->", "Controls->", "About->", "Exit"
    };
    static const char *const items_br[] = {
        "Options->", "Controls->", "About->", "Exit"
    };
    const char *const *items = in_editor ? items_ed : items_br;
    int count = in_editor ? 5 : 4;
    int sel = 0;
    uint16_t prev = keys_now();
    menu_frame(0);
    menu_lines_invalidate();
    for (;;) {
        int chosen = 0, done = 0;
        for (int i = 0; i < count; i++)
            menu_line(i, 51 + i * 10, items[i], i == sel);
        while (!done) {
            uint16_t keys, pressed;
            wait_vblank();
            keys = keys_now();
            if (menu_lr_combo(keys, prev)) return 0;
            pressed = (uint16_t)(keys & ~(uint16_t)prev);
            prev = keys;
            if (pressed & KEY_B) return 0;
            if (pressed & KEY_UP) { sel = (sel + count - 1) % count; done = 1; }
            else if (pressed & KEY_DOWN) { sel = (sel + 1) % count; done = 1; }
            else if (pressed & KEY_A) { chosen = 1; done = 1; }
        }
        if (!chosen) continue;
        if (in_editor && sel == 0) { do_save(); return 0; }
        if (sel == (in_editor ? 1 : 0)) {
            run_options_menu(); prev = keys_now(); menu_frame(0); menu_lines_invalidate(); continue;
        }
        if (sel == (in_editor ? 2 : 1)) {
            run_controls_menu(); prev = keys_now(); menu_frame(0); menu_lines_invalidate(); continue;
        }
        if (sel == (in_editor ? 3 : 2)) {
            run_about_menu(); prev = keys_now(); menu_frame(0); menu_lines_invalidate(); continue;
        }
        /* Exit */
        if (in_editor && txt_dirty) {
            static const char *const confirm_items[] = {
                "Save and exit", "Exit without saving"
            };
            int c = run_list_menu("Unsaved changes", confirm_items, 2, 0);
            if (c == 0) {
                if (do_save() == 0) return 1;
                /* Save failed: stay in the menu with the error visible
                 * instead of exiting and losing the edits. */
                prev = keys_now(); menu_frame(0); menu_lines_invalidate(); continue;
            }
            if (c == 1) return 1;
            prev = keys_now(); menu_frame(0); menu_lines_invalidate(); continue;
        }
        return 1;
    }
}
/* START save menu. Returns 1 to exit plugin (saved), 0 to resume editor.
 * No Resume item: B backs out. */
static int run_save_menu(void)
{
    static const char *const items[] = { "Save", "Save and exit" };
    int c = run_list_menu("Save", items, 2, 0);
    if (c == 0) { do_save(); return 0; }
    if (c == 1) { return do_save() == 0 ? 1 : 0; }
    return 0;
}
/* ---------------- editor loop ---------------- */
static void move_cursor_h(int d)
{
    int nc = (int)cur_col + d;
    if (nc < 0) {
        if (cur_line > 0) { cur_line--; cur_col = line_len[cur_line]; }
        else cur_col = 0;
    } else if (nc > (int)line_len[cur_line]) {
        if (cur_line + 1 < nlines) { cur_line++; cur_col = 0; }
        else cur_col = line_len[cur_line];
    } else cur_col = (unsigned)nc;
}
static void move_cursor_v(int dvr)
{
    unsigned vr, vc;
    cursor_vr(&vr, &vc);
    int tvr = (int)vr + dvr;
    if (tvr < 0) tvr = 0;
    vr_to_pos((unsigned)tvr, vc, &cur_line, &cur_col);
}
/* Solo-tap parsing (generalised from Satoru's shoulder_hotkey, ui.c):
 * a key pressed alone from idle commits only on release, and only if it
 * stayed alone for the whole hold -- any overlap makes it a chord and
 * cancels the solo action. Combos (L+R menu, A+direction cycle) fire
 * immediately. B is the tap/hold special case: a quick solo release
 * inserts a space; holding B past B_HOLD_FRAMES switches to
 * hold-to-delete (repeat) instead -- checked before inserting. */
#define B_HOLD_FRAMES 30u
#define B_HOLD_REPEAT 10u
static int run_editor(void)
{
    uint16_t prev = keys_now();
    unsigned rep_frame = 0;
    uint16_t rep_key = 0;
    uint16_t solo = 0;
    unsigned solo_frames = 0;
    int solo_hold_fired = 0;
    ed_cache_invalidate();
    draw_editor();
    for (;;) {
        wait_vblank();
        uint16_t keys = keys_now();
        uint16_t pressed = (uint16_t)(keys & ~(uint16_t)prev);
        int acted = 0;
        if (menu_lr_combo(keys, prev)) {
            int r = run_main_menu(1);
            prev = keys_now();
            rep_key = 0; rep_frame = 0;
            solo = 0; solo_frames = 0; solo_hold_fired = 0;
            if (r) gbatxt_exit();
            ed_cache_invalidate();
            draw_editor();
            continue;
        }
        if (pressed & KEY_START) {
            int r = run_save_menu();
            prev = keys_now();
            rep_key = 0; rep_frame = 0;
            solo = 0; solo_frames = 0; solo_hold_fired = 0;
            if (r) gbatxt_exit(); /* Save and exit -> kernel */
            ed_cache_invalidate();
            draw_editor();
            continue;
        }
        if (pressed & KEY_SELECT) {
            do_undo();
            prev = keys;
            solo = 0; solo_frames = 0; solo_hold_fired = 0;
            draw_editor();
            continue;
        }
        /* Solo-tap tracking (L/R page, B tap-insert / hold-delete) */
        if (solo) {
            if (keys == solo) {
                solo_frames++;
                if (solo == KEY_B && !solo_hold_fired &&
                    solo_frames >= B_HOLD_FRAMES) {
                    solo_hold_fired = 1;
                    delete_char(); acted = 1;
                } else if (solo == KEY_B && solo_hold_fired &&
                           (solo_frames % B_HOLD_REPEAT) == 0) {
                    delete_char(); acted = 1;
                }
            } else if (keys == 0) {
                if (!solo_hold_fired) {
                    if (solo == KEY_L) { move_cursor_v(-(int)TXT_ROWS); acted = 1; }
                    else if (solo == KEY_R) { move_cursor_v((int)TXT_ROWS); acted = 1; }
                    else if (solo == KEY_B) { insert_space(); acted = 1; }
                }
                solo = 0; solo_frames = 0; solo_hold_fired = 0;
            } else {
                solo = 0; solo_frames = 0; solo_hold_fired = 0; /* chord overlap */
            }
        }
        if (!solo && prev == 0 &&
            (pressed == KEY_L || pressed == KEY_R || pressed == KEY_B)) {
            solo = pressed; solo_frames = 0; solo_hold_fired = 0;
        }
        /* Key repeat for held directions / cycle combos */
        uint16_t dirs = (uint16_t)(keys & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT));
        uint16_t eff = pressed;
        if (dirs) {
            if (dirs == rep_key) {
                rep_frame++;
                if (rep_frame >= 24 && ((rep_frame - 24) % 4) == 0)
                    eff |= dirs;
            } else {
                rep_key = dirs;
                rep_frame = 0;
            }
        } else {
            rep_key = 0; rep_frame = 0;
        }
        if (keys & KEY_A) {
            if (eff & KEY_UP) { cycle_char(+1); acted = 1; }
            else if (eff & KEY_DOWN) { cycle_char(-1); acted = 1; }
            else if (eff & KEY_RIGHT) { insert_newline(); acted = 1; }
        }
        if (!acted) {
            if (eff & KEY_LEFT) { move_cursor_h(-1); acted = 1; }
            else if (eff & KEY_RIGHT) { move_cursor_h(+1); acted = 1; }
            else if (eff & KEY_UP) { move_cursor_v(-1); acted = 1; }
            else if (eff & KEY_DOWN) { move_cursor_v(+1); acted = 1; }
        }
        prev = keys;
        if (acted) draw_editor();
    }
    return 0; /* unreachable: exits go through gbatxt_exit() */
}
/* ---------------- browser ---------------- */
#define MAX_ENTRIES 64
#define PATH_CAP 128
typedef struct {
    char name[48];
    char path[PATH_CAP];
    uint8_t is_dir;
} BrowserEntry;
static BrowserEntry entries[MAX_ENTRIES] __attribute__((section(".sbss")));
static int entry_count;
static char cur_dir[PATH_CAP] __attribute__((section(".sbss")));
static int name_is_txtmd(const char *name)
{
    int n = (int)strlen(name);
    if (n >= 4) {
        const char *e = name + n - 4;
        if (e[0] == '.' &&
            (e[1] == 't' || e[1] == 'T') && (e[2] == 'x' || e[2] == 'X') &&
            (e[3] == 't' || e[3] == 'T'))
            return 1;
    }
    if (n >= 3) {
        const char *e = name + n - 3;
        if (e[0] == '.' &&
            (e[1] == 'm' || e[1] == 'M') && (e[2] == 'd' || e[2] == 'D'))
            return 1;
    }
    return 0;
}
static int scan_dir(const char *dir)
{
    DIR dj;
    FILINFO fno;
    entry_count = 0;
    if (f_opendir(&dj, dir) != FR_OK) { entry_count = 0; str_copy(cur_dir, "/", sizeof(cur_dir)); return 0; }
    for (;;) {
        FRESULT fr = f_readdir(&dj, &fno);
        if (fr != FR_OK || fno.fname[0] == 0) break;
        if (entry_count >= MAX_ENTRIES) continue;
        int isdir = (fno.fattrib & AM_DIR) != 0;
        if (!isdir && !name_is_txtmd(fno.fname)) continue;
        if (strcmp_n(fno.fname, ".") == 0 || strcmp_n(fno.fname, "..") == 0) continue;
        if ((unsigned)strlen(dir) + 1 + (unsigned)strlen(fno.fname) + 1 > PATH_CAP) continue;
        BrowserEntry *e = &entries[entry_count];
        char path[PATH_CAP];
        int o = 0;
        for (const char *s = dir; *s && o < PATH_CAP - 2; s++) path[o++] = *s;
        if (o > 1 && path[o - 1] != '/') path[o++] = '/';
        for (const char *s = fno.fname; *s && o < PATH_CAP - 1; s++) path[o++] = *s;
        path[o] = 0;
        if (o >= PATH_CAP) continue;
        str_copy(e->name, fno.fname, sizeof(e->name));
        str_copy(e->path, path, sizeof(e->path));
        e->is_dir = (uint8_t)isdir;
        entry_count++;
    }
    f_closedir(&dj);
    /* Sort: dirs first, then name ascending (insertion sort). */
    for (int i = 1; i < entry_count; i++) {
        BrowserEntry tmp = entries[i];
        int j = i - 1;
        while (j >= 0) {
            BrowserEntry *a = &entries[j];
            int before = (a->is_dir != tmp.is_dir) ? (a->is_dir < tmp.is_dir)
                       : (strcmp_n(a->name, tmp.name) > 0);
            if (!before) break;
            entries[j + 1] = entries[j];
            j--;
        }
        entries[j + 1] = tmp;
    }
    str_copy(cur_dir, dir, sizeof(cur_dir));
    return entry_count;
}
#define BR_VISIBLE 11
static char br_line_cache[BR_VISIBLE][52] __attribute__((section(".sbss")));
static uint8_t br_line_sel[BR_VISIBLE] __attribute__((section(".sbss")));
static uint8_t br_visible_ok[BR_VISIBLE] __attribute__((section(".sbss")));
static char br_title_cache[PATH_CAP] __attribute__((section(".sbss")));
static uint8_t br_cache_valid;
static int br_cache_top;
static int br_cache_count;
static void browser_invalidate(void) { br_cache_valid = 0; }
static void draw_browser(int sel, int top)
{
    int full = !br_cache_valid || br_cache_top != top ||
               br_cache_count != entry_count ||
               strcmp_n(cur_dir, br_title_cache) != 0;
    if (full) {
        fill_rect(0, 0, 240, 160, col_bg);
        draw_str_pn(8, 6, cur_dir, col_fg);
        menu_bottom();
        str_copy(br_title_cache, cur_dir, sizeof(br_title_cache));
        for (int i = 0; i < BR_VISIBLE; i++) br_visible_ok[i] = 0;
        if (entry_count == 0)
            draw_str_pn(0, 40, "No .txt or .md files", col_fg);
    }
    for (int i = 0; i < BR_VISIBLE && top + i < entry_count; i++) {
        char line[52];
        const char *nm = entries[top + i].name;
        int o = 0;
        int issel = (top + i == sel);
        line[o++] = issel ? '*' : ' ';
        for (int k = 0; nm[k] && o < 50; k++) line[o++] = nm[k];
        if (entries[top + i].is_dir && o < 51) line[o++] = '/';
        line[o] = 0;
        if (!br_visible_ok[i] || br_line_sel[i] != (uint8_t)issel ||
            strcmp_n(line, br_line_cache[i]) != 0) {
            int y = 40 + i * 10;
            fill_rect(0, y - 2, 240, 11, col_bg);
            draw_str_pn(0, y, line, issel ? col_hilite : col_fg);
            str_copy(br_line_cache[i], line, sizeof(br_line_cache[i]));
            br_line_sel[i] = (uint8_t)issel;
            br_visible_ok[i] = 1;
        }
    }
    br_cache_top = top;
    br_cache_count = entry_count;
    br_cache_valid = 1;
}
static void parent_dir(char *dst, const char *src)
{
    int n = (int)strlen(src);
    while (n > 1 && src[n - 1] != '/') n--;
    if (n > 1) n--;
    if (n < 1) n = 1;
    for (int i = 0; i < n; i++) dst[i] = src[i];
    dst[n] = 0;
}
/* Browser loop: opens files in the editor; returns only via exit. */
static void run_browser(const char *start_dir, const char *preselect)
{
    char dir[PATH_CAP];
    str_copy(dir, start_dir, sizeof(dir));
    int sel = 0;
    scan_dir(dir);
    if (preselect && preselect[0]) {
        for (int i = 0; i < entry_count; i++) {
            const char *en = entries[i].name;
            int pl = (int)strlen(preselect);
            if (strcmp_n(en, preselect) == 0 ||
                (pl >= 8 && memcmp(en, preselect, (size_t)pl) == 0)) { sel = i; break; }
        }
    }
    int top = (sel >= BR_VISIBLE) ? sel - (BR_VISIBLE - 1) : 0;
    for (;;) {
        draw_browser(sel, top);
        uint16_t prev = keys_now();
        uint16_t solo = 0; /* deferred L/R paging (Satoru solo-tap method) */
        int opened = 0;
        int to_kernel = 0;
        for (;;) {
            wait_vblank();
            uint16_t keys = keys_now();
            if (menu_lr_combo(keys, prev)) {
                if (run_main_menu(0)) gbatxt_exit();
                prev = keys_now();
                solo = 0;
                browser_invalidate();
                draw_browser(sel, top);
                continue;
            }
            uint16_t pressed = (uint16_t)(keys & ~(uint16_t)prev);
            uint16_t prev_before = prev;
            prev = keys;
            /* Solo L/R commit only on solo release; overlap cancels. */
            if (solo) {
                if (keys == solo) {
                    /* still holding alone */
                } else if (keys == 0) {
                    if (solo == KEY_L) { sel -= BR_VISIBLE; if (sel < 0) sel = 0; }
                    else { sel += BR_VISIBLE; if (sel >= entry_count) sel = entry_count - 1; if (sel < 0) sel = entry_count - 1; }
                    solo = 0;
                    if (sel < top) top = sel;
                    if (sel >= top + BR_VISIBLE) top = sel - (BR_VISIBLE - 1);
                    draw_browser(sel, top);
                    continue;
                } else {
                    solo = 0; /* chord overlap */
                }
            }
            if (!solo && prev_before == 0 &&
                (pressed == KEY_L || pressed == KEY_R) && entry_count > 0) {
                solo = pressed;
                continue;
            }
            if (pressed & KEY_B) {
                if (strcmp_n(dir, "/") == 0) { to_kernel = 1; break; }
                parent_dir(dir, dir);
                scan_dir(dir);
                sel = 0; top = 0;
                break;
            }
            if (entry_count == 0) continue;
            if (pressed & KEY_UP) { if (sel > 0) sel--; }
            else if (pressed & KEY_DOWN) { if (sel < entry_count - 1) sel++; }
            else if (pressed & KEY_A) {
                if (entries[sel].is_dir) {
                    str_copy(dir, entries[sel].path, sizeof(dir));
                    scan_dir(dir);
                    sel = 0; top = 0;
                    break;
                }
                opened = 1;
                break;
            } else continue;
            if (sel < top) top = sel;
            if (sel >= top + BR_VISIBLE) top = sel - (BR_VISIBLE - 1);
            draw_browser(sel, top);
        }
        if (to_kernel) gbatxt_exit();
        if (!opened) continue;
        /* Open selected file in the editor. */
        str_copy(cur_path, entries[sel].path, sizeof(cur_path));
        {
            const char *base = cur_path;
            for (const char *s = cur_path; *s; s++) if (*s == '/') base = s + 1;
            str_copy(cur_name, base, sizeof(cur_name));
        }
        if (load_file(cur_path) != 0) {
            fill_rect(0, 0, 240, 160, col_bg);
            draw_str_pn(0, 70, "LOAD FAILED", col_fg);
            draw_str_pn(0, 84, "Press A to continue", col_fg);
            uint16_t p2 = keys_now();
            for (;;) {
                wait_vblank();
                uint16_t k = keys_now();
                if ((k & ~(uint16_t)p2) & (KEY_A | KEY_B | KEY_START)) break;
                p2 = k;
            }
            browser_invalidate();
            scan_dir(dir);
            continue;
        }
        if (txt_truncated)
            str_copy(status_msg, "File truncated at 128K", sizeof(status_msg));
        run_editor();
        /* Editor returns here only after Save-and-exit: back to browser. */
        scan_dir(dir);
        sel = 0; top = 0;
    }
}
/* ---------------- entry ---------------- */
static void msg_screen_exit(const char *line1)
{
    fill_rect(0, 0, 240, 160, col_bg);
    draw_str_pn(0, 70, line1, col_fg);
    draw_str_pn(0, 88, "Press B to return", col_fg);
    uint16_t prev = keys_now();
    for (;;) {
        wait_vblank();
        uint16_t keys = keys_now();
        if ((keys & ~(uint16_t)prev) & (KEY_B | KEY_START | KEY_A)) gbatxt_exit();
        prev = keys;
    }
}
int main(void)
{
    settings_load();
    opt_apply();
    REG_DISPCNT = 0x0403;
    memset((void *)VRAM_FB, 0, 240 * 160 * 2);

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
            buf[159] = 0; /* sentinel: no scan/copy may cross the window */
            const char *end = buf + 159;
            const char *p = buf;
            while (*p) p++;
            if (p < end) p++;
            const char *base = p;
            const char *q = p;
            while (q < end && *q) {
                if (*q == '/' || *q == '\\') base = q + 1;
                q++;
            }
            int o = 0;
            while (o < 47 && base[o]) { abi_file[o] = base[o]; o++; }
            abi_file[o] = 0;
            if (q < end) {
                const char *full = q + 1;
                o = 0;
                while (o < 126 && full[o]) {
                    char ch = full[o];
                    abi_path[o] = (ch == '\\') ? '/' : ch;
                    o++;
                }
                abi_path[o] = 0;
            }
        }
    }

    if (cart_sd_init() != 0 || f_mount(&g_fs, "", 0) != FR_OK)
        msg_screen_exit("NO SD CARD");

    /* Direct open (GBAvid-style): when the kernel launched us with a
     * selected file, open it straight in the editor -- no browser
     * browsing needed. Kernels pass the file two ways: a path string
     * (SuperCard) and/or a staged copy at abi[1] with size abi[0]
     * (EZ-Flash, path string empty). Try path, then staged copy, then
     * /ROMS/<name>. The browser below is only the fallback (plugin
     * menu launch, or the selected file could not be opened). */
    if (abi_path[0] || abi_file[0]) {
        const volatile uint32_t *abi = (const volatile uint32_t *)0x0203FBF8;
        str_copy(cur_path, abi_path, sizeof(cur_path));
        const char *base = abi_file[0] ? abi_file : cur_path;
        for (const char *s = base; *s; s++) if (*s == '/' || *s == '\\') base = s + 1;
        str_copy(cur_name, base, sizeof(cur_name));
        int opened = 0;
        if (abi_path[0] && load_file(cur_path) == 0) opened = 1;
        if (!opened && abi[2] == 0xFAB0BABE && abi[3] == 2 &&
            abi[0] > 0 && abi[0] <= TXT_MAX_BYTES &&
            abi[1] >= 0x08000000u &&
            (uint64_t)abi[1] + abi[0] <= 0x0A000000u) {
            if (load_from_memory((const volatile uint8_t *)(uintptr_t)abi[1], abi[0]) == 0)
                opened = 1;
        }
        if (!opened) {
            char alt[PATH_CAP];
            str_copy(alt, "/ROMS/", sizeof(alt));
            str_append(alt, sizeof(alt), cur_name);
            if (load_file(alt) == 0) {
                str_copy(cur_path, alt, sizeof(cur_path));
                opened = 1;
            }
        }
        if (opened) {
            /* Resolve the save path: first candidate that exists. */
            {
                char cand_a[PATH_CAP], cand_b[PATH_CAP];
                const char *names[3];
                int nn = 0, found = 0;
                if (abi_path[0]) names[nn++] = abi_path;
                str_copy(cand_a, "/ROMS/", sizeof(cand_a));
                str_append(cand_a, sizeof(cand_a), cur_name);
                names[nn++] = cand_a;
                str_copy(cand_b, "/", sizeof(cand_b));
                str_append(cand_b, sizeof(cand_b), cur_name);
                names[nn++] = cand_b;
                for (int ci = 0; ci < nn && !found; ci++) {
                    FIL pf;
                    if (f_open(&pf, names[ci], FA_READ) == FR_OK) {
                        f_close(&pf);
                        str_copy(cur_path, names[ci], sizeof(cur_path));
                        found = 1;
                    }
                }
                if (!found) str_copy(cur_path, cand_a, sizeof(cur_path));
            }
            if (txt_truncated)
                str_copy(status_msg, "File truncated at 128K", sizeof(status_msg));
            run_editor();
        }
    }

    char start_dir[PATH_CAP];
    str_copy(start_dir, "/", sizeof(start_dir));
    if (abi_path[0]) {
        const char *slash = NULL;
        for (const char *s = abi_path; *s; s++) if (*s == '/') slash = s;
        if (slash && slash != abi_path) {
            int n = (int)(slash - abi_path);
            if (n >= (int)sizeof(start_dir)) n = (int)sizeof(start_dir) - 1;
            for (int i = 0; i < n; i++) start_dir[i] = abi_path[i];
            start_dir[n] = 0;
        }
        if (start_dir[0] != '/') {
            char tmp[PATH_CAP];
            tmp[0] = '/'; tmp[1] = 0;
            str_append(tmp, sizeof(tmp), start_dir);
            str_copy(start_dir, tmp, sizeof(start_dir));
        }
    }
    run_browser(start_dir, abi_file);
    return 0;
}

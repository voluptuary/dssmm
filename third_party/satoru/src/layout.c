// Prototype: what lies in the fast RAM (IWRAM) is chosen per game. A PC tool works out a layout from a
// game's profile: routines the game hardly uses leave the IWRAM (they run from copies in ROM), routines it uses
// much come in from VRAM and ROM. A layout is a list of words to write and a list of handler addresses that change.
// An address that code compares or keeps is never changed: a jump stays at the old place.
#include "includes.h"

extern const u32 layout_blob[];		// magic, number of layouts, the address of {key, mode, offset}... with the layouts behind them
extern u8 __iwram_lma[], __vram1_lma[], __vram1_start[];

// (equates.h LAYOUT_STATE; cleared by layout_start)
extern const u32 *layout_rec;	// the layout in place (0: as linked)
extern u32 layout_key;
extern u8 layout_want;		// 1, 2: put the normal picture's, the full screen's in place at the next line 0
extern u8 layout_now;		// 1, 2: which of them was wanted last
extern u8 layout_voll;		// the full screen is on (it can start while a game is still being loaded)

enum { NSLOTS, SLOTS, NBLOCKS, BLOCKS, NFSBLOCKS, FSBLOCKS, BILD, NVBLOCKS, VBLOCKS, NBANKS, BANKS, BILD0, KOPIE, ROMADR };	// KOPIE 1: bank 0 with its marks still runs from VRAM, only what the game reads comes from the cartridge. More: where
					// four words are that say for every 4 KB of bank 0 where they run from (VBLOCKS has what lies in VRAM, translated code beside it)

extern const u8 *layout_bild;	// bank 0 as this game has it (with the opcodes its hacks have put there), in the cartridge:
					// the copy in VRAM has made room for translated code. 0: the copy is in use
#define COPY ((u8*)0x0600FE00)		// cache.c bank_1
#define COPYSIZE (16384 + 512)
extern const u8 *layout_rom;
extern u8 **pc_tbl;			// where the program counter's banks stand: g_memmap_tbl, with translated code g_code_tbl (gbz80mac.h pcsite: the layout has the changed instructions)
extern const u8 *code_bank0[4];	// bank 0 at $0000 for the program counter, every 4 KB (cart.s map0123_). CODE_PAGES[0] is bank 0 at $4000: no marks
extern const u8 *rom_page(const u8 *rom_base, int i);	// cache.c
extern int cheat_bank0(void);	// cheats.c
extern void speedhack_umzug(u32 (*f)(u32), int again);	// speedhack.c

// n x {table entry, address as linked, address in this layout}. An entry a game's hack has changed stays as it is.
extern void _lockup(void);		// gbz80.s: the opcode of the marks, as linked
enum { PUT, UNDO, UNDO_IN };	// UNDO_IN: only routines that came in (their old copy still runs; where one left, there is other code now)
static void slots(u32 how)
{
	const u32 *m = layout_rec + layout_rec[SLOTS], *e = m + 3 * layout_rec[NSLOTS];
	for (; m < e; m += 3)
	{
		u32 *t = (u32*)m[0], v = *t;
		if (how == PUT) { if (v == m[1]) *t = m[2]; }
		else if (v == m[2] && (how == UNDO || (m[1] >> 24 != 3 && m[1] != (u32)_lockup))) *t = m[1];	// (the marks stay until the banks change)
	}
}

static void blocks(const u32 *p, u32 n, u32 undo)
{
	while (n--)
	{
		u32 *d = (u32*)*p++;
		u32 w = *p++;
		const u32 *s = p;
		if (undo) s = (u32)d >> 24 == 3 ? (const u32*)(__iwram_lma + ((u32)d - 0x03000000)) : (const u32*)(__vram1_lma + ((u32)d - (u32)__vram1_start));
		memcpy32(d, s, 4 * w);			// (from the cartridge: memcpy may be what is being written over)
		p += w;
	}
}

// The program counter's banks (CODE_PAGES, g_code_tbl) are the ones the game reads (INSTANT_PAGES, g_memmap_tbl), but for
// those where translated code begins: there it runs in a copy with marks (an opcode the GB does not have). A bank with
// Game Genie codes in it (cheats.c) is not the cartridge's own any more: no marks.
void code_pages(void)
{
	const u32 *r = layout_rec, *m, *e;
	int i;
	for (i = 0; i < 256; i++) CODE_PAGES[i] = INSTANT_PAGES[i];
	for (i = 0; i < 4; i++) code_bank0[i] = INSTANT_PAGES[0];
	if (!r) return;
	if (r[BILD] && INSTANT_PAGES[0] == (const u8*)(r + r[BILD0]))
		for (i = 0; i < 4; i++) code_bank0[i] = r[KOPIE] > 1 ? (const u8*)r[r[KOPIE] + i] : r[KOPIE] ? COPY : (const u8*)(r + r[BILD]);
	for (m = r + r[BANKS], e = m + 2 * r[NBANKS]; m < e; m += 2)
		if (INSTANT_PAGES[m[0]] == rom_page(layout_rom, m[0])) CODE_PAGES[m[0]] = (u8*)(r + m[1]);
}

// code_pages, and the program counter follows. The GB's registers are in cpustate (line 0, the menu)
void code_umzug(void)
{
	u32 pc = cpustate[6] - _lastbank, page = pc >> 12 & 15, ime = REG_IME;
	int i, b;
	REG_IME = 0;				// (from the cheats menu an interrupt in here would go too deep for the stack)
	code_pages();
	if (pc_tbl == g_code_tbl) for (i = 8; i < 16; i++) g_code_tbl[i] = g_memmap_tbl[i];
	if (pc_tbl == g_code_tbl) for (i = 0; i < 2; i++)	// the bank mapped there, found by what the game reads
	{
		const u8 *d = g_memmap_tbl[4 * i];
		int k;
		for (b = 0; b < 256; b++) if (INSTANT_PAGES[b] - 0x4000 * i == d) break;
		for (k = 4 * i; k < 4 * i + 4; k++) g_code_tbl[k] = b == 256 ? g_memmap_tbl[k] : i || b ? CODE_PAGES[b] - 0x4000 * i : (u8*)code_bank0[k];
	}
	if (pc < 0x8000)
	{
		_lastbank = (u32)pc_tbl[page];
		cpustate[6] = _lastbank + pc;
	}
	REG_IME = ime;
}

void layout_start(void)			// main.c, once
{
	memset32(&layout_rec, 0, 48);
	pc_tbl = g_memmap_tbl;
}

void layout_undo(void)
{
	u32 ime = REG_IME;
	REG_IME = 0;
	if (layout_rec)
	{
		slots(UNDO);
		blocks(layout_rec + layout_rec[BLOCKS], layout_rec[NBLOCKS], 1);
	}
	layout_rec = 0;
	layout_want = 0;
	pc_tbl = g_memmap_tbl;			// (then code_umzug)
	REG_IME = ime;
}

void layout_load(void)			// a game is about to be loaded: make_instant_pages copies its bank 0
{
	layout_undo();
	layout_bild = 0;
}

void layout_game(const u8 *rom)		// end of loadcart
{
	u8 *const state = (u8*)&layout_rec;		// (all from one address: so this is as long as it was, and nothing behind it moves)
	*(u32*)(state + 4) = *(const u32*)(rom + 0x14C);	// layout_key
	// layout_rom. One further, and no layout fits: translated code is the colour game's. With "GB mode" Classic or SGB in the
	// menu a game for both is another one: its writes to FF70 do nothing there, but translated code maps the RAM's bank itself
	// (Rugrats - Time Travelers had hardly any background, The Rugrats Movie stopped at its first picture)
	*(const u8**)(state + 12) = rom + (rom[0x143] >> 7) - gbc_mode;
	state[24] = 1 + state[26];			// layout_want, layout_voll
}

void layout_mode(u32 mode)		// the full screen starts (2, also from an interrupt) or ends (1)
{
	if (layout_rec) slots(UNDO_IN);		// (what sets the full screen's handlers compares the old ones)
	layout_want = mode;
	layout_voll = mode - 1;
}

static void bank0(const u8 *neu)	// the game reads its bank 0 there from now on: in the cartridge, or in the copy in VRAM
{
	const u8 *alt = layout_bild ? layout_bild : COPY;
	int i;
	if (neu == alt) return;
	if (neu == COPY) memcpy32(COPY, alt, COPYSIZE);
	for (i = 0; i < 4; i++) g_memmap_tbl[i] = (u8*)neu;
	INSTANT_PAGES[0] = (u8*)neu;
	layout_bild = neu == COPY ? 0 : neu;
}

u8 *layout_schreiben(void)		// a Game Genie code for bank 0 is on, its byte will be written (cheats.c; the registers are in cpustate):
{					// back to the copy in VRAM. The next line 0 looks whether a layout still fits what is there
	if (layout_bild)
	{
		u32 mode = layout_now;
		layout_undo();
		bank0(COPY);
		code_umzug();
		layout_want = mode;
	}
	return COPY;
}

static u32 gleich(const u32 *a, const u32 *b, u32 n)
{
	while (n--) if (*a++ != *b++) return 0;
	return 1;
}

// An address in the program counter's banks as they are now -> bank and GB address, and back when the banks have moved
static u32 woher(u32 h)
{
	u8 **t = pc_tbl == g_code_tbl ? CODE_PAGES : INSTANT_PAGES;
	u32 i;
	if (h >> 24 != 6 && h >> 24 < 8) return h;	// (code in RAM stays where it is; also 0)
	for (i = 0; i < 4; i++) if ((h - (u32)pc_tbl[i]) >> 12 == i) return 0x80000000 | (h - (u32)pc_tbl[i]);
	for (i = 1; i < 256; i++) if (h - (u32)t[i] < 0x4000) return 0x80000000 | i << 16 | (h - (u32)t[i]);
	return h;
}

static u32 wohin(u32 w)
{
	if (!(w >> 31)) return w;
	if (!(w & 0xFF0000)) return (u32)pc_tbl[w >> 12 & 3] + (w & 0x3FFF);
	return (u32)(pc_tbl == g_code_tbl ? CODE_PAGES : INSTANT_PAGES)[w >> 16 & 255] + (w & 0x3FFF);
}

static void tick(void);
void layout_tick(void)			// from line 0, in the main program
{
	int zieht = layout_rec != 0 || layout_blob[1];	// (nothing moves in a file without translations)
	if (zieht) speedhack_umzug(woher, 0);
	tick();
	if (zieht) speedhack_umzug(wohin, 1);
}

static void tick(void)
{
	const u8 *alt = layout_bild ? layout_bild : COPY, *neu = COPY;
	u32 mode = layout_want, i;
	const u32 *b = (const u32*)layout_blob[2], *r = 0;
	layout_undo();
	layout_now = mode;
	for (i = 0; i < layout_blob[1] && !r; i++)
		if (b[3 * i] == layout_key && (b[3 * i + 1] & mode) && b[b[3 * i + 2] + ROMADR] == (u32)layout_rom) r = b + b[3 * i + 2];	// (made for the game at this very place)
	for (i = 0; i < 4 && g_memmap_tbl[i] == alt; i++);
	if (i < 4) r = 0;			// (a mapper that switches bank 0)
	else
	{
		if (r && r[BILD] && (cheat_bank0() || !gleich((const u32*)alt, r + r[BILD0], 0x4000 / 4))) r = 0;	// (a Game Genie code for bank 0, other opcodes of ours)
		if (r && r[BILD]) neu = (const u8*)(r + r[BILD0]);
		bank0(neu);			// (what the game reads there)
	}
	while (REG_VCOUNT < 8 || REG_VCOUNT > 24);	// about 80 lines without interrupts from here on. Begun behind the one at
					// line 7 it is over long before the next one (151): when they had to wait and came all at once, one
					// in the other, they took 128 bytes of the stack
	i = REG_IME;
	REG_IME = 0;
	if (r)
	{
		blocks(r + r[BLOCKS], r[NBLOCKS], 0);
		if (mode == 2) blocks(r + r[FSBLOCKS], r[NFSBLOCKS], 0);
		layout_rec = r;
		slots(PUT);
		if (r[BILD]) pc_tbl = g_code_tbl;
	}
	code_umzug();				// (reads the program counter's old bank no more: the copy in VRAM may go)
	if (neu != COPY)
	{
		if (r[KOPIE] == 1) memcpy32(COPY, r + r[BILD], COPYSIZE);
		blocks(r + r[VBLOCKS], r[NVBLOCKS], 0);
	}
	REG_IME = i;
}

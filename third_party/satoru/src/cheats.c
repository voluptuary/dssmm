#include "includes.h"
#include "cheats.h"
#if CHEATS

//Cheats: GameShark codes for the Game Boy, 8 hex digits TTVVLLHH: the byte VV goes to the address
//HHLL once a frame, as the GameShark cartridge writes it from its VBlank routine. TT is 01 (or 00)
//for RAM as the game has it mapped; 9n writes to WRAM bank n at $D000-$DFFF (Game Boy Color), 8n
//to cart RAM as mapped. Only RAM is written ($A000-$DFFF and $FF80-$FFFE): a code for another
//address does nothing. A cheat can leave its value open (the lists write ?? or XX there): the menu
//asks for it.
//
//Game Genie codes (ABC-DEF-GHI: the byte AB in place of the byte at the ROM address FCDE ^ $F000
//where that reads GI, rotated and ^ $BA; ABC-DEF: whatever it reads) are two codes in the table:
//60 or 61 (no compare), the byte, the address as LL HH, then 62, the compare byte, LL HH. Satoru
//runs the first bank from a copy in VRAM (cache.c): a code for $0000-$3FFF goes into that. One for
//$4000-$7FFF goes into copies of the banks that have its compare byte (GG_BANK, equates.h;
//INSTANT_PAGES points there for those banks): GG_SLOTS banks at a time, and only codes with a
//compare byte.
//
//The codes switched on are in CHEAT_STATE (equates.h): lcd.s dirty_map_latch calls cheat_apply once
//a frame while there is one. They are kept per game in the config (cheat_remember, sram.c
//config_cheats_store) and switched on again when the game is chosen (rommenu, cheat_restore).
//
//The names and codes come from a table (tools/cheatdb.py writes it): the one built into Satoru
//(cheatdb.bin), and before it one in front of the first ROM, behind the names table (main.c
//romnames), for cheats of one's own.
//  "SATORU-CHEATS-3" (16 bytes with its zero), u32 size of the table in bytes, u32 number of games,
//  then 12 bytes a game, sorted by key and sum: the u32 key of its header (cheat_key), the u32 offset of
//  its cheats from the table's start, and the u16 sum of the bytes of its first bank (cheat_sum;
//  then 2 bytes 0): a cart with another game's header (Sachen's with Tetris's) gets no cheats;
//  a game's cheats: u16 count, then for each a byte (bits 0-4: its number of codes, bit 7: the
//  value is asked for), the offset of its name from the table's start (3 bytes) and the codes, 4
//  bytes each as TT VV LL HH; the names: zero-terminated, at most 27 characters;
//  the table's last 8 bytes: its size again and "SCHT" (found from the first ROM back).

extern cheat_state_t CHEAT_STATE;
extern u8 GG_BANK[];				//GG_SLOTS * 16384 bytes
#define GG_SLOTS 3
extern const u8 *rom_page(const u8 *rom_base, int i);	//cache.c
extern void ff41_cache_clear(void);
extern u8 *sram_copy;				//sram.c
#define LASTBANK cpustate[17]			//equates.h lastbank (cpustate is cpuregs, PC is [6])
extern const u8 *layout_bild;			//layout.c
extern u8 *layout_schreiben(void);
extern u8 layout_want, layout_now;
#define BANK0_COPY (layout_bild ? (u8*)layout_bild : (u8*)0x06010000 - 512)	//cache.c bank_1
extern const u8 cheatdb_bin[];
static const char cheats_magic[16] = "SATORU-CHEATS-3";

int cheat_table_skip(const u8 *p)		//main.c: the size of a cheat table at p, 0 if there is none
{
	return memcmp(p, cheats_magic, 16) ? 0 : ((const u32*)p)[4];
}

static const u8 *cheat_table_ext(void)
{
	int back;
	for (back = 0; back <= 76800; back += 76800)	//(a splash screen may be between it and the ROMs)
	{
		const u8 *e = textstart - back;
		if (!memcmp(e - 4, "SCHT", 4))
		{
			const u8 *t = e - *(const u32*)(e - 8);
			if (!memcmp(t, cheats_magic, 16))
			{
				return t;
			}
		}
	}
	return NULL;
}

//what a game is known by: its global checksum ($014E), header checksum ($014D) and the sum of the
//bytes of its title ($0134-$0143)
u32 cheat_key(const u8 *rom)
{
	u32 s = 0;
	int i;
	for (i = 0x134; i < 0x144; i++)
	{
		s += rom[i];
	}
	return rom[0x14E] | rom[0x14F] << 8 | rom[0x14D] << 16 | (s & 0xFF) << 24;
}

//the sum of the bytes of the first bank ($0000-$3FFF), 16 bits. Kept in CHEAT_STATE with the key
//it was taken for: the menu asks for a game's cheats every time it draws its tiles
static u32 cheat_sum(const u8 *rom, u32 key)
{
	const u32 *p = (const u32*)rom;
	u32 sum = 0, tag = (key & 0x7F) | 0x80;
	int chunk, i;
	if (CHEAT_STATE.sum_for == tag)
	{
		return CHEAT_STATE.sum;
	}
	for (chunk = 0; chunk < 64; chunk++)		//64 words at a time: two bytes' sums to a half, no carry
	{
		u32 a = 0;
		for (i = 0; i < 64; i++)
		{
			u32 w = *p++;
			a += (w & 0x00FF00FF) + ((w >> 8) & 0x00FF00FF);
		}
		sum += (a & 0xFFFF) + (a >> 16);
	}
	sum &= 0xFFFF;
	CHEAT_STATE.sum = sum;
	CHEAT_STATE.sum_for = tag;
	return sum;
}

static int table_game(const u8 *t, const u8 *rom, u32 key, cheat_list_t *l)
{
	const u32 *idx = (const u32*)(t + 24);
	int n = (int)((const u32*)t)[5], lo = 0, hi = n - 1;
	while (lo <= hi)
	{
		int mid = (lo + hi) >> 1;
		if (idx[mid * 3] == key)
		{
			u32 sum = cheat_sum(rom, key);
			while (mid > 0 && idx[(mid - 1) * 3] == key)	//a key can be there with several sums
			{
				mid--;
			}
			for (; mid < n && idx[mid * 3] == key; mid++)
			{
				if ((idx[mid * 3 + 2] & 0xFFFF) == sum)
				{
					const u8 *c = t + idx[mid * 3 + 1];
					l->table = t;
					l->first = c + 2;
					return c[0] | c[1] << 8;
				}
			}
			return 0;
		}
		if (idx[mid * 3] < key) lo = mid + 1; else hi = mid - 1;
	}
	return 0;
}

static int cheat_game_run(u32 list)
{
	cheat_list_t *l = (cheat_list_t*)list;
	const u8 *rom = rom_page(romstart, 0);	//the cart's first bank: its copy in VRAM can have speed hacks and
						//Game Genie codes in it, and the sum is of the ROM
	u32 key = cheat_key(rom);
	const u8 *t = cheat_table_ext();
	int n = t ? table_game(t, rom, key, l) : 0;
	return n ? n : table_game(cheatdb_bin, rom, key, l);
}

//the cheats of the game that runs: their number (0: none)
int cheat_game(cheat_list_t *l)
{
	extern const u32 layout_blob[];
	if (layout_blob[1])		//a translated game (layout.c, Satoru-Multi-Patcher): none in this version. No tile in the menu, none
	{				//switched on again; what is kept of them for the game stays as it is
		return 0;
	}
	return menu_stack(cheat_game_run, (u32)l);	//(the menu asks for it each time it draws its tiles, and is deep then)
}

const u8 *cheat_next(const u8 *c)		//the cheat behind c
{
	return c + 4 + (c[0] & 31) * 4;
}
const char *cheat_name(const cheat_list_t *l, const u8 *c)
{
	return (const char*)l->table + (c[1] | c[2] << 8 | c[3] << 16);
}
int cheat_asks(const u8 *c)			//its value is chosen in the menu
{
	return c[0] >> 7;
}

static int is_gg(const u8 *c)
{
	return (c[0] & 0xFE) == 0x60;
}
static const u8 *rom_bank(int bank)		//the cart's bank, not a copy of it
{
	return rom_page(romstart, bank);
}
static void poke_vram(u8 *p, int v)		//(VRAM takes 16-bit writes)
{
	if ((u32)p >> 24 != 6) return;		//(bank 0 lies in the cartridge: layout.c)
	u16 *w = (u16*)((u32)p & ~1);
	*w = (u32)p & 1 ? (*w & 0x00FF) | v << 8 : (*w & 0xFF00) | v;
}
int cheat_bank0(void)			//is a Game Genie code for the first bank on? Then no translated code for it (layout.c)
{
	int k;
	for (k = 0; k < CHEAT_STATE.count; k++)
	{
		if (is_gg(CHEAT_STATE.code[k]) && CHEAT_STATE.code[k][3] < 0x40)
		{
			return 1;
		}
	}
	return 0;
}
static int gg_banked(const u8 *c)		//a Game Genie code for a switched bank
{
	return c[0] == 0x60 && c[3] >= 0x40;
}
static int gg_slot(const u8 *p)			//is this pointer in a bank copy
{
	return (u32)(p - GG_BANK) < GG_SLOTS * 16384;
}
static int gg_in(const u8 *bank, const u8 *c)	//does this bank have the code's compare byte (c[5])
{
	return bank[(c[2] | c[3] << 8) - 0x4000] == c[5];
}

//the copies of switched banks with Game Genie codes in them, built again from the codes switched on.
//A code goes into every bank that has its compare byte, as on the cart; with more such banks than
//copies, the banks that bring in a code no other copy has come first, then those with most codes.
//fix_pc (from the menu, the CPU's registers are in cpustate): a PC in a switched bank follows it.
//-> are all the codes in a copy
static int gg_sync(int fix_pc)
{
	int k, i, slot, banks, mapped = -1, all = 1;
	u32 covered = 0;
	if (fix_pc && cheat_bank0())
	{
		layout_schreiben();	//(here, where the registers are in cpustate: cheat_apply runs in the middle of a frame)
	}
	for (i = 0; i < 256; i++)
	{
		if (INSTANT_PAGES[i] - 0x4000 == g_memmap_tbl[4])
		{
			mapped = i;
		}
	}
	for (i = 1; i < 256; i++)
	{
		if (gg_slot(INSTANT_PAGES[i]))
		{
			INSTANT_PAGES[i] = (u8*)rom_bank(i);
		}
	}
	banks = 2 << (BANK0_COPY[0x148] & 7);
	if (banks > 256)
	{
		banks = 256;
	}
	for (slot = 0; slot < GG_SLOTS; slot++)
	{
		int best = 0, best_score = 0;
		for (i = 1; i < banks; i++)
		{
			int score = 0;
			const u8 *r = INSTANT_PAGES[i];
			if (gg_slot(r))
			{
				continue;
			}
			for (k = 0; k + 1 < CHEAT_STATE.count; k++)
			{
				const u8 *c = CHEAT_STATE.code[k];
				if (gg_banked(c) && gg_in(r, c))
				{
					score += covered & 1 << k ? 1 : 256;
				}
			}
			if (score > best_score)
			{
				best_score = score;
				best = i;
			}
		}
		if (!best)
		{
			break;
		}
		{
			u8 *d = GG_BANK + slot * 16384;
			const u8 *r = INSTANT_PAGES[best];
			if (d < (u8*)ewram_start + 0x10000)	//(not so with 3 copies: they are above the save
			{				//code's copy of the GBA's SRAM. If ever: read again)
				sram_copy = NULL;
			}
			memcpy32(d, r, 16384);
			for (k = 0; k + 1 < CHEAT_STATE.count; k++)
			{
				const u8 *c = CHEAT_STATE.code[k];
				if (gg_banked(c) && gg_in(r, c))
				{
					d[(c[2] | c[3] << 8) - 0x4000] = c[1];
					covered |= 1 << k;
				}
			}
			INSTANT_PAGES[best] = d;
		}
	}
	for (k = 0; k + 1 < CHEAT_STATE.count; k++)
	{
		if (gg_banked(CHEAT_STATE.code[k]) && !(covered & 1 << k))
		{
			all = 0;
		}
	}
	if (mapped > 0 && g_memmap_tbl[4] != INSTANT_PAGES[mapped] - 0x4000)
	{
		u8 *m = INSTANT_PAGES[mapped] - 0x4000;
		for (k = 4; k < 8; k++)
		{
			g_memmap_tbl[k] = m;
		}
	}
	if (fix_pc)
	{
		code_umzug();		//(layout.c: the program counter's banks, and a PC in them)
	}
	else
	{
		code_pages();
	}
	return all;
}

//Save code works where the bank copies are (GG_BANK is in its buffers) and calls cleanup_ewram in
//the middle of its work too: building the copies again there ran over a state that was being
//saved. So what may have run over them only says so (cheat_stale: cleanup_ewram, a state loaded,
//a game started), and the copies are built again before the game goes on: io.s refreshNESjoypads,
//once a frame, after the menu and the save keys and before the CPU's registers are loaded.
void cheat_stale(void)
{
	if (CHEAT_STATE.count)
	{
		CHEAT_STATE.stale = 1;
	}
}
void cheat_rebuild(void)
{
	CHEAT_STATE.stale = 0;
	gg_sync(1);
}

static int bank0_byte(u32 a)			//the first bank's byte as the cart has it
{
	return rom_bank(0)[a];
}
static int gg_changed(void)			//the codes changed: the bank copies, and what was seen in
{						//them (a copy can be another bank now)
	int all = gg_sync(1);
	if (layout_now)
	{
		layout_want = layout_now;	//(the last code for the first bank may be gone: layout_tick looks again)
	}
	cheat_stale();				//(the menu's save code may run over the copies before it is left)
	speedhack_reset();
	ff41_cache_clear();
	return all;
}

void cheat_clear(void)
{
	memset(&CHEAT_STATE, 0, sizeof(cheat_state_t));	//(the game that starts sets up INSTANT_PAGES anew)
}

//The codes of a cheat that is on are in CHEAT_STATE in one piece, and go out together: a code that two cheats have is there
//twice (one switched off took it from the other, which was off then but for its rest). Bit k of first: a piece begins at code k
static int piece(int k)				//its codes
{
	int e = k + 1;
	while (e < CHEAT_STATE.count && !(CHEAT_STATE.first >> e & 1))
	{
		e++;
	}
	return e - k;
}

static int cheat_find(const u8 *c)		//where a cheat's codes begin (one that asks: with any value), -1: it is off
{
	int codes = c[0] & 31, k, i;
	for (k = 0; k < CHEAT_STATE.count; k += piece(k))
	{
		for (i = 0; i < codes && piece(k) == codes; i++)
		{
			const u8 *s = CHEAT_STATE.code[k + i], *w = c + 4 + i * 4;
			if (s[0] != w[0] || s[2] != w[2] || s[3] != w[3] || (s[1] != w[1] && !cheat_asks(c)))
			{
				break;
			}
		}
		if (codes && i == codes)
		{
			return k;
		}
	}
	return -1;
}

int cheat_is_on(const u8 *c, int *value)	//*value: the value its first code writes
{
	int at = cheat_find(c);
	if (at >= 0 && value)
	{
		*value = CHEAT_STATE.code[at][1];
	}
	return at >= 0;
}

static void piece_off(int k)
{
	int n = piece(k), i;
	for (i = k; i < k + n; i++)
	{
		const u8 *s = CHEAT_STATE.code[i];
		u32 a = s[2] | s[3] << 8;
		if (is_gg(s) && a < 0x4000 && BANK0_COPY[a] == s[1])	//the first bank's byte back (if another cheat
		{							//has the code too, cheat_apply writes it again)
			poke_vram(layout_schreiben() + a, bank0_byte(a));
		}
	}
	memmove(CHEAT_STATE.code[k], CHEAT_STATE.code[k + n], (CHEAT_STATE.count - k - n) * 4);
	CHEAT_STATE.first = (CHEAT_STATE.first & ((1 << k) - 1)) | CHEAT_STATE.first >> (k + n) << k;
	CHEAT_STATE.count -= n;
}

//Two Game Genie codes for the same byte of the ROM with different values: only one can be there ("Start with 9 lives" and
//"Start with 2 lives" were both on, and the first one counted). a[5]: the compare byte, in the code behind it
static int gg_clash(const u8 *a, const u8 *b)
{
	return is_gg(a) && is_gg(b) && a[2] == b[2] && a[3] == b[3] && a[1] != b[1] && (a[0] != b[0] || a[0] == 0x61 || a[5] == b[5]);
}

//into CHEAT_STATE: it goes for another value of the same cheat, and for the cheats that it clashes with; 0: no room
static int codes_on(const u8 *c, int value)
{
	int codes = c[0] & 31, k, i, j, out = 0, room = CHEAT_MAX - CHEAT_STATE.count, old = cheat_find(c);
	for (k = 0; k < CHEAT_STATE.count; k += piece(k))
	{
		int clash = k == old;
		for (i = k; i < k + piece(k); i++)
		{
			for (j = 0; j < codes; j++)
			{
				clash |= gg_clash(CHEAT_STATE.code[i], c + 4 + j * 4);
			}
		}
		if (clash)
		{
			out |= 1 << k;
			room += piece(k);
		}
	}
	if (codes > room)
	{
		return 0;
	}
	for (k = CHEAT_MAX - 1; k >= 0; k--)
	{
		if (out >> k & 1)
		{
			piece_off(k);
		}
	}
	CHEAT_STATE.first |= 1 << CHEAT_STATE.count;
	for (k = 0; k < codes; k++)
	{
		u8 *s = CHEAT_STATE.code[CHEAT_STATE.count++];
		memcpy(s, c + 4 + k * 4, 4);
		if (cheat_asks(c))
		{
			s[1] = value;
		}
	}
	return 1;
}

//switches a cheat off, or on (a cheat that asks: with this value); 0: no room for its codes,
//-1: a Game Genie code for a switched bank that cannot be on (see gg_sync). Then nothing changes
int cheat_set(const u8 *c, int on, int value)
{
	cheat_state_t was = CHEAT_STATE;
	if (!on)
	{
		int at = cheat_find(c);
		if (at >= 0)
		{
			piece_off(at);
		}
		gg_changed();
		return 1;
	}
	if (!codes_on(c, value))
	{
		return 0;
	}
	if (!gg_changed())			//a Game Genie code that is in no bank copy: more banks
	{					//than copies, or no bank has its compare byte. As it was before
		CHEAT_STATE = was;
		gg_changed();
		return -1;
	}
	return 1;
}

//A cheat as the config keeps it: 24 bits of a hash (FNV-1a) of its codes, then the value chosen for
//one that asks. So one a newer table no longer has is left out, and not on without a line to switch
//it off (no two cheats of a game in cheatdb.bin have the same 24 bits)
static u32 cheat_hash(const u8 *c)
{
	int n = (c[0] & 31) * 4, i, any = cheat_asks(c);
	u32 h = 0x811C9DC5 ^ any;
	for (i = 0; i < n; i++)
	{
		h = (h ^ (any && (i & 3) == 1 ? 0 : c[4 + i])) * 16777619;
	}
	return (h ^ h >> 24) & 0xFFFFFF;
}

//The cheats switched on now, into the config, in the order they were switched on (of two for the
//same address, the later one counts); 0: no room there
static int remember(u32 unused)
{
	cheat_list_t l;
	(void)unused;
	u32 rec[CHEAT_MAX];
	u8 place[CHEAT_MAX];
	const u8 *c;
	int n = cheat_game(&l), k, i, on = 0;
	for (c = l.first, k = 0; k < n && on < CHEAT_MAX; k++, c = cheat_next(c))
	{
		int value = 0;
		if (cheat_is_on(c, &value))
		{
			int at = cheat_find(c);
			for (i = on++; i > 0 && place[i - 1] > at; i--)
			{
				place[i] = place[i - 1];
				rec[i] = rec[i - 1];
			}
			place[i] = at;
			rec[i] = cheat_hash(c) | (cheat_asks(c) ? value : 0) << 24;
		}
	}
	return config_cheats_store(checksum_this(), (u8*)rec, on);
}

int cheat_remember(void)
{
	return menu_stack(remember, 0);
}

static int restore(u32 unused)
{
	(void)unused;
	cheat_list_t l;
	u32 rec[CHEAT_MAX];
	const u8 *found[CHEAT_MAX], *c;
	int on = config_cheats_load((u8*)rec, CHEAT_MAX), n, i, k;
	if (!on)
	{
		return 0;
	}
	memset(found, 0, sizeof(found));
	n = cheat_game(&l);
	for (c = l.first, k = 0; k < n; k++, c = cheat_next(c))
	{
		u32 h = cheat_hash(c);
		for (i = 0; i < on; i++)
		{
			if (h == (rec[i] & 0xFFFFFF) && !found[i])
			{
				found[i] = c;
			}
		}
	}
	for (i = 0; i < on; i++)		//in the order they were switched on
	{
		if (found[i])
		{
			codes_on(found[i], rec[i] >> 24);
		}
	}
	gg_changed();
	return 0;
}

void cheat_restore(void)			//rommenu, a game was chosen, and sram.c loadstate2: its cheats on again
{
	menu_stack(restore, 0);
}

//lcd.s dirty_map_latch, once a frame while a code is switched on
void cheat_apply(void)
{
	int k;
	for (k = 0; k < CHEAT_STATE.count; k++)
	{
		const u8 *c = CHEAT_STATE.code[k];
		u32 a = c[2] | c[3] << 8;
		u8 *p;
		if (is_gg(c))				//Game Genie: the first bank's copy (a game start copies the bank
		{					//again); the switched banks are gg_sync's
			if (a < 0x4000)
			{
				int now = BANK0_COPY[a];
				if (now != c[1] && (c[0] == 0x61 || (k + 1 < CHEAT_STATE.count && now == c[5])))
				{
					if (layout_bild)
					{
						cheat_stale();	//(translated code for the first bank: out of the way at line 0)
					}
					else
					{
						poke_vram(BANK0_COPY + a, c[1]);
					}
				}
			}
			continue;
		}
		if (c[0] == 0x62)
		{
			continue;
		}
		if ((c[0] & 0xF8) == 0x90 && a >= 0xD000 && a < 0xE000)	//a WRAM bank by number
		{
			int bank = c[0] & 7;
			p = bank < 2 ? XGB_RAM + 0x1000 + (a - 0xD000) : GBC_EXRAM + (bank - 2) * 0x1000 + (a - 0xD000);
		}
		else if ((a >= 0xA000 && a < 0xE000) || (a >= 0xFF80 && a < 0xFFFF))
		{
			p = g_memmap_tbl[a >> 12] + a;
		}
		else
		{
			continue;
		}
		*p = c[1];
	}
}


#else

int cheat_table_skip(const u8 *p) { (void)p; return 0; }
u32 cheat_key(const u8 *rom) { (void)rom; return 0; }
int cheat_game(cheat_list_t *l) { if (l) { l->table = 0; l->first = 0; } return 0; }
const u8 *cheat_next(const u8 *c) { return c; }
const char *cheat_name(const cheat_list_t *l, const u8 *c) { (void)l; (void)c; return ""; }
int cheat_asks(const u8 *c) { (void)c; return 0; }
void cheat_clear(void) {}
int cheat_is_on(const u8 *c, int *value) { (void)c; if (value) *value = 0; return 0; }
int cheat_set(const u8 *c, int on, int value) { (void)c; (void)on; (void)value; return 0; }
void cheat_apply(void) {}
void cheat_rebuild(void) {}
void cheat_stale(void) {}
int cheat_remember(void) { return 1; }
void cheat_restore(void) {}
int cheat_bank0(void) { return 0; }

#endif

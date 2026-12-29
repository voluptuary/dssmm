#include "includes.h"
#include "cheats.h"
#include "rtcmenu.h"

//findstate() only sets its out-pointer when it returns >=0, and callers check that;
//initializing the pointers instead changes the generated code
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"

void cleanup_ewram();
int FindStateByIndex(int index, int type, stateheader **stateptr);

extern int SaveState(u8 *dest, int level, int *coreSize);
extern int LoadState(u8 *source, int maxLength, int fullLength);
extern bool StateIsWhole(const u8 *source, int length);
static lzo_uint unpack(const u8 *src, u32 size, u8 *dest, u32 max);

int loadstate2(int romNumber, stateheader *sh);
int savestate2(int level);

#if !CARTSRAM
#if !MOVIEPLAYER
int repack_this_sram(void) { return 1; }
int menu_stack(int (*f)(u32), u32 arg) { return f(arg); }
void cartram_menu_store(int off, int n) {}
int get_saved_sram(void)
{
	return 0;
}
#endif
#else

#define SAVE_START_32K 0x6000
#define SAVE_START_64K 0xE000

#if SRAM_SIZE==32
	//for 32k SRAM
	#define SAVE_START SAVE_START_32K
	//#define GBA_SRAM_SIZE 0x8000
#else
	//for 64k SRAM
	#define SAVE_START SAVE_START_64K
	//#define GBA_SRAM_SIZE 0x10000
#endif

EWRAM_DATA u32 save_start = SAVE_START;

//32KB cart RAM write-through: while a 32KB game runs (64K GBA SRAM only), its cart RAM is kept
//at LIVE32_START by sram_W3 as well as in XGB_SRAM, and the saved states and other games' saves
//must fit below it (save_start = LIVE32_START). The config records it (live_sram), so after a
//power-off the next boot packs it like any other owner's SRAM (backup_gb_sram(0)). The UI
//releases it when the menu opens and the game takes it again when the menu closes.
#define LIVE32_START 0x8000
#define LIVE32_MARGIN 0x1000	//room left for the owner's packed SRAM to grow
EWRAM_BSS u32 base_save_start;	//save_start as probed
#define IN_ORDER __attribute__((no_reorder))	//single bytes that share a word of .sbss, wherever they are used first
EWRAM_BSS IN_ORDER u8 sram_live32;
static void chain_check(void);
static void list_resume(void);
static void list_patch(u32 at, u32 size);
static u8 *cfg_find(u8 *base, u32 limit);
static int store_config(void);
static void owner_room(void);
EWRAM_BSS IN_ORDER u8 sram_flags[2];	//sram_unpacked: backup_gb_sram found no room. Bit 0: for the owner's cart RAM, its live copy is the only
				//one that is up to date (get_saved_sram). Bit 1: for the running 32KB game's, which has no
				//live copy: XGB_SRAM is (ui.c). Bit 2: so is it while the menu is open, for the game is saving (ui_wait).
				//Bit 3: the player is to be asked for it (AUTOSAVE_STATE.wait)
extern u8 mbc30_raw;	//below: MBC30 cart RAM is GBA SRAM, Satoru saves off
extern u8 sram_dirty_flag;	//Auto save: set by sram_W4 (gbz80.s, sram_dirty), checked when the game disables cart RAM
extern u8 autosave_count;	//frames until auto_save_sram_hook is called, from the last write on (autosave_wait, timeout.s frame_work)
#define hacks_kept sram_flags[1]	//autosave_pack: cleanup_ewram leaves the hacks for the game's wait loops as they are



#define STATEID 0x57a731d8
#define STATEID2 0x57a731d9

#define STATESAVE 0
#define SRAMSAVE 1
#define CONFIGSAVE 2
#define MBC_SAV 2

EWRAM_BSS int totalstatesize;		//how much SRAM is used
EWRAM_BSS u32 sram_owner=0;

EWRAM_BSS u8 *sram_copy = NULL;      //located at ewram_start
EWRAM_BSS u8 *lzo_workspace = NULL;  //located at ewram_start or ewram_start + 0xE000
EWRAM_BSS u8 *uncompressed_save = NULL;  //located at ewram_start + 10000
EWRAM_BSS u8 *compressed_save = NULL;    //located around ewram_start + 1C800, moved back to + 10000 after first step
EWRAM_BSS stateheader *current_save_file = NULL;

//EWRAM_BSS u8 *buffer1;
//EWRAM_BSS u8 *buffer2;
//EWRAM_BSS u8 *buffer3;

EWRAM_BSS IN_ORDER u8 doNotLoadSram;	//(a byte: rom_preview shares its word)
EWRAM_BSS IN_ORDER u8 autosave_early;	//(and these) timeout.s: autosave_count ends at that (1: autosave_said),
EWRAM_BSS IN_ORDER u8 autosave_writes;	//and in so many frames the game wrote while it ran

/*
#if LITTLESOUNDDJ
u8 *M3_SRAM_BUFFER =(u8*)0x9FE0000;
void *M3_COMPRESS_BUFFER = (u32*)0x9FD0000;
#endif
*/


/*
extern u8 Image$$RO$$Limit;
extern u8 g_cartflags;	//(from GB header)
extern int bcolor;		//Border Color
extern int palettebank;	//Palette for DMG games
extern u8 gammavalue;	//from lcd.s
//extern u8 gbadetect;	//from gb-z80.s
extern u8 stime;		//from ui.c
extern u8 autostate;	//from ui.c
extern u8 *textstart;	//from main.c

extern char pogoshell;	//main.c

//-------------------
u8 *findrom(int);
void cls(int);		//main.c
void drawtext(int,char*,int);
void setdarkness(int dark);
void scrolll(int f);
void scrollr(void);
void waitframe(void);
u32 getmenuinput(int);
void writeconfig(void);
void setup_sram_after_loadstate(int packed);
void no_sram_owner();
void register_sram_owner();

extern int roms;		//main.c
extern int selected;	//ui.c
extern char pogoshell_romname[32];	//main.c
//----asm stuff------
int savestate(void*);		//cart.s
void loadstate(int,void*);		//cart.s

extern u8 *romstart;	//from cart.s
extern u32 romnum;	//from cart.s
extern u32 frametotal;	//from gb-z80.s
//-------------------

typedef struct {
	u16 size;	//header+data
	u16 type;	//=STATESAVE or SRAMSAVE
	u32 uncompressed_size;
	u32 framecount;
	u32 checksum;
	char title[32];
} stateheader;

typedef struct {		//(modified stateheader)
	u16 size;
	u16 type;	//=CONFIGSAVE
	char bordercolor;
	char palettebank;
	char misc;
	char reserved3;
	u32 sram_checksum;	//checksum of rom using SRAM e000-ffff
	u32 zero;	//=0
	char reserved4[32];  //="CFG"
} configdata;
*/
static u32 checksum_mem_old(u8 *p);
const u8 *rtc_slot_this(void);	//rtc.c

/*
void bytecopy(u8 *dst,u8 *src,int count)
{
	do
	{
		*dst++ = *src++;
	} while (--count);
}
*/

/*
void debug_(u32 n,int line);
void errmsg(char *s) {
	int i;

	drawtext(32+9,s,0);
	for(i=30;i;--i)
		waitframe();
	drawtext(32+9,"                     ",0);
}*/

void flush_end_sram()
{
	u8* sram=MEM_SRAM;
	int i;
	int save_end = save_start + 0x2000;
	if (mbc30_raw)
	{
		return;
	}
	for (i=save_start;i<save_end;i++)
	{
		sram[i]=0;
	}
}


void probe_sram_size()
{
	vu8* sram=MEM_SRAM;
	vu8* sram2=MEM_SRAM + 0x8000;
	u32 val1;
	u32 val2;
	u32 newval2;
	
	extern int ed_tilt_present(void);
	if (ed_tilt_present())
	{
		save_start = SAVE_START_32K;	//EverDrive GBA Pro tilt sensor from $8000 up (mbc7.c): 32KB
		return;
	}
	val1 = sram[0]+(sram[1]<<8)+(sram[2]<<16)+(sram[3]<<24);
	val2 = sram2[0]+(sram2[1]<<8)+(sram2[2]<<16)+(sram2[3]<<24);
	
	if (val2 == val1)
	{
		if (val1 == STATEID || val1 == STATEID2)
		{
			sram[0] = (val1^(STATEID^STATEID2)) & 0xFF;
			newval2 = sram2[0]+(sram2[1]<<8)+(sram2[2]<<16)+(sram2[3]<<24);
			//value has changed => 32k save is mirrored
			if (newval2 != val2)
			{
				save_start = SAVE_START_32K;
			}
			else
			{
				save_start = SAVE_START_64K;
			}
			sram[0] = STATEID & 0xFF;
		}
		else
		{
			//no state ID in SRAM, xor first byte with FF and see if it changed elsewhere as well
			sram[0] ^= 0xFF;
			if (sram2[0] == sram[0])
			{
				save_start = SAVE_START_32K;
			}
			else
			{
				save_start = SAVE_START_64K;
			}
			sram[0] ^= 0xFF;
		}
	}
	else
	{
		//no match, it's 64K
		save_start = SAVE_START_64K;
	}
}

/*
void flush_xgb_sram()
{
	u8* sram=(u8*)XGB_SRAM;
	int i;
	for (i=0x0;i<0x8000;i++)
	{
		sram[i]=0;
	}
}
*/



//Up to v1.20 a state saved in the Save menu of a game list could leave as many bytes in place of its entry as there
//are ROMs (rom_keys). The entries behind them are whole, but not at a multiple of 4, where the GBA writes words 1 to
//3 bytes too low: over the end of the entry before, or, read with a wrong size, into the middle of one. Found when
//the saves are read, and only then (a list whose sizes and types are right up to its end is not looked at further),
//the list is put together again. If not everything up to the end can be read it ends at the damage, as it did.
static u32 rd16(const u8 *p)
{
	return p[0] | p[1] << 8;
}

static u32 rd32(const u8 *p)
{
	return rd16(p) | rd16(p + 2) << 16;
}

#define CHAIN_UNPACK (sram_copy + 0xE000)	//0x10000 bytes, as loadstate2 has them
#define CHAIN_NEW (sram_copy + 0x1E000)		//the list put together
#define CHAIN_STACK (sram_copy + 0x2CD00)	//(downwards; CHAIN_OLD ends at 0x2C954)
int on_stack(int (*f)(u32), u8 *sp, u32 arg);	//timeout.s

static u32 chain_entry(const u8 *p, const u8 *end)	//the size of what looks like an entry, or 0
{
	u32 size = p + sizeof(stateheader) <= end ? rd16(p) : 0;
	return size >= sizeof(stateheader) && !(size & 3) && rd16(p + 2) <= CONFIGSAVE && size <= (u32)(end - p) ? size : 0;
}

static int chain_whole(const u8 *p, u32 size)	//can its data be unpacked?
{
	u32 type = rd16(p + 2), at = sizeof(stateheader);
	int parts = 0;
	if (type == CONFIGSAVE)
	{
		return !memcmp(p + 16, "CFG", 3);
	}
	if (type == SRAMSAVE)
	{
		return unpack(p + at, size - at, CHAIN_UNPACK, 0x10000) == rd32(p + 4);
	}
	while (at + 8 < size)
	{
		u32 full = rd32(p + at), packed = rd32(p + at + 4), got;
		if (packed > size - at - 8 || (got = unpack(p + at + 8, packed, CHAIN_UNPACK, 0x10000)) < full || !got)
		{
			return 0;
		}
		at += 8 + packed;
		parts++;
	}
	return at == size && parts > 0 && parts <= 2;
}

//the entry at dest, from p: is it whole? lost: so many of its last bytes may have been written over
static int chain_fix(u8 *dest, u32 size, const u8 *p)
{
	static const u8 tail[] = {0x11, 0, 0, 0, 0, 0}, mark[] = {'R', 'T', 'C', '1'};
	int k, lost = (p + size - sram_copy) & 3;
	if (lost && rd16(dest + 2) == SRAMSAVE && !memcmp(dest + size - 4, mark, 4 - lost))
	{
		memcpy(dest + size - lost, mark + 4 - lost, lost);	//its clock setting (rtc_rec)
	}
	for (k = 0; k < 5; k++)
	{
		if (chain_whole(dest, size))
		{
			return 1;
		}
		if (!lost || k == 4)
		{
			break;
		}
		memcpy(dest + size - lost, tail + 3 + k - lost, lost);	//LZO's end marker and k bytes of padding
	}
	return 0;
}

static u32 chain_take(const u8 *p, const u8 *end, u8 *dest)	//the entry at p to dest: its size, or 0
{
	u32 size = chain_entry(p, end);
	if (!size)
	{
		return 0;
	}
	bytecopy(dest, (u8*)p, size);
	return chain_fix(dest, size, p) ? size : 0;
}

static u32 chain_junk(const u8 *p, const u8 *end)	//as many bytes as ROMs in place of an entry, or 0
{
	u32 size = p[0] == 1 && chain_entry(p + 1, end) ? 1 : rd16(p);	//(one ROM: only the size's low byte)
	return size < sizeof(stateheader) ? size : 0;	//(more ROMs: chain_find)
}

static int chain_goes_on(const u8 *p, const u8 *end, u8 *dest)	//an entry or the list's end at p, or such damage?
{
	u32 lost;
	for (; p + 8 <= end; p += lost)
	{
		lost = (p - sram_copy) & 3;
		if ((rd32(p - lost) == 0 && rd32(p - lost + 4) == 0xFFFFFFFF) || chain_take(p, end, dest)
			|| (lost && chain_take(p - lost, end, dest)))
		{
			return 1;
		}
		lost = chain_junk(p, end);
		if (!lost)
		{
			break;
		}
	}
	return 0;
}

//The list put together is written back over the old one from its start on (chain_write). Switched off meanwhile nothing
//is gone: up to a byte (cut) it is the new list, from there on the old one, further back by what was taken out so far
//(shift), so the last bytes in front of cut are there twice. Both are noted, for as long as it takes, at the end of the
//room for the list, or at LIVE32_START if the list ends before: behind it a 32KB game's cart RAM may be live. Only where
//there are zeros, as there are again afterwards, so that nothing is lost whatever it belongs to. The note:
//"CUT", $A5, a checksum of the whole new list, cut (low byte, high byte, and that again: not the same, it is just a new
//one), shift. If what is put together then has not that checksum, the note is an old one (another version of Satoru
//wrote the list since), and does not count.
#define CHAIN_NOTE_SIZE 16
#define CHAIN_OLD ((u16*)(CHAIN_NEW + SAVE_START_64K))	//where each entry was
static const u8 chain_note[] = {'C', 'U', 'T', 0xA5};

static int chain_live32(const u8 *end)	//is a 32KB game's cart RAM live at LIVE32_START? (sram_live32 is not known yet)
{
	const u8 *p;
	for (p = sram_copy + 4; save_start == SAVE_START_64K && p < sram_copy + LIVE32_START; p++)
	{
		if (rd16(p + 2) == CONFIGSAVE && chain_entry(p, end) && !memcmp(p + 16, "CFG", 3))
		{
			return ((configdata*)p)->live_sram && rd32(p + 8);
		}
	}
	return 0;
}

static int chain_free(const u8 *p, u32 note)	//is there room for it? p: the old list's end
{
	int k;
	for (k = 0; k < CHAIN_NOTE_SIZE && !sram_copy[note + k]; k++);
	return k == CHAIN_NOTE_SIZE && p + 8 <= sram_copy + note;
}

static u32 chain_noted(void)	//where the note is, or 0
{
	if (save_start == SAVE_START_64K && !memcmp(sram_copy + LIVE32_START - CHAIN_NOTE_SIZE, chain_note, 4))
	{
		return LIVE32_START - CHAIN_NOTE_SIZE;
	}
	if (!memcmp(sram_copy + save_start - CHAIN_NOTE_SIZE, chain_note, 4) && !chain_live32(sram_copy + save_start))
	{
		return save_start - CHAIN_NOTE_SIZE;
	}
	return 0;
}

static u32 chain_sum(const u8 *p, u32 size)
{
	u32 sum = 0x811C9DC5;
	while (size--)
	{
		sum = (sum ^ *p++) * 0x01000193;
	}
	return sum;
}

static void chain_clear(u32 at, u32 size)	//in the copy and in GBA SRAM
{
	vu8 *sram = MEM_SRAM;
	for (; size--; at++)
	{
		sram_copy[at] = 0;
		sram[at] = 0;
	}
}

static __attribute__((noinline)) void chain_write(u32 from, u32 to, u32 sum, u32 note)	//from: up to there it is written, the start of
							//an entry or cut (noinline: savetest stops here)
{
	vu8 *sram = MEM_SRAM, *m = sram + note;
	const u8 *e = sram_copy + 4;
	const u16 *old = CHAIN_OLD;
	u32 k, at = from;
	while (at < to)
	{
		for (; e < sram_copy + at && rd16(e) != 0; e += rd16(e), old++);
		if (note && e == sram_copy + at && rd16(e) != 0)
		{
			k = *old - at;
			m[11] = k;
			m[12] = k >> 8;
		}
		if (note && at == from)
		{
			m[8] = from;
			m[9] = from >> 8;
			m[10] = from >> 8;
			for (k = 0; k < 4; k++)
			{
				m[4 + k] = sum >> 8 * k;
			}
			for (k = 0; k < 4; k++)
			{
				m[k] = chain_note[k];
			}
		}
		sram[at] = sram_copy[at];
		at++;
		if (note)
		{
			m[9] = at >> 8;
			m[8] = at;
			m[10] = at >> 8;
		}
	}
	if (note)
	{
		chain_clear(note, CHAIN_NOTE_SIZE);
	}
}

//the first entry from q on, to dest: its size, or 0. *at: where it is, or the list's end, or 0
static u32 chain_find(const u8 *q, const u8 *end, u8 *dest, const u8 **at)
{
	u32 size, k;
	for (*at = q; q + 8 <= end; *at = ++q)
	{
		k = (q - sram_copy) & 3;
		if (rd32(q - k) == 0 && rd32(q - k + 4) == 0xFFFFFFFF)
		{
			return 0;
		}
		if ((size = chain_take(q, end, dest)) != 0)
		{
			return size;
		}
	}
	*at = 0;
	return 0;
}

static int chain_blank(const u8 *p, u32 size)
{
	while (size > 1)
	{
		if (p[--size] != p[0])
		{
			return 0;
		}
	}
	return 1;
}

static void chain_remove(u8 *p, u8 *end)	//the entry at p; end: behind the list's terminator
{
	u32 size = rd16(p);
	bytecopy(p, p + size, end - p - size);
}

static int chain_repair(u32 note)	//note: go on with it, where chain_noted found it
{
	const u8 *p = sram_copy + 4, *end = sram_copy + save_start, *q;
	u8 *dest = CHAIN_NEW, *e, *f;
	configdata *cfg = NULL;
	u32 size, next, from = 0, entries = 0, sum;
	const u8 *cut = NULL, *m = sram_copy + note;
	int damaged = note != 0, lost, k;
	u8 *first = CHAIN_NEW;
	if (note)
	{
		end = m + CHAIN_NOTE_SIZE;
		from = m[9] == m[10] ? rd16(m + 8) : m[9] << 8;
		cut = sram_copy + from;
	}
	else if (chain_live32(end))
	{
		end = sram_copy + LIVE32_START;
	}
	for (;;)
	{
		lost = (p - sram_copy) & 3;
		if (p + 8 > end)
		{
			return 0;
		}
		if (cut)	//up to there as it was put together
		{
			next = rd16(m + 11);
			size = cut == p ? 0xFFFF : p[0] | p[cut == p + 1 ? 1 + next : 1] << 8;	//(the byte at cut may be written too)
			if (size == 0)
			{
				break;
			}
			if (p + size <= cut)
			{
				bytecopy(dest, (u8*)p, size);
			}
			else
			{
				if (p + next <= cut)	//this one: its start is here, its end in the old list
				{
					p += next;
					bytecopy(dest, (u8*)p, size);
					bytecopy(dest, (u8*)p - next, cut - (p - next));
					size = chain_fix(dest, size, p) ? size : 0;
				}
				else
				{
					size = chain_find(p + next, end, dest, &p);
					if (!p)
					{
						return 0;
					}
				}
				cut = NULL;		//(from here on it is the old list)
			}
			CHAIN_OLD[entries] = p - sram_copy;
			entries += size != 0;
			p += size;
			dest += size;
			continue;
		}
		if (lost ? rd32(p - lost) == 0 && rd32(p - lost + 4) + 1 <= 1 : rd16(p) == 0)	//(the end, or cleared behind it)
		{
			break;
		}
		size = chain_take(p, end, dest);
		if (!size && lost && (size = chain_take(p - lost, end, dest)))
		{
			p -= lost;	//stored after the damage
		}
		if (!size)
		{
			lost = chain_junk(p, end);
			if (lost && chain_goes_on(p + lost, end, dest))
			{
				first = damaged ? first : dest;
				damaged = 1;
				p += lost;
				continue;
			}
		}
		if (!size && (size = chain_entry(p, end)))
		{
			if (!damaged && chain_goes_on(p + size, end, dest))
			{
				bytecopy(dest, (u8*)p, size);	//as it was
			}
			else
			{
				size = 0;	//(it can't be unpacked: a later one went into it, or cut, chain_cut)
			}
		}
		if (!size)
		{
			size = chain_find(p + 1, end, dest, &q);
			if (!q)
			{
				if (!damaged)
				{
					return 0;
				}
				break;
			}
			first = damaged ? first : dest;
			damaged = 1;
			p = q;
		}
		CHAIN_OLD[entries] = p - sram_copy;
		entries += size != 0;
		p += size;
		dest += size;
	}
	if (!note && damaged)
	{
		note = LIVE32_START - CHAIN_NOTE_SIZE;
		if (end <= sram_copy + LIVE32_START || !chain_free(p, note))
		{
			note = end - CHAIN_NOTE_SIZE - sram_copy;
			note = chain_free(p, note) ? note : 0;
		}
	}
	*(u32*)dest = 0;
	((u32*)dest)[1] = 0xFFFFFFFF;
	//a game that didn't find its cart RAM any more started an empty one, which would hide it
	for (e = CHAIN_NEW; (size = rd16(e)) != 0; e += size)
	{
		if (rd16(e + 2) == CONFIGSAVE)
		{
			cfg = (configdata*)e;
		}
		if (rd16(e + 2) != SRAMSAVE || !chain_whole(e, size) || chain_blank(CHAIN_UNPACK, rd32(e + 4)))
		{
			continue;
		}
		for (f = e + size; rd16(f) != 0; )
		{
			if (rd16(f + 2) == SRAMSAVE && rd32(f + 12) == rd32(e + 12) && chain_whole(f, rd16(f))
				&& chain_blank(CHAIN_UNPACK, rd32(f + 4)))
			{
				chain_remove(f, dest + 8);
				first = f < first ? f : first;
				for (k = 0, q = CHAIN_NEW; q < f; q += rd16(q), k++);
				memmove(CHAIN_OLD + k, CHAIN_OLD + k + 1, (entries - k) * 2);
			}
			else
			{
				f += rd16(f);
			}
		}
	}
	if (!from && cfg && cfg->sram_checksum)	//the live one too
	{
		for (e = CHAIN_NEW; (size = rd16(e)) != 0; e += size)
		{
			if (rd16(e + 2) == SRAMSAVE && rd32(e + 12) == cfg->sram_checksum && chain_whole(e, size)
				&& !chain_blank(CHAIN_UNPACK, rd32(e + 4)))
			{
				u8 *live = cfg->live_sram && save_start == SAVE_START_64K ? MEM_SRAM + LIVE32_START : MEM_SRAM + save_start;
				u32 n = rd32(e + 4);
				if (chain_blank(live, n < 0x2000 || (cfg->live_sram && save_start == SAVE_START_64K) ? n : 0x2000))
				{
					cfg->sram_checksum = 0;
					cfg->live_sram = 0;
					for (k = 0, q = CHAIN_NEW; q < (u8*)cfg; q += rd16(q), k++);
					k = CHAIN_OLD[k] + ((u8*)&cfg->live_sram - (u8*)cfg);	//(where it was too: chain_write)
					chain_clear(k, 1 + sizeof(cfg->sram_checksum));
				}
				break;
			}
		}
	}
	for (dest = CHAIN_NEW; (size = rd16(dest)) != 0; dest += size);
	size = dest + 8 - CHAIN_NEW;
	sum = chain_sum(CHAIN_NEW, size);
	if ((from && sum != rd32(m + 4)) || sram_copy + 4 + size > end)
	{
		return 0;
	}
	bytecopy(sram_copy + 4, CHAIN_NEW, size);
	from = from ? from : 4 + (first - CHAIN_NEW);
	if (from > 4)
	{
		bytecopy(MEM_SRAM + 4, sram_copy + 4, from - 4);
	}
	chain_write(from, 4 + size, sum, note);
	return 1;
}

static __attribute__((noinline)) void chain_check(void)	//(not in getsram, whose stack frame it would make bigger)
{
	u8 *p = sram_copy + 4, *end = sram_copy + save_start, *last = NULL;
	u32 size, note;
	int in_order, done;
	while (rd16(p) != 0 && (size = chain_entry(p, end)) != 0 && p + size + 8 <= end)
	{
		last = p;
		p += size;
	}
	in_order = rd16(p) == 0;
	if (base_save_start == 0 && using_flashcart())	//(getsram sets it) when switched on: later a new state is
	{						//where this unpacks (savestate2)
		//The end is 0 and FFFFFFFF. Only zeros: cleared by an old version, or switched off while the list was
		//written, in an entry that had become bigger: then its data is not whole
		in_order = in_order && rd32(p) == 0 && (rd32(p + 4) == 0xFFFFFFFF
			|| (rd32(p + 4) == 0 && (!last || chain_whole(last, p - last))));
		note = chain_noted();
		done = note && on_stack(chain_repair, CHAIN_STACK, note);	//(too deep for the stack in IWRAM)
		if (!done && note && in_order && p + 8 <= sram_copy + note)
		{
			chain_clear(note, CHAIN_NOTE_SIZE);	//an old one
		}
		if (!done && !in_order)
		{
			done = on_stack(chain_repair, CHAIN_STACK, 0);
		}
		if (note || !in_order || rd32(p + 4) == 0)
		{
			cleanup_ewram();
		}
		last = cfg_find(sram_copy, save_start);
		if (in_order && !done && rd32(p + 4) == 0xFFFFFFFF && last)
		{
			//Zeros behind the list, as always, also if it was switched off while something was put there (list_change)
			for (end = ((configdata*)last)->live_sram ? sram_copy + LIVE32_START : end, p += 8; p < end; p += 4)
			{
				if (*(u32*)p && MEM_SRAM[0] == (STATEID & 0xFF))
				{
					chain_clear(p - sram_copy, 4);
				}
			}
		}
		in_order |= done;
	}
	if (in_order)
	{
		return;
	}
	*(u32*)p = 0;
	((u32*)p)[1] = 0xFFFFFFFF;
}

void getsram()	//copy GBA sram to sram_copy
{
	//called by: managesram, deletemenu, savestatemenu, findstate, loadstatemenu
	if (sram_copy == NULL)
	{
		sram_copy = ewram_start;
		sram_copy[0] = 0;
		lzo_workspace = NULL;
		//uncompressed_save = NULL;
		//compressed_save = NULL;
	}
	
	u8 *sram = MEM_SRAM;
	u8 *sramCopy = sram_copy;
	u32 *sramCopy32 = (u32*)sramCopy;
	
	if(sramCopy32[0] != STATEID)	//if sram hasn't been copied already
	{
		probe_sram_size();  //stop NO$GBA from copying out-of-range data
		bytecopy(sramCopy, sram, save_start);	//copy everything to sram_copy
		list_resume();
		if(!(sramCopy32[0] == STATEID || sramCopy32[0] == STATEID2)) //valid gba save ram data?
		{
			sramCopy32[0] = STATEID;	//nope.  initialize
			sramCopy32[1] = 0;
		}
		chain_check();
		//a 32KB game's cart RAM live at LIVE32_START (from before a power-off, or still running)
		base_save_start = save_start;
		sram_live32 = 0;
		if (save_start == SAVE_START_64K)
		{
			stateheader *sh = (stateheader*)(sramCopy + 4);
			while ((u8*)sh + sizeof(stateheader) <= sramCopy + LIVE32_START)
			{
				int sz = sh->size;
				if (!sz || (u8*)sh + sz > sramCopy + LIVE32_START) break;
				if (sh->type == CONFIGSAVE)
				{
					/* live_sram/sram_checksum are at offsets 7/8: readable
					 * in any config entry that fits (sz>=12 for those
					 * fields; older 48-byte configs included). */
					if (sz >= 12 && ((configdata*)sh)->live_sram && ((configdata*)sh)->sram_checksum)
					{
						save_start = LIVE32_START;
						sram_live32 = 1;
					}
					break;
				}
				sh = (stateheader*)((u8*)sh + sz);
			}
		}
	}
}

//MBC30 (Japanese Pokemon Crystal: MBC3 with 64KB of cart RAM, header RAM size $05): Satoru keeps
//at most 32KB of cart RAM, so such a game gets its own save: its 64KB cart RAM *is* the GBA's 64KB
//SRAM (mappers.s maps $A000 banks 0-7 straight to it; reads and writes are bytes, as SRAM needs).
//Only when nothing else can be in that SRAM: run from a flash cart as its only game (not a
//compilation, not Pogoshell), 64KB of writable SRAM, and no Satoru saves in it (sram_has_saves). Then
//Satoru's own save system stays off (using_flashcart() is 0, and every writer to GBA SRAM checks
//mbc30_raw as well): no config, saved states or packed saves. The GBA save is the plain cart RAM.
EWRAM_BSS IN_ORDER u8 mbc30_raw;
EWRAM_BSS IN_ORDER u8 rom_preview;	//the ROM menu runs the game under its cursor (main.c rommenu): no auto save

static int sram_is_64k(void)	//writable, and not mirrored at $8000. Byte 0 is put back.
{
	vu8 *sram = MEM_SRAM;
	u8 b0 = sram[0], b8 = sram[0x8000];
	int ok;
	extern int ed_tilt_present(void);
	if (ed_tilt_present())
	{
		return 0;	//$8000 up is the EverDrive GBA Pro's tilt sensor (mbc7.c)
	}
	sram[0] = b0 ^ 0xFF;
	ok = sram[0] == (u8)(b0 ^ 0xFF) && sram[0x8000] == b8;
	sram[0] = b0;
	return ok && sram[0] == b0;
}

//A Satoru save in GBA SRAM with anything to lose in it: any entry but a config, also this game's own. Those were made
//while another game's were there, and were lost when the last of these had been deleted. Or a config that names an owner
//(configdata.sram_checksum): that game's cart RAM is live behind the list, and need not have an entry in it.
static int sram_has_saves(void)
{
	vu8 *sram = MEM_SRAM;
	u32 id = sram[0] | sram[1] << 8 | sram[2] << 16 | sram[3] << 24;
	u32 off = 4;
	if (id != STATEID && id != STATEID2)
	{
		return 0;		//no Satoru save (blank, or this game's cart RAM)
	}
	while (off + sizeof(stateheader) <= 0x10000)
	{
		u32 size = sram[off] | sram[off + 1] << 8;
		u32 type = sram[off + 2] | sram[off + 3] << 8;
		if (size == 0)
		{
			return 0;
		}
		if (size < sizeof(stateheader) || type != CONFIGSAVE
			|| sram[off + 8] || sram[off + 9] || sram[off + 10] || sram[off + 11])
		{
			return 1;
		}
		off += size;
	}
	return 1;
}

static void mbc30_rtc_load(void);
int mbc30_raw_select(u32 cartflags)	//mbc3init (mappers.s): 1 = MBC30 cart RAM in GBA SRAM
{
	mbc30_raw = 0;
	if (!(cartflags & 2) || romstart == NULL || romstart[0x149] != 0x05)	//battery, 64KB cart RAM
	{
		return 0;
	}
	if (!((u32)textstart & 0x8000000) || roms != 1)
	{
		return 0;
	}
#if POGOSHELL
	if (pogoshell)
	{
		return 0;
	}
#endif
#if MOVIEPLAYER
	if (usingcache)
	{
		return 0;
	}
#endif
	if (!sram_is_64k() || sram_has_saves())
	{
		return 0;
	}
	mbc30_raw = 1;
	mbc30_rtc_load();
	return 1;
}

//current game (32KB cart RAM, loaded in XGB_SRAM): keep its cart RAM live at LIVE32_START.
//Returns 0 if it can't (32K GBA SRAM, or saves don't fit below LIVE32_START).
static int take_live32(void)
{
	if (base_save_start != SAVE_START_64K || sram_live32 || mbc30_raw)
	{
		return 0;
	}
	findstate(0, CONFIGSAVE, NULL);		//updates totalstatesize
	if (totalstatesize + 8 + LIVE32_MARGIN > LIVE32_START)
	{
		return 0;
	}
	save_start = LIVE32_START;
	sram_live32 = 1;
	bytecopy(MEM_SRAM + LIVE32_START, XGB_SRAM, 0x8000);
	register_sram_owner();
	set_sram_writer(1);
	return 1;
}

//Auto save: a 32KB game whose cart RAM is not written through (32K GBA SRAM, or saves
//don't leave room) gets its cart RAM packed into the save whenever the game disables cart RAM
//after writing to it, so saving in the game and switching off keeps the save there too.
static void auto_save_writer(void)
{
	sram_dirty_flag = 0;
	if (g_sramsize == 3 && !sram_live32)
	{
		set_sram_writer(2);
	}
}

//Some games write to their cart RAM in every few frames, so that the auto save's count never ends: Telefang on its map
//the same values again and again, Loppi Puzzle Magazine new ones. They were never packed, and what the player had saved
//was gone at power-off. And about 50 never disable their cart RAM, so that no count starts: Survival Kids, Medarot. So
//while the count runs, or without one if the cart RAM was written to, it goes by what is in the cart RAM: a checksum for each KB, 4 of them
//every 16th frame (timeout.s frame_work), all in a round of 128 frames, about 2 seconds.
#define AUTOSAVE_BLOCKS 32
#define AUTOSAVE_MORE 12	//no room: so many frames later the player is asked, if the game has not written on until then,
#define AUTOSAVE_DENSE 4	//or so many, if it wrote in as many frames at least: then it does not make long breaks
#define AUTOSAVE_CALM 16	//so long (x 16 frames, 4 seconds) without a write before: this is a save of the game
#define AUTOSAVE_PAUSE 56	//rounds, 2 minutes: a game that writes all the time is not asked for more often
#define AUTOSAVE_MINUTE 28	//one that never disables its cart RAM, if it was calm before
#define AUTOSAVE_LONG 112	//4 minutes: one that has nothing but work data in it
#define AUTOSAVE_BROKEN 16	//so many times it wrote on before the player was asked: it does so all the time
#define AUTOSAVE_RETRY 0xFF
typedef struct
{
	u32 packed[AUTOSAVE_BLOCKS];	//as it was packed last, or was to be when there was no room, if known
	u32 seen[AUTOSAVE_BLOCKS];	//as it was in the last round
	u32 moving, moved, moved2;	//blocks that changed in this round, in the one before and before that (bits)
	u16 last;			//the round it was packed in, or was tried
	u16 since;			//the round in which something new was seen first
	u16 round;			//the last one that was complete: moved and moved2 are from then
	u16 asked;			//no room: the round in which the player was asked last, and
	u16 wrote, changed;		//when the game wrote last, and something new (frames / 16)
	u8 known, waiting;		//waiting: there is something new (since)
	u8 parts;			//of this round (bits)
	u8 quick;			//questions since it was calm last
	u8 menu, still;			//ui_wait: frames that Satoru's menu has waited (AUTOSAVE_MENU), and how
					//often nothing had changed since the look before
	u8 calm;			//waiting, and it was calm before
	u8 wait;			//bit 3 of sram_unpacked: so many rounds after the last question; 0: AUTOSAVE_MORE;
					//AUTOSAVE_RETRY: only tried again, 8 seconds after the last time
	u8 broken, same;		//AUTOSAVE_BROKEN; ui_wait_through: looks in a row in which only blocks that had changed before changed
	u16 unsaid;			//autosave_said: the last frame (its low half) without "sa"
	u32 rest[2];			//autosave_rest as it was packed, and as it was in the last round
} autosave_t;
extern autosave_t AUTOSAVE_STATE;	//equates.h: borrowed EWRAM
u32 autosave_sum(const u8 *p, u32 size);	//timeout.s
u32 list_sum32(const u8 *p, u32 size);	//(this one is in GBA SRAM, listnote)

//Pokemon Red, Blue and Green unpack their pictures to $A000-$A497 in bank 0 and leave it enabled: that alone was packed
//every 8 seconds. For auto_save_check their second KB is only what follows: free, and from $A598 the Hall of Fame. The
//save is in bank 1. (Only these, up to 1 MB: other games save there. When it is packed for another reason, all of it is)
//Yellow (2) does, too, but disables its cart RAM after each: autosave_decide
static int rom_pictures(const u8 *rom)
{
	const char *title = (const char*)rom + 0x134;
	return rom[0x148] > 5 ? 0 : !strncmp(title, "POKEMON RED", 12) || !strncmp(title, "POKEMON BLUE", 13)
		|| !strncmp(title, "POKEMON GREEN", 14) ? 1 : !strncmp(title, "POKEMON YELLOW", 15) || !strncmp(title, "POKEMON YELAPS", 14) ? 2 : 0;
}

static int autosave_pictures(void)
{
	return rom_pictures(romstart);
}

static u32 autosave_rest(void)
{
	return autosave_sum(XGB_SRAM + 0x498, 0x800 - 0x498);	//(and 24 bytes more: it takes 32 at a time)
}

static void autosave_unknown(void)	//cleanup_ewram: save code may have written over it, or an entry was deleted, a state
{					//loaded, another game started
	autosave_t *a = &AUTOSAVE_STATE;
	memset32(a, 0, sizeof(*a));
	a->last = a->asked = (frametotal >> 7) - 0x100;	//(long ago)
	a->wrote = a->changed = (frametotal >> 4) - 0x100;
}

static void autosave_note(void)	//the cart RAM as it is now was packed, or was to be
{
	autosave_t *a = &AUTOSAVE_STATE;
	int i;
	for (i = 0; i < AUTOSAVE_BLOCKS; i++)
	{
		a->packed[i] = a->seen[i] = autosave_sum(XGB_SRAM + i * 0x400, 0x400);
	}
	a->rest[0] = a->rest[1] = autosave_rest();
	a->known = 1;
}

static void autosave_asked(void)	//there was no room for it, and the player goes on
{
	autosave_t *a = &AUTOSAVE_STATE;
	a->asked = frametotal >> 7;
	a->wrote = a->changed = frametotal >> 4;
}

void autosave_went_on(void)	//in Satoru's menu (ui)
{
	if (sram_unpacked & 2)
	{
		autosave_note();
		autosave_asked();
	}
}

//Blocks in which Pokemon Gold and Silver do not save: the windows under a menu ($BC00-$BFFF in bank 0, how many bytes depends
//on the windows) and pictures ($A000). Their saves change others, too. If there is no room the player would be asked each
//time the START menu opens
static int rom_windows(const u8 *rom)
{
	const char *title = (const char*)rom + 0x134;
	return !strncmp(title, "POKEMON_GLD", 11) || !strncmp(title, "POKEMON_SLV", 11);
}

static u32 autosave_scratch(void)
{
	return rom_windows(romstart) ? 0x81 : 0;
}

//The Pokemon card games write their save in 15 frames without a break of more than one, and 3 frames later they can have
//said that it is saved (22 with slow text): packed after 2 frames, and the player is asked at once
static int autosave_is_early(void)
{
	const char *title = (const char*)romstart + 0x134;
	return !strncmp(title, "POKECARD", 8) || !strncmp(title, "POKEMON CARD GB", 15) || !strncmp(title, "POKEMON-CG2", 11);
}

static int autosave_same(const u32 *sums, u32 except)	//is the cart RAM still so?
{
	int i;
	for (i = 0; i < AUTOSAVE_BLOCKS; i++)
	{
		if (!(except >> i & 1) && autosave_sum(XGB_SRAM + i * 0x400, 0x400) != sums[i])
		{
			return 0;
		}
	}
	return 1;
}

#define QUICKHACK_SIZE 56		//equates.h
#define QUICKHACK_KEPT 0x5150414B

//the blocks that changed in the last two rounds, if that is not long ago: kept over cleanup_ewram
void autosave_work(u32 *work, int set)
{
	autosave_t *a = &AUTOSAVE_STATE;
	u32 now = frametotal >> 7;
	if (set)
	{
		a->moved = work[0];
		a->moved2 = work[1];
		a->round = now;
	}
	else if ((u16)(now - a->round) > 2)
	{
		work[0] = work[1] = 0;
	}
	else
	{
		work[0] = a->moved;
		work[1] = a->moved2;
	}
}

//Switched off in the menu (other settings): what the game has saved is packed when Satoru's menu opens, and before the
//GBA goes to sleep by itself. If the menu opens in the middle of a save, the game finishes it after the menu: that one is
//packed too. auto_save_check goes on looking, for the menu has to know what is only work data (ui_wait)
//Not for Pokemon, the card games and hacks of them too: when they say that the game is saved it has to be. (But for the
//windows of Gold and Silver: autosave_scratch.) The puzzle games and Pocket Bomberman write on and on, and say nothing (but for
//autosave_broken_off)
static int autosave_pokemon(void)
{
	const char *title = (const char*)romstart + 0x134;
	return !strncmp(title, "PM_", 3) || !strncmp(title, "PKP", 3) || !strncmp(title, "PKMN", 4) || (!strncmp(title, "POKE", 4) && strncmp(title, "POKEPON", 7)
		&& strncmp(title, "POKEMONPC", 9) && strncmp(title, "POKEBOM", 7));
}

//Hacks of them say that the game is saved as soon as 3 frames after the last write (Crystal Maeson, Orange), or they write something
//else in every frame, and the count never ends (Red++). So for any but the released games: when "sa" comes up in the text box ("saved
//the game", or as much in another language) while the count runs, the cart RAM is packed at once, before that is on the screen
static int autosave_is_hack(void)
{
	static const u16 released[] = { 0x047C, 0x064B, 0x0DAE, 0x129F, 0x14D7, 0x18D2, 0x1D34, 0x2EBC, 0x384A, 0x42F4, 0x4982, 0x4E8F,
		0x5637, 0x56A4, 0x5CDC, 0x5E9C, 0x66FB, 0x682D, 0x6FC6, 0x7350, 0x7691, 0x778A, 0x7AFC, 0x8460, 0x8858, 0x89D2, 0x8A70, 0x91E6,
		0x9353, 0x985B, 0x9A40, 0x9C29, 0x9D0A, 0xA2C1, 0xAF7C, 0xB7C1, 0xB866, 0xCD6E, 0xCE0C, 0xD984, 0xDBBA, 0xDC36, 0xDC97, 0xDDD5,
		0xEDD9, 0xF2E2, 0xF547, 0xFB8C };	//(their checksums in the ROM header: Red to Crystal, all languages)
	int i, sum = romstart[0x14E] << 8 | romstart[0x14F];
	for (i = 0; i < sizeof(released) / 2; i++)
	{
		if (released[i] == sum)
		{
			return 0;
		}
	}
	return autosave_pokemon();
}

static int autosave_is_said(const u8 *c)	//(the letters are 0xA0 to 0xB9, a space is 0x7F, in the first five of them)
{
	if (c[0] == 0xB2)
	{
		return c[1] == 0xA0 ? !(c[-2] == 0xB6 && c[-1] == 0x7F) && !(c[2] == 0xB5 && c[3] == 0xA8)	//"sa", but not that of "Now
			: (c[1] == 0xA8 && c[2] == 0xA2) || (c[1] == 0xAF && c[2] == 0xA4);	//saving...": it may be about to write, and
	}		//half of that would be packed. "sic", "spe": gesichert (Prism in German: 3 frames after the last write), gespeichert
	return c[0] == 0xA6 && c[1] == 0xB4 && c[2] == 0xA0 && c[3] == 0xB1 && c[4] == 0xA3 && c[5] != 0x7F	//"guard", guardado, but
		&& !(c[5] == 0xA0 && (c[6] == 0xAD || c[6] == 0x7F));						//not guardando
}

int autosave_said(void)	//timeout.s frame_work, every frame while the count runs, if autosave_early is 1: now?
{
	static const u16 lines[] = { 0x19C0, 0x1A00, 0x1DC0, 0x1E00 };	//of the text box, in both maps
	autosave_t *a = &AUTOSAVE_STATE;
	u16 frame = frametotal;
	u32 work[2];
	int i, j;
	for (i = 0; i < 4; i++)
	{
		const u32 *p = (const u32*)(XGB_VRAM + lines[i]);
		for (j = 0; j < 5; j++)
		{
			u32 x = p[j] ^ 0xB2B2B2B2, y = p[j] ^ 0xA6A6A6A6;	//an "s" or a "g" among these four?
			if ((((x - 0x01010101) & ~x) | ((y - 0x01010101) & ~y)) & 0x80808080)
			{
				const u8 *c = (const u8*)&p[j];
				if (autosave_is_said(c) || autosave_is_said(c + 1) || autosave_is_said(c + 2) || autosave_is_said(c + 3))
				{
					if ((u16)(frame - a->unsaid) != 1)	//(it stood there before, "save the game?")
					{
						return 0;
					}
					autosave_work(work, 0);		//not for what changes in every round and nothing else
					return !a->known || !autosave_same(a->packed, work[0] & work[1]);
				}
			}
		}
	}
	a->unsaid = frame;
	return 0;
}

static int autosave_off(void)
{
	return (autostate & (AUTOSAVE_OFF | AUTOSAVE_ONCE)) == AUTOSAVE_OFF && !autosave_pokemon();
}

#if SPEEDHACKS_NEW
//The hacks for the game's wait loops stay: found anew at another moment they were not always the same ones, and
//the game was slower from then on (Zen-Nihon Shounen Soccer Taikai, 8 %). What quickhackfinder knows of them is
//where this packs; it waits at the end of the copy of GBA SRAM, if the list does not go that far
#define HACKS_COPY ((u32*)(sram_copy + SAVE_START_64K) - (2 + QUICKHACK_SIZE / 4))
extern u8 QUICKHACK_STATE[];
static __attribute__((noinline)) void hacks_keep(void)
{
	stateheader *sh;
	u32 *keep;
	FindStateByIndex(0, CONFIGSAVE, &sh);	//(sram_copy, totalstatesize)
	keep = HACKS_COPY;
	hacks_kept = sram_copy + 4 + totalstatesize + 8 <= (u8*)keep;
	if (hacks_kept)
	{
		memcpy(keep + 1, QUICKHACK_STATE, QUICKHACK_SIZE);
		keep[0] = keep[1 + QUICKHACK_SIZE / 4] = QUICKHACK_KEPT;
	}
}

static __attribute__((noinline)) void hacks_again(void)
{
	const u32 *keep = HACKS_COPY;
	if (hacks_kept)
	{
		hacks_kept = 0;
		if (keep[0] == QUICKHACK_KEPT && keep[1 + QUICKHACK_SIZE / 4] == QUICKHACK_KEPT)
		{
			memcpy(QUICKHACK_STATE, keep + 1, QUICKHACK_SIZE);
		}
		else
		{
			speedhack_reset();	//(the delete menu was there)
		}
	}
}
#endif

typedef struct	//what autosave_pack takes over the packing, which goes deep: AUTOSAVE_STATE is where it works
{
	u32 work[2];
	u16 asked, wrote, changed;
	u8 quick, broken, menu, quiet;
} autosave_kept;

static __attribute__((noinline)) void autosave_keep(autosave_kept *k)
{
	const autosave_t *a = &AUTOSAVE_STATE;
	k->asked = a->asked;
	k->wrote = a->wrote;
	k->changed = a->changed;
	k->quick = a->quick;
	k->broken = a->broken;
	k->menu = a->menu;
	autostate &= ~AUTOSAVE_ONCE;
	autosave_work(k->work, 0);
	sram_dirty_flag = 0;
}

static __attribute__((noinline)) void autosave_packed(autosave_kept *k)
{
	autosave_t *a = &AUTOSAVE_STATE;
	autosave_note();
	a->menu = k->menu;
	autosave_work(k->work, 1);
	a->last = frametotal >> 7;
	a->quick = 0;
	if (sram_unpacked & 2)
	{
		a->quick = k->quick + !k->quiet;
		autosave_asked();
		if (k->quiet)
		{
			a->broken = k->broken;
			a->asked = k->asked;
			a->wrote = k->wrote;
			a->changed = k->changed;
		}
	}
}

static void autosave_pack(int quiet)	//quiet: if there is no room the player is not asked
{
	autosave_kept k;
	int open = ui_border_visible & 1;	//(quicksave: "Saving..." is on screen, and it ends that itself)
	k.quiet = !!quiet;
	autosave_keep(&k);
#if SPEEDHACKS_NEW
	hacks_keep();
#endif
	backup_gb_sram(k.quiet ? 2 : sram_unpacked & 2 ? 4 : 1);
#if SPEEDHACKS_NEW
	hacks_again();
#endif
	autosave_packed(&k);
	if (!open && (ui_border_visible & 1))
	{
		make_ui_invisible();	//the player was asked for room (ask_for_room_run): the full screen starts again from here
	}
}

//A block that is not as it was packed, but as it was a round ago, was saved by the player, or the game has put its
//things in order: packed, at most every 8 seconds, for the game stands still for 5 GBA frames. A block that changes in
//every round (a clock, work data) does not count, but if there is nothing else it is packed after 10 seconds and then
//every 30, without a count 60. Not while the game may be in the middle of saving, for the good save would be replaced by half a new one:
//if a block has changed that did not in both rounds before (Survival Kids), or one that did not since it was looked at.
//If that goes on for a minute it is packed all the same, but for the last one.
//part: 0-7; off: the game has cart RAM disabled at the moment
//If there was no room and the player went on, it is tried all the same, but he is asked only a minute after the last time if
//it was calm before, else 2, and 4 if there is only work data: Survival Kids writes on and on. (Before, such a game was not
//saved any more.)
static void autosave_hook(int due);

//No room for a new entry, and the delete menu was left so. That was for what games write to their cart RAM at the start:
//it comes again after half a minute, for what was saved until then, and for each save after that
static int autosave_too_soon(void)
{
	return (sram_unpacked & 2) && frametotal < 1800 && findgame(SRAMSAVE, NULL) < 0;
}

enum { CHECK_HOOK = 1, CHECK_DUE = 2, CHECK_PACK = 4, CHECK_QUIET = 8 };	//what auto_save_check does then; << 8: the wait after it

//The Pokemon puzzle games write to their cart RAM when they like, and say nothing. But if the player breaks a game off they tell him to
//switch off: within 12 frames it is in the blocks 2-4 and 8-17, and $AB36 of bank 1 is 2, until he goes on with it or gives it up (0)
static int autosave_broken_off(void)
{
	const char *title = (const char*)romstart + 0x134;
	return XGB_SRAM[0x2B36] == 2 && (!strncmp(title, "POKEPON", 7) || !strncmp(title, "POKEMONPC", 9));
}

static __attribute__((noinline)) u32 autosave_look_at(int part, int off, int count)
{
	autosave_t *a = &AUTOSAVE_STATE;
	u32 sum, now = frametotal >> 7, fresh = 0, settled, since_last;
	int i, due, quiet, pictures = autosave_pictures();
	if ((sram_unpacked & 8) && !autosave_off() && (!a->wait ? !count : a->wait == AUTOSAVE_RETRY ? (u16)(now - a->last) >= 4
		: (u16)(now - a->asked) >= a->wait))	//(the game may not write any more)
	{
		if (autosave_too_soon())
		{
			return 0;
		}
		if (count && sram_dirty_flag != 3)
		{
			sram_dirty_flag = 3;	//Pokemon Crystal enables and disables its cart RAM in every other frame, and the
			return 0;			//count never ends: when there was no write for 16 frames (it makes this 1)
		}
		return a->wait != AUTOSAVE_RETRY ? CHECK_HOOK | CHECK_DUE : CHECK_HOOK;
	}
	if (rom_preview || g_sramsize != 3 || sram_live32 || !using_flashcart() || !(count || sram_dirty_flag)
		|| a->menu || autosave_too_soon())	//(ui_wait looks itself)
	{
		return 0;
	}
	if (autosave_broken_off())
	{
		//It has to be on the cart as it is: if not it is packed, also if that is switched off in the menu, as soon as nothing at all was
		//written between two looks, 16 frames (a write makes the flag 1). If there is no room the player is asked, each time. But for
		//that all goes on as without this
		if (sram_dirty_flag < 3)
		{
			sram_dirty_flag = 4;	//(not 3: that is for a whole round)
		}
		else if (!a->known || !autosave_same(a->packed, ~0x3FF1C))
		{
			return CHECK_PACK;
		}
	}
	if (part == 0)
	{
		a->parts = 0;
		a->moving = 0;
		if (sram_dirty_flag)
		{
			sram_dirty_flag = 3;	//(a write makes it 1)
		}
	}
	for (i = part * 4; i < part * 4 + 4; i++)
	{
		sum = autosave_sum(XGB_SRAM + i * 0x400, 0x400);
		if (sum != a->seen[i])
		{
			a->seen[i] = sum;
			a->moving |= 1 << i;
		}
	}
	if (part == 0 && pictures)
	{
		a->moving &= ~3;
		sum = autosave_rest();
		if (sum != a->rest[1])
		{
			a->rest[1] = sum;
			a->moving |= 2;
		}
	}
	a->parts |= 1 << part;
	if (a->parts != 0xFF)
	{
		return 0;
	}
	a->parts = 0;
	for (i = 0; i < AUTOSAVE_BLOCKS; i++)
	{
		if (!a->known || a->seen[i] != a->packed[i])
		{
			fresh |= 1 << i;
		}
	}
	if (pictures)
	{
		fresh &= ~3;
		if (!a->known || a->rest[1] != a->rest[0])
		{
			fresh |= 2;
		}
	}
	settled = fresh & ~a->moving;
	if (!fresh)
	{
		a->waiting = 0;
		if (sram_dirty_flag == 3 && !(sram_unpacked & 8))
		{
			sram_dirty_flag = 0;	//as it was packed, and not written to
		}
	}
	else if (!a->waiting)
	{
		a->waiting = 1;
		a->since = now;
		a->calm = (u16)((frametotal >> 4) - a->changed) >= AUTOSAVE_CALM;
	}
	if (a->moving & ~autosave_scratch())
	{
		a->changed = frametotal >> 4;
	}
	if ((u16)(now - a->round) > 2)
	{
		a->moved = 0;	//(no rounds while there is nothing new)
	}
	a->round = now;
	fresh = a->moving & ~(a->moved & a->moved2);
	a->moved2 = a->moved;
	a->moved = a->moving;
	since_last = (u16)(now - a->last);
	due = (off || !count) && (u16)(now - a->since) >= 5 && since_last >= (count ? 14 : 28);
	if (a->waiting && !autosave_off() && ((settled && since_last >= 4) || due)
		&& (!fresh || ((u16)(now - a->since) >= 28 && since_last >= (count ? 28 : 56))) 
		&& autosave_same(a->seen, a->moving | (pictures ? 3 : 0)) && (!pictures || (a->moving & 2) || autosave_rest() == a->rest[1]))
	{
		int only = settled && !(settled & ~autosave_scratch());	//(not worth a question)
		if (only && (autostate & AUTOSAVE_OFF))
		{
			return 0;
		}
		due = !settled ? AUTOSAVE_LONG : a->calm ? AUTOSAVE_MINUTE : AUTOSAVE_PAUSE;
		quiet = only || ((sram_unpacked & 2) && (u16)(now - a->asked) < due);
		return CHECK_PACK | (quiet ? CHECK_QUIET : 0) | (only ? 0 : due << 8);
	}
	return 0;
}

void auto_save_check(int part, int off, int count)
{
	u32 todo = autosave_look_at(part, off, count);
	if (todo & CHECK_HOOK)
	{
		autosave_hook(todo & CHECK_DUE);
	}
	else if (todo & CHECK_PACK)
	{
		autosave_pack(todo & CHECK_QUIET);
		if ((todo & CHECK_QUIET) && todo >> 8 && (sram_unpacked & 2))
		{
			AUTOSAVE_STATE.wait = todo >> 8;
			sram_unpacked |= 8;
		}
	}
}

void auto_sleep(void)	//the GBA goes to sleep (io.s suspend), by itself after some minutes or from the menu, which has packed
{
	autosave_t *a = &AUTOSAVE_STATE;
	u32 work[2];
	autosave_work(work, 0);
	if (sram_dirty_flag && autosave_off() && !rom_preview && g_sramsize == 3 && !sram_live32 && using_flashcart() && !(sram_unpacked & 4)
		&& !((sram_unpacked & 2) && a->known && autosave_same(a->packed, work[0] | work[1])))	//(asked for that already)
	{
		autosave_pack(1);
		if (sram_unpacked & 2)	//no room: the player is asked as soon as the GBA is awake (auto_save_check)
		{
			autostate |= AUTOSAVE_ONCE;
			a->wait = 0;
			sram_dirty_flag = 2;
			sram_unpacked |= 8;
		}
	}
}

//Satoru's menu packs the cart RAM when it opens. In the middle of a save that replaced the good one by half a new one,
//and switched off in the menu the game had none (Pokemon Red: only NEW GAME). So if there is something new in it, but
//for work data, the menu waits until nothing has changed for 16 frames. After 36 it opens without packing (bit 2 of
//sram_unpacked): the packed save stays, and what the game has written is packed after the menu, when it has finished.
static u32 autosave_changed(void)	//since the last look, but for blocks that changed lately
{
	autosave_t *a = &AUTOSAVE_STATE;
	u32 changed = 0, sum, work[2];
	int i;
	autosave_work(work, 0);
	for (i = 0; i < AUTOSAVE_BLOCKS; i++)
	{
		sum = autosave_sum(XGB_SRAM + i * 0x400, 0x400);
		if (sum != a->seen[i])
		{
			a->seen[i] = sum;
			changed |= 1 << i;
		}
	}
	a->moving |= changed;
	return changed & ~(work[0] | work[1]);
}

//Cart RAM that is written through to GBA SRAM: the menu stopped the game between its data and their checksum, and switched
//off in the menu the save was gone (Pokemon Red with 64 KB: only NEW GAME). Has the game just switched its cart RAM on or
//off, the menu looks for 12 frames whether something changes (Pokemon Red takes 5 for the checksum), or for 4 if it only
//enables it over and over (Wario Land 3). If something does it waits until nothing has for 16 frames, at most 120.
//A game that writes to the same blocks all the time works there: 16 frames in all then
extern u8 sram_used_frame, sram_toggled_frame;	//(RamEnable)
static int written_through(void)
{
	return using_flashcart() && !rom_preview && (g_sramsize == 3 ? sram_live32 : g_sramsize == 1 || g_sramsize == 2 || g_sramsize == 5);	//(5: MBC2)
}

static __attribute__((noinline)) int ui_wait_through(autosave_t *a)	//(not inline: the save code runs under ui_wait and ui_key)
{
	u32 before = a->moving, changed;
	if (++a->menu % 4 == 1)
	{
		changed = autosave_changed();
		a->still = changed ? 0 : a->still + 1;
		a->same = !changed ? a->same : changed & ~before ? 0 : a->same + 1;
		if (a->menu > 120 || a->same >= 3 || a->still >= (a->moving ? 4 : (u8)(frametotal - sram_toggled_frame) < 20 ? 3 : 1))
		{
			a->menu = 0;
			sram_dirty_flag = 0;
			return 1;
		}
	}
	sram_dirty_flag = 2;	//(frame_work goes on calling this)
	return 0;
}

static __attribute__((noinline)) int ui_key_through(autosave_t *a)
{
	if (!written_through() || (!a->menu && (u8)(frametotal - sram_used_frame) >= 20))
	{
		return 0;
	}
	if (!a->menu)
	{
		autosave_changed();
		a->moving = 0;
		a->still = a->same = 0;
		a->menu = 1;
		sram_dirty_flag = 2;
	}
	return 1;
}

void ui_key(void)	//the keys for the menu (timeout.s line0)
{
	autosave_t *a = &AUTOSAVE_STATE;
	u32 work[2];
	if (ui_key_through(a))
	{
		return;
	}
	autosave_work(work, 0);
	if (sram_dirty_flag && g_sramsize == 3 && !sram_live32 && using_flashcart()
		&& !(a->known && autosave_same(a->packed, work[0] | work[1])))
	{
		if (!a->menu)
		{
			autosave_changed();
			a->menu = 1;
			a->still = 0;
		}
		return;
	}
	a->menu = 0;
	ui();
}

int ui_wait(void)	//every frame while it waits (timeout.s frame_work): 1: now
{
	autosave_t *a = &AUTOSAVE_STATE;
	if (written_through())
	{
		return ui_wait_through(a);
	}
	if (sram_dirty_flag)
	{
		if (++a->menu % 8 == 0)
		{
			a->still = autosave_changed() ? 0 : a->still + 1;
		}
		if (a->still < 2)
		{
			if (a->menu < 36)
			{
				return 0;
			}
			sram_unpacked |= 4;
			autostate |= AUTOSAVE_ONCE;
		}
	}
	a->menu = 0;
	return 1;
}

//The game has not written for 20 frames. It is packed, and if there is no room the player is asked a little later, unless the
//game writes on until then: after the last burst of a save, and before the game says that it is saved (Pokemon Gold, Silver
//and Crystal 35 frames after the last write). Each save of the game is packed or asked for, also if he went on without saving
//before. Zelda DX writes the same each second, and other games something new: they are asked for every 2 minutes.
enum
{
	HOOK_PACK = 1, HOOK_ASK = 2,	//to be packed: without a question, or with it if there is no room
	HOOK_THEN = 4,			//if there was no room (autosave_then): the player is to be asked,
	HOOK_NOW = 8, HOOK_SOON = 16, HOOK_DENSE = 32,	//when,
	HOOK_AGAIN = 64			//or as it was before: the wait of then, << 8
};

static __attribute__((noinline)) u32 autosave_decide(int due)
{
	if (rom_preview)
	{
		return 0;	//the flag stays: packed if the game is chosen (sram_preview_end)
	}
	if (autosave_off())
	{
		return 0;
	}
	sram_dirty_flag = 0;
	if (g_sramsize != 3 || sram_live32 || !using_flashcart())
	{
		return 0;	//written through already: packing now would release the live area
	}
	autosave_t *a = &AUTOSAVE_STATE;
	u16 when = frametotal >> 4;
	u32 all = 0, drawn = 0, saved, then;
	int i, ask, again = sram_unpacked & 8, wait = a->wait, pictures = autosave_pictures();
	then = HOOK_THEN | (autosave_too_soon() ? HOOK_SOON : 0) | (autosave_writes >= AUTOSAVE_DENSE ? HOOK_DENSE : 0);
	autosave_writes = 0;
	for (i = 0; i < AUTOSAVE_BLOCKS; i++)
	{
		all |= (u32)(!a->known || autosave_sum(XGB_SRAM + i * 0x400, 0x400) != a->packed[i]) << i;
	}
	if (pictures)		//(nothing was saved there: not packed, not asked for)
	{
		drawn = all & (a->known && autosave_rest() == a->rest[0] ? 3 : 1);
		all &= ~drawn;
	}
	saved = all & ~autosave_scratch();
	if (again && (due || (!wait && !saved)))
	{
		return HOOK_ASK;
	}
	if (!(sram_unpacked & 2))
	{
		return !all ? 0 : !saved ? ((autostate & AUTOSAVE_OFF) ? 0 : HOOK_PACK) : HOOK_PACK | then | HOOK_NOW;	//(!saved: not worth a question)
	}
	if (saved)
	{
		if ((u16)(when - a->changed) >= AUTOSAVE_CALM)
		{
			a->quick = a->broken = 0;
		}
		else if (again && !wait && a->broken < AUTOSAVE_BROKEN)
		{
			a->broken++;
		}
		ask = a->quick < 3 || (u16)((frametotal >> 7) - a->asked) >= AUTOSAVE_PAUSE;
		a->wrote = a->changed = when;
		if (a->broken == AUTOSAVE_BROKEN && ask)
		{
			return HOOK_ASK;
		}
		if (!ask && (u16)((frametotal >> 7) - a->last) < 4)	//on and on: packing each time would cost much of its speed
		{
			a->wait = AUTOSAVE_RETRY;
			sram_dirty_flag = 1;
			sram_unpacked |= 8;
			return 0;
		}
		return HOOK_PACK | then | (ask ? HOOK_NOW : 0);
	}
	if (all || drawn || pictures == 2 || autosave_scratch())	//(2: the same picture once more)
	{
		return (all && !(autostate & AUTOSAVE_OFF) ? HOOK_PACK : 0) | (again ? HOOK_AGAIN | wait << 8 : 0);
	}
	ask = (u16)(when - a->wrote) >= AUTOSAVE_CALM || (u16)((frametotal >> 7) - a->asked) >= AUTOSAVE_PAUSE;
	a->wrote = when;
	return then | (ask ? HOOK_NOW : 0);
}

static __attribute__((noinline)) int autosave_then(u32 todo)	//1: the player is asked now
{
	autosave_t *a = &AUTOSAVE_STATE;
	if (todo & HOOK_AGAIN)
	{
		a->wait = todo >> 8;
		sram_dirty_flag = 1;
	}
	else
	{
		a->wait = todo & HOOK_SOON ? 4 : todo & HOOK_NOW ? 0 : AUTOSAVE_PAUSE;
		if (!a->wait && autosave_early)
		{
			return 1;
		}
		if (!a->wait)
		{
			autosave_count = todo & HOOK_DENSE ? AUTOSAVE_DENSE : AUTOSAVE_MORE;
		}
		sram_dirty_flag = 2;
	}
	sram_unpacked |= 8;
	return 0;
}

static void autosave_hook(int due)	//due: now. (In steps: packing goes deep, and nothing else is to be on the stack then)
{
	u32 todo = autosave_decide(due);
	if (todo & (HOOK_PACK | HOOK_ASK))
	{
		autosave_pack(todo & HOOK_PACK);
	}
	if ((todo & (HOOK_THEN | HOOK_AGAIN)) && (sram_unpacked & 2) && autosave_then(todo))
	{
		autosave_pack(0);
	}
}

void auto_save_sram_hook(void)	//from RamEnable (mappers.s), only with sram_dirty_flag set
{
	autosave_hook(0);
}

//MBC3 clock settings (rtc.c rtc_slots) live in the config's spare bytes, after "CFG\0"
#define CFG_RTC_OFFSET (16 + 4)	//configdata.reserved4 + 4
static u8 *cfg_find(u8 *base, u32 limit)	//the config in GBA SRAM or a copy of it (byte reads)
{
	u8 *p = base + 4;
	u32 id = base[0] | base[1] << 8 | base[2] << 16 | base[3] << 24;	//byte reads: GBA SRAM
	if (id != STATEID && id != STATEID2)
	{
		return NULL;
	}
	while (p + 4 <= base + limit)
	{
		u32 size = p[0] | p[1] << 8, type = p[2] | p[3] << 8;
		if (size == 0 || p + size > base + limit)
		{
			break;
		}
		if (type == CONFIGSAVE)
		{
			return p;
		}
		p += size;
	}
	return NULL;
}
static u8 *cfg_rtc_bytes(u8 *base, u32 limit)	//the config's clock bytes
{
	u8 *p = cfg_find(base, limit);
	if (!p) return NULL;
	if ((p[0] | p[1] << 8) < CFG_RTC_OFFSET + RTC_SLOTS_SIZE) return NULL;
	if ((u32)(base + limit - p) < CFG_RTC_OFFSET + RTC_SLOTS_SIZE) return NULL;
	return p + CFG_RTC_OFFSET;
}

//Palettes chosen by hand for Game Boy games, kept per game in the config (game_pal): writeconfig
//notes the running game's palette when it differs from the automatic one, and every game start
//(GFX_reset, lcd.s) takes it from there. Read straight from GBA SRAM, so no RAM is needed for it.
#define CFG_GAMEPAL_OFFSET 48	//configdata.game_pal
static u32 get32le(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
int palette_count(void);	//ui.c
int GetAutoPaletteNumber(u8 *rom);	//gbcgamedetect.c
//An older version's key (checksum_this_old) stands for the running game in the clock slots (rtc.c
//key_is_this) and the palettes chosen by hand, unless an entry with that key has another game's title:
//games with the same first 16KB had one key (Pokemon Gold and Silver), and while Gold's save from an
//older version is there, Silver neither takes nor replaces Gold's clock or palette. Once Gold has taken
//its save (findgame) no entry tells, and the key counts as Silver's too, as it did then. Byte reads:
//GBA SRAM.
static int sram_title_is(const u8 *title, const u8 *name, int n)	//strncmp == 0, title in GBA SRAM
{
	int i;
	for (i = 0; i < n && (title[i] || name[i]); i++)
	{
		if (title[i] != name[i])
		{
			return 0;
		}
	}
	return 1;
}

int old_key_is_this(void)
{
	u8 *base = MEM_SRAM, *p = base + 4;
	u32 old = checksum_this_old();
	u32 id = base[0] | base[1] << 8 | base[2] << 16 | base[3] << 24;
	if (id != STATEID && id != STATEID2)
	{
		return 1;
	}
	while (p + sizeof(stateheader) <= base + save_start)
	{
		u32 size = p[0] | p[1] << 8, type = p[2] | p[3] << 8;
		if (size == 0)
		{
			break;
		}
		if (type != CONFIGSAVE && get32le(p + 12) == old	//stateheader.checksum, .title as title_is
			&& !sram_title_is(p + 16, romstart + 0x134, 15)
#if POGOSHELL
			&& !(pogoshell && sram_title_is(p + 16, (const u8*)pogoshell_romname, 32))
#endif
			)
		{
			return 0;
		}
		p += size;
	}
	return 1;
}

int GetGamePaletteNumber(u8 *rom)	//GFX_reset: this game's palette chosen by hand, else the automatic one
{
	if (using_flashcart() && !mbc30_raw)
	{
		u8 *p = cfg_find(MEM_SRAM, save_start);
		if (p && (p[0] | p[1] << 8) >= CFG_GAMEPAL_OFFSET + GAME_PAL_SLOTS * 5)
		{
			u32 sum = checksum_this(), old = checksum_this_old();
			int i, oldok = old_key_is_this();
			for (i = 0; i < GAME_PAL_SLOTS; i++)
			{
				const u8 *e = p + CFG_GAMEPAL_OFFSET + i * 5;
				if (sum != 0 && (get32le(e) == sum || (oldok && get32le(e) == old)) && e[4] < palette_count())
				{
					return e[4];
				}
			}
		}
	}
	return GetAutoPaletteNumber(rom);
}
//Own palettes (CUSTOM_PALS, made in the palette editor, ui.c): 12 colours each in the config
//(custom_pal), bit 15 of the first one set once saved. They follow the built-in ones in the palette
//list; paletteinit (lcd.s) calls custom_paletteinit for them.
#define CFG_CUSTOMPAL_OFFSET (CFG_GAMEPAL_OFFSET + GAME_PAL_SLOTS * 5)	//configdata.custom_pal
int palette_builtin_count(void);	//ui.c
int get_custom_palette(int n, u16 *cols)	//own palette n into cols[12]; 0 if it was never saved
{
	if (using_flashcart() && !mbc30_raw && n >= 0 && n < CUSTOM_PALS)
	{
		const u8 *p = cfg_find(MEM_SRAM, save_start);
		if (p && (p[0] | p[1] << 8) >= CFG_CUSTOMPAL_OFFSET + CUSTOM_PALS * 24)
		{
			const u8 *e = p + CFG_CUSTOMPAL_OFFSET + n * 24;
			int i;
			if (e[1] & 0x80)
			{
				for (i = 0; i < 12; i++)
				{
					cols[i] = (e[2 * i] | e[2 * i + 1] << 8) & 0x7FFF;
				}
				return 1;
			}
		}
	}
	return 0;
}
void custom_paletteinit(u16 *dest, int index)	//paletteinit: SGB_PALETTE's 4 groups from an own palette
{
	static const u16 grey[4] = { 0x7FFF, 0x56B5, 0x294A, 0x0000 };	//never saved: greyscale
	u16 c[12];
	int i;
	if (!get_custom_palette(index - palette_builtin_count(), c))
	{
		for (i = 0; i < 12; i++)
		{
			c[i] = grey[i & 3];
		}
	}
	for (i = 0; i < 4; i++)	//DMG: group 0 background, 2 sprites 1 (and BGP's second set), 3 sprites 2
	{
		dest[i] = c[i];
		dest[4 + i] = c[i];
		dest[8 + i] = c[4 + i];
		dest[12 + i] = c[8 + i];
	}
}
void save_custom_palette(int n, const u16 *cols)	//palette editor: own palette n into the save
{
	configdata *cfg;
	int i;
	if (!using_flashcart() || mbc30_raw || n < 0 || n >= CUSTOM_PALS)
	{
		return;
	}
	writeconfig();		//the config at the current size
	i = findstate(0, CONFIGSAVE, (stateheader**)&cfg);
	if (i < 0 || cfg->size < sizeof(configdata))
	{
		return;
	}
	for (i = 0; i < 12; i++)
	{
		cfg->custom_pal[n][i] = cols[i] & 0x7FFF;
	}
	cfg->custom_pal[n][0] |= 0x8000;
	list_patch((u8*)cfg - sram_copy, sizeof(configdata));
}

static void note_game_palette(configdata *cfg)	//writeconfig: the running game's palette into game_pal
{
	u8 *t = cfg->game_pal;
	u32 sum, old;
	int i, found = -1;
	if (gbc_mode)
	{
		return;	//GBC games have their own colours
	}
	sum = checksum_this();
	old = checksum_this_old();
	if (sum == 0)
	{
		return;
	}
	if (!old_key_is_this())
	{
		old = sum;	//another game's (old_key_is_this): its slot stays
	}
	for (i = 0; i < GAME_PAL_SLOTS; i++)
	{
		if (get32le(t + i * 5) == sum || get32le(t + i * 5) == old)	//old: an older version's key
		{
			found = i;
			break;
		}
	}
	if ((int)palettebank == GetAutoPaletteNumber(g_memmap_tbl[0]))
	{
		if (found >= 0)	//automatic again: the entry goes
		{
			memmove(t + found * 5, t + (found + 1) * 5, (GAME_PAL_SLOTS - 1 - found) * 5);
			memset(t + (GAME_PAL_SLOTS - 1) * 5, 0, 5);
		}
		return;
	}
	memmove(t + 5, t, (found >= 0 ? found : GAME_PAL_SLOTS - 1) * 5);	//newest first, the oldest drops out
	t[0] = sum; t[1] = sum >> 8; t[2] = sum >> 16; t[3] = sum >> 24;
	t[4] = palettebank;
}

//MBC30 on its own (mbc30_raw): there is no config, so the game's clock setting (rtc_slots[0]: key,
//GBA seconds, S M H DL DH) goes into the last 16 bytes of cart RAM bank 6, with "RT" before it and
//their sum after it. Japanese Pokemon Crystal never writes bank 6 (or the last 16 bytes of any
//bank); erasing the save in the game clears them, and the setting with it. Without it the clock
//started from the GBA's at every start, and from 0 without a GBA clock.
#define MBC30_RTC (MEM_SRAM + 6 * 0x2000 + 0x1FF0)
static void mbc30_rtc_store(void)
{
	u8 r[16];
	int i, sum = 0;
	r[0] = 'R'; r[1] = 'T';
	memcpy(r + 2, rtc_slots, 13);
	for (i = 0; i < 15; i++) sum += r[i];
	r[15] = sum;
	bytecopy(MBC30_RTC, r, 16);
}
static void mbc30_rtc_load(void)
{
	u8 r[16];
	int i, sum = 0;
	for (i = 0; i < 16; i++) r[i] = MBC30_RTC[i];
	for (i = 0; i < 15; i++) sum += r[i];
	memset(rtc_slots, 0, RTC_SLOTS_SIZE);
	if (r[0] == 'R' && r[1] == 'T' && r[15] == (u8)sum)
	{
		memcpy(rtc_slots, r + 2, 13);
	}
}

static void sram_put(u8 *p, const u8 *src, int size)	//to GBA SRAM, what is not so yet
{
	vu8 *to = p;
	for (; size > 0; size--, to++, src++)
	{
		if (*to != *src)
		{
			*to = *src;
		}
	}
}

void rtc_store_config(void)	//rtc.c: the clock settings straight into GBA SRAM's config
{
	u8 *p;
	if (mbc30_raw)
	{
		mbc30_rtc_store();
		return;
	}
	if (!using_flashcart())
	{
		return;
	}
	p = cfg_rtc_bytes(MEM_SRAM, save_start);
	if (p)
	{
		sram_put(p, rtc_slots, RTC_SLOTS_SIZE);
	}
}

static void rtc_into_copy(u32 limit)	//before sram_copy goes back to GBA SRAM: the current settings
{
	u8 *p = cfg_rtc_bytes(sram_copy, limit);
	if (p)
	{
		memcpy(p, rtc_slots, RTC_SLOTS_SIZE);
	}
}

//A game's clock setting also goes with its packed cart RAM: RTC_REC bytes at the end of the entry,
//inside its size, so it is kept when the config's two slots hold other games. LZO stops at its end
//marker, so older versions read the cart RAM as before. Packed data ends 11 00 00 and up to 3 pad
//bytes, so an id of 4 non-zero bytes is never found at the end of an entry without the setting.
#define RTC_REC 16	//GBA seconds then (LE), S M H DL DH, 0 0 0, "RTC1"
const u8 *rtc_setting_of(u32 sum);	//rtc.c
void rtc_from_save(const u8 *rec);

static const u8 *rtc_rec(const stateheader *sh)	//the clock setting kept with a cart RAM entry, or 0
{
	const u8 *p = (const u8*)sh + sh->size - RTC_REC;
	if (sh->size >= sizeof(stateheader) + RTC_REC && p[12] == 'R' && p[13] == 'T' && p[14] == 'C' && p[15] == '1')
	{
		return p;
	}
	return 0;
}

//a new cart RAM entry, before updatestates: its game's setting from the slots (the newest), else
//the one the entry it replaces kept
static void rtc_rec_add(stateheader *sh, const stateheader *old)
{
	const u8 *src = rtc_setting_of(sh->checksum);
	u8 *p = (u8*)sh + sh->size;
	if (!src && sh->checksum == checksum_this() && rtc_slot_this())
	{
		src = rtc_slot_this() + 4;	//the running game's slot, under an older version's key
	}
	if (!src && old)
	{
		src = rtc_rec(old);
	}
	if (src)
	{
		memcpy(p, src, 9);
		p[9] = p[10] = p[11] = 0;
		p[12] = 'R'; p[13] = 'T'; p[14] = 'C'; p[15] = '1';
		sh->size += RTC_REC;
	}
}

//get_saved_sram: each slot's setting into its game's packed cart RAM, where that has none or an
//older one. A game that set its clock but left its cart RAM as it was is not packed again (Telefang):
//without this, its setting would be lost once two other games take the slots. Only the running game
//changes its slot, so doing it at every game start is enough.
static void rtc_recs_sync(void)
{
	int k;
	for (k = 0; k < 2; k++)
	{
		const u8 *slot = rtc_slots + k * (RTC_SLOTS_SIZE / 2);
		u32 sum = slot[0] | slot[1] << 8 | slot[2] << 16 | (u32)slot[3] << 24;
		stateheader *sh, *nsh;
		const u8 *rec;
		int i;
		if (sum == 0 || (i = findstate(sum, SRAMSAVE, &sh)) < 0)
		{
			continue;
		}
		rec = rtc_rec(sh);
		if (rec && !memcmp(rec, slot + 4, 9))
		{
			continue;
		}
		nsh = (stateheader*)(sram_copy + 0xE000 + 0x10000);	//as backup_gb_sram's compressed_save
		memcpy(nsh, sh, sh->size - (rec ? RTC_REC : 0));
		nsh->size -= rec ? RTC_REC : 0;
		rtc_rec_add(nsh, 0);
		current_save_file = nsh;
		updatestates(i, 0, SRAMSAVE);	//no room: the entry stays as it was
		current_save_file = NULL;
		cleanup_ewram();
	}
}

//ROM menu: the cursor leaves the game it ran as a preview. What the game wrote into its cart RAM
//meanwhile is not kept (Pokemon Prism writes 4 bytes at every start, different ones each time): its
//packed cart RAM stays as it was, as a game that wasn't chosen should. With 32KB GBA SRAM the auto
//save is off in the menu (rom_preview). An owner the game under the cursor isn't stays (no cart RAM).
//Its clock setting goes back to the one kept with its cart RAM, which rtc_recs_sync brought up to date
//as it started (Pokemon Crystal without a saved game sets its clock to 0 as it starts: it lost the
//setting). Without one, a setting the game made stays (as Prism's first, rtc_fresh_games).
void sram_preview_leave(void)
{
	u8 *slot = (u8*)rtc_slot_this();
	stateheader *sh;
	const u8 *rec;
	if (slot && findgame(SRAMSAVE, &sh) >= 0 && (rec = rtc_rec(sh)) != 0 && memcmp(slot + 4, rec, 9))
	{
		memcpy(slot + 4, rec, 9);
		rtc_store_config();
	}
	sram_dirty_flag = 0;
	if (sram_owner && sram_owner == checksum_this())
	{
		no_sram_owner();
	}
}

//ROM menu: the game under the cursor is chosen and keeps running. What it wrote in the menu is its
//own: with 32KB GBA SRAM it is packed now (Pokemon Prism writes only as it starts, so no later
//auto save would take it)
void sram_preview_end(void)
{
	rom_preview = 0;
	if (sram_owner && sram_owner == checksum_this() && !store_config())
	{
		owner_room();
	}
	if (sram_dirty_flag)
	{
		auto_save_sram_hook();
	}
}

static void release_live32(void)
{
	if (sram_live32)
	{
		sram_live32 = 0;
		save_start = base_save_start;
		set_sram_writer(0);
	}
}

#if USETRIM
//A game's key in the saves (its packed cart RAM and saved states, the owner of the cart RAM in GBA
//SRAM, the clock slots, palettes chosen by hand): 128 words of its first 16KB (checksum_this_old) mixed
//with its header's title, maker code and CGB flag (0x134-0x143). Games whose first 16KB are the same
//(Pokemon Gold/Silver, Red/Blue in some languages, Medarot Kabuto/Kuwagata) differ there; revisions
//with the same header keep sharing their saves. Older versions keyed saves by the 16KB part alone:
//findgame, find_rom_of_entry and rtc.c take such entries over (*_old).
static u32 header_mix(const u8 *rom)
{
	u32 h = 0;
	int i;
	for (i = 0x134; i < 0x144; i++)
	{
		h = (h << 5 | h >> 27) ^ rom[i];
	}
	return h;
}

u32 checksum_this()
{
	return checksum_this_old() ^ header_mix(romstart);
}

u32 checksum_this_old()
{
	u8 *p = romstart;
	u32 sum=0;
	int i;
//	u32 addthis;
	
	extern const u8 *rom_page(const u8 *rom_base, int i);	//cache.c
	u8* end = (u8*)rom_page(romstart, 1);	//(not INSTANT_PAGES[1]: with a Game Genie code in that bank it is a copy in RAM,
						//and the game would be another one for its states and saves while the code is on)
	
	u8 endchar = end[-1];
	for (i = 0; i < 128; i++)
	{
		if (p < end)
		{
			sum += *p | (*(p + 1) << 8) | (*(p + 2) << 16) | (*(p + 3) << 24);
		}
		else
		{
			sum += endchar | (endchar << 8) | (endchar << 16) | (endchar << 24);
		}
		p += 128;
	}
	return sum;
}

u32 checksum_mem(u8 *p)
{
	return checksum_mem_old(p) ^ header_mix(p);
}

static u32 checksum_mem_old(u8 *p)
{
	u32 sum=0;
	int i;
	for (i = 0; i < 128; i++)
	{
		sum += *p | (*(p + 1) << 8) | (*(p + 2) << 16) | (*(p + 3) << 24);
		p += 128;
	}
	return sum;
}

static u32 checksum_rom2_old(u8 *romBase);
u32 checksum_romnum(int romNumber)
{
	return checksum_romnum_old(romNumber) ^ header_mix(findrom(romNumber));
}

u32 checksum_romnum_old(int romNumber)
{
	return checksum_rom2_old(findrom2(romNumber));
}

//checksum_romnum_old of the ROM at romBase (findrom2)
static u32 checksum_rom2_old(u8 *romBase)
{
	u32 *rom32 = (u32*)romBase;
	if (*rom32 == TRIM)
	{
		if (rom32[3] <= rom32[2]) return 0;	//bogus TRIM range: no wild deref
		if (rom32[3] > 0x02000000) return 0;	//past the 32MB cart window: would wrap
		u8 *page0_start = romBase + rom32[2];
		u8 *page0_end = romBase + rom32[3];
		u8 *p = page0_start;

		u32 sum=0;
		int i;
		
		u8 endchar=page0_end[-1];
		for (i = 0; i < 128; i++)
		{
			if (p < page0_end)
			{
				sum += *p | (*(p + 1) << 8) | (*(p + 2) << 16) | (*(p + 3) << 24);
			}
			else
			{
				sum += endchar | (endchar << 8) | (endchar << 16) | (endchar << 24);
			}
			p+=128;
		}
		return sum;
	}
	else
	{
		return checksum_mem_old(romBase);
	}
}

#else
//quick & dirty rom checksum
u32 checksum(u8 *p) {
	u32 sum=0;
	int i;
	for(i=0;i<128;i++) {
		sum+=*p|(*(p+1)<<8)|(*(p+2)<<16)|(*(p+3)<<24);
		p+=128;
	}
	return sum;
}
#endif

static int error_text_run(u32 lines)
{
	const char *const *text = (const char *const*)lines;
	int i = text[1] || text[2] ? 240 : 90;		//a state: four seconds, or until a key
	u32 key = 0, old = ~REG_P1;
	cls_secondary();
	
	drawtext_secondary(9,text[0],0);
	if (text[1])
	{
		drawtext_secondary(10,text[1],0);
	}
	drawtext_secondary(text[1] ? 11 : 10,LANG->deletesaves,0);
	
	scrolll(0);
	
	for (; i && !key; --i)
	{
		waitframe();
		if (text[1] || text[2])
		{
			key = ~REG_P1 & ~old & 0x3FF;
			old = ~REG_P1;		//(those that were down already do not count: R+Select)
		}
	}
	scrollr(0);
	while (~REG_P1 & key)			//(it is not for the game)
	{
		waitframe();
	}
	return 0;
}

static void error_text(const char *text, const char *more, const char *state)	//more: another line, or 0. state: not 0, it is about one
{
	const char *lines[3] = { text, more, state };
	menu_stack(error_text_run, (u32)lines);
}

//MBC30 on its own: the game's cart RAM is all of GBA SRAM, there is no room for a list. The Save, Load and saves menus say so
static void no_states(void)
{
	int i;
	cls_secondary();
	drawtext_secondary(9,LANG->nostates[0],0);
	drawtext_secondary(10,LANG->nostates[1],0);
	scrolll(0);
	for (i = 150; i; --i)
	{
		waitframe();
	}
	scrollr(0);
}

void writeerror() {
	error_text(LANG->writeerr, 0, 0);
}

//A state was not stored: there is no room for it, or it is kept for the cart RAM of the games (state_room)
static void state_error(void)
{
	error_text(LANG->nostate[0], current_save_file && totalstatesize + current_save_file->size + 12 <= save_start ? LANG->nostate[1] : 0, LANG->nostate[0]);
}


/*
void memset8(u8 *p, int value, int size)
{
	while (size > 0)
	{
		*p++ = (u8)value;
		size--;
	}
}
*/

//The list is changed in place, and what changes may be the only copy of a save. Switched off meanwhile, within some
//milliseconds, the old one and the new one were gone, and the entries behind them: Pokemon Gold tidies up its cart RAM
//two seconds after it has said that the game is saved, and that was packed again. So the new bytes go first where
//nothing is: to the end of the room for the list, or of GBA SRAM if no game's cart RAM is live there. A note says what
//is to be done with them, and counts from its first byte on, which is written last. Then the list is changed. What is
//behind the entry moves in blocks that are not longer than the way it goes, so that each one is still there until it is
//noted that it has moved. Then the new bytes come to their place. Switched off anywhere here, list_resume finishes it
//when the saves are read, as often as it takes. If that does not give what the note is for (its sum), another version of
//Satoru has written to the list since, and the note does not count.
//
//If there is no room for the new entry (a Pokemon save with full boxes has 16KB and more), only what is different between
//the old one and the new one goes there: a count, so many times (bytes that are new, where to go on in the old one, for
//how many bytes), and the new bytes. Then the entry is changed piece by piece, from its start on, and each old piece goes
//to a ring behind that before the new one comes to its place, for as long as a later piece may have something from it.
//Or the new entry comes whole behind the list, but for its first 8 bytes, where the terminator is, and in one step they
//come and the old entry goes (LIST_BEHIND): that wants room for the new one, not for both (list_replace).
#define LIST_NOTE 32
typedef struct
{
	u8 magic[4];
	u16 at, out, in, end;	//at at so many bytes out, so many in; where the old list ended (its terminator)
	u16 from;		//where the new bytes are until then; 0: they are zeros
	u16 head;		//they are the last ones of the entry here, whose size changes with them; or 0. in 0: the new entry's
				//first 8 bytes, which are at from, come here
	u8 done[8];		//so much of what is behind them has moved: low, high, both ^ $5A, 0, and that again
	u32 sum;		//list_new_sum
	u32 check;		//at to head, and sum
} listnote;			//LIST_DIFF: from has the difference, and head is where the ring is, of out bytes; done: steps, two for each piece
static const u8 list_magic[] = {'N', 'E', 'W'};
#define LIST_NEW 0xA5	//magic[3]
#define LIST_DIFF 0xA6
#define LIST_BEHIND(n) ((n)->head && !(n)->in)
#define LIST_FAR 0xF800	//so far may it go meanwhile: behind that sram_copy has LIST_STACK
#define PIECE 256
//The note is made and read here, with the stack below it: behind sram_copy's list and store_config's new config, in
//front of a new state. (Not on the stack in IWRAM: there is no room for an interrupt on top of that)
#define LIST_COPY ((listnote*)(sram_copy + 0x10000 - LIST_NOTE))
#define LIST_STACK ((u8*)LIST_COPY)
//And the menus that can come in the middle of a game (deletemenu, not_saved), below what list_update needs with an
//interrupt on top: from the quick load they were too deep for the one in IWRAM, and ran into CHR_DECODE
#define MENU_STACK (LIST_STACK - 0x600)
//f(arg) with its stack there, unless it is in EWRAM already. Not while the LZO workspace is in use, which is there too
__attribute__((noinline)) int menu_stack(int (*f)(u32), u32 arg)
{
	return sram_copy == NULL || (u32)__builtin_frame_address(0) < 0x3000000 ? f(arg) : on_stack(f, MENU_STACK, arg);
}
#define LIST_WORK (sram_copy + 0x10000)	//(the LZO workspace, 0xE000 bytes of it)
#define DIFF_COPY ((u16*)(sram_copy + 0x14000))

static u32 list_sum(const u8 *p, u32 size)	//(p and size: multiples of 4)
{
	u32 at = size & ~31, sum = at ? list_sum32(p, at) : 1;
	for (; at < size; at += 4)
	{
		sum = (sum << 7 | sum >> 25) + *(const u32*)(p + at);
	}
	return sum;
}

static u32 list_check(const listnote *n)
{
	return list_sum((const u8*)&n->at, 12) ^ n->sum ^ 0x4C495354;
}

static void list_put(u8 *p, u32 value)	//a byte to GBA SRAM, now
{
	*(vu8*)p = value;
}

//So much is done. It is noted twice, and the one that is right already stays as it is (list_finish may have come here with
//only one of them): then there always is one
static void list_done(u8 *note, u32 done)
{
	u8 slot[4];
	slot[0] = done;
	slot[1] = done >> 8;
	slot[2] = done ^ done >> 8 ^ 0x5A;
	sram_put(note + 16, slot, 3);
	sram_put(note + 20, slot, 3);
}

//The sum of what the note changes in the list, in sram_copy: the new bytes, and what moves. If the note is behind
//save_start, where another version may leave it there though it writes to the list: of all of the list
static u32 list_new_sum(const listnote *n, u32 note)
{
	u32 at = note < save_start ? n->at & ~3 : 0, end = (n->at + n->in + 3) & ~3;
	if (note >= save_start || (n->magic[3] == LIST_NEW && n->in != n->out))
	{
		end = n->end + 8 + (n->magic[3] == LIST_NEW ? n->in - n->out : 0);
	}
	return list_sum(sram_copy + at, end - at);
}

static int list_there(void)	//a list in GBA SRAM? (else there is nothing to lose)
{
	vu8 *sram = MEM_SRAM;
	return ((sram[0] | sram[1] << 8 | sram[2] << 16 | (u32)sram[3] << 24) | 1) == STATEID2;
}

//sram_copy has the old list, and of what moves, done bytes are where they go already: all of it. The new bytes are next
static void list_move(const listnote *n, u32 done)
{
	u8 *src = sram_copy + n->at + n->out, *dst = sram_copy + n->at + n->in;
	int size = n->end + 8 - n->at - n->out - done, way = dst - src, k;
	if (size > 0 && way < 0)
	{
		memcpy32(dst + done, src + done, size);		//(what moves is whole words)
	}
	for (; size > 0 && way > 0; size -= k)
	{
		k = size < way ? size : way;
		memcpy32(dst + size - k, src + size - k, k);
	}
	if (n->head && n->in)
	{
		*(u16*)(sram_copy + n->head) = n->at + n->in - n->head;
	}
}

//the list in sram_copy over the old one in GBA SRAM, as the note says; so much of what moves is done
static __attribute__((noinline)) void list_write(const listnote *n, u8 *note, u32 done)
{
	u32 src = n->at + n->out, dst = n->at + n->in, size = n->end + 8 - src, way = dst < src ? src - dst : dst - src, k, p;
	if (LIST_BEHIND(n) && !done)
	{
		bytecopy(MEM_SRAM + n->head, sram_copy + n->head - n->out, 8);
	}
	while (way)
	{
		list_done(note, done);
		if (done >= size)
		{
			break;
		}
		k = way < 256 ? way : 256;
		k = size - done < k ? size - done : k;
		p = dst < src ? dst + done : dst + size - done - k;	//down: from the start on, up: from the end on
		bytecopy(MEM_SRAM + p, sram_copy + p, k);
		done += k;
	}
	if (n->in)
	{
		bytecopy(MEM_SRAM + n->at, sram_copy + n->at, n->in);
	}
	if (n->head && n->in)
	{
		bytecopy(MEM_SRAM + n->head, sram_copy + n->head, 2);
	}
	memset8(note, 0, LIST_NOTE);	//done, with its first byte
	if (n->from)
	{
		memset8(MEM_SRAM + n->from, 0, n->in ? n->in : 8);
	}
	if (dst < src)
	{
		memset8(MEM_SRAM + dst + size, 0, way);
	}
}

static int diff_stays(u32 p)	//DIFF_COPY: does the piece at p stay as it is?
{
	const u16 *in = DIFF_COPY;
	u32 n = *in++, at = 0;
	for (; n && at <= p; n--, in += 3)
	{
		at += in[0];
		if (at <= p && at == in[1] && at + in[2] >= p + PIECE)
		{
			return 1;
		}
		at += in[2];
	}
	return 0;
}

//LIST_DIFF: the entry in sram_copy over the old one in GBA SRAM, so many steps are done
static __attribute__((noinline)) void list_pieces(const listnote *n, u8 *note, u32 done)
{
	u32 p, k;
	for (; (p = done / 2 * PIECE) < n->in; done++)
	{
		if (!(done & 1) && diff_stays(p))
		{
			done++;
			continue;
		}
		list_done(note, done);
		k = n->in - p < PIECE ? n->in - p : PIECE;
		if (done & 1)
		{
			bytecopy(MEM_SRAM + n->at + p, sram_copy + n->at + p, k);
		}
		else
		{
			bytecopy(MEM_SRAM + n->head + p % n->out, MEM_SRAM + n->at + p, k);
		}
	}
	memset8(note, 0, LIST_NOTE);	//done, with its first byte
	memset8(MEM_SRAM + n->from, 0, n->head + n->out - n->from);
}

//LIST_COPY says what to do, sram_copy has the new list, GBA SRAM the old one, with room for the note at at
static int list_change(u32 at)
{
	listnote *n = LIST_COPY;
	u8 *note = MEM_SRAM + at;
	u32 k;
	for (k = 0; k < 4; k++)
	{
		n->magic[k] = k < 3 ? list_magic[k] : n->magic[k];
		n->done[k] = n->done[k + 4] = k == 2 ? 0x5A : 0;
	}
	n->sum = list_new_sum(n, at);
	n->check = list_check(n);
	if (n->magic[3] == LIST_DIFF)
	{
		bytecopy(MEM_SRAM + n->from, (u8*)DIFF_COPY, n->head - n->from);
	}
	else if (n->in && n->from)
	{
		bytecopy(MEM_SRAM + n->from, sram_copy + n->at, n->in);
	}
	bytecopy(note + 1, (u8*)n + 1, LIST_NOTE - 1);
	list_put(note, n->magic[0]);
	(n->magic[3] == LIST_DIFF ? list_pieces : list_write)(n, note, 0);
	return 1;
}

static u32 diff_same(const u8 *a, const u8 *b, u32 max)	//so many bytes are the same
{
	u32 k = 0;
	for (; ((u32)(a + k) & 3) && k < max; k++)
	{
		if (a[k] != b[k])
		{
			return k;
		}
	}
	if (k + 8 <= max)	//(a whole piece of 10KB and more is not where it was before, by some bytes)
	{
		const u32 *x = (const u32*)(a + k), *y = (const u32*)(b + k - ((u32)(b + k) & 3));
		u32 shift = ((u32)(b + k) & 3) * 8, next, word = *y++ >> shift;
		for (; k + 8 <= max; k += 4)
		{
			next = shift ? *y << (32 - shift) : 0;
			if (*x++ != (word | next))
			{
				break;
			}
			word = *y++ >> shift;
		}
	}
	for (; k < max && a[k] == b[k]; k++);
	return k;
}

#define DIFF_KEY(word) ((u32)((word) * 0x9E3779B1) >> 19)
#define DIFF_BEHIND 0xF00	//a piece can have something from that far before it, at most
//The difference between two entries of size bytes into DIFF_COPY: its size, or 0 if it is too big. *behind: see there
static __attribute__((noinline)) u32 diff_make(const u8 *old, const u8 *new, u32 size, u32 *behind)
{
	u16 *table = (u16*)LIST_WORK, *out = DIFF_COPY;
	u32 at = 0, start = 0, from, len, k, n = 0, shift = 0;
	u8 *to;
	memset32(table, -1, 0x2000 * 2);
	for (k = 0; k + 4 <= size; k += 8)	//where the old one has which word (every second one)
	{
		table[DIFF_KEY(*(const u32*)(old + k))] = k;
	}
	*behind = 0;
	while (at + 4 <= size && n < 1000)
	{
		from = at + shift;	//as before, or what is there from an indexed word on
		len = from < size ? diff_same(old + from, new + at, size - (from > at ? from : at)) : 0;
		if (len < 8)
		{
			k = new[at] | new[at + 1] << 8 | new[at + 2] << 16 | (u32)new[at + 3] << 24;
			from = table[DIFF_KEY(k)];
			len = from < size && from + DIFF_BEHIND >= at ? diff_same(old + from, new + at, size - (from > at ? from : at)) : 0;
			if (len < 12)
			{
				at++;
				continue;
			}
		}
		out[1 + n * 3] = at - start;
		out[2 + n * 3] = from;
		out[3 + n * 3] = len;
		n++;
		if (from < at && at - from > *behind)
		{
			*behind = at - from;
		}
		shift = from - at;
		at += len;
		start = at;
	}
	out[1 + n * 3] = size - start;
	out[2 + n * 3] = out[3 + n * 3] = 0;
	*out = ++n;
	to = (u8*)(out + 1 + n * 3);
	for (k = 0, at = 0; k < n; k++)
	{
		len = out[1 + k * 3];
		if (to + len > (u8*)out + 0x9000)
		{
			return 0;
		}
		if (len)
		{
			memcpy(to, new + at, len);
		}
		to += len;
		at += len + out[3 + k * 3];
	}
	return to - (u8*)out;
}

//The new entry of size bytes from the old one and the difference (in DIFF_COPY, of max bytes), but its first start bytes
static __attribute__((noinline)) int diff_build(u8 *to, const u8 *old, u32 size, u32 start, u32 max)
{
	const u16 *in = DIFF_COPY;
	const u8 *from = (const u8*)(in + 1 + *in * 3), *end = (const u8*)in + max;
	u32 n = *in * 2, at = 0, len, k;
	for (in++; n; n--, in += n & 1 ? 0 : 3)
	{
		int is_new = !(n & 1);
		const u8 *src = is_new ? from : old + in[1];
		len = is_new ? in[0] : in[2];
		if (at + len > size || (is_new ? src + len > end : in[1] + len > size))
		{
			return 0;	//(something else is there by now)
		}
		for (k = at < start ? start - at : 0; k < len; k++)
		{
			to[at + k] = src[k];
		}
		at += len;
		from += is_new ? len : 0;
	}
	return at == size;
}

static int list_finish(u32 at)	//a note in GBA SRAM at at? What it says is finished. (on_stack)
{
	listnote *n = LIST_COPY;
	u8 *note = MEM_SRAM + at;
	const u8 *d = n->done;
	u32 done;
	bytecopy((u8*)n, note, LIST_NOTE);
	if (memcmp(n->magic, list_magic, 3) || n->check != list_check(n))
	{
		return 0;
	}
	for (; d < n->done + 8; d += 4)
	{
		done = d[0] | d[1] << 8;
		if ((d[0] ^ d[1] ^ 0x5A) != d[2] || done > (u32)(n->end + 8 - n->at - (n->magic[3] == LIST_DIFF ? 0 : n->out)))
		{
			continue;	//switched off while it was written: the other one
		}
		bytecopy(sram_copy, MEM_SRAM, save_start);
		if (n->magic[3] == LIST_DIFF)
		{
			//the old entry, as far as it is still needed: some of its pieces are in the ring
			u8 *old = LIST_WORK + 0xD000;
			u32 p = done / 2 * PIECE, k = p + PIECE > n->out ? p + PIECE - n->out : 0;
			memcpy(old, sram_copy + n->at, n->in);
			bytecopy((u8*)DIFF_COPY, MEM_SRAM + n->from, n->head - n->from);
			for (; k < p + (done & 1) * PIECE && k < n->in; k += PIECE)
			{
				if (!diff_stays(k))
				{
					bytecopy(old + k, MEM_SRAM + n->head + k % n->out, n->in - k < PIECE ? n->in - k : PIECE);
				}
			}
			if (diff_build(sram_copy + n->at, old, n->in, p, n->head - n->from)
				&& list_new_sum(n, at) == n->sum)
			{
				list_pieces(n, note, done);
				break;
			}
			continue;
		}
		if (LIST_BEHIND(n))
		{
			if (n->end + 8 > save_start)
			{
				bytecopy(sram_copy + save_start, MEM_SRAM + save_start, n->end + 8 - save_start);
			}
			if (!done)
			{
				bytecopy(sram_copy + n->head, MEM_SRAM + n->from, 8);
			}
		}
		list_move(n, done);
		if (n->in && n->from)
		{
			bytecopy(sram_copy + n->at, MEM_SRAM + n->from, n->in);
		}
		else if (n->in)
		{
			memset(sram_copy + n->at, 0, n->in);
		}
		if (list_new_sum(n, at) == n->sum)
		{
			list_write(n, note, done);
			break;
		}
	}
	if (d == n->done + 8)
	{
		list_put(note, 0);	//an old one
	}
	bytecopy(sram_copy, MEM_SRAM, save_start);
	return 1;
}

static void list_resume(void)	//getsram: was it switched off while the list was changed?
{
	u32 top = save_start + 0x2000;
	if (!using_flashcart() || !list_there())
	{
		return;
	}
	for (;;)
	{
		if (*(vu8*)(MEM_SRAM + top - LIST_NOTE) == list_magic[0])
		{
			if (on_stack(list_finish, LIST_STACK, top - LIST_NOTE))
			{
				cleanup_ewram();
			}
		}
		if (top > save_start)
		{
			top = save_start;
		}
		else if (top > LIVE32_START)
		{
			top = LIVE32_START;
		}
		else
		{
			break;
		}
	}
}

//Where the room behind the list ends: at a game's live cart RAM, as Satoru has it, and as the config in GBA SRAM has it,
//which counts when it is switched off. *list: where the part for the list ends
static int list_top(int *list)
{
	const u8 *cfg = cfg_find(MEM_SRAM, save_start);
	*list = save_start;
	if (cfg && (cfg[8] | cfg[9] | cfg[10] | cfg[11]))	//configdata.sram_checksum, live_sram
	{
		if (cfg[7] && *list > LIVE32_START)
		{
			*list = LIVE32_START;
		}
		return *list;
	}
	return !sram_owner && save_start == base_save_start ? *list + 0x2000 : *list;	//no game's cart RAM is live there
}

//LIST_COPY says what to do: where is room for the note, and for keep new bytes until then (from)? 0: nowhere. The note is
//below save_start if it can be: any other version clears that part with each entry it writes
static __attribute__((noinline)) u32 list_room(int keep)
{
	listnote *n = LIST_COPY;
	int list, top = list_top(&list), used = n->end - n->out + n->in, note, from;
	used = (used > n->end ? used : n->end) + 8;
	note = list - LIST_NOTE;
	from = top - keep;
	if (note < used || from < list)
	{
		if (note < used || note - keep < used)
		{
			note = top - LIST_NOTE;
		}
		from = note - keep;
	}
	n->from = keep ? from : 0;
	n->magic[3] = LIST_NEW;
	return from < used ? 0 : note;
}

static int list_update_bytes(u32 arg)
{
	u32 at = arg & 0xFFFF, size = arg >> 16, done = 0;
	listnote *n = LIST_COPY;
	const stateheader *sh = (const stateheader*)(sram_copy + 4);
	vu8 *sram = MEM_SRAM;
	for (; size && sram[at] == sram_copy[at]; at++, size--);
	for (; size && sram[at + size - 1] == sram_copy[at + size - 1]; size--);
	if (size && list_there())
	{
		u8 *p = cfg_rtc_bytes(MEM_SRAM, save_start), *q = cfg_rtc_bytes(sram_copy, save_start);
		if (p && q && (sram_copy + at >= q + RTC_SLOTS_SIZE || sram_copy + at + size <= q))
		{
			bytecopy(q, p, RTC_SLOTS_SIZE);	//(its clock settings are newer in GBA SRAM: rtc_store_config)
		}
		for (; sh->size; sh = (const stateheader*)((const u8*)sh + sh->size));
		n->at = at;
		n->out = n->in = size;
		n->end = (const u8*)sh - sram_copy;
		n->head = 0;
		done = list_room(size);
		done = done && list_change(done);
	}
	if (!done)
	{
		sram_put(MEM_SRAM + at, sram_copy + at, size);
	}
	return 1;
}

//sram_copy has the list as it is in GBA SRAM but for size bytes at at, which are new
static void list_patch(u32 at, u32 size)
{
	on_stack(list_update_bytes, LIST_STACK, at | size << 16);
}

static void list_pad(stateheader *sh, int size)	//zeros at the end of a cart RAM entry, in front of its clock setting, or less
{
	int rec = rtc_rec(sh) ? RTC_REC : 0, more = size - sh->size;
	u8 *end = (u8*)sh + sh->size - rec;
	if (rec)
	{
		memmove(end + more, end, rec);
	}
	if (more > 0)
	{
		memset(end, 0, more);
	}
	sh->size = size;
}

//The cart RAM entry at at gets size bytes. It is good until it is written, and what is behind it is always whole. 0: no
//room for that
static int list_grow(int at, int size, int end)
{
	listnote *n = LIST_COPY;
	stateheader *sh = (stateheader*)(sram_copy + at);
	u8 *last = sram_copy + 0x10000;	//(the LZO workspace)
	int rec = rtc_rec(sh) ? RTC_REC : 0, old = sh->size, keep;
	for (;;)
	{
		keep = size - old + rec;
		memset(last, 0, size - old);
		memcpy(last + size - old, sram_copy + at + old - rec, rec);
		n->at = at + old - rec;
		n->out = rec;
		n->in = keep;
		n->end = end;
		n->head = at;
		keep = list_room(rec ? keep : 0);
		if (keep || !rec)
		{
			break;
		}
		rec = 0;	//its clock setting stays where it was: it is in the config, too
	}
	if (!keep)
	{
		return 0;
	}
	list_move(n, 0);
	memcpy(sram_copy + n->at, last, n->in);
	rtc_into_copy(end + size - old + 8);
	return list_change(keep);
}

static int update_cart_ram(int index);
//No room: how much would have to be deleted, for the delete menu (its needed_size). 0: it would not do. Kept in LIST_COPY
#define LIST_MISSING(n) ((n)->magic[0] == 'M' ? (int)(n)->sum : 0)

//The new entry (current_save_file, size bytes) over the one at at, which has old bytes: so much room wants what is
//different (DIFF_COPY), with the ring behind that. 0: too much
static __attribute__((noinline)) u32 list_diff(int at, int old, int size, u32 *ring)
{
	int rec = rtc_rec((stateheader*)(sram_copy + at)) ? RTC_REC : 0, end = at + old - rec;
	u32 clock[RTC_REC / 4], behind, len;
	if (size > old)		//as it will be when it has got bigger (list_grow)
	{
		if (at + size > LIST_FAR)
		{
			return 0;
		}
		memcpy(clock, sram_copy + end, rec);
		memset(sram_copy + end, 0, size - old);
		memcpy(sram_copy + end + size - old, clock, rec);
	}
	len = diff_make(sram_copy + at, (u8*)current_save_file, size, &behind);
	if (size > old)
	{
		bytecopy(sram_copy + end, MEM_SRAM + end, size - old + rec);
	}
	*ring = (behind + 2 * PIECE - 1) / PIECE * PIECE;	//(its last piece may be half written)
	len = (len + 3) & ~3;
	return len && len + *ring < 0x8000 ? len + *ring : 0;
}

//The new entry comes whole behind the list, and then the old one goes. The room for that is there (list_replace)
static int list_behind(int at, int old, int end)
{
	static const u32 none[2] = { 0, 0xFFFFFFFF };
	listnote *n = LIST_COPY;
	stateheader *new = current_save_file;
	int size = new->size, list, top = list_top(&list), note;
	n->at = at;
	n->out = old;
	n->in = 0;
	n->end = end + size;
	n->head = end;
	n->from = end + size + 8;
	n->magic[3] = LIST_NEW;
	note = (list < (int)n->from + 8 + LIST_NOTE ? top : list) - LIST_NOTE;
	bytecopy(MEM_SRAM + end + 8, (u8*)new + 8, size - 8);
	bytecopy(MEM_SRAM + end + size, (u8*)none, 8);
	bytecopy(MEM_SRAM + n->from, (u8*)new, 8);
	if (end > at + old)
	{
		memcpy32(sram_copy + at, sram_copy + at + old, end - at - old);
	}
	memcpy32(sram_copy + end - old, new, size);
	memcpy32(sram_copy + end - old + size, none, 8);
	totalstatesize = end - old + size;
	return list_change(note);
}

//The new entry (current_save_file) for the one at at of old bytes, without room for it beside that. Only what is different
//goes to the free room, or the new entry behind the list. It is not begun if the room does not do for all of it: the old
//save stays as it is, and LIST_MISSING says how much has to be deleted, after which one of the two is possible. free: bytes
//behind the list. 1: done, 0: not done, -1: a state, first the old one has to go, -2: deleting would not do
static int list_replace(int at, int old, int end, int free)
{
	listnote *n = LIST_COPY;
	stateheader *new = current_save_file, *sh;
	int size = new->size, big = size > old ? size : old, grow = big - old, list, over = list_top(&list) - list;
	int missing = grow > free ? grow - free : 0, by_diff = 0x10000, others = end - 4 - old;
	u32 ring = 0, want, last[2];
	if (new->type == SRAMSAVE)
	{
		list_pad(new, big);
		memcpy(last, sram_copy + end, 8);
		want = list_diff(at, old, big, &ring);
		memcpy(sram_copy + end, last, 8);	//(the list's end is as list_update has it, whatever is in GBA SRAM there)
		if (want)
		{
			by_diff = want > (u32)grow + RTC_REC ? want : grow + RTC_REC;	//(list_grow takes the clock setting along)
			by_diff += LIST_NOTE + 16 - (free + missing - grow + over);
			by_diff = missing + (by_diff > 0 ? by_diff : 0);
		}
		if (by_diff == 0)
		{
			if (grow)
			{
				if (!list_grow(at, big, end))
				{
					return 0;
				}
				if (grow + RTC_REC > 0x4000)
				{
					list_diff(at, big, big, &ring);		//(list_grow had something there)
				}
			}
			totalstatesize = end + grow;
			n->at = at;
			n->out = n->in = big;
			n->end = end + grow;
			n->head = 0;
			at = list_room(want);
			n->magic[3] = LIST_DIFF;
			n->out = ring;
			n->head = n->from + want - ring;
			memcpy32(sram_copy + n->at, new, big);
			return list_change(at);
		}
		list_pad(new, size);
	}
	over = size + 8 + 8 + 8 + LIST_NOTE - (free + 8 + (over < LIST_FAR - list ? over : LIST_FAR - list));
	missing = over > missing ? over : missing;
	if (missing <= 0)
	{
		return list_behind(at, old, end);
	}
	if (new->type == STATESAVE)
	{
		return -1;
	}
	if (FindStateByIndex(0, CONFIGSAVE, &sh))
	{
		others -= sh->size;
	}
	missing = by_diff < missing ? by_diff : missing;
	if (missing > others)
	{
		return -2;
	}
	n->magic[0] = 'M';
	n->sum = missing + 16 + free;	//(as drawstates counts it)
	return 0;
}

//May a new state of size bytes come, with room bytes free? An entry is replaced safely if the new one fits in beside it
//(list_room): with 8KB of GBA SRAM behind the list, if they are not a game's live cart RAM. So a state is refused if there
//is another one for which this is so now, and was not any more. Cart RAM does not need that (list_replace, or it is
//live), but it is worth more than a state, and has to have room to grow. Returns how much room a new state can have
static int state_room(int size, int room)
{
	const stateheader *first = (const stateheader*)(sram_copy + 4), *sh = first, *o;
	int states = 0, keep = 0, need, grow;
	for (;;)
	{
		grow = 0;
		need = sh->size;
		if (!need)
		{
			//the new one, if it is not the only one
			need = !states ? 0 : g_sramsize == 1 || g_sramsize == 2 || g_sramsize == 5 || sram_live32 ? size : size - 0x2000;
			need += need > 0 ? need / 16 + LIST_NOTE : 0;
			keep = need > keep ? need : keep;
			return room - keep;
		}
		if (sh->type == SRAMSAVE)
		{
			need = grow = need / 16 + 4 * LIST_NOTE;	//(as much as list_update gives it)
		}
		else if (sh->type == STATESAVE)
		{
			states++;
			for (o = first; o->size && !(o->type == SRAMSAVE && o->checksum == sh->checksum
				&& o->uncompressed_size <= 0x2000); o = (const stateheader*)((const u8*)o + o->size));
			need += need / 16 + LIST_NOTE - (o->size ? 0 : 0x2000);
		}
		else
		{
			need = 0;
		}
		need = need < grow || need > room ? grow : need;
		keep = need > keep ? need : keep;
		sh = (const stateheader*)((const u8*)sh + sh->size);
	}
}

//Loading a state puts the cart RAM in it into the game's packed save first (state_sram): so much more room than now that wants
//in the list. A state for which it is not there could not be loaded: Data-Navi Pro Yakyuu had 23KB of state beside the 192
//bytes of its first save, and wanted 9KB by then
static __attribute__((noinline)) int state_cart_grows(const stateheader *state)
{
	const u32 *w = (const u32*)(state + 1);
	u32 at = sizeof(stateheader) + 8 + w[1];	//(state_parts: behind the first part)
	stateheader *old;
	int size;
	if (!(g_cartflags & MBC_SAV) || at + 8 > state->size)
	{
		return 0;
	}
	size = sizeof(stateheader) + ((const u32*)((const u8*)state + at))[1] + RTC_REC;
	return findstate(state->checksum, SRAMSAVE, &old) >= 0 ? size - old->size : size;
}

#define LIST_AGAIN 0x10001	//index: new, but it was there: erased for this
#define LIST_ARG(index, erase, type) ((index) | !!(erase) << 17 | (u32)(type) << 18)
//updatestates (on_stack: all this would be too deep for the one in IWRAM). -1: a state, without room beside the old one
static int list_update(u32 arg)
{
	int index = arg & 0x1FFFF, erase = arg >> 17 & 1, type = (int)arg >> 18;
	listnote *n = LIST_COPY;
	stateheader *newdata = current_save_file;
	stateheader *foundState;
	//without a config its room is kept free: a game's live cart RAM is only its own with one (store_config)
	int reserve = type != CONFIGSAVE && !FindStateByIndex(0, CONFIGSAVE, &foundState) ? sizeof(configdata) : 0;
	int oldSize = FindStateByIndex(index, type, &foundState) ? foundState->size : 0;
	int newSize = erase ? 0 : newdata->size;
	int end = totalstatesize + 4;
	int at = oldSize ? (u8*)foundState - sram_copy : end;
	int room = (int)save_start - 8 - (end + newSize - oldSize);	//left free
	int there = list_there(), more = 0, note = 0, live;
	const u8 *cfg;
	
	n->magic[0] = 0;	//(LIST_MISSING)
	//Its cart RAM is live: that is the save until this is written, and then it is packed anew
	live = type == SRAMSAVE && newSize && (cfg = cfg_find(MEM_SRAM, save_start)) && get32le(cfg + 8) == newdata->checksum;
	//out of memory?
	if (room < (newSize > oldSize ? reserve : 0) || (type == STATESAVE && newSize && (room - reserve < state_cart_grows(newdata)
		|| (!oldSize && index != LIST_AGAIN && state_room(newSize, room + newSize - reserve) < newSize))))
	{
		if (type == SRAMSAVE && oldSize && there && !live)
		{
			list_replace(at, oldSize, end, (int)save_start - 8 - end - reserve);	//(how much is missing)
		}
		return 0;
	}
	if (there)	//the entries that stay are in GBA SRAM as in sram_copy, but for the clock settings, and a damaged list's end
	{
		rtc_store_config();
		sram_put(MEM_SRAM + end, sram_copy + end, 8);
	}
	else
	{
		((u32*)(sram_copy + end))[0] = 0;
		((u32*)(sram_copy + end))[1] = 0xFFFFFFFF;
	}
	rtc_into_copy(end + 8);
	
	if (type == SRAMSAVE && oldSize && newSize)
	{
		//Its place stays as big as it is if the new entry is a little smaller, and gets a little bigger than it has to:
		//most of the time nothing has to move
		more = oldSize - newSize;
		if (more < 0)
		{
			more = 128 + (newSize / 16 & ~3);
			more = more < room - reserve - LIST_NOTE ? more : room - reserve - LIST_NOTE;
			more = more > 0 ? more : 0;
		}
		else if (more > 256)
		{
			more = 0;
		}
	}
	if (oldSize && newSize + more == oldSize)
	{
		list_pad(newdata, oldSize);
		if (there && !memcmp(foundState, newdata, oldSize))
		{
			totalstatesize = end;
			return 1;	//nothing new
		}
	}
	n->at = at;
	n->out = oldSize;
	n->in = newSize + more;
	n->end = end;
	n->head = 0;
	if (there && newSize && !oldSize)
	{
		//new: it goes behind the end, and then the end behind it
		totalstatesize = end + newSize;
		memcpy32(sram_copy + end + 8, (u8*)newdata + 8, newSize - 8);
		((u32*)(sram_copy + totalstatesize))[0] = 0;
		((u32*)(sram_copy + totalstatesize))[1] = 0xFFFFFFFF;
		bytecopy(MEM_SRAM + end + 8, sram_copy + end + 8, newSize);
		memcpy32(sram_copy + end, newdata, 8);
		n->out = n->in = 8;
		n->end = totalstatesize;
		note = list_room(8);
		if (!note || !list_change(note))
		{
			sram_put(MEM_SRAM + end + 2, sram_copy + end + 2, 6);
			sram_put(MEM_SRAM + end, sram_copy + end, 2);	//(its size last)
		}
		return 1;
	}
	if (there)
	{
		note = list_room(n->in);
		if (!note && more && newSize > oldSize)
		{
			more = 0;
			n->in = newSize;
			note = list_room(newSize);
		}
	}
	if (!note && there && newSize)	//no room for the new entry beside the old one
	{
		if (type == CONFIGSAVE)
		{
			return 0;
		}
		newSize = newdata->size;
		if (!live)
		{
			note = list_replace(at, oldSize, end, (int)save_start - 8 - end - (newSize > oldSize ? reserve : 0));
			if (note != -2)
			{
				return note;
			}
			note = 0;
		}
		//Live, or not even deleting everything else would do: it is written in one go. (Its header stays)
		more = newSize < oldSize ? oldSize - newSize : 0;
		if (newSize <= oldSize || list_grow(at, newSize, end))
		{
			newSize += more;
			list_pad(newdata, newSize);
			totalstatesize = end + newSize - oldSize;
			memcpy32(sram_copy + at, newdata, newSize);
			sram_put(MEM_SRAM + at, sram_copy + at, sizeof(stateheader));
			bytecopy(MEM_SRAM + at + sizeof(stateheader), sram_copy + at + sizeof(stateheader), newSize - sizeof(stateheader));
			return 1;
		}
		n->at = at;
		n->out = oldSize;
		n->in = newSize;
		n->head = 0;
	}
	newSize = n->in;
	if (newSize)
	{
		list_pad(newdata, newSize);
	}
	list_move(n, 0);
	if (newSize)
	{
		memcpy32(sram_copy + at, newdata, newSize);
	}
	totalstatesize = end + newSize - oldSize;
	rtc_into_copy(totalstatesize + 8);
	if (note)
	{
		return list_change(note);
	}
	bytecopy(MEM_SRAM, sram_copy, totalstatesize + 8);
	if (totalstatesize + 8 < save_start)	//(memset8 writes a byte even for a size of 0: the live cart RAM's first)
	{
		memset8(MEM_SRAM + totalstatesize + 8, 0, save_start - (totalstatesize + 8));
	}
	return 1;
}

static __attribute__((noinline)) int same_cart_ram(u32 index)	//the entry has the cart RAM that the new one has, packed by another program (satorusave.py,
{					//the Multi-Patcher): almost all of its bytes are different then
	stateheader *old, *new = current_save_file;
	const u8 *clock = rtc_rec(new);
	u8 *a = sram_copy + 0xE000, *b = a + 0x8000;
	u32 size;
	return FindStateByIndex(index, SRAMSAVE, &old) && (!clock || (rtc_rec(old) && !memcmp(rtc_rec(old), clock, RTC_REC)))
		&& (size = unpack((u8*)(old + 1), old->size - sizeof(stateheader), a, 0x8000)) != 0
		&& unpack((u8*)(new + 1), new->size - sizeof(stateheader), b, 0x8000) == size && !memcmp(a, b, size);
}

//(sram_copy=copy of GBA SRAM, current_save_file=new data)
//overwrite:  index=state#, erase=0
//new:  index=big number (anything >=total saves), erase=0
//erase:  index=state#, erase=1
//returns TRUE if successful
//need to check this
int updatestates(int index,int erase,int type)
{
	stateheader *newdata = current_save_file;
	int done;
	if (mbc30_raw)
	{
		return 0;	//GBA SRAM is the MBC30 game's cart RAM
	}
	getsram();	//(not from list_update: list_finish has the same stack)
	if (!erase && newdata == NULL)
	{
		return 0;	//nothing to write: the entry there stays (this erased it)
	}
	if (!erase && (newdata->size < sizeof(stateheader) || (newdata->size & 3) || newdata->size > save_start))
	{
		return 0;	//not an entry: written, it would take all entries behind it along
	}
	done = on_stack(list_update, LIST_STACK, LIST_ARG(index, erase, type));
	if (done < 0)	//first the old state goes, then the new one comes: all others are safe
	{
		on_stack(list_update, LIST_STACK, LIST_ARG(index, 1, type));
		done = on_stack(list_update, LIST_STACK, LIST_ARG(LIST_AGAIN, 0, type));
	}
	return done;
	/*
	
	
	int i;
	int srcsize;
	int srctype;
	int total=totalstatesize;
	u8 *src=sram_copy;
	u8 *dst;
	u8 *newdst;
	u8 *mem_end = sram_copy + save_start;
	stateheader *newdata=current_save_file;

	src+=4;//skip STATEID

	//skip ahead to where we want to write

	srcsize=((stateheader*)src)->size;
	srctype=((stateheader*)src)->type;
	i=(srctype==type || (type==-1 && srctype!=CONFIGSAVE)  )?0:-1;
	while(i<index && srcsize) {	//while (looking for state) && (not out of data)
		src+=srcsize;
		srcsize=((stateheader*)src)->size;
		srctype=((stateheader*)src)->type;
		if(srctype==type || (type==-1 && srctype!=CONFIGSAVE))
			i++;
	}

	dst=src;
	
	src+=srcsize;
	total-=srcsize;
	if(!erase) {
		i=newdata->size;
		total+=i;
		if(total>save_start) // **OUT OF MEMORY**
			return 0;
		newdst=(u8*)newdata + i;
		srcsize=((stateheader*)src)->size;
		while(srcsize) {		//copy trailing old data to after new data.
			memcpy(newdst,src,srcsize);
			newdst+=srcsize;
			src+=srcsize;
			srcsize=((stateheader*)src)->size;
		}
		*(u32*)newdst=0;	//terminate
		*(u32*)(newdst+4)=0xffffffff;	//terminate
		src=(u8*)newdata;
	}

	srcsize=((stateheader*)src)->size;

	//copy everything back to sram_copy
	while(srcsize) {
		memcpy(dst,src,srcsize);
		dst+=srcsize;
		src+=srcsize;
		srcsize=((stateheader*)src)->size;
	}

	*(u32*)dst=0;	//terminate
	*(u32*)(dst+4)=0xffffffff;	//terminate
	dst+=8;
	total+=8;

	//copy everything to GBA sram

	totalstatesize=total;
	while(total<save_start)
	{
		*dst++=0;
		total++;
	}
	rtc_into_copy(total);
	bytecopy(MEM_SRAM,sram_copy,total);	//copy to sram
	return 1;
	*/
}

//more dumb stuff so we don't waste space by using sprintf
int twodigits(int n,char *s) {
	int mod=n%10;
	n=n/10;
	*(s++)=(n+'0');
	*s=(mod+'0');
	return n;
}

char *number_at(char *dest, unsigned int n)
{
	unsigned int n2=n;
	int digits=0;
	char *retval;
	do
	{
		n2/=10;
		digits++;
	} while (n2);
	dest+=digits;
	retval=dest;
	*(dest--)='\0';
	do
	{
		*(dest--)=(n%10)+'0';
		n/=10;
	} while (n);
	return retval;
}

void number_cat(char *str, unsigned int n)
{
	number_at(str + strlen(str), n);
}


void getstatetimeandsize(char *s,int time,u32 size,u32 freespace)
{
#if 0
	strcpy(s,"00:00:00 - 00/00k");
	twodigits(time/216000,s);
	s+=3;
	twodigits((time/3600)%60,s);
	s+=3;
	twodigits((time/60)%60,s);
	s+=5;
	twodigits(size/1024,s);
	s+=3;
	twodigits(totalsize/1024,s);
#else
	/////////012345678901234567890123456789
	//        12:34:56 - 65535, free 65535
	strcpy(s,"00:00:00 - ");
	
	twodigits(time/216000,s);
	s+=3;
	twodigits((time/3600)%60,s);
	s+=3;
	twodigits((time/60)%60,s);
	s+=5;
	s=number_at(s,size);
	strcat(s,", free ");
	s=number_at(s+7,freespace);
#endif
}

#define LOADMENU 0
#define SAVEMENU 1
#define SRAMMENU 2
#define DELETEMENU 3
#define FIRSTLINE 2
#define LASTLINE 16

int find_rom_number_by_checksum(u32 sum);
const char *rom_listname(int n);	//main.c
extern const u8 *romnames;	//main.c
static const u32 *rom_keys(void);
u8 *findrom2_next(u8 *p);	//main.c
static int rom_of_entry(const stateheader *sh, const u32 *keys);
static int title_is(const stateheader *sh, const u8 *rom);
static int entry_is_this_game(const stateheader *sh);
static int wants_room(const stateheader *sh);
//A menu line for an entry into str: '*' in front of the running game's entries (key, or an older
//version's key and its title: findgame), in the delete menu its kind, in English in every language
//("Save" cart RAM, "State" saved state), then the game's name in the game list (the Multi-Patcher's,
//for the ROM with the entry's key: keys from rom_keys) or else its title; a title that another game's
//entry has too (Pokemon Kristall and Crystal: PM_CRYSTAL) gets the game's maker code ($013F-$0142:
//BYTD, BYTE), or the end of its checksum without the ROM. cur, old: the running game's keys, or 0.
static void entry_line(const stateheader *sh, int menutype, const u32 *keys, u32 cur, u32 old)
{
	const stateheader *o = (const stateheader*)(sram_copy + 4);
	const char *name = sh->title;
	int n = 0, i, max, dup = 0, r = -1;
	str[n++] = cur && (sh->checksum == cur || (old && sh->checksum == old && title_is(sh, romstart))) ? '*' : ' ';
	if (menutype == DELETEMENU)
	{
		strcpy(str + n, sh->type == SRAMSAVE ? "Save  " : "State ");
		n = strlen(str);
	}
	if (keys)
	{
		r = rom_of_entry(sh, keys);
		if (r >= 0 && rom_listname(r) && (sh->checksum == keys[2 * r]
			|| !strncmp(sh->title, (const char*)findrom(r) + 0x134, 15)))	//not another game's older key
		{
			name = rom_listname(r);
		}
	}
	for (; name == sh->title && o->size; o = (const stateheader*)((const u8*)o + o->size))
	{
		if (o != sh && o->type != CONFIGSAVE && o->checksum != sh->checksum && !strncmp(o->title, sh->title, 32))
		{
			dup = 1;
		}
	}
	max = 29 - (dup ? 5 : 0);
	for (i = 0; i < 32 && n < max && name[i] >= ' '; i++)
	{
		extern const char menu_tile_chars[7];	//# $ % [ ] _ &: in Satoru's menu these are the tiles of its logo and a black space
		extern int main_ui_selection;
		char c = name[i];
		for (r = 0; r < 7 && main_ui_selection >= 0; r++)
		{
			if (c == menu_tile_chars[r])
			{
				c = "...() +"[r];
				break;
			}
		}
		str[n++] = c;
	}
	if (dup)
	{
		r = rom_of_entry(sh, keys ? keys : rom_keys());
		const u8 *maker = r >= 0 ? (const u8*)findrom(r) + 0x13F : 0;	//findrom: past a TRIM header
		for (i = 0; maker && i < 4; i++)
		{
			if (maker[i] < ' ' || maker[i] > 'Z')
			{
				maker = 0;	//not a maker code: part of a longer title
			}
		}
		str[n++] = ' ';
		for (i = 0; i < 4; i++)
		{
			u32 h = (sh->checksum >> (12 - 4 * i)) & 15;	//its last 4 hex digits
			str[n++] = maker ? maker[i] : h < 10 ? '0' + h : 'A' + h - 10;
		}
	}
	str[n] = 0;
}

//sram_copy holds copy of SRAM
//draw save/loadstate menu and update global totalstatesize
typedef struct
{
	int menutype, *menuitems, *menuoffset, needed_size;
} states_list;

static int drawstates_run(u32 arg)
{
	int menutype = ((const states_list*)arg)->menutype, needed_size = ((const states_list*)arg)->needed_size;
	int *menuitems = ((const states_list*)arg)->menuitems, *menuoffset = ((const states_list*)arg)->menuoffset;
	if (sram_copy == NULL)
	{
		getsram();
	}
	
	int type;
	int offset=*menuoffset;
	int sel=selected;
	int startline;
	int size;
	int statecount;
	int total;
	int freespace, reserve;
	char *s=str;
	//char s[30];
	stateheader *selectedstate=NULL;
	int time=0;
	int selectedstatesize=0;
	stateheader *sh=(stateheader*)(sram_copy + 4);
	const u32 *keys = romnames ? rom_keys() : 0;	//the game list's names: entry_line
	u32 cur = romstart ? checksum_this() : sram_owner, old = romstart ? checksum_this_old() : 0;	//(at the start: the last game)

	type=(menutype==SRAMMENU)?SRAMSAVE:STATESAVE;

	statecount=*menuitems;
	if(sel-offset>LASTLINE-FIRSTLINE-3 && statecount>LASTLINE-FIRSTLINE+1) {		//scroll down
		offset=sel-(LASTLINE-FIRSTLINE-3);
		if(offset>statecount-(LASTLINE-FIRSTLINE+1))	//hit bottom
			offset=statecount-(LASTLINE-FIRSTLINE+1);
	}
	if(sel-offset<3) {				//scroll up
		offset=sel-3;
		if(offset<0)					//hit top
			offset=0;
	}
	*menuoffset=offset;
	
	startline=FIRSTLINE-offset;
	cls(2);
	statecount=0;
	total=8;	//header+null terminator
	reserve=sizeof(configdata);	//(updatestates)
	{
		u8 *limit = sram_copy + save_start;
		while ((u8*)sh + sizeof(stateheader) <= limit) {
		size=sh->size;
		if (!size || size < (int)sizeof(stateheader) || (u8*)sh + size > limit) break;
		if(sh->type==CONFIGSAVE) reserve=0;
		if(sh->type==type || (menutype==DELETEMENU && sh->type!=CONFIGSAVE)  ) {
			if(startline+statecount>=FIRSTLINE && startline+statecount<=LASTLINE) {
				entry_line(sh, menutype, keys, cur, old);
				chipline(32+startline+statecount,str,sel==statecount);
			}
			if(sel==statecount) {		//keep info for selected state
				time=sh->framecount;
				selectedstatesize=size;
				selectedstate=sh;
			}
			statecount++;
		}
		total+=size;
		sh=(stateheader*)((u8*)sh+size);
		}
	}

	freespace=(int)save_start-total-reserve;
	if(menutype==SAVEMENU && current_save_file!=NULL)
		freespace=state_room(current_save_file->size,freespace);
	if (freespace < 0) freespace = 0;

	if(sel<statecount) {//not <NEW> (nor the quick key line)
		getstatetimeandsize(s,time,selectedstatesize,freespace<0?0:freespace);
		drawtext(32+18,s,0);
	}
	else if(sel==statecount && menutype==SAVEMENU)
	{
		//show data for the state to be created
		sh=current_save_file;
		if (sh != NULL)
		{
			time=sh->framecount;
			selectedstatesize=sh->size;

			getstatetimeandsize(s,time,selectedstatesize,freespace<0?0:freespace);
			drawtext(32+18,s,0);
		}
	}
	
	if(statecount && !((menutype==SAVEMENU || menutype==LOADMENU) && sel==statecount+(menutype==SAVEMENU))
		&& !(menutype==DELETEMENU && sel<statecount && wants_room(selectedstate)))
		drawtext(32+19,LANG->selectdel,0);	//(not on the quick key line, the last one)
	if(menutype==SAVEMENU) {
		if(startline+statecount<=LASTLINE)
			chipline(32+startline+statecount,LANG->new,sel==statecount);
		drawtext(32,LANG->statesave,0);
		statecount++;	//include <NEW> as a menuitem
	} else if(menutype==LOADMENU) {
		drawtext(32,LANG->stateload,0);
	}
	if(menutype==SAVEMENU || menutype==LOADMENU) {	//the last line: quick save (R+Select) or quick load (R+Start) on or off
		if(startline+statecount<=LASTLINE) {
			strcpy(str,LANG->quickkey[menutype==LOADMENU]);
			strcat(str,LANG->onoff[QUICKKEY_ON(menutype==LOADMENU)]);
			chipline(32+startline+statecount,str,sel==statecount);
		}
		statecount++;
	}
	if(menutype==SRAMMENU) {
		drawtext(32,LANG->erase,0);
	} else if(menutype==DELETEMENU) {
		//needed_size: how much the entries grow. updatestates also wants the 4 bytes in front of
		//the first entry, which freespace (counted from 8) leaves out
		int freethis=needed_size+4-freespace;
		if (freethis>0)
		{
			strcpy(str,LANG->freeup);
			number_cat(str, freethis);
			strcat(str,LANG->bytes);
			drawtext(32,str,0);
		}
		else
		{             //012345678901234567890123456789
			drawtext(32,LANG->enough,0);
		}
	}
	*menuitems=statecount;
	totalstatesize=total;
	return (int)selectedstate;
}

//returns a pointer to current selected state
//update *states on exit
stateheader* drawstates(int menutype,int *menuitems,int *menuoffset, int needed_size)
{
	states_list l = { menutype, menuitems, menuoffset, needed_size };
	return (stateheader*)menu_stack(drawstates_run, (u32)&l);
}

static int entry_game(u32 unused)	//the game's key and title into its new entry (menu_stack: the ROMs before it are looked through)
{
	stateheader *sh = current_save_file;
	(void)unused;
	sh->checksum=checksum_romnum(romnum);	//checksum
#if POGOSHELL
    if(pogoshell)
    {
		strcpy(sh->title,pogoshell_romname);
    }
    else
#endif
    {
		strncpy(sh->title,(char*)findrom(romnum)+0x134,15);
    }
	return 0;
}

//A question before something would be lost: up to 4 lines, then two answers. The first one loses nothing: the cursor starts on it, and
//B is it, too. Keys pressed before, held, or pressed in the first half second do not count. 1: the other one
typedef struct
{
	const char *text[4], *keep, *go;	//go: 0, only something to be read
	int slide;	//1: from the game, the page slides in. 0: from a menu, on the page its list is on
} question;

static int ask_run(u32 arg)
{
	const question *q = (const question*)arg;
	int old_ui_x = ui_x, old_selected = selected, i, key;
	if (q->slide)
	{
		ui_x = 0;
		move_ui();
	}
	cls(2);
	for (i = 0; i < 4; i++)
	{
		if (q->text[i])
		{
			drawtext(32 + 5 + i + i / 2, (char*)q->text[i], 0);
		}
	}
	selected = 0;
	i = -30;
	do
	{
		chipline(32 + 12, q->keep, selected == 0);
		if (q->go)
		{
			chipline(32 + 14, q->go, selected == 1);
		}
		if (i == -30 && q->slide)
		{
			scrolll(0);
		}
		key = getmenuinput(q->go ? 2 : 1);
		if (i < 0)
		{
			i++;
			key = 0;
			selected = 0;
		}
	} while (!(key & (A_BTN + B_BTN)));
	i = selected == 1 && !(key & B_BTN);
	while (~REG_P1 & (A_BTN + B_BTN))	//(the key is not for the game)
	{
		waitframe();
	}
	if (q->slide)
	{
		scrollr(0);
		ui_x = old_ui_x;
		move_ui();
	}
	selected = old_selected;
	return i;
}

//Before an entry (index, type: as updatestates) is deleted, or replaced by a new state. 1: yes, or there is none
enum { DELETE_IT, REPLACE_IT };
static int ask_entry_run(u32 arg)
{
	const char *const *text = LANG->sure;
	int replace = arg >> 24, i;
	char line[32], time[48];
	question q = { { text[replace], NULL, line }, text[2], text[3 + replace], 0 };
	stateheader *sh;
	if (!FindStateByIndex(arg & 0xFFFF, (s8)(arg >> 16), &sh))
	{
		return 1;
	}
	entry_line(sh, DELETEMENU, romnames ? rom_keys() : 0, romstart ? checksum_this() : sram_owner, romstart ? checksum_this_old() : 0);
	strcpy(line, str);
	if (sh->type == STATESAVE)	//a game can have several: the time played, below its name
	{
		for (i = 0; i < 7; i++)
		{
			time[i] = ' ';
		}
		getstatetimeandsize(time + 7, sh->framecount, 0, 0);
		time[7 + 8] = 0;
		q.text[3] = time;
	}
	return ask_run((u32)&q);
}

static __attribute__((noinline)) int ask_entry(int index, int type, int replace)
{
	return menu_stack(ask_entry_run, index | (type & 0xFF) << 16 | replace << 24);
}

void managesram() {
	if (mbc30_raw)
	{
		no_states();
		return;	//no Satoru saves next to MBC30 cart RAM
	}
//need to check this
	int i;
	int menuitems;
	int offset=0;

	getsram();

	selected=0;
	drawstates(SRAMMENU,&menuitems,&offset,0);
	if(!menuitems)
		return;		//nothing to do!

	scrolll(0);
	do {
		i=getmenuinput(menuitems);
		if(i&SELECT && ask_entry(selected, SRAMSAVE, DELETE_IT)) {
			updatestates(selected,1,SRAMSAVE);
			if(selected==menuitems-1) selected--;	//deleted last entry.. move up one
		}
		if(i&(SELECT+UP+DOWN+LEFT+RIGHT))
			drawstates(SRAMMENU,&menuitems,&offset,0);
	} while(menuitems && !(i&(L_BTN+R_BTN+B_BTN)));
	drawui1();
	scrollr(0);
}

typedef struct
{
	u32 size, framecount, checksum;
} state_id;
static int state_find(const state_id *id, stateheader **state);

//The state that is to be loaded, while room is made for its cart RAM (state_sram): uncompressed_save is not used then
static const stateheader *state_kept(void)
{
	return uncompressed_save > sram_copy && uncompressed_save < sram_copy + save_start ? (const stateheader*)uncompressed_save : NULL;
}

//the running game's cart RAM, the live one's, or the state to be loaded: not to be deleted for it
static int wants_room(const stateheader *sh)
{
	return sh == state_kept() || (sh->type == SRAMSAVE && (entry_is_this_game(sh) || (sram_owner && sh->checksum == sram_owner)));
}

//Is there room for needed bytes more, as drawstates counts it? all: or would there be, with all deleted that may be?
static int has_room(int needed, int all)
{
	const stateheader *sh = (const stateheader*)(sram_copy + 4);
	int room = (int)save_start - 8, reserve = sizeof(configdata);
	for (; sh->size; sh = (const stateheader*)((const u8*)sh + sh->size))
	{
		if (sh->type == CONFIGSAVE)
		{
			reserve = 0;
		}
		if (!all || sh->type == CONFIGSAVE || wants_room(sh))
		{
			room -= sh->size;
		}
	}
	return needed + 4 <= room - reserve;
}

//updatestates for the cart RAM of an entry, before the player is asked for room: if the entry has it already, only packed in
//another way, there is nothing to do
static int update_cart_ram(int index)
{
	extern u8 LOAD_STACK[];
	int done = updatestates(index, 0, SRAMSAVE);
	if (!done && LIST_MISSING(LIST_COPY))
	{
		u32 missing = LIST_COPY->sum;
		//(not LIST_STACK: the cart RAM is unpacked over that. Right behind the new entry it was in the per-line state, and the
		//vblank interrupt wrote into it. Here none does, and the longest entry ends below. A state load has its stack there
		//already: just go on)
		done = (u32)__builtin_frame_address(0) < 0x3000000 ? same_cart_ram(index) : on_stack(same_cart_ram, LOAD_STACK, index);
		LIST_COPY->magic[0] = 'M';	//(it was there)
		LIST_COPY->sum = missing;
	}
	return done;
}

//There was no room for the game's cart RAM, and the player has left the delete menu: says so, for the game will say
//that it is saved. 1: back to the delete menu (the first line, so that no key pressed too often leaves this), 0: go on.
//If deleting does not help it is only said. text: LANG->notsaved, or notloaded for a state (state_sram)
static int not_saved_run(u32 lines)	//(bit 0: deleting helps)
{
	const char *const *text = (const char *const*)(lines & ~1);
	int old_ui_x = ui_x, old_selected = selected, items = lines & 1 ? 2 : 1, back, key, i;
	ui_x = 0;
	move_ui();
	cls(2);
	drawtext(32 + 7, text[0], 0);
	selected = 0;
	i = -30;	//(frames: keys pressed before do not count)
	do
	{
		if (items == 2)
		{
			chipline(32 + 10, text[1], selected == 0);
		}
		chipline(32 + 10 + items, text[2], selected == items - 1);
		if (i == -30)
		{
			scrolll(0);
		}
		key = getmenuinput(items);
		if (i < 0)
		{
			i++;
			key = 0;
			selected = 0;
		}
	} while (!(key & (items == 1 ? A_BTN | B_BTN : A_BTN)));	//(only one line: there is nothing B could do by mistake)
	back = items == 2 && selected == 0;
	while ((REG_P1 & (A_BTN | B_BTN)) != (A_BTN | B_BTN))	//(the key is not for the game)
	{
		waitframe();
	}
	scrollr(0);
	selected = old_selected;
	ui_x = old_ui_x;
	move_ui();
	return back;
}

static int not_saved(const char *const *text, int helps)
{
	getsram();
	return menu_stack(not_saved_run, (u32)text | !!helps);
}

static int deletemenu_run(u32 statesize)
{
	int old_ui_x = ui_x;
	const stateheader *kept = state_kept();
	state_id id = { 0 };
	if (kept)
	{
		id.size = kept->size;
		id.framecount = kept->framecount;
		id.checksum = kept->checksum;
	}
	ui_x = 0;
	move_ui();
	
	int i;
	int menuitems;
	int offset=0;

	getsram();

	
	selected=0;
	drawstates(DELETEMENU,&menuitems,&offset,statesize);
	if (!menuitems)
	{
		return 0;
	}
	scrolll(0);
	do {
		i=getmenuinput(menuitems);
		if(i&SELECT)
		{
			//any entry but the running game's cart RAM ('*'): that is the save that wants the room, and
			//backup_gb_sram finds it again after this menu
			stateheader *sh;
			//(at the start no game runs: the last one's, which has the live cart RAM)
			if (FindStateByIndex(selected, -1, &sh) && !wants_room(sh) && ask_entry(selected, -1, DELETE_IT))
			{
				updatestates(selected,1,-1);
				if (selected==menuitems-1 && selected>0) selected--;
				if (kept)
				{
					uncompressed_save = state_find(&id, &sh) ? (u8*)sh : NULL;	//(it may have moved)
				}
			}
		}
		if(i&(SELECT+UP+DOWN+LEFT+RIGHT))
			drawstates(DELETEMENU,&menuitems,&offset,statesize);
	} while(!(i&(L_BTN+R_BTN+B_BTN)));
	getsram();
	
	scrollr(0);
	ui_x = old_ui_x;
	move_ui();
	return has_room(statesize, 0);
}

int deletemenu(int statesize)	//1: there is room for it now
{
	if (mbc30_raw)
	{
		return 0;
	}
	getsram();
	return menu_stack(deletemenu_run, statesize);
}

typedef struct
{
	int needed, *left;
	const char *const *text;
} room_ask;

static int ask_for_room_run(u32 arg)
{
	const room_ask *a = (const room_ask*)arg;
	int helps, again = 1;
	u32 sound = REG_SGCNT0_L;
	if (!(ui_border_visible & 1))	//in the middle of the game (autosave_pack, which ends it): back to the tile display first, as
	{								//the menu does (ui). The text went into the full screen's bitmap, and the picture
		ui_border_visible |= 1;		//was destroyed until the menu was opened
		full_leave();
	}
	REG_SGCNT0_L = 0;	//(the game stands still, and a tone went on: as ask_in_game)
	getsram();
	helps = has_room(a->needed, 1);
	if (*a->left || !helps)
	{
		again = not_saved(a->text, helps);
	}
	else
	{
		error_text(a->text == LANG->notloaded ? LANG->noload : LANG->writeerr, 0, 0);
	}
	if (again)
	{
		*a->left = !deletemenu(a->needed);
	}
	REG_SGCNT0_L = sound;
	return !!again;
}

//There is no room: needed bytes more are wanted, as drawstates counts it. 1: once more, 0: the player goes on without it, or
//deleting would not help. *left: he has left the delete menu without making the room
static __attribute__((noinline)) int ask_for_room(int needed, int *left, const char *const *text)
{
	room_ask a = { needed, left, text };
	return menu_stack(ask_for_room_run, (u32)&a);
}



#define STATE_MAX (57344 - 64)
#define STATE_ROOM 0x2400	//left free if a state is stored with its border: 8KB of cart RAM, however it packs

//savestate2, with as much of the SGB data as a state can have
static int savestate_fit(void)
{
	int level = 3;
	int i = savestate2(level);
	while (i >= STATE_MAX && sgb_mode && level > 0)
	{
		i = savestate2(--level);
	}
	return i;
}

//The state made goes in. SGB: not enough room for all of it (with the border, STATE_ROOM is to stay free): first
//without the border, then without the tables, then as up to v1.20, without any SGB data
static __attribute__((noinline)) int store_level(int index, int level)
{
	stateheader *old;
	if (level == 3)
	{
		int size = current_save_file->size;
		if (FindStateByIndex(index, STATESAVE, &old)) size -= old->size;	//(sets totalstatesize)
		if (totalstatesize + size + 12 + STATE_ROOM > save_start) return 0;
	}
	return updatestates(index, 0, STATESAVE);
}

static inline __attribute__((always_inline)) int store_state(int index)	//(inline: savestate2 goes deep, from the menu)
{
	int level = 3;
	if (current_save_file == NULL || !sgb_mode)
	{
		return updatestates(index, 0, STATESAVE);
	}
	while (!store_level(index, level))
	{
		if (level-- == 0) return 0;
		savestate2(level);
	}
	return 1;
}

//The save menu opens on the running game's first state, without one on <NEW>: it was on the first entry,
//whichever game's, and pressing A twice replaced that. Returns the number of lines, for drawstates to scroll
static int savemenu_cursor(void)
{
	const stateheader *sh = (const stateheader*)(sram_copy + 4);
	int n = 0;
	selected = -1;
	for (; sh->size; sh = (const stateheader*)((const u8*)sh + sh->size))
	{
		if (sh->type == STATESAVE)
		{
			if (selected < 0 && entry_is_this_game(sh))
			{
				selected = n;
			}
			n++;
		}
	}
	if (selected < 0)
	{
		selected = n;
	}
	return n + 2;	//<NEW>, and the quick save line
}

void savestatemenu() {
	if (mbc30_raw)
	{
		no_states();
		return;	//no Satoru saves next to MBC30 cart RAM
	}
//need to check this
	int i;
	int menuitems;
	int offset=0;
	int switched=0;
	
	SAVE_FORBIDDEN;

	i = savestate_fit();
	if (i <= 0 || i >= STATE_MAX)
	{
		current_save_file = NULL;
		writeerror();
		return;
	}
	//compressstate(i,STATESAVE,buffer2,buffer1);

	getsram();

	menuitems=savemenu_cursor();
	drawstates(SAVEMENU,&menuitems,&offset,0);
	scrolll(0);
	do {
		i=getmenuinput(menuitems);
		if(selected==menuitems-1) {		//the quick save line: A switches it, and the menu stays
			if(i&A_BTN) {
				g_satoru_border^=QUICKKEY_BIT(0);
				switched=1;	//(saved on leaving: writeconfig drops the state made above, and an entry
						//picked after that was erased)
				i=(i&~A_BTN)|SELECT;	//(drawn again below)
			} else {
				i&=~SELECT;
			}
		} else {
			if(i&(A_BTN)) {
				if(!ask_entry(selected, STATESAVE, REPLACE_IT))
					i=(i&~A_BTN)|SELECT;	//(back in the list: drawn again below)
				else if(!store_state(selected))
					state_error();
			}
			else if(i&SELECT && ask_entry(selected, STATESAVE, DELETE_IT))
				updatestates(selected,1,STATESAVE);
		}
		if(i&(SELECT+UP+DOWN+LEFT+RIGHT))
			drawstates(SAVEMENU,&menuitems,&offset,0);
	} while(!(i&(L_BTN+R_BTN+A_BTN+B_BTN)));
	if (switched)
	{
		writeconfig();
	}
	current_save_file = NULL;	//(rom_keys)
	drawui1();
	scrollr(0);
}

int FindStateByIndex(int index, int type, stateheader **stateptr)
{
	getsram();
	stateheader *sh = (stateheader*)(sram_copy+4);
	u8 *limit = sram_copy + save_start;
	int size = 0;
	int i = 0;
	int total = 0;
	int foundstate = 0;
	if ((u8*)sh + sizeof(stateheader) <= limit) size = sh->size;
	while (size != 0)
	{
		if (size < (int)sizeof(stateheader) || (u8*)sh + size > limit) break;
		if (sh->type == type || (type == -1 && sh->type != CONFIGSAVE))	//-1: any entry (deletemenu)
		{
			if (index == i)
			{
				*stateptr = sh;
				foundstate = 1;
			}
			i++;
		}
		total += size;
		sh = (stateheader*)(((u8*)sh) + size);
		if ((u8*)sh + sizeof(stateheader) > limit) break;
		size = sh->size;
	}
	totalstatesize = total;
	return foundstate;
}


//locate last save by checksum
//returns save index (-1 if not found) and updates stateptr
//updates totalstatesize (so quicksave can use updatestates)
int findstate(u32 checksum,int type,stateheader **stateptr)
{
	if (sram_copy == NULL)
	{
		getsram();
	}
	
//need to check this
	int state,size,foundstate,total;
	stateheader *sh;

	getsram();
	sh=(stateheader*)(sram_copy+4);

	state=-1;
	foundstate=-1;
	total=8;
	{
	u8 *limit = sram_copy + save_start;
	if ((u8*)sh + sizeof(stateheader) > limit) { totalstatesize = total; return -1; }
	size=sh->size;
	while(size) {
		if (size < (int)sizeof(stateheader) || (u8*)sh + size > limit) break;
		if(sh->type==type) {
			state++;
			if(sh->checksum==checksum) {
				foundstate=state;
				if (stateptr != NULL)
				{
					*stateptr=sh;
				}
			}
		}
		total+=size;
		sh=(stateheader*)(((u8*)sh)+size);
		if ((u8*)sh + sizeof(stateheader) > limit) break;
		size=sh->size;
	}
	}
	totalstatesize=total;
	return foundstate;
}

//an entry of an older version (keyed by checksum_this_old) is the ROM's if it has the ROM's title
static int title_is(const stateheader *sh, const u8 *rom)
{
#if POGOSHELL
	if (pogoshell && rom == romstart && !strncmp(sh->title, pogoshell_romname, 32))
	{
		return 1;
	}
#endif
	return !strncmp(sh->title, (const char*)rom + 0x134, 15);
}

//an entry of the running game: its key, or an older version's key and its title (as findgame takes it)
static int entry_is_this_game(const stateheader *sh)
{
	u32 cur = romstart ? checksum_this() : 0;
	return cur && (sh->checksum == cur || (sh->checksum == checksum_this_old() && title_is(sh, romstart)));
}

//findstate for the running game: its entry, else an older version's entry with its title, which then
//gets its key (straight into GBA SRAM too). Another game with the same first 16KB (Pokemon Silver
//for Gold's entry) has another title and starts without one.
int findgame(int type, stateheader **stateptr)
{
	u32 key = checksum_this(), old = checksum_this_old();
	stateheader *sh;
	int i = findstate(key, type, stateptr), n = -1;
	if (i >= 0 || old == key)
	{
		return i;
	}
	for (sh = (stateheader*)(sram_copy + 4); sh->size; sh = (stateheader*)((u8*)sh + sh->size))
	{
		if (sh->type != type)
		{
			continue;
		}
		n++;
		if (sh->checksum == old && title_is(sh, romstart))
		{
			sh->checksum = key;
			list_patch((u8*)&sh->checksum - sram_copy, 4);
			if (stateptr != NULL)
			{
				*stateptr = sh;
			}
			return n;
		}
	}
	return -1;
}

/*
void uncompressstate(int rom,stateheader *sh) {
//need to check this
	lzo_uint statesize=sh->size-sizeof(stateheader);
	lzo1x_decompress((u8*)(sh+1),statesize,buffer2,&statesize,NULL);
	loadstate(rom,buffer2);
	frametotal=sh->framecount;		//restore global frame counter
	setup_sram_after_loadstate();		//handle sram packing
}
*/

int using_flashcart() {
	if (mbc30_raw)
	{
		return 0;	//the GBA SRAM is the MBC30 game's cart RAM: no Satoru saves
	}
#if MOVIEPLAYER
	if (usingcache)
	{
		return 0;
	}
#endif

	return (u32)textstart&0x8000000;
}

//R+Select and R+Start in a game (timeout.s line0): only if switched on in the Save / Load menu
//(QUICKKEY_ON, ui.h; off in a new config)
void quicksave_key(void)
{
	if (QUICKKEY_ON(0))
	{
		quicksave();
	}
}
void quickload_key(void)
{
	if (QUICKKEY_ON(1))
	{
		quickload();
	}
}

//The SGB border is there and the game has started again (timeout.s frame_work): the state that main.c rommenu loads at a
//start waited for that. Not behind the ROM list: rommenu comes to it when the game is chosen
void autoborder_end(int reboot);	//main.c
void autoload_after_border(void)
{
	if (dontstop)
	{
		autoload();
	}
}

static int load_sure(int rom, const stateheader *sh, int running, int slide);
static void quickload_run(int start)
{
	stateheader *sh;
	int i;
	
	SAVE_FORBIDDEN;

	if(!using_flashcart())
		return;

	i=findgame(STATESAVE,&sh);
	if(i>=0)
	{
		autoborder_end(1);	//the SGB border's dry run ends with it, and its loading screen goes. First of all: it lets the full screen start
		ui_border_visible |= 1;	//as the menu does (ui): no full screen set up meanwhile (vbl_display), and
		full_leave();		//back to the tile display first: the state load works in the EWRAM the full screen uses
		if ((!start && (autostate & LOAD_UNASKED)) || load_sure(romnum, sh, !start, 1))
		{
			loadstate2(romnum,sh);
		}
		sgb_attr_now();
		make_ui_invisible();	//the full screen starts again from here
	}
}

void quickload(void)
{
	quickload_run(0);
}

//Game Boy Wars 3 has 128KB of cart RAM, and Satoru keeps 32KB of them: the enemy's first turn runs over the save
//in them. It is told so at each start, translated or not
static int ask_in_game(const question *q);
static void half_save(void)
{
	const u8 *rom = findrom(romnum);
	const char *const *text = LANG->half;
	question q = { { text[0], text[1], text[2], text[3] }, text[4], 0, 1 };
	if (rom[0x149] != 4 || strncmp((const char*)rom + 0x134, "GB WARS3", 8))
	{
		return;
	}
	ui_border_visible |= 1;	//(as quickload_run)
	full_leave();
	ask_in_game(&q);
	make_ui_invisible();
}

void autoload(void)	//"Autoload state", at the start of a game
{
	half_save();
	if (autostate & 1)
	{
		quickload_run(1);
	}
}

void quicksave() {
	stateheader *sh;
	int i;
	
	SAVE_FORBIDDEN;

	if(!using_flashcart() && !mbc30_raw)
		return;

	ui_border_visible |= 1;	//as the menu does (ui): no full screen set up meanwhile (vbl_display), and back
	full_leave();		//to the tile display for "Saving..." and the save code in the EWRAM the full
				//screen uses; it starts again after make_ui_invisible
	ui_y=0;
	ui_x=256;
	cls(3);
	make_ui_visible();
	move_ui();
	//setdarkness(7);	//darken
	drawtext_secondary(9,mbc30_raw ? LANG->nostates[0] : LANG->saving,0);
	if (mbc30_raw)
	{
		drawtext_secondary(10,LANG->nostates[1],0);
	}
	scrolll(1);
	if (mbc30_raw)
	{
		for (i = 150; i; --i)
		{
			waitframe();
		}
		scrollr(2);
		cls(3);
		make_ui_invisible();
		return;
	}
	
	if (g_sramsize == 3 && !sram_live32 && (g_cartflags & MBC_SAV) && (sram_dirty_flag == 2 || sram_dirty_flag == 3) && !autosave_count)
	{
		autosave_pack(1);	//32KB of cart RAM that is not live in GBA SRAM: on the cart first, as the state has it. (Not in the
	}				//middle of a save: half a one would replace the last. The auto save comes for that)
	i=savestate_fit();
	if (i == 0 || i >= STATE_MAX)
	{
		current_save_file = NULL;
		writeerror();
		scrollr(2);
		//cls(2);
		//setdarkness(0);	//darken
		make_ui_invisible();
		return;
	}


	//(A 32KB game's cart RAM that is live stays live: what the game saves next is on the cart when it says so. If the state does
	//not go into the list below it with the save that is in it, it is not stored: list_update. In the menu it can be)
	//compressstate(i,STATESAVE,buffer2,buffer1);
	i=findgame(STATESAVE,&sh);
	if(i<0) i=65536;	//make new save if one doesn't exist
	if(!store_state(i))
	{
		state_error();
	}
#if FLASHCART
	else
	{
		batteryless_save(0, -1);	//"Saving..." is on screen already
	}
#endif
	current_save_file = NULL;	//(rom_keys)
	scrollr(2);
	cls(3);
	make_ui_invisible();	//as the menu ends (ui): the full screen starts again only then
}

//The owner's cart RAM (size: its entry) did not go into the save, and the delete menu was left without making room.
//With several ROMs another game takes the live area next, the ROM list's preview at once: the delete menu comes
//again, until there is room. So too if the only ROM is another game. Not if deleting everything would not do, and not
//with the owner as the only ROM: that game goes on with its live copy (get_saved_sram).
static int save_new_entry(u8 *SRAM_SOURCE, u32 key);
static int owner_must_fit(int called_from, int size, int grow)
{
	return (called_from == 3 || (called_from == 0 && (roms > 1 || find_rom_number_by_checksum(sram_owner) < 0))) && size + sizeof(configdata) + 12 <= save_start
		&& totalstatesize + grow + 12 > save_start;	//(and only if room is what is missing)
}

static int cart_ram_used(const u8 *p, int size)	//not all of its bytes are the same
{
	int i;
	for (i = 1; i < size && p[i] == p[0]; i++);
	return i < size;
}

//No room for the live copy's cart RAM. 1: once more, 0: it stays only there. load: the state is not loaded then
static __attribute__((noinline)) int ask_for_owner(int load, int called_from, int size, int grow, int *left)
{
	if (load)
	{
		return ask_for_room(grow, left, LANG->notloaded);
	}
	writeerror();
	if ((*left && !owner_must_fit(called_from, size, grow)) || !has_room(grow, 1))
	{
		return 0;
	}
	*left = !deletemenu(grow);
	return 1;
}

int backup_gb_sram(int called_from)	//2: as 1, without messages and the delete menu; 3: as 0, asks until there is room;
{					//4: as 1, after there was no room; 5: as 0, before a state of another ROM is loaded
	int quiet = called_from == 2, again = called_from == 4, load = called_from == 5;
	if (load)
	{
		called_from = 0;
	}
	if (quiet || again)
	{
		called_from = 1;
	}
	if (sram_copy == NULL)
	{
		getsram();
	}

	int already_tried_to_save = 0;
	int clean = again;	//What LZO makes depends a little on what was in its workspace. If there is no room it starts from zeros: the
			//delete menu says how much this one wants, and it is the same one after that
//need to check this
	int i;
restart:
	i=0;
	configdata *cfg;
	stateheader *sh;
	lzo_uint compressedsize;
	u32 chk=0;
	
	if (called_from==1 && romstart != NULL)
	{
		chk=checksum_this();
	}
	
	if(!using_flashcart())
		return 1;

	lzo_workspace = sram_copy + 0xE000;
	compressed_save = lzo_workspace + 0x10000;
	current_save_file = (stateheader*)compressed_save;
	
	if (called_from==1 && g_sramsize==3 ) //called from UI and 32K sram size
	{
		i=findgame(SRAMSAVE,&sh);//find out where to save
		if(i>=0)
		{
			const stateheader *old = sh;
			memcpy(compressed_save,sh,sizeof(stateheader));//use old info, in case the rom for this sram is gone and we can't look up its name.
			if (clean)
			{
				memset32(lzo_workspace, 0, 0x10000);
			}
			lzo1x_1_compress(XGB_SRAM,0x8000,compressed_save+sizeof(stateheader),&compressedsize,lzo_workspace);	//workspace needs to be 64k
			lzo_workspace = NULL;
			sh=current_save_file;
			sh->size=(compressedsize+sizeof(stateheader)+3)&~3;	//size of compressed state+header, word aligned
			sh->checksum = chk;
			sh->uncompressed_size=0x8000;	//size of compressed state
			rtc_rec_add(sh, old);
			int grow = sh->size - old->size;	//the new entry replaces the old one
			int success = quiet ? updatestates(i,0,SRAMSAVE) : update_cart_ram(i);
			cleanup_ewram();
			if (!success)
			{
				grow = LIST_MISSING(LIST_COPY) ? LIST_MISSING(LIST_COPY) : grow;
				if (!clean && !quiet)
				{
					clean = 1;
					goto restart;
				}
				if (!quiet && ask_for_room(grow, &already_tried_to_save, LANG->notsaved))
				{
					goto restart;
				}
				compressed_save = NULL;
				current_save_file = NULL;
				if (!sram_live32)	//(a live cart RAM stays live)
				{
					sram_unpacked = 2;
				}
				return 0;
			}
			sram_unpacked = 0;
			if (sram_live32 && chk == sram_owner)
			{
				no_sram_owner();	//packed: the menu has the whole SRAM again
			}
		}
		else if ((g_cartflags & MBC_SAV) && romstart != NULL)
		{
			//no entry: there was no room for one when the game started. It played on, and what it saved was
			//gone without a word
			int added = save_new_entry(XGB_SRAM, 0);
			if (added <= 0)
			{
				//(what the game writes at its start is not a save yet: not_saved would only be in the way)
				if (!quiet && (frametotal >= 1800 || (!already_tried_to_save && has_room(-added, 1)))
					&& ask_for_room(-added, &already_tried_to_save, LANG->notsaved))
				{
					goto restart;
				}
				sram_unpacked = 2;
				return 0;
			}
			sram_unpacked = 0;
		}
		compressed_save = NULL;
		current_save_file = NULL;
		return 1;
	}
	
	/*
	#if 0
	#if LITTLESOUNDDJ
	if (called_from==1 && g_sramsize==4 )
	{
		i=findstate(chk,SRAMSAVE,&sh);//find out where to save
		if(i>=0)
		{
			u8 * old_buffer2 = buffer2;
			u8 * old_buffer3 = buffer3;
			buffer3=buffer2;
			
			memcpy(compressed_save,sh,sizeof(stateheader));//use old info, in case the rom for this sram is gone and we can't look up its name.
			lzo1x_1_compress(M3_SRAM_BUFFER,0x20000,compressed_save + sizeof(stateheader),&compressedsize,M3_COMPRESS_BUFFER);	//workspace needs to be 64k
			sh=current_save_file;
			sh->size=(compressedsize+sizeof(stateheader)+3)&~3;	//size of compressed state+header, word aligned
			sh->checksum = chk;
			sh->uncompressed_size=0x20000;	//size of compressed state
			if (!updatestates(i,0,SRAMSAVE))
			{
				buffer2 = old_buffer2;
				buffer3 = old_buffer3;
				writeerror();
				if (!already_tried_to_save)
				{
					already_tried_to_save = 1;
					deletemenu(sh->size);
					goto restart;
				}
				return 0;
			}
			buffer2 = old_buffer2;
			buffer3 = old_buffer3;
		}
		return 1;
	}
	#endif
	#endif
	*/
	
	i=findstate(0,CONFIGSAVE,(stateheader**)&cfg);	//find config
	
	if (called_from==1 && chk==sram_owner && !sram_live32)
	{
		//copy XGB_SRAM to MEM_SRAM, because some instructions (push) don't properly modify GBA SRAM
		bytecopy(MEM_SRAM+save_start,XGB_SRAM,0x2000);
	}
	
	if(i>=0 && cfg->sram_checksum)	//SRAM is occupied?
	{
		i=findstate(cfg->sram_checksum,SRAMSAVE,&sh);//find out where to save
		u8 *live = sram_live32 ? MEM_SRAM+LIVE32_START : MEM_SRAM+save_start;
		if(i>=0)
		{
			int save_size=sram_live32 ? 0x8000 : 0x2000;
			const stateheader *old = sh;

			memcpy(compressed_save,sh,sizeof(stateheader));//use old info, in case the rom for this sram is gone and we can't look up its name.
			if (clean)
			{
				memset32(lzo_workspace, 0, 0x10000);
			}
			lzo1x_1_compress(live,save_size,compressed_save+sizeof(stateheader),&compressedsize,lzo_workspace);	//workspace needs to be 64k
			sh=(stateheader*)current_save_file;
			sh->size=(compressedsize+sizeof(stateheader)+3)&~3;	//size of compressed state+header, word aligned
			sh->checksum = cfg->sram_checksum;
			sh->uncompressed_size=save_size;	//size of compressed state
			rtc_rec_add(sh, old);
			int grow = sh->size - old->size;	//the new entry replaces the old one
			int size = sh->size;
			int success = updatestates(i,0,SRAMSAVE);
			cleanup_ewram();
			if (!success)
			{
				if (!clean)
				{
					clean = 1;
					goto restart;
				}
				if (ask_for_owner(load, called_from, size, grow, &already_tried_to_save))
				{
					goto restart;
				}
				compressed_save = NULL;
				current_save_file = NULL;
				sram_unpacked = 1;
				return 0;
			}
			else
			{
				i=findstate(0,CONFIGSAVE,(stateheader**)&cfg);	//find config
				no_sram_owner();
			}
		}
		else
		{
			compressed_save = NULL;
			current_save_file = NULL;
			//could not find SRAM file, but we still have something to save!
			int r;
			r=find_rom_number_by_checksum(cfg->sram_checksum);
			if (r<0 && !cart_ram_used(live, sram_live32 ? 0x8000 : 0x2000))	//(nobody's, or never written)
			{
				no_sram_owner();
			}
			else
			{
				int save_success;
				u32 oldromnum=romnum;
				//u8* oldromstart=romstart;
				//romstart=findrom2(r);
				if (r>=0)
				{
					romnum=r;
				}
				save_success=save_new_entry(live, r>=0 ? 0 : cfg->sram_checksum);	//(its ROM is not here: it was lost)
				romnum=oldromnum;
				//romstart=oldromstart;
				if (save_success <= 0)
				{
					if (ask_for_owner(load, called_from, -save_success, -save_success, &already_tried_to_save))	//(the new entry's size)
					{
						goto restart;
					}
					compressed_save = NULL;
					current_save_file = NULL;
					sram_unpacked = 1;
					return 0;
				}
				else
				{
					//all saved, now erase the sram
					no_sram_owner();
				}
			}
		}
	}
	compressed_save = NULL;
	current_save_file = NULL;
	return 1;
}

//make new saved sram (using XGB_SRAM contents)
//this is to ensure that we have all info for this rom and can save it even after this rom is removed
//returns 1, or if it doesn't fit minus the entry's size (the room the delete menu asks for)
//key: not 0 for a game whose ROM is not here: it finds its save again by it
static int save_new_entry(u8 *SRAM_SOURCE, u32 key)
{
	lzo_uint compressedsize;
	int sramsize=0;
	if (g_sramsize==1) sramsize=0x2000;			//8KB
	else if (g_sramsize==2) sramsize=0x2000;	//8KB
	else if (g_sramsize==3) sramsize=0x8000;	//32KB
	else if (g_sramsize==4) sramsize=0x8000;	//32KB
	else if (g_sramsize==5) sramsize=512;		//512 b
	if (SRAM_SOURCE != XGB_SRAM)
	{
		breakpoint();
		//if we are saving from MEM_SRAM instead of XGB_SRAM: the live area's size
		sramsize = (sram_live32 && SRAM_SOURCE == MEM_SRAM+LIVE32_START) ? 0x8000 : 0x2000;
	}
	if (sram_copy == NULL)
	{
		getsram();
	}
	lzo_workspace = sram_copy + 0xE000;
	compressed_save = lzo_workspace + 0x10000;
	current_save_file = (stateheader*) compressed_save;
	
	memset32(lzo_workspace, 0, 0x10000);	//(always the same size: as much is asked for as it takes)
	lzo1x_1_compress(SRAM_SOURCE,sramsize,compressed_save+sizeof(stateheader),&compressedsize,lzo_workspace);	//workspace needs to be 64k
	current_save_file->size=(compressedsize+sizeof(stateheader)+3)&~3;	//size of compressed state+header, word aligned
	current_save_file->type=SRAMSAVE;
	current_save_file->uncompressed_size=sramsize;	//size of compressed state
	current_save_file->framecount=frametotal;
	menu_stack(entry_game, 0);
	//(no cleanup_ewram yet: what it clears may lie in the new entry, from its 6.3rd KB on)
	if (key)
	{
		current_save_file->checksum = key;
		memset(current_save_file->title, 0, sizeof(current_save_file->title));
		current_save_file->title[0] = '?';
	}
	rtc_rec_add(current_save_file, 0);
	int result = updatestates(65536,0,SRAMSAVE) ? 1 : -current_save_file->size;
	cleanup_ewram();
	
	lzo_workspace = NULL;
	compressed_save = NULL;
	current_save_file = NULL;
	return result;
}

int save_new_sram(u8 *SRAM_SOURCE)
{
	return save_new_entry(SRAM_SOURCE, 0);
}

//Clock menu (rtc.c known_start_set): n bytes of cart RAM at off were changed in the menu. Written
//through to the live copy in GBA SRAM where this game owns it, as the game's own writes are, else
//into its packed save (repack_this_sram).
void cartram_menu_store(int off, int n)
{
	if (sram_owner != 0 && sram_owner == checksum_this())
	{
		bytecopy(MEM_SRAM + (sram_live32 ? LIVE32_START : save_start) + off, (u8*)XGB_SRAM + off, n);
	}
	else
	{
		repack_this_sram();
	}
}

//Clock menu (tama5.c, whose clock lives in cart RAM): the menu packed the cart RAM when it opened
//(backup_gb_sram) and unpacks it when it closes (get_saved_sram), so a change made in the menu goes
//into this game's packed save. Returns 0 if it could not be written.
static int repack_run(u32 unused)
{
	stateheader *sh;
	lzo_uint compressedsize;
	u32 chk;
	(void)unused;
	int i, ok, size = (g_sramsize == 3 || g_sramsize == 4) ? 0x8000 : 0x2000;	//(as backup_gb_sram from the live copy)
	if (!using_flashcart() || romstart == NULL)
	{
		return 1;
	}
	if (sram_copy == NULL)
	{
		getsram();
	}
	chk = checksum_this();
	i = findgame(SRAMSAVE, &sh);
	if (i < 0)
	{
		return save_new_sram(XGB_SRAM) > 0;
	}
	lzo_workspace = sram_copy + 0xE000;
	compressed_save = lzo_workspace + 0x10000;
	current_save_file = (stateheader*)compressed_save;
	memcpy(compressed_save, sh, sizeof(stateheader));
	lzo1x_1_compress(XGB_SRAM, size, compressed_save + sizeof(stateheader), &compressedsize, lzo_workspace);
	lzo_workspace = NULL;
	{
		const stateheader *old = sh;
		sh = current_save_file;
		sh->size = (compressedsize + sizeof(stateheader) + 3) & ~3;
		sh->checksum = chk;
		sh->uncompressed_size = size;
		rtc_rec_add(sh, old);
	}
	ok = updatestates(i, 0, SRAMSAVE);
	cleanup_ewram();
	compressed_save = NULL;
	current_save_file = NULL;
	return ok;
}

int repack_this_sram(void)
{
	extern u8 LOAD_STACK[];
	int ok;
	if ((u32)__builtin_frame_address(0) < 0x3000000)
	{
		return repack_run(0);
	}
	bgp_reset();	//(as loadstate2)
	ok = on_stack(repack_run, LOAD_STACK, 0);
	bgp_reset();
	return ok;
}

int get_saved_sram(void)
{
	//returns:
	// 0 - game doesn't use SRAM
	// 1 - successfully loaded
	// 2 - file not found
	
	int j;
	int retval, packed=1;
	configdata *cfg;
	stateheader *sh;
	lzo_uint statesize;

	sram_unpacked &= 1;
	autosave_early = autosave_is_early() ? 18 : autosave_is_hack();
	if(!using_flashcart())
	{
		return 0;
	}
	if (doNotLoadSram)
	{
		return 0;
	}

	if(g_cartflags&MBC_SAV)
	{	//if rom uses SRAM
		if (sram_live32 && !(sram_unpacked && sram_owner == checksum_this()))
		{
			backup_gb_sram(0);	//pack a live 32KB cart RAM before anything replaces it
		}
		rtc_recs_sync();
		if (sram_unpacked && sram_owner == checksum_this())	//no room for it: what the game saved last is only
		{								//in the live copy, the packed one is older
			if (sram_live32)
			{
				bytecopy(XGB_SRAM, MEM_SRAM + LIVE32_START, 0x8000);
				set_sram_writer(1);
			}
			else
			{
				bytecopy(XGB_SRAM, MEM_SRAM + save_start, 0x2000);
			}
			return 1;
		}
		findstate(0,CONFIGSAVE,(stateheader**)&cfg);	//find config
		j=findgame(SRAMSAVE,&sh);	//see if packed SRAM exists
		
		//probably shouldn't do this
/*
		if(i>=0) if(chk==cfg->sram_checksum) {	//SRAM is already ours
			bytecopy(XGB_SRAM,MEM_SRAM+save_start,0x2000);
			if(j<0) save_new_sram();	//save it if we need to
			return;
		}
		*/
//		flush_end_sram();
		
		if(j>=0 && sh->size >= sizeof(stateheader)) {//packed SRAM exists: unpack into XGB_SRAM (bounds-checked)
			const u8 *rec = rtc_rec(sh);
			if (rec)
			{
				rtc_from_save(rec);	//its clock setting, if the config's slots hold other games
			}
			statesize=sh->size-sizeof(stateheader);
			/*
			#if LITTLESOUNDDJ
			if (g_sramsize!=4)
			{
				lzo1x_decompress((u8*)(sh+1),statesize,XGB_SRAM,&statesize,NULL);
			}
			else
			{
				lzo1x_decompress((u8*)(sh+1),statesize,buffer2,&statesize,NULL);
				memcpy(M3_SRAM_BUFFER,buffer2,0x20000);
			}
			#else
			*/
			packed=unpack((u8*)(sh+1), statesize, XGB_SRAM, 0x8000)!=0;
			if (!packed)
			{
				save_new_sram(XGB_SRAM);
				retval=2;
				goto sram_packed_done;
			}
			//#endif
			retval=1;
		} else { //pack new sram and save it.
			packed=save_new_sram(XGB_SRAM)>0;
			retval=2;
		}
		
	sram_packed_done:
		//32KB: kept live at LIVE32_START if possible, otherwise only packed (from the menu)
		if (g_sramsize==3 && take_live32())
		{
		}
		else if (g_sramsize==3 || g_sramsize==4)
		{
			no_sram_owner();
			auto_save_writer();
			autosave_unknown();
			if (packed)
			{
				autosave_note();
			}
		}
		else
		{
			//otherwise, use the sram saving system
			if (sram_owner)
			{
				sram_owner = 0;	//(nobody's while it is written: switched off, the packed one counts)
				writeconfig();
			}
			bytecopy(MEM_SRAM+save_start,XGB_SRAM,0x2000);
			register_sram_owner();//register new sram owner
		}
		return retval;
	}
	else
	{
		return 0;
	}
}

void register_sram_owner()
{
	sram_owner=checksum_this();
	if (!store_config() && !rom_preview)
	{
		owner_room();
	}
}

//no config and no room for one: the delete menu. Left without making room the game is played without its cart RAM
//being kept, unless room is made in Satoru's menu, which writes the config when it closes
static void owner_room(void)
{
	writeerror();
	deletemenu(0);	//(drawstates counts the config's room)
	store_config();
}

void no_sram_owner()
{
	sram_unpacked = 0;
	release_live32();
	sram_owner=0;
	writeconfig();
	flush_end_sram();
}

//packed: the state's cart RAM is in the game's entry already (state_sram)
void setup_sram_after_loadstate(int packed) {
	if (packed)
	{
		sram_unpacked = 0;
		cleanup_ewram();
	}
	if (mbc30_raw)
	{
		return;	//no Satoru saves next to MBC30 cart RAM
	}
//need to check this
	int i;
	configdata *cfg;

	if(g_cartflags&MBC_SAV) {	//if rom uses SRAM
		if (!packed)
		{
			backup_gb_sram(3);	//whoever's cart RAM is live, this game's too: packed before that is written over
		}
		
		//The live copy may be all there is of what the game has saved: the state's cart RAM is packed first, and that
		//counts while the live copy is written
		if (g_sramsize != 3 && g_sramsize != 4)	//8KB or less, including MBC2 (5)
		{
			//For 8KB size or less:
			if ((packed || repack_this_sram()) && sram_owner)
			{
				sram_owner = 0;
				writeconfig();
			}
			bytecopy(MEM_SRAM+save_start,XGB_SRAM,0x2000);		//copy gb sram to real sram
			register_sram_owner();//register new sram owner
		}
		else
		{
			//otherwise rewrite the SRAM to the save file immediately
			packed = packed || (sram_live32 && backup_gb_sram(2));
			no_sram_owner();
			i=findgame(SRAMSAVE,(stateheader**)&cfg);	//does packed SRAM for this rom exist?
			if(i<0)						//if not, create it
				save_new_sram(XGB_SRAM);
			else if (!packed)
				backup_gb_sram(1);
			if (g_sramsize == 3)
			{
				if (!take_live32())	//a quick load returns to the game without the menu loop
				{
					auto_save_writer();
				}
			}
		}
	}
}

//The keys of the ROMs on the cart (checksum_romnum, checksum_romnum_old) for the save menus, worked
//out once and kept in the LZO workspace (sram_copy + 0x10000, past a 64KB save's copy and the config
//that writeconfig builds at + 0xE000): [0] roms, [1] a hash of the rest, then the key and the older key of
//each ROM. Compressing or loading a state runs over it; the hash then no longer fits and the keys are worked
//out again. In the save menu the state to be stored is there (savestate2), and the keys go behind it: up to
//v1.20 they ran over it, and the entry picked was lost with all behind it. 0: no room for them.
static u32 rom_keys_hash(const u32 *k)
{
	u32 h = (u32)textstart ^ k[0];
	int i;
	for (i = 0; i < 2 * roms; i++)
	{
		h = (h << 5 | h >> 27) ^ k[2 + i];
	}
	return h;
}

extern u8 QUICKHACK_STATE[];	//equates.h
static int rom_keys_fill(u32 at)	//(menu_stack: where a ROM ends goes deep, and it is most of the time of a long list)
{
	u32 *k = (u32*)at;
	u8 *p = findrom2(0);
	int i;
	k[0] = roms;
	for (i = 0; i < roms; i++, p = findrom2_next(p))
	{
		u32 old = checksum_rom2_old(p);
#if USETRIM
		const u8 *page0 = *(u32*)p == TRIM ? p + ((u32*)p)[2] : p;	//findrom
#else
		const u8 *page0 = p;
#endif
		k[2 + 2 * i] = old ^ header_mix(page0);	//checksum_romnum
		k[3 + 2 * i] = old;
	}
	k[1] = rom_keys_hash(k);
	return 0;
}

static const u32 *rom_keys(void)
{
	u32 *k;
	if (sram_copy == NULL)
	{
		getsram();
	}
	k = (u32*)(sram_copy + 0x10000);
	if ((void*)current_save_file == (void*)k)
	{
		k += current_save_file->size / 4;
	}
	if ((u8*)(k + 2 + 2 * roms) > QUICKHACK_STATE - 16)	//(and HDMA_ROMMAP below it: in use while a game runs)
	{
		return 0;
	}
	if (k[0] != (u32)roms || k[1] != rom_keys_hash(k))
	{
		menu_stack(rom_keys_fill, (u32)k);
	}
	return k + 2;
}

//returns a rom number, or -1 (sum: a key, or an older version's key)
int find_rom_number_by_checksum(u32 sum)
{
	int i;
	for (i=0;i<roms;i++)
	{
		if(sum==checksum_romnum(i))
			return i;
	}
	for (i=0;i<roms;i++)
	{
		if(sum==checksum_romnum_old(i))
			return i;
	}
	return -1;
}

//the ROM of an entry, or -1: an older version's entry (keyed by checksum_romnum_old) by its title too,
//else by its key alone (keys: rom_keys)
static int rom_of_entry(const stateheader *sh, const u32 *keys)
{
	int i;
	if (!keys)
	{
		return -1;
	}
	for (i=0;i<roms;i++)
	{
		if(sh->checksum==keys[2*i])
			return i;
	}
	for (i=0;i<roms;i++)
	{
		if(sh->checksum==keys[2*i+1] && !strncmp(sh->title, (const char*)findrom(i) + 0x134, 15))
			return i;
	}
	for (i=0;i<roms;i++)
	{
		if(sh->checksum==keys[2*i+1])
			return i;
	}
	return -1;
}

int find_rom_of_entry(const stateheader *sh)
{
	return rom_of_entry(sh, rom_keys());
}


void loadstatemenu() {
	stateheader *sh;
	if (mbc30_raw)
	{
		no_states();
		return;
	}
	u32 key;
	int i;
	int offset=0;
	int menuitems;
	
	SAVE_FORBIDDEN;

	getsram();

	selected=0;
	sh=drawstates(LOADMENU,&menuitems,&offset,0);	//(always one item: the quick load line)

	scrolll(0);
	do {
		key=getmenuinput(menuitems);
		if(selected==menuitems-1) {		//the quick load line: A switches it, and the menu stays
			if(key&A_BTN) {
				g_satoru_border^=QUICKKEY_BIT(1);
				writeconfig();
				getsram();
				key=(key&~A_BTN)|SELECT;	//(drawn again below)
			} else {
				key&=~SELECT;
			}
		} else if(key&(A_BTN)) {
			i=find_rom_of_entry(sh);
			if(i>=0) {
				if ((autostate & LOAD_UNASKED) || load_sure(i, sh, i == romnum && !rom_preview, 0))
				{
					loadstate2(i,sh);
				}
				else
				{
					key = (key & ~A_BTN) | SELECT;	//(back in the list: drawn again below)
				}
				sgb_attr_now();
			} else {
				cls(2);
				drawtext(32+9,LANG->romnotfound,0);
				for(i=0;i<60;i++)	//(1 second wait)
					waitframe();
			}
		} else if(key&SELECT && ask_entry(selected, STATESAVE, DELETE_IT)) {
			updatestates(selected,1,STATESAVE);	//(the cursor stays: on the next entry, or the quick load line)
		}
		if(key&(SELECT+UP+DOWN+LEFT+RIGHT))
			sh=drawstates(LOADMENU,&menuitems,&offset,0);
	} while(menuitems && !(key&(L_BTN+R_BTN+A_BTN+B_BTN)));
	drawui1();
	scrollr(0);
}

const configdata configtemplate={
	sizeof(configdata),
	CONFIGSAVE,
	0,0,0,0,0,0,
	"CFG"
};

void writeconfig()
{
	store_config();
}

//returns 0 if there is no config and no room for one: then nothing says whose the live cart RAM is, and the next
//start took the game's older packed one, or gave it to another game
static int store_config(void)
{
	if (sram_copy == NULL)
	{
		getsram();
	}
	configdata *cfg, *old = NULL;
	int i,j,ok=1;

	if(!using_flashcart())
		return 1;
	
	compressed_save = sram_copy + 0xE000;
	current_save_file = (stateheader*)compressed_save;
	
	i=findstate(0,CONFIGSAVE,(stateheader**)&cfg);
	if(i<0) {//make new config
		memcpy(compressed_save,&configtemplate,sizeof(configdata));
		cfg=(configdata*)current_save_file;
	} else if(cfg->size<sizeof(configdata)) {	//older, smaller config: rewritten at the full size
		memcpy(compressed_save,&configtemplate,sizeof(configdata));
		if (cfg->size >= 4) memcpy(compressed_save+4,(u8*)cfg+4,cfg->size-4);
		old=cfg;
		cfg=(configdata*)current_save_file;
		i=-2;
	}
//	cfg->bordercolor=bcolor;					//store current border type
	cfg->palettebank=palettebank;				//store current DMG palette
	note_game_palette(cfg);
	j = stime & 0x3;							//store current autosleep time
//	j |= (gbadetect & 0x1)<<3;					//store current gbadetect setting
	j |= (request_gb_type & 0x3)<<2;			//store current request_gb_type setting
	j |= (autostate & 0x1)<<4;					//store current autostate setting
	j |= (gammavalue & 0x7)<<5;					//store current gamma setting
	cfg->misc = j;
	cfg->display = (colorcorrect != 0) | QUICKKEY_ON(0) << 1 | (language << 2) | ((stretchmode != 0) << 5) | ((stretchmode == 2) << 6) | ((stretchmode == 3) << 7);	//store GBC colour, screen (bit 5 full, bit 6 4:3, bit 7 10:9; bit 1 was stretched) and menu language settings
	cfg->sram_checksum=sram_owner;
	cfg->live_sram=sram_live32;
	cfg->reserved4[3] = (autostate >> 1 & 1) | (autostate & LOAD_UNASKED) >> 1 | BORDER_NOW << 3;	//(behind "CFG", 0 in older saves; the Xmas Edition also sets bit 1) no auto save (ui.h AUTOSAVE_OFF); bit 2: LOAD_UNASKED; bits 3 and 4: which Satoru border (ui.h BORDER_NOW)
	memcpy(cfg->reserved4 + 4, rtc_slots, RTC_SLOTS_SIZE);	//MBC3 clock settings (rtc.c)
	cfg->reserved4[4 + RTC_SLOTS_SIZE] = fs_rate | white_seen << 6 | (joycfg & 0x800) >> 4;	//full screen frame rate (0 in older saves: auto); bit 6: white_seen (ui.h); bit 7: the menu opens with L+Select, not L+R (ui.c menukeyset)
	cfg->reserved4[5 + RTC_SLOTS_SIZE] = fs_linepal_off | (rtc & 2) | (g_satoru_border & 1) << 2 | (g_satoru_border & 0xF8);	//bit 0: full screen per-line palettes (0: on), bit 1: GBA clock not used (main.c rtc), bit 2: Satoru border, bits 3-6: menu design (ui.c)
	if(i<0) {	//create new config (or replace an older, smaller one)
		ok=updatestates(0,0,CONFIGSAVE);
		if(!ok && old) {	//no room for the full size: what the old one has room for, sram_checksum and live_sram are in it
			memcpy((u8*)old+4,(u8*)cfg+4,old->size-4);
			list_patch((u8*)old-sram_copy,old->size);
			ok=1;
		}
	} else {		//config already exists, update sram directly (faster)
		list_patch((u8*)cfg-sram_copy,sizeof(configdata));
	}
	
	compressed_save = NULL;
	current_save_file = NULL;
	return ok;
}

//The cheats switched on, kept per game (cheats.c cheat_remember) behind the config's own fields: the
//entry is longer than configdata then, by up to CFG_CHEATS_MAX bytes, and only once a cheat was
//switched on. Older versions read and write the fields they know and leave the rest. For each game,
//the last changed first: its key (checksum_this, 4 bytes), a count, and as many times 4 bytes; a
//key 0 or the entry's end ends it. No room for all: the games changed longest ago go.
int config_cheats_load(u8 *rec, int max)	//this game's: their number (straight from GBA SRAM)
{
	const u8 *p, *end;
	u32 sum = 0;
	if (!using_flashcart() || (p = cfg_find(MEM_SRAM, save_start)) == NULL)
	{
		return 0;
	}
	end = p + (p[0] | p[1] << 8);
	for (p += sizeof(configdata); p + 5 <= end && get32le(p); p += 5 + 4 * p[4])
	{
		int i, n = p[4];
		if (p + 5 + 4 * n > end)
		{
			return 0;
		}
		if (!sum)		//(only now: with no cheats kept, no game starts later for it)
		{
			sum = checksum_this();
		}
		if (get32le(p) == sum)
		{
			if (n > max)
			{
				n = max;
			}
			for (i = 0; i < 4 * n; i++)
			{
				rec[i] = p[5 + i];
			}
			return n;
		}
	}
	return 0;
}

int config_cheats_store(u32 sum, const u8 *rec, int n)	//(n 0: none). 0: no room in GBA SRAM, nothing changed
{
	configdata *cfg;
	const u8 *p, *end;
	u8 *d, *start;
	int ok;
	if (!using_flashcart())
	{
		return 1;	//(no saves here: they last until the game is left)
	}
	writeconfig();		//the config at the current size
	if (findstate(0, CONFIGSAVE, (stateheader**)&cfg) < 0 || cfg->size < sizeof(configdata))
	{
		return 0;
	}
	compressed_save = sram_copy + 0xE000;
	current_save_file = (stateheader*)compressed_save;
	memcpy(compressed_save, cfg, sizeof(configdata));
	d = start = compressed_save + sizeof(configdata);
	if (n)
	{
		memcpy(d, &sum, 4);
		d[4] = n;
		memcpy(d + 5, rec, 4 * n);
		d += 5 + 4 * n;
	}
	end = (u8*)cfg + cfg->size;
	for (p = (u8*)cfg + sizeof(configdata); p + 5 <= end && get32le(p); p += 5 + 4 * p[4])
	{
		int len = 5 + 4 * p[4];
		if (p + len > end)
		{
			break;
		}
		if (get32le(p) != sum && d + len <= start + CFG_CHEATS_MAX)
		{
			memcpy(d, p, len);
			d += len;
		}
	}
	while ((d - start) & 3)
	{
		*d++ = 0;
	}
	current_save_file->size = d - compressed_save;
	ok = updatestates(0, 0, CONFIGSAVE);
	compressed_save = NULL;
	current_save_file = NULL;
	return ok;
}

void readconfig() {
	int i;
	configdata *cfg;
	if(!using_flashcart())
		return;

	i=findstate(0,CONFIGSAVE,(stateheader**)&cfg);
	if(i>=0) {
//		bcolor=cfg->bordercolor;
		palettebank=cfg->palettebank;
		if (palettebank < 0 || palettebank >= palette_count()) palettebank = 0;
		i = cfg->misc;
		stime = i & 0x3;						//restore current autosleep time
//		gbadetect = (i & 0x08)>>3;				//restore current gbadetect setting
		request_gb_type = (i & 0x0C)>>2;		//restore current request_gb_type setting
		autostate = (i & 0x10)>>4 | (cfg->reserved4[3] & 1) << 1 | (cfg->reserved4[3] & 4) << 1;	//restore current autostate setting, and the auto save's
		gammavalue = (i & 0xE0)>>5;				//restore current gamma setting
		if (gammavalue > 4) gammavalue = 4;	//brightxt[] has 5 entries
		colorcorrect = cfg->display & 1;		//restore GBC colour setting (1: redo all)
		stretchmode = !(cfg->display & 0x20) ? 0 : (cfg->display & 0x80) ? 3 : 1 + ((cfg->display >> 6) & 1);	//restore screen setting (stretched, gone: normal; older builds read 10:9 as full)
		language = (cfg->display >> 2) & 7;	//restore menu language (lang.c)
		if (language >= LANG_COUNT) language = 0;
		memcpy(rtc_slots, cfg->reserved4 + 4, RTC_SLOTS_SIZE);	//MBC3 clock settings (rtc.c)
		fs_rate = cfg->reserved4[4 + RTC_SLOTS_SIZE] & 0x3F;	//full screen frame rate
		rtc = (rtc & ~4) | (cfg->reserved4[4 + RTC_SLOTS_SIZE] >> 4 & 4);	//white_seen (ui.h)
		if (fs_rate > 4) fs_rate = 0;
		joycfg = (joycfg & ~0x800) | (cfg->reserved4[4 + RTC_SLOTS_SIZE] & 0x80) << 4;	//the menu opens with L+Select (0, as in older saves: L+R)
		fs_linepal_off = cfg->reserved4[5 + RTC_SLOTS_SIZE] & 1;
		rtc = (rtc & 5) | (cfg->reserved4[5 + RTC_SLOTS_SIZE] & 2) | (cfg->reserved4[3] & 0x18) << 1;	//GBA clock switched off (rtc.c rtc_present), which Satoru border (ui.h BORDER_NOW)
		g_satoru_border = (g_satoru_border & 2) | ((cfg->reserved4[5 + RTC_SLOTS_SIZE] >> 2) & 1) | (cfg->reserved4[5 + RTC_SLOTS_SIZE] & 0xF8) | (cfg->display & 2) << 1;	//(bit 7, and display bit 1: the quick load and quick save keys, ui.h QUICKKEY_ON)	//and the menu design (ui.c design_colours: one it does not have is 0)
		sram_owner=cfg->sram_checksum;
	}
}
/*
void clean_gb_sram() {
	int i;
	u8 *gb_sram_ptr = MEM_SRAM+save_start;
	configdata *cfg;

	if(!using_flashcart())
		return;

	for(i=0;i<0x2000;i++) *gb_sram_ptr++ = 0;

	i=findstate(0,CONFIGSAVE,(stateheader**)&cfg);
	if(i<0) {//make new config
		memcpy(buffer3,&configtemplate,sizeof(configdata));
		cfg=(configdata*)buffer3;
	}
	cfg->bordercolor=bcolor;					//store current border type
	cfg->palettebank=palettebank;				//store current DMG palette
	cfg->misc = stime & 0x3;					//store current autosleep time
	cfg->misc |= (autostate & 0x1)<<4;			//store current autostate setting
	cfg->sram_checksum=0;						// we don't want to save the empty sram
	if(i<0) {	//create new config
		updatestates(0,0,CONFIGSAVE);
	} else {		//config already exists, update sram directly (faster)
		bytecopy((u8*)cfg-buffer1+MEM_SRAM,(u8*)cfg,sizeof(configdata));
	}
}

*/

int savestate2(int level)	//level: SaveState
{
	//if successful, updates compressed_save and current_save_file
	bgp_reset();	//per-line palettes off before the EWRAM their state is in gets the data below
			//(the interrupts leave it alone once it is run over: lcd.s bgp_line7)
	sram_copy = NULL;
	lzo_workspace = ewram_start;
	uncompressed_save = ewram_start + 0x10000;
	
	//Save State - part 1, the system state excluding SRAM
	
	u8 *workspace = lzo_workspace;
	u8 *uncompressedState = uncompressed_save; //+ savestate_size_estimate * 17 / 16;
	
	if (ui_sound) REG_SGCNT0_L = ui_sound;	//the menu has NR50 and NR51 at 0: not into the state
	int coreSize;
	int stateSize = SaveState(uncompressedState, level, &coreSize);
	if (ui_sound) REG_SGCNT0_L = 0;
	if (stateSize == 0) //does not happen for now
	{
		goto fail;
	}
	
	compressed_save = uncompressed_save + stateSize;
	current_save_file = (stateheader*)compressed_save;
	
	u8 *out = compressed_save + sizeof(stateheader) + 8;
	lzo_uint compressedSize1;
	lzo1x_1_compress(uncompressedState, stateSize, out, &compressedSize1, workspace);
	u32 part1_size = ((compressedSize1 - 1) | 3) + 1;
	
	*((u32*)(out - 4)) = part1_size;
	stateSize = coreSize;	//(the SGB section past it: savestate.c)
	*((u32*)(out - 8)) = stateSize;
	
	int outSize = out + part1_size + 8 - compressed_save;
	
	//move save file to second buffer to try to not hit the RAM limit
	memcpy32(uncompressed_save, compressed_save, outSize);
	//update pointers
	out = out - (compressed_save - uncompressed_save);
	compressed_save = uncompressed_save;
	current_save_file = (stateheader*)compressed_save;
	uncompressed_save = NULL;
	
	//Part 2 - SRAM
	u8 *out2 = out + part1_size + 8;
	
	int sramSize = 0;
	if (g_sramsize == 0)
	{
		sramSize = 0;
	}
	else if (g_sramsize == 3)
	{
		sramSize = 0x8000;
	}
	else
	{
		sramSize = 0x2000;
	}
	
	int total_size = part1_size + 8 + sizeof(stateheader);
	
	if (sramSize > 0)
	{
		lzo_uint compressedSize2;
		int part2_size;

		lzo1x_1_compress(XGB_SRAM, sramSize, out2, &compressedSize2, workspace);
		part2_size = ((compressedSize2 - 1) | 3) + 1;

		/*
		if (sramMaxSize <= remainingSpace)
		{
			lzo1x_1_compress(XGB_SRAM, sramSize, out2, &compressedSize2, workspace);
			part2_size = ((compressedSize2 - 1) | 3) + 1;
		}
		else
		{
			lzo1x_1_compress(XGB_SRAM, sramSize, buffer2, &compressedSize2, workspace);
			part2_size = ((compressedSize2 - 1) | 3) + 1;
			//if compressed state is bigger than 64K, reject it
			if (total_size + part2_size + 8 >= 0x10000)
			{
				goto fail;
			}
			memcpy32(out2, buffer2, part2_size);
		}
		*/
		*((u32*)(out2 - 4)) = part2_size;
		*((u32*)(out2 - 8)) = sramSize;
		total_size += part2_size + 8;
	}
	
	//setup header:
	stateheader* sh = current_save_file;
	sh->size=total_size;	//size of compressed state+header, word aligned
	sh->type=STATESAVE;
	sh->uncompressed_size=stateSize + sramSize;	//size of compressed state
	sh->framecount=frametotal;
	sh->checksum=checksum_this();	//checksum
#if POGOSHELL
    if(pogoshell)
    {
		strcpy(sh->title,pogoshell_romname);
    }
    else
#endif
    {
		strncpy(sh->title,(char*)findrom(romnum)+0x134,15);
    }
	uncompressed_save = NULL;
	lzo_workspace = NULL;
	cleanup_ewram();
	return total_size;
fail:  //does not happen for now
	uncompressed_save = NULL;
	compressed_save = NULL;
	current_save_file = NULL;
	lzo_workspace = NULL;
	cleanup_ewram();
	return 0;
}

void cleanup_ewram()
{
	//save code may have used the EWRAM below the canary, where the per-line palette state is
	bgp_reset();
	autosave_unknown();
	{
		extern u32 tb_state[];
		tb_state[0] = 0;	//and the per-line register buffers: tobuffer (lcd.s) writes them again
	}
	{
		extern void ff41_cache_clear(void);
		ff41_cache_clear();	//the STAT polling loops seen (FF41_CACHE) may have been overwritten
	}
#if SPEEDHACKS_NEW
	if (!hacks_kept)
	{
		speedhack_reset();	//and what quickhackfinder knows of the game's wait loops (QUICKHACK_STATE)
	}
#endif
	{
		extern void cheat_stale(void);
		cheat_stale();		//and the ROM banks with Game Genie codes in them (GG_BANK: cheats.c)
	}

	//check EWRAM canaries and rebuild tables
	if (ewram_canary_1 != 0xDEADBEEF)
	{
		//NOTE: must update this if equates.h changes
		breakpoint();

		extern u8 vram_packets_dirty[];
		extern u8 vram_packets_registered_bank0[];
		extern u8 vram_packets_registered_bank1[];
		extern u8 vram_packets_incoming[];
		extern u8 RECENT_TILENUM[];
		extern u8 dirty_map_words[];
		extern u8 DIRTY_TILE_BITS[];
		
		//rebuild instant_pages
		make_instant_pages(romstart);
		//zero out vram_packets and stuff (for shantae)
		memset32(vram_packets_dirty, 0, 0xC4);
		memset32(vram_packets_registered_bank0, 0, 0xC0);
		memset32(vram_packets_registered_bank1, 0, 0xC0);
		memset32(vram_packets_incoming, 0, 0xC0);
		memset32(RECENT_TILENUM, 0, 0x80);
		memset32(dirty_map_words, -1, 0x40);
		memset32(DIRTY_TILE_BITS, -1, 0x30);
		ewram_canary_1 = 0xDEADBEEF;
	}
	if (ewram_canary_2 != 0xDEADBEEF)
	{
		breakpoint();
		
		extern u8 TEXTMEM[];
		
		memset32(TEXTMEM, 0x20202020, 0x278);
		//TODO: make up stuff for buffers and stuff
		
		ewram_canary_2 = 0xDEADBEEF;
	}
	if (colorcorrect)
	{
		colorcorrect = 1;	//COLOR_CACHE may have been overwritten: convert every colour again
	}
}

//LZO with its limits checked: a damaged entry ran over the memory behind dest, up to a crash. Returns the
//unpacked size, or 0. (An entry's data is padded: input left over is no error.)
static lzo_uint unpack(const u8 *src, u32 size, u8 *dest, u32 max)
{
	lzo_uint len = max;
	int r = lzo1x_decompress_safe(src, size, dest, &len, NULL);
	return r == LZO_E_OK || r == LZO_E_INPUT_NOT_CONSUMED ? len : 0;
}

//A state's two parts, each packed with LZO behind its sizes
typedef struct
{
	const u8 *state, *sram;
	u32 state_size, state_packed;
	u32 sram_size, sram_packed;	//0: no cart RAM
} state_parts;

static int parts_of_state(const stateheader *sh, state_parts *p)	//0: sizes that can not be
{
	const u32 *w = (const u32*)(sh + 1);
	u32 left = sh->size - sizeof(stateheader) - 8;
	p->state_size = w[0];
	p->state_packed = w[1];
	p->state = (const u8*)(w + 2);
	p->sram_size = p->sram_packed = 0;
	if (sh->size < sizeof(stateheader) + 8 || p->state_size > 0x10000 || (p->state_size & 3)
		|| p->state_packed > left || (p->state_packed & 3))
	{
		return 0;
	}
	left -= p->state_packed;
	if (left != 0)
	{
		w = (const u32*)(p->state + p->state_packed);
		p->sram_size = w[0];
		p->sram_packed = w[1];
		p->sram = (const u8*)(w + 2);
		return left >= 8 && p->sram_packed == left - 8 && p->sram_size != 0 && p->sram_size <= 0x8000 && !(p->sram_size & 3)
			&& p->sram_packed <= 0x8900 && !(p->sram_packed & 3);
	}
	return 1;
}

//Up to v1.26 a state had only the first 8KB of the cart RAM of a game with 128KB in its header (Chou Gals!, Mobile Golf): with
//the rest of another save that is none. The state goes without them, and the save on the cart stays. (For the running game)
static int half_cart_ram(const state_parts *p)
{
	return g_sramsize == 3 && p->sram_size && p->sram_size < 0x8000;
}

//The state's first part goes to uncompressed_save, and with load its cart RAM into the game's (2: loadcart has just loaded the
//game, without its save). Returns its size with the SGB sections, 0: one of the two is damaged
static __attribute__((noinline)) u32 state_unpack(const stateheader *sh, int load)
{
	state_parts p;
	lzo_uint size;
	uncompressed_save = sram_copy + 0xE000;
	if (!parts_of_state(sh, &p)
		|| (!load && p.sram_size && unpack(p.sram, p.sram_packed, uncompressed_save, 0x8000) != p.sram_size))
	{
		return 0;
	}
	size = unpack(p.state, p.state_packed, uncompressed_save, 0x10000);
	if (size < p.state_size || !StateIsWhole(uncompressed_save, p.state_size))
	{
		return 0;
	}
	if (load && !half_cart_ram(&p) && p.sram_size)
	{
		unpack(p.sram, p.sram_packed, XGB_SRAM, 0x8000);
	}
	else if (load == 2 && p.sram_size)
	{
		stateheader *entry;
		if (findgame(SRAMSAVE, &entry) >= 0)
		{
			unpack((const u8*)(entry + 1), entry->size - sizeof(stateheader), XGB_SRAM, 0x8000);
		}
	}
	return size;
}

static int state_find(const state_id *id, stateheader **state)	//others may have moved it, or it was deleted: 0
{
	int i;
	for (i = 0; FindStateByIndex(i, STATESAVE, state); i++)
	{
		if ((*state)->size == id->size && (*state)->framecount == id->framecount && (*state)->checksum == id->checksum)
		{
			return 1;
		}
	}
	return 0;
}

//The state's cart RAM into its game's packed save. 1: it is in, -1: not needed, else no room: so many bytes are wanted
static __attribute__((noinline)) int state_sram_put(int romNumber, const stateheader *sh)
{
	stateheader *old, *new;
	state_parts p;
	u32 key;
	int i, need;
	if (!parts_of_state(sh, &p))
	{
		return -1;
	}
	if (romNumber == romnum)
	{
		if (!(g_cartflags & MBC_SAV) || p.sram_size != (g_sramsize == 3 ? 0x8000 : 0x2000) || g_sramsize == 4)
		{
			return -1;
		}
		key = checksum_this();
		i = findgame(SRAMSAVE, &old);
	}
	else
	{
		const u32 *keys = rom_keys();
		for (i = 0; FindStateByIndex(i, SRAMSAVE, &old) && rom_of_entry(old, keys) != romNumber; i++);
		if (!FindStateByIndex(i, SRAMSAVE, &old) || old->uncompressed_size > p.sram_size)
		{
			return -1;
		}
		key = keys[2 * romNumber];
	}
	compressed_save = sram_copy + 0xE000 + 0x10000;	//(as backup_gb_sram)
	new = current_save_file = (stateheader*)compressed_save;
	if (i < 0)
	{
		old = NULL;
	}
	*new = old ? *old : *sh;
	new->type = SRAMSAVE;
	new->size = sizeof(stateheader) + p.sram_packed;
	new->checksum = key;
	new->uncompressed_size = p.sram_size;
	memcpy(new + 1, p.sram, p.sram_packed);
	rtc_rec_add(new, old);
	need = new->size - (old ? old->size : 0);
	if (old ? update_cart_ram(i) : updatestates(65536, 0, SRAMSAVE))
	{
		need = 1;
	}
	else if (LIST_MISSING(LIST_COPY))
	{
		need = LIST_MISSING(LIST_COPY);
	}
	cleanup_ewram();
	compressed_save = NULL;
	current_save_file = NULL;
	return need;
}

//Loading a state replaces the game's cart RAM. The state's goes into the packed save first, while the running game and its
//live copy are as they were: so there is a whole save whenever the power goes, and without room for it the state is not
//loaded. (It was written over the live copy all the same with 8KB, and switched off then the save was half of each.)
//Not for another ROM's game that has no save yet. *state: the state, which may move or be deleted meanwhile.
//1: it is in, -1: not needed, 0: do not load the state
static __attribute__((noinline)) int state_sram(int romNumber, stateheader **state)	//(no big frame: backup_gb_sram goes deep)
{
	state_id id = { (*state)->size, (*state)->framecount, (*state)->checksum };
	int result, left = 0, released = 0;
	if (romNumber != romnum)	//the live copy is another game's then: packed now
	{
		uncompressed_save = (u8*)*state;	//(state_kept)
		result = backup_gb_sram(5);
		uncompressed_save = NULL;
		if (!result)
		{
			return 0;
		}
	}
	for (;;)
	{
		if (!state_find(&id, state))
		{
			not_saved(LANG->notloaded, 0);
			break;
		}
		result = state_sram_put(romNumber, *state);
		if (result <= 1)
		{
			state_find(&id, state);
			return result;
		}
		if (sram_live32 && sram_owner == checksum_this() && backup_gb_sram(2))
		{
			released = 1;	//the game's 32KB live copy is packed, and has given its room free
			continue;
		}
		uncompressed_save = (u8*)*state;	//(state_kept)
		result = ask_for_room(result, &left, LANG->notloaded);
		uncompressed_save = NULL;
		if (!result)
		{
			break;
		}
	}
	if (released && !take_live32())
	{
		auto_save_writer();	//the game goes on
	}
	return 0;
}

static __attribute__((noinline)) int state_fits_cart(const stateheader *sh)	//cart RAM in the state if the running game has some
{
	state_parts p;
	return parts_of_state(sh, &p) && !p.sram_size == !g_sramsize;
}

static int loadstate2_run(u32 args)
{
	int romNumber = ((const u32*)args)[0];
	stateheader *sh = (stateheader*)((const u32*)args)[1];	//sh will be of inside sram_copy
	int packed, other = romNumber != romnum || _autoborderstate == 1;	//(the SGB border's dry run ends here, or the game would
										//start again a moment later)
	u32 bytesDecompressed;
	
	if (sram_copy == NULL)
	{
		getsram();
	}
	
	//both parts have to be whole before anything changes
	if ((romNumber == romnum && !state_fits_cart(sh)) || !state_unpack(sh, 0) || !(packed = state_sram(romNumber, &sh)))
	{
		uncompressed_save = NULL;
		cleanup_ewram();
		return 0;
	}
	
	if (other)
	{
		cheat_clear();	//they were the last game's: they wrote to this one's RAM and cart RAM
		//Don't load SRAM while loading state
		doNotLoadSram = true;
		//Do not switch to SGB mode (for initial border) while loading state
		int old_auto_border = auto_border;
		auto_border = 0;
		loadcart(romNumber, g_emuflags);
		//restore auto_border setting
		auto_border = old_auto_border;
		doNotLoadSram = false;
	}
	
	if (!state_fits_cart(sh) || !(bytesDecompressed = state_unpack(sh, 1 + other)))
	{
		uncompressed_save = NULL;
		cleanup_ewram();
		if (other)
		{
			cheat_restore();
		}
		return 0;
	}
	
	extern void cheat_stale(void);
	cheat_stale();		//it was unpacked over the ROM banks with Game Genie codes in them. (A game without a battery does not
				//come by cleanup_ewram from here on: it stood still or ran wild)
	u32 sound = ui_sound ? ui_sound : REG_SGCNT0_L;
	int result = LoadState(uncompressed_save, *(u32*)(sh + 1), bytesDecompressed);
	{
		u32 now = REG_SGCNT0_L;
		if (!(now & 0xFF00) && (*(vu16*)0x4000084 & 0x80))	//a state saved in the menu had NR51 0 up to v1.20:
			now |= (sound & 0xFF00) ? (sound & 0xFF00) : 0xFF00;	//as it was before, or both sides
		REG_SGCNT0_L = ui_sound ? 0 : now;
		if (ui_sound) ui_sound = now | 0x10000;		//(the menu puts it back when it closes)
	}
	
	uncompressed_save = NULL;
	
	
	if (result != 0)
	{
		return 0;
	}
	
	clock_frames(sh->framecount);
	frametotal=sh->framecount;		//restore global frame counter
	setup_sram_after_loadstate(packed > 0);	//handle sram packing
	if (other)
	{
		cheat_restore();	//the cheats switched on in this game the last time. Last of all: the copies of its
	}				//ROM banks are where the state was unpacked
	
	return sh->size;
}

//What the cart RAM of the Pokemon games has in bank 0 that is no save: the pictures they unpack ($A000-$A497; Gold, Silver, Crystal
//and what is made of it: $A000-$A5FF), and the windows under a menu (Gold and Silver, $B800-$BFFF). Otherwise all of it counts
static int cart_ram_same(const u8 *rom, const u8 *a, const u8 *b, u32 size)
{
	const char *title = (const char*)rom + 0x134;
	int windows = size == 0x8000 && rom_windows(rom);
	u32 from = size != 0x8000 ? 0 : rom_pictures(rom) ? 0x498 : windows || !strncmp(title, "PM_", 3) || !strncmp(title, "PKP", 3) ? 0x600 : 0;
	return !memcmp(a + from, b + from, (windows ? 0x1800 : size) - from) && (!windows || !memcmp(a + 0x2000, b + 0x2000, size - 0x2000));
}

static int cart_ram_entry(int rom, stateheader **entry)	//a ROM's packed cart RAM: 1, it is there
{
	const u32 *keys;
	int i;
	if (rom == romnum)
	{
		return findgame(SRAMSAVE, entry) >= 0;
	}
	keys = rom_keys();
	for (i = 0; FindStateByIndex(i, SRAMSAVE, entry); i++)
	{
		if (rom_of_entry(*entry, keys) == rom)
		{
			return 1;
		}
	}
	return 0;
}

//args: a ROM, a state of its game, and 1: the cart RAM of the running game as it is now, 0: what is on the cart (the game may have
//written to its own since it started). Is there a save, and another one than in the state? (Both are unpacked where menu_stack has its
//stack: this is on loadstate2's)
static int save_differs(u32 args)
{
	const u32 *w = (const u32*)args;
	u8 *a = sram_copy + 0xE000, *b = a + 0x8000;
	stateheader *entry;
	state_parts p;
	u32 size;
	if (!parts_of_state((const stateheader*)w[1], &p) || !p.sram_size || (w[0] == romnum && (!(g_cartflags & MBC_SAV) || half_cart_ram(&p))))
	{
		return 0;
	}
	if (w[2] || (w[0] == romnum && sram_unpacked && sram_owner == checksum_this()))	//(there was no room to pack the live copy: it is
	{										//the newer one, get_saved_sram)
		b = XGB_SRAM;
		size = p.sram_size;
	}
	else if (!cart_ram_entry(w[0], &entry) || !(size = unpack((const u8*)(entry + 1), entry->size - sizeof(stateheader), b, 0x8000)))
	{
		return 0;
	}
	return size <= p.sram_size && cart_ram_used(b, size) && unpack(p.sram, p.sram_packed, a, 0x8000) >= p.sram_size	//(<: half_cart_ram)
		&& (size != p.sram_size || !cart_ram_same(findrom(w[0]), a, b, size));
}

//A question over the running game, or at its start: it stands still, dark and without its sound. The answer
static __attribute__((noinline)) int ask_in_game(const question *q)
{
	extern int main_ui_selection;
	int load, dark = darkness, menu = main_ui_selection;
	u32 sound;
	sound = REG_SGCNT0_L;
	REG_SGCNT0_L = 0;	//(the game stands still, and a tone went on)
	setdarkness(16);
	if (menu < 0)
	{
		main_ui_selection = 0;	//(the lines' chips are glyphs that only Satoru's menu has)
	}
	getsram();
	load = menu_stack(ask_run, (u32)q);
	main_ui_selection = menu;
	if (menu < 0)
	{
		loadfont();
		cls(3);
	}
	setdarkness(dark);
	REG_SGCNT0_L = sound;
	if (!load)
	{
		cleanup_ewram();
	}
	return load;
}

//A state replaces the game's save, and what the player has saved in the game since he made it was gone without a word when the GBA
//was switched on ("Autoload state"), or with R+Start and in the menu: if it is not the same he is asked. 1: load the state.
//rom, running: as save_differs. slide: as in question
static __attribute__((noinline)) int load_sure(int rom, const stateheader *sh, int running, int slide)
{
	extern u8 LOAD_STACK[];
	const char *const *text = LANG->othersave;
	question q = { { text[0], text[1], text[2], text[3] }, text[4], text[5], slide };
	u32 args[3] = { rom, (u32)sh, running };
	int load;
	bgp_reset();	//(as loadstate2)
	load = !on_stack(save_differs, LOAD_STACK, (u32)args);
	bgp_reset();
	if (load)
	{
		return 1;
	}
	return ask_in_game(&q);
}

//From the menu the stack in IWRAM is too short for this: the running game's cart RAM is packed, the player may be asked for
//room, and an interrupt can come at any time. It ran into CHR_DECODE. The tables of the per-line sprites are not needed
//meanwhile, and are not in the way of what is packed and unpacked here (LOAD_STACK, lcd.s)
int loadstate2(int romNumber, stateheader *sh)
{
	extern u8 LOAD_STACK[];
	u32 args[2] = { romNumber, (u32)sh };
	int size;
	bgp_reset();
	size = on_stack(loadstate2_run, LOAD_STACK, (u32)args);
	bgp_reset();	//(in full screen its back buffer goes that far: every line is drawn again)
	return size;
}




#endif



#include "includes.h"

//findstate() only sets its out-pointer when it returns >=0, and callers check that;
//initializing the pointers instead changes the generated code
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"

void cleanup_ewram();
int FindStateByIndex(int index, int type, stateheader **stateptr);

extern int SaveState(u8 *dest);
extern int LoadState(u8 *source, int maxLength);

int loadstate2(int romNumber, stateheader *sh);
int savestate2(void);

#if !CARTSRAM
#if !MOVIEPLAYER
int repack_this_sram(void) { return 1; }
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
EWRAM_BSS u8 sram_live32;
extern u8 mbc30_raw;	//below: MBC30 cart RAM is GBA SRAM, Satoru saves off
EWRAM_BSS u8 sram_dirty_flag;	//Auto save: set by sram_W4, checked when the game disables cart RAM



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

EWRAM_BSS u8 doNotLoadSram;	//(a byte: rom_preview shares its word)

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
void setup_sram_after_loadstate(void);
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
		if(!(sramCopy32[0] == STATEID || sramCopy32[0] == STATEID2)) //valid gba save ram data?
		{
			sramCopy32[0] = STATEID;	//nope.  initialize
			sramCopy32[1] = 0;
		}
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
//compilation, not Pogoshell), 64KB of writable SRAM, and no other game's Satoru saves in it. Then
//Satoru's own save system stays off (using_flashcart() is 0, and every writer to GBA SRAM checks
//mbc30_raw as well): no config, saved states or packed saves. The GBA save is the plain cart RAM.
EWRAM_BSS u8 mbc30_raw;
EWRAM_BSS u8 rom_preview;	//the ROM menu runs the game under its cursor (main.c rommenu): no auto save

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

static int sram_has_other_games(u32 chk, u32 old)	//a Satoru save in GBA SRAM with another game's entries?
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
		u32 sum = sram[off + 12] | sram[off + 13] << 8 | sram[off + 14] << 16 | sram[off + 15] << 24;
		if (size == 0)
		{
			return 0;
		}
		if (size < sizeof(stateheader) || (type != STATESAVE && type != SRAMSAVE && type != CONFIGSAVE))
		{
			return 1;	//not understood: leave it alone
		}
		if (type != CONFIGSAVE && sum != chk && sum != old)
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
	if (!sram_is_64k() || sram_has_other_games(checksum_mem(romstart), checksum_mem_old(romstart)))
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

void auto_save_sram_hook(void)	//from RamEnable (mappers.s), only with sram_dirty_flag set
{
	if (rom_preview)
	{
		return;	//the flag stays: packed if the game is chosen (sram_preview_end)
	}
	sram_dirty_flag = 0;
	if (g_sramsize != 3 || sram_live32 || !using_flashcart())
	{
		return;	//written through already: packing now would release the live area
	}
	backup_gb_sram(1);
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
	bytecopy((u8*)cfg - sram_copy + MEM_SRAM, (u8*)cfg, sizeof(configdata));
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
		bytecopy(p, rtc_slots, RTC_SLOTS_SIZE);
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
	
	u8* end = (u8*)INSTANT_PAGES[1];
	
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

void writeerror() {
	int i;
	cls_secondary();
	
	drawtext_secondary(9,LANG->writeerr,0);
	drawtext_secondary(10,LANG->deletesaves,0);
	
	scrolll(0);
	
	for(i=90;i;--i)
	{
		waitframe();
	}
	scrollr(0);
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

//(sram_copy=copy of GBA SRAM, current_save_file=new data)
//overwrite:  index=state#, erase=0
//new:  index=big number (anything >=total saves), erase=0
//erase:  index=state#, erase=1
//returns TRUE if successful
//IMPORTANT!!! totalstatesize is assumed to be current
//need to check this
int updatestates(int index,int erase,int type)
{
	if (mbc30_raw)
	{
		return 0;	//GBA SRAM is the MBC30 game's cart RAM
	}
	if (sram_copy == NULL)
	{
		getsram();
	}
	
	stateheader *newdata = current_save_file;
	stateheader *foundState;
	
	int stateFound = FindStateByIndex(index, type, &foundState);
	int oldSize = 0;
	int newSize;
	if (erase || newdata == NULL)
	{
		newSize = 0;
	}
	else
	{
		newSize = newdata->size;
	}
	
	u8 *saveEnd = sram_copy + 4 + totalstatesize;
	u8 *dest;
	
	if (stateFound)
	{
		dest = (u8*)foundState;
		oldSize = foundState->size;
	}
	else
	{
		dest = saveEnd;
	}
	
	u8 *newSaveEnd = saveEnd + newSize - oldSize;
	
	//out of memory?
	if (newSaveEnd - sram_copy + 8 > save_start)
	{
		return 0;
	}
	
	u8 *src = dest + oldSize;
	u8 *copySrc = src;
	u8 *copyDest = dest + newSize;
	int copyCount = saveEnd - src;
	if (copyCount > 0 && copyDest != copySrc)
	{
		memmove(copyDest, copySrc, copyCount);
	}
	if (newSize > 0)
	{
		memcpy32(dest, (void*)newdata, newSize);
	}
	
	u32 *terminator = (u32*)newSaveEnd;
	terminator[0] = 0;
	terminator[1] = 0xFFFFFFFF;
	
	totalstatesize = newSaveEnd - sram_copy;
	rtc_into_copy(totalstatesize + 8);
	bytecopy(MEM_SRAM, sram_copy, totalstatesize + 8);
	memset8(MEM_SRAM + totalstatesize + 8, 0, save_start - (totalstatesize + 8));
	return 1;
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
	str[n++] = cur && (sh->checksum == cur || (sh->checksum == old && title_is(sh, romstart))) ? '*' : ' ';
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
		str[n++] = name[i];
	}
	if (dup)
	{
		if (!keys)
		{
			r = rom_of_entry(sh, rom_keys());
		}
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
//returns a pointer to current selected state
//update *states on exit
stateheader* drawstates(int menutype,int *menuitems,int *menuoffset, int needed_size)
{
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
	int freespace;
	char *s=str;
	//char s[30];
	stateheader *selectedstate=NULL;
	int time=0;
	int selectedstatesize=0;
	stateheader *sh=(stateheader*)(sram_copy + 4);
	const u32 *keys = romnames ? rom_keys() : 0;	//the game list's names: entry_line
	u32 cur = romstart ? checksum_this() : 0, old = romstart ? checksum_this_old() : 0;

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
	{
		u8 *limit = sram_copy + save_start;
		while ((u8*)sh + sizeof(stateheader) <= limit) {
		size=sh->size;
		if (!size || size < (int)sizeof(stateheader) || (u8*)sh + size > limit) break;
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

	freespace=save_start-total;
	if (freespace < 0) freespace = 0;

	if(sel<statecount) {//not <NEW> (nor the quick key line)
		getstatetimeandsize(s,time,selectedstatesize,freespace);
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

			getstatetimeandsize(s,time,selectedstatesize,freespace);
			drawtext(32+18,s,0);
		}
	}
	
	if(statecount && !((menutype==SAVEMENU || menutype==LOADMENU) && sel==statecount+(menutype==SAVEMENU)))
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
	return selectedstate;
}

//compress src into dest (adding header), using 64k of workspace
void compressstate(lzo_uint size,u16 type,const u8 *src,u8 *dest, void *workspace)
{
	//called by save_new_sram only
	
	lzo_uint compressedsize;
	stateheader *sh;

	if (workspace == NULL) {
		memcpy(dest+sizeof(stateheader),src,size);
		compressedsize=size;
	} else {
		lzo1x_1_compress(src,size,dest+sizeof(stateheader),&compressedsize,workspace);	//workspace needs to be 64k
	}

	//setup header:
	sh=(stateheader*)dest;
	sh->size=(compressedsize+sizeof(stateheader)+3)&~3;	//size of compressed state+header, word aligned
	sh->type=type;
	sh->uncompressed_size=size;	//size of compressed state
	sh->framecount=frametotal;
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
    cleanup_ewram();
}

void managesram() {
	if (mbc30_raw)
	{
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
		if(i&SELECT) {
			updatestates(selected,1,SRAMSAVE);
			if(selected==menuitems-1 && selected>0) selected--;	//deleted last entry.. move up one
		}
		if(i&(SELECT+UP+DOWN+LEFT+RIGHT))
			drawstates(SRAMMENU,&menuitems,&offset,0);
	} while(menuitems && !(i&(L_BTN+R_BTN+B_BTN)));
	drawui1();
	scrollr(0);
}

void deletemenu(int statesize)
{
	if (mbc30_raw)
	{
		return;
	}
	int old_ui_x = ui_x;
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
		return;
	}
	scrolll(0);
	do {
		i=getmenuinput(menuitems);
		if(i&SELECT)
		{
			//any entry but the running game's cart RAM ('*'): that is the save that wants the room, and
			//backup_gb_sram finds it again after this menu
			stateheader *sh;
			if (FindStateByIndex(selected, -1, &sh) && !(sh->type == SRAMSAVE && entry_is_this_game(sh)))
			{
				updatestates(selected,1,-1);
				if (selected==menuitems-1 && selected>0) selected--;
			}
		}
		if(i&(SELECT+UP+DOWN+LEFT+RIGHT))
			drawstates(DELETEMENU,&menuitems,&offset,statesize);
	} while(!(i&(L_BTN+R_BTN+B_BTN)));
	getsram();
	
	scrollr(0);
	ui_x = old_ui_x;
	move_ui();
}



void savestatemenu() {
	if (mbc30_raw)
	{
		return;	//no Satoru saves next to MBC30 cart RAM
	}
//need to check this
	int i;
	int menuitems;
	int offset=0;
	
	SAVE_FORBIDDEN;

	i = savestate2();
	if (i <= 0 || i >= 57344 - 64)
	{
		writeerror();
		return;
	}
	//compressstate(i,STATESAVE,buffer2,buffer1);

	getsram();

	selected=0;
	drawstates(SAVEMENU,&menuitems,&offset,0);
	scrolll(0);
	do {
		i=getmenuinput(menuitems);
		if(selected==menuitems-1) {		//the quick save line: A switches it, and the menu stays
			if(i&A_BTN) {
				g_satoru_border^=QUICKKEY_BIT(0);
				writeconfig();
				getsram();
				i=(i&~A_BTN)|SELECT;	//(drawn again below)
			} else {
				i&=~SELECT;
			}
		} else {
			if(i&(A_BTN)) {
				if(!updatestates(selected,0,STATESAVE))
					writeerror();
			}
			if(i&SELECT)
				updatestates(selected,1,STATESAVE);
		}
		if(i&(SELECT+UP+DOWN+LEFT+RIGHT))
			drawstates(SAVEMENU,&menuitems,&offset,0);
	} while(!(i&(L_BTN+R_BTN+A_BTN+B_BTN)));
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
			bytecopy(MEM_SRAM + ((u8*)&sh->checksum - sram_copy), (u8*)&sh->checksum, 4);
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

void quickload() {
	stateheader *sh;
	int i;
	
	SAVE_FORBIDDEN;

	if(!using_flashcart())
		return;

	i=findgame(STATESAVE,&sh);
	if(i>=0)
	{
		ui_border_visible |= 1;	//as the menu does (ui): no full screen set up meanwhile (vbl_display), and
		full_leave();		//back to the tile display first: the state load works in the EWRAM the
		loadstate2(romnum,sh);	//full screen uses
		make_ui_invisible();	//the full screen starts again from here
	}
}

void quicksave() {
	stateheader *sh;
	int i;
	
	SAVE_FORBIDDEN;

	if(!using_flashcart())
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
	drawtext_secondary(9,LANG->saving,0);
	scrolll(1);
	
	i=savestate2();
	if (i == 0 || i >= 57344 - 64)
	{
		writeerror();
		scrollr(2);
		//cls(2);
		//setdarkness(0);	//darken
		make_ui_invisible();
		return;
	}


	//compressstate(i,STATESAVE,buffer2,buffer1);
	i=findgame(STATESAVE,&sh);
	if(i<0) i=65536;	//make new save if one doesn't exist
	if(!updatestates(i,0,STATESAVE))
	{
		writeerror();
	}
#if FLASHCART
	else
	{
		batteryless_save(0, -1);	//"Saving..." is on screen already
	}
#endif
	scrollr(2);
	cls(3);
	make_ui_invisible();	//as the menu ends (ui): the full screen starts again only then
}

int backup_gb_sram(int called_from)
{
	if (sram_copy == NULL)
	{
		getsram();
	}

	int already_tried_to_save = 0;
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
			lzo1x_1_compress(XGB_SRAM,0x8000,compressed_save+sizeof(stateheader),&compressedsize,lzo_workspace);	//workspace needs to be 64k
			lzo_workspace = NULL;
			sh=current_save_file;
			sh->size=(compressedsize+sizeof(stateheader)+3)&~3;	//size of compressed state+header, word aligned
			sh->checksum = chk;
			sh->uncompressed_size=0x8000;	//size of compressed state
			rtc_rec_add(sh, old);
			int grow = sh->size - old->size;	//the new entry replaces the old one
			int success = updatestates(i,0,SRAMSAVE);
			cleanup_ewram();
			if (!success)
			{
				writeerror();
				if (!already_tried_to_save)
				{
					already_tried_to_save = 1;
					deletemenu(grow);
					goto restart;
				}
				compressed_save = NULL;
				current_save_file = NULL;
				return 0;	//a live cart RAM stays live: nothing is lost
			}
			if (sram_live32 && chk == sram_owner)
			{
				no_sram_owner();	//packed: the menu has the whole SRAM again
			}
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
			lzo1x_1_compress(live,save_size,compressed_save+sizeof(stateheader),&compressedsize,lzo_workspace);	//workspace needs to be 64k
			sh=(stateheader*)current_save_file;
			sh->size=(compressedsize+sizeof(stateheader)+3)&~3;	//size of compressed state+header, word aligned
			sh->checksum = cfg->sram_checksum;
			sh->uncompressed_size=save_size;	//size of compressed state
			rtc_rec_add(sh, old);
			int grow = sh->size - old->size;	//the new entry replaces the old one
			int success = updatestates(i,0,SRAMSAVE);
			cleanup_ewram();
			if (!success)
			{
				writeerror();
				if (!already_tried_to_save)
				{
					already_tried_to_save = 1;
					deletemenu(grow);
					goto restart;
				}
				compressed_save = NULL;
				current_save_file = NULL;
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
			if (r>=0)
			{
				int save_success;
				u32 oldromnum=romnum;
				//u8* oldromstart=romstart;
				//romstart=findrom2(r);
				romnum=r;
				save_success=save_new_sram(live);
				romnum=oldromnum;
				//romstart=oldromstart;
				if (save_success <= 0)
				{
					writeerror();
					if (!already_tried_to_save)
					{
						already_tried_to_save = 1;
						deletemenu(-save_success);	//the new entry's size
						goto restart;
					}
					compressed_save = NULL;
					current_save_file = NULL;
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
int save_new_sram(u8 *SRAM_SOURCE)
{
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
	
	compressstate(sramsize,SRAMSAVE,SRAM_SOURCE,compressed_save,lzo_workspace);
	rtc_rec_add(current_save_file, 0);
	int result = updatestates(65536,0,SRAMSAVE) ? 1 : -current_save_file->size;
	
	lzo_workspace = NULL;
	compressed_save = NULL;
	current_save_file = NULL;
	return result;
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
int repack_this_sram(void)
{
	stateheader *sh;
	lzo_uint compressedsize;
	u32 chk;
	int i, ok, size = g_sramsize == 5 ? 512 : (g_sramsize == 3 || g_sramsize == 4) ? 0x8000 : 0x2000;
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

int get_saved_sram(void)
{
	//returns:
	// 0 - game doesn't use SRAM
	// 1 - successfully loaded
	// 2 - file not found
	
	int j;
	int retval;
	configdata *cfg;
	stateheader *sh;
	lzo_uint statesize;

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
		if (sram_live32)
		{
			backup_gb_sram(0);	//pack a live 32KB cart RAM before anything replaces it
		}
		rtc_recs_sync();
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
			{
				lzo_uint out_size = 0x8000;
				if (lzo1x_decompress_safe((u8*)(sh+1), statesize, XGB_SRAM, &out_size, NULL) != LZO_E_OK)
				{
					save_new_sram(XGB_SRAM);
					retval=2;
					goto sram_packed_done;
				}
			}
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
			//#endif
			retval=1;
		} else { //pack new sram and save it.
			save_new_sram(XGB_SRAM);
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
		}
		else
		{
			//otherwise, use the sram saving system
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
	writeconfig();
}

void no_sram_owner()
{
	release_live32();
	sram_owner=0;
	writeconfig();
	flush_end_sram();
}

void setup_sram_after_loadstate() {
	if (mbc30_raw)
	{
		return;	//no Satoru saves next to MBC30 cart RAM
	}
//need to check this
	int i;
	u32 chk;
	configdata *cfg;

	if(g_cartflags&MBC_SAV) {	//if rom uses SRAM
		chk=checksum_this();
		i=findstate(0,CONFIGSAVE,(stateheader**)&cfg);	//find config
		if(i>=0) if(chk!=cfg->sram_checksum) {//if someone else was using sram, save it
			backup_gb_sram(0);
		}
		
		if (g_sramsize != 3 && g_sramsize != 4)	//8KB or less, including MBC2 (5)
		{
			//For 8KB size or less:
			bytecopy(MEM_SRAM+save_start,XGB_SRAM,0x2000);		//copy gb sram to real sram
		}
		else
		{
			no_sram_owner();
		}
		i=findgame(SRAMSAVE,(stateheader**)&cfg);	//does packed SRAM for this rom exist?
		if(i<0)						//if not, create it
			save_new_sram(XGB_SRAM);
		if (g_sramsize != 3 && g_sramsize != 4)	//8KB or less, including MBC2 (5)
		{
			//For 8KB size or less:
			register_sram_owner();//register new sram owner
		}
		else
		{
			//otherwise rewrite the SRAM to the save file immediately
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
//that writeconfig builds at + 0xE000), which no one uses while a menu is up: [0] roms, [1] a hash of
//the rest, then the key and the older key of each ROM. Compressing or loading a state runs over it;
//the hash then no longer fits and the keys are worked out again.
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

static const u32 *rom_keys(void)
{
	u32 *k;
	int i;
	if (sram_copy == NULL)
	{
		getsram();
	}
	k = (u32*)(sram_copy + 0x10000);
	if (k[0] != (u32)roms || k[1] != rom_keys_hash(k))
	{
		u8 *p = findrom2(0);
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
				loadstate2(i,sh);
			} else {
				cls(2);
				drawtext(32+9,LANG->romnotfound,0);
				for(i=0;i<60;i++)	//(1 second wait)
					waitframe();
			}
		} else if(key&SELECT) {
			updatestates(selected,1,STATESAVE);
			if(selected==menuitems-1 && selected>0) selected--;	//deleted last entry? move up one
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
	if (sram_copy == NULL)
	{
		getsram();
	}
	configdata *cfg;
	int i,j;

	if(!using_flashcart())
		return;
	
	compressed_save = sram_copy + 0xE000;
	current_save_file = (stateheader*)compressed_save;
	
	i=findstate(0,CONFIGSAVE,(stateheader**)&cfg);
	if(i<0) {//make new config
		memcpy(compressed_save,&configtemplate,sizeof(configdata));
		cfg=(configdata*)current_save_file;
	} else if(cfg->size<sizeof(configdata)) {	//older, smaller config: rewritten at the full size
		memcpy(compressed_save,&configtemplate,sizeof(configdata));
		if (cfg->size >= 4) memcpy(compressed_save+4,(u8*)cfg+4,cfg->size-4);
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
	memcpy(cfg->reserved4 + 4, rtc_slots, RTC_SLOTS_SIZE);	//MBC3 clock settings (rtc.c)
	cfg->reserved4[4 + RTC_SLOTS_SIZE] = fs_rate | egg_seen << 6 | (joycfg & 0x800) >> 4;	//full screen frame rate (0 in older saves: auto); bit 6: the hidden picture was seen (ui.c egg_seen); bit 7: the menu opens with L+Select, not L+R (ui.c menukeyset)
	cfg->reserved4[5 + RTC_SLOTS_SIZE] = fs_linepal_off | (rtc & 2) | (g_satoru_border & 1) << 2 | (g_satoru_border & 0xF8);	//bit 0: full screen per-line palettes (0: on), bit 1: GBA clock not used (main.c rtc), bit 2: Satoru border, bits 3-6: menu design (ui.c)
	if(i<0) {	//create new config (or replace an older, smaller one)
		updatestates(0,0,CONFIGSAVE);
	} else {		//config already exists, update sram directly (faster)
		bytecopy((u8*)cfg-sram_copy+MEM_SRAM,(u8*)cfg,sizeof(configdata));
	}
	
	compressed_save = NULL;
	current_save_file = NULL;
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
		autostate = (i & 0x10)>>4;				//restore current autostate setting
		gammavalue = (i & 0xE0)>>5;				//restore current gamma setting
		if (gammavalue > 4) gammavalue = 4;	//brightxt[] has 5 entries
		colorcorrect = cfg->display & 1;		//restore GBC colour setting (1: redo all)
		stretchmode = !(cfg->display & 0x20) ? 0 : (cfg->display & 0x80) ? 3 : 1 + ((cfg->display >> 6) & 1);	//restore screen setting (stretched, gone: normal; older builds read 10:9 as full)
		language = (cfg->display >> 2) & 7;	//restore menu language (lang.c)
		if (language >= LANG_COUNT) language = 0;
		memcpy(rtc_slots, cfg->reserved4 + 4, RTC_SLOTS_SIZE);	//MBC3 clock settings (rtc.c)
		fs_rate = cfg->reserved4[4 + RTC_SLOTS_SIZE] & 0x3F;	//full screen frame rate
		rtc = (rtc & ~4) | (cfg->reserved4[4 + RTC_SLOTS_SIZE] >> 4 & 4);	//egg_seen (ui.h)
		if (fs_rate > 4) fs_rate = 0;
		joycfg = (joycfg & ~0x800) | (cfg->reserved4[4 + RTC_SLOTS_SIZE] & 0x80) << 4;	//the menu opens with L+Select (0, as in older saves: L+R)
		fs_linepal_off = cfg->reserved4[5 + RTC_SLOTS_SIZE] & 1;
		rtc = (rtc & 5) | (cfg->reserved4[5 + RTC_SLOTS_SIZE] & 2);	//GBA clock switched off (rtc.c rtc_present)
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

int savestate2()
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
	
	int stateSize = SaveState(uncompressedState);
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
	{
		extern u32 tb_state[];
		tb_state[0] = 0;	//and the per-line register buffers: tobuffer (lcd.s) writes them again
	}
	{
		extern void ff41_cache_clear(void);
		ff41_cache_clear();	//the STAT polling loops seen (FF41_CACHE) may have been overwritten
	}
#if SPEEDHACKS_NEW
	speedhack_reset();	//and what quickhackfinder knows of the game's wait loops (QUICKHACK_STATE)
#endif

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

int loadstate2(int romNumber, stateheader *sh)
{
	//sh will be of inside sram_copy
	
	if (sram_copy == NULL)
	{
		getsram();
	}
	
	if (romNumber != romnum)
	{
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
	
	u8 *src = (u8*)(sh + 1);
	u32 uncompressedStateSize, compressedStateSize;
	u32 uncompressedSramSize = 0;
	u32 compressedSramSize = 0;
	u8 *src2 = NULL;

	/* Validate every size before dereferencing past the part-1 header:
	 * all fields below are untrusted SRAM contents. */
	if (sh->size < sizeof(stateheader) + 8)
	{
		return 0;
	}
	uncompressedStateSize = ((u32*)src)[0];
	compressedStateSize = ((u32*)src)[1];
	src += 8;

	if (g_sramsize == 0)
	{
		if ((uint64_t)compressedStateSize + 8 + sizeof(stateheader) != sh->size)
		{
			return 0;
		}
	}
	else
	{
		if ((uint64_t)compressedStateSize + 16 > sh->size - sizeof(stateheader))
		{
			return 0;
		}
		src2 = src + compressedStateSize;
		uncompressedSramSize = ((u32*)src2)[0];
		compressedSramSize = ((u32*)src2)[1];
		src2 += 8;
		if ((uint64_t)compressedStateSize + compressedSramSize + 16 + sizeof(stateheader) != sh->size)
		{
			return 0;
		}
	}
	
	if (uncompressedStateSize > 0x10000 || 0 != (uncompressedStateSize & 3) ||
		compressedStateSize > 0x10000 || 0 != (compressedStateSize & 3) ||
		uncompressedSramSize > 0x8000 || 0 != (uncompressedSramSize & 3) ||
		compressedSramSize > 0x8900 || 0 != (compressedSramSize & 3) )
	{
		return 0;
	}
	
	uncompressed_save = sram_copy + 0xE000;
	
	/* The stored compressed sizes are rounded up to a 4-byte boundary
	 * (savestate2: partN_size = ((size - 1) | 3) + 1), so a valid stream may
	 * leave padding unconsumed. Accept that only with a complete output. */
	lzo_uint bytesDecompressed = uncompressedStateSize;
	int stateResult = lzo1x_decompress_safe(src, compressedStateSize, uncompressed_save, &bytesDecompressed, NULL);
	if ((stateResult != LZO_E_OK && stateResult != LZO_E_INPUT_NOT_CONSUMED) ||
		bytesDecompressed != uncompressedStateSize)
	{
		return 0;
	}
	
	if (uncompressedSramSize > 0)
	{
		lzo_uint bytesDecompressed2 = uncompressedSramSize;
		int sramResult = lzo1x_decompress_safe(src2, compressedSramSize, XGB_SRAM, &bytesDecompressed2, NULL);
		if ((sramResult != LZO_E_OK && sramResult != LZO_E_INPUT_NOT_CONSUMED) ||
			bytesDecompressed2 != uncompressedSramSize)
		{
			return 0;
		}
	}
	
	int result = LoadState(uncompressed_save, uncompressedStateSize);
	
	uncompressed_save = NULL;
	
	
	if (result != 0)
	{
		return 0;
	}
	
	frametotal=sh->framecount;		//restore global frame counter
	setup_sram_after_loadstate();		//handle sram packing
	
	return sh->size;
}




#endif



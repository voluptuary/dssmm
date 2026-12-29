#include "includes.h"

//extern int SaveState(u8 *dest, int level, int *coreSize);
//extern int LoadState(u8 *source, int maxLength, int fullLength);

void AfterLoadState(void);

typedef int(*saveFuncPtr)(u8*);
typedef bool(*loadFuncPtr)(u8*, int);

int SaveVers(u8* dest);
int SaveRam(u8 *dest);
int SaveRam2(u8 *dest);
int SaveVram(u8 *dest);
int SaveIo(u8 *dest);
int SaveRegs(u8* dest);
int SaveMapper(u8 *dest);
int SavePalette(u8 *dest);
int SaveEmu(u8 *dest);
int SaveOam(u8 *dest);
int SaveSgb(u8 *dest, int level);
int SaveBorder(u8 *dest, int level);

static const int SAVE_VERSION = 1;
EWRAM_BSS int saveVersion;

bool LoadVers(u8 *src, int size);
bool LoadRam(u8 *src, int size);
bool LoadRam2(u8 *src, int size);
bool LoadVram(u8 *src, int size);
bool LoadIo(u8 *src, int size);
bool LoadRegs(u8 *src, int size);
bool LoadMapper(u8 *src, int size);
bool LoadPalette(u8 *src, int size);
bool LoadEmu(u8 *src, int size);
bool LoadOam(u8 *src, int size);
bool LoadSgb(u8 *src, int size);
bool LoadBorder(u8 *src, int size);

const char tags[][4] =
{
	{'V','E','R','S'},
	{'R','A','M',' '},
	{'R','A','M','2'},
	{'V','R','A','M'},
	{'I','O',' ',' '},
	{'R','E','G','S'},
	{'M','A','P','R'},
	{'P','A','L',' '},
	{'E','M','U',' '},
	{'O','A','M',' '},
	{'S','G','B',' '},
	{'B','R','D','R'},
};

const saveFuncPtr saveFunc[] =
{
	SaveVers,
	SaveRam,
	SaveRam2,
	SaveVram,
	SaveIo,
	SaveRegs,
	SaveMapper,
	SavePalette,
	SaveEmu,
	SaveOam,	//(SaveSgb, SaveBorder: SaveState)
};

const loadFuncPtr loadFunc[] =
{
	LoadVers,
	LoadRam,
	LoadRam2,
	LoadVram,
	LoadIo,
	LoadRegs,
	LoadMapper,
	LoadPalette,
	LoadEmu,
	LoadOam,
	LoadSgb,
	LoadBorder
};

typedef enum 
{
	_Success,
	_OutOfBoundsTag,
	_UnknownTag,
	_Failed
} LoadStateError;

static u32 GetTagName(int tagId)
{
	if (tagId < 0 || tagId >= ARRSIZE(tags))
	{
		return 0;
	}
	else
	{
		const char *tagNameChar = tags[tagId];
		u32 tagNameInt = *((const u32*)tagNameChar);
		return tagNameInt;
	}
}

static int GetTagId(u32 tagName)
{
	for (int i = 0; i < ARRSIZE(tags); i++)
	{
		u32 otherTag = GetTagName(i);
		if (otherTag == tagName)
		{
			return i;
		}
	}
	return -1;
}


//A state without the SGB section (up to v1.20, or no room for it) goes on with what the game has at that moment.
//If that is a masked screen, or palettes of one colour (not sent yet, or a fade), the game of the state has no
//reason to change it, and there was no picture (Kirby's Dream Land 2, Millipede): then as without SGB colours.
//So too in the game's first 15 seconds: it has the colours of its logos and title, or half of a fade. What the game
//sends after loading counts as always.
#define SGB_START_FRAMES 900
extern u32 frametotal;	//gbz80.s: here still that of the running game
static void sgb_old_state(void)
{
#if !RESIZABLE
	const u16 *p = (const u16*)SGB_PALETTE;
	int i, used = 0, flat = frametotal < SGB_START_FRAMES;
	g_sgb_flags[11] = 0;	//sgb_mask
	for (i = 0; i < 360; i++)
	{
		used |= 1 << (SGB_ATTRIBUTES[i] & 3);
	}
	for (i = 0; i < 4; i++, p += 4)
	{
		flat |= (used >> i & 1) && p[0] == p[1] && p[0] == p[2] && p[0] == p[3];
	}
	if (flat)
	{
		paletteinit();
		memset32(SGB_ATTRIBUTES, 0, 360);
	}
#endif
}

//Before LoadState: sections it knows, up to the end (it stopped at another one, with half of the state loaded)
bool StateIsWhole(const u8 *source, int length)
{
	int at = 0;
	while (at < length)
	{
		const u32 *tag = (const u32*)(source + at);
		if (length - at < 8 || GetTagId(tag[0]) == -1 || tag[1] > length - at - 8)
		{
			return false;
		}
		at += 8 + ((tag[1] + 3) & ~3);
	}
	return at == length;
}

//fullLength: with the SGB sections, which lie past maxLength
LoadStateError LoadState(u8 *source, int maxLength, int fullLength)
{
	u8 *ptr = source;
	u8 *limit = source + maxLength;
	LoadStateError status = _Success;
	int sgb = 0;
	while (ptr < limit)
	{
		if (limit - ptr < 8)
		{
			return _OutOfBoundsTag;
		}
		//Get Tag Name
		u32 tagName = *((u32*)(ptr + 0));
		u32 tagLength = *((u32*)(ptr + 4));
		if (tagLength == 0)
		{
			return _OutOfBoundsTag;
		}
		ptr += 8;
		/* Compare the 64-bit advance against the remaining bytes BEFORE any
		 * pointer arithmetic: on 32-bit size_t a huge tagLength could wrap
		 * the sum back below limit and bypass the bounds check (F1). */
		uint64_t advance = (((uint64_t)tagLength - 1) | 3) + 1;
		if (advance > (uint64_t)(limit - ptr))
		{
			return _OutOfBoundsTag;
		}
		u8 *nextPtr = ptr + (size_t)advance;
		
		int tagId = GetTagId(tagName);
		if (tagId == -1)
		{
			status = _UnknownTag;
			return status;
		}
		else
		{
			/* The asm loaders copy fixed sizes and never check theirs. */
			if (loadFunc[tagId] == LoadIo && tagLength < 256)
			{
				return _OutOfBoundsTag;
			}
			if (loadFunc[tagId] == LoadRegs && tagLength < 16)
			{
				return _OutOfBoundsTag;
			}
			bool value = loadFunc[tagId](ptr, tagLength);
			if (value == false)
			{
				status = _Failed;
				return status;
			}
		}
		ptr = nextPtr;
	}
	for (ptr = limit; source + fullLength - ptr > 8;)
	{
		int tagId = GetTagId(*((u32*)(ptr + 0)));
		u32 tagLength = *((u32*)(ptr + 4));
		if (tagId < (int)ARRSIZE(saveFunc) || tagLength > source + fullLength - ptr - 8)
		{
			break;
		}
		sgb |= tagId == ARRSIZE(saveFunc);
		loadFunc[tagId](ptr + 8, tagLength);
		ptr += 8 + tagLength;
	}
	if (sgb_mode && !sgb)
	{
		sgb_old_state();
	}
	AfterLoadState();
	return status;
}

//*coreSize: what the state's header gives as its size, all but the SGB sections (SaveSgb), of which level
//says how much: 3 all, 2 not the border, 1 not the tables either, 0 none
int SaveState(u8 *dest, int level, int *coreSize)
{
	u8 *startPosition = dest;
	for (int i=0; i < ARRSIZE(tags); i++)
	{
		u32 tagName = GetTagName(i);
		if (i == ARRSIZE(saveFunc))
		{
			*coreSize = dest - startPosition;
		}
		int size;
		if (i < ARRSIZE(saveFunc)) size = saveFunc[i](dest + 8);
		else if (i == ARRSIZE(saveFunc)) size = SaveSgb(dest + 8, level);
		else size = SaveBorder(dest + 8, level);
		if (size > 0)
		{
			*((u32*)dest) = tagName;
			dest += 4;
			*((u32*)dest) = size;
			dest += 4;
			dest += size;
		}
	}
	return dest - startPosition;
}


int SaveVers(u8 *dest)
{
	*((u32*)(dest)) = SAVE_VERSION;
	return 4;
}
//in state.s
//int SaveRegs(u8* dest)
//{
//	return 0;
//}
int SaveRam(u8 *dest)
{
	memcpy32(dest, XGB_RAM, 0x2000);
	return 0x2000;
}
int SaveRam2(u8 *dest)
{
	if (gbc_mode)
	{
		memcpy32(dest, GBC_EXRAM, 0x6000);
		return 0x6000;
	}
	return 0;
}
int SaveVram(u8 *dest)
{
	if (!gbc_mode)
	{
		memcpy32(dest, XGB_VRAM, 0x2000);
		return 0x2000;
	}
	else
	{
		memcpy32(dest, XGB_VRAM, 0x4000);
		return 0x4000;
	}
	return 0;
}
//In state.s
//int SaveIo(u8 *dest)
//{
//	return 0;
//}
int SaveMapper(u8 *dest)
{
	memcpy32(dest, g_banks, 44);
	return 44;
}
int SavePalette(u8 *dest)
{
	if (gbc_mode)
	{
		memcpy32(dest, gbc_palette, 128);
		return 128;
	}
	return 0;
}
int SaveEmu(u8 *dest)
{
	return 0;
}
int SaveOam(u8 *dest)
{
	//after a buffer swap the writing buffer is stale and the latest OAM is on screen (as OAM_R)
	memcpy32(dest, (_gboamdirty & 0x80) ? _gb_oam_buffer_screen : _gb_oam_buffer_writing, 160);
	return 160;
}

//SGB: palettes, attributes, screen mask and the packet being received, and the palettes and attribute
//files the game sent for later (PAL_TRN, ATTR_TRN). Up to v1.20 a state had none of it, and one loaded
//later had the colours of the moment (Millipede: those of a fade). Those versions reject a state with a
//section they don't know halfway through, so this one and the border's are packed with the state but lie
//past the size in its header, where they don't look.
#if !RESIZABLE
#define SGB_FLAGS 12					//packetcursor to sgb_mask (sgb.s)
#define SGB_TABLES sizeof(SGB_ATFS)			//and SGB_PALS, as they lie in equates.h
#define SGB_ATTR sizeof(SGB_ATTRIBUTES)			//and SGB_PACKET
#define SGB_SMALL (SGB_FLAGS + 64 + SGB_ATTR)
#endif

int SaveSgb(u8 *dest, int level)	//2: with SGB_ATFS and SGB_PALS
{
#if !RESIZABLE
	if (sgb_mode && level > 0)
	{
		memcpy32(dest, g_sgb_flags, SGB_FLAGS);
		memcpy32(dest + SGB_FLAGS, SGB_PALETTE, 64);
		memcpy32(dest + SGB_FLAGS + 64, SGB_ATTRIBUTES, SGB_ATTR);
		if (level < 2)
		{
			return SGB_SMALL;
		}
		memcpy32(dest + SGB_SMALL, SGB_ATFS, SGB_TABLES);
		return SGB_SMALL + SGB_TABLES;
	}
#endif
	return 0;
}

//The border the game sent, if it is shown (not Satoru's own): tiles, map and palettes as they are in VRAM
//(sgb.s). Tiles the map doesn't use are left out, as zeros: they are whatever the game's VRAM held.
#define BORDER_TILES ((u8*)0x0600C200)		//AGB_SGB_VRAM, 256 tiles; in the map they start at 16
#define BORDER_MAP ((u8*)0x0600E800)		//AGB_SGB_MAP, 32 x 28
#define BORDER_PAL ((u8*)0x0600EF80)		//BORDER_PALETTE
#define BORDER_SIZE (0x2000 + 0x700 + 128)

int SaveBorder(u8 *dest, int level)
{
	u8 *used = dest + BORDER_SIZE;		//(nothing is there yet)
	const u16 *map = (const u16*)(dest + 0x2000);
	int i;
	if (!sgb_mode || level < 3 || !(ui_border_visible & 2) || (g_satoru_border & 2))
	{
		return 0;
	}
	memcpy32(dest, BORDER_TILES, 0x2000);
	memcpy32(dest + 0x2000, BORDER_MAP, 0x700);
	for (i = 5; i < 23; i++)	//its middle, the game's picture, is empty: what is there is made anew (lcd.s sb_cells), and
	{				//versions without that showed it over the game's picture
		memset32(dest + 0x2000 + (i * 32 + 6) * 2, 0, 20 * 2);
	}
	memcpy32(dest + 0x2700, BORDER_PAL, 128);
	memset32(used, 0, 256);
	for (i = 0; i < 32 * 28; i++)
	{
		used[((map[i] & 0x3FF) - 16) & 0xFF] = 1;	//(0, in the middle, counts as 240)
	}
	for (i = 0; i < 256; i++)
	{
		if (!used[i])
		{
			memset32(dest + i * 32, 0, 32);
		}
	}
	return BORDER_SIZE;
}

extern u8 sgb_attr_applied;
bool LoadBorder(u8 *src, int size)	//as draw_sgb_border (sgb.s), when the game sends one
{
	if (sgb_mode && size == BORDER_SIZE)
	{
		memcpy32(BORDER_TILES, src, 0x2000);
		memcpy32(BORDER_MAP, src + 0x2000, 0x700);
		memcpy32(BORDER_PAL, src + 0x2700, 128);
		g_satoru_border &= ~2;
		ui_border_visible |= 2;
		g_update_border_palette = 1;
		sgb_attr_applied = (sgb_attr_applied & 1) | 0x80;	//the cells in its middle (lcd.s sb_cells) are those of the state
		move_ui();
	}
	return true;
}

bool LoadVers(u8 *src, int size)
{
	if (size == 4)
	{
		saveVersion = *((u32*)(src));
		return true;
	}
	return false;
}
//bool LoadRegs(u8 *src, int size)
//{
//	return false;
//}
bool LoadRam(u8 *src, int size)
{
	if (size == 0x2000)
	{
		memcpy32(XGB_RAM, src, size);
		return true;
	}
	return false;
}
bool LoadRam2(u8 *src, int size)
{
	if (size == 0x6000)
	{
		memcpy32(GBC_EXRAM, src, size);
		return true;
	}
	return false;
}
bool LoadVram(u8 *src, int size)
{
	if (size == 0x2000 || size == 0x4000)
	{
		memcpy32(XGB_VRAM, src, size);
		return true;
	}
	return false;
}
//In state.s
//bool LoadIo(u8 *src, int size)
//{
//	return false;
//}
bool LoadMapper(u8 *src, int size)
{
	if (size == 44)
	{
		memcpy32(g_banks, src, size);
		/* bank0 (g_banks[0]) only ever indexes INSTANT_PAGES (256 entries)
		 * via map0123_/sachen_load0; mask it here so a crafted MAPR tag
		 * cannot index past the table. bank1 goes through map4567_any,
		 * which handles banks over 255, so it is left alone. */
		((u32*)g_banks)[0] &= 0xFF;
		return true;
	}
	return false;
}
bool LoadPalette(u8 *src, int size)
{
	if (size == 128)
	{
		memcpy32(gbc_palette, src, size);
		return true;
	}
	return false;
}
bool LoadEmu(u8 *src, int size)
{
	return false;
}
bool LoadOam(u8 *src, int size)
{
	if (size == 160)
	{
		memcpy32(_gb_oam_buffer_writing, src, size);
		memcpy32(_gb_oam_buffer_screen, src, size);
		memcpy32(_gb_oam_buffer_alt, src, size);
		return true;
	}
	return false;
}
bool LoadSgb(u8 *src, int size)
{
#if !RESIZABLE
	if (sgb_mode && size >= (int)SGB_SMALL)
	{
		memcpy32(g_sgb_flags, src, SGB_FLAGS);
		memcpy32(SGB_PALETTE, src + SGB_FLAGS, 64);
		memcpy32(SGB_ATTRIBUTES, src + SGB_FLAGS + 64, SGB_ATTR);
		if (size >= (int)(SGB_SMALL + SGB_TABLES))
		{
			memcpy32(SGB_ATFS, src + SGB_SMALL, SGB_TABLES);
		}
	}
#endif
	return true;
}

#include "includes.h"

#ifndef ARRSIZE
#define ARRSIZE(xxxx) (sizeof((xxxx))/sizeof((xxxx)[0]))
#endif

const u8 gameHashTable[] =
{
0x71, 0x00,
0xFF, 0x00,
0x00, 0x00,
0x15, 0x00,
0xDB, 0x00,
0x00, 0x00,
0x88, 0x00,
0x00, 0x00,
0x0C, 0x00,
0x16, 0x00,
0x35, 0x00,
0x67, 0x00,
0x75, 0x00,
0x92, 0x00,
0x99, 0x00,
0xB7, 0x00,
0x00, 0x00,
0x28, 0x41,
0xA5, 0x41,
0xE8, 0x00,
0x00, 0x00,
0x58, 0x00,
0x00, 0x00,
0x6F, 0x00,
0x00, 0x00,
0x8C, 0x00,
0x00, 0x00,
0x61, 0x45,
0x00, 0x00,
0xD3, 0x52,
0x00, 0x00,
0x14, 0x00,
0x00, 0x00,
0xAA, 0x00,
0x00, 0x00,
0x3C, 0x00,
0x00, 0x00,
0x9C, 0x00,
0x00, 0x00,
0xB3, 0x55,
0x00, 0x00,
0x34, 0x00,
0x66, 0x45,
0xF4, 0x20,
0x00, 0x00,
0x3D, 0x00,
0x6A, 0x49,
0x00, 0x00,
0x19, 0x00,
0x00, 0x00,
0x1D, 0x00,
0x00, 0x00,
0x46, 0x45,
0x00, 0x00,
0x0D, 0x45,
0x00, 0x00,
0xBF, 0x20,
0x00, 0x00,
0x28, 0x46,
0x4B, 0x00,
0x90, 0x00,
0x9A, 0x00,
0xBD, 0x00,
0x00, 0x00,
0x39, 0x00,
0x43, 0x00,
0x97, 0x00,
0x00, 0x00,
0xA5, 0x52,
0x00, 0x00,
0x18, 0x49,
0x3F, 0x00,
0x66, 0x4C,
0xC6, 0x20,
0x00, 0x00,
0x95, 0x00,
0xB3, 0x52,
0x00, 0x00,
0x3E, 0x00,
0xE0, 0x00,
0x00, 0x00,
0x0D, 0x52,
0x69, 0x00,
0xF2, 0x00,
0x00, 0x00,
0x59, 0x00,
0xC6, 0x41,
0x00, 0x00,
0x86, 0x00,
0xA8, 0x00,
0x00, 0x00,
0xBF, 0x43,
0xCE, 0x00,
0xD1, 0x00,
0xF0, 0x00,
0x00, 0x00,
0x36, 0x00,
0x00, 0x00,
0x27, 0x42,
0x49, 0x00,
0x5C, 0x00,
0xB3, 0x42,
0x00, 0x00,
0xC9, 0x00,
0x00, 0x00,
0x4E, 0x00,
0x00, 0x00,
0x18, 0x4B,
0x6A, 0x4B,
0x6B, 0x00,
0x00, 0x00,
0x9D, 0x00,
0x00, 0x00,
0x17, 0x00,
0x27, 0x4E,
0x61, 0x41,
0x8B, 0x00,
0x00, 0x00,
0x01, 0x00,
0x10, 0x00,
0x29, 0x00,
0x52, 0x00,
0x5D, 0x00,
0x68, 0x00,
0x6D, 0x00,
0xF6, 0x00,
0x00, 0x00,
0x70, 0x00,
0x00, 0x00,
0xA2, 0x00,
0xF7, 0x00,
0x00, 0x00,
0x46, 0x52,
0x00, 0x00,
0xD3, 0x49,
0x00, 0x00,
0xF4, 0x2D
};

static const int FIRST_GBC_PALETTE = 49;

int GetGbcPaletteNumber(u8 *rom)
{
	//like the GBC boot ROM: only Nintendo games (old licensee $01, or $33 and new licensee "01")
	if (!(rom[0x14B] == 0x01 || (rom[0x14B] == 0x33 && rom[0x144] == '0' && rom[0x145] == '1')))
	{
		return 0;
	}
	int entryCount = ARRSIZE(gameHashTable);
	int nameSum = 0;
	for (int i = 0; i < 16; i++)
	{
		nameSum += rom[0x0134 + i];
	}
	int fourthLetter = rom[0x0134 + 3];
	nameSum &= 0xFF;
	int gameNumber = 0;
	for (int i = 0; i < entryCount; i+=2)
	{
		int hash = gameHashTable[i];
		int disambig = gameHashTable[i+1];
		if (hash == 0)
		{
			gameNumber++;
		}
		else if (hash == nameSum)
		{
			if (disambig == 0 || disambig == fourthLetter)
			{
				return gameNumber + FIRST_GBC_PALETTE;
			}
		}
	}
	return 0;
}

//Super Game Boy: the SGB BIOS colours some Game Boy games released before it with one of its 32
//built-in palettes (1-A..4-H, palette list entries 17..48). Like the SGB, the game is found by the
//16-byte title in its header (0x134, zero-padded), only for games without SGB support. Table as in
//SameBoy (Core/sgb.c, palette_assignments), which agrees with mGBA's (by header CRC) where both
//list a game and also has Yakuman, Yoshi's Cookie and Yossy no Tamago.
#define SGB_PAL(g,c) (17 + ((g) - 1) * 8 + ((c) - 'A'))
static const struct { char title[16]; u8 pal; } sgbDefaultPalettes[] =
{
	{ "ZELDA", SGB_PAL(1,'E') },	//Link's Awakening (all versions)
	{ "SUPER MARIOLAND", SGB_PAL(1,'F') },
	{ "MARIOLAND2", SGB_PAL(3,'D') },	//Super Mario Land 2 (all versions)
	{ "SUPERMARIOLAND3", SGB_PAL(1,'B') },	//Wario Land
	{ "KIRBY DREAM LAND", SGB_PAL(2,'C') },
	{ "HOSHINOKA-BI", SGB_PAL(2,'C') },	//Hoshi no Kirby
	{ "KIRBY'S PINBALL", SGB_PAL(1,'C') },	//also Kirby no Pinball
	{ "YOSSY NO TAMAGO", SGB_PAL(2,'D') },
	{ "MARIO & YOSHI", SGB_PAL(2,'D') },
	{ "YOSSY NO COOKIE", SGB_PAL(1,'D') },
	{ "YOSHI'S COOKIE", SGB_PAL(1,'D') },
	{ "DR.MARIO", SGB_PAL(3,'B') },
	{ "TETRIS", SGB_PAL(3,'A') },
	{ "YAKUMAN", SGB_PAL(3,'C') },
	{ "METROID2", SGB_PAL(4,'G') },
	{ "KAERUNOTAMENI", SGB_PAL(2,'A') },	//Kaeru no Tame ni Kane wa Naru
	{ "GOLF", SGB_PAL(3,'H') },
	{ "ALLEY WAY", SGB_PAL(3,'F') },
	{ "BASEBALL", SGB_PAL(2,'G') },
	{ "TENNIS", SGB_PAL(3,'G') },
	{ "F1RACE", SGB_PAL(4,'F') },
	{ "KID ICARUS", SGB_PAL(2,'F') },
	{ "QIX", SGB_PAL(4,'A') },
	{ "SOLARSTRIKER", SGB_PAL(1,'G') },
	{ "X", SGB_PAL(4,'D') },
	{ "GBWARS", SGB_PAL(3,'E') },	//Game Boy Wars
};

//Second tier, used only when the SGB BIOS has none: palettes Nintendo Power recommended for setting
//by hand (issue numbers below), from Gambatte (libretro, gbcpalettes.h, sgbTitlePalettes: the
//entries citing an issue, and other titles of those games). Matched like Gambatte: the title up to
//its first zero byte.
static const struct { char title[16]; u8 pal; } sgbRecommendedPalettes[] =
{
	{ "CASINO FUNPAK", SGB_PAL(1,'A') },	//#67
	{ "CONTRA ALIEN WAR", SGB_PAL(1,'F') },	//#66
	{ "CONTRA SPIRITS", SGB_PAL(1,'F') },	//#66 (Japan)
	{ "PROBOTECTOR 2", SGB_PAL(1,'F') },	//#66 (Europe)
	{ "CUTTHROAT ISLAND", SGB_PAL(3,'E') },	//#82
	{ "FRANK THOMAS BB", SGB_PAL(1,'B') },	//#80
	{ "ITCHY & SCRATCHY", SGB_PAL(4,'B') },	//#63
	{ "JEOPARDY SPORTS", SGB_PAL(2,'F') },	//#62
	{ "JUNGLE BOOK", SGB_PAL(4,'B') },	//#62
	{ "KIRBY BLOCKBALL", SGB_PAL(4,'D') },	//#83
	{ "MORTAL KOMBAT 3", SGB_PAL(1,'B') },	//#79
	{ "MORTAL KOMBAT II", SGB_PAL(4,'D') },	//#65
	{ "NBA JAM", SGB_PAL(2,'F') },	//#68
	{ "NBA JAM TE", SGB_PAL(2,'F') },	//#68
	{ "POCAHONTAS", SGB_PAL(4,'D') },	//#83
	{ "RVT             ", SGB_PAL(4,'B') },	//#63
	{ "SPACE INVADERS", SGB_PAL(4,'D') },	//#62
	{ "TARZAN", SGB_PAL(2,'A') },	//#62
	{ "TAZ-MANIA", SGB_PAL(1,'A') },	//#64
	{ "THE GETAWAY     ", SGB_PAL(1,'B') },	//#80
	{ "YOGIS GOLDRUSH", SGB_PAL(3,'B') },	//#65
};

int GetSgbPaletteNumber(u8 *rom)
{
	int i, j;
	if (rom[0x146] == 3 && rom[0x14B] == 0x33) return 0;	//SGB game: sends its own palettes
	for (i = 0; i < (int)ARRSIZE(sgbDefaultPalettes); i++)
	{
		for (j = 0; j < 16 && rom[0x134 + j] == (u8)sgbDefaultPalettes[i].title[j]; j++)
			;
		if (j == 16)
		{
			return sgbDefaultPalettes[i].pal;
		}
	}
	for (i = 0; i < (int)ARRSIZE(sgbRecommendedPalettes); i++)
	{
		const char *t = sgbRecommendedPalettes[i].title;
		for (j = 0; j < 16 && rom[0x134 + j] && rom[0x134 + j] == (u8)t[j]; j++)
			;
		if (j == 16 || (!rom[0x134 + j] && !t[j]))
		{
			return sgbRecommendedPalettes[i].pal;
		}
	}
	return 0;
}

//Palette chosen at reset for a Game Boy game: the Super Game Boy's palette for it (built-in table,
//then Nintendo Power recommendations), else the Game Boy Color's, else SGB 1-A, which a real SGB
//shows for every game it has no entry for. (The "Game Boy" setting only decides how games
//supporting both SGB and GBC run, so they keep their GBC colours by default.)
int GetAutoPaletteNumber(u8 *rom)
{
	int pal = GetSgbPaletteNumber(rom);
	if (!pal) pal = GetGbcPaletteNumber(rom);
	return pal ? pal : SGB_PAL(1,'A');
}

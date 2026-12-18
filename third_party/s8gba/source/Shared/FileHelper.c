/* Original project: S8GBA GBA_Shared file helper by FluBBa; MIT, see
 * source/Shared/LICENSE.txt. DSSMM modification: bound PogoShell ABI
 * parsing and retain the ROM basename needed for system selection.
 * Date: 2026-12-18. */
// Modified in this repository; see Git history for details.
#include <gba.h>

#include <string.h>

#include "FileHelper.h"
#include "EmuMenu.h"
#include "../Main.h"
#include "../FileHandling.h"


EWRAM_BSS static u32 headerId = 0;
/** Pointer to roms including bioses */
EWRAM_BSS static const RomHeader *romData;
/** Pointer to games */
EWRAM_BSS static const RomHeader *romGames;
/** Total number of roms found */
EWRAM_BSS int romCount = 0;
/** Current selected ROM number */
EWRAM_BSS u32 romNum = 0;

EWRAM_BSS PogoFile pogoFile;

// Set text_start
extern u8 __rom_end__[];

EWRAM_BSS int romsAvailable = 0;

EWRAM_BSS char currentFilename[FILENAME_MAX_LENGTH];

EWRAM_DATA static const char *const spinner[4]={"\\","|","/","-"};
EWRAM_BSS static char spinnerCount = 0;
//---------------------------------------------------------------------------------

const RomHeader *findRomHeader(const RomHeader *base, u32 headerId)
{
	// Look up to 256 bytes later for a ROM header
	const u32 *p=(u32 *)base;

	int i;
	for (i=0; i<64; i++) {
		if (*p == headerId) {
			return ((RomHeader *)p);
		}
		else {
			p++;
		}
	}
	return NULL;
}

static const RomHeader *getNextRom(const RomHeader *rh) {
	const u8 *p = (const u8 *)rh;
	return (const RomHeader *)(p + rh->filesize + sizeof(RomHeader));
}

const u16 *getSplashScreen(u32 inHeaderId) {
	const u16 *sp = (const u16 *)__rom_end__;
	const RomHeader *rh = (const RomHeader *)(sp + 240*160);
	if (rh->identifier == inHeaderId) {
		return sp;
	}
	return NULL;
}

int initFileHelper(u32 inHeaderId) {
	const RomHeader *rh = (const RomHeader *)__rom_end__;
	// Check for splash screen
	if (rh->identifier != inHeaderId) {
		rh = (const RomHeader *)((const u8 *)rh + 240*160*2);
	}
	romData = rh;
	romGames = romData;
	headerId = inHeaderId;
	romCount = 0;
	while (rh && rh->identifier == inHeaderId) {
		char isBios = rh->bios;
		// Count roms
		rh = getNextRom(rh);
		rh = findRomHeader(rh, inHeaderId);
		if (isBios & 1) {
			romGames = rh;
		}
		else {
			romCount++;
		}
	}
	romsAvailable = romCount;
	return romCount;
}

const RomHeader *findRom(int n) {
	const RomHeader *rh = romGames;
	while (n--) {
		rh = getNextRom(rh);
	}
	if (rh->identifier == headerId) {
		return rh;
	}
	return NULL;
}

const RomHeader *findBios(int n) {
	const RomHeader *rh = romData;
	while (n--) {
		rh = getNextRom(rh);
	}
	if (rh->identifier == headerId && rh->bios & 1) {
		return rh;
	}
	return NULL;
}

const char *romNameFromPos(int pos) {
	if (pos < romCount) {
		return findRom(pos)->name;
	}
	return "";
}

const PogoFile *getPogoFile() {
	// Modified in this repository: DSSMM PogoShell ABI first ({filesize, addr,
	// 0xFAB0BABE, 2} at 0x0203FBF8, cmdline at 0x0203FC08); the legacy scan
	// below finds nothing on DSSMM kernels.
	{
		const volatile u32 *abi = (const volatile u32 *)0x0203FBF8;
		if (abi[2] == 0xFAB0BABE && abi[3] == 2 && abi[0] != 0 &&
		    (abi[1] & 3) == 0 && abi[1] >= 0x08000000 && abi[0] <= 0x08E00000 && abi[1] <= 0x08E00000 - abi[0]) {
			const char *s = (const char *)0x0203FC08;
			const char *send = (const char *)0x02040000;	// end of the ABI string area in EWRAM
			pogoFile.romPtr = (u8 *)abi[1];
			pogoFile.size = abi[0];
			memset(pogoFile.name, 0, sizeof(pogoFile.name));
			while (s < send && *s) s++;		// Skip plugin name
			if (s == send) return &pogoFile;	// Malformed ABI: no plugin-name terminator
			s++;					// Skip '\0'; '/' belongs to the next string
			if (s < send && *s == '/') s++;
			/* Keep the basename: name is 32 bytes and its extension
			 * selects GG/SG/SC/Coleco mode (a truncated full path lost it). */
			{
				const char *base = s, *q;
				for (q = s; q < send && *q; q++)
					if (*q == '/' || *q == '\\') base = q + 1;
				int n = 0;
				while (base < send && *base &&
				       n < (int)sizeof(pogoFile.name) - 1)
					pogoFile.name[n++] = *base++;
				pogoFile.name[n] = 0;
			}
			return &pogoFile;
		}
	}
	u32 temp = (u32)(*(u8 **)0x0203FBFC);
	char pogoshell = ((temp & 0xFE000000) == 0x08000000)?1:0;

	if (pogoshell) {
		u32 *magPtr = (u32 *)0x08000000;
		u32 *filePtr;
		char *d;
		char *s = (char *)0x0203fc08;

		while (*magPtr != 0xfab0babe && magPtr < (u32 *)0x0a000000) {
			magPtr += 0x8000/4;						// Find the filesys root
		}
		magPtr += 2;
		filePtr = magPtr;

		do s++; while (*s);							// Command name (emu.bin)
		s++;
		if (strncmp(s, "/rom/", 5) == 0) s += 5;
		while (1) {
			s++;									// First Directory
			d = s;									// First Directory
			while (*s != '/' && *s){s++;}			// Argument (/directory/.../romfile.rom)
			if (!*s)
				break;
			*s = 0;									// Terminate directory name.
			while (magPtr < (u32 *)0x0A000000 - 10 && strcmp((char *)magPtr, d)) {		// Find directory
				magPtr += 10;
			}
			if (magPtr >= (u32 *)0x0A000000 - 10) return NULL;
			magPtr = (u32 *)((u8 *)filePtr + magPtr[9]);
			if (magPtr >= (u32 *)0x0A000000) return NULL;
		}
		while (magPtr < (u32 *)0x0A000000 - 10 && strcmp((char *)magPtr, d)) {			// Find file
			magPtr += 10;
		}
		if (magPtr >= (u32 *)0x0A000000 - 10) return NULL;
		pogoFile.size = magPtr[8];					// File size

		pogoFile.romPtr = (*(u8 **)0x0203FBFC);
		memset(pogoFile.name, 0, sizeof(pogoFile.name));
		strncpy(pogoFile.name, d, sizeof(pogoFile.name) - 1);
		return &pogoFile;
	}
	return NULL;
}

void drawSpinner() {
	drawTextXY(spinner[spinnerCount & 3], 15, 10);
	spinnerCount++;
}

//---------------------------------------------------------------------------------
const RomHeader *browseForFile(void) {
	const RomHeader *rh;

	if (romCount > 0) {
		skipScroll();
		if (romNum >= romCount) {
			romNum = 0;
		}
		selected = romNum;
		int oldPos = -1;
		while (1) {
			waitVBlank();
			int pressed = getMenuInput(romCount);
			if (pressed & KEY_A) {
				rh = findRom(selected);
				strlcpy(currentFilename, rh->name, sizeof(currentFilename));
				return rh;
			}
			if (oldPos != selected) {
				oldPos = selected;
				romNum = selected;
				drawItemList(selected, romCount, 1, (SCREEN_HEIGHT / 8 - 1), romNameFromPos);
				outputLogToScreen();
			}
			if (pressed & KEY_B) {
				break;
			}
			updateInfoLog();
		}
	}
	return NULL;
}

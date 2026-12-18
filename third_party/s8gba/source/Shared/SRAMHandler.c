/* Original project: S8GBA GBA_Shared save-state handler by FluBBa; MIT,
 * see source/Shared/LICENSE.txt. DSSMM modification: bound SRAM state
 * chains, prevent overlay corruption, and move compression scratch off
 * the IWRAM stack. Date: 2026-12-18. */
#include <string.h>
#include "gba.h"

#include "SRAMHandler.h"
#include "EmuMenu.h"
#include "FileHelper.h"
#include "ECL/ECL_NanoLZ.h"
#include "AsmExtra.h"
#include "../Cart.h"
#include "../FileHandling.h"

const int BUFFER2_SIZE = 0x10000;
// Modified in this repository; see Git history for details.
// GBA_SRAM_SIZE is initialized lazily in getSram(): as a PogoShell plugin
// the nonzero .data initializer is not applied, leaving it 0, and
// bytecopy_ with count 0 underflows into a near-infinite loop there.
enum { BUFFER1_SIZE = sizeof(SCRATCH_BUFF) - 0x10000 };
int GBA_SRAM_SIZE;

u8 * const BUFFER1 = SCRATCH_BUFF;
u8 * const BUFFER2 = &SCRATCH_BUFF[BUFFER1_SIZE];

int totalStateSize;			// How much SRAM is used

//-------------------
extern char isPogoShell;

extern char pogoshell_romname[32];			// FileHelper.c
//----asm stuff------
extern u32 frameTotal;						// from Gfx.s
//-------------------

int usingFlashCart() {
#ifdef FLASH_OVERLAY_SCRATCH
	// Modified in this repository: MB builds alias the flash overlay onto
	// SCRATCH_BUFF (BUFFER1). The SRAM save-state paths below read/write
	// BUFFER1 and would clobber guest flash save data, so they stay
	// disabled in this layout (they are inert in MB plugin mode anyway).
	return 0;
#else
	return (u32)romSpacePtr & 0x8000000;
#endif
}

void getSram() {		// Copy GBA SRAM to BUFFER1
	u8 *buff1 = BUFFER1;
	u32 *p;

	if (GBA_SRAM_SIZE == 0)
		GBA_SRAM_SIZE = BUFFER1_SIZE;
	p = (u32 *)buff1;
	if (*p != STATEID) {		// If sram hasn't been copied already
		bytecopy_(buff1, (u8 *)SRAM, GBA_SRAM_SIZE); // Copy everything to BUFFER1
		if (*p != STATEID) {	// Valid savestate data?
			*p = STATEID;		// Nope. Initialize
			*(p+1) = 0;
		}
		else if (GBA_SRAM_SIZE != 0x8000) {
			p += 0x2000;
			if (*p == STATEID) {	// Sram mirrors first 32kB?
				GBA_SRAM_SIZE = 0x8000;
			}
		}
	}
}

// Quick & dirty rom checksum over first 16kB
u32 checksum(const u8 *p) {
	u32 sum = 0;
	int i;
	for (i=0;i<128;i++) {
		sum += *p|(*(p+1)<<8)|(*(p+2)<<16)|(*(p+3)<<24);
		p += 128;
	}
	return sum;
}

void writeError() {
	infoOutput("Write error! Memory full.");
	infoOutputForce("Delete some saves.");
}

// (BUFFER1=copy of GBA SRAM, BUFFER2=new data)
// overwrite:  index=state#, erase=0
// new:  index=big number (anything >=total saves), erase=0
// erase:  index=state#, erase=1
// returns TRUE if successful
// IMPORTANT!!! totalStateSize is assumed to be current
int updateStates(int index, int erase, int type) {
	int total = totalStateSize;
	u8 *src = BUFFER1+4; // Skip STATEID
	u8 *dst = BUFFER1+4;
	const u8 *limit = BUFFER1 + BUFFER1_SIZE;
	const u8 *srcLimit = BUFFER1 + BUFFER1_SIZE;	// erase: trailing stays in BUFFER1
	StateHeader *newData = (StateHeader *)BUFFER2;

	// Skip ahead to where we want to write

	int srcSize = ((StateHeader *)dst)->size;
	int i = (type == ((StateHeader *)dst)->type)?0:-1;
	while (i < index && srcSize >= (int)sizeof(StateHeader) && dst + srcSize <= limit) {	// While (looking for state) && (not out of data)
		dst += srcSize;
		if (dst + sizeof(StateHeader) > limit) break;	// never dereference past the copy
		srcSize = ((StateHeader *)dst)->size;
		if (srcSize >= (int)sizeof(StateHeader) && ((StateHeader *)dst)->type == type)
			i++;
	}
	// Modified in this repository: the walk can stop on a corrupt entry
	// (too small, or past the copy). Using that size below made `total`
	// negative and turned the trailing memcpy into a huge copy.
	if (srcSize && srcSize < (int)sizeof(StateHeader))
		return 0;
	if (dst + sizeof(StateHeader) > limit || dst + srcSize > limit)
		return 0;
	src = dst+srcSize;

	// Write new data

	total -= srcSize;
	if (!erase) {
		i = newData->size;
		total += i;
		if (total > GBA_SRAM_SIZE) // **OUT OF MEMORY**
			return 0;
		src = (u8 *)newData + newData->size;
		srcLimit = BUFFER2 + BUFFER2_SIZE;	// trailing data is staged in BUFFER2 (HIGH-2)
		// Copy trailing data to 2nd buffer
		memcpy(src, dst+((StateHeader *)dst)->size, total-i);
		// Overwrite
		memcpy(dst, newData, i);
		dst += i;
	}

	srcSize = (src + sizeof(StateHeader) <= srcLimit) ? ((StateHeader *)src)->size : 0;

	// Get trailing data

	while (srcSize >= (int)sizeof(StateHeader) && src + srcSize <= srcLimit) {
		memcpy(dst, src, srcSize);
		src += srcSize;
		dst += srcSize;
		srcSize = (src + sizeof(StateHeader) <= srcLimit) ? ((StateHeader *)src)->size : 0;
	}
	*(u32 *)dst = 0; // Terminate
	*(u32 *)(dst+4) = 0xffffffff; // Terminate
	dst += 8;
	total += 8;

	// Copy everything to GBA sram

	totalStateSize = total;
	while (total < GBA_SRAM_SIZE)
	{
		*dst++ = 0;
		total++;
	}
	bytecopy_((u8 *)SRAM, BUFFER1, total); // Copy to sram
	return 1;
}

// More dumb stuff so we don't waste space by using sprintf
int twoDigits(int n, char *s) {
	int mod = n%10;
	n = n/10;
	*(s++) = (n+'0');
	*s = (mod+'0');
	return n;
}

void getStateTimeAndSize(char *s, int time, u32 size, u32 totalsize) {
	strlcpy(s, "00:00:00 - 00/00k", 30);
	twoDigits(time/216000, s);
	s += 3;
	twoDigits((time/3600)%60, s);
	s += 3;
	twoDigits((time/60)%60, s);
	s += 5;
	twoDigits(size/1024, s);
	s += 3;
	twoDigits(totalsize/1024, s);
}

// Also updates totalStateSize
int countSaves(const StateHeader *sh, int type) {
	int total = 8; // Header+null terminator
	int saveCount = 0;
	const u8 *limit = BUFFER1 + BUFFER1_SIZE;
	while (sh->size && (const u8 *)sh + sizeof(StateHeader) <= limit &&
	       sh->size >= sizeof(StateHeader) && (const u8 *)sh + sh->size <= limit) {
		if (sh->type == type) {
			saveCount++;
		}
		total += sh->size;
		sh = (StateHeader *)((u8 *)sh+sh->size);
	}
	totalStateSize = total;
	return saveCount;
}

// Gets the StateHeader of type at index, returns NULL if not found.
const StateHeader *getSaveHeader(const StateHeader *sh, int type, int index) {
	int saveCount = 0;
	const u8 *limit = BUFFER1 + BUFFER1_SIZE;
	while (sh->size && (const u8 *)sh + sizeof(StateHeader) <= limit &&
	       sh->size >= sizeof(StateHeader) && (const u8 *)sh + sh->size <= limit) {
		if (sh->type == type) {
			if (index == saveCount) {
				return sh;
			}
			saveCount++;
		}
		sh = (StateHeader *)((u8 *)sh+sh->size);
	}
	return NULL;
}

const char *getSRamName(int index) {
	const StateHeader *h = getSaveHeader((StateHeader *)(BUFFER1+4), SRAM_SAVE, index);
	return h ? h->title : "";
}

const char *getStateName(int index) {
	const StateHeader *h = getSaveHeader((StateHeader *)(BUFFER1+4), STATE_SAVE, index);
	return h ? h->title : "";
}

#define LOAD_MENU 0
#define SAVE_MENU 1
#define NVRAM_MENU 2

#define FIRSTLINE 2
#define LASTLINE ((SCREEN_HEIGHT/8)-5)

// BUFFER1 holds copy of SRAM
// Draw save/loadState menu and update global totalStateSize
// Returns a pointer to current selected state
// Update *states on exit
const StateHeader *drawStates(int menuType, int *menuItems) {
	int sel = selected;
	char s[30];
	const StateHeader *sh = (StateHeader *)(BUFFER1+4);

	int type = (menuType == NVRAM_MENU) ? SRAM_SAVE : STATE_SAVE;

	int saveCount = countSaves(sh, type);
	sh = getSaveHeader(sh, type, sel);

	if (menuType == NVRAM_MENU) {
		drawItemList(sel, saveCount, FIRSTLINE, LASTLINE, getSRamName);
	}
	else {
		drawItemList(sel, saveCount, FIRSTLINE, LASTLINE, getStateName);
	}

	if (sh && sel != saveCount) { // Not <NEW>
		getStateTimeAndSize(s, sh->frameCount, sh->size, totalStateSize);
		drawText(s, 18);
	}
	if (saveCount) {
		drawText("Push SELECT to delete", 19);
	}
	if (menuType == SAVE_MENU) {
		if (sel == saveCount) {
			drawMenuItem("<NEW>");
		}
		saveCount++; // Include <NEW> as a menuitem
//		drawText("Save State:", 0);
	}
//	else if (menuType == LOAD_MENU) {
//		drawText("Load State:", 0);
//	}
	*menuItems = saveCount;
	return sh;
}

// ECL workspace: static in EWRAM, not a 513-byte stack frame. The menu
// save chain runs on the small IWRAM stack whose top sits below the
// .data tail in the toolchain layout (CRITICAL-1 audit fix).
__attribute__((section(".ewram"))) static uint8_t compressStateBuf[513];

// Compress src into StateHeader (BUFFER2), adding sizes to header.
void compressState(StateHeader *sh, const u8 *src, u32 size) {
	u32 compressedSize = ECL_NanoLZ_Compress_mid2min(ECL_NANOLZ_SCHEME1, src, size, sh->data, BUFFER2_SIZE-sizeof(StateHeader), compressStateBuf);

	if (compressedSize == 0 || compressedSize > BUFFER2_SIZE-sizeof(StateHeader)) {
		compressedSize = 0;	// ECL failure: store an empty block, not a bogus size
	}
	// Setup header: size is u16, so an exactly full 64 KiB block must
	// not wrap to 0 (terminator); store an empty block on overflow.
	u32 total = (compressedSize + sizeof(StateHeader) + 3u) & ~3u;
	if (total > 0xFFFFu) {
		compressedSize = 0;
		total = sizeof(StateHeader);
	}
	sh->size = (u16)total;
	sh->dataSize = compressedSize; // Size of compressed state
}

// Compress src into StateHeader (BUFFER2), adding header data.
void compressFileState(StateHeader *sh, const u8 *src, u32 size, u16 type, u32 checksum, const char *name) {
	compressState(sh, src, size);

	// Setup header:
	sh->type = type;
	sh->checksum = checksum;
	strlcpy(sh->title, name, 32);
}

// Compress src into StateHeader (BUFFER2), adding header data.
void compressGameState(StateHeader *sh, const u8 *src, u32 size, u16 type) {
	const char *name = NULL;
//	if (isPogoShell) {
//		name = pogoshell_romname;
//	}
//	else {
	// Modified in this repository: findRom is NULL in plugin mode; use
	// the launched ROM basename for the state title.
	const RomHeader *rom = (romsAvailable > 0) ? findRom(romNum) : NULL;
	if (rom)
		name = rom->name;
	else {
		if (currentFilename[0])
			name = currentFilename;
		else {
			const PogoFile *pf = getPogoFile();
			if (pf && pf->name[0]) {
				const char *base = pf->name;
				for (const char *q = pf->name; *q; q++)
					if (*q == '/' || *q == '\\') base = q + 1;
				name = base;
			}
		}
		if (!name || !name[0])
			name = "ROM";
	}
//	}
	compressFileState(sh, src, size, type, checksum(romSpacePtr), name);

	// Setup header:
	sh->frameCount = frameTotal;
}

// Locate last save by checksum
// Returns save index (-1 if not found) and updates statePtr
// Updates totalStateSize (so quickSave can use updateStates)
int findState(u32 checksum, int type, const StateHeader **statePtr) {
	getSram();
	const StateHeader *sh = (StateHeader *)(BUFFER1+4);

	int state = -1;
	int foundstate = -1;
	int total = 8; // Header+null terminator
	const u8 *limit = BUFFER1 + BUFFER1_SIZE;
	int size = ((const u8 *)sh + sizeof(StateHeader) <= limit) ? sh->size : 0;
	while (size) {
		if (size < (int)sizeof(StateHeader) || (const u8 *)sh + size > limit) break;
		if (sh->type == type) {
			state++;
			if (sh->checksum == checksum) {
				foundstate = state;
				*statePtr = sh;
			}
		}
		total += size;
		sh = (StateHeader *)(((u8 *)sh)+size);
		size = ((const u8 *)sh + sizeof(StateHeader) <= limit) ? sh->size : 0;
	}
	totalStateSize = total;
	return foundstate;
}

int uncompressState(const StateHeader *sh, u8 *dest) {
	if (sh->dataSize > BUFFER1_SIZE ||
	    (const u8 *)sh + sizeof(StateHeader) + sh->dataSize > BUFFER1 + BUFFER1_SIZE) {
		return 0;	// corrupt block: compressed length escapes its copy (LOW-13)
	}
	int stateSize = getStateSize();
	ECL_usize result = ECL_NanoLZ_Decompress(ECL_NANOLZ_SCHEME1, sh->data, sh->dataSize, dest, stateSize);
	if (result == stateSize) {
		unpackState(dest);
		frameTotal = sh->frameCount; // Restore global frame counter
		return 1;
	}
	return 0;
}

void saveStateMenu() {
	int menuItems;

	if (!usingFlashCart()) return;	// Modified in this repository: never
									// touch BUFFER1 when it aliases the
									// flash overlay (see usingFlashCart).
	int i = packState(BUFFER1);
	compressGameState((StateHeader *)BUFFER2, BUFFER1, i, STATE_SAVE);

	getSram();

//	selected = 0;
	drawStates(SAVE_MENU, &menuItems);
	do {
		i = getMenuInput(menuItems);
		if (i & KEY_A) {
			if (!updateStates(selected, 0, STATE_SAVE)) {
				writeError();
			}
		}
		if (i & KEY_SELECT) {
			updateStates(selected, 1, STATE_SAVE);
			if (selected == menuItems-1 && selected > 0) {
				selected--;	// Deleted last entry? Move up one
			}
		}
		if (i & (KEY_SELECT+KEY_UP+KEY_DOWN+KEY_LEFT+KEY_RIGHT)) {
			drawStates(SAVE_MENU, &menuItems);
		}
	} while (menuItems && !(i & (KEY_A+KEY_B)));
}

void loadStateMenu() {
	int menuItems;

	if (!usingFlashCart()) return;	// Modified in this repository: see
									// saveStateMenu (getSram copies SRAM
									// into BUFFER1).
	getSram();

//	selected = 0;
	const StateHeader *sh = drawStates(LOAD_MENU, &menuItems);
	if (!menuItems) {
		return; // Nothing to load!
	}
	u32 key;
	int i;
	do {
		key = getMenuInput(menuItems);
		if (sh && (key & KEY_A)) {
			u32 sum = sh->checksum;
			i = 0;
			if (romsAvailable == 0) {
				// Modified in this repository: plugin launches have no
				// embedded ROM catalog; the running ROM is the only candidate.
				if (sum == checksum(romSpacePtr) && uncompressState(sh, BUFFER2)) {
					i = 8192;
				}
			}
			else {
				do {
					const RomHeader *rom = findRom(i);
					if (rom && sum == checksum(rom->romData)) { // Find rom with matching checksum
						if (uncompressState(sh, BUFFER2)) {
							i = 8192;
						}
					}
					i++;
				} while (i < romsAvailable);
			}
			if (i < 8192) {
				infoOutput("ROM not found!");
			}
		}
		else if (key & KEY_SELECT) {
			updateStates(selected, 1, STATE_SAVE);
			if (selected == menuItems-1 && selected > 0) {
				selected--;	// Deleted last entry? Move up one
			}
		}
		if (key & (KEY_SELECT+KEY_UP+KEY_DOWN+KEY_LEFT+KEY_RIGHT)) {
			sh = drawStates(LOAD_MENU, &menuItems);
		}
	} while (menuItems && !(key & (KEY_A+KEY_B)));
}

int quickSave() {
	if (usingFlashCart()) {
		infoOutputForce("Saving State.");

		int i = packState(BUFFER1);
		compressGameState((StateHeader *)BUFFER2, BUFFER1, i, STATE_SAVE);
		const StateHeader *sh;
		i = findState(checksum(romSpacePtr), STATE_SAVE, &sh);
		if (i < 0) i = 65536; // Make new save if one doesn't exist
		if (updateStates(i, 0, STATE_SAVE)) {
			return 1;
		}
		writeError();
	}
	return 0;
}

int quickLoad() {
	if (usingFlashCart()) {
		const StateHeader *sh;
		int i = findState(checksum(romSpacePtr), STATE_SAVE, &sh);
		if (i >= 0) {
			infoOutputForce("Loading State.");
			return uncompressState(sh, BUFFER2);
		}
	}
	return 0;
}

void manageNVRAM() {
	int menuItems;

	if (!usingFlashCart()) return;	// Modified in this repository: see
									// saveStateMenu.
	getSram();

	drawStates(NVRAM_MENU, &menuItems);
	if (!menuItems) {
		return; // Nothing to do!
	}
	int key;
	do {
		key = getMenuInput(menuItems);
		if (key & KEY_SELECT) {
			updateStates(selected, 1, SRAM_SAVE);
			if (selected == menuItems-1 && selected > 0) {
				selected--; // Deleted last entry.. move up one
			}
		}
		if (key & (KEY_SELECT+KEY_UP+KEY_DOWN+KEY_LEFT+KEY_RIGHT)) {
			drawStates(NVRAM_MENU, &menuItems);
		}
	} while (menuItems && !(key & KEY_B));
}

// Check if there allready is a SRAM save for the current game.
int checkForEmuSram() {
	if (usingFlashCart()) {
		const StateHeader *sh;
		return findState(checksum(romSpacePtr), SRAM_SAVE, &sh); // See if packed SRAM exists
	}
	return -1;
}

// Make new saved sram (using EMU_SRAM contents)
// This is to ensure that we have all info for this rom and can save it even after this rom is removed
int saveEmuSram(const u8 *src, int size) {
	if (usingFlashCart()) {
		infoOutputForce("Saving NVRAM.");
		compressGameState((StateHeader *)BUFFER2, src, size, SRAM_SAVE);
		int i = checkForEmuSram();	// See if packed SRAM exists
		if (i < 0) i = 65536;		// Make new save if one doesn't exist
		if (updateStates(i, 0, SRAM_SAVE)) {
			return 1;
		}
		writeError();
	}
	return 0;
}

int loadEmuSram(u8 *dst, int size) {
	if (usingFlashCart()) {
		const StateHeader *sh;
		int i = findState(checksum(romSpacePtr), SRAM_SAVE, &sh); // See if packed SRAM exists

		if (i >= 0) { // Packed SRAM exists: unpack into EMU_SRAM
			// Modified in this repository: validate the block, then
			// decompress into the BUFFER2 staging area and only copy
			// into the destination on full success.  Decompressing
			// straight into the flash overlay left it half-overwritten
			// with garbage when the block was corrupt/truncated, and
			// the guest then looped on its invalid save.  (BUFFER2
			// aliases biosSpace; callers reinstall the BIOS after.)
			const u8 *limit = BUFFER1 + BUFFER1_SIZE;
			if (sh->dataSize <= (u32)size + 1024 &&
			    (const u8 *)sh + sizeof(StateHeader) + sh->dataSize <= limit) {
				infoOutputForce("Loading NVRAM.");
				ECL_usize result = ECL_NanoLZ_Decompress(ECL_NANOLZ_SCHEME1, sh->data, sh->dataSize, BUFFER2, size);
				if (result == (ECL_usize)size) {
					memcpy(dst, BUFFER2, size);
					return 1;
				}
			}
		}
	}
	return 0;
}

int writeFile(const u8 *src, int size, int checksum, const char *name) {
	if (usingFlashCart()) {
		compressFileState((StateHeader *)BUFFER2, src, size, CONFIG_SAVE, checksum, name);
		const StateHeader *sh;
		int i = findState(checksum, CONFIG_SAVE, &sh);
		if (i < 0) i = 65536; // Make new file if one doesn't exist
		return updateStates(i, 0, CONFIG_SAVE);
	}
	return 0;
}

int readFile(u8 *dst, int size, int checksum) {
	if (usingFlashCart()) {
		const StateHeader *sh;
		int i = findState(checksum, CONFIG_SAVE, &sh);
		if (i >= 0 && sh->dataSize <= BUFFER1_SIZE &&
		    (const u8 *)sh + sizeof(StateHeader) + sh->dataSize <= BUFFER1 + BUFFER1_SIZE) {
			ECL_usize result = ECL_NanoLZ_Decompress(ECL_NANOLZ_SCHEME1, sh->data, sh->dataSize, dst, size);
			if (result == size) {
				return 1;
			}
		}
	}
	return 0;
}

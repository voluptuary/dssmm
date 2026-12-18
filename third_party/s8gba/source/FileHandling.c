/* Original project: S8GBA (FluBBaOfWard/S8GBA), imported through
 * voluptuary/pogo.gba. GBA_Shared is MIT; other FluBBa components carry
 * retained all-rights-reserved headers; see UPSTREAM.md for license context.
 * DSSMM modification: menu/card integration, GG EEPROM persistence, and
 * reject missing/empty ROM input before loadCart(). Date: 2026-12-18. */
#include <gba.h>
#include <string.h>

#include "FileHandling.h"
#include "Equates.h"
#include "Main.h"
#include "Shared/EmuMenu.h"
#include "Shared/EmuSettings.h"
#include "Shared/FileHelper.h"
#include "Shared/SRAMHandler.h"
#include "Shared/AsmExtra.h"
#include "Gui.h"
#include "MasterSystem.h"
#include "Cart.h"
#include "Gfx.h"
#include "io.h"

/// Used for GBA emulators or flash-carts to choose save type.
const char *const SRAM_TAG = "SRAM_Vnnn";

EWRAM_BSS int selectedGame = 0;
EWRAM_BSS ConfigData cfg;

//---------------------------------------------------------------------------------
void applyConfigData(void) {
	emuSettings  = cfg.emuSettings & ~EMUSPEED_MASK; // Clear speed setting.
	gScalingSet  = cfg.display & 3;
	g3DEnable    = (cfg.display>>4) & 1;
	gFlicker     = cfg.flicker & 1;
	gGammaValue  = cfg.gammaValue & 0x7;
	gColorValue  = (cfg.gammaValue >> 4) & 0x7;
	SPRS         = cfg.sprites & 1;
	gMachineSet  = cfg.machine & 0x1F;
	gRegion      = (cfg.machine >> 5) & 3;
	gConfigSet   = cfg.config;
	joyCfg       = (joyCfg & ~0x400) | ((cfg.controller & 1) << 10);
	VDP0SetSprScan(SPRS);
	setSleepValue(emuSettings & AUTOSLEEP_MASK);
}

void updateConfigData(void) {
	cfg.emuSettings = emuSettings & ~EMUSPEED_MASK; // Clear speed setting.
	cfg.display     = (gScalingSet & 3) | ((g3DEnable & 1)<<4);
	cfg.flicker     = gFlicker & 1;
	cfg.gammaValue  = (gGammaValue & 0x7) | ((gColorValue & 0x7) << 4);
	cfg.sprites     = SPRS & 1;
	cfg.machine     = (gMachineSet & 0x1F) | ((gRegion & 3)<<5);
	cfg.config      = gConfigSet;
	cfg.controller  = (joyCfg>>10) & 1;
}

void initSettings(void) {
	memset(&cfg, 0, sizeof(cfg));
	cfg.emuSettings = AUTOPAUSE_EMULATION | AUTOLOAD_NVRAM | AUTOSAVE_SETTINGS | AUTOSLEEP_OFF;	// Modified in this repository: Autosave Settings defaults On (owner request, same as NGPGBA).
	cfg.display     = SCALED_FIT | 0x10; // Scaling + 3DGlasses
	cfg.flicker     = 1;
	cfg.gammaValue  = 0x40;		// ColorValue = 4
	cfg.config      = 0x80;		// config, bit 7=BIOS on/off, bit 6=X as GG Start, bit 5=Select as Reset, bit 4=R as FastForward

	applyConfigData();
}

int loadSettings() {
	if (readFile((u8 *)&cfg, sizeof(cfg), SMSID)) {
		applyConfigData();
		infoOutput("Settings loaded.");
		return 0;
	}
	else {
		updateConfigData();
		// Modified in this repository: no "No settings file found." message at load (owner request); defaults are used silently.
	}
	return 1;
}
void saveSettings() {
	updateConfigData();

	if (writeFile((u8 *)&cfg, sizeof(cfg), SMSID, "Config")) {
		infoOutput("Settings saved.");
	}
	else {
		infoOutput("Could not save settings file.");
	}
}

// Modified in this repository: GG EEPROM (93C46) support.
// Serial protocol at $8000 (written lines DI=1/SK=2/CS=4; read
// value bit0=DO, bit1=1, bit2=CS), control register $FFFC
// (bit7=init, bit3=enable; hooked in Cart.s BankSwitchR_W) and
// direct byte access at $8008-$8087. Data (64 words) lives in
// the $8000 window mapped by Cart.s (eepWindow+8) and persists
// in the first 128 bytes of the NVRAM save block. Only carts
// whose CRC32 matches a known GG EEPROM title activate this
// (detection in loadROM below); all other carts are unaffected.
extern u8 eepromCart;
extern u8 eepromEnabled;
extern u8 eepromEver;
extern u8 eepromReadOnly;
extern u8 eepromLines;
extern u8 eepromStatus;
extern u8 eepWindow[];
#define EEP_DATA (eepWindow + 8)

static u8 eepPos;
static u16 eepOpcode;
static u16 eepLatch;

static void eep_update0(void) {
	eepWindow[0] = (eepromLines & 4) | 2 | ((eepromLines & 8) >> 3);
}

void eeprom_init_cart(void) {
	memset(eepWindow, 0xFF, 1024);
	eepromEnabled = 0;
	eepromEver = 0;
	eepromReadOnly = 1;
	eepromLines = 8;
	eepromStatus = 0;
	eepPos = 0;
	eepOpcode = 0;
	eepLatch = 0;
	eep_update0();
}

int eeprom_control(u8 value) {
	if (value & 0x80) {
		eeprom_init_cart();
		return 0;
	}
	eepromEnabled = (value & 8) ? 1 : 0;
	if (eepromEnabled) eepromEver = 1;
	eep_update0();
	return eepromEnabled;
}

void eeprom_set_lines(u8 lines) {
	if (!(lines & 4)) {
		if (eepromLines & 4) {
			eepromStatus = 0;
			eepOpcode = 0;
			eepPos = 0;
		}
		eepromLines = (eepromLines & ~7) | (lines & 7) | 8;
		eep_update0();
		return;
	}
	if ((lines & 2) && !(eepromLines & 2)) {
		u8 data = lines & 1;
		eepromLines = (eepromLines & ~7) | (lines & 7);
		switch (eepromStatus) {
		case 0: // START
			if (data) {
				eepromStatus = 1;
				eepOpcode = 0;
				eepPos = 0;
			}
			break;
		case 1: // OPCODE (8 bits: 2-bit opcode + 6-bit address)
			eepOpcode = (u16)((eepOpcode << 1) | data);
			if (++eepPos == 8) {
				switch (eepOpcode & 0xC0) {
				case 0x00: // extended
					switch (eepOpcode & 0x30) {
					case 0x00: eepromReadOnly = 1; eepromStatus = 0; break;
					case 0x10: eepPos = 0; eepLatch = 0; eepromStatus = 3; break;
					case 0x20:
						if (!eepromReadOnly) memset(EEP_DATA, 0xFF, 128);
						eepromLines |= 8; eepromStatus = 0; break;
					case 0x30: eepromReadOnly = 0; eepromStatus = 0; break;
					}
					break;
				case 0x40: // WRITE
					eepPos = 0; eepLatch = 0; eepromStatus = 3; break;
				case 0x80: // READ
					eepPos = 0; eepromStatus = 2; eepromLines &= ~8; break;
				case 0xC0: // ERASE
					if (!eepromReadOnly) {
						int a = (eepOpcode & 0x3F) * 2;
						EEP_DATA[a] = 0xFF; EEP_DATA[a+1] = 0xFF;
						eepromLines |= 8; eepromStatus = 0;
					}
					break;
				}
			}
			break;
		case 2: { // READING
			int a = (eepOpcode & 0x3F) * 2;
			u16 word = EEP_DATA[a] | (EEP_DATA[a+1] << 8);
			if (word & (0x8000 >> eepPos)) eepromLines |= 8;
			else eepromLines &= ~8;
			if (++eepPos == 16) {
				eepPos = 0;
				eepOpcode = 0x80 | ((eepOpcode + 1) & 0x3F);
			}
			break; }
		case 3: // WRITING
			eepLatch = (u16)((eepLatch << 1) | data);
			if (++eepPos == 16) {
				if (!eepromReadOnly) {
					if (eepOpcode & 0x40) {
						int a = (eepOpcode & 0x3F) * 2;
						EEP_DATA[a] = (u8)eepLatch;
						EEP_DATA[a+1] = (u8)(eepLatch >> 8);
					} else {
						int i;
						for (i = 0; i < 64; i++) {
							EEP_DATA[i*2] = (u8)eepLatch;
							EEP_DATA[i*2+1] = (u8)(eepLatch >> 8);
						}
					}
				}
				eepromLines |= 8;
				eepromStatus = 0;
			}
			break;
		}
		eep_update0();
		return;
	}
	eepromLines = (eepromLines & ~7) | (lines & 7);
	eep_update0();
}

static EWRAM_BSS u32 eepCrcTab[256];	// Modified in this repository: EWRAM (IWRAM stack headroom assert).
static int eepCrcInit;
static u32 eeprom_crc32(const u8 *p, int n) {
	u32 crc = 0xFFFFFFFFu;
	int i, j;
	if (!eepCrcInit) {
		for (i = 0; i < 256; i++) {
			u32 c = (u32)i;
			for (j = 0; j < 8; j++) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
			eepCrcTab[i] = c;
		}
		eepCrcInit = 1;
	}
	while (n-- > 0) crc = eepCrcTab[(crc ^ *p++) & 0xFF] ^ (crc >> 8);
	return crc ^ 0xFFFFFFFFu;
}

int loadNVRAM() {
	if (loadEmuSram(EMU_SRAM, 0x8000)) {
		if (eepromCart) memcpy(EEP_DATA, EMU_SRAM, 128);	// Modified in this repository: GG EEPROM persistence.
		infoOutput("Loaded NVRAM.");
		return 1;
	}
	return 0;
}
void saveNVRAM() {
	if (eepromCart) {	// Modified in this repository: EEPROM carts persist via the NVRAM block regardless of SRAMFLAG.
		forceSaveNVRAM();
		return;
	}
	if (gCartFlags & SRAMFLAG) {
		forceSaveNVRAM();
	}
}
int forceSaveNVRAMChk() {
	if (eepromCart) memcpy(EMU_SRAM, EEP_DATA, 128);	// Modified in this repository: GG EEPROM persistence.
	if (saveEmuSram(EMU_SRAM, 0x8000)) {
		infoOutput("Saved NVRAM.");
		return 1;
	}
	return 0;
}
void forceSaveNVRAM() {
	forceSaveNVRAMChk();
}
int loadStateChk() {
	if (getStateSize() < 0x10000
		&& quickLoad()) {
		infoOutput("Loaded State.");
		return loadNVRAM();
	}
	return 0;
}
int saveStateChk() {
	if (getStateSize() < 0x10000
		&& quickSave()) {
		infoOutput("Saved State.");
		return forceSaveNVRAMChk();
	}
	return 0;
}

void loadState() {
	loadStateChk();
}
void saveState() {
	saveStateChk();
}
int packState(void *statePtr) {
	return smsPackState(statePtr);
}
void unpackState(const void *statePtr) {
	smsUnpackState(statePtr);
}
int getStateSize() {
	return smsGetStateSize();
}

//---------------------------------------------------------------------------------
bool loadGame(const RomHeader *rh) {
	if (rh) {
		return loadROM(rh->romData, rh->filesize, rh->flags);
	}
	return true;
}

//---------------------------------------------------------------------------------
bool loadROM(const u8 *rom, int size, int emuFlags) {
	/* A missing or empty selected ROM must not enter the emulation core. */
	if (!rom || size <= 0) {
		infoOutput("Could not load ROM.");
		return true;
	}
	selectedGame = selected;
	gRomSize = size;
	romSpacePtr = rom;
	setEmuSpeed(0);
	cartInitSRAM();
	loadCart(emuFlags);
	{	// Modified in this repository: GG EEPROM cart detection by CRC32 (known titles; factual identifiers).
		// Runs after loadCart: the C checkMachine() above is a
		// no-op (NGP remnant), so gMachine is only valid once
		// loadCart's asm checkMachine has run.
		static const u32 eepCrcs[6] = {0x36EBCD6Du, 0x2DA8E943u, 0x3D8D0DD6u, 0xBB38CFD7u, 0x578A8A38u, 0xBCFB0E99u /* repo gg-eeprom-smoke.gg test fixture */};
		int i;
		eepromCart = 0;
		if (gMachine == HW_GG) {
			u32 crc = eeprom_crc32(rom, size);
			for (i = 0; i < 6; i++) {
				if (crc == eepCrcs[i]) eepromCart = 1;
			}
		}
	}
	gameInserted = true;
	int loadedSRAM = 0;
	if (emuSettings & AUTOLOAD_STATE) {
		loadedSRAM = loadStateChk();
	}
	if ((emuSettings & AUTOLOAD_NVRAM)
		&& loadedSRAM == 0) {
		loadNVRAM();
	}
	powerIsOn = true;
	closeMenu();
	return false;
}

void selectGame() {
	pauseEmulation = true;
	ui9();
	const RomHeader *rh = browseForFile();
	if (loadGame(rh)) {
		backOutOfMenu();
	}
	else {
		pauseEmulation = false;
	}
}

void viewNVRAM() {
	pauseEmulation = true;
	ui12();
	skipScroll();
	manageNVRAM();
	backOutOfMenu();
}

void viewSStates() {
	pauseEmulation = true;
	ui13();
	skipScroll();
	loadStateMenu();
	backOutOfMenu();
}

//---------------------------------------------------------------------------------
void loadBIOSes(void) {
	const RomHeader *bh;
	int n = 0;
	g_BIOSBASE_US = NULL;
	g_BIOSBASE_JP = NULL;
	g_BIOSBASE_GG = NULL;
	g_BIOSBASE_COLECO = NULL;
	g_BIOSBASE_MSX = NULL;
	while ((bh = findBios(n++))) {
		const u8 *dest = (const u8 *)bh + sizeof(RomHeader);
		if (bh->flags & GG_MODE) {
			g_BIOSBASE_GG = dest;
		}
		else if (bh->flags & COL_MODE) {
			g_BIOSBASE_COLECO = dest;
		}
		else if (bh->flags & MSX_MODE) {
			g_BIOSBASE_MSX = dest;
		}
		else if (bh->flags & COUNTRY) {
			g_BIOSBASE_JP = dest;
		}
		else {
			g_BIOSBASE_US = dest;
		}
	}
}

//---------------------------------------------------------------------------------
void checkMachine() {
/*	u8 newMachine = gMachineSet;
	if (newMachine == HW_AUTO) {
		if (ngpHeader->mode != 0) {
			newMachine = HW_NGPCOLOR;
		}
		else {
			newMachine = HW_NGPMONO;
		}
	}
	if (gMachine != newMachine) {
		gMachine = newMachine;
		if (gMachine == HW_NGPMONO) {
			gSOC = SOC_K1GE;
		}
		else {
			gSOC = SOC_K2GE;
		}
		machineInit();
	}*/
}

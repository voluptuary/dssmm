/* Boot-pipeline harness bridge: emulate only the cartridge boundary
   (SD sectors, RTC, keys, NOR flash) so the unmodified kernel and FatFs
   run exactly as built. Metadata layout matches
   scripts/boot_harness_common.py: 24-byte SAIR header at ROM+0x3FFFE8,
   SD image at ROM+0x400000.
     u32[3] packed: rtc_mode<<16 (lane keys/setinfo bits unused here)
     u32[4] key script (0 none, 1 A@180, 2 B@180, 3 A@600,
                        10 write-to-NOR walk, 11 NOR-delete walk,
                        12 NOR-format-confirm walk, 13 format walk)
     u32[5] fault word: bits0-3 SD mode, bits4-15 SD param,
                        bit16 seed the mock NOR catalog with one title,
                        bit17 hold the first NOR erase/program call until
                              any emulator key is pressed (screenshot point),
                        bit18 hold the first chip erase the same way. */
#include <gba_base.h>
#include <gba_input.h>
#include <string.h>
#include "ff.h"
#include "diskio.h"
#include "../source/ez_define.h"
#include "../source/ezkernel.h"

#define CARD_BASE ((const BYTE *)0x08400000)
#define CARD_META ((const volatile u32 *)0x083FFFE8)
#define META_RTC_MODE ((CARD_META[3] >> 16) & 0xFF)
#define META_KEY_SCRIPT CARD_META[4]

#define META_FAULT CARD_META[5]
#define FAULT_SD_MODE (META_FAULT & 0xF)
#define FAULT_SD_PARAM ((META_FAULT >> 4) & 0xFFF)
#define FAULT_NOR_SEED (META_FAULT & (1u << 16))
#define FAULT_NOR_HOLD (META_FAULT & (1u << 17))
#define FAULT_NOR_HOLD_CHIP (META_FAULT & (1u << 18))
static u32 sd_fault_calls;
static int sd_fault_injected(u32 sector, u32 count)
{
	sd_fault_calls++;
	switch(FAULT_SD_MODE)
	{
		case 1:
			return FAULT_SD_PARAM && (sd_fault_calls % FAULT_SD_PARAM) == 0;
		case 2:
			return sd_fault_calls <= FAULT_SD_PARAM;
		case 3: {
			u32 lo = FAULT_SD_PARAM, hi = lo + 64;
			return sector < hi && sector + count > lo;
		}
		default:
			return 0;
	}
}

#define CARD_MAGIC 0x52494153

/* Preserve the cart's conventional save marker in the ROM. mGBA does
   not inspect it; the host pre-seeds a .sav so its lazy SRAM mapping
   is backed by a VFile. Keep this referenced so link-time GC retains it. */
__attribute__((used)) static const volatile char save_type[] = "SRAM_V113";

DSTATUS __wrap_disk_initialize(BYTE drive)
{
	if(drive != 0 || CARD_META[0] != CARD_MAGIC)
		return STA_NOINIT;
	return 0;
}

DSTATUS __wrap_disk_status(BYTE drive)
{
	return __wrap_disk_initialize(drive);
}

DRESULT __wrap_disk_read(BYTE drive, BYTE *buffer, LBA_t sector, UINT count)
{
	if(drive != 0 || !count || sector >= CARD_META[1] ||
	   count > CARD_META[1] - sector)
		return RES_PARERR;
	if(sd_fault_injected(sector, count))
		return RES_ERROR;
	while(count--)
	{
		if(sector < CARD_META[2])
			memcpy(buffer, CARD_BASE + sector * 512, 512);
		else
			memset(buffer, 0, 512);
		buffer += 512;
		sector++;
	}
	return RES_OK;
}

DRESULT __wrap_disk_write(BYTE drive, const BYTE *buffer, LBA_t sector, UINT count)
{
	(void)buffer;
	if(drive != 0 || !count || sector >= CARD_META[1] ||
	   count > CARD_META[1] - sector)
		return RES_PARERR;
	return RES_OK;
}

void __wrap_SD_Disable(void) {}

void __wrap_Set_RTC_status(u16 status) { (void)status; }

u16 __wrap_SD_Response(void) { return 0; }

/* Packed metadata word 3 also carries the emulated FPGA version for the
   firmware-update gate: bits0-7 version, bits8-15 revision nibble. */
u16 __wrap_Read_FPGA_ver(void)
{
	return (u16)((CARD_META[3] & 0xFF) | (((CARD_META[3] >> 8) & 0xFF) << 12));
}

/* Read_FPGA_ver is inlined into the real Check_FW_update in its own
   translation unit, so wrap that entry point instead: preserve its
   ASC_DATA side effect, skip only when the emulated FPGA is current,
   and otherwise run the stock prompt (its version text then shows the
   emulated-hardware readback of 0 in mGBA). */
extern unsigned char *ASC_DATA;
extern unsigned char ASC_DATA_OLD[];
extern void __real_Check_FW_update(void);

void __wrap_Check_FW_update(void)
{
	unsigned fw = CARD_META[3] & 0xFF;
	unsigned rev = (CARD_META[3] >> 8) & 0xFF;
	int outdated = (rev == 0xA || rev == 0xB) ? fw < LX16_FW_built_in_ver
						  : fw < LX9_FW_built_in_ver;
	ASC_DATA = ASC_DATA_OLD;
	if(outdated)
		__real_Check_FW_update();
}

/* NOR SET/sav info: zeroed words are clamped by the kernel's own checks
   (language falls back to English, no pending save recovery). */
u16 __wrap_Read_SET_info(u32 offset)
{
	(void)offset;
	return 0;
}

void __wrap_Save_SET_info(u16 *buffer, u32 size)
{
	(void)buffer;
	(void)size;
}

u16 __wrap_Read_sav_info(u32 offset)
{
	(void)offset;
	return 0;
}

u8 __wrap_Save_sav_info(u16 *buffer, u32 size)
{
	(void)buffer;
	(void)size;
	return 1;
}

/* Note: Read_sav_info is inlined into Check_save_flag (same TU), so the
   emulated cart may show the stock save-error wait at boot; the harness
   default key script (B) dismisses it exactly as a user would. */

void __wrap_rtc_enable(void) {}
void __wrap_rtc_disenable(void) {}

int __wrap_rtc_gettime(u8 *time)
{
	static u32 rtc_calls;
	static u32 drift_total_seconds = 10 * 3600 + 47 * 60 + 23;
	rtc_calls++;
	if(META_RTC_MODE == 4)
	{
		if(rtc_calls & 1)
			return 1;
		time[0] = 0x10; time[1] = 0x47; time[2] = 0x23;
		return 0;
	}
	if(META_RTC_MODE == 5)
	{
		u32 tt = drift_total_seconds++;
		u32 h = (tt / 3600) % 24, m = (tt / 60) % 60, s = tt % 60;
		time[0] = (u8)(((h / 10) << 4) | (h % 10));
		time[1] = (u8)(((m / 10) << 4) | (m % 10));
		time[2] = (u8)(((s / 10) << 4) | (s % 10));
		return 0;
	}
	switch(META_RTC_MODE)
	{
		case 1:
			time[0] = 0x10; time[1] = 0x47; time[2] = 0x23;
			break;
		case 2:
			time[0] = 0xFF; time[1] = 0xFF; time[2] = 0xFF;
			break;
		case 3:
			time[0] = 0x23; time[1] = 0x59; time[2] = 0x58;
			break;
		default:
			time[0] = time[1] = time[2] = 0;
			break;
	}
	return 0;
}

/* ---- NOR flash mock (DSSMM_NOR_MOCK seam in source/NORflash_OP.c) ----
   Only the flash primitives are mocked; Loadfile2NOR, the delete/format
   flows, FatFs and all rendering are the production code. Erase/program
   succeed instantly unless a hold flag asks the first call to wait for an
   emulator key press, which is the deterministic screenshot point for the
   wait panels. Call counters land in SRAM512 (0x0E000000), which the
   pre-seeded mGBA save file backs, so the runner can assert flash traffic. */
#define NOR_SRAM ((volatile u8 *)0x0E000000)
#define NOR_SRAM_MAGIC 0x31524F4Eu /* "NOR1" little-endian */
static u32 nor_sram_get32(u32 word)
{
	u32 offset = word * 4;
	return (u32)NOR_SRAM[offset] |
		((u32)NOR_SRAM[offset + 1] << 8) |
		((u32)NOR_SRAM[offset + 2] << 16) |
		((u32)NOR_SRAM[offset + 3] << 24);
}
static void nor_sram_set32(u32 word, u32 value)
{
	u32 offset = word * 4;
	NOR_SRAM[offset] = (u8)value;
	NOR_SRAM[offset + 1] = (u8)(value >> 8);
	NOR_SRAM[offset + 2] = (u8)(value >> 16);
	NOR_SRAM[offset + 3] = (u8)(value >> 24);
}
static void nor_sram_init(void)
{
	static u32 nor_sram_ready;
	u32 i;
	if(nor_sram_ready)
		return;
	/* Keep the SRAM detection marker in the ROM (mGBA sizes the save
	   file from it; an unreferenced static is garbage-collected). */
	(void)save_type[0];
	for(i = 0; i < 32; i++)
		NOR_SRAM[i] = 0;
	nor_sram_set32(0, NOR_SRAM_MAGIC);
	nor_sram_ready = 1;
}
static void nor_mock_hold_once(int chip_erase)
{
	static u8 block_hold_done, chip_hold_done;
	const volatile u16 *keyinput = (const volatile u16 *)0x04000130;
	if(chip_erase)
	{
		if(chip_hold_done || !FAULT_NOR_HOLD_CHIP)
			return;
		chip_hold_done = 1;
	}
	else
	{
		if(block_hold_done || !FAULT_NOR_HOLD)
			return;
		block_hold_done = 1;
	}
	nor_sram_init();
	nor_sram_set32(5, 1); /* held: waiting for the release key */
	while((*keyinput & 0x03FF) == 0x03FF)
	{
	}
	while((*keyinput & 0x03FF) != 0x03FF)
	{
	}
	nor_sram_set32(5, 2); /* released */
}

u8 NOR_MockBlockErase(u32 block_add)
{
	(void)block_add;
	nor_sram_init();
	nor_sram_set32(1, nor_sram_get32(1) + 1);
	nor_mock_hold_once(0);
	return 1;
}
int NOR_MockWrite32(u32 address, u8 *buffer, u32 size)
{
	(void)address;
	(void)buffer;
	nor_sram_init();
	nor_sram_set32(2, nor_sram_get32(2) + 1);
	nor_sram_set32(3, nor_sram_get32(3) + size);
	return 1;
}
u16 NOR_MockReadId(void) { return 0x223D; }

/* The mock TU sees f_* as NOR_MockF*; delegate to the real FatFs on the
   virtual SD image so reads come from the actual card image. */
extern FRESULT __real_f_open(FIL *fp, const TCHAR *path, BYTE mode);
extern FRESULT __real_f_close(FIL *fp);
extern FRESULT __real_f_read(FIL *fp, void *buff, UINT btr, UINT *br);
extern FRESULT __real_f_lseek(FIL *fp, FSIZE_t ofs);
int NOR_MockFOpen(FIL *file, const TCHAR *path, BYTE mode)
{
	return (int)__real_f_open(file, path, mode);
}
int NOR_MockFClose(FIL *file) { return (int)__real_f_close(file); }
int NOR_MockFRead(FIL *file, void *buffer, UINT count, UINT *read)
{
	return (int)__real_f_read(file, buffer, count, read);
}
int NOR_MockFLseek(FIL *file, u32 offset)
{
	return (int)__real_f_lseek(file, (FSIZE_t)offset);
}
u32 NOR_MockFSize(FIL *file) { return (u32)file->obj.objsize; }
FRESULT __wrap_f_open(FIL *fp, const TCHAR *path, BYTE mode)
{
	return __real_f_open(fp, path, mode);
}
FRESULT __wrap_f_close(FIL *fp) { return __real_f_close(fp); }
FRESULT __wrap_f_read(FIL *fp, void *buff, UINT btr, UINT *br)
{
	return __real_f_read(fp, buff, btr, br);
}
FRESULT __wrap_f_lseek(FIL *fp, FSIZE_t ofs) { return __real_f_lseek(fp, ofs); }

/* Mock NOR catalog: the bridge owns the persistent copy (the flash-backed
   info area cannot exist in mGBA), Read_NOR_info republishes it into the
   kernel's pNorFS exactly as the stock reader copies flash to RAM, and
   Save_NOR_info_with_art_path captures the kernel's updated catalog. */
#define MOCK_NOR_BLOCK_SIZE 0x00020000u
#define MOCK_NOR_CAPACITY_BYTES 0x04000000u
static FM_NOR_FS mock_catalog[MAX_NOR] __attribute__((section(".ewram"), aligned(4)));
static u8 mock_catalog_seeded;
extern u32 gl_norOffset;
static void mock_catalog_seed_once(void)
{
	if(mock_catalog_seeded)
		return;
	mock_catalog_seeded = 1;
	if(!FAULT_NOR_SEED)
		return;
	memset(&mock_catalog[0], 0, sizeof(mock_catalog[0]));
	strcpy(mock_catalog[0].filename, "ATEST.GBA");
	mock_catalog[0].rompage = 0;
	mock_catalog[0].filesize = 0x00200000u; /* 16 blocks: a real delete walk */
	memcpy(mock_catalog[0].gamename, "ATEST", 5);
	memcpy(&mock_catalog[0].gamename[12], "ATST", 4);
}
void __wrap_Read_NOR_info(void)
{
	mock_catalog_seed_once();
	memcpy(pNorFS, mock_catalog, sizeof(mock_catalog));
}
/* mGBA cannot model reads from the cartridge's NOR-mapped ROM window.
   Keep the production UI, erase and catalog-save paths, but replace only
   the mapped-header scan with the entries maintained by this mock catalog. */
u32 __wrap_GetFileListFromNor(void)
{
	u32 count = 0, offset = 0;
	while(count < MAX_NOR && pNorFS[count].filesize)
	{
		u32 size = pNorFS[count].filesize;
		if(size < MOCK_NOR_BLOCK_SIZE || (size % MOCK_NOR_BLOCK_SIZE) != 0 ||
			size > MOCK_NOR_CAPACITY_BYTES - offset)
			break;
		offset += size;
		count++;
	}
	gl_norOffset = offset;
	return count;
}
u8 __wrap_Save_NOR_info_with_art_path(u16 *buffer, u32 size, u32 slot,
	const char *art_path, u8 clear_art_paths)
{
	(void)slot;
	(void)art_path;
	nor_sram_init();
	nor_sram_set32(6, nor_sram_get32(6) + 1);
	if(!buffer || size != sizeof(mock_catalog))
	{
		if(clear_art_paths)
			memset(mock_catalog, 0, sizeof(mock_catalog));
		return 1;
	}
	if(clear_art_paths)
		memset(mock_catalog, 0, sizeof(mock_catalog));
	else
		memcpy(mock_catalog, buffer, sizeof(mock_catalog));
	return 1;
}
const char *__wrap_Read_NOR_art_path(u32 slot)
{
	(void)slot;
	return "";
}
u8 NOR_MockChipErase(void)
{
	nor_sram_init();
	nor_sram_set32(4, nor_sram_get32(4) + 1);
	nor_mock_hold_once(1);
	/* The catalog lives outside NOR; only the save wrapper may change it. */
	return 1;
}
u8 __wrap_Chip_Erase(void) { return NOR_MockChipErase(); }

static u32 key_scan_count;
static u16 key_prev_held, key_down_edge, key_up_edge;

typedef struct { u32 at; u16 keys; } KeyEvent;
/* Menu walks driven by scan count. The wrapped keysDownRepeat returns
   edges only, so a 30-scan press moves a menu exactly once. Write/delete
   walks use one-second gaps after boot; longer format/menu walks retain
   six-second gaps so transitions cannot swallow an event. */
static const KeyEvent script_write[] = { /* start -> SD -> file menu -> Write NOR clean */
	{420, KEY_DOWN}, {480, KEY_A}, {540, KEY_A},
	{600, KEY_DOWN}, {660, KEY_DOWN}, {720, KEY_A},
};
static const KeyEvent script_last_played_write[] = { /* start -> Last Played -> Write NOR clean */
	{420, KEY_A}, {540, KEY_DOWN}, {600, KEY_DOWN}, {660, KEY_A},
};
static const KeyEvent script_delete[] = { /* start -> NOR -> mgmt menu -> Delete */
	{420, KEY_DOWN}, {480, KEY_RIGHT}, {540, KEY_A},
	{600, KEY_A}, {660, KEY_DOWN}, {720, KEY_A},
};
static const KeyEvent script_format[] = { /* start -> NOR -> mgmt -> Format (confirm) */
	{420, KEY_DOWN}, {780, KEY_RIGHT}, {1140, KEY_A},
	{1500, KEY_A}, {1860, KEY_DOWN}, {2220, KEY_DOWN}, {2580, KEY_A},
};
static const KeyEvent script_format_go[] = { /* format, then confirm with A */
	{420, KEY_DOWN}, {780, KEY_RIGHT}, {1140, KEY_A},
	{1500, KEY_A}, {1860, KEY_DOWN}, {2220, KEY_DOWN}, {2580, KEY_A},
	{3060, KEY_A},
};
static const KeyEvent script_menu_walk[] = { /* move highlight to Format */
	{420, KEY_DOWN}, {780, KEY_RIGHT}, {1140, KEY_A},
	{1500, KEY_A}, {1860, KEY_DOWN}, {2220, KEY_DOWN},
};
static const KeyEvent script_boot_menu_walk[] = { /* move to Write to NOR */
	{420, KEY_DOWN}, {780, KEY_A}, {1140, KEY_A},
	{1500, KEY_DOWN}, {1860, KEY_DOWN},
};
static u16 key_script_held(void)
{
	unsigned start, button;
	if(META_KEY_SCRIPT == 0)
		return 0;
	if(META_KEY_SCRIPT >= 10)
	{
		const KeyEvent *events = script_write;
		unsigned count = sizeof(script_write) / sizeof(script_write[0]);
		unsigned i;
		if(META_KEY_SCRIPT == 11)
		{
			events = script_delete;
			count = sizeof(script_delete) / sizeof(script_delete[0]);
		}
		else if(META_KEY_SCRIPT == 12)
		{
			events = script_format;
			count = sizeof(script_format) / sizeof(script_format[0]);
		}
		else if(META_KEY_SCRIPT == 13)
		{
			events = script_format_go;
			count = sizeof(script_format_go) / sizeof(script_format_go[0]);
		}
		else if(META_KEY_SCRIPT == 14)
		{
			events = script_menu_walk;
			count = sizeof(script_menu_walk) / sizeof(script_menu_walk[0]);
		}
		else if(META_KEY_SCRIPT == 15)
		{
			events = script_boot_menu_walk;
			count = sizeof(script_boot_menu_walk) /
				sizeof(script_boot_menu_walk[0]);
		}
		else if(META_KEY_SCRIPT == 16)
		{
			events = script_last_played_write;
			count = sizeof(script_last_played_write) /
				sizeof(script_last_played_write[0]);
		}
		else if(META_KEY_SCRIPT != 10)
			return 0;
		for(i = 0; i < count; i++)
			if(key_scan_count >= events[i].at &&
			   key_scan_count < events[i].at + 30)
				return events[i].keys;
		return 0;
	}
	if(META_KEY_SCRIPT == 4)
	{
		if(key_scan_count < 180 || key_scan_count >= 480)
			return 0;
		return ((key_scan_count / 3) & 1) ? KEY_A : 0;
	}
	if(META_KEY_SCRIPT == 5)
	{
		if(key_scan_count < 400)
			return KEY_R;
		if(key_scan_count < 440)
			return KEY_A;
		return 0;
	}
	start = META_KEY_SCRIPT == 3 ? 600 : 180;
	button = META_KEY_SCRIPT == 2 ? KEY_B : KEY_A;
	return key_scan_count >= start && key_scan_count < start + 40 ? button : 0;
}

void __wrap_scanKeys(void)
{
	u16 held = key_script_held();
	key_down_edge = held & ~key_prev_held;
	key_up_edge = key_prev_held & ~held;
	key_prev_held = held;
	key_scan_count++;
}

u16 __wrap_keysDown(void) { return key_down_edge; }
u16 __wrap_keysUp(void) { return key_up_edge; }
u16 __wrap_keysDownRepeat(void) { return key_down_edge; }
u16 __wrap_keysHeld(void) { return key_prev_held; }

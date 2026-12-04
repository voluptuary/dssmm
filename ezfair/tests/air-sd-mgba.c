/* mGBA fixture: bridge a read-only SD image to the AIR FatFs disk interface. */
#include <gba_base.h>
#include <gba_input.h>
#include <string.h>
#include "ff.h"
#include "diskio.h"
#include "../source/ez_define.h"

#define CARD_BASE ((const BYTE *)0x08400000)
#define CARD_META ((const volatile u32 *)0x083ffff0)
#define TRACE ((volatile u8 *)0x0e000000)

/* Keep stock mGBA's save autodetection on SRAM without requiring a BIOS. */
static const volatile char save_type[] = "SRAM_V113";

DSTATUS __wrap_disk_initialize(BYTE drive)
{
	return drive == 0 && CARD_META[0] == 0x52494153 ? STA_PROTECT : STA_NOINIT;
}

DSTATUS __wrap_disk_status(BYTE drive)
{
	return __wrap_disk_initialize(drive);
}

DRESULT __wrap_disk_read(BYTE drive, BYTE *buffer, LBA_t sector, UINT count)
{
	if(drive != 0 || !count || sector >= CARD_META[1] || count > CARD_META[1] - sector)
		return RES_PARERR;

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
	(void)sector;
	(void)count;
	return drive == 0 ? RES_WRPRT : RES_PARERR;
}

void __wrap_SD_Disable(void) {}
void __wrap_Set_RTC_status(u16 status) { (void)status; }
void __wrap_Check_FW_update(void) {}
void __wrap_rtc_enable(void) {}
void __wrap_rtc_disenable(void) {}
int __wrap_rtc_gettime(u8 *time) { memset(time, 0, 3); return 0; }
u16 __wrap_Read_SET_info(u32 offset)
{
	if(offset == address_show_Thumbnail)
		return CARD_META[3] == 3 ? 2 : CARD_META[3] != 0;
	return offset == 61 ? 0x6123 : 0;
}

void __wrap_Save_SET_info(u16 *settings, u32 size)
{
	if(size != 0x200 || settings[61] != 0x6123 || TRACE[15] >= 3)
	{
		TRACE[15] = 0xff;
		return;
	}
	TRACE[16 + TRACE[15]++] = 0x50 + settings[address_show_Thumbnail];
}
u16 __wrap_Read_sav_info(u32 offset) { (void)offset; return 0; }

FRESULT __real_f_mount(FATFS *fs, const TCHAR *path, BYTE immediately);

static int file_bytes_match(const char *path, const char *expected, UINT size)
{
	FIL file;
	char bytes[16];
	UINT read;
	if(f_open(&file, path, FA_READ) != FR_OK)
		return 0;
	FRESULT result = f_read(&file, bytes, size, &read);
	f_close(&file);
	return result == FR_OK && read == size && memcmp(bytes, expected, size) == 0;
}

FRESULT __wrap_f_mount(FATFS *fs, const TCHAR *path, BYTE immediately)
{
	return __real_f_mount(fs, path, immediately);
}

u32 __wrap_Check_cheat_file(TCHAR *name)
{
	FIL file;
	char code[4];
	UINT read;
	if(f_open(&file, name, FA_READ) == FR_OK)
	{
		if(f_lseek(&file, 0xac) == FR_OK &&
		   f_read(&file, code, sizeof(code), &read) == FR_OK &&
		   read == sizeof(code))
			TRACE[4] = memcmp(code, "ARFX", sizeof(code)) == 0 ? 0xd4 : 0xe5;
		f_close(&file);
	}
	return 0;
}

/* Probe independently of menu timing, using the production FatFs and disk glue. */
static void __attribute__((constructor)) air_sd_probe(void)
{
	FATFS filesystem;
	TRACE[0] = save_type[0];
	TRACE[15] = 0;
	TRACE[1] = __real_f_mount(&filesystem, "", 1) == FR_OK ? 0xa1 : 0;
	if(TRACE[1] && CARD_META[3])
	{
		TRACE[2] = file_bytes_match("/SYSTEM/PLUG/nes.bin", "AIR POGO", 8) ? 0xb2 : 0;
		TRACE[3] = file_bytes_match("/ROMS/PROBE.NES", "NES\x1a", 4) ? 0xc3 : 0;
		__wrap_Check_cheat_file("AIRTEST.GBA");
	}
}

FRESULT __real_f_chdir(const TCHAR *path);

FRESULT __wrap_f_chdir(const TCHAR *path)
{
	FRESULT result = __real_f_chdir(path);
	if(CARD_META[3] && TRACE[8] == 0xb8 && result == FR_OK && !strcmp(path, "/ROMS"))
		TRACE[9] = 0xc9;
	return result;
}

void __real_scanKeys(void);
u16 __real_keysDown(void);
u16 __real_keysUp(void);
u16 __real_keysDownRepeat(void);

static u16 scripted_key;
static u16 previous_key;

u16 __wrap_keysDown(void)
{
	return CARD_META[3] ? scripted_key & ~previous_key : __real_keysDown();
}

u16 __wrap_keysDownRepeat(void)
{
	return CARD_META[3] ? scripted_key & ~previous_key : __real_keysDownRepeat();
}

u16 __wrap_keysUp(void)
{
	return CARD_META[3] ? previous_key & ~scripted_key : __real_keysUp();
}

static void Replay_browser_input(void)
{
	static const u16 sequence[] = {
		KEY_DOWN, KEY_UP, KEY_R, KEY_R, KEY_R, KEY_A, KEY_DOWN, KEY_DOWN, KEY_DOWN,
		KEY_UP, KEY_UP, KEY_UP, KEY_SELECT, KEY_SELECT, KEY_SELECT
	};
	static unsigned int poll;
	previous_key = scripted_key;
	scripted_key = 0;
	if(TRACE[5] != 0xe5)
		return;

	// Each edge is visible for one scan, with release and idle scans between keys.
	unsigned int step = poll / 6;
	unsigned int count = CARD_META[3] == 2 ? sizeof(sequence) / sizeof(sequence[0]) : 9;
	if(step < count)
	{
		if(poll % 6 == 0)
			scripted_key = sequence[step];
		poll++;
	}
}

static int header_matches(const volatile u16 *pixels, const u16 *background)
{
	// The themed page title occupies the first 90 pixels of the header.
	for(unsigned int y = 2; y < 14; y++)
		for(unsigned int x = 5; x < 90; x++)
			if(pixels[y * 240 + x] != background[y * 240 + x])
				return 0;
	return 1;
}

void __wrap_scanKeys(void)
{
	__real_scanKeys();
	if(!CARD_META[3])
		return;
	Replay_browser_input();

	const volatile u16 *pixels = VideoBuffer;
	const u16 *background = gImage_SD;
	const unsigned int row0 = 21 * 240 + 110;
	const unsigned int row1 = 35 * 240 + 110;
	const unsigned int divider = 18 * 240 + 110;
	if(pixels[divider] != background[divider] || !background[divider])
		return;

	if(header_matches(pixels, gImage_RECENTLY))
	{
		if(TRACE[7] == 0xa7 && pixels[row0] == gl_color_selectBG_sd &&
		   pixels[row1] != gl_color_selectBG_sd)
			TRACE[8] = 0xb8;
		return;
	}
	if(!header_matches(pixels, background))
		return;

	const unsigned int sample = 90 * 240;
	const int box = CARD_META[3] == 2;
	if(box && TRACE[9] == 0xc9 && pixels[sample + 140] == 0x2710 &&
	   pixels[sample + 141] == background[sample + 141] &&
	   (pixels[sample + 142] & 0x7fff) == 0 &&
	   pixels[sample + 130] == background[sample + 130] &&
	   pixels[sample + 219] == 0x2710 &&
	   pixels[sample + 220] == background[sample + 220])
		TRACE[14] = 0xbe;
	if(TRACE[10] == 0xda && pixels[sample + (box ? 140 : 130)] == (box ? 0x29b4 : 0x031a))
		TRACE[11] = 0xeb;
	if(TRACE[11] == 0xeb && pixels[sample + (box ? 140 : 130)] == (box ? 0x544a : 0x5615))
		TRACE[12] = 0xfc;
	if(TRACE[12] == 0xfc && pixels[sample + 130] == 0x1703)
		TRACE[13] = 0xad;
	if(box && TRACE[13] == 0xad)
	{
		const u16 left = pixels[sample + 130];
		const u16 center = pixels[sample + 140];
		if(TRACE[15] == 1 && left == background[sample + 130] && center == background[sample + 140])
			TRACE[19] = 0x60;
		if(TRACE[15] == 2 && left == 0x6194 && center == 0x6194)
			TRACE[20] = 0x62;
		if(TRACE[15] == 3 && left == background[sample + 130] && center == 0x2710)
			TRACE[21] = 0x63;
	}
	if(CARD_META[3] == 3 && TRACE[9] == 0xc9 && pixels[sample + 130] == 0x6194)
		TRACE[14] = 0xbf;

	if(pixels[row0] == gl_color_selectBG_sd && pixels[row1] == background[row1])
	{
		if(TRACE[6] == 0xf6)
			TRACE[7] = 0xa7;
		TRACE[5] = 0xe5;
	}
	if(TRACE[5] == 0xe5 && pixels[row0] == background[row0] &&
	   pixels[row1] == gl_color_selectBG_sd)
	{
		TRACE[6] = 0xf6;
		if(TRACE[9] == 0xc9)
			TRACE[10] = 0xda;
	}
}

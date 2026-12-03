/* Host test for the AIR save writer's full-size and failure reporting. */
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ff.h"
#include "diskio.h"

typedef uint32_t u32;
typedef uint8_t u8;
#define IWRAM_CODE
static u8 pReadCache[0x20000];

#define SRAMSaver 0U
void SetRampage(uint16_t page);
void ReadSram(uint32_t address, uint8_t *data, uint32_t size);

/* The host test includes the exact AIR SavefileWrite() and Save_savefile()
   bodies extracted by scripts/test-savefile-host.sh. */
#include SAVEFILEWRITE_IMPL
#include SAVESAVEFILE_IMPL

#define TEST_SECTORS 4096U
#define SECTOR_SIZE 512U
static BYTE disk[TEST_SECTORS * SECTOR_SIZE];
static FATFS fs;
static long fail_at = -1;
static long write_calls;
static int injected_failure;
static int inject_next_sram_write;
static int failures;

void SetRampage(uint16_t page) { (void)page; }
void ReadSram(uint32_t address, uint8_t *data, uint32_t size)
{
	(void)address;
	memset(data, 0x5A, size);
	if(inject_next_sram_write)
	{
		fail_at = write_calls;
		inject_next_sram_write = 0;
	}
}

#define CHECK(condition, message) do { \
	if(condition) printf("  ok    %s\n", message); \
	else { printf("  FAIL  %s\n", message); failures++; } \
} while(0)

DSTATUS disk_initialize(BYTE pdrv) { return pdrv == 0 ? 0 : STA_NOINIT; }
DSTATUS disk_status(BYTE pdrv) { return pdrv == 0 ? 0 : STA_NOINIT; }

DRESULT disk_read(BYTE pdrv, BYTE *buffer, LBA_t sector, UINT count)
{
	if(pdrv != 0 || sector > TEST_SECTORS || count > TEST_SECTORS - sector)
		return RES_PARERR;
	memcpy(buffer, disk + (size_t)sector * SECTOR_SIZE, (size_t)count * SECTOR_SIZE);
	return RES_OK;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buffer, LBA_t sector, UINT count)
{
	long call = write_calls++;
	if(pdrv != 0 || sector > TEST_SECTORS || count > TEST_SECTORS - sector)
		return RES_PARERR;
	if(call == fail_at)
	{
		injected_failure = 1;
		return RES_ERROR;
	}
	memcpy(disk + (size_t)sector * SECTOR_SIZE, buffer, (size_t)count * SECTOR_SIZE);
	return RES_OK;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE command, void *buffer)
{
	if(pdrv != 0)
		return RES_PARERR;
	switch(command)
	{
		case CTRL_SYNC: return RES_OK;
		case GET_SECTOR_COUNT: *(LBA_t *)buffer = TEST_SECTORS; return RES_OK;
		case GET_SECTOR_SIZE: *(WORD *)buffer = SECTOR_SIZE; return RES_OK;
		case GET_BLOCK_SIZE: *(DWORD *)buffer = 1; return RES_OK;
		default: return RES_PARERR;
	}
}

DWORD get_fattime(void)
{
	return ((DWORD)(2026 - 1980) << 25) | ((DWORD)10 << 21) | ((DWORD)16 << 16);
}

static void check(FRESULT result, const char *message)
{
	if(result != FR_OK)
	{
		fprintf(stderr, "FAIL: %s (FatFs result %u)\n", message, (unsigned)result);
		exit(2);
	}
}

static void format_volume(void)
{
	MKFS_PARM options;
	BYTE work[4096];
	memset(disk, 0, sizeof(disk));
	memset(&options, 0, sizeof(options));
	options.fmt = FM_FAT | FM_SFD;
	check(f_mkfs("0:", &options, work, sizeof(work)), "format in-memory FAT volume");
	check(f_mount(&fs, "0:", 1), "mount formatted volume");
	check(f_mkdir("/SAVER"), "create save directory");
}

static void test_full_size_writes(void)
{
	static const u32 sizes[] = {0x200, 0x400, 0x800, 0x1000, 0x8000, 0x18000};
	unsigned int index;

	for(index = 0; index < sizeof(sizes) / sizeof(sizes[0]); index++)
	{
		char path[64];
		FIL file;
		FILINFO info;
		FRESULT result;
		UINT bytes_read = 0;
		u8 contents[0x18000];
		snprintf(path, sizeof(path), "0:/SAVER/SIZE%u.SAV", index);
		CHECK(SavefileWrite(path, sizes[index]) == 1, "save write reports success");
		result = f_stat(path, &info);
		CHECK(result == FR_OK && info.fsize == sizes[index],
			"save write stores the requested full size");
		if(result == FR_OK && info.fsize == sizes[index])
		{
			check(f_open(&file, path, FA_READ), "open the new save");
			check(f_read(&file, contents, sizeof(contents), &bytes_read),
				"read the new save");
			check(f_close(&file), "close the new save");
			CHECK(bytes_read == sizes[index], "read back the complete new save");
			CHECK(memchr(contents, 0xFF, sizes[index]) != NULL &&
				memchr(contents, 0x00, sizes[index]) == NULL,
				"new save contents are initialized to 0xFF");
		}
	}

	CHECK(SavefileWrite("0:/SAVER/ZERO.SAV", 0) == 0xFF,
		"zero-size save is rejected without creating a file");
}

static void test_long_filename(void)
{
	char path[300];
	char name[256];
	FILINFO info;
	memset(name, 's', 240);
	memcpy(name + 240, ".SAV", 5);
	snprintf(path, sizeof(path), "0:/SAVER/%s", name);
	CHECK(SavefileWrite(path, 0x8000) == 1,
		"save write supports the complete FatFs long filename");
	CHECK(f_stat(path, &info) == FR_OK && info.fsize == 0x8000,
		"long-filename save is discoverable at its full size");
}

static void test_write_failure_reports_zero(void)
{
	long clean_write_count;
	long position;
	int failures_seen = 0;

	format_volume();
	write_calls = 0;
	fail_at = -1;
	injected_failure = 0;
	CHECK(SavefileWrite("0:/SAVER/COUNT.SAV", 0x8000) == 1,
		"baseline save succeeds before the failure sweep");
	clean_write_count = write_calls;

	for(position = 0; position < clean_write_count; position++)
	{
		FILINFO info;
		format_volume();
		write_calls = 0;
		fail_at = position;
		injected_failure = 0;
		if(SavefileWrite("0:/SAVER/FAIL.SAV", 0x8000) == 0)
			failures_seen++;
		fail_at = -1;
		(void)info;
	}
	CHECK(clean_write_count > 0, "save operation performs disk writes");
	CHECK(failures_seen == clean_write_count,
		"every injected SD write error is reported as a failed save");
}

static void test_sram_save(void)
{
	FIL file;
	FILINFO info;
	UINT bytes_read = 0;
	u8 contents[0x20000];
	FRESULT result;

	format_volume();
	CHECK(Save_savefile("0:/SAVER/SRAM.SAV", 0x8000) == 1,
		"SRAM save reports success");
	result = f_stat("0:/SAVER/SRAM.SAV", &info);
	CHECK(result == FR_OK && info.fsize == 0x8000,
		"SRAM save stores the requested full size");
	if(result == FR_OK)
	{
		check(f_open(&file, "0:/SAVER/SRAM.SAV", FA_READ), "open the SRAM save");
		check(f_read(&file, contents, sizeof(contents), &bytes_read),
			"read the SRAM save");
		check(f_close(&file), "close the SRAM save");
		CHECK(bytes_read == 0x8000 && contents[0] == 0x5A && contents[0x7FFF] == 0x5A,
			"SRAM save contains the staged cartridge bytes");
	}

	format_volume();
	CHECK(Save_savefile("0:/SAVER/BIG.SAV", 0x20000) == 1,
		"multi-bank SRAM save reports success");
	result = f_stat("0:/SAVER/BIG.SAV", &info);
	CHECK(result == FR_OK && info.fsize == 0x20000,
		"multi-bank SRAM save stores both 64 KiB banks");

	format_volume();
	write_calls = 0;
	fail_at = -1;
	injected_failure = 0;
	inject_next_sram_write = 1;
	CHECK(Save_savefile("0:/SAVER/FAULT.SAV", 0x8000) == 0,
		"an injected SRAM-to-SD failure is reported as a failed save");
	CHECK(injected_failure, "the SRAM save fault reached the SD writer");
}

int main(void)
{
	printf("[save-file creation, full size, long names and failure reporting]\n");
	format_volume();
	test_full_size_writes();
	test_long_filename();
	test_write_failure_reports_zero();
	test_sram_save();
	printf("%s (%d failure%s)\n", failures ? "FAILED" : "PASSED",
		failures, failures == 1 ? "" : "s");
	return failures ? 1 : 0;
}

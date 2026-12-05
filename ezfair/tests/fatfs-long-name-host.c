/* Host test for AIR FatFs long-name identity and the launcher's bounded
   display/alias records. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ff.h"
#include "diskio.h"
#include "launcher_names.h"
#include "air_settings.h"

#define TEST_SECTORS 4096U
#define SECTOR_SIZE 512U
static unsigned char disk[TEST_SECTORS * SECTOR_SIZE];
static FATFS fs;

static void check(int condition, const char *message)
{
	if(!condition)
	{
		fprintf(stderr, "FAIL: %s\n", message);
		exit(1);
	}
}

DSTATUS disk_initialize(BYTE pdrv) { return (pdrv == 0) ? 0 : STA_NOINIT; }
DSTATUS disk_status(BYTE pdrv) { return (pdrv == 0) ? 0 : STA_NOINIT; }

DRESULT disk_read(BYTE pdrv, BYTE *buffer, LBA_t sector, UINT count)
{
	if((pdrv != 0) || (sector > TEST_SECTORS) || (count > TEST_SECTORS - sector))
		return RES_PARERR;
	memcpy(buffer, disk + (size_t)sector * SECTOR_SIZE, (size_t)count * SECTOR_SIZE);
	return RES_OK;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buffer, LBA_t sector, UINT count)
{
	if((pdrv != 0) || (sector > TEST_SECTORS) || (count > TEST_SECTORS - sector))
		return RES_PARERR;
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
		case GET_SECTOR_COUNT: *(LBA_t*)buffer = TEST_SECTORS; return RES_OK;
		case GET_SECTOR_SIZE: *(WORD*)buffer = SECTOR_SIZE; return RES_OK;
		case GET_BLOCK_SIZE: *(DWORD*)buffer = 1; return RES_OK;
		default: return RES_PARERR;
	}
}

DWORD get_fattime(void)
{
	return ((DWORD)(2026 - 1980) << 25) | ((DWORD)1 << 21) | ((DWORD)1 << 16);
}

static void write_file(const char *path, const char *contents)
{
	FIL file;
	UINT written = 0;
	UINT length = (UINT)strlen(contents);
	check(f_open(&file, path, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK, "create test file");
	check(f_write(&file, contents, length, &written) == FR_OK && written == length,
		"write test file contents");
	check(f_close(&file) == FR_OK, "close test file");
}

static void find_alias(const char *directory, const char *long_name,
	char *alias, size_t alias_size)
{
	DIR dir;
	FILINFO info;
	int found = 0;
	check(f_opendir(&dir, directory) == FR_OK, "open directory for alias lookup");
	while(f_readdir(&dir, &info) == FR_OK && info.fname[0])
	{
		if(strcmp(info.fname, long_name) == 0)
		{
			size_t length = strlen(info.altname);
			check(length > 0 && length < alias_size,
				"FatFs supplies a bounded SFN alias for the long name");
			memcpy(alias, info.altname, length + 1);
			found = 1;
			break;
		}
	}
	check(f_closedir(&dir) == FR_OK, "close directory after alias lookup");
	check(found, "find the long-name entry");
}

static void test_prefix_collision_uses_alias(void)
{
	/* Both names share the 99-byte display field. The short one fits exactly;
	   the longer one must be addressed through its unique FatFs alias. */
	char exact_name[100];
	char long_name[128];
	char exact_path[128];
	char long_path[160];
	char alias[16];
	char alias_path[40];
	char record_display[100];
	char record_alias[16];
	struct { char filename[100]; char altname[16]; } file_record;
	FIL file;
	FILINFO info;

	memset(exact_name, 'a', 95);
	memcpy(exact_name + 95, ".TXT", 5);
	snprintf(long_name, sizeof(long_name), "%s_extra.BIN", exact_name);
	snprintf(exact_path, sizeof(exact_path), "0:/%s", exact_name);
	snprintf(long_path, sizeof(long_path), "0:/%s", long_name);

	write_file(exact_path, "short");
	write_file(long_path, "longer");
	find_alias("0:/", long_name, alias, sizeof(alias));
	snprintf(alias_path, sizeof(alias_path), "0:/%s", alias);

	check(LauncherStoreName(file_record.filename, sizeof(file_record.filename),
		file_record.altname, sizeof(file_record.altname), exact_name, ""),
		"store the exact-width short name without an alias");
	check(strcmp(file_record.filename, exact_name) == 0 && file_record.altname[0] == 0,
		"exact-width records keep their full display name");
	check(strcmp(LauncherIoName(file_record.filename, file_record.altname), exact_name) == 0,
		"exact-width records address the original name");

	check(LauncherStoreName(file_record.filename, sizeof(file_record.filename),
		file_record.altname, sizeof(file_record.altname), long_name, alias),
		"store the over-width long name with its alias");
	check(strlen(file_record.filename) == sizeof(file_record.filename) - 1 &&
		strcmp(file_record.altname, alias) == 0,
		"over-width records truncate only the display field");
	check(strcmp(LauncherIoName(file_record.filename, file_record.altname), alias) == 0,
		"over-width records address the unique alias, not the shared prefix");

	check(f_open(&file, exact_path, FA_READ) == FR_OK, "open the short sibling by full name");
	check(f_size(&file) == 5, "the short sibling has its own contents");
	check(f_close(&file) == FR_OK, "close the short sibling");

	check(f_open(&file, alias_path, FA_READ) == FR_OK, "open the long sibling by its alias");
	check(f_size(&file) == 6, "the alias resolves the long sibling");
	check(f_close(&file) == FR_OK, "close the long sibling");

	check(f_unlink(alias_path) == FR_OK, "delete the long sibling by its alias");
	check(f_stat(alias_path, &info) == FR_NO_FILE, "the alias target is gone");
	check(f_stat(exact_path, &info) == FR_OK, "the short sibling survives alias deletion");

	/* A long record without an alias is rejected rather than mis-addressed. */
	memset(record_display, 'x', sizeof(record_display));
	memset(record_alias, 'y', sizeof(record_alias));
	check(!LauncherStoreName(record_display, sizeof(record_display),
		record_alias, sizeof(record_alias), long_name, ""),
		"long names without an alias are rejected");
	check(!LauncherStoreName(record_display, sizeof(record_display),
		record_alias, sizeof(record_alias), long_name, NULL),
		"a null alias is rejected for a long name");
}

static void test_long_directory_resolution(void)
{
	char directory_name[128];
	char alias[16];
	char alias_path[40];
	char record_display[100];
	char record_alias[16];
	DIR dir;
	FILINFO info;
	int found = 0;

	memset(directory_name, 'd', 110);
	directory_name[110] = 0;
	check(strlen(directory_name) > 99,
		"build a directory name beyond the launcher display field");

	char path[160];
	snprintf(path, sizeof(path), "0:/%s", directory_name);
	check(f_mkdir(path) == FR_OK, "create a long-name directory");
	find_alias("0:/", directory_name, alias, sizeof(alias));

	check(LauncherStoreName(record_display, sizeof(record_display),
		record_alias, sizeof(record_alias), directory_name, alias),
		"store the long directory record");
	check(strcmp(LauncherIoName(record_display, record_alias), alias) == 0,
		"long directory records use the alias for navigation");

	snprintf(alias_path, sizeof(alias_path), "0:/%s", alias);
	check(f_chdir(alias_path) == FR_OK, "enter the long directory by its alias");
	check(f_opendir(&dir, ".") == FR_OK, "open the entered directory");
	while(f_readdir(&dir, &info) == FR_OK && info.fname[0])
	{
		if(strcmp(info.fname, directory_name) == 0)
			found = 1;
	}
	check(f_closedir(&dir) == FR_OK, "close the entered directory");
	check(!found, "the directory does not contain itself");
	check(f_chdir("0:/") == FR_OK, "return to the root directory");
}

static void test_maximum_component(void)
{
	char name[256];
	char path[300];
	FILINFO info;
	memset(name, 'm', 251);
	memcpy(name + 251, ".GBA", 5);
	check(strlen(name) == 255, "construct a maximum-length FatFs component");
	snprintf(path, sizeof(path), "0:/%s", name);
	write_file(path, "rom");
	check(f_stat(path, &info) == FR_OK && info.fsize == 3,
		"FatFs stores and finds a 255-byte filename");
}

static int fail_settings_install;
FRESULT __real_f_rename(const TCHAR *old_path, const TCHAR *new_path);

FRESULT __wrap_f_rename(const TCHAR *old_path, const TCHAR *new_path)
{
	if(fail_settings_install && !strcmp(old_path, "/SYSTEM/SETTINGS.TMP"))
		return FR_DISK_ERR;
	return __real_f_rename(old_path, new_path);
}

static void read_settings(char *output, UINT capacity)
{
	FIL file;
	UINT length;
	check(AirSettings_Open(&file) == FR_OK, "open current or recoverable settings");
	check(f_read(&file, output, capacity - 1, &length) == FR_OK && f_eof(&file),
		"read complete settings");
	output[length] = 0;
	check(f_close(&file) == FR_OK, "close settings");
}

static void test_settings_replacement(void)
{
	const char *values[AIR_SETTING_COUNT] = {[AIR_SETTING_THEME] = "Dark"};
	char actual[512], original[512], expected[512], comment[240];
	check(AirSettings_Write(values), "create SYSTEM and settings on an empty card");
	read_settings(actual, sizeof(actual));
	check(!strcmp(actual, "Theme = Dark\n"), "read first settings file");

	memset(comment, 'q', sizeof(comment) - 1);
	comment[0] = '#';
	comment[sizeof(comment) - 1] = 0;
	snprintf(original, sizeof(original), "Theme = Light\r\n%s\r\n"
		"Clock format = 24h\r\n theme = Auto ; duplicate\nView mode = Horizontal", comment);
	check(f_unlink("/SYSTEM/SETTINGS.TXT") == FR_OK, "replace the seed");
	write_file("/SYSTEM/SETTINGS.TXT", original);

	fail_settings_install = 1;
	check(!AirSettings_Write(values), "report failed replacement rename");
	read_settings(actual, sizeof(actual));
	check(!strcmp(actual, original), "failed install keeps all previous bytes");
	fail_settings_install = 0;

	check(f_rename("/SYSTEM/SETTINGS.TXT", "/SYSTEM/SETTINGS.BAK") == FR_OK,
		"simulate an interrupted settings swap");
	read_settings(actual, sizeof(actual));
	check(!strcmp(actual, original), "recover previous settings when primary is absent");
	check(AirSettings_Write(values), "replace settings after interruption");
	read_settings(actual, sizeof(actual));
	snprintf(expected, sizeof(expected), "Theme = Dark\n%s\r\n"
		"Clock format = 24h\r\nView mode = Horizontal", comment);
	check(!strcmp(actual, expected), "preserve comments, long lines and unrelated options exactly");
	check(f_stat("/SYSTEM/SETTINGS.BAK", NULL) == FR_NO_FILE, "remove backup after successful write");
	puts("AIR shared SD settings creation, replacement and backup recovery passed.");
}

int main(void)
{
	MKFS_PARM options;
	unsigned char work[4096];

	memset(disk, 0, sizeof(disk));
	memset(&options, 0, sizeof(options));
	options.fmt = FM_FAT | FM_SFD;
	check(f_mkfs("0:", &options, work, sizeof(work)) == FR_OK,
		"format the in-memory FAT volume");
	check(f_mount(&fs, "0:", 1) == FR_OK, "mount the formatted volume");

	test_prefix_collision_uses_alias();
	test_long_directory_resolution();
	test_maximum_component();
	test_settings_replacement();

	puts("AIR FatFs long-name identity and bounded launcher records passed.");
	return 0;
}

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint32_t u32;
typedef uint32_t DWORD;
typedef char TCHAR;

#include "ez_define.h"
#include "fat_table_builder.h"

#define FR_OK 0
#define FA_READ 1
#define FS_FAT16 1

typedef struct {
	DWORD sclust;
} FFOBJID;

typedef struct {
	FFOBJID obj;
} FIL;

typedef struct {
	unsigned fs_type;
	u32 csize;
} FATFS;

static FATFS EZcardFs;
static u32 FAT_table_buffer[FAT_table_size / sizeof(u32) + 1u];
static DWORD clusters[128];
static size_t cluster_count;
static size_t cluster_index;
static unsigned close_count;
static unsigned open_fails;

static int f_open(FIL *file, const TCHAR *filename, unsigned mode)
{
	(void)filename;
	(void)mode;
	if(open_fails)
		return 1;
	file->obj.sclust = 2;
	cluster_index = 0;
	return FR_OK;
}

static int f_close(FIL *file)
{
	(void)file;
	close_count++;
	return FR_OK;
}

static DWORD Get_NextCluster(FFOBJID *obj, DWORD cluster)
{
	(void)obj;
	(void)cluster;
	if(cluster_index >= cluster_count)
		return 0xFFFFu;
	return clusters[cluster_index++];
}

static u32 ClustToSect(FATFS *fs, DWORD cluster)
{
	(void)fs;
	return cluster + 1000u;
}

#ifndef CHECK_GAME_RTS_FAT_IMPL
#error CHECK_GAME_RTS_FAT_IMPL must name the extracted firmware function
#endif
#include CHECK_GAME_RTS_FAT_IMPL

static void check(int condition, const char *message)
{
	if(!condition)
	{
		fprintf(stderr, "FAIL: %s\n", message);
		exit(1);
	}
}

static void reset(void)
{
	memset(FAT_table_buffer, 0xA5, sizeof(FAT_table_buffer));
	EZcardFs.fs_type = FS_FAT16;
	EZcardFs.csize = 1;
	cluster_count = 0;
	cluster_index = 0;
	close_count = 0;
	open_fails = 0;
}

static void test_region(u32 mode, u32 start_byte, u32 end_byte)
{
	u32 *start = FAT_table_buffer + start_byte / sizeof(u32);
	u32 *end = FAT_table_buffer + end_byte / sizeof(u32);
	u32 *cursor = start;

	memset(FAT_table_buffer, 0xA5, sizeof(FAT_table_buffer));
	check(Launcher_FatTableEnd(FAT_table_buffer, mode) == end,
		"production helper chooses the card-specific region end");
	check(Launcher_FatTableAppendPair(&cursor, end, 0x11223344u, 0x55667788u),
		"pair fits in the region");
	check(cursor == start + 2 && start[0] == 0x11223344u &&
		start[1] == 0x55667788u, "pair is written and cursor advances");
	cursor = end - 1;
	check(!Launcher_FatTableAppendPair(&cursor, end, 1, 2),
		"pair crossing the region end is rejected");
	check(cursor == end - 1 && end[-1] == 0xA5A5A5A5u &&
		*end == 0xA5A5A5A5u, "rejected pair leaves cursor and canaries intact");
}

static void test_production_chain(u32 mode, u32 start_byte, u32 end_byte)
{
	u32 base = start_byte / sizeof(u32);

	reset();
	clusters[0] = 3;
	clusters[1] = 20;
	clusters[2] = 21;
	cluster_count = 3;
	check(Check_game_RTS_FAT("GAME.GBA", mode) == 0,
		"valid fragmented production chain is accepted");
	check(close_count == 1, "valid production chain closes its file");
	check(FAT_table_buffer[base] == 0 &&
		FAT_table_buffer[base + 1] == 1002u,
		"first mapping contains the initial cluster sector");
	check(FAT_table_buffer[base + 2] == 2 &&
		FAT_table_buffer[base + 3] == 1020u,
		"fragment mapping contains its cumulative offset and sector");
	check(FAT_table_buffer[base + 4] == 0xFFFFFFFFu &&
		FAT_table_buffer[base + 5] == 0,
		"production terminator stays inside the selected region");
	check(FAT_table_buffer[end_byte / sizeof(u32)] == 0xA5A5A5A5u,
		"production chain does not overwrite the next region");
}

int main(void)
{
	test_region(1, 0, LAUNCHER_FAT_GAME_TABLE_END);
	test_region(2, FAT_table_SAV_offset, FAT_table_RTS_offset);
	test_region(3, FAT_table_RTS_offset, FAT_table_size);
	test_production_chain(1, 0, LAUNCHER_FAT_GAME_TABLE_END);
	test_production_chain(2, FAT_table_SAV_offset, FAT_table_RTS_offset);
	test_production_chain(3, FAT_table_RTS_offset, FAT_table_size);

	reset();
	open_fails = 1;
	check(Check_game_RTS_FAT("MISSING.GBA", 1) == 0xFFFFFFFFu &&
		close_count == 0, "open failure is reported without a spurious close");

	puts("Omega FAT table: production fragment mappings, three card regions, "
		"overflow guard, canaries and open failure passed.");
	return 0;
}

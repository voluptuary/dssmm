#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
python3 - "$root/source/ezkernelnew.c" "$work/remove.h" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text(encoding="latin1")
start = source.index("static inline int AirNorCatalogRemove(")
end = source.index("\n}\n", start) + 3
Path(sys.argv[2]).write_text(source[start:end], encoding="ascii")
PY
python3 - "$root/source/ezkernelnew.c" "$work/format.h" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text(encoding="latin1")
start = source.index("static int AirNorCatalogResetAfterFormat(")
end = source.index("\n}\n", start) + 3
Path(sys.argv[2]).write_text(source[start:end], encoding="ascii")
PY
python3 - "$root/source/ezkernelnew.c" "$work/range.h" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text(encoding="latin1")
start = source.index("static inline int AirNorCatalogPageRange(")
end = source.index("\n}\n", start) + 3
Path(sys.argv[2]).write_text(source[start:end], encoding="ascii")
PY
python3 - "$root/source/ezkernelnew.c" "$work/allocated.h" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text(encoding="latin1")
start = source.index("static inline int AirNorCatalogPagesAllocated(")
end = source.index("\n}\n", start) + 3
Path(sys.argv[2]).write_text(source[start:end], encoding="ascii")
PY
python3 - "$root/source/NORflash_OP.c" "$work/format_nor.h" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text(encoding="latin1")
start = source.index("u8 IWRAM_CODE FormatNor(void)")
end = source.index("\n}\n", start) + 3
Path(sys.argv[2]).write_text(source[start:end], encoding="ascii")
PY
cat >"$work/test.c" <<'EOF'
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define MAX_NOR 0x40
#define NOR_FAT_SIZE 960
typedef unsigned long u32;
typedef unsigned short u16;
typedef unsigned char u8;
#define IWRAM_CODE
#define KEY_A 1
#define KEY_B 2
#define First_game_address 0x00800000UL
#define NOR_end_address 0x08000000UL
typedef struct {
	char filename[100];
	unsigned int rompage;
	unsigned int have_patch;
	unsigned int have_RTS;
	unsigned int is_64MBrom;
	unsigned int filesize;
	unsigned char savemode;
	unsigned char reserved1;
	unsigned int reserved2;
	char gamename[0x10];
} FM_NOR_FS;
static FM_NOR_FS pNorFS[MAX_NOR];
static unsigned char NOR_FAT_buffer[NOR_FAT_SIZE];
static u32 game_total_NOR;
static unsigned metadata_saved;
static unsigned fat_saved;
static unsigned erase_calls;
static unsigned long first_erased;
static unsigned long last_erased;
static u16 scripted_key;
static const char gl_formatnor_info[] = "Confirm format";
static u16 gl_color_text;
static u16 gImage_MENU[30000];

static void delay(u32 duration) { (void)duration; }
static void scanKeys(void) {}
static u16 keysDown(void) { return scripted_key; }
static void DrawHZText12(const char *text, int a, int b, int c, u16 color, int d)
{
	(void)text; (void)a; (void)b; (void)c; (void)color; (void)d;
}
static void DrawPic(u16 *image, int x, int y, int w, int h, int t, int c, int d)
{
	(void)image; (void)x; (void)y; (void)w; (void)h; (void)t; (void)c; (void)d;
}
static int Block_Erase(u32 address)
{
	if(!erase_calls)
		first_erased = address;
	last_erased = address;
	erase_calls++;
	return 1;
}

static void Save_NORgame_info(u16 *entries, u32 size)
{
	assert(entries == (u16*)pNorFS);
	assert(size == sizeof(pNorFS));
	metadata_saved++;
}
static void Save_NOR_FAT_info(void) { fat_saved++; }

struct CatalogFixture {
	FM_NOR_FS entries[MAX_NOR];
	FM_NOR_FS canary;
};

#include "remove.h"
#include "range.h"
#include "allocated.h"
#include "format.h"
#include "format_nor.h"

static void fill_entries(FM_NOR_FS *entries)
{
	for(u32 i = 0; i < MAX_NOR; i++)
	{
		snprintf(entries[i].filename, sizeof(entries[i].filename), "title-%02lu",
			(unsigned long)i);
		entries[i].filesize = i + 1;
	}
}

int main(void)
{
	struct CatalogFixture fixture;
	memset(&fixture, 0xa5, sizeof(fixture));
	fill_entries(fixture.entries);
	u32 count = MAX_NOR;

	assert(AirNorCatalogRemove(fixture.entries, &count, 31));
	assert(count == MAX_NOR - 1);
	assert(!strcmp(fixture.entries[30].filename, "title-30"));
	assert(!strcmp(fixture.entries[31].filename, "title-32"));
	assert(fixture.entries[31].filesize == 33);
	assert(fixture.entries[MAX_NOR - 2].filesize == MAX_NOR);
	for(size_t i = 0; i < sizeof(fixture.entries[MAX_NOR - 1]); i++)
		assert(((const unsigned char *)&fixture.entries[MAX_NOR - 1])[i] == 0);
	for(size_t i = 0; i < sizeof(fixture.canary); i++)
		assert(((const unsigned char *)&fixture.canary)[i] == 0xa5);

	assert(!AirNorCatalogRemove(fixture.entries, &count, count));
	assert(count == MAX_NOR - 1);
	assert(!AirNorCatalogRemove(fixture.entries, &count, MAX_NOR));
	assert(count == MAX_NOR - 1);
	count = MAX_NOR + 1;
	assert(!AirNorCatalogRemove(fixture.entries, &count, 0));
	assert(count == MAX_NOR + 1);

	fill_entries(fixture.entries);
	count = MAX_NOR;
	assert(AirNorCatalogRemove(fixture.entries, &count, MAX_NOR - 1));
	assert(count == MAX_NOR - 1);
	assert(fixture.entries[MAX_NOR - 2].filesize == MAX_NOR - 1);
	for(size_t i = 0; i < sizeof(fixture.entries[MAX_NOR - 1]); i++)
		assert(((const unsigned char *)&fixture.entries[MAX_NOR - 1])[i] == 0);

	count = 0;
	assert(!AirNorCatalogRemove(fixture.entries, &count, 0));
	assert(count == 0);

	u32 fat_start = 99;
	u32 page_count = 99;
	assert(AirNorCatalogPageRange(First_game_address >> 17, 0x20000,
		&fat_start, &page_count));
	assert(fat_start == 0 && page_count == 1);
	assert(AirNorCatalogPageRange((NOR_end_address >> 17) - 1, 0x20000,
		&fat_start, &page_count));
	assert(fat_start == NOR_FAT_SIZE - 1 && page_count == 1);
	assert(!AirNorCatalogPageRange((First_game_address >> 17) - 1, 0x20000,
		&fat_start, &page_count));
	assert(!AirNorCatalogPageRange(NOR_end_address >> 17, 0x20000,
		&fat_start, &page_count));
	assert(!AirNorCatalogPageRange(First_game_address >> 17, 0, &fat_start,
		&page_count));
	assert(!AirNorCatalogPageRange(First_game_address >> 17, 0x20001,
		&fat_start, &page_count));
	assert(!AirNorCatalogPageRange((NOR_end_address >> 17) - 1, 0x40000,
		&fat_start, &page_count));
	assert(!AirNorCatalogPageRange(First_game_address >> 17,
		(NOR_FAT_SIZE + 1) * 0x20000UL, &fat_start, &page_count));
	assert(!AirNorCatalogPageRange(First_game_address >> 17, 0x20000,
		NULL, &page_count));
	assert(!AirNorCatalogPageRange(First_game_address >> 17, 0x20000,
		&fat_start, NULL));

	unsigned char allocation[NOR_FAT_SIZE];
	memset(allocation, 0xff, sizeof(allocation));
	assert(AirNorCatalogPagesAllocated(allocation, 0, 1));
	assert(AirNorCatalogPagesAllocated(allocation, NOR_FAT_SIZE - 1, 1));
	assert(!AirNorCatalogPagesAllocated(allocation, NOR_FAT_SIZE - 1, 2));
	assert(!AirNorCatalogPagesAllocated(allocation, 0, 0));
	assert(!AirNorCatalogPagesAllocated(NULL, 0, 1));
	allocation[NOR_FAT_SIZE / 2] = 0;
	assert(!AirNorCatalogPagesAllocated(allocation, NOR_FAT_SIZE / 2 - 1, 2));

	fill_entries(pNorFS);
	memset(NOR_FAT_buffer, 0x5a, sizeof(NOR_FAT_buffer));
	game_total_NOR = 3;
	metadata_saved = fat_saved = 0;
	FM_NOR_FS saved_entries[MAX_NOR];
	unsigned char saved_fat[NOR_FAT_SIZE];
	memcpy(saved_entries, pNorFS, sizeof(saved_entries));
	memcpy(saved_fat, NOR_FAT_buffer, sizeof(saved_fat));
	assert(!AirNorCatalogResetAfterFormat(0));
	assert(game_total_NOR == 3);
	assert(!memcmp(saved_entries, pNorFS, sizeof(saved_entries)));
	assert(!memcmp(saved_fat, NOR_FAT_buffer, sizeof(saved_fat)));
	assert(metadata_saved == 0 && fat_saved == 0);

	assert(AirNorCatalogResetAfterFormat(1));
	assert(game_total_NOR == 0);
	for(size_t i = 0; i < sizeof(pNorFS); i++)
		assert(((const unsigned char*)pNorFS)[i] == 0);
	for(size_t i = 0; i < sizeof(NOR_FAT_buffer); i++)
		assert(NOR_FAT_buffer[i] == 0);
	assert(metadata_saved == 1 && fat_saved == 1);

	erase_calls = 0;
	scripted_key = KEY_B;
	assert(FormatNor() == 0);
	assert(erase_calls == 0);
	scripted_key = KEY_A;
	assert(FormatNor() == 1);
	assert(erase_calls == 960);
	assert(first_erased == First_game_address);
	assert(last_erased == NOR_end_address - 0x20000);
	puts("AIR NOR catalog bounds and format-confirmation behavior passed.");
	return 0;
}
EOF
gcc -std=c99 -O2 -Wall -Wextra -Werror -I"$root/source" -I"$root/source/ff16" \
	-I"$work" "$work/test.c" -o "$work/test"
"$work/test"

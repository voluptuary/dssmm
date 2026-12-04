#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
python3 - "$root/source/ezkernelnew.c" "$work/favourites-under-test.h" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text(encoding="latin1")
start = source.index("#define AIR_FAVOURITE_PATH")
end = source.index("static u32 show_path_list", start)
Path(sys.argv[2]).write_text(source[start:end])
PY
cat >"$work/test.c" <<'EOF'
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "ff.h"
#include "launcher_favourites.h"

typedef unsigned long u32;
static char air_favourites[AIR_MAX_FAVOURITES][AIR_FAVOURITE_PATH_MAX];
static u32 air_favourite_total;

static int Recent_missing(FRESULT result)
{
	return result == FR_NO_FILE || result == FR_NO_PATH;
}

#include "favourites-under-test.h"

struct FakeFile {
	const char *path;
	int exists;
	char data[2048];
} files[] = {
	{AIR_FAVOURITE_PATH, 0, ""},
	{AIR_FAVOURITE_TEMP, 0, ""},
	{AIR_FAVOURITE_BACKUP, 0, ""}
};

static struct FakeFile *open_file;
static int writing;
static int fault_read, fault_write, fault_close, fault_move, fault_install;

static struct FakeFile *lookup(const char *path)
{
	for(size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++)
		if(!strcmp(files[i].path, path))
			return &files[i];
	assert(!"unexpected test path");
	return NULL;
}

FRESULT f_open(FIL *file, const TCHAR *path, BYTE flags)
{
	struct FakeFile *entry = lookup(path);
	assert(!open_file);
	writing = (flags & FA_WRITE) != 0;
	if(writing)
	{
		assert(entry == &files[1] && (flags & FA_CREATE_ALWAYS));
		entry->exists = 1;
		entry->data[0] = 0;
	}
	else if(!entry->exists)
		return FR_NO_FILE;
	open_file = entry;
	memset(file, 0, sizeof(*file));
	file->obj.objsize = strlen(entry->data);
	return FR_OK;
}

TCHAR *f_gets(TCHAR *line, int capacity, FIL *file)
{
	assert(open_file && !writing);
	if(f_eof(file))
		return NULL;
	if(fault_read)
	{
		file->err = FR_DISK_ERR;
		return NULL;
	}
	int used = 0;
	while(used < capacity - 1 && !f_eof(file))
		if((line[used++] = open_file->data[file->fptr++]) == '\n')
			break;
	line[used] = 0;
	return line;
}

int f_puts(const TCHAR *line, FIL *file)
{
	(void)file;
	assert(open_file && writing);
	if(fault_write)
		return -1;
	size_t size = strlen(line);
	assert(strlen(open_file->data) + size < sizeof(open_file->data));
	strcat(open_file->data, line);
	return (int)size;
}

int f_putc(TCHAR ch, FIL *file)
{
	const char line[] = {ch, 0};
	return f_puts(line, file);
}

FRESULT f_close(FIL *file)
{
	(void)file;
	assert(open_file);
	open_file = NULL;
	return writing && fault_close ? FR_DISK_ERR : FR_OK;
}

FRESULT f_mkdir(const TCHAR *path)
{
	assert(!strcmp(path, "/SYSTEM"));
	return FR_EXIST;
}

FRESULT f_stat(const TCHAR *path, FILINFO *info)
{
	(void)info;
	return lookup(path)->exists ? FR_OK : FR_NO_FILE;
}

FRESULT f_unlink(const TCHAR *path)
{
	struct FakeFile *entry = lookup(path);
	if(!entry->exists)
		return FR_NO_FILE;
	entry->exists = 0;
	return FR_OK;
}

FRESULT f_rename(const TCHAR *old_path, const TCHAR *new_path)
{
	struct FakeFile *old = lookup(old_path);
	struct FakeFile *new = lookup(new_path);
	assert(!open_file && old->exists && !new->exists);
	if((old == &files[0] && fault_move) ||
	   (old == &files[1] && fault_install))
		return FR_DISK_ERR;
	strcpy(new->data, old->data);
	new->exists = 1;
	old->exists = 0;
	return FR_OK;
}

static void reset(void)
{
	for(size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++)
		files[i].exists = 0;
	files[0].exists = 1;
	strcpy(files[0].data, "/ROMS/old.gba\n");
	fault_read = fault_write = fault_close = fault_move = fault_install = 0;
	air_favourite_total = 0;
}

static void check_original(void)
{
	fault_read = fault_write = fault_close = fault_move = fault_install = 0;
	assert(files[0].exists);
	assert(!strcmp(files[0].data, "/ROMS/old.gba\n"));
	assert(init_favourites());
	assert(air_favourite_total == 1);
	assert(!strcmp(air_favourites[0], "/ROMS/old.gba"));
}

int main(void)
{
	reset();
	fault_read = 1;
	assert(Toggle_favourite("/ROMS/new.gba") == AIR_FAVOURITE_INVALID);
	check_original();

	reset();
	fault_write = 1;
	assert(Toggle_favourite("/ROMS/new.gba") == AIR_FAVOURITE_INVALID);
	check_original();
	reset();
	fault_close = 1;
	assert(Toggle_favourite("/ROMS/new.gba") == AIR_FAVOURITE_INVALID);
	check_original();
	reset();
	fault_move = 1;
	assert(Toggle_favourite("/ROMS/new.gba") == AIR_FAVOURITE_INVALID);
	check_original();
	reset();
	fault_install = 1;
	assert(Toggle_favourite("/ROMS/new.gba") == AIR_FAVOURITE_INVALID);
	check_original();

	reset();
	assert(Toggle_favourite("/ROMS/new.gba") == AIR_FAVOURITE_ADDED);
	assert(files[0].exists && !files[1].exists && !files[2].exists);
	assert(!strcmp(files[0].data, "/ROMS/old.gba\n/ROMS/new.gba\n"));
	assert(Toggle_favourite("/roms/OLD.GBA") == AIR_FAVOURITE_REMOVED);
	assert(!strcmp(files[0].data, "/ROMS/new.gba\n"));

	reset();
	files[0].exists = 0;
	files[2].exists = 1;
	strcpy(files[2].data, "/ROMS/recovered.gba\n");
	assert(init_favourites());
	assert(air_favourite_total == 1);
	assert(!strcmp(air_favourites[0], "/ROMS/recovered.gba"));

	reset();
	char longest_path[AIR_FAVOURITE_PATH_MAX];
	memset(longest_path, 'x', sizeof(longest_path));
	longest_path[0] = '/';
	longest_path[sizeof(longest_path) - 1] = 0;
	assert(Toggle_favourite(longest_path) == AIR_FAVOURITE_ADDED);
	assert(strlen(files[0].data) ==
		strlen("/ROMS/old.gba\n") + strlen(longest_path) + 1);
	assert(init_favourites());
	assert(air_favourite_total == 2);
	assert(!strcmp(air_favourites[0], "/ROMS/old.gba"));
	assert(!strcmp(air_favourites[1], longest_path));
	puts("AIR Favorites preserve the prior list on read, write, close and rename faults.");
}
EOF
gcc -std=c99 -O2 -Wall -Wextra -Werror -I"$root/source" -I"$root/source/ff16" \
    -I"$work" "$work/test.c" -o "$work/test"
"$work/test"

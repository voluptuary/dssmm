/* Exercise the AIR production refresh with faults at the FatFs boundary. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "ff.h"

typedef unsigned int u32;
#define MAX_RECENT 10
#define RECENT_PATH_MAX 128
static char p_recently_play[MAX_RECENT][RECENT_PATH_MAX];
static u32 recent_total;
#include "recent-under-test.h"

static struct File {
	const char *path;
	int exists;
	char data[2048];
} files[] = {{AIR_RECENT_PATH, 0, ""}, {AIR_RECENT_TEMP, 0, ""}, {AIR_RECENT_BACKUP, 0, ""}};

static struct File *open_file;
static int writing;
static int fault_read, fault_write, fault_close, fault_move, fault_install, fault_restore;

static struct File *lookup(const char *path)
{
	for(size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++)
		if(!strcmp(files[i].path, path))
			return &files[i];
	assert(!"unexpected test path");
	return NULL;
}

FRESULT f_open(FIL *file, const TCHAR *path, BYTE flags)
{
	struct File *entry = lookup(path);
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
	if(fault_read && file->fptr)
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
	struct File *entry = lookup(path);
	if(!entry->exists)
		return FR_NO_FILE;
	entry->exists = 0;
	return FR_OK;
}

FRESULT f_rename(const TCHAR *old_path, const TCHAR *new_path)
{
	struct File *old = lookup(old_path);
	struct File *new = lookup(new_path);
	assert(!open_file && old->exists && !new->exists);
	if((old == &files[0] && fault_move) ||
	   (old == &files[1] && fault_install) ||
	   (old == &files[2] && fault_restore))
		return FR_DISK_ERR;
	strcpy(new->data, old->data);
	new->exists = 1;
	old->exists = 0;
	return FR_OK;
}

static const char initial[] = "/ROMS/old.gba\r\n/other.gba\n";

static void reset(void)
{
	for(size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++)
		files[i].exists = 0;
	files[0].exists = 1;
	strcpy(files[0].data, initial);
	fault_read = fault_write = fault_close = fault_move = fault_install = fault_restore = 0;
}

static void add(void)
{
	Make_recently_play_file("/ROMS", "NEW.GBA");
}

static void check_original(void)
{
	add();
	assert(files[0].exists && !strcmp(files[0].data, initial));
	assert(!files[2].exists);
}

int main(void)
{
	reset();
	fault_read = 1;
	check_original();
	assert(!files[1].exists);
	reset();
	fault_write = 1;
	check_original();
	reset();
	fault_close = 1;
	check_original();
	reset();
	fault_move = 1;
	check_original();
	reset();
	fault_install = 1;
	check_original();

	reset();
	fault_install = fault_restore = 1;
	add();
	assert(!files[0].exists && files[2].exists && !strcmp(files[2].data, initial));
	assert(init_recently_play() && recent_total == 2);
	assert(!strcmp(p_recently_play[0], "/ROMS/old.gba"));
	add();
	assert(!files[0].exists && files[2].exists && !strcmp(files[2].data, initial));
	fault_install = fault_restore = 0;
	add();
	assert(files[0].exists && !files[1].exists && !files[2].exists);
	assert(!strcmp(files[0].data, "/ROMS/NEW.GBA\n/ROMS/old.gba\n/other.gba\n"));
	Make_recently_play_file("/", "OTHER.GBA");
	assert(!strcmp(files[0].data, "/OTHER.GBA\n/ROMS/NEW.GBA\n/ROMS/old.gba\n"));

	reset();
	files[0].exists = 0;
	add();
	assert(files[0].exists && !strcmp(files[0].data, "/ROMS/NEW.GBA\n"));
	puts("AIR Recents preserves history after read, write, close and rename faults.");
}

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef char TCHAR;
typedef int FRESULT;

#define FR_OK 0
#define MAX_path_len 256

typedef struct
{
	char fname[MAX_path_len];
} FILINFO;

static FILINFO fileinfo;
static char captured_path[MAX_path_len * 2 + 32];
static const char expected_source[] = "/ROMS/CP936\x81\x5c.gba";
static const char expected_art[] = "/SYSTEM/IMGS/ROMS/CP936\x81\x5c.bmp";

FRESULT f_stat(const TCHAR *path, FILINFO *info)
{
	assert(strcmp(path, expected_source) == 0);
	strcpy(info->fname, "CP936\x81\x5c.gba");
	return FR_OK;
}

FRESULT f_getcwd(TCHAR *path, u32 size)
{
	assert(size >= sizeof("/ROMS"));
	strcpy(path, "/ROMS");
	return FR_OK;
}

static const char *Thumbnail_root(void)
{
	return "/SYSTEM/IMGS";
}

static u16 Thumbnail_width(void)
{
	return 120;
}

static u16 Read_thumbnail_file(const TCHAR *path, u16 width, int *transparent)
{
	assert(width == 120);
	strcpy(captured_path, path);
	*transparent = 1;
	return width;
}

#include "mirrored-thumbnail.impl.h"

int main(void)
{
	int transparent = 0;
	assert(Read_mirrored_thumbnail(expected_source, &transparent) == 120);
	assert(transparent == 1);
	assert(strcmp(captured_path, expected_art) == 0);
	assert((u8)captured_path[strlen("/SYSTEM/IMGS/ROMS/CP936")] == 0x81);
	assert((u8)captured_path[strlen("/SYSTEM/IMGS/ROMS/CP936") + 1] == 0x5c);
	puts("AIR mirrored-art path preserves CP936 lead/trail bytes.");
	return 0;
}

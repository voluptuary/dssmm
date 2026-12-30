#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef unsigned int UINT;
typedef char TCHAR;
typedef int FRESULT;
typedef struct { int unused; } FIL;

enum { FR_OK = 0, FR_DISK_ERR = 1, FA_READ = 1 };
enum { THUMBNAIL_HEADER = 54, TITLE_WIDTH = 120, THUMBNAIL_HEIGHT = 80 };

static u8 *pReadCache;
static FIL gfile;
static u32 thumb_load_generation;
static u8 *fake_bitmap;
static UINT fake_size;
static FRESULT open_result;
static FRESULT read_result;
static int short_read;
static unsigned open_calls;
static unsigned read_calls;
static unsigned close_calls;

static FRESULT f_open(FIL *file, const TCHAR *path, int mode)
{
	(void)file;
	(void)path;
	(void)mode;
	open_calls++;
	return open_result;
}

static FRESULT f_read(FIL *file, void *buffer, UINT requested, UINT *bytes_read)
{
	(void)file;
	read_calls++;
	if(read_result != FR_OK)
		return read_result;
	memcpy(buffer, fake_bitmap, fake_size);
	*bytes_read = short_read ? requested - 1 : requested;
	return FR_OK;
}

static FRESULT f_close(FIL *file)
{
	(void)file;
	close_calls++;
	return FR_OK;
}

#include THUMB_IMPL

static void make_bitmap(int marked)
{
	u8 *bitmap = fake_bitmap;
	memset(bitmap, 0, fake_size);
	bitmap[0] = 'B';
	bitmap[1] = 'M';
	memcpy(bitmap + 6, marked ? "DST1" : "    ", 4);
	memcpy(bitmap + 10, (const u8[]){54,0,0,0,40,0,0,0}, 8);
	bitmap[18] = TITLE_WIDTH;
	memcpy(bitmap + 22, (const u8[]){80,0,0,0}, 4);
	memcpy(bitmap + 26, (const u8[]){1,0,16,0,0,0,0,0}, 8);
}

static void reset_io(void)
{
	open_result = FR_OK;
	read_result = FR_OK;
	short_read = 0;
	open_calls = 0;
	read_calls = 0;
	close_calls = 0;
}

int main(void)
{
	const UINT size = THUMBNAIL_HEADER + TITLE_WIDTH * THUMBNAIL_HEIGHT * 2;
	int transparent;
	pReadCache = calloc(1, 0x10000 + size);
	fake_bitmap = calloc(1, size);
	if(!pReadCache || !fake_bitmap)
		return 2;
	fake_size = size;

	reset_io();
	open_result = FR_DISK_ERR;
	if(Read_thumbnail_file("/art.bmp", TITLE_WIDTH, &transparent) != 0 ||
		read_calls || close_calls)
		return 1;

	reset_io();
	read_result = FR_DISK_ERR; /* Deliberately leave bytes_read untouched. */
	if(Read_thumbnail_file("/art.bmp", TITLE_WIDTH, &transparent) != 0 ||
		read_calls != 1 || close_calls != 1 || thumb_load_generation)
		return 1;

	reset_io();
	short_read = 1;
	if(Read_thumbnail_file("/art.bmp", TITLE_WIDTH, &transparent) != 0 ||
		close_calls != 1 || thumb_load_generation)
		return 1;

	reset_io();
	make_bitmap(1);
	transparent = 0;
	if(Read_thumbnail_file("/art.bmp", TITLE_WIDTH, &transparent) != TITLE_WIDTH ||
		!transparent || thumb_load_generation != 1 ||
		*(u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER) != 0x8000)
		return 1;

	free(fake_bitmap);
	free(pReadCache);
	puts("AIR thumbnail reads reject I/O and short reads and preserve marked art.");
	return 0;
}

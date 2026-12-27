#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t u8;

#define AIR_CAROUSEL_CACHE_OFFSET 0xB000
#define THUMBNAIL_HEADER 54
#define THUMBNAIL_HEIGHT 80
#define TITLE_WIDTH 120
#define BOX_WIDTH 80
#define SD_list 1
#define NOR_list 2

static u8 pReadCache[0x20000];
static u32 carousel_cache_index;
static u16 carousel_cache_width;
static u8 carousel_cache_page;
static u8 carousel_cache_mode;
static u8 carousel_cache_transparent;
static u8 carousel_cache_valid;
static u32 gl_show_Thumbnail;
static u16 expected_width;

static u16 Thumbnail_width(void)
{
	return expected_width;
}

#include "carousel-cache.impl.h"

int main(void)
{
	const u32 pixels = TITLE_WIDTH * 80;
	for(u32 i = 0; i < pixels * 2; i++)
		pReadCache[0x10000 + THUMBNAIL_HEADER + i] = (u8)(i * 17u);
	gl_show_Thumbnail = 4;
	expected_width = TITLE_WIDTH;

	Cache_Carousel_Thumbnail(SD_list, 12, TITLE_WIDTH, 1);
	assert(carousel_cache_valid && carousel_cache_index == 12);
	assert(carousel_cache_page == SD_list && carousel_cache_mode == gl_show_Thumbnail);
	assert(carousel_cache_width == TITLE_WIDTH && carousel_cache_transparent);
	assert(!memcmp(pReadCache + AIR_CAROUSEL_CACHE_OFFSET,
		pReadCache + 0x10000 + THUMBNAIL_HEADER, pixels * 2));

	Cache_Carousel_Thumbnail(NOR_list, 13, TITLE_WIDTH, 0);
	assert(carousel_cache_valid && carousel_cache_index == 13);
	assert(carousel_cache_page == NOR_list && !carousel_cache_transparent);

	expected_width = BOX_WIDTH;
	Cache_Carousel_Thumbnail(SD_list, 14, TITLE_WIDTH, 0);
	assert(!carousel_cache_valid && carousel_cache_index == 0xffffffffu);

	expected_width = TITLE_WIDTH;
	Cache_Carousel_Thumbnail(0, 14, TITLE_WIDTH, 0);
	assert(!carousel_cache_valid && carousel_cache_index == 0xffffffffu);
	Cache_Carousel_Thumbnail(SD_list, 14, 0, 0);
	assert(!carousel_cache_valid && carousel_cache_index == 0xffffffffu);

	Cache_Carousel_Thumbnail(SD_list, 14, TITLE_WIDTH, 0);
	Clear_Carousel_Thumbnail_Cache();
	assert(!carousel_cache_valid && carousel_cache_index == 0xffffffffu);

	puts("AIR carousel cache copies matching art and invalidates stale metadata.");
	return 0;
}

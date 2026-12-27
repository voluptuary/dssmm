#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint32_t u32;
typedef uint8_t u8;
typedef volatile uint16_t vu16;

static u32 is_NORpatch;
static u32 windows_offset;
static u8 pReadCache[0x20010];

#include "patch-write.impl.h"

int main(void)
{
	const uint16_t words[] = {0x1234, 0x5678, 0x9abc};

	memset(pReadCache, 0xa7, sizeof(pReadCache));
	Write(0, (const u8 *)words, sizeof(words));
	assert(pReadCache[0] == 0xa7);

	is_NORpatch = 1;
	windows_offset = 0x20000;
	Write(windows_offset, (const u8 *)words, 2);
	assert(((uint16_t *)pReadCache)[0] == words[0]);

	memset(pReadCache, 0xa7, sizeof(pReadCache));
	Write(windows_offset - 2, (const u8 *)words, sizeof(words));
	Write(windows_offset + 0x20000, (const u8 *)words, 2);
	assert(pReadCache[0] == 0xa7);

	Write(windows_offset + 0x1fffe, (const u8 *)words, sizeof(words));
	assert(((uint16_t *)pReadCache)[0xffff] == words[0]);
	assert(pReadCache[0x20000] == 0xa7);
	assert(pReadCache[0x20001] == 0xa7);

	puts("AIR NOR patch writer clips writes to its 128 KiB window.");
	return 0;
}

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint32_t u32;
typedef uint8_t u8;
#define IWRAM_CODE

static u32 is_Nes;
static u32 Nes_index;
static u32 Nes_index_17_patch;
static u32 windows_offset;
static u8 gba_nes_patch_bin[0x340];
static unsigned writes;
static u32 write_addresses[4];
static u32 write_sizes[4];

static void Write(u32 address, const u8 *buffer, u32 size)
{
	assert(buffer && size && writes < 4);
	write_addresses[writes] = address;
	write_sizes[writes] = size;
	writes++;
}

#include "nes-patch.impl.h"

static void seed_valid(u32 *data, u32 variant)
{
	static const u32 signature[] = {
		0xE28F503C, 0xE8B503D3, 0xE129F007, 0xE281DEBA,
		0xE129F008, 0xE281DEBE, 0xE129F009, 0xE281DC0B,
		0xE92D0003, 0xEF110000, 0xE8BD8001
	};
	memset(data, 0, 0x20000);
	data[0] = 0xEA000006;
	memcpy(data + 8, signature, sizeof(signature));
	if(variant == 2)
		data[8] = 0xE28F5040;
	data[8 + 16 + variant] = 0x08000104;
	data[64] = 0x3032;
	windows_offset = 0;
	writes = 0;
}

int main(void)
{
	u32 *data = (u32 *)calloc(0x20000 / sizeof(u32), sizeof(u32));
	assert(data);

	seed_valid(data, 1);
	CheckNes(data);
	assert(is_Nes == 1 && Nes_index == 8);
	assert(PatchNes(data));
	assert(writes == 4);
	assert(write_addresses[0] == 36 + Nes_index * 4 && write_sizes[0] == 4);
	assert(write_addresses[1] == 0xff800 && write_sizes[1] == 0x340);
	assert(write_addresses[2] == 0xff840 && write_sizes[2] == 4);
	assert(write_addresses[3] == 0xff86c && write_sizes[3] == 4);

	seed_valid(data, 2);
	CheckNes(data);
	assert(is_Nes == 2 && PatchNes(data));

	writes = 0;
	data[0] = 0;
	CheckNes(data);
	assert(!is_Nes && !Nes_index && !PatchNes(data));
	assert(writes == 0);

	seed_valid(data, 1);
	data[8] = 0xE28F5020;
	CheckNes(data);
	assert(!is_Nes && !PatchNes(data));
	assert(writes == 0);

	seed_valid(data, 1);
	data[0] = 0xEA007FFE;
	CheckNes(data);
	assert(!is_Nes && !PatchNes(data));
	assert(writes == 0);

	free(data);
	puts("AIR NES patch detection, variants, stale-state reset and patch writes passed.");
	return 0;
}

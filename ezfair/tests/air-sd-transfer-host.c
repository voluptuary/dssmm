#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
#define IWRAM_CODE

static u8 data_window[4 * 512];
static u16 sector_low, sector_high, block_request, ignored;
static unsigned mode, responses[8], response_count, next_response, copies;
static unsigned requested_sector[8], requested_blocks[8];

static u16 *register_at(u32 address)
{
	switch(address)
	{
	case 0x9600000: return &sector_low;
	case 0x9620000: return &sector_high;
	case 0x9640000: return &block_request;
	default: return &ignored;
	}
}

static void SD_Enable(void) { mode = 1; }
static void SD_Read_state(void) { mode = 3; }
static void SD_Disable(void) { mode = 0; }
static void delay(unsigned duration) { (void)duration; }

static unsigned Wait_SD_Response(void)
{
	assert(mode == 3 && next_response < response_count);
	requested_sector[next_response] = ((unsigned)sector_high << 16) | sector_low;
	requested_blocks[next_response] = block_request;
	return responses[next_response++];
}

static void dmaCopy(const void *src, void *dest, unsigned size)
{
	assert(size <= sizeof(data_window) && size % 512 == 0);
	assert((src == data_window && mode == 1) || (dest == data_window && mode == 3));
	memcpy(dest, src, size);
	copies++;
}

#include "air-sd-transfer.h"

static void setup(const unsigned *results, unsigned count)
{
	memcpy(responses, results, count * sizeof(*results));
	response_count = count;
	next_response = copies = mode = 0;
	memset(data_window, 0x42, sizeof(data_window));
}

int main(void)
{
	u8 buffer[9 * 512];
	memset(buffer, 0x7e, sizeof(buffer));

	const unsigned read_failure[] = {0, 1, 1, 1, 1};
	setup(read_failure, 5);
	assert(Read_SD_sectors(0xfffd, 9, buffer) == 1);
	assert(mode == 0 && copies == 1 && next_response == 5);
	assert(requested_sector[0] == 0xfffd && requested_sector[1] == 0x10001 &&
	       requested_sector[2] == 0x10001 && requested_sector[3] == 0x10001 &&
	       requested_sector[4] == 0x10001);
	assert(buffer[0] == 0x42 && buffer[4 * 512] == 0x7e && buffer[8 * 512] == 0x7e);

	const unsigned recovered[] = {1, 0, 1, 0, 0};
	setup(recovered, 5);
	assert(Read_SD_sectors(0xfffd, 9, buffer) == 0);
	assert(mode == 0 && copies == 3 && next_response == 5);
	assert(requested_blocks[0] == 4 && requested_blocks[3] == 4 && requested_blocks[4] == 1);
	assert(requested_sector[4] == 0x10005 && buffer[sizeof(buffer) - 1] == 0x42);

	const unsigned write_failure[] = {0, 1, 1, 1, 1};
	setup(write_failure, 5);
	assert(Write_SD_sectors(20, 9, buffer) == 1);
	assert(mode == 0 && copies == 5 && next_response == 5);
	assert(requested_sector[1] == 24 && requested_blocks[1] == 0x8004 &&
	       requested_sector[2] == 24 && requested_sector[3] == 24 &&
	       requested_sector[4] == 24);

	const unsigned written[] = {0, 0, 0};
	setup(written, 3);
	assert(Write_SD_sectors(20, 9, buffer) == 0);
	assert(mode == 0 && copies == 3 && next_response == 3);
	assert(requested_sector[2] == 28 && requested_blocks[2] == 0x8001);
	puts("AIR SD burst retries, timeout status, DMA bounds, and SD state restoration passed.");
}

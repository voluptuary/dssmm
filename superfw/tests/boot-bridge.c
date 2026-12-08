/* Boot-pipeline harness bridge: emulate only the SD sector transport
   (FatFs disk_* boundary and the DLDI driver entry points) so the
   production firmware runs against an embedded SD image in mGBA.
   Metadata layout matches scripts/boot_harness_common.py: 24-byte SAIR
   header at ROM+0x3FFFE8, SD image at ROM+0x400000. */
#include <stdint.h>
#include <string.h>
#include "../fatfs/ff.h"
#include "../fatfs/diskio.h"
#include "supercard_driver.h"

#define CARD_BASE ((const BYTE *)0x08400000)
#define CARD_META ((const volatile uint32_t *)0x083FFFE8)
#define CARD_MAGIC 0x52494153
#define META_FAULT CARD_META[5]
#define FAULT_SD_MODE (META_FAULT & 0xF)
#define FAULT_SD_PARAM ((META_FAULT >> 4) & 0xFFF)
static uint32_t sd_fault_calls;
static int sd_fault_injected(uint32_t sector, unsigned count)
{
	sd_fault_calls++;
	switch(FAULT_SD_MODE)
	{
		case 1:
			return FAULT_SD_PARAM && (sd_fault_calls % FAULT_SD_PARAM) == 0;
		case 2:
			return sd_fault_calls <= FAULT_SD_PARAM;
		case 3: {
			uint32_t lo = FAULT_SD_PARAM, hi = lo + 64;
			return sector < hi && sector + count > lo;
		}
		default:
			return 0;
	}
}

unsigned __wrap_sdcard_read_blocks(uint8_t *buffer, uint32_t blocknum, unsigned blkcnt);

static int card_bounded(uint32_t sector, unsigned count)
{
	return CARD_META[0] == CARD_MAGIC && count &&
		sector < CARD_META[1] && count <= CARD_META[1] - sector;
}

DSTATUS __wrap_disk_initialize(BYTE drive)
{
	return drive == 0 && CARD_META[0] == CARD_MAGIC ? 0 : STA_NOINIT;
}

DSTATUS __wrap_disk_status(BYTE drive)
{
	return __wrap_disk_initialize(drive);
}

DRESULT __wrap_disk_read(BYTE drive, BYTE *buffer, LBA_t sector, UINT count)
{
	if(drive != 0)
		return RES_PARERR;
	return __wrap_sdcard_read_blocks(buffer, sector, count) ? RES_PARERR : RES_OK;
}

DRESULT __wrap_disk_write(BYTE drive, const BYTE *buffer, LBA_t sector, UINT count)
{
	(void)buffer;
	return card_bounded(sector, count) && drive == 0 ? RES_OK : RES_PARERR;
}

/* Mode-switch helpers poll cart registers that mGBA does not model. */
void __wrap_set_supercard_mode(unsigned mapped_area, bool write_access, bool sdcard_interface)
{
	(void)mapped_area;
	(void)write_access;
	(void)sdcard_interface;
}

void __wrap_write_supercard_mode(uint16_t modebits)
{
	(void)modebits;
}

unsigned __wrap_sdcard_init(t_card_info *info)
{
	if(CARD_META[0] != CARD_MAGIC)
		return 1;
	memset(info, 0, sizeof(*info));
	info->block_cnt = CARD_META[1];
	info->sdhc = 1;
	memcpy(info->prodname, "BOOT", 4);
	return 0;
}

unsigned __wrap_sdcard_reinit(void)
{
	return CARD_META[0] == CARD_MAGIC ? 0 : 1;
}

unsigned __wrap_sdcard_read_blocks(uint8_t *buffer, uint32_t blocknum, unsigned blkcnt)
{
	if(!card_bounded(blocknum, blkcnt))
		return 1;
	if(sd_fault_injected(blocknum, blkcnt))
		return 1;
	while(blkcnt--)
	{
		if(blocknum < CARD_META[2])
			memcpy(buffer, CARD_BASE + blocknum * 512, 512);
		else
			memset(buffer, 0, 512);
		buffer += 512;
		blocknum++;
	}
	return 0;
}

unsigned __wrap_sdcard_write_blocks(const uint8_t *buffer, uint32_t blocknum,
				    unsigned blkcnt)
{
	(void)buffer;
	if(sd_fault_injected(blocknum, blkcnt))
		return 1;
	return card_bounded(blocknum, blkcnt) ? 0 : 1;
}

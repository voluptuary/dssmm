/* Boot-pipeline harness bridge: emulate only the cartridge boundary
   (SD sectors, RTC, keys) so the unmodified kernel and FatFs run exactly
   as built. Metadata layout matches scripts/boot_harness_common.py:
   24-byte SAIR header at ROM+0x3FFFE8, SD image at ROM+0x400000.
     u32[3] packed: rtc_mode<<16 (lane keys/setinfo bits unused here)
     u32[4] key script (0 none, 1 A@180, 2 B@180, 3 A@600) */
#include <gba_base.h>
#include <gba_input.h>
#include <string.h>
#include "ff.h"
#include "diskio.h"
#include "../source/ez_define.h"

/* Boot-harness-only GBAtxt payload stub (Makefile filters the real
   gbatxt_payload.o out of TARGET=ezfomegade-boot builds so the
   harness image stays under the 2 MiB gate; the loader bounds check
   only needs the LZ77 header word. Real-payload coverage lives in
   test-gbatxt-payload.py and the txt-plugin native-launch case.) */
const unsigned int gbatxt_lz[1] = {(35748u << 8) | 0x10u};

#define CARD_BASE ((const BYTE *)0x08400000)
#define CARD_META ((const volatile u32 *)0x083FFFE8)
#define META_RTC_MODE ((CARD_META[3] >> 16) & 0xFF)
#define META_KEY_SCRIPT CARD_META[4]

#define META_FAULT CARD_META[5]
#define FAULT_SD_MODE (META_FAULT & 0xF)
#define FAULT_SD_PARAM ((META_FAULT >> 4) & 0xFFF)
static u32 sd_fault_calls;
static int sd_fault_injected(u32 sector, u32 count)
{
	sd_fault_calls++;
	switch(FAULT_SD_MODE)
	{
		case 1:
			return FAULT_SD_PARAM && (sd_fault_calls % FAULT_SD_PARAM) == 0;
		case 2:
			return sd_fault_calls <= FAULT_SD_PARAM;
		case 3: {
			u32 lo = FAULT_SD_PARAM, hi = lo + 64;
			return sector < hi && sector + count > lo;
		}
		default:
			return 0;
	}
}

#define CARD_MAGIC 0x52494153

static const volatile char save_type[] = "SRAM_V113";

DSTATUS __wrap_disk_initialize(BYTE drive)
{
	if(drive != 0 || CARD_META[0] != CARD_MAGIC)
		return STA_NOINIT;
	return 0;
}

DSTATUS __wrap_disk_status(BYTE drive)
{
	return __wrap_disk_initialize(drive);
}

DRESULT __wrap_disk_read(BYTE drive, BYTE *buffer, LBA_t sector, UINT count)
{
	if(drive != 0 || !count || sector >= CARD_META[1] ||
	   count > CARD_META[1] - sector)
		return RES_PARERR;
	if(sd_fault_injected(sector, count))
		return RES_ERROR;
	while(count--)
	{
		if(sector < CARD_META[2])
			memcpy(buffer, CARD_BASE + sector * 512, 512);
		else
			memset(buffer, 0, 512);
		buffer += 512;
		sector++;
	}
	return RES_OK;
}

DRESULT __wrap_disk_write(BYTE drive, const BYTE *buffer, LBA_t sector, UINT count)
{
	(void)buffer;
	if(drive != 0 || !count || sector >= CARD_META[1] ||
	   count > CARD_META[1] - sector)
		return RES_PARERR;
	return RES_OK;
}

void __wrap_SD_Disable(void) {}

void __wrap_Set_RTC_status(u16 status) { (void)status; }

u16 __wrap_SD_Response(void) { return 0; }

/* Packed metadata word 3 also carries the emulated FPGA version for the
   firmware-update gate: bits0-7 version, bits8-15 revision nibble. */
u16 __wrap_Read_FPGA_ver(void)
{
	return (u16)((CARD_META[3] & 0xFF) | (((CARD_META[3] >> 8) & 0xFF) << 12));
}

/* Read_FPGA_ver is inlined into the real Check_FW_update in its own
   translation unit, so wrap that entry point instead: preserve its
   ASC_DATA side effect, skip only when the emulated FPGA is current,
   and otherwise run the stock prompt (its version text then shows the
   emulated-hardware readback of 0 in mGBA). */
extern unsigned char *ASC_DATA;
extern unsigned char ASC_DATA_OLD[];
extern void __real_Check_FW_update(void);

void __wrap_Check_FW_update(void)
{
	unsigned fw = CARD_META[3] & 0xFF;
	unsigned rev = (CARD_META[3] >> 8) & 0xFF;
	int outdated = (rev == 0xA || rev == 0xB) ? fw < LX16_FW_built_in_ver
						  : fw < LX9_FW_built_in_ver;
	ASC_DATA = ASC_DATA_OLD;
	if(outdated)
		__real_Check_FW_update();
}

/* NOR SET/sav info: zeroed words are clamped by the kernel's own checks
   (language falls back to English, no pending save recovery). */
u16 __wrap_Read_SET_info(u32 offset)
{
	(void)offset;
	return 0;
}

void __wrap_Save_SET_info(u16 *buffer, u32 size)
{
	(void)buffer;
	(void)size;
}

u16 __wrap_Read_sav_info(u32 offset)
{
	(void)offset;
	return 0;
}

u8 __wrap_Save_sav_info(u16 *buffer, u32 size)
{
	(void)buffer;
	(void)size;
	return 1;
}

/* Note: Read_sav_info is inlined into Check_save_flag (same TU), so the
   emulated cart may show the stock save-error wait at boot; the harness
   default key script (B) dismisses it exactly as a user would. */

void __wrap_rtc_enable(void) {}
void __wrap_rtc_disenable(void) {}

int __wrap_rtc_gettime(u8 *time)
{
	static u32 rtc_calls;
	static u32 drift_total_seconds = 10 * 3600 + 47 * 60 + 23;
	rtc_calls++;
	if(META_RTC_MODE == 4)
	{
		if(rtc_calls & 1)
			return 1;
		time[0] = 0x10; time[1] = 0x47; time[2] = 0x23;
		return 0;
	}
	if(META_RTC_MODE == 5)
	{
		u32 tt = drift_total_seconds++;
		u32 h = (tt / 3600) % 24, m = (tt / 60) % 60, s = tt % 60;
		time[0] = (u8)(((h / 10) << 4) | (h % 10));
		time[1] = (u8)(((m / 10) << 4) | (m % 10));
		time[2] = (u8)(((s / 10) << 4) | (s % 10));
		return 0;
	}
	switch(META_RTC_MODE)
	{
		case 1:
			time[0] = 0x10; time[1] = 0x47; time[2] = 0x23;
			break;
		case 2:
			time[0] = 0xFF; time[1] = 0xFF; time[2] = 0xFF;
			break;
		case 3:
			time[0] = 0x23; time[1] = 0x59; time[2] = 0x58;
			break;
		default:
			time[0] = time[1] = time[2] = 0;
			break;
	}
	return 0;
}

static u32 key_scan_count;
static u16 key_prev_held, key_down_edge, key_up_edge;

static u16 key_script_held(void)
{
	unsigned start, button;
	if(META_KEY_SCRIPT == 0)
		return 0;
	if(META_KEY_SCRIPT == 4)
	{
		if(key_scan_count < 180 || key_scan_count >= 480)
			return 0;
		return ((key_scan_count / 3) & 1) ? KEY_A : 0;
	}
	if(META_KEY_SCRIPT == 5)
	{
		if(key_scan_count < 400)
			return KEY_R;
		if(key_scan_count < 440)
			return KEY_A;
		return 0;
	}
	start = META_KEY_SCRIPT == 3 ? 600 : 180;
	button = META_KEY_SCRIPT == 2 ? KEY_B : KEY_A;
	return key_scan_count >= start && key_scan_count < start + 40 ? button : 0;
}

void __wrap_scanKeys(void)
{
	u16 held = key_script_held();
	key_down_edge = held & ~key_prev_held;
	key_up_edge = key_prev_held & ~held;
	key_prev_held = held;
	key_scan_count++;
}

u16 __wrap_keysDown(void) { return key_down_edge; }
u16 __wrap_keysUp(void) { return key_up_edge; }
u16 __wrap_keysDownRepeat(void) { return key_down_edge; }
u16 __wrap_keysHeld(void) { return key_prev_held; }

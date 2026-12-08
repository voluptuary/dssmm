/* Boot-pipeline harness bridge: emulate only the AIR cartridge boundary
   (SD sectors, RTC, FPGA version register, NOR SET-info, NOR catalog and
   physical keys) so the unmodified kernel, FatFs, settings parser and
   firmware-update prompt run exactly as built. The SD image and harness
   metadata are embedded in the fixture ROM by
   scripts/build-air-boot-harness.py:
     metadata (24 bytes) at 0x08000000 + 0x3FFFE8, image at +0x400000
       u32[0] 'SAIR' magic
       u32[1] total SD sectors
       u32[2] sectors actually embedded (zero tail reconstructed)
       u32[3] packed: FPGA fw | rev<<8 | rtc_mode<<16 | setinfo_mode<<24
       u32[4] key script (0 none, 1 A@180, 2 B@180, 3 A@600)
       u32[5] reserved */
#include <gba_base.h>
#include <gba_input.h>
#include <string.h>
#include "ff.h"
#include "diskio.h"
#include "../source/ez_define.h"
#include "../source/ezkernel.h"

#define CARD_BASE ((const BYTE *)0x08400000)
#define CARD_META ((const volatile u32 *)0x083FFFE8)
#define META_TOTAL_SECTORS CARD_META[1]
#define META_IMAGE_SECTORS CARD_META[2]
#define META_FPGA_FW (CARD_META[3] & 0xFF)
#define META_FPGA_REV ((CARD_META[3] >> 8) & 0xFF)
#define META_RTC_MODE ((CARD_META[3] >> 16) & 0xFF)
#define META_SETINFO_MODE ((CARD_META[3] >> 24) & 0xFF)
#define META_KEY_SCRIPT CARD_META[4]
#define CARD_MAGIC 0x52494153 /* 'SAIR' */

/* Keep mGBA save autodetection on SRAM without requiring a BIOS. */
static const volatile char save_type[] = "SRAM_V113";

extern u32 game_total_NOR;
extern u32 gl_norOffset;

/* Strict memory canaries (harness only): fill the free EWRAM heap and
   the unused IWRAM stack gap with patterns at first SD init, then
   verify them on every key scan. mGBA mirrors RAM, so an overflow
   would otherwise wrap silently; a violation paints BG palette 0
   magenta (and marks SRAM[0]=0xEE) so captures reveal it. The kernel
   uses no malloc (FatFs LFN buffer is static), so heap writes are
   genuine overflows. */
extern char __eheap_start;
extern char __iwram_overlay_start;
static int memory_canary_ready;
static int memory_canary_violated;
static u32 iwram_canary_end;

static u32 current_sp(void)
{
	u32 sp;
	asm volatile("mov %0, sp" : "=r"(sp));
	return sp;
}

static void memory_canary_init(void)
{
	volatile u8 *p;
	u32 heap_start = (u32)&__eheap_start;
	u32 static_end = (u32)&__iwram_overlay_start;
	u32 sp = current_sp();
	u32 end = sp > 0x200 ? sp - 0x200 : static_end;
	if(memory_canary_ready)
		return;
	for(p = (volatile u8 *)heap_start; p < (volatile u8 *)0x02040000; p++)
		*p = 0xA5;
	if(end > 0x03007fa0)
		end = 0x03007fa0;
	if(end < static_end)
		end = static_end;
	iwram_canary_end = end;
	for(p = (volatile u8 *)static_end; p < (volatile u8 *)end; p++)
		*p = 0x5A;
	memory_canary_ready = 1;
}

static void memory_canary_check(void)
{
	volatile u8 *p;
	u32 sp, end;
	int bad = 0;
	if(!memory_canary_ready || memory_canary_violated)
		return;
	for(p = (volatile u8 *)&__eheap_start; p < (volatile u8 *)0x02040000; p++)
		if(*p != 0xA5) { bad = 1; break; }
	if(!bad) {
		sp = current_sp();
		end = iwram_canary_end;
		if(sp > 0x200 && end > sp - 0x200)
			end = sp - 0x200;
		for(p = (volatile u8 *)&__iwram_overlay_start; p < (volatile u8 *)end; p++)
			if(*p != 0x5A) { bad = 1; break; }
	}
	if(bad) {
		memory_canary_violated = 1;
		*(volatile u16 *)0x06000000 = 0x7C1F;
		*(volatile u8 *)0x0E000000 = 0xEE;
	}
}

/* ------------------------------------------------------------------ */
/* SD sector transport (the only FatFs boundary the harness replaces)  */

DSTATUS __wrap_disk_initialize(BYTE drive)
{
	memory_canary_init();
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
	if(drive != 0 || !count || sector >= META_TOTAL_SECTORS ||
	   count > META_TOTAL_SECTORS - sector)
		return RES_PARERR;
	while(count--)
	{
		if(sector < META_IMAGE_SECTORS)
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
	/* Boot captures are read-only; accept writes without persisting. */
	(void)buffer;
	if(drive != 0 || !count || sector >= META_TOTAL_SECTORS ||
	   count > META_TOTAL_SECTORS - sector)
		return RES_PARERR;
	return RES_OK;
}

/* ------------------------------------------------------------------ */
/* Cartridge control registers with no mGBA model                      */

void __wrap_SD_Disable(void) {}

void __wrap_Set_RTC_status(u16 status) { (void)status; }

u16 __wrap_SD_Response(void) { return 0; } /* never busy */

u16 __wrap_Read_FPGA_ver(void)
{
	return (u16)((META_FPGA_REV << 12) | META_FPGA_FW);
}

/* The version register read is inlined into the real Check_FW_update in
   its own translation unit, so wrap that entry point instead: supply the
   emulated register value and let the stock FW_update prompt/write code
   run unchanged when the emulated FPGA is older than the bundled LX16. */
extern void FW_update(u16, u16, void *, u32, u32, u32);

void __wrap_Check_FW_update(void)
{
	u16 ver = (u16)((META_FPGA_REV << 12) | META_FPGA_FW);
	if((ver & 0xFF) < LX16_FW_built_in_ver)
		FW_update(ver & 0xFF, LX16_FW_built_in_ver,
			  LX16_newomega_top_bin_address,
			  LX16_newomega_top_bin_size, LX16_FW_crc32,
			  LX16_write_address);
}

/* ------------------------------------------------------------------ */
/* RTC                                                                 */

void __wrap_rtc_enable(void) {}
void __wrap_rtc_disenable(void) {}

int __wrap_rtc_gettime(u8 *time)
{
	switch(META_RTC_MODE)
	{
		case 1: /* plausible BCD 10:47:23 */
			time[0] = 0x10; time[1] = 0x47; time[2] = 0x23;
			break;
		case 2: /* garbage bytes */
			time[0] = 0xFF; time[1] = 0xFF; time[2] = 0xFF;
			break;
		case 3: /* BCD 23:59:58 */
			time[0] = 0x23; time[1] = 0x59; time[2] = 0x58;
			break;
		default: /* zeroed */
			time[0] = time[1] = time[2] = 0;
			break;
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* NOR flash SET-info + catalog                                        */

static u16 set_info_shadow[0x200];
static int set_info_ready;

static void set_info_init(void)
{
	if(set_info_ready)
		return;
	set_info_ready = 1;
	if(META_SETINFO_MODE == 1)
	{
		for(unsigned i = 0; i < 0x200; i++)
			set_info_shadow[i] = 0xFFFF;
	}
	else if(META_SETINFO_MODE == 0)
	{
		memset(set_info_shadow, 0, sizeof(set_info_shadow));
		set_info_shadow[address_language] = 0xE1E1;
		set_info_shadow[address_show_Thumbnail] = 1; /* stock On/Shared */
		set_info_shadow[address_ModeB_INIT] = 1;
	}
	else
	{
		memset(set_info_shadow, 0, sizeof(set_info_shadow));
	}
}

u16 __wrap_Read_SET_info(u32 offset)
{
	set_info_init();
	return offset < 0x200 ? set_info_shadow[offset] : 0;
}

void __wrap_Save_SET_info(u16 *buffer, u32 size)
{
	set_info_init();
	unsigned count = size < 0x200 ? size : 0x200;
	memcpy(set_info_shadow, buffer, count * sizeof(u16));
}

u16 __wrap_Read_sav_info(u32 offset)
{
	(void)offset;
	return 0;
}

void __wrap_Check_NOR_flash(void)
{
	memset(pNorFS, 0, sizeof(FM_NOR_FS) * MAX_NOR);
	game_total_NOR = 0;
	gl_norOffset = 0;
}

/* ------------------------------------------------------------------ */
/* Physical keys (scan-count scripted)                                 */

static u32 key_scan_count;
static u16 key_prev_held, key_down_edge, key_up_edge;

static u16 key_script_held(void)
{
	unsigned start = META_KEY_SCRIPT == 3 ? 600 : 180;
	unsigned button = META_KEY_SCRIPT == 2 ? KEY_B : KEY_A;
	if(META_KEY_SCRIPT == 0)
		return 0;
	return key_scan_count >= start && key_scan_count < start + 40 ? button : 0;
}

void __wrap_scanKeys(void)
{
	u16 held;
	memory_canary_check();
	held = key_script_held();
	key_down_edge = held & ~key_prev_held;
	key_up_edge = key_prev_held & ~held;
	key_prev_held = held;
	key_scan_count++;
}

u16 __wrap_keysDown(void) { return key_down_edge; }
u16 __wrap_keysUp(void) { return key_up_edge; }
u16 __wrap_keysDownRepeat(void) { return key_down_edge; }
u16 __wrap_keysHeld(void) { return key_prev_held; }

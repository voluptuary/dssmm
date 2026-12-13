#include <gba_video.h>
#include <gba_interrupt.h>
#include <gba_systemcalls.h>
#include <gba_input.h>
#include <gba_compression.h>
#include <stdio.h>
#include <stdlib.h>
#include <gba_base.h>
#include <gba_dma.h>
#include <string.h>

#include "ez_define.h"
#include "ezkernel.h"
#include "draw.h"
#include "Ezcard_OP.h"
#include "nor_flash_status.h"
#include "nor_info_policy.h"
#include "nor_art_path.h"

//#include "fw.h"

#include "lang.h"

const u32 image_bin_size2=952016;


extern unsigned char ASC_DATA_OLD[];

extern u32 FAT_table_buffer[FAT_table_size/4]EWRAM_BSS;

extern u32 key_L;

extern FIL gfile;
// --------------------------------------------------------------------
extern void HardReset(void);
extern void SoftReset_now(void);

// --------------------------------------------------------------------
/* EZ-FLASH FPGA register unlock/lock sequence required before any
   control-register write (unlock x4, target write, lock). */
static inline __attribute__((always_inline)) void EzFpgaWrite(volatile u16 *reg, u16 val)
{
    *(volatile u16 *)0x9fe0000 = 0xd200;
    *(volatile u16 *)0x8000000 = 0x1500;
    *(volatile u16 *)0x8020000 = 0xd200;
    *(volatile u16 *)0x8040000 = 0x1500;
    *reg = val;
    *(volatile u16 *)0x9fc0000 = 0x1500;
}

void IWRAM_CODE SetSDControl(u16  control)
{
	EzFpgaWrite((volatile u16 *)0x9400000, control);
}
// --------------------------------------------------------------------
void IWRAM_CODE SD_Enable(void)
{
	SetSDControl(1);
}
// --------------------------------------------------------------------
void IWRAM_CODE SD_Read_state(void)
{
	SetSDControl(3);
}
// --------------------------------------------------------------------
void IWRAM_CODE SD_Disable(void)
{
	SetSDControl(0);
}
// --------------------------------------------------------------------
u16 IWRAM_CODE SD_Response(void)
{
	return *(vu16 *)0x9E00000;
}
// --------------------------------------------------------------------
u32 IWRAM_CODE Wait_SD_Response()
{
	vu16 res;
	u32 count=0;
	while(1)
	{
		res = SD_Response();
		if(res != 0xEEE1)
		{
			return 0;
		}

		count++;
		if(count>0x100000)
		{
			//DEBUG_printf("time out %x",res);
			//wait_btn();
			return 1;
		}
	}
}
// --------------------------------------------------------------------
u32 IWRAM_CODE Read_SD_sectors(u32 address,u16 count,u8* SDbuffer)
{
	SD_Enable();

	u16 i;
	u16 blocks;
	u32 res;
	u32 times=2;
	for(i=0;i<count;i+=4)
	{
		blocks = (count-i>4)?4:(count-i);

	read_again:
		*(vu16 *)0x9fe0000 = 0xd200;
		*(vu16 *)0x8000000 = 0x1500;
		*(vu16 *)0x8020000 = 0xd200;
		*(vu16 *)0x8040000 = 0x1500;
		*(vu16 *)0x9600000 = ((address+i)&0x0000FFFF) ;
		*(vu16 *)0x9620000 = ((address+i)&0xFFFF0000) >>16;
		*(vu16 *)0x9640000 = blocks;
		*(vu16 *)0x9fc0000 = 0x1500;
		SD_Read_state();
		res = Wait_SD_Response();
		SD_Enable();
		if(res==1)
		{
			times--;
			if(times)
			{
				delay(5000);
				goto read_again;
			}
			/* Do not expose stale SRAM contents as a successful sector read. */
			SD_Disable();
			return 1;
		}
		dmaCopy((void*)0x9E00000, SDbuffer+i*512, blocks*512);
	}
	SD_Disable();
	return 0;
}
// --------------------------------------------------------------------
u32 IWRAM_CODE Write_SD_sectors(u32 address,u16 count, const u8* SDbuffer)
{
	SD_Enable();
	SD_Read_state();
	u16 i;
	u16 blocks;
	u32 res;
	for(i=0;i<count;i+=4)
	{
		blocks = (count-i>4)?4:(count-i);

		dmaCopy( SDbuffer+i*512,(void*)0x9E00000, blocks*512);
		*(vu16 *)0x9fe0000 = 0xd200;
		*(vu16 *)0x8000000 = 0x1500;
		*(vu16 *)0x8020000 = 0xd200;
		*(vu16 *)0x8040000 = 0x1500;
		*(vu16 *)0x9600000 = ((address+i)&0x0000FFFF);
		*(vu16 *)0x9620000 = ((address+i)&0xFFFF0000) >>16;
		*(vu16 *)0x9640000 = 0x8000+blocks;
		*(vu16 *)0x9fc0000 = 0x1500;

		res = Wait_SD_Response();
		if(res==1)
		{
			/* Leave the cartridge SD interface in the same state as on success. */
			SD_Disable();
			return 1;
		}
	}
	delay(3000);
	SD_Disable();
	return 0;
}
// --------------------------------------------------------------------
static inline __attribute__((always_inline)) void FlashProgressTick(u32 poll_count, NOR_FlashProgressCallback progress, void *progress_context)
{
	if(progress && ((poll_count & 0xFFFFu) == 0))
	{
		u16 callback_ime = REG_IME;
		progress(progress_context);
		REG_IME = callback_ime;
	}
}

u8 IWRAM_CODE Wait_Flash_Operation(vu16 *flash, vu16 *status, u16 expected,
	u8 write_buffer, NOR_FlashProgressCallback progress, void *progress_context)
{
	u32 poll_count = 0;
	u16 first, second;
	u16 callback_ime;
	NOR_StatusDecision decision;

	for(;;)
	{
		first = *status;
		second = *status;
		decision = NOR_ClassifyStatusPair(first, second, write_buffer);

		if(decision == NOR_STATUS_BUSY)
		{
			poll_count++;
			FlashProgressTick(poll_count, progress, progress_context);
			continue;
		}
		if(decision == NOR_STATUS_BUFFER_ABORT)
		{
			flash[0x555] = 0xAA;
			flash[0x2AA] = 0x55;
			flash[0x555] = 0xF0;
			return 0;
		}
		if(decision == NOR_STATUS_CONFIRM_DQ5)
		{
			first = *status;
			second = *status;
			decision = NOR_ClassifyDQ5ConfirmPair(first, second);
			if(decision == NOR_STATUS_OPERATION_FAILED)
			{
				*flash = 0xF0;
				return 0;
			}
		}

		first = *status;
		second = *status;
		decision = NOR_ClassifyReadbackPair(first, second, expected);
		if(decision == NOR_STATUS_OPERATION_COMPLETE)
			return 1;
		if(decision == NOR_STATUS_BUSY)
		{
			poll_count++;
			FlashProgressTick(poll_count, progress, progress_context);
			continue;
		}

		*flash = 0xF0;
		return 0;
	}
}

u8 IWRAM_CODE Verify_Flash_Erased(vu16 *start, u32 word_count)
{
	u32 i;
	for(i=0;i<word_count;i++)
		if(start[i] != 0xFFFF)
			return 0;
	return 1;
}

u8 IWRAM_CODE Verify_Flash_Data(vu16 *start, const vu16 *expected, u32 word_count)
{
	u32 i;
	for(i=0;i<word_count;i++)
		if(start[i] != expected[i])
			return 0;
	return 1;
}

u16 IWRAM_CODE Read_S71NOR_ID()
{
	u16 ID1;
	*((vu16 *)(FlashBase_S71)) = 0xF0;
	*((vu16 *)(FlashBase_S71+0x555*2)) = 0xAA;
	*((vu16 *)(FlashBase_S71+0x2AA*2)) = 0x55;
	*((vu16 *)(FlashBase_S71+0x555*2)) = 0x90;
	ID1 = *((vu16 *)(FlashBase_S71+0xE*2));
	*((vu16 *)(FlashBase_S71)) = 0xF0;
	return ID1;
}
// --------------------------------------------------------------------
u16 Read_S98NOR_ID()
{
	u16 ID1;
	*((vu16 *)(FlashBase_S98)) = 0xF0 ;
	*((vu16 *)(FlashBase_S98+0x555*2)) = 0xAA;
	*((vu16 *)(FlashBase_S98+0x2AA*2)) = 0x55;
	*((vu16 *)(FlashBase_S98+0x555*2)) = 0x90;
	ID1 = *((vu16 *)(FlashBase_S98+0xE*2));
	*((vu16 *)(FlashBase_S98)) = 0xF0;
	return ID1;
}
// --------------------------------------------------------------------
void IWRAM_CODE SetRompage(u16 page)
{
	EzFpgaWrite((volatile u16 *)0x9880000, page);//C4
}
// --------------------------------------------------------------------
void  IWRAM_CODE SetbufferControl(u16  control)
{
	EzFpgaWrite((volatile u16 *)0x9420000, control);//A1
}
// --------------------------------------------------------------------
void IWRAM_CODE SetPSRampage(u16 page)
{
	EzFpgaWrite((volatile u16 *)0x9860000, page);//C3
}
// --------------------------------------------------------------------
void IWRAM_CODE SetRampage(u16 page)
{
	EzFpgaWrite((volatile u16 *)0x9c00000, page);//E0
}
// --------------------------------------------------------------------
// --------------------------------------------------------------------
void IWRAM_CODE Send_FATbuffer(u32*buffer,u32 mode)
{
	SetbufferControl(1);
	dmaCopy(buffer,(void*)0x9E00000, 0x400);
	if(mode==2)
	{
		SetbufferControl(0);
		return;
	}
	SetbufferControl(3);
	if(mode==1)
	{
		SetbufferControl(0);
		return;
	}

	/* Generous caps (16x the pre-8.5.0 bound): legit drain completes far
	   sooner; a wedged response must reach SetbufferControl(0) instead
	   of hanging the launch forever. */
	u16 res;
	u32 tries = 0;
	while(tries < 0x1000000)
	{
		res = SD_Response();
		if(res != 0x0000)
			break;
		tries++;
	}

	tries = 0;
	while(tries < 0x1000000)
	{
		res = SD_Response();
		if(res != 0x0001)
			break;
		tries++;
	}
	SetbufferControl(0);
}
// --------------------------------------------------------------------
#define	RESET_EWRAM		  (1<<0)	/*!< Clear 256K on-board WRAM			*/
#define	RESET_IWRAM		  (1<<1)	/*!< Clear 32K in-chip WRAM				*/
#define	RESET_PALETTE		(1<<2)	/*!< Clear Palette						*/
#define	RESET_VRAM 	    (1<<3)	/*!< Clear VRAM							*/
#define	RESET_OAM		 	  (1<<4)	/*!< Clear OAM							*/
#define	RESET_SIO		 	  (1<<5)	/*!< Switches to general purpose mode	*/
#define	RESET_SOUND		 	(1<<6)	/*!< Reset Sound registers				*/
#define	RESET_OTHER		 	(1<<7)	/*!< all other registers				*/
// --------------------------------------------------------------------
extern u16 gl_ingame_RTC_open_status;

/* Caller has quiesced launcher audio/DMA before changing the ROM window. */
extern void DE_BootHandoff(u32 mode) __attribute__((noreturn));
void IWRAM_CODE SetRompageWithHardReset(u16 page,u32 bootmode)
{
    if(bootmode > 4 || (bootmode == 1 && key_L))
        bootmode = 5; /* Existing soft reset without clearing EWRAM. */
    REG_IME = 0;
    Set_RTC_status(gl_ingame_RTC_open_status);
    SetRompage(page);
    DE_BootHandoff(bootmode);
}
// --------------------------------------------------------------------
void IWRAM_CODE ReadSram(u32 address, u8* data , u32 size )
{
	register unsigned int i ;
	for(i=0;i<size;i++)
	{
		data[i]=*(u8*)(address+i);
	}
}
// --------------------------------------------------------------------
void IWRAM_CODE WriteSram(u32 address, u8* data , u32 size )
{
	register unsigned int i ;
	for(i=0;i<size;i++)
	{
		*(vu8*)(address+i)=data[i];
	}
}
// --------------------------------------------------------------------
void IWRAM_CODE Bank_Switching(u8 bank)
{
	*((vu8 *)(SAVE_sram_base+0x5555)) = 0xAA ;
	*((vu8 *)(SAVE_sram_base+0x2AAA)) = 0x55 ;
	*((vu8 *)(SAVE_sram_base+0x5555)) = 0xB0 ;
	*((vu8 *)(SAVE_sram_base+0x0000)) = bank ;
}
// --------------------------------------------------------------------
/* Bounded legacy toggle poll for Save_info (0x100000 double-reads, the
   pre-8.5.0 upstream bound restored by the audit-1 fix). */
static inline __attribute__((always_inline)) int SaveInfo_PollStable(volatile u16 *addr)
{
	u32 tries = 0;
	vu16 v1, v2;
	do
	{
		v1 = *addr;
		v2 = *addr;
	}while(v1!=v2 && ++tries < 0x100000);
	return v1 == v2;
}

u8 IWRAM_CODE Save_info(u32 info_offset, u16 * info_buffer,u32 buffersize, u8 legacy_polling)
{
	u32 offset;
	vu16* buf = (vu16*)info_buffer ;
	register u32 loopwrite ;
	u16 old_ie = REG_IE;
	u8 succeeded = 0;

	/* The default VBlank handler is in S71 ROM, which is busy during these commands. */
	REG_IE = old_ie & (u16)~IRQ_VBLANK;
	u16 S71id = Read_S71NOR_ID();
	*((vu16 *)(FlashBase_S71)) = 0xF0 ;

	offset= info_offset;//0x7A0000/0x7B0000 ;

	*((vu16 *)(FlashBase_S71+0x555*2)) = 0xAA ;
	*((vu16 *)(FlashBase_S71+0x2AA*2)) = 0x55 ;
	*((vu16 *)(FlashBase_S71+0x555*2)) = 0x80 ;
	*((vu16 *)(FlashBase_S71+0x555*2)) = 0xAA ;
	*((vu16 *)(FlashBase_S71+0x2AA*2)) = 0x55 ;
	*((vu16 *)(FlashBase_S71+offset)) = 0x30 ;//erase
	if(legacy_polling)
	{
		if(!SaveInfo_PollStable((volatile u16*)(FlashBase_S71+offset))) goto save_info_done;
			}
	else
	{
		if(!Wait_Flash_Operation((vu16*)FlashBase_S71,
			(vu16*)(FlashBase_S71+offset), 0xFFFF, 0, 0, 0))
			goto save_info_done;
		if(!Verify_Flash_Erased((vu16*)(FlashBase_S71+offset),0x10000/2))
			goto save_info_done;
	}
	//erase finish
	if(S71id == 0x2202) //PL064
	{
		for(loopwrite=0;loopwrite<buffersize/2;loopwrite++)
		{
			*((vu16 *)(FlashBase_S71+0x555*2)) = 0xAA ;
			*((vu16 *)(FlashBase_S71+0x2AA*2)) = 0x55 ;
			*((vu16 *)(FlashBase_S71+0x555*2)) = 0xA0 ;
			*((vu16 *)(FlashBase_S71+offset+loopwrite*2)) = buf[loopwrite];
			if(legacy_polling)
			{
				if(!SaveInfo_PollStable((volatile u16*)(FlashBase_S71+offset+loopwrite*2))) goto save_info_done;
							}
			else if(!Wait_Flash_Operation((vu16*)FlashBase_S71,
				(vu16*)(FlashBase_S71+offset+loopwrite*2), buf[loopwrite], 0, 0, 0))
				goto save_info_done;
		}
	}
	else { //GL064
		u32 i;
		for(loopwrite=0;loopwrite<(buffersize/32);loopwrite++)
		{
			*((vu16 *)(FlashBase_S71+0x555*2)) = 0xAA;
			*((vu16 *)(FlashBase_S71+0x2AA*2)) = 0x55;
			*((vu16 *)(FlashBase_S71+offset+loopwrite*32)) = 0x25;
			*((vu16 *)(FlashBase_S71+offset+loopwrite*32)) = 15;
			for(i=0;i<=15;i++)
			{
				*((vu16 *)(FlashBase_S71+offset+loopwrite*32 +2*i )) = buf[loopwrite*16+i];
			}
			*((vu16 *)(FlashBase_S71+offset+loopwrite*32)) = 0x29;
			if(legacy_polling)
			{
				if(!SaveInfo_PollStable((volatile u16*)(FlashBase_S71+offset+loopwrite*32))) goto save_info_done;
							}
			else
			{
				if(!Wait_Flash_Operation((vu16*)FlashBase_S71,
					(vu16*)(FlashBase_S71+offset+loopwrite*32+0x1E),
					buf[loopwrite*16+15], 1, 0, 0))
					goto save_info_done;
				if(!Verify_Flash_Data((vu16*)(FlashBase_S71+offset+loopwrite*32),
					&buf[loopwrite*16],16))
					goto save_info_done;
			}
		}
	}

	succeeded = 1;
save_info_done:
	*((vu16 *)(FlashBase_S71)) = 0xF0;
	REG_IE = old_ie;
	return succeeded;
}

// --------------------------------------------------------------------
/*
 * Info records are written through ROM-resident wrappers so the comparison below runs before any
 * flash command: the chip is in read-array mode because the caller executes from this same flash.
 * Unchanged content is not rewritten (Save_info erases a whole sector before it programs), which
 * keeps steady-state boots and repeated saves from touching flash. Any difference falls through to
 * the unmodified writer. The wrappers hold no flash-command code, so they do not need IWRAM.
 */
static u8 Save_info_if_changed(u32 info_offset, u16 *info_buffer, u32 buffersize, u8 legacy_polling)
{
	if(NorInfo_RegionMatches((const vu16*)(FlashBase_S71+info_offset), info_buffer, buffersize))
		return 1;
	return Save_info(info_offset, info_buffer, buffersize, legacy_polling);
}
// --------------------------------------------------------------------
u8 Save_sav_info(u16 * SAV_info_buffer,u32 buffersize)
{
	return Save_info_if_changed(SAVE_info_offset, SAV_info_buffer,buffersize,0);
}
// --------------------------------------------------------------------
u8 Save_NOR_info(u16 * NOR_info_buffer,u32 buffersize)
{
	return Save_info_if_changed(NOR_info_offset, NOR_info_buffer,buffersize,0);
}

u8 Save_NOR_info_with_art_path(u16 *NOR_info_buffer, u32 buffersize,
	u32 slot, const char *art_path, u8 clear_art_paths)
{
	u32 catalog_size = sizeof(pNorFS);
	u32 paths_size = MAX_NOR * MAX_path_len;
	u32 storage_size = buffersize + paths_size;
	u32 i;
	u8 *storage = pReadCache;
	u8 *paths;
	const volatile u8 *saved_paths;

	if(!NOR_info_buffer || buffersize != catalog_size ||
		storage_size > MAX_pReadCache_size || storage_size > 0x10000 ||
		(!clear_art_paths && slot >= MAX_NOR))
		return 0;

	memcpy(storage, NOR_info_buffer, buffersize);
	paths = storage + buffersize;
	if(clear_art_paths)
		memset(paths, 0, paths_size);
	else
	{
		saved_paths = (const volatile u8*)((const u8*)FlashBase_S71 +
			NOR_info_offset + buffersize);
		for(i = 0; i < paths_size; i++)
			paths[i] = saved_paths[i];
		NOR_StoreArtPathRecord((char*)paths + slot * MAX_path_len,
			MAX_path_len, art_path);
	}

	return Save_info_if_changed(NOR_info_offset, (u16*)storage, storage_size, 0);
}

const char *Read_NOR_art_path(u32 slot)
{
	const char *path;

	if(slot >= MAX_NOR)
		return "";
	path = (const char*)((const u8*)FlashBase_S71 + NOR_info_offset +
		sizeof(pNorFS) + slot * MAX_path_len);
	return NOR_ValidArtPathRecord(path, MAX_path_len);
}
// --------------------------------------------------------------------
void Save_SET_info(u16 * SET_info_buffer,u32 buffersize)
{
	Save_info_if_changed(SET_info_offset, SET_info_buffer,buffersize,1);
}
// --------------------------------------------------------------------
void IWRAM_CODE Read_NOR_info()
{
	register u32 loopwrite ;
	/* The destination is read as halfwords, so bound the loop in halfwords too. */
	for(loopwrite=0;loopwrite<sizeof(pNorFS)/(sizeof(u16));loopwrite++)
	{
		((u16*)pNorFS)[loopwrite] = *((vu16 *)(FlashBase_S71+NOR_info_offset+loopwrite*2));
	}
}
// --------------------------------------------------------------------
u16 IWRAM_CODE Read_SET_info(u32 offset)
{
	return *((vu16 *)(FlashBase_S71+SET_info_offset+offset*2));
}
// --------------------------------------------------------------------
u16 IWRAM_CODE Read_sav_info(u32 offset)
{
	return *((vu16 *)(FlashBase_S71+SAVE_info_offset+offset*2));
}
// --------------------------------------------------------------------
void IWRAM_CODE SetSPIControl(u16  control)
{
	EzFpgaWrite((volatile u16 *)0x9660000, control);
}
// --------------------------------------------------------------------
void IWRAM_CODE SPI_Enable(void)
{
	SetSPIControl(1);
}
// --------------------------------------------------------------------
void IWRAM_CODE SPI_Disable(void)
{
	SetSPIControl(0);
}
// --------------------------------------------------------------------
u16 IWRAM_CODE Read_FPGA_ver(void)
{
	u16 Read_SPI;
	SPI_Enable();
	Read_SPI =  *(vu16 *)0x9E00000;
	SPI_Disable();
	return Read_SPI;
}
// --------------------------------------------------------------------
void IWRAM_CODE SetSPIWrite(u16  control)
{
	EzFpgaWrite((volatile u16 *)0x9680000, control);
}
// --------------------------------------------------------------------
void IWRAM_CODE SPI_Write_Enable(void)
{
	SetSPIWrite(1);
}
// --------------------------------------------------------------------
void IWRAM_CODE SPI_Write_Disable(void)
{
	SetSPIWrite(0);
}
// --------------------------------------------------------------------
void IWRAM_CODE Set_RTC_status(u16  status)
{
	EzFpgaWrite((volatile u16 *)0x96A0000, status);
}
// --------------------------------------------------------------------
/*void IWRAM_CODE Set_AUTO_save(u16  mode)
{
	EzFpgaWrite((volatile u16 *)0x96C0000, mode);
}*/
// --------------------------------------------------------------------
void IWRAM_CODE Set_LED_control(u16  status)
{
	EzFpgaWrite((volatile u16 *)0x96E0000, status);
}
// --------------------------------------------------------------------
void IWRAM_CODE Set_64MROM_flag(u16  flag)
{
	EzFpgaWrite((volatile u16 *)0x9700000, flag);
}
// --------------------------------------------------------------------

// Prompt-only version check: on mismatch the user is directed to the
// official kernel; the firmware-update payload path is retained below
// only as historical reference (deliberately not executed).

void IWRAM_CODE Check_FW_update()
{
	ASC_DATA = ASC_DATA_OLD;
	u32 offset_Y = 5;
	u32 line_x = 17;
	char msg[100];

	//DEBUG_printf("Current_FW_ver %x ",Current_FW_ver);
	Clear(0, 0, 240, 160, RGB(0,18,24), 1);

	sprintf(msg,"FIRMWARE UPDATE");
	DrawHZText12(msg,0,75,offset_Y+0*line_x, 0x7FFF,1);

	u16 DEcard_FW_readver = Read_FPGA_ver();
	u16 DEcard_FW_ver = DEcard_FW_readver & 0x00FF;

	u8 updateFirmware = 0;

	if((DEcard_FW_readver & 0xF000) == 0xB000  || (DEcard_FW_readver & 0xF000) == 0xA000){ //lx16  note that, 0xA000 is initially,fix here
		if(DEcard_FW_ver < LX16_FW_built_in_ver){
			updateFirmware = 1;
		}
	}
	else{//lx9
		if(DEcard_FW_ver < LX9_FW_built_in_ver){
			updateFirmware = 1;
		}
	}

	if (updateFirmware) {
		sprintf(msg,"Current firmware version: V%02d",DEcard_FW_readver);
		DrawHZText12(msg,0,2,offset_Y+1*line_x, 0x7FFF,1);

		sprintf(msg,"Please use the OFFICIAL kernel to");
		DrawHZText12(msg,0,2,offset_Y+3*line_x, 0x7FFF,1);

		sprintf(msg,"update firmware. Sorry.");
		DrawHZText12(msg,0,2,offset_Y+4*line_x, 0x7FFF,1);

		sprintf(msg,"Press (B) to skip.");
		DrawHZText12(msg,0,2,offset_Y+6*line_x, 0x7FFF,1);

        REG_DISPCNT &= (u16)~0x0080;
		while(1)
		{
			VBlankIntrWait();

			scanKeys();
			u16 keys = keysDown();

			if (keys & KEY_B) {
				break;
			}
		}
	}
    REG_DISPCNT |= 0x0080;
}
// --------------------------------------------------------------------

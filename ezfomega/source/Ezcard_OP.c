#include <gba_video.h>
#include <gba_interrupt.h>
#include <gba_sound.h>
#include <gba_systemcalls.h>
#include <gba_input.h>
#include <stdio.h>
#include <stdlib.h>
#include <gba_base.h>
#include "Ezcard_OP.h"
#include <gba_dma.h>
#include <string.h>

extern void delay(u32 R0);
void IWRAM_CODE Set_RTC_status(u16  status);
extern void SoftReset_now(u16 unknown1, u16 unknown2); /* reset.s: copies SoftReset stub to IWRAM top, sets SP, SWI 0; args unused by stub */
extern void HardReset();
int aP_depack(u8 *source,u8 *destination);

#include "ezkernel.h"
#include "draw.h"
extern u32 FAT_table_buffer[FAT_table_size/4]EWRAM_BSS;

#include "lang.h"
extern unsigned char ASC_DATA_OLD[];

extern     u32 key_L;


extern FIL gfile;
// --------------------------------------------------------------------
#ifndef FlashBase_S71
#define FlashBase_S71		0x08000000
#endif

#define NOR_info_offset 0x7A0000
#define SET_info_offset 0x7B0000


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
    while(1) {
        res = SD_Response();
        if(res != 0xEEE1) {
            return 0;
        }
        count++;
        if(count>0x100000) {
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
    for(i=0; i<count; i+=4) {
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
        if(res==1) {
            times--;
            if(times) {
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
u32 IWRAM_CODE Write_SD_sectors(u32 address,u16 count, u8* SDbuffer)
{
    SD_Enable();
    SD_Read_state();
    u16 i;
    u16 blocks;
    u32 res;
    for(i=0; i<count; i+=4) {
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
        if(res==1) {
            SD_Disable();
            return 1;
        }
    }
    delay(3000);
    SD_Disable();
    return 0;
}
// --------------------------------------------------------------------
u16 IWRAM_CODE Read_S71NOR_ID()
{
    u16 ID1;
    *((vu16 *)(FlashBase_S71)) = 0xF0;
    FlashUnlock((uintptr_t)FlashBase_S71);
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
    FlashUnlock((uintptr_t)FlashBase_S98);
    *((vu16 *)(FlashBase_S98+0x555*2)) = 0x90;
    ID1 = *((vu16 *)(FlashBase_S98+0xE*2));
    *((vu16 *)(FlashBase_S98)) = 0xF0; /* exit autoselect (S71 parity) */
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
    if(mode==2) {
        SetbufferControl(0);
        return;
    }
    SetbufferControl(3);
    if(mode==1) {
        SetbufferControl(0);
        return;
    }
    /* Generous caps (16x the pre-8.5.0 bound): a wedged FPGA/card
       response must eventually reach SetbufferControl(0) instead of
       hanging the launch forever; legit drain completes far sooner. */
    u16 res;
    u32 tries = 0;
    while(tries < 0x1000000) {
        res = SD_Response();
        if(res != 0x0000) {
            break;
        }
        tries++;
    }
    tries = 0;
    while(tries < 0x1000000) {
        res = SD_Response();
        if(res != 0x0001) {
            break;
        }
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
extern void Omega_DecompressPluginEwram(const void *source, void *destination);

void IWRAM_CODE SetRompageWithHardReset(u16 page,u32 bootmode)
{
    Set_RTC_status(gl_ingame_RTC_open_status);
    SetRompage(page);
//Clear(78+54,160-15,110,15,gl_color_selectBG_sd,1);

	REG_IE=0;
	REG_IF=0;
	REG_IME=0;
	REG_SOUNDBIAS=0x0200;

	if(bootmode==1) {
		if(key_L)
			SoftReset_now(0,0xff);
		else
			HardReset();

	} else if (bootmode==2 || bootmode==4 || bootmode==5) {
		int i;
		//Clear exram up to pogoshell arg
		u32 *p = (u32*)(0x02000000);
		for(i=0;i<0xfefe;i++)
			p[i]=0;
		// Copy plugin to EWRAM using pogoshell arg's size
		if (bootmode==2)
			dmaCopy((u8*)(0x08000000),(u8*)(0x02000000), *(u32 *)(0x0203fbfc) & 0x7ffffff);
		else if (bootmode==4)
			Omega_DecompressPluginEwram((u8*)(0x08000000),(u8*)(0x02000000));
		else if (bootmode==5)
			aP_depack((u8*)(0x08000000), (u8*)(0x02000000));
		RegisterRamReset(0xfc);
		((void(*)(void))0x02000000)();
	}
	else if (bootmode == 3) {
		int i;
		//Clear exram up to pogoshell arg
		u32 *p = (u32*)(0x02000000);
		for(i=0;i<0xfefe;i++)
			p[i]=0;
		//SoftReset_now(0,0x100);
		SoftReset_now(0,0xfe);
	}

	else {
		if(key_L)
			HardReset();
		else
			SoftReset_now(0,0xff);
	}
}
// --------------------------------------------------------------------
void IWRAM_CODE ReadSram(u32 address, u8* data, u32 size )
{
    register int i ;
    for(i=0; i<size; i++) {
        data[i]=*(u8*)(address+i);
    }
}
// --------------------------------------------------------------------
void IWRAM_CODE WriteSram(u32 address, u8* data, u32 size )
{
    register int i ;
    for(i=0; i<size; i++) {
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
/* NorPollStable is defined once in NORflash_OP.c (single IWRAM-resident
   copy shared by both TUs; inlining it per call site wastes IWRAM). */
int NorPollStable(volatile u16 *addr);
int IWRAM_CODE Save_info(u32 info_offset, u16 * info_buffer,u32 buffersize)
{
    u32 offset;
	vu16* buf = (vu16*)info_buffer ;
	register u32 loopwrite ;
	u16 S71id =  Read_S71NOR_ID();

	*((vu16 *)(FlashBase_S71)) = 0xF0 ;

	offset= info_offset;//0x7A0000/0x7B0000 ;

	FlashUnlock((uintptr_t)FlashBase_S71);
	*((vu16 *)(FlashBase_S71+0x555*2)) = 0x80 ;
	FlashUnlock((uintptr_t)FlashBase_S71);
	*((vu16 *)(FlashBase_S71+offset)) = 0x30 ;//erase
	if(!NorPollStable((volatile u16 *)(FlashBase_S71+offset))) { *((vu16 *)(FlashBase_S71)) = 0xF0; return 0; }
	//erase finish
	if(S71id == 0x2202) //PL064
	{
		for(loopwrite=0;loopwrite<buffersize/2;loopwrite++)
		{
			FlashUnlock((uintptr_t)FlashBase_S71);
			*((vu16 *)(FlashBase_S71+0x555*2)) = 0xA0 ;
			*((vu16 *)(FlashBase_S71+offset+loopwrite*2)) = buf[loopwrite];
			if(!NorPollStable((volatile u16 *)(FlashBase_S71+offset+loopwrite*2))) { *((vu16 *)(FlashBase_S71)) = 0xF0; return 0; }
		}
	}
	else {
		u32 i;
		for(loopwrite=0;loopwrite<(buffersize/32);loopwrite++)
		{
			FlashUnlock((uintptr_t)FlashBase_S71);
			*((vu16 *)(FlashBase_S71+offset+loopwrite*32)) = 0x25;
			*((vu16 *)(FlashBase_S71+offset+loopwrite*32)) = 15;
			for(i=0;i<=15;i++)
			{
				*((vu16 *)(FlashBase_S71+offset+loopwrite*32 +2*i )) = buf[loopwrite*16+i];
			}
			*((vu16 *)(FlashBase_S71+offset+loopwrite*32)) = 0x29;

			if(!NorPollStable((volatile u16 *)(FlashBase_S71+offset+loopwrite*32))) { *((vu16 *)(FlashBase_S71)) = 0xF0; return 0; }
		}
	}

	*((vu16 *)(FlashBase_S71)) = 0xF0;
	return 1;
}
// --------------------------------------------------------------------
int IWRAM_CODE Save_NOR_info(u16 * NOR_info_buffer,u32 buffersize)
{
    return Save_info(NOR_info_offset, NOR_info_buffer,buffersize);
}
// --------------------------------------------------------------------
int IWRAM_CODE Save_SET_info(u16 * SET_info_buffer,u32 buffersize)
{
    return Save_info(SET_info_offset, SET_info_buffer,buffersize);
}
// --------------------------------------------------------------------
void IWRAM_CODE Read_NOR_info()
{
    register u32 loopwrite ;
    for(loopwrite=0;loopwrite<MAX_NOR*sizeof(FM_NOR_FS)/2; loopwrite++) {
        ((u16*)pNorFS)[loopwrite] = *((vu16 *)(FlashBase_S71+NOR_info_offset+loopwrite*2));
    }
}
// --------------------------------------------------------------------
u16 IWRAM_CODE Read_SET_info(u32 offset)
{
    return *((vu16 *)(FlashBase_S71+SET_info_offset+offset*2));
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
void IWRAM_CODE Set_AUTO_save(u16  mode)
{
    EzFpgaWrite((volatile u16 *)0x96C0000, mode);
}

void IWRAM_CODE Set_LED_control(u16 status)
{
    (void)status;
}

void IWRAM_CODE Set_64MROM_flag(u16 flag)
{
    (void)flag;
}

void IWRAM_CODE Check_FW_update(u16 Current_FW_ver,u16 Built_in_ver)
{
	ASC_DATA = ASC_DATA_OLD;

    u32 offset_Y = 5;
    u32 line_x = 17;
    char msg[100];

    Clear(0, 0, 240, 160, RGB(0,18,24), 1);

    sprintf(msg,"The current firmware version is V%02d.",Current_FW_ver);
    DrawHZText12(msg,0,2,offset_Y+1*line_x, 0x7FFF,1);
    sprintf(msg,"DS Style expects firmware V%02d.",Built_in_ver);
    DrawHZText12(msg,0,2,offset_Y+2*line_x, 0x7FFF,1);
    sprintf(msg,"Please update with the official");
    DrawHZText12(msg,0,2,offset_Y+4*line_x, 0x7FFF,1);
    sprintf(msg,"EZ-Flash Omega kernel first.");
    DrawHZText12(msg,0,2,offset_Y+5*line_x, 0x7FFF,1);
    sprintf(msg,"Press (B) to continue.");
    DrawHZText12(msg,0,2,offset_Y+7*line_x, 0x7FFF,1);

    REG_DISPCNT &= (u16)~0x0080;
    while(1) {
        VBlankIntrWait();
        scanKeys();
        u16 keys = keysDown();
        if (keys & KEY_B) {
            break;
        }
    }
    REG_DISPCNT |= 0x0080;
}
// --------------------------------------------------------------------

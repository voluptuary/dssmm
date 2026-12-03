/*
 * Origin: EZ-FLASH AIR Kernel by EZ-FLASH team; Apache-2.0.
 * DSSMM modification: declare existing NOR FAT-table helpers used by the menu.
 * Date: 2026-12-03.
 */
#include <gba_base.h>

#include "ff.h"

void IWRAM_CODE SD_Disable(void);
void  SetSDControl(u16  control);
u16 IWRAM_CODE SD_Response(void);
u32 Read_SD_sectors(u32 address,u16 count,u8* SDbuffer);
u32 Write_SD_sectors(u32 address,u16 count,const u8* SDbuffer);

u16 Read_S98NOR_ID();
void IWRAM_CODE SetRompage_MODE(u16 page,u16 MODE);
void  IWRAM_CODE SetbufferControl(u16  control);
void SetPSRampage(u16 page);
void SetRampage(u16 page);
void IWRAM_CODE Progress(u16 x, u16 y, u16 w, u16 h, u16 c, u8 isDrawDirect);
void IWRAM_CODE Send_FATbuffer(u32*buffer,u32 mode);
void IWRAM_CODE SetRompageWithHardReset(u16 page,u32 bootmode);
void ReadSram(u32 address, u8* data , u32 size );
void WriteSram(u32 address, u8* data , u32 size );
void IWRAM_CODE Save_sav_info(u16 * SAV_info_buffer,u32 buffersize);
void IWRAM_CODE Save_NORgame_info(u16 * NOR_info_buffer,u32 buffersize);
void IWRAM_CODE Save_SET_info(u16 * SET_info_buffer,u32 buffersize);
void IWRAM_CODE Read_NOR_FAT_info(void);
void IWRAM_CODE Save_NOR_FAT_info(void);
void IWRAM_CODE Read_NORgame_info();
u16 IWRAM_CODE Read_SET_info(u32 offset);
u32 Loadfile2PSRAM(TCHAR *filename);
u16 IWRAM_CODE Read_FPGA_ver(void);
u32 crc32(unsigned char *buf, u32 size);
void IWRAM_CODE Set_RTC_status(u16  status);
void IWRAM_CODE Set_LED_control(u16  status);

void IWRAM_CODE Check_FW_update(void);
u16 IWRAM_CODE Read_sav_info(u32 offset);
void IWRAM_CODE Bank_Switching(u8 bank);
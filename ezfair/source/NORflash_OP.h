/*
 * Origin: EZ-FLASH AIR Kernel by EZ-FLASH team; Apache-2.0.
 * DSSMM modification: declare existing NOR helpers and report format cancellation.
 * Date: 2026-12-04.
 */
#include <gba_base.h>

#include "ff.h"
//---------------------------------------------------------------
//void Chip_Reset();
void Block_Erase(u32 blockAdd);
void Chip_Erase();
u8 IWRAM_CODE FormatNor(void);
void IWRAM_CODE WriteFlash_with64word(u32 address, u8 *buffer, u32 size);
u32 Find_NOR_space(u32 needsize);
void Check_NOR_flash(void);
//void WriteFlash(u32 address,u8 *buffer,u32 size);
//void IWRAM_CODE WriteFlash_with32word(u32 address,u8 *buffer,u32 size);
u32 Loadfile2NOR(TCHAR *filename, u32 NORaddress,u16 have_patch,u8 SAVEMODE);
u32 GetFileListFromNor(void);
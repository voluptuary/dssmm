#include <gba_base.h>

#include "ff.h"

/* Preserve legacy 0=success, 1=device, 2=full; distinguish SD input failure. */
#define NOR_WRITE_FILE_ERROR 3
//---------------------------------------------------------------
void IWRAM_CODE Chip_Reset();
int IWRAM_CODE Block_Erase(u32 blockAdd);
void Chip_Erase();
void FormatNor();
int IWRAM_CODE WriteFlash(u32 address,u8 *buffer,u32 size);
int IWRAM_CODE WriteFlash_with32word(u32 address,u8 *buffer,u32 size);
u32 Loadfile2NOR(TCHAR *filename, u32 NORaddress,u32 have_patch);
u32 GetFileListFromNor(void);

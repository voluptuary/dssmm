/* Modified in this repository: SCRATCH_BUFF size (see below). */
#ifndef CART_HEADER
#define CART_HEADER

#ifdef __cplusplus
extern "C" {
#endif

#include "NGPHeader.h"

extern u32 gRomSize;
extern u32 maxRomSize;
extern u8 gConfig;
extern u8 gMachineSet;
extern u8 gMachine;
extern u8 gSOC;
extern u8 gLang;
extern u8 gPaletteBank;
extern u8 isRealBios;

extern u8 ngpRAM[0x4000];
extern u8 biosSpace[0x10000];
extern u8 *flashOverlayPtr;	/* Writable copy of both chips' top 32K save blocks (malloc'd at reset; MB builds point it at SCRATCH_BUFF). */
/* Modified in this repository: SCRATCH_BUFF is 0x8000 of SRAM copy
   (BUFFER1) plus the 0x10000 BUFFER2 alias over biosSpace, matching the
   Cart.s allocation; the old 0x20000 declaration overstated it. The
   smaller allocation frees 32 KiB EWRAM so the MB layout fits. */
extern u8 SCRATCH_BUFF[0x18000];
extern const u8 *romSpacePtr;
extern const NgpHeader *ngpHeader;
extern const void *g_BIOSBASE_COLOR;
extern const void *g_BIOSBASE_BNW;

void machineInit(void);
void loadCart(void);
void tlcs9000MemInit(const u8 *romBase);

#ifdef __cplusplus
} // extern "C"
#endif

#endif // !CART_HEADER

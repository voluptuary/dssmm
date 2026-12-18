/* Original project: NGPGBA/NGPFlash by FluBBa; all-rights-reserved source (only GBA_Shared is MIT; ECL is separate); see LICENSE-FLUBBA-NOTICE.txt. DSSMM modification: retain the upstream component source and notices; no local functional change in this file. Date: 2026-12-18. */
;@ Modified in this repository; see Git history for details.
;@
;@  NGPFlash.s
;@  NGPFlash
;@
;@  Created by Fredrik Ahlström on 2019.
;@  Copyright © 2019-2023 Fredrik Ahlström. All rights reserved.
;@
;@ Flash memory emulation, used in NeoGeo Pocket carts.
#ifdef __arm__

#include "NGPFlash.i"
#include "../TLCS900H/TLCS900H_mac.h"

	.global ngpFlashReset
	.global FlashWriteLO
	.global FlashWriteHI
	.global FlashWriteWordLO
	.global FlashWriteWordHI
	.global FlashReadByteLo
	.global FlashReadByteHi
	.global FlashReadWordLo
	.global FlashReadWordHi
	.global getFlashLOBlocksAddress
	.global getFlashHIBlocksAddress
	.global isBlockDirty
	.global markBlockDirty
	.global getBlockOffset
	.global getBlockSize
	.global getBlockFromAddress
	.global flashSize
	.global flashOverlayPtr
	.global ReadFlashInfo

	.syntax unified
	.arm

#ifdef GBA
	.section .ewram, "ax", %progbits	;@ For the GBA
#else
	.section .text						;@ For anything else
#endif
	.align 2
;@----------------------------------------------------------------------------
ngpFlashInit:				;@ Only need to be called once
;@----------------------------------------------------------------------------

	bx lr
;@----------------------------------------------------------------------------
ngpFlashReset:				;@ r0=flash size in bytes, r1 = flash mem ptr, r12=fptr
;@----------------------------------------------------------------------------
	stmfd sp!,{r4,lr}
	str r0,flashSize
	str r1,flashMemory
	mov r1,#0x2F				;@ flashId 16Mbit
	mov r2,#0x1F				;@ sizeMask 16Mbit
	cmp r0,#0x100000
	moveq r1,#0x2C				;@ flashId 8Mbit
	moveq r2,#0x0F				;@ sizeMask 8Mbit
	cmp r0,#0x80000
	moveq r1,#0xAB				;@ flashId 4Mbit
	moveq r2,#0x07				;@ sizeMask 4Mbit
	strb r1,flashSizeId
	strb r2,flashSizeMask
	add r4,r2,#3				;@ Last block is split into 4 parts.
	strb r4,lastBlock

	ldr r0,=flashBlocks
	mov r1,#0					;@ Read only
	mov r2,#MAX_BLOCKS
	bl memset

	ldr r0,=flashBlocks2
	mov r1,#0					;@ Read only
	mov r2,#MAX_BLOCKS
	bl memset

	ldr r0,=flashBlocks+6		;@ Block 6 is the first writable block in any released game.
	mov r1,#2					;@ Write enabled
	sub r2,r4,#5
	bl memset

	ldr r0,flashSize
	cmp r0,#0x400000			;@ Only enable on 4MB games.
	ldreq r0,=flashBlocks2
	moveq r1,#2					;@ Write enabled
	strbeq r1,[r0,#34]			;@ Only last block is write enabled on second chip.

#ifndef FLASH_OVERLAY_OFF
	;@ Modified in this repository: copy each chip's top 32K save region
	;@ into the EWRAM flashOverlay ([LO end][HI top16K]) and reset the command
	;@ state. Flash writes there must persist for read-back verify; ROM
	;@ space may be read-only.  MB builds alias a 32K buffer, so they only
	;@ ever get the LO half (flashOverlaySize stays 0x8000 there).
	mov r2,#0x8000
	str r2,flashOverlaySize
	ldr r3,flashSize
#ifndef FLASH_OVERLAY_SCRATCH
	;@ (Re)allocate the overlay halves on the heap so the static EWRAM
	;@ layout is unchanged from single-overlay builds; MB builds keep
	;@ the SCRATCH_BUFF alias from the initialiser instead.
	ldr r0,flashOverlayPtr
	cmp r0,#0
	beq flashOverlayNoFree
	ldr r1,=SCRATCH_BUFF
	cmp r0,r1
	blne free		;@ never free the static SCRATCH fallback (HIGH-4)
flashOverlayNoFree:
	ldr r3,flashSize
	cmp r3,#0x200000
	movhi r0,#0xC000
	movls r0,#0x8000
	bl malloc
	cmp r0,#0
	bne flashOverlayAllocOk
	ldr r0,=SCRATCH_BUFF		;@ fallback: LO half only
	mov r2,#0x8000
	b flashOverlayAllocStore
flashOverlayAllocOk:
	ldr r3,flashSize
	cmp r3,#0x200000
	movhi r2,#0xC000
	movls r2,#0x8000
flashOverlayAllocStore:
	str r2,flashOverlaySize
	str r0,flashOverlayPtr
	ldr r3,flashSize
#endif
	cmp r3,#0x200000
	movhi r4,#0x200000			;@ r4 = LO chip size (<= 2MB)
	movls r4,r3
	cmp r4,#0x8000
	subge r0,r4,#0x8000			;@ LO overlay base (chip-relative)
	movlt r0,#0
	str r0,flashOverlayBase
	mov r2,r4
	sub r2,r2,r0				;@ copy length (<= 0x8000)
	ldr r1,flashMemory
	add r1,r1,r0				;@ src = rom + LO base
	ldr r0,flashOverlayPtr		;@ dst
	bl memcpy
	mov r2,#0
	strb r2,flashCurrentChip
#ifndef FLASH_OVERLAY_SCRATCH
	ldr r2,flashOverlaySize
	cmp r2,#0xC000
	blt flashOverlayInitDone	;@ no HI half allocated (single-chip/fallback)
	ldr r3,flashSize			;@ (memcpy clobbered r3)
	sub r4,r3,#0x200000			;@ r4 = HI chip size
	cmp r4,#0x4000
	subge r0,r4,#0x4000			;@ HI overlay base (chip-relative; top 16K only)
	movlt r0,#0
	str r0,flashOverlayBaseHI
	mov r2,r4
	sub r2,r2,r0				;@ copy length (<= 0x8000)
	ldr r1,flashMemory
	add r1,r1,#0x200000
	add r1,r1,r0				;@ src = rom + 2MB + HI base
	ldr r0,flashOverlayPtr
	add r0,r0,#0x8000			;@ dst = HI half
	bl memcpy
#endif
flashOverlayInitDone:
	ldr r1,=infoMode
	mov r2,#CMD_READ
	strb r2,[r1]
	ldr r1,=currentWriteCycle
	mov r2,#0
	strb r2,[r1]
	ldr r1,=currentCommand
	mov r2,#CMD_READ
	strb r2,[r1]
	ldr r1,=flashWordContinue
	mov r2,#0
	strb r2,[r1]
#endif

	ldmfd sp!,{r4,lr}
	bx lr

;@----------------------------------------------------------------------------
ngpFlashSaveState:			;@ In r0=destination, r1=fptr. Out r0=state size.
	.type   ngpFlashSaveState STT_FUNC
;@----------------------------------------------------------------------------
	stmfd sp!,{r4,r5,lr}
	mov r4,r0					;@ Store destination
	mov r5,r1					;@ Store fptr (r1)

	ldmfd sp!,{r4,r5,lr}
	ldr r0,=NGPFlashSize
	bx lr
;@----------------------------------------------------------------------------
ngpFlashLoadState:			;@ In r0=fptr, r1=source. Out r0=state size.
	.type   ngpFlashLoadState STT_FUNC
;@----------------------------------------------------------------------------
	stmfd sp!,{r4,r5,lr}
	mov r5,r0					;@ Store fptr (r0)
	mov r4,r1					;@ Store source

	mov fptr,r5
	ldmfd sp!,{r4,r5,lr}
;@----------------------------------------------------------------------------
ngpFlashGetStateSize:		;@ Out r0=state size.
	.type   ngpFlashGetStateSize STT_FUNC
;@----------------------------------------------------------------------------
	ldr r0,=NGPFlashSize
	bx lr

;@----------------------------------------------------------------------------
getFlashHIBlocksAddress:
	.type   getFlashHIBlocksAddress STT_FUNC
;@----------------------------------------------------------------------------
	ldr r0,=flashBlocks2
	bx lr
;@----------------------------------------------------------------------------
getFlashLOBlocksAddress:
	.type   getFlashLOBlocksAddress STT_FUNC
;@----------------------------------------------------------------------------
	ldr r0,=flashBlocks
	bx lr
;@----------------------------------------------------------------------------
isBlockDirty:				;@ In r0=chip, r1=block. Out r0=true/false
	.type   isBlockDirty STT_FUNC
;@----------------------------------------------------------------------------
	cmp r0,#0
	ldreq r2,=flashBlocks
	ldrne r2,=flashBlocks2
	ldrb r0,[r2,r1]
	and r0,r0,#0x80				;@ Check modified.
	bx lr
;@----------------------------------------------------------------------------
markBlockDirty:				;@ In r0=chip, r1=block.
	.type   markBlockDirty STT_FUNC
;@----------------------------------------------------------------------------
	cmp r0,#0
	ldreq r2,=flashBlocks
	ldrne r2,=flashBlocks2
	ldrb r0,[r2,r1]
	ands r0,r0,#0x02			;@ Protect bit
	orrne r0,r0,#0x80			;@ Mark modified.
	strbne r0,[r2,r1]
	bx lr
;@----------------------------------------------------------------------------
getBlockOffset:				;@ In r0=blockNr. Out r0=offset
	.type   getBlockOffset STT_FUNC
;@----------------------------------------------------------------------------
	ldrb r2,flashSizeMask
	add r3,r2,#3				;@ Clamp to the chip's last block.
	cmp r0,r3
	movhi r0,r3
	subs r1,r0,r2				;@ Over the last 64kB block?
	mov r0,r0,lsl#16
	ble adrDone
	mov r0,r2,lsl#16
	add r0,r0,#0x8000
	cmp r1,#2
	addeq r0,r0,#0x2000
	cmp r1,#3
	addeq r0,r0,#0x4000
adrDone:
	bx lr
;@----------------------------------------------------------------------------
markBlockModifiedFromAddress:	;@ In r0=address, out r0=address
;@----------------------------------------------------------------------------
	stmfd sp!,{r0-r2,lr}
	bl getBlockFromAddress
	ldrb r2,flashCurrentChip
	cmp r2,#1
	ldreq r2,=flashBlocks2
	ldrne r2,=flashBlocks
	ldrb r1,[r2,r0]
	orr r1,r1,#0x80				;@ Modified.
	strb r1,[r2,r0]
	ldmfd sp!,{r0-r2,pc}
;@----------------------------------------------------------------------------
getBlockSize:				;@ In r0=blockNr, out r0=size
	.type   getBlockSize STT_FUNC
;@----------------------------------------------------------------------------
	ldrb r2,flashSizeMask
	add r3,r2,#3				;@ Clamp to the chip's last block.
	cmp r0,r3
	movhi r0,r3
	subs r1,r0,r2				;@ Over the last 64kB block?
	mov r0,#0x10000				;@ Block size
	bmi sizeDone
	moveq r0,#0x8000
	cmp r1,#1
	movpl r0,#0x2000
	cmp r1,#3
	moveq r0,#0x4000
sizeDone:
	bx lr
;@----------------------------------------------------------------------------
getBlockFromAddress:		;@ In r0=address, out r0=blockNr
	.type   getBlockFromAddress STT_FUNC
;@----------------------------------------------------------------------------
	ldrb r2,flashSizeMask
	and r1,r2,r0,lsr#16
	cmp r1,r2					;@ Is it the last 64kB block?
	bne blockDone
	tst r0,0x8000
	beq blockDone
	addne r1,r1,#1
	tst r0,0x4000
	addne r1,r1,#2
	bne blockDone
	tst r0,0x2000
	addne r1,r1,#1
blockDone:
	mov r0,r1
	bx lr
;@----------------------------------------------------------------------------
getBlockInfoFromAddress:	;@ In r0=address, out r0=start adr, r1=size
;@----------------------------------------------------------------------------
	mov r1,#0x10000				;@ Block size
	ldrb r3,flashSizeMask
	and r2,r0,r3,lsl#16
	cmp r2,r3,lsl#16			;@ Is it the last 64kB block?
	bne blockInfDone
	mov r1,#0x8000				;@ Block size
	tst r0,0x8000
	beq blockInfDone
	addne r2,r2,#0x8000
	tst r0,0x4000
	addne r2,r2,#0x4000
	movne r1,#0x4000			;@ Block size
	bne blockInfDone
	mov r1,#0x2000				;@ Block size
	tst r0,0x2000
	addne r2,r2,#0x2000
blockInfDone:
	mov r0,r2
	bx lr
;@----------------------------------------------------------------------------
ReadFlashInfo:				;@ In r0=address.
;@----------------------------------------------------------------------------
	ands r1,r0,#0x03
	moveq r0,#0x98				;@ 0x00 Manufacturer, 98 = Toshiba, EC = Samsung, B0 = Sharp.
	bxeq lr
	cmp r1,#2
	ldrbmi r0,flashSizeId		;@ 0x01 Size, AB = 4Mbit, 2C = 8Mbit, 2F = 16Mbit
	moveq r0,#0					;@ 0x02 Block not protected (0x00 on hardware;
								;@ was the write-enable bit via checkProtectFromAdr)
	movhi r0,#0x80				;@ 0x03 Factory protection 0x80
	bx lr
;@----------------------------------------------------------------------------
checkProtectFromAdr:		;@ In r0=address, out r0=block protect; 0=read only 2=writeable
;@----------------------------------------------------------------------------
	stmfd sp!,{lr}
	bl getBlockFromAddress
	ldrb r1,flashCurrentChip
	cmp r1,#1
	ldreq r1,=flashBlocks2
	ldrne r1,=flashBlocks
	ldrb r0,[r1,r0]
	and r0,r0,#2				;@ Protected?
	ldmfd sp!,{pc}
;@----------------------------------------------------------------------------
FlashWriteLO:				;@ In r0=value, r1=address.
;@----------------------------------------------------------------------------
#ifndef FLASH_OVERLAY_OFF
	ldr r3,=flashCurrentChip
	mov r2,#0
	strb r2,[r3]
#endif
	b flashWriteCycle
;@----------------------------------------------------------------------------
FlashWriteHI:				;@ In r0=value, r1=address.  Modified in this
;@--------------------------  ;@ repository: shared state machine, chip=1.
#ifndef FLASH_OVERLAY_OFF
	ldr r3,=flashCurrentChip
	mov r2,#1
	strb r2,[r3]
#else
	bx lr
#endif
flashWriteCycle:
	bic r1,t9Mem,#0xFF000000
	stmfd sp!,{r4-r5,lr}
	and r0,r0,#0xFF
	bic r4,r1,#0xFF0000
	ldrb r2,currentWriteCycle
	and r2,r2,#0x07
	ldr pc,[pc,r2,lsl#2]
	.long 0
	.long FlashProg1
	.long FlashProg2
	.long FlashCommand
	.long FlashProg1
	.long FlashProg2
	.long FlashCommand2
	.long FlashWrite
	.long FlashCycEnd

FlashProg1:					;@ F_READ
	cmp r0,#CMD_READ
	beq FlashSetRead
	ldr r3,=0x5555
	cmp r4,r3
	cmpeq r0,#0xAA
	addeq r2,r2,#1
	b FlashCycEnd

FlashProg2:					;@ F_PROG
	ldr r3,=0x2AAA
	cmp r4,r3
	cmpeq r0,#0x55
	addeq r2,r2,#1
	movne r2,#0
	b FlashCycEnd

FlashCommand:				;@ F_COMMAND
	ldr r3,=0x5555
	cmp r4,r3
	bne FlashSetRead			;@ Or just end?
	strb r0,currentCommand

	cmp r0,#CMD_READ
	beq FlashSetRead

	cmp r0,#CMD_WRITE
	moveq r2,#6
	beq FlashCycEnd

	cmp r0,#CMD_ID_READ
	ldreq r1,=infoMode
	strbeq r0,[r1]
	moveq r2,#0
	beq FlashCycEnd

	cmp r0,#CMD_ERASE
	cmpne r0,#CMD_PROTECT
	addeq r2,r2,#1
	b FlashCycEnd

FlashCommand2:				;@ F_COMMAND2
	ldrb r2,currentCommand
	cmp r2,#CMD_ERASE
	beq FlashErase
	cmp r2,#CMD_PROTECT
	beq FlashProtect
	b FlashSetRead

FlashErase:
	cmp r0,#CMD_ERASE_BLOCK
	bne FlashEraseChip
FlashEraseBlock:
	mov r4,r1
	mov r0,r4
	bl checkProtectFromAdr
	tst r0,#2
	beq FlashSetRead
	mov r0,r4
	bl markBlockModifiedFromAddress
	bl getBlockInfoFromAddress
#ifndef FLASH_OVERLAY_OFF
	;@ Modified in this repository: erase in the EWRAM overlay half for
	;@ the current chip when in its top 32K; HI erase with no HI overlay
	;@ (MB build) is skipped.
	ldrb r2,flashCurrentChip
	cmp r2,#1
	bne flashEraseLO
	ldr r3,flashOverlaySize
	cmp r3,#0x8000
	ble FlashSetRead
	ldr r3,flashOverlayBaseHI
	cmp r0,r3
	blt flashEraseHIRom
	sub r0,r0,r3
	ldr r2,flashOverlayPtr
	add r0,r0,r2
	add r0,r0,#0x8000
	b flashEraseDo
flashEraseHIRom:
	ldr r2,flashMemory
	add r0,r0,r2
	add r0,r0,#0x200000
	b flashEraseDo
flashEraseLO:
	ldr r3,flashOverlayBase
	cmp r0,r3
	ldr r2,flashMemory
	addlt r0,r0,r2
	bge flashEraseLOverlay
	b flashEraseDo
flashEraseLOverlay:
	sub r0,r0,r3
	ldr r2,flashOverlayPtr
	add r0,r0,r2
flashEraseDo:
#else
	ldr r2,flashMemory
	add r0,r0,r2
#endif
	mov r2,r1					;@ Length
	mov r1,#-1
	bl memset
	b FlashSetRead

FlashEraseChip:
	ldr r3,=0x5555
	cmp r4,r3
	bne FlashSetRead			;@ Or just end?
#ifndef FLASH_OVERLAY_OFF
	;@ Chip-aware erase (MEDIUM-7): only the selected chip's overlay half
	;@ and modified-bits table are cleared, not both chips'.
	ldrb r3,flashCurrentChip
	cmp r3,#1
	bne flashEraseChipLO
	ldr r0,flashOverlayPtr
	ldr r2,flashOverlaySize
	cmp r2,#0x8000
	ble flashEraseChipTblHI	;@ no HI overlay half allocated
	mov r1,#0xFF
	sub r2,r2,#0x8000
	add r0,r0,#0x8000
	bl memset
flashEraseChipTblHI:
	ldr r3,=flashBlocks2
	b flashEraseChipTbl
flashEraseChipLO:
	ldr r0,flashOverlayPtr
	mov r1,#0xFF
	mov r2,#0x8000
	bl memset
	ldr r3,=flashBlocks
flashEraseChipTbl:
	ldr r2,=MAX_BLOCKS
1:	ldrb r1,[r3],#1
	bic r1,r1,#0x80
	strb r1,[r3,#-1]
	subs r2,r2,#1
	bne 1b
#endif
	b FlashSetRead

;@----------------------------------------------------------------------------
FlashProtect:
;@----------------------------------------------------------------------------
	mov r0,r1
	bl getBlockFromAddress
	ldrb r3,flashCurrentChip
	cmp r3,#1
	ldreq r3,=flashBlocks2
	ldrne r3,=flashBlocks
	ldrb r1,[r3,r0]
	bic r1,r1,#0x02				;@ Protect bit
	strb r1,[r3,r0]
	b FlashCycEnd

;@----------------------------------------------------------------------------
FlashWrite:					;@ F_ID_READ
;@----------------------------------------------------------------------------
	and r4,r0,#0xFF
	sub r4,r4,#0x100			;@ Set all other bits
	mov r5,r1					;@ Save address in r5
	mov r0,r5
	bl checkProtectFromAdr
	tst r0,#2
	beq flashWriteProtectExit
	mov r0,r5
	bl markBlockModifiedFromAddress
	bic r1,r5,#0xFE00000
	ldrb r3,flashSizeMask
	add r3,r3,#1
	mov r3,r3,lsl#16
	sub r3,r3,#1
	and r1,r1,r3
	tst r1,#1
	movne r4,r4,ror#24
	bic r1,r1,#1
#ifndef FLASH_OVERLAY_OFF
	;@ Modified in this repository: program into the EWRAM overlay half
	;@ for the current chip (top 32K), else into the ROM image; HI writes
	;@ with no HI overlay (MB build / single-chip cart) are dropped.
	ldrb r2,flashCurrentChip
	cmp r2,#1
	bne flashProgLO
	ldr r3,flashOverlaySize
	cmp r3,#0x8000
	ble flashProgDrop
	ldr r3,flashSize
	sub r3,r3,#0x200000
	cmp r1,r3
	bhs flashProgDrop		;@ past the HI chip's real end (MEDIUM-9)
	ldr r3,flashOverlayBaseHI
	cmp r1,r3
	blt flashProgHIRom
	sub r1,r1,r3
	ldr r2,flashOverlayPtr
	add r1,r1,r2
	add r1,r1,#0x8000
	b flashProgDone
flashProgHIRom:
	ldr r2,flashMemory
	add r1,r1,r2
	add r1,r1,#0x200000
	b flashProgDone
flashProgDrop:
	ldr r1,=flashDropHalfword
	b flashProgDone
flashProgLO:
	ldr r3,flashSize
	cmp r3,#0x200000
	movhi r3,#0x200000
	cmp r1,r3
	bhs flashProgDropLO		;@ past the LO chip's real end (MEDIUM-9)
	ldr r3,flashOverlayBase
	cmp r1,r3
	ldr r2,flashMemory
	addlt r1,r1,r2
	bge flashProgLOverlay
	b flashProgDone
flashProgLOverlay:
	sub r1,r1,r3
	ldr r2,flashOverlayPtr
	add r1,r1,r2
	b flashProgDone
flashProgDropLO:
	ldr r1,=flashDropHalfword
flashProgDone:
#else
	ldr r2,flashMemory
	add r1,r1,r2
#endif
	ldrh r3,[r1]
	and r3,r3,r4
	strh r3,[r1]
	ldr r3,=flashWordContinue	;@ Modified in this repository: keep the
	ldrb r2,[r3]				;@ program state for the second byte of a
	cmp r2,#0					;@ word store (FlashWriteWordLO below).
	beq FlashSetRead
	mov r2,#0
	strb r2,[r3]
	mov r2,#6
	b FlashCycEnd

flashWriteProtectExit:
	ldr r1,=flashWordContinue
	mov r2,#0
	strb r2,[r1]
	b FlashSetRead

FlashSetRead:
	mov r0,#CMD_READ
	strb r0,currentCommand
	ldr r1,=infoMode
	strb r0,[r1]
	mov r2,#0
FlashCycEnd:
	strb r2,currentWriteCycle
	ldmfd sp!,{r4-r5,lr}
	bx lr
;@----------------------------------------------------------------------------
;@ FlashWriteHI is defined with FlashWriteLO above (shared state machine).

;@ Modified in this repository: word program path. The AMD program state
;@ (6) must persist between the two bytes of a word store, otherwise the
;@ high byte is decoded as a fresh command and lost.
FlashWriteWordLO:				;@ r0=word value, t9Mem=guest address.
;@----------------------------------------------------------------------------
	stmfd sp!,{r4-r5,lr}
	mov r5,t9Mem
	ldrb r2,currentWriteCycle
	and r2,r2,#7
	cmp r2,#6
	bne fwWordFallback
	ldr r1,=flashWordContinue
	mov r2,#1
	strb r2,[r1]
	stmfd sp!,{r0}
	and r0,r0,#0xFF
	mov t9Mem,r5
	bl FlashWriteLO
	ldmfd sp!,{r0}
	mov t9Mem,r5
	add t9Mem,t9Mem,#1
	mov r0,r0,lsr#8
	bl FlashWriteLO
	b fwWordDone
fwWordFallback:
	stmfd sp!,{r0}
	and r0,r0,#0xFF
	mov t9Mem,r5
	bl FlashWriteLO
	ldmfd sp!,{r0}
	mov t9Mem,r5
	add t9Mem,t9Mem,#1
	mov r0,r0,lsr#8
	bl FlashWriteLO
fwWordDone:
	ldmfd sp!,{r4-r5,lr}
	bx lr

FlashWriteWordHI:			;@ r0=word value, t9Mem=guest address.
;@----------------------------------------------------------------------------
#ifndef FLASH_OVERLAY_OFF
	stmfd sp!,{r4-r5,lr}
	mov r5,t9Mem
	ldrb r2,currentWriteCycle
	and r2,r2,#7
	cmp r2,#6
	bne fwWordHIFallback
	ldr r1,=flashWordContinue
	mov r2,#1
	strb r2,[r1]
	stmfd sp!,{r0}
	and r0,r0,#0xFF
	mov t9Mem,r5
	bl FlashWriteHI
	ldmfd sp!,{r0}
	mov t9Mem,r5
	add t9Mem,t9Mem,#1
	mov r0,r0,lsr#8
	bl FlashWriteHI
	b fwWordHIDone
fwWordHIFallback:
	stmfd sp!,{r0}
	and r0,r0,#0xFF
	mov t9Mem,r5
	bl FlashWriteHI
	ldmfd sp!,{r0}
	mov t9Mem,r5
	add t9Mem,t9Mem,#1
	mov r0,r0,lsr#8
	bl FlashWriteHI
fwWordHIDone:
	ldmfd sp!,{r4-r5,lr}
#endif
	bx lr

flashWordContinue:
	.byte 0						;@ Modified in this repository.
	.align 2
flashMemory:
	.long 0
#ifndef FLASH_OVERLAY_OFF
flashOverlayPtr:				;@ Current overlay base (malloc'd at reset).
#ifdef FLASH_OVERLAY_SCRATCH
	.long SCRATCH_BUFF			;@ MB builds alias onto SCRATCH_BUFF.
#else
	.long 0
#endif
flashOverlayBase:				;@ Modified in this repository: LO chip overlay base.
	.long 0
flashOverlayBaseHI:			;@ HI chip overlay base (chip-relative).
	.long 0
flashOverlaySize:			;@ 0x8000, or 0x10000 when a HI half exists.
	.long 0x8000
flashCurrentChip:			;@ 0=LO, 1=HI (set by FlashWriteLO/HI entry).
	.byte 0
	.align 2
#ifdef GBA
infoMode:					;@ CMD_ID_READ, or memory.
	.byte 0
	.align 2
#endif
flashDropHalfword:			;@ HI writes land here when no HI overlay exists (MB).
	.hword 0
#endif
	.align 2
flashSize:
	.long 0
flashSizeMask:
	.byte 0
flashSizeId:
	.byte 0
lastBlock:
	.byte 0
currentWriteCycle:
	.byte 0
currentCommand:
	.byte 0

flashBlocks:					;@ Bit 1=write enabled, bit 7=modified.
	.space MAX_BLOCKS
flashBlocks2:					;@ Bit 1=write enabled, bit 7=modified.
	.space MAX_BLOCKS
;@ Padding
	.align 2

#ifdef NDS
	.section .itcm, "ax", %progbits		;@ For the NDS ARM9
#elif GBA
	;@ Modified in this repository: EWRAM, not IWRAM (the HI read paths
	;@ grew IWRAM past its limit; these are still off the hottest path).
	.section .ewram, "ax", %progbits
#endif
	.align 2
;@----------------------------------------------------------------------------
FlashReadByteLo:			;@ Read ROM byte (0x200000-0x3FFFFF)
;@----------------------------------------------------------------------------
#ifndef FLASH_OVERLAY_OFF
	ldrb r1,infoMode
	cmp r1,#CMD_ID_READ
	beq ReadFlashInfo
	ldr r2,flashOverlayBase	;@ Modified in this repository: reads in
	;@ the top 32K come from the EWRAM overlay.
	add r2,r2,#0x200000
	cmp r0,r2
	blt flashReadRomB
	add r3,r2,#0x8000
	cmp r0,r3
	bge flashReadRomB
	b flashReadOverlayB
flashReadRomB:
	ldr r1,[t9ptr,#romBaseLo]
	ldrb r0,[r1,r0]!
	bx lr
flashReadOverlayB:
	sub r0,r0,r2
	ldr r1,flashOverlayPtr		;@ Modified in this repository: pointer
	ldrb r0,[r1,r0]				;@ variable holds the address itself; do
							;@ not dereference it again (was loading
							;@ overlay[0] as a pointer -> 0x00??1FFF).
	bx lr
#else
	ldrb r1,infoMode
	cmp r1,#CMD_ID_READ
	ldrne r1,[t9ptr,#romBaseLo]
	ldrbne r0,[r1,r0]!
	bxne lr
	b ReadFlashInfo
#endif
;@----------------------------------------------------------------------------
FlashReadByteHi:			;@ Read ROM byte (0x800000-0x9FFFFF)
;@----------------------------------------------------------------------------
#ifndef FLASH_OVERLAY_OFF
	ldrb r1,infoMode
	cmp r1,#CMD_ID_READ
	beq ReadFlashInfo
	ldr r2,flashOverlaySize
	cmp r2,#0x8000
	ble flashHiReadRomB
	ldr r2,flashOverlayBaseHI	;@ Modified in this repository: reads in
	add r2,r2,#0x800000			;@ the HI top 32K come from overlay half 1.
	cmp r0,r2
	blt flashHiReadRomB
	add r3,r2,#0x8000
	cmp r0,r3
	bge flashHiReadRomB
	sub r1,r0,r2
	ldr r0,flashOverlayPtr
	add r0,r0,#0x8000
	ldrb r0,[r0,r1]
	bx lr
flashHiReadRomB:
#endif
	ldr r1,[t9ptr,#romBaseHi]
	ldrb r0,[r1,r0]!
	bx lr
;@----------------------------------------------------------------------------
FlashReadWordLo:			;@ Read ROM word (0x200000-0x3FFFFF)
;@----------------------------------------------------------------------------
	t9eatcycles 1
	ldrb r1,infoMode		;@ Modified in this repository: honor ID-read mode
	cmp r1,#CMD_ID_READ	;@ for word loads (was ROM data even in ID mode).
	bne flashWordNormal
	stmfd sp!,{r4,lr}
	mov r4,r0
	bl ReadFlashInfo
	mov r2,r0
	add r0,r4,#1
	bl ReadFlashInfo
	orr r0,r2,r0,lsl#8
	ldmfd sp!,{r4,pc}
flashWordNormal:
#ifndef FLASH_OVERLAY_OFF
	ldr r2,flashOverlayBase	;@ Modified in this repository: word reads
	;@ in the top 32K come from the overlay.
	add r2,r2,#0x200000
	cmp r0,r2
	blt flashWordRom
	add r3,r2,#0x8000
	cmp r0,r3
	bge flashWordRom
	b flashWordOverlay
flashWordRom:
	ldr r1,[t9ptr,#romBaseLo]
	ldrh r0,[r1,r0]
	bx lr
flashWordOverlay:
	sub r0,r0,r2
	ldr r1,flashOverlayPtr		;@ Modified in this repository: see
	ldrh r0,[r1,r0]				;@ flashReadOverlayB (no extra deref).
	bx lr
#else
	ldr r1,[t9ptr,#romBaseLo]
	ldrh r0,[r1,r0]
	bx lr
#endif
;@----------------------------------------------------------------------------
FlashReadWordHi:			;@ Read ROM word (0x800000-0x9FFFFF)
;@----------------------------------------------------------------------------
	t9eatcycles 1
	ldrb r1,infoMode
	cmp r1,#CMD_ID_READ
	bne flashWordHiNormal
	stmfd sp!,{r4,lr}
	mov r4,r0
	bl ReadFlashInfo
	mov r2,r0
	add r0,r4,#1
	bl ReadFlashInfo
	orr r0,r2,r0,lsl#8
	ldmfd sp!,{r4,pc}
flashWordHiNormal:
#ifndef FLASH_OVERLAY_OFF
	ldr r2,flashOverlaySize
	cmp r2,#0x8000
	ble flashWordHiRom
	ldr r2,flashOverlayBaseHI	;@ Modified in this repository: word
	add r2,r2,#0x800000			;@ reads in the HI top 32K use overlay half 1.
	cmp r0,r2
	blt flashWordHiRom
	add r3,r2,#0x8000
	cmp r0,r3
	bge flashWordHiRom
	sub r1,r0,r2
	ldr r0,flashOverlayPtr
	add r0,r0,#0x8000
	ldrh r0,[r0,r1]
	bx lr
flashWordHiRom:
#endif
	ldr r1,[t9ptr,#romBaseHi]
	ldrh r0,[r1,r0]
	bx lr
;@----------------------------------------------------------------------------
#ifndef GBA
infoMode:
	.byte 0						;@ CMD_ID_READ, or memory.
	.align 2
#endif
;@----------------------------------------------------------------------------
#endif // #ifdef __arm__

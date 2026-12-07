#include "../equates.h"

MAPPER_OVERLAY_TEXT(5)

	global_func mapper30init

@ UNROM 512 (mapper 30), per the NESdev wiki.
@ Latch: D~[NCCP PPPP]  P = 16K PRG bank at $8000 ($C000 fixed to the last bank),
@ CC = 8K CHR-RAM bank, N = nametable bit.  N only matters when the header asks
@ for mapper-controlled one-screen mirroring, or on submapper 3, where it picks
@ horizontal/vertical.  Otherwise the header's H/V/four-screen setting stands.
@ Self-flashable boards (and submappers 1, 3, 4) only latch at $C000-$FFFF;
@ $8000-$BFFF is the flash command port (flash saving isn't emulated).

 m30_mode = mapperdata+0	@copy of mapper30_mode (loadcart.c)

@----------------------------------------------------------------------------
mapper30init:
@----------------------------------------------------------------------------
	.word mapCDEF_,mapCDEF_,mapCDEF_,mapCDEF_
	ldr r0,=mapper30_mode
	ldrb r0,[r0]
	strb_ r0,m30_mode
	tst r0,#0x7f
	bne 1f
	ldrb_ r0,singlescreen
	movs r0,r0
	beq 2f
1:
	ldr r0,=map30w_singlescreen
mapper30_setwrites:
	.if PRG_BANK_SIZE == 8
	str_ r0,writemem_8
	str_ r0,writemem_A
	str_ r0,writemem_C
	str_ r0,writemem_E
	.endif
	.if PRG_BANK_SIZE == 4
	str_ r0,writemem_8
	str_ r0,writemem_9
	str_ r0,writemem_A
	str_ r0,writemem_B
	str_ r0,writemem_C
	str_ r0,writemem_D
	str_ r0,writemem_E
	str_ r0,writemem_F
	.endif
	b 2f
2:
	ldrb_ r0,m30_mode
	tst r0,#0x80
	ldrne r1,=void
	strne_ r1,writemem_8
	strne_ r1,writemem_A
	bx lr
MAPPER_OVERLAY(5)
map30w_singlescreen:
	stmfd sp!,{r0,lr}
	mov r12,r0
	ldrb_ r1,m30_mode
	and r1,r1,#0x7F
	cmp r1,#2
	bne 0f
	mov r0,r12
	tst r0,#0x80
	bl_long mirror2H_
	b 1f
0:
	tst r12,#0x80
	bl mirror1_
1:
	mov r0,r12,lsr#5
	b 1f
map30w:
	stmfd sp!,{r0,lr}
	mov r0,r0,lsr#5
1:
	bl_long chr_ram_bank8_
	ldmfd sp!,{r0,lr}
	b mapCDEF_

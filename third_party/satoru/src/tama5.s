@Bandai TAMA5 (Tamagotchi 3, header type $FD): $A000 = data, $A001 = register select. The ROM
@bank (registers 0-1) and the "ready" register $A are handled here, the RAM and the clock in
@tama5.c. Everything is in ROM: these handlers run a few times a frame at most.
@mapperdata+0-7: registers 0-7, +8: the selected register (tama5.c lists the rest)

	global_func tama5init
	global_func tama5_afterload
	global_func tama5_menu_sync

	.pushsection .text
@----------------------------------------------------------------------------
tama5init:
@----------------------------------------------------------------------------
	.word void,void,void,void		@$0000-$7FFF: no registers

	stmfd sp!,{r3,r12,lr}
	bl tama5_handlers
	ldr r1,=rtc_present		@the clock starts from the GBA cart's clock if it has one
	mov lr,pc
	bx r1
	movs r0,r0
	beq 0f
	bl_long gettime			@-> mapperdata+24: date, time (BCD)
	ldr r1,=mapperdata+24
	add r0,globalptr,r1
0:	ldr r1,=mapperdata
	add r1,globalptr,r1
	ldr r2,=tama5_init		@tama5.c
	mov lr,pc
	bx r2
	ldmfd sp!,{r3,r12,lr}
	mov pc,lr
@----------------------------------------------------------------------------
tama5_afterload:	@after a save state is loaded (state.s): RamSelect put back cart RAM's handlers
@----------------------------------------------------------------------------
	ldr r1,=INSTANT_PAGES
	ldr r1,[r1]			@bank 0
	ldrb r1,[r1,#0x147]
	cmp r1,#0xFD
	movne pc,lr
tama5_handlers:
	ldr r1,=tama5_W
	str_ r1,writemem_tbl+40
	str_ r1,writemem_tbl+44
	ldr r1,=tama5_R
	str_ r1,readmem_tbl_-40
	str_ r1,readmem_tbl_-44
	mov pc,lr
@----------------------------------------------------------------------------
tama5_W:	@$A000-$BFFF write: odd addresses select the register, even ones write its low nibble
@----------------------------------------------------------------------------
	tst addy,#1
	strneb_ r0,mapperdata+8
	movne pc,lr
	and r0,r0,#0x0F
	ldrb_ r1,mapperdata+8
	cmp r1,#1
	bhi 1f
	streqb_ r0,mapperdata+1		@ROM bank, high nibble
	strneb_ r0,mapperdata		@ROM bank, low nibble
	ldrb_ r0,mapperdata
	ldrb_ r1,mapperdata+1
	orr r0,r0,r1,lsl#4
	b_long map4567_
1:	cmp r1,#7
	movhi pc,lr			@registers 8-$F: nothing
	ldr r2,=mapperdata
	add r2,globalptr,r2
	strb r0,[r2,r1]
	movlo pc,lr			@registers 2-6 only hold their nibble
	stmfd sp!,{r3,addy,lr}		@register 7 (address low) runs the command
	mov r0,r2
	ldr_ r1,memmap_tbl+40
	add r1,r1,#0xA000		@cart RAM
	blx_long tama5_run
	bl tama5_sync
	ldmfd sp!,{r3,addy,lr}
	mov pc,lr
@----------------------------------------------------------------------------
tama5_R:	@$A000-$BFFF read
@----------------------------------------------------------------------------
	tst addy,#1
	movne r0,#0xFF
	movne pc,lr
	ldrb_ r1,mapperdata+8
	sub r1,r1,#0x0C
	cmp r1,#1
	movhi r0,#0xF1			@register $A: ready ($F1); others read the same
	movhi pc,lr
	stmfd sp!,{r3,addy,lr}		@registers $C-$D: RAM or clock, low / high nibble
	ldr r0,=mapperdata
	add r0,globalptr,r0
	ldr_ r1,memmap_tbl+40
	add r1,r1,#0xA000		@cart RAM
	blx_long tama5_read
	bl tama5_sync
	and r0,r0,#0xFF
	ldmfd sp!,{r3,addy,lr}
	mov pc,lr
@----------------------------------------------------------------------------
tama5_menu_sync:	@from C (tama5.c, the clock menu): r0 as for tama5_sync
@----------------------------------------------------------------------------
	stmfd sp!,{r3-r11,lr}
	ldr globalptr,=GLOBAL_PTR_BASE
	bl tama5_sync
	ldmfd sp!,{r3-r11,lr}
	bx lr
@----------------------------------------------------------------------------
tama5_sync:	@r0 bits 8-15 to 16-23 (end): cart RAM bytes tama5.c changed, written through
@----------------------------------------------------------------------------
	movs r1,r0,lsr#16		@(to GBA SRAM, so a power-off keeps them)
	moveq pc,lr
	stmfd sp!,{r0,r4,r5,lr}
	mov r5,r1
	mov r4,r0,lsr#8
	and r4,r4,#0xFF
0:	mov addy,#0xA000
	add addy,addy,r4
	ldr_ r1,memmap_tbl+40
	ldrb r0,[r1,addy]
	mov lr,pc
	ldr_ pc,sramwptr
	add r4,r4,#1
	cmp r4,r5
	blo 0b
	ldmfd sp!,{r0,r4,r5,lr}
	mov pc,lr
	.ltorg
	.popsection

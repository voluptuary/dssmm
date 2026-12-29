@Pokemon Prism (hack_prism, gamespecific.s): what its overworld spends most of its time with, done here. The game runs the CPU at
@double speed and without a pause when a step begins: that frame took 130 % of a GBA frame (141 % with slow ROM access), the
@picture before it stood twice, and the next one jumped by two pixels.
@All of it is at the end of the ROM, behind everything else (.late, late.s): no address of the emulator moves for it. The
@two routines that run most often are copied into the 624 free bytes of the game's bank 0 ($3D90-$3FFF), which Satoru has in VRAM.

 PR_BANK0	= 0x0600FE00	@the copy of the game's bank 0 (cache.c bank_1)
 PR_HOOK	= 0x3D90	@$D3 $01: pr_time_end, where the routine at $0635 returns to when its results are kept
 PR_MEMO	= 0x3D94	@15 words: what they depend on (4), and what they are (11)
 PR_VRAM	= 0x3DD0	@the code of pr_vram
 PR_VRAM_END	= 0x3F30	@(from there on: prismlz.s)

	.pushsection .late,"ax",%progbits
	.align 2
	.global hack_prism
hack_prism:	@from the list of games, with the title "PM_PRISM". Only where all of its places are as expected
	ldr_ r4,memmap_tbl+0
	ldr r0,=PR_BANK0
	cmp r4,r0
	bleq hack_prism_lz		@(prismlz.s: looks at all of them, those below and the free bytes, too, and puts in its own)
	ldrne pc,=hack_countwait	@(another version)
	adr r5,pr_pokes
0:	ldrh r1,[r5],#2
	cmp r1,#0
	beq 2f
	ldrb r0,[r5],#1
	mov r6,r1
	bl_long _pokevram
	ldrb r0,[r5],#1
	cmp r0,#0			@(0: one byte only)
	addne r1,r6,#1
	blne_long _pokevram
	b 0b
2:	mov r0,#0			@nothing is kept yet
	add r6,r4,#PR_MEMO&0xFF00
	add r6,r6,#PR_MEMO&0xFF
	str r0,[r6,#12]
	add r6,r6,#PR_VRAM-PR_MEMO
	ldr r5,=pr_vram
	mov r2,#pr_vram_end-pr_vram
1:	ldr r0,[r5],#4
	str r0,[r6],#4
	subs r2,r2,#4
	bne 1b
	ldr r0,=_E3_prism
	str r0,[r10,#0xE3*4]
	ldr r0,=_E4_prism
	str r0,[r10,#0xE4*4]
	ldr r0,=_D3_prism
	str r0,[r10,#0xD3*4]
	ldr pc,=hack_countwait
pr_pokes:	@address, what comes there
	.hword 0x0635
	.byte 0xD3,0x80
	.hword PR_HOOK
	.byte 0xD3,0x81
	.hword 0x259A
	.byte 0xD3,0x82
	.hword 0x25C0
	.byte 0xD3,0x83
	.hword 0x2B6D
	.byte 0xE3,0
	.hword 0x2B93
	.byte 0xE4,0
	.hword 0
	.align 2
	.ltorg

_E3_prism:	@$2B6D and $2B93. By way of the ROM, there and back: mGBA goes on in the wrong half of the VRAM after a jump from $0601xxxx
	ldr pc,=PR_BANK0+PR_VRAM	@straight to $0600xxxx, where the emulator's lines are done, or the other way round
_E4_prism:
	ldr pc,1f
1:	.word PR_BANK0+PR_VRAM+(pr_farret-pr_vram)
pr_next:	@what fetch does after its subs
	ldrplb r0,[gb_pc],#1
	ldrpl pc,[gb_optbl,r0,lsl#2]
	ldr_ pc,nexttimeout
_D3_prism:	@$D3 and a number from $80 on
	ldrb r0,[gb_pc],#1
	sub r0,r0,#0x80
	ldr pc,[pc,r0,lsl#2]
	.word 0
	.word pr_time,pr_time_end,pr_copy,pr_cells

pr_time:	@$0635: reads the cartridge's clock and works out the date and the time of day from it, with four divisions by
	@hand: 861 instructions. The overworld calls it four times in a row, in every pass of its loop. The results are the
	@same as long as the second is: they are kept, with the registers. What they depend on: the clock's five registers, the
	@six bytes at $DFE8 that the player has set it with, and $D256-$D258. It ends with the cart RAM closed, the clock's last
	@register selected and the latch at 0; if that is not so now, the game's own routine runs once
	ldr_ r1,memmap_tbl+13*4
	add r1,r1,#0xD800
	ldrb r0,[r1,#0x4D]
	mov gb_a,r0,lsl#24		@ld a,($D84D)
	add gb_pc,gb_pc,#1
	tst r0,#8			@(no clock set: it returns at once)
	beq pr_f16
	ldrb_ r0,mapperdata+4
	cmp r0,#0x0C
	ldreqb_ r0,mapperdata+2
	cmpeq r0,#0
	bne 1f
	mvn r0,#0
	bl_long mbc3rtc_call		@latch
	stmfd sp!,{r3-r9}
	bl pr_inputs			@r0-r3
	orr r3,r3,#0x10000
	ldmia r12!,{r4-r7}
	cmp r0,r4
	cmpeq r1,r5
	cmpeq r2,r6
	cmpeq r3,r7
	ldmfd sp!,{r3-r9}
	beq pr_time_same
1:	stmfd sp!,{r3-r9}		@not known: the routine runs, and returns to pr_time_end
	mvn r0,#0
	bl_long mbc3rtc_call
	bl pr_inputs
	stmia r12,{r0-r3}		@(not valid yet: bit 16 of the last one)
	ldmfd sp!,{r3-r9}
	sub gb_sp,gb_sp,#0x20000	@(its stack is in work RAM)
	mov r1,gb_sp,lsr#28
	adr_ r2,memmap_tbl
	ldr r2,[r2,r1,lsl#2]
	add r2,r2,gb_sp,lsr#16
	mov r0,#PR_HOOK&0xFF
	strb r0,[r2]
	mov r0,#PR_HOOK>>8
	strb r0,[r2,#1]
pr_f16:	fetch 16
pr_time_same:	@r12 = the results: 6 words of bytes, then gb_flg, gb_a, gb_bc, gb_de, gb_hl
	mov r0,#0
	strb_ r0,mapperdata+3
	ldr r1,=XGB_HRAM		@(on a word)
	ldmia r12!,{r0,r2,gb_flg,gb_a,gb_bc,gb_de}
	strb r0,[r1,#0x0B]
	mov r0,r0,lsr#8
	strb r0,[r1,#0x0D]
	mov r0,r0,lsr#8
	strb r0,[r1,#0x14]
	mov r0,r0,lsr#8
	strb r0,[r1,#0x16]
	strh r2,[r1,#0x0E]
	mov r2,r2,lsr#16
	strh r2,[r1,#0x10]
	strb gb_flg,[r1,#0x18]
	mov gb_flg,gb_flg,lsr#8
	strb gb_flg,[r1,#0x31]
	mov gb_flg,gb_flg,lsr#8
	strb gb_flg,[r1,#0x39]
	mov gb_flg,gb_flg,lsr#8
	strb gb_flg,[r1,#0x69]
	str gb_a,[r1,#0x34]
	strh gb_bc,[r1,#0x32]
	mov gb_bc,gb_bc,lsr#16
	strh gb_bc,[r1,#0x3A]
	ldr_ r1,memmap_tbl+13*4
	add r1,r1,#0xD200
	strb gb_de,[r1,#0x69]
	mov gb_de,gb_de,lsr#8
	add r1,r1,#0x200
	strb gb_de,[r1,#0xC9]
	mov gb_de,gb_de,lsr#8
	strh gb_de,[r1,#0xCA]
	ldmia r12,{gb_flg,gb_a,gb_bc,gb_de,gb_hl}
	sub cycles,cycles,#7680*CYCLE	@(it took 7708)
	sub cycles,cycles,#28*CYCLE
	b pr_ret
pr_time_end:	@PR_HOOK: the routine is through. Its results are kept if what they depend on is still the same
	stmfd sp!,{r3-r9}
	bl pr_inputs
	ldmia r12,{r4-r7}
	cmp r0,r4
	cmpeq r1,r5
	cmpeq r2,r6
	cmpeq r3,r7
	tsteq r1,#0x80			@(the clock has counted past its 511 days: the routine stops early and leaves the rest as it is)
	bne 1f
	orr r3,r3,#0x10000
	str r3,[r12,#12]
	add r12,r12,#16
	ldr r9,=XGB_HRAM
	ldrb r0,[r9,#0x0B]		@(the order that pr_time_same has)
	ldrb r1,[r9,#0x0D]
	orr r0,r0,r1,lsl#8
	ldrb r1,[r9,#0x14]
	orr r0,r0,r1,lsl#16
	ldrb r1,[r9,#0x16]
	orr r0,r0,r1,lsl#24
	ldrh r1,[r9,#0x0E]
	ldrh r2,[r9,#0x10]
	orr r1,r1,r2,lsl#16
	ldrb r2,[r9,#0x18]
	ldrb r3,[r9,#0x31]
	orr r2,r2,r3,lsl#8
	ldrb r3,[r9,#0x39]
	orr r2,r2,r3,lsl#16
	ldrb r3,[r9,#0x69]
	orr r2,r2,r3,lsl#24
	ldr r3,[r9,#0x34]
	ldrh r4,[r9,#0x32]
	ldrh r5,[r9,#0x3A]
	orr r4,r4,r5,lsl#16
	ldr_ r9,memmap_tbl+13*4
	add r9,r9,#0xD200
	ldrb r5,[r9,#0x69]
	add r9,r9,#0x200
	ldrb r6,[r9,#0xC9]
	orr r5,r5,r6,lsl#8
	ldrh r6,[r9,#0xCA]
	orr r5,r5,r6,lsl#16
	stmia r12!,{r0-r5}
1:	ldmfd sp!,{r3-r9}
	stmeqia r12,{gb_flg,gb_a,gb_bc,gb_de,gb_hl}
pr_ret:	@ret, its cycles are taken off
	pop16 gb_pc
pr_ret2:
	encodePC_rom
	fetch 0
pr_inputs:	@r0-r3 = what the results of $0635 depend on, r12 = PR_MEMO. r4,r5 = ?
	ldr r12,=rtc_latched
	ldrb r0,[r12]
	ldrb r1,[r12,#1]
	orr r0,r0,r1,lsl#8
	ldrb r1,[r12,#2]
	orr r0,r0,r1,lsl#16
	ldrb r1,[r12,#3]
	orr r0,r0,r1,lsl#24
	ldrb r1,[r12,#4]
	ldr_ r12,memmap_tbl+13*4
	add r5,r12,#0xDF00
	ldr r2,[r5,#0xE8]		@(all on a word)
	ldrh r3,[r5,#0xEC]
	add r5,r12,#0xD200
	ldrh r4,[r5,#0x56]
	orr r1,r1,r4,lsl#8
	ldrb r4,[r5,#0x58]
	orr r1,r1,r4,lsl#24
	ldr_ r12,memmap_tbl+0
	add r12,r12,#PR_MEMO&0xFF00
	add r12,r12,#PR_MEMO&0xFF
	bx lr
	.ltorg

pr_copy:	@$259A: ld a,(hl+) / ld (de),a / inc de / dec c / jr nz: a row of the map (40 bytes), in work RAM
	mov r0,gb_hl,lsr#28
	mov r1,gb_de,lsr#28
	cmp r0,#0xC
	cmpeq r1,#0xC
	bne 2f
	movs r2,gb_bc,lsl#8		@(C on top)
	mov r2,r2,lsr#24
	moveq r2,#0x100
	add r0,gb_hl,r2,lsl#16		@(not over the end of the page)
	add r1,gb_de,r2,lsl#16
	eor r0,r0,gb_hl
	eor r1,r1,gb_de
	orr r0,r0,r1
	tst r0,#0xF0000000
	bne 2f
	ldr_ r0,memmap_tbl+12*4
	add r1,r0,gb_de,lsr#16
	add r0,r0,gb_hl,lsr#16
	add gb_hl,gb_hl,r2,lsl#16
	add gb_de,gb_de,r2,lsl#16
	sub cycles,cycles,r2,lsl#5+4	@40 T a pass: 32 and 8
	sub cycles,cycles,r2,lsl#3+4
1:	ldrb r12,[r0],#1
	subs r2,r2,#1
	strb r12,[r1],#1
	bne 1b
	mov gb_a,r12,lsl#24
	bic gb_bc,gb_bc,#0x00FF0000
	and gb_flg,gb_flg,#PSR_C
	orr gb_flg,gb_flg,#PSR_Z+PSR_n
	add cycles,cycles,#4*CYCLE
	add gb_pc,gb_pc,#0x25A0-0x259C
	fetch 0
2:	readmemHL			@elsewhere: the two instructions that were here
	add gb_hl,gb_hl,#0x10000
	mov gb_a,r0,lsl#24
	mov addy,gb_de,lsr#16
	writemem
	fetch 16

pr_cells:	@$25C0: ld c,10, then ten addresses in the BG map, two bytes on each and round the end of the row, go to (hl+) as
	@they are; $FFDC = $14 / ret
	mov r0,gb_hl,lsr#28
	cmp r0,#0xC
	add r1,gb_hl,#20<<16
	cmpeq r0,r1,lsr#28
	movne r0,#0x0A			@elsewhere: ld c,10
	bicne gb_bc,gb_bc,#0x00FF0000
	orrne gb_bc,gb_bc,r0,lsl#16
	bne 2f
	ldr_ r1,memmap_tbl+12*4
	add r1,r1,gb_hl,lsr#16
	add gb_hl,gb_hl,#20<<16
	mov r2,gb_de,lsr#24		@D
	mov r0,gb_de,lsr#16
	and r0,r0,#0xFF			@E
	mov r12,#10
1:	strb r0,[r1],#1
	strb r2,[r1],#1
	add lr,r0,#2
	and lr,lr,#0x1F
	and r0,r0,#0xE0
	orr r0,r0,lr
	subs r12,r12,#1
	bne 1b
	mov gb_bc,lr,lsl#24		@B: the low five bits, C = 0
	mov gb_de,r2,lsl#24
	orr gb_de,gb_de,r0,lsl#16
	mov gb_a,#0x14000000
	ldr r1,=XGB_HRAM
	mov r0,#0x14
	strb r0,[r1,#0x5C]
	mov gb_flg,#PSR_Z+PSR_n
	sub cycles,cycles,#880*CYCLE
	b pr_ret
2:	fetch 8

pr_known:	@from pr_far, its registers as they are: bank $13 (a jump), $71 or $51 (calls), gb_pc = the address there. r0,r1 = ?
	cmp lr,#0x51
	cmpeq gb_pc,#0x4000
	beq pr_fade
	ldr r0,=0x6176
	cmp lr,#0x93
	bne 1f
	cmp gb_pc,r0
	beq pr_attr
	b 2f
1:	ldr r0,=0x6A68			@a step begins: it will fill the map of the screen. The one write to SVBK on the way there is where that can
	cmp gb_pc,r0			@be taken over (the game's own code is in the cart)
	bne 2f
	ldr r1,=io_write_tbl+0x70*4
	ldr r0,[r1]			@(not while an HBlank DMA has it, FF70_W_hdma)
	ldr gb_flg,=_FF70W		@(pr_far2 sets the flags)
	cmp r0,gb_flg
	ldreq r0,=pr_map
	streq r0,[r1]
2:
pr_known2:
	ldr pc,3f
3:	.word PR_BANK0+PR_VRAM+(pr_far2-pr_vram)

pr_map:	@SVBK = 3 at $71:$6BC8, on the way of a step: the call behind it, $6BD1, fills the 20 x 18 tiles at $C4A0 from the blocks of
	@the map, each of 4 x 4 tiles ($D000 in bank 3, 16 bytes a block; block 0: the one in $FFAD). 1400 to 1700 instructions.
	@DE = the first block, $FFAE + 5 = from one row of blocks to the next, B: bit 1: from the lower half of a block on,
	@bit 0: from the right half. r0 = the value written. Once, then the write is as always
	ldr r1,=io_write_tbl+0x70*4
	ldr r2,=_FF70W
	str r2,[r1]
	ldr_ r1,lastbank
	sub r1,gb_pc,r1
	ldr r12,=0x6BCA
	cmp r1,r12
	ldreq_ r1,bank1
	cmpeq r1,#0x71
	cmpeq r0,#3
	moveq r1,gb_de,lsr#28		@(the map is in $C000-$CFFF, all of what is read)
	cmpeq r1,#0xC
	bxne r2
	ldr r12,=XGB_HRAM
	ldrb r12,[r12,#0x2E]
	add r12,r12,#5
	add r1,r12,r12,lsl#2
	add r1,r1,#6
	add r1,gb_de,r1,lsl#16
	mov r1,r1,lsr#28
	cmp r1,#0xC
	bxne r2
	stmfd sp!,{r3-r9,r11,lr}
	mov lr,pc
	bx r2				@(bank 3 is there now; it gives gb_pc back as it was, $6BC8 is in the ROM)
	ldr r1,=XGB_HRAM
	ldrb lr,[r1,#0x2D]		@lr = the block for 0
	ldrb r8,[r1,#0x2E]
	add r8,r8,#5			@r8 = to the next row
	ldr_ r7,memmap_tbl+12*4
	add r9,r7,gb_de,lsr#16		@r9 = the first block of the row
	ldr_ r6,memmap_tbl+13*4
	add r6,r6,#0xD000		@r6 = the blocks
	mov r5,gb_bc,lsr#24		@B
	tst r5,#1
	subne r0,r8,#6			@(with the right half first it reads six blocks a row, and leaves $FFAE one less)
	strneb r0,[r1,#0x2E]
	add r7,r7,#0xC400
	add r7,r7,#0xA0			@r7 = where to
	and r12,r5,#1			@r12 = bit 0: the right half first, bits 8-: rows of half blocks left
	orr r12,r12,#9<<8
	mov r11,r5,lsr#1		@r11 = bit 0: the lower half
3:	and r0,r11,#1
	add r5,r6,r0,lsl#3		@r5 = the blocks, this half
	mov r4,r9
	mov r10,#5
	tst r12,#1
	bne 5f
4:	ldrb r0,[r4],#1
	cmp r0,#0
	moveq r0,lr
	add r0,r5,r0,lsl#4
	ldmia r0,{r1,r2}
	str r2,[r7,#20]
	str r1,[r7],#4
	subs r10,r10,#1
	bne 4b
	b 7f
5:	ldrb r0,[r4],#1
	cmp r0,#0
	moveq r0,lr
	add r0,r5,r0,lsl#4
	ldmia r0,{r1,r2}
6:	mov r1,r1,lsr#16
	mov r3,r2,lsr#16
	ldrb r0,[r4],#1
	cmp r0,#0
	moveq r0,lr
	add r0,r5,r0,lsl#4
	ldmia r0,{r0,r2}
	orr r1,r1,r0,lsl#16
	orr r3,r3,r2,lsl#16
	str r3,[r7,#20]
	str r1,[r7],#4
	mov r1,r0
	subs r10,r10,#1
	bne 6b
7:	add r7,r7,#20
	tst r11,#1
	addne r9,r9,r8
	add r11,r11,#1
	sub r12,r12,#1<<8
	cmp r12,#1<<8
	bhs 3b
	ldmfd sp!,{r3-r9,r11,lr}
	ldr globalptr,=GLOBAL_PTR_BASE
	adr r1,8f
	mov r0,gb_bc,lsr#24
	and r0,r0,#3
	ldr r0,[r1,r0,lsl#2]
	sub cycles,cycles,r0,lsl#4
	add gb_pc,gb_pc,#3		@behind the call
	bx lr
8:	.word 11280,12448,11384,12556	@T, the call and its way back included

pr_fade:	@$51:$4000: before a fade, how much each of B colours changes in a step: 64 colours, three divisions by hand for each: 2.5 frames
	@without a pause, before a door and again behind it. The colours are at HL, those they are to become at DE, C is the length: 31 x C
	@steps, with bit 7 31 / C. $D680: 6 bytes a colour (128 and red, 128 and green, 128 and blue), $D800: what a step adds to
	@those, as 256ths, rounded down. Then on at $40AE, with HL on the stack. r2 = HRAM, r12 = the stack, as for pr_far2
	mov r0,gb_bc,lsr#16
	and r0,r0,#0x7F
	tst gb_bc,#0x00800000
	rsbeq r1,r0,r0,lsl#5		@31 x C
	andeq r1,r1,#0xFF
	beq 5f
	mov r1,#0			@31 / C
	mov gb_flg,#31			@(pr_far2 sets the flags)
	cmp r0,#0
	beq pr_known2			@(its own code, for all that is not as usual)
4:	subs gb_flg,gb_flg,r0
	addpl r1,r1,#1
	bpl 4b
5:	cmp r1,#0
	beq pr_known2
	mov r0,gb_bc,lsr#24
	sub r0,r0,#1
	cmp r0,#64
	bhs pr_known2
	mov r0,gb_hl,lsr#24		@both in $D000-$D4FF
	sub r0,r0,#0xD0
	cmp r0,#5
	movlo r0,gb_de,lsr#24
	sublo r0,r0,#0xD0
	cmplo r0,#5
	bhs pr_known2
	stmfd sp!,{r3-r11}
	ldrb r3,[r2,#0x1D]		@the stack as the far call leaves it, and HL
	strb r3,[r12,#-1]
	mov r3,#0
	strb r3,[r12,#-2]
	strb r3,[r2,#0x3F]		@$FFBF
	mov r3,#0x2B
	strb r3,[r12,#-3]
	mov r3,#0x93
	strb r3,[r12,#-4]
	mov r3,gb_hl,lsr#24
	strb r3,[r12,#-5]
	mov r3,gb_hl,lsr#16
	strb r3,[r12,#-6]
	mov r3,#0x51
	strb r3,[r2,#0x1D]
	mov r8,gb_bc,lsr#24		@r8 = how many
	ldr_ r3,memmap_tbl+12*4
	add r3,r3,#0xCF00
	strb r1,[r3,#0x6C]
	strb r8,[r3,#0x6D]
	add r0,r8,r8,lsl#1
	mov r0,r0,lsl#1
	add r0,r0,#0xD600
	add r0,r0,#0x80
	strb r0,[r2,#0x39]		@$FFB9
	mov r0,r0,lsr#8
	strb r0,[r2,#0x3A]
	ldr_ r3,memmap_tbl+13*4
	add r4,r3,gb_hl,lsr#16		@r4 = from
	mov r0,gb_de,lsr#16
	add r6,r3,r0			@r6 = to
	add r5,r3,#0xD600
	add r5,r5,#0x80			@r5 = $D680
	mov r9,r1			@r9 = steps
	mov r0,#0x01000000
	bl __aeabi_uidiv		@(r1-r3,r12 = ?)
	ldr r2,=XGB_HRAM
	add r10,r0,#1			@r10: x * r10 >> 16 = x * 256 / steps, for all x up to 31
6:	ldrb r0,[r4],#1
	ldrb r1,[r4],#1
	orr r0,r0,r1,lsl#8
	ldrb r1,[r6],#1
	ldrb r3,[r6],#1
	orr r1,r1,r3,lsl#8
	mov r11,#0
7:	and r3,r0,#31
	and r7,r1,#31
	mov r0,r0,lsr#5
	mov r1,r1,lsr#5
	mov r12,#128
	strb r12,[r5]
	strb r3,[r5,#1]
	add r12,r2,r11
	strb r3,[r12,#0x33]		@$FFB3-$FFB5
	subs r7,r7,r3
	strb r7,[r12,#0x36]		@$FFB6-$FFB8
	movpl r3,r7
	rsbmi r3,r7,#0
	mul lr,r3,r10
	mov lr,lr,lsr#16
	bpl 8f
	mul r12,lr,r9			@(rounded down: one less if it does not come out even)
	cmp r12,r3,lsl#8
	mvnne lr,lr
	rsbeq lr,lr,#0
8:	strb lr,[r5,#0x180]
	mov lr,lr,lsr#8
	strb lr,[r5,#0x181]
	add r5,r5,#2
	add r11,r11,#1
	cmp r11,#3
	bne 7b
	subs r8,r8,#1
	bne 6b
	mov r1,r9
	ldmfd sp!,{r3-r11}
	mov r0,gb_bc,lsr#24
	add gb_hl,gb_hl,r0,lsl#17
	add gb_de,gb_de,r0,lsl#17
	mov gb_bc,r1,lsl#16
	mov gb_a,#0
	mov gb_flg,#PSR_Z+PSR_n
	sub gb_sp,gb_sp,#0x60000
	add r0,r0,r0,lsl#2		@320 T a colour (it took 5480)
	sub cycles,cycles,r0,lsl#10
	sub cycles,cycles,#816*CYCLE	@332 and 476 before the first
	mov r1,#0
	str_ r1,lastbank
	mov gb_pc,#0x4000
	add gb_pc,gb_pc,#0xAE
	mov r0,#0x51
	adr lr,9f
	ldr_ pc,writemem_tbl+2*4
9:	fetch 0

pr_attr:	@a jump to $13:$6176 by the far call at $2B6D: the attributes for a new row of the map (C cells). Each tile at $CD20 has its one
	@in the table at ($D1E6), they go to $CD48, and bit 7 of the tile is cleared. r12 = the stack in memory, r2 = HRAM
	ldrb r1,[r12]			@the caller's own caller: the return address above the one with the data
	ldrb r0,[r12,#1]
	orr r1,r1,r0,lsl#8
	add gb_sp,gb_sp,#0x20000
	mov gb_pc,r1
	ldr_ r1,memmap_tbl+13*4
	add r1,r1,#0xD100
	ldrb r0,[r1,#0xE7]
	strb r0,[r2,#0x33]
	ldrb gb_a,[r1,#0xE6]		@(here: B)
	orr r0,gb_a,r0,lsl#8
	ldr r1,=INSTANT_PAGES+0x13*4
	ldr r1,[r1]
	sub r1,r1,#0x4000
	add r0,r0,r1			@the table
	mov r1,gb_bc,lsr#16
	ands r1,r1,#0xFF
	moveq r1,#0x100
	ldr_ r12,memmap_tbl+12*4
	add r12,r12,#0xCD00
	add r12,r12,#0x20
	add gb_hl,r1,#0xCD00
	add gb_hl,gb_hl,#0x20
	add gb_de,gb_hl,#0x28
	mov gb_hl,gb_hl,lsl#16
	mov gb_de,gb_de,lsl#16
	sub cycles,cycles,r1,lsl#7+4	@136 T each: 128 and 8
	sub cycles,cycles,r1,lsl#3+4
1:	ldrb lr,[r12]
	ldrb gb_flg,[r0,lr]
	subs r1,r1,#1
	strb gb_flg,[r12,#0x28]
	bic gb_flg,lr,#0x80
	strb gb_flg,[r12],#1
	bne 1b
	ldrb gb_flg,[r0,lr]		@A: the last attribute
	mov gb_bc,gb_a,lsl#24
	add r0,lr,gb_a			@C: the carry of the last sum
	mov gb_a,gb_flg,lsl#24
	strb gb_flg,[r2,#0x0B]
	tst r0,#0x100
	mov gb_flg,#PSR_Z+PSR_n
	orrne gb_flg,gb_flg,#PSR_C
	sub cycles,cycles,#600*CYCLE
	b pr_ret2			@the jump 292 (pr_far has added 44), the routine without its passes 96, the return 168
	.ltorg

pr_vram:	@--- in VRAM from here on (PR_VRAM)
pr_far:	@$2B6D: rst $08 / bank / address: the call of a routine in another bank, about 20 a frame, 30 instructions. Bit 7 of the bank: a jump
	ldr r2,7f
	mov r0,gb_a,lsr#24
	strb r0,[r2,#0x69]		@$FFE9
	mov r0,gb_sp,lsr#28
	cmp r0,#0xC
	bne 8f
	ldr_ r12,memmap_tbl+12*4
	add r12,r12,gb_sp,lsr#16
	mov r0,gb_hl,lsr#24
	strb r0,[r2,#0x32]		@$FFB2
	mov r0,gb_hl,lsr#16
	strb r0,[r2,#0x31]		@$FFB1
	ldrb r0,[r12]
	ldrb r1,[r12,#1]
	orr r0,r0,r1,lsl#8		@the data
	adr_ lr,memmap_tbl
	and r1,r0,#0xF000
	ldr r1,[lr,r1,lsr#10]
	ldrb lr,[r1,r0]!		@bank
	strb lr,[r2,#0x0B]		@$FF8B
	add r0,r0,#3
	tst lr,#0x80
	streqb r0,[r12]			@a call: it returns behind the data
	moveq r0,r0,lsr#8
	streqb r0,[r12,#1]
	addne r12,r12,#2
	addne gb_sp,gb_sp,#0x20000
	addne cycles,cycles,#44*CYCLE
	ldrb r0,[r1,#1]
	ldrb gb_pc,[r1,#2]
	orr gb_pc,r0,gb_pc,lsl#8
	cmp lr,#0x93
	cmpne lr,#0x71
	cmpne lr,#0x51
	ldreq pc,5f			@pr_known: is it one that is done here?
pr_far2:
	ldrb r1,[r2,#0x1D]		@$FF9D: the bank now, and the flags of add a,a
	strb r1,[r12,#-1]
	and r1,lr,#8
	mov r1,r1,lsl#2
	tst lr,#0x80
	orrne r1,r1,#0x10
	ands r0,lr,#0x7F
	orreq r1,r1,#0x80
	strb r1,[r12,#-2]
	strb r0,[r2,#0x1D]
	mov gb_flg,#PSR_h
	orreq gb_flg,gb_flg,#PSR_Z
	mov r1,#0x2B
	strb r1,[r12,#-3]
	mov r1,#0x93
	strb r1,[r12,#-4]
	sub gb_sp,gb_sp,#0x40000
	mov r1,#0			@(map4567_ takes this off gb_pc, and has it point into the bank)
	str_ r1,lastbank
	adr lr,2f
	ldr_ pc,writemem_tbl+2*4
2:	subs cycles,cycles,#336*CYCLE
	ldr pc,6f
5:	.word pr_known
6:	.word pr_next
7:	.word XGB_HRAM
pr_farret:	@$2B93: the way back from there, 18 instructions: the bank from before, A and the flags as they are
	ldr r2,7b
	mov r0,gb_a,lsr#24
	strb r0,[r2,#0x0B]		@$FF8B
	mov r1,gb_sp,lsr#28
	cmp r1,#0xC
8:	addne gb_pc,gb_pc,#1		@the stack is elsewhere: ldh ($8B),a (and above: ldh ($E9),a)
	bne 9f
	ldr_ r12,memmap_tbl+12*4
	add r12,r12,gb_sp,lsr#16
	ldrb r0,[r12,#1]
	strb r0,[r2,#0x1D]		@$FF9D
	ldrb r1,[r12,#2]
	ldrb gb_pc,[r12,#3]
	orr gb_pc,r1,gb_pc,lsl#8
	add gb_sp,gb_sp,#0x40000
	mov r1,#0
	str_ r1,lastbank
	sub cycles,cycles,#156*CYCLE
	adr lr,9f
	ldr_ pc,writemem_tbl+2*4
9:	subs cycles,cycles,#12*CYCLE
	ldr pc,6b
pr_vram_end:	@--- up to here
	.if pr_vram_end-pr_vram > PR_VRAM_END-PR_VRAM
	.error "prism.s: too much for the free bytes of bank 0"
	.endif
	.popsection

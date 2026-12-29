@Pokemon Prism's unpacker (0B95-0C75), its copy and fill loops (1018-102D) and its way of putting tiles into the video RAM (168A)
@
@Behind every door the game unpacks its tile sets, at double speed and with the LCD off: 17 GBA frames instead of the GB's 10. One
@opcode of each loop's head (and of the unpacker's) is $DB in the copy of bank 0. From there on whole commands and whole passes
@are done here, as many as end before the scanline does. Registers, flags, memory (the unpacker's pushes, too), $FF8B and the cycles
@are what the game's code leaves; what crosses the end of a line is left to that, down to a single pass. So interrupts, timer and LCD
@see nothing of it. Also left to it: what is within 64 bytes of a 4 KB page's end, and the command 2 (two bytes in turn: hardly used)

 LZ_SUM = 0xDFCC0639
 PRLZ_KURZ = 3		@while the LCD is off (no VBlank and no line that the game could wait for) only 1/8 of the cycles go by: 0 for the
				@GB's time, to compare frame by frame
 LZ_JR = 2 		@M-cycles of jr n as gbz80.s counts it (_18: fetch 8. The GB takes 3)
	.pushsection .late,"ax",%progbits
	.align 2
	.arm
	.global hack_prism_lz
hack_prism_lz:	@Is it that code? Then the opcodes. r0-r3,r12=?
	stmfd sp!,{r4,r5,lr}
	ldr_ r4,memmap_tbl+0
	adr r5,lz_sums
	mov r0,#0
0:	ldrh r1,[r5],#2			@three pieces: where, how long
	ldrh r2,[r5],#2
	cmp r2,#0
	beq 2f
	add r1,r1,r4
1:	ldrb r3,[r1],#1
	add r0,r3,r0,ror #27
	subs r2,r2,#1
	bne 1b
	b 0b
2:	ldr r1,=LZ_SUM
	cmp r0,r1
	bne 9f
	ldr r1,=_lz_op
	str r1,[r10,#0xDB*4]
	ldr r1,=lz_run_code
	ldr r2,=PR_BANK0+PR_VRAM_END
	mov r3,#lz_run_end-lz_run_code
1:	ldr r0,[r1],#4
	str r0,[r2],#4
	subs r3,r3,#4
	bne 1b
0:	ldrh r1,[r5],#2
	cmp r1,#0
	beq 9f
	mov r0,#0xDB
	bl_long _pokevram
	b 0b
9:	ldmfd sp!,{r4,r5,lr}
	bx lr
lz_sums:	.hword 0xB95,0xE1,0x1014,0x1A,0x168A,0x2B
	.hword 0x635,6,0x259A,6,0x25C0,6,0x2B6D,6,0x2B93,6,PR_HOOK,0x4000-PR_HOOK,0,0	@(prism.s)
	.hword 0xB95,0xBD4,0xBE1,0xC32,0xC3D,0xC65,0x1018,0x1026,0x168A,0
	.align 2
	.ltorg

lz_orig:	@the instruction that was there. r0 = PC's low byte
	cmp r0,#0x27
	cmpne r0,#0xE2
	ldreq pc,=_22
	cmp r0,#0x19
	ldreq pc,=_2A
	cmp r0,#0x8B
	ldreq pc,=_D1
	ldr pc,=_1A

_lz_op:	adr r0,lz_go+1
	bx r0
	.ltorg
	.thumb
	@Here: r6, r7 = from and to, r9, r12 = those minus the GB's addresses. r4 = bytes to go (as BC has them). r5 = M-cycles to
	@the line's end. r8 = SP - 4, there. r11 = BC at the unpacker's head. r3 = the flags, or (below 256) the byte that add a,a was
	@done with last, from which they come. On the stack: which loop (PC's low byte), cycles, SP, flags, A, BC, DE, HL
lz_go:	push {r3-r7}
	mov r0,r9
	lsl r0,r0,#24
	lsr r0,r0,#24
	mov r1,r8
	mov r2,r11
	push {r0,r1,r2}
	cmp r0,#0x8B
	bne 1f
	b lz_pops
1:	lsr r1,r2,#28			@the stack: $C000-$CFFF
	cmp r1,#0xC
	bne lz_no
	cmp r0,#0x27
	beq 3f
	bhi 2f
	mov r1,r6			@ld a,(hl+) / ld (de),a: the other way round
	mov r6,r7
	mov r7,r1
3:	lsr r1,r7,#29			@the copy and the fill loop: to $8000-$DFFF
	cmp r1,#4
	blo lz_no
2:	lsr r1,r7,#29			@to $C000-$DFFF
	cmp r1,#6
	bhi lz_no
	beq 1f
	cmp r0,#0x27
	bhi lz_no
1:	cmp r0,#0x27
	beq 2f
	cmp r0,#0xE2
	beq 2f
	lsr r1,r6,#29			@from $0000-$7FFF, $C000-$DFFF
	cmp r1,#6
	beq 2f
	cmp r1,#4
	bhs lz_no
2:	mov r11,r5
	mov r3,r2			@SP
	bl lz_time
	bl lz_ptr
	sub r3,#4
	mov r8,r3
	mov r3,r6
	bl lz_ptr
	mov r6,r3
	mov r9,r1
	mov r3,r7
	bl lz_ptr
	mov r7,r3
	mov r12,r1
	ldr r3,[sp,#12]
	mov r1,#8			@(a flag word is not below 256)
	lsl r1,r1,#24
	orr r3,r1
	ldr r2,=lz_loops-8
1:	add r2,#8			@which loop
	ldrb r1,[r2]
	cmp r1,r0
	beq 1f
	cmp r1,#0x96
	bne 1b
1:	str r2,[sp]
	cmp r0,#0x96
	beq lz_head
	mov r1,r11			@bytes to go: B is one more than whole 256s left
	lsr r4,r1,#24
	sub r4,#1
	lsl r4,r4,#24
	lsr r4,r4,#16
	lsl r1,r1,#8
	lsr r1,r1,#24
	sub r1,#1
	lsl r1,r1,#24
	lsr r1,r1,#24
	add r4,r4,r1
	add r4,#1
	b lz_loop_
lz_no:	pop {r0,r1,r2}
	pop {r3-r7}
	ldr r1,=lz_orig
	bx r1

lz_time:	@r5 = M-cycles to the line's end, r1 = the shift for them
	ldr r5,[sp,#4]
	lsr r1,r5,#2			@(CYC_LCD_ENABLED)
	mov r1,#6
	bcs 1f
	mov r1,#6-PRLZ_KURZ
1:	asr r5,r1
	bx lr
lz_ptr:	@r3 = where the GB's address r3 >> 16 is, r1 = that minus the address. r2 = ?
	lsr r1,r3,#28
	lsl r1,r1,#2
	mov r2,#memmap_tbl>>4
	lsl r2,r2,#4
	add r1,r1,r2
	add r1,r10
	ldr r1,[r1]
	lsr r3,r3,#16
	add r3,r3,r1
	bx lr

lz_head:	@0B95
	mov r0,r9			@(the source is in $4000-$7FFF)
	sub r0,r6,r0
	lsr r0,r0,#14
	cmp r0,#1
	bne lz_x0_
	ldrb r0,[r6]
	lsr r1,r0,#5
	cmp r1,#7
	beq 3f
	sub r5,#31			@cccnnnnn
	bmi 2f
	mov r4,#31
	and r4,r0
	b 4f
2:	add r5,#31
lz_x0_:	b lz_x0
3:	cmp r0,#0xFF			@111cccnn nnnnnnnn, $FF: the end
	beq lz_x0_
	sub r5,#41+LZ_JR
	bpl 1f
	add r5,#41+LZ_JR
	b lz_x0
1:	lsl r1,r0,#27
	lsr r1,r1,#29
	lsl r4,r0,#30
	lsr r4,r4,#22
	add r6,#1
	ldrb r0,[r6]
	orr r4,r0
4:	add r4,#1
	add r6,#1
	lsl r0,r1,#5			@($FF8B)
	ldr r2,=XGB_HRAM+0x0B
	strb r0,[r2]
	lsl r1,r1,#2			@0BC2
	adr r2,lz_cmds
	add r1,r1,r2
	ldr r3,=lz_loops
	ldrb r0,[r1]			@its loop
	add r3,r3,r0
	str r3,[sp]
	ldrb r2,[r1,#1]			@cycles to that loop's head
	cmp r2,#0
	beq lz_x2_
	cmp r0,#3*8
	blo lz_back_
	cmp r5,r2
	blt lz_x2_
	sub r5,r5,r2
	ldrb r3,[r1,#2]			@the flags there
	lsl r3,r3,#24
	cmp r0,#4*8
	bne lz_loop_
	mov r2,#0			@1: a byte n times, 3: zeros
	cmp r3,#0
	bpl 5f
	ldrb r2,[r6]
	add r6,#1
5:	lsl r2,r2,#24
	str r2,[sp,#16]
lz_loop_:	b lz_loop
lz_x2_:	b lz_x2
lz_back_:	b lz_back
	.align 2
lz_cmds:	.byte 3*8,19,0xA8,0,  4*8,14+LZ_JR,0xC8,0,  0,0,0,0,  4*8,21+LZ_JR,0x48,0
	.byte 0*8,46+LZ_JR,0xA8,0,  1*8,43+LZ_JR,0xC8,0,  2*8,47+LZ_JR,0xC8,0,  0,0,0,0

lz_x0:	@out at 0B95, after its ld a,(de)
	lsr r0,r3,#8
	bne 5f
	mov r0,r3			@the flags of add a,a
	mov r3,#0
	lsr r1,r0,#8
	adc r3,r3
	lsr r1,r0,#4
	adc r3,r3
	lsl r1,r0,#25
	bne 3f
	add r3,#4
3:	lsl r3,r3,#28
5:	mov r2,r11
	lsr r2,r2,#16
	ldrb r1,[r6]
	sub r5,#2
	ldr r0,=0xB96
	b lz_exit
lz_x2:	@out at 0BC2, with A = C
	mov r3,#0
	lsl r1,r4,#24
	bne 1f
	mov r3,#5
	lsl r3,r3,#28
1:	lsr r1,r1,#24
	ldr r0,=0xBC2
	b lz_exit_n
lz_x1:	@out in a loop, after the instruction at its head. r2 = lz_loops' entry
	ldrb r1,[r6]			@ld a,(de), ld a,(hl+)
	ldrb r0,[r2,#3]
	cmp r0,#0
	bne 1f
	mov r1,#1			@ld (hl+),a
	bl lz_run
	ldr r1,[sp,#16]
	lsr r1,r1,#24
1:	ldr r3,[sp,#12]
	sub r5,#2
	ldrb r0,[r2,#6]			@PC
	lsl r0,r0,#8
	ldrb r2,[r2]
	orr r0,r2
	cmp r2,#0x19
	bne lz_exit_n
	add r6,#1
lz_exit_n:	@BC = r4 to go
	sub r2,r4,#1
	lsr r2,r2,#8
	add r2,#1
	lsl r2,r2,#8
	lsl r4,r4,#24
	lsr r4,r4,#24
	orr r2,r4
lz_exit:	@r0 = PC, r1 = A, r2 = BC
	mov r4,r9
	sub r6,r6,r4
	mov r4,r12
	sub r7,r7,r4
	ldr r4,[sp]
	ldrb r4,[r4]
	cmp r4,#0x19
	bne 1f
	mov r4,r6
	mov r6,r7
	mov r7,r4
1:	lsl r6,r6,#16
	lsl r7,r7,#16
lz_exit_2:
	lsl r4,r1,#24
	mov r12,r2
	mov r2,r5
	bl lz_time			@what was used
	sub r5,r5,r2
	lsl r5,r1
	lsr r5,r5,#CYC_SHIFT		@(the low four bits are flags: with the LCD off a pass can be an odd half of a cycle, and that was CYC_HALTED.
	lsl r5,r5,#CYC_SHIFT		@The next interrupt left out a byte of the game's code then)
	ldr r1,[sp,#4]
	sub r1,r1,r5
	mov r8,r1
	mov r2,r12
	ldr r1,[sp,#8]
	mov r11,r1
	lsl r5,r2,#16
	lsr r3,r3,#28
	lsl r3,r3,#28
	mov r2,#memmap_tbl>>4
	lsl r2,r2,#4
	add r2,r10
	ldr r1,[r2]
	add r0,r0,r1
	mov r9,r0
	add sp,#32
	.align 2
	bx pc
	nop
	.arm
lz_done:
	fetch 0
	.thumb
	.align 2
	.ltorg

lz_back:	@4: from what is there already, 5: with the bits the other way round, 6: backwards
	ldrb r3,[r6]
	mov r0,r12
	sub r0,r7,r0
	push {r1}
	cmp r3,#0x80
	blo 1f
	add r0,#127			@that many bytes before HL
	sub r0,r0,r3
	b 2f
1:	add r2,#9-LZ_JR			@counted from the start of the target ($FFB1, $FFB2)
	lsl r0,r3,#8
	ldrb r1,[r6,#1]
	orr r0,r1
	ldr r3,=XGB_HRAM+0x31
	ldrb r1,[r3]
	add r0,r0,r1
	ldrb r1,[r3,#1]
	lsl r1,r1,#8
	add r0,r0,r1
	lsl r0,r0,#16
	lsr r0,r0,#16
2:	mov r1,r12			@in the same page, and time to get there?
	sub r1,r7,r1
	eor r1,r0
	lsr r1,r1,#12
	bne 3f
	cmp r5,r2
	bge 4f
3:	add sp,#4
	b lz_x2
4:	sub r5,r5,r2
	mov r1,r8			@push de / push hl / ... / pop hl
	mov r2,r9
	sub r2,r6,r2
	strb r2,[r1,#2]
	lsr r2,r2,#8
	strb r2,[r1,#3]
	mov r2,r12
	sub r2,r7,r2
	strb r2,[r1]
	lsr r2,r2,#8
	strb r2,[r1,#1]
	sub r1,#2
	mov r8,r1
	pop {r1}
	ldrb r3,[r1,#2]
	lsl r3,r3,#24
	ldr r2,[sp,#8]
	mov r1,#2
	lsl r1,r1,#16
	sub r2,r2,r1
	str r2,[sp,#8]
	mov r9,r12
	add r0,r12
	mov r6,r0
lz_loop:	@at the head of a loop
	str r3,[sp,#12]
	ldr r2,[sp]
	mov r1,r12			@r0 = bytes to the end of its page, less one,
	sub r1,r7,r1
	mvn r0,r1
	lsl r0,r0,#20
	ldrb r3,[r2,#3]
	cmp r3,#0
	beq 2f
	mov r1,r9			@or of the page it comes from (backwards: to the start)
	sub r1,r6,r1
	cmp r3,#0xFF
	beq 1f
	mvn r1,r1
1:	lsl r1,r1,#20
	cmp r1,r0
	bhs 2f
	mov r0,r1
2:	lsr r0,r0,#20
	ldrb r3,[r2,#1]			@is there time to its end?
	mul r3,r4
	ldrb r1,[r2,#2]
	add r3,r3,r1
	cmp r4,r0
	bhi 1f
	cmp r5,r3
	bge 3f
1:	ldrh r1,[r2,#4]			@no: as many passes as there is time for, but not the last one of 256
	mul r1,r5
	lsr r1,r1,#16
	sub r3,r4,#1
	lsl r3,r3,#24
	lsr r3,r3,#24
	cmp r1,r3
	bls 4f
	mov r1,r3
4:	cmp r1,r0
	bls 4f
	mov r1,r0
4:	cmp r1,#0
	beq lz_x1_
	ldrb r0,[r2,#1]
	mul r0,r1
	sub r5,r5,r0
	b 5f
3:	mov r1,r4
	sub r5,r5,r3
5:	sub r4,r4,r1
	bl lz_run
	ldr r3,[sp,#12]
	mov r1,r4
	bl lz_dec
	cmp r4,#0
	beq 6f
	str r3,[sp,#12]
lz_x1_:	b lz_x1
6:	mov r11,r4			@through: BC = 0
	ldrb r0,[r2]
	cmp r0,#0x80
	bhs lz_head_			@on with the next command
	mov r2,#0
	cmp r0,#0x27
	beq 7f
	bhi 8f
	mov r1,#1			@1021: ret
	neg r1,r1
	ldrb r1,[r6,r1]
	ldr r0,=0x1021
	b lz_exit
7:	ldr r1,[sp,#16]			@102D: ret
	lsr r1,r1,#24
	ldr r0,=0x102D
	b lz_exit
8:	mov r1,r8			@0C6E: pop de, over the offset: a byte or two
	ldrb r3,[r1,#5]
	lsl r3,r3,#8
	ldrb r2,[r1,#4]
	orr r3,r2
	lsl r3,r3,#16
	add r1,#2
	mov r8,r1
	ldr r1,[sp,#8]
	mov r2,#2
	lsl r2,r2,#16
	add r1,r1,r2
	str r1,[sp,#8]
	bl lz_ptr
	mov r6,r3
	mov r9,r1
	ldrb r3,[r6]
	add r6,#1
	cmp r3,#0x80
	bhs 9f
	add r6,#1
	sub r5,#1
9:	add r5,#1
lz_head_:	b lz_head

	.align 2
	@PC's low byte, M-cycles of a pass, of what comes after the last one (at most), how far the source goes on (0: a fill, 2:
	@the bits turned), 65536 / the cycles of a pass, PC's high byte
lz_loops:
	.byte 0x33,10,2+LZ_JR+16,1
	.hword 6554,0xC
	.byte 0x3E,41,2+LZ_JR+16,2
	.hword 1599,0xC
	.byte 0x66,10,2+16,0xFF
	.hword 6554,0xC
	.byte 0xD5,10,2+LZ_JR,1
	.hword 6554,0xB
	.byte 0xE2,6,2+LZ_JR,0
	.hword 10923,0xB
	.byte 0x27,6,2,0
	.hword 10923,0x10
lz_19:	.byte 0x19,10,2,1
	.hword 6554,0x10
	.byte 0x96
	.align 1
lz_dec:	@the flags after a dec: r1 = what is left. r3 = the flags before it (C stays)
	lsl r3,r3,#3
	mov r3,#2
	adc r3,r3
	lsl r3,r3,#1
	lsl r1,r1,#24
	bne 1f
	add r3,#4
1:	lsl r1,r1,#4
	lsr r1,r1,#28
	cmp r1,#15
	bne 2f
	add r3,#1
2:	lsl r3,r3,#28
	bx lr

lz_run:	ldr r0,=PR_BANK0+PR_VRAM_END+1
	bx r0
	.align 2
	.ltorg
lz_run_code:	@copied to PR_VRAM_END. r1 passes of the loop r2, r6 and r7 go on. r0,r1,r3=?
	push {r2,r4,r5,lr}
	mov r3,r12
	sub r5,r7,r3			@the GB's address
	ldrb r4,[r2,#3]
	lsl r4,r4,#24
	asr r4,r4,#24
	lsr r3,r5,#13
	cmp r4,#2
	beq 6f
	cmp r4,#1
	bne 1f
	cmp r3,#6
	bne 1f
	add r6,r6,r1
	add r7,r7,r1
	neg r1,r1
0:	ldrb r0,[r6,r1]
	strb r0,[r7,r1]
	add r1,#1
	bne 0b
9:	pop {r2,r4,r5,pc}
6:	ldrb r3,[r6]			@the bits the other way round
	add r6,#1
	mov r0,#1
7:	lsr r3,r3,#1
	adc r0,r0
	lsr r4,r0,#8
	beq 7b
	strb r0,[r7]
	add r7,#1
	sub r1,#1
	bne 6b
	b 9b
1:	push {r6}
	cmp r4,#0
	bne 2f
	add r6,sp,#36			@(A's byte)
	add r6,#3
2:	cmp r3,#5
	beq 7f
	mov r3,#0
3:	ldrb r0,[r6]
	add r6,r6,r4
	ldrb r2,[r7]
	strb r0,[r7]
	add r7,#1
	eor r2,r0
	orr r3,r2
	sub r1,#1
	bne 3b
	cmp r3,#0			@video RAM: what is there already is not dirty (vram_W_8)
	beq 8f
	lsr r0,r5,#13
	cmp r0,#4
	bne 8f
	mov r0,r12
	push {r0}
	sub r3,r7,r0
4:	mov r12,r5
	mov r0,#0x98
	lsl r0,r0,#8
	sub r1,r5,r0
	ldr r2,=VRAM_name0		@maps: 4 cells a bit
	mov r0,#3
	bcs 5f
	ldr r2,=VRAM_chr		@tiles: two a bit
	mov r0,#31
5:	orr r5,r0
	add r5,#1
	bl lz_via_r2
	cmp r5,r3
	blo 4b
	pop {r0}
	mov r12,r0
8:	pop {r0}
	cmp r4,#0
	bne 9b
	mov r6,r0
	b 9b
7:	ldr r2,=lz_cartram
	bl lz_via_r2
	b 8b
lz_via_r2:
	bx r2
	.align 2
	.ltorg
lz_run_end:

lz_pops:	@168A: 16 bytes from the stack to HL, B times: tiles, in the VBlank. r2 = SP
	lsr r1,r7,#27			@to $8000-$97FF, a tile's first byte
	sub r1,#0x10
	cmp r1,#2
	bhi lz_no_
	lsl r1,r7,#12
	lsr r1,r1,#28
	bne lz_no_
	lsr r1,r2,#29			@from $4000-$7FFF, $C000-$DFFF
	cmp r1,#6
	beq 1f
	lsr r1,r1,#1
	cmp r1,#1
	bne lz_no_
1:	lsl r1,r2,#4			@neither near a page's end
	lsr r1,r1,#26
	cmp r1,#63
	beq lz_no_
	lsl r1,r7,#4
	lsr r1,r1,#26
	cmp r1,#63
	beq lz_no_
	mov r12,r5			@BC
	bl lz_time
	mov r4,r5
	mov r5,r12
	cmp r4,#76
	blt lz_no_
	mov r3,r2
	bl lz_ptr
	mov r6,r3
	mov r9,r1
	mov r3,r7
	bl lz_ptr
	mov r7,r3
	mov r12,r1
	ldr r2,=lz_19
	str r2,[sp]
2:	sub r4,#76
	mov r1,#16
	bl lz_run
	mov r0,#1
	lsl r0,r0,#24
	sub r5,r5,r0
	lsr r1,r5,#24
	beq 3f
	cmp r4,#76
	bge 2b				@(three at most: not past a page's end)
	ldr r0,=0x168A			@(in the middle: back to here)
	b 4f
3:	add r4,#1
	ldr r0,=0x16B5
4:	ldr r3,[sp,#12]
	bl lz_dec
	lsr r2,r5,#16			@BC
	mov r5,r4
	mov r1,r9			@SP
	sub r4,r6,r1
	lsl r4,r4,#16
	str r4,[sp,#8]
	sub r6,#2			@DE and A: the last two bytes
	ldrb r4,[r6]
	ldrb r1,[r6,#1]
	lsl r6,r1,#8
	orr r6,r4
	lsl r6,r6,#16
	mov r4,r12
	sub r7,r7,r4
	lsl r7,r7,#16
	b lz_exit_2
lz_no_:	b lz_no
	.align 2
	.ltorg
	.arm
lz_cartram:	@r1 bytes from r6 (r4 further each time) to the GB's address r5, with the emulator's own writer
	stmfd sp!,{r12,lr}
	mov r3,r1
1:	ldrb r0,[r6],r4
	mov addy,r5
	and r1,r5,#0xF000
	adr_ r2,writemem_tbl
	adr lr,2f
	ldr pc,[r2,r1,lsr#10]
2:	add r5,r5,#1
	add r7,r7,#1
	subs r3,r3,#1
	bne 1b
	ldmfd sp!,{r12,lr}
	bx lr
	.popsection

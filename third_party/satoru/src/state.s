	.text
	global_func SaveIo
	global_func LoadIo
	global_func SaveSound
	global_func LoadSound
	global_func SaveRegs
	global_func LoadRegs
	global_func AfterLoadState

SaveRegs:
	stmfd sp!,{r3-r11,lr}
	mov r12,r0
	
	@AF, BC, DE, HL, SP, PC, Cycles
	ldr r10,=GLOBAL_PTR_BASE
	adr_ r2,cpuregs
	ldmia r2,{gb_flg-gb_pc,gb_sp}
	encodeFLG
	orr r0,r0,gb_a,lsr#16
	strh r0,[r12],#2
	mov r0,gb_bc,lsr#16
	strh r0,[r12],#2
	mov r0,gb_de,lsr#16
	strh r0,[r12],#2
	mov r0,gb_hl,lsr#16
	strh r0,[r12],#2
	mov r0,gb_sp,lsr#16
	strh r0,[r12],#2
	ldr_ r0,lastbank
	sub r0,gb_pc,r0
	strh r0,[r12],#2
	str cycles,[r12],#4
	ldmfd sp!,{r3-r11,lr}
	mov r0,#16
	bx lr
LoadRegs:
	stmfd sp!,{r3-r11,lr}
	mov r12,r0
	ldr r10,=GLOBAL_PTR_BASE
	@AF, BC, DE, HL, SP, PC, Cycles
	
	adr_ r2,cpuregs
	ldmia r2,{gb_flg-gb_pc,gb_sp}
	ldrb r0,[r12],#1
	decodeFLG
	ldrb r0,[r12],#1
	mov gb_a,r0,lsl#24
	ldrh r0,[r12],#2
	mov gb_bc,r0,lsl#16
	ldrh r0,[r12],#2
	mov gb_de,r0,lsl#16
	ldrh r0,[r12],#2
	mov gb_hl,r0,lsl#16
	ldrh r0,[r12],#2
	mov gb_sp,r0,lsl#16
	ldrh r0,[r12],#2
	mov gb_pc,r0
	ldr cycles,[r12],#4
	
	stmia r2,{gb_flg-gb_pc,gb_sp}
	ldmfd sp!,{r3-r11,lr}
	mov r0,#1
	bx lr

SaveIo:
	@r0 = address to write 256 bytes to
	stmfd sp!,{r3-r11,lr}
	
	ldr r10,=GLOBAL_PTR_BASE
	ldr_ cycles,cpuregs+0x14
	mov r3,r0
	@clear state to 00s
	mov r2,#0x80
	mov r1,#0
	bl memset32_
	
	ldrb_ r0,joy0serial		@FF00: joy0_R would look at the game's next instructions, for more reads of it
	strb r0,[r3]
	mov r4,#1
0:
	mov r0,#0
	mov r2,r4
	bl IO_High_R
	strb r0,[r3,r4]
	add r4,r4,#1
	cmp r4,#0x100
	blt 0b
	
	@write-only sound registers
	ldrb_ r0,sound_shadow+0
	strb r0,[r3,#0x11]
	ldrb_ r0,sound_shadow+1
	strb r0,[r3,#0x13]
	ldrb_ r0,sound_shadow+2
	strb r0,[r3,#0x14]

	ldrb_ r0,sound_shadow+3
	strb r0,[r3,#0x16]
	ldrb_ r0,sound_shadow+4
	strb r0,[r3,#0x18]
	ldrb_ r0,sound_shadow+5
	strb r0,[r3,#0x19]

	ldrb_ r0,sound_shadow+6
	strb r0,[r3,#0x1B]
	ldrb_ r0,sound_shadow+7
	strb r0,[r3,#0x1D]
	ldrb_ r0,sound_shadow+8
	strb r0,[r3,#0x1E]
	
	
	ldmfd sp!,{r3-r11,lr}
	mov r0,#0x100
	bx lr
	
	
@void SaveSound(u8 *io), void LoadSound(u8 *io) (ui.c greeting): the game's sound registers, FF10-FF3F, to io[$10-$3F] and
@back, as SaveIo and LoadIo do it for a state. r0 = io
SaveSound:
	stmfd sp!,{r3-r11,lr}
	ldr r10,=GLOBAL_PTR_BASE
	ldr_ cycles,cpuregs+0x14
	mov r3,r0
	mov r4,#0x10
0:	mov r0,#0
	mov r2,r4
	bl IO_High_R
	strb r0,[r3,r4]
	add r4,r4,#1
	cmp r4,#0x40
	blt 0b
	ldrb_ r0,sound_shadow+0		@write-only
	strb r0,[r3,#0x11]
	ldrb_ r0,sound_shadow+1
	strb r0,[r3,#0x13]
	ldrb_ r0,sound_shadow+2
	strb r0,[r3,#0x14]
	ldrb_ r0,sound_shadow+3
	strb r0,[r3,#0x16]
	ldrb_ r0,sound_shadow+4
	strb r0,[r3,#0x18]
	ldrb_ r0,sound_shadow+5
	strb r0,[r3,#0x19]
	ldrb_ r0,sound_shadow+6
	strb r0,[r3,#0x1B]
	ldrb_ r0,sound_shadow+7
	strb r0,[r3,#0x1D]
	ldrb_ r0,sound_shadow+8
	strb r0,[r3,#0x1E]
	ldmfd sp!,{r3-r11,lr}
	bx lr
LoadSound:
	stmfd sp!,{r3-r11,lr}
	ldr r10,=GLOBAL_PTR_BASE
	ldr_ cycles,cpuregs+0x14
	mov r3,r0
	mov r0,#0
	mov r2,#0x26
	bl_long IO_High_W
	ldrb r0,[r3,#0x26]
	mov r2,#0x26
	bl_long IO_High_W
	mov r4,#0x30
1:	ldrb r0,[r3,r4]
	mov r2,r4
	bl_long IO_High_W
	add r4,r4,#1
	cmp r4,#0x40
	blt 1b
	ldrb r1,[r3,#0x26]		@the channels that played start again, but for those whose envelope falls (LoadIo)
	add r2,r3,#0x14
	mov r4,#4
3:	ldrb r0,[r2]
	movs r1,r1,lsr#1
	biccc r0,r0,#0x80
	bcc 4f
	cmp r4,#2
	ldrneb r5,[r2,#-2]
	tstne r5,#7
	eorne r5,r5,#8
	tstne r5,#8
	orreq r0,r0,#0x80
4:	strb r0,[r2],#5
	subs r4,r4,#1
	bne 3b
	mov r4,#0x10
0:	ldrb r0,[r3,r4]
	mov r2,r4
	bl_long IO_High_W
	add r4,r4,#1
	cmp r4,#0x30
	blt 0b
	ldmfd sp!,{r3-r11,lr}
	bx lr
	.ltorg

LoadIo:
	@TODO: write this
	@r0 = address to read 256 bytes from
	stmfd sp!,{r3-r11,lr}
	ldr r10,=GLOBAL_PTR_BASE
	ldr_ cycles,cpuregs+0x14
	mov r3,r0
	@joystick, serial port
	ldrb r0,[r3,#0x00]
	strb_ r0,joy0serial
	ldrb r0,[r3,#0x02]
	strb_ r0,stctrl
	@divider, timer, interrupt flags
	ldrb r0,[r3,#0x04]
	strb_ r0,dividereg+3
	
	@timer flags, interrupt flags, sound registers...
	mov r0,#0x05
	
	ldrb r0,[r3,#0x05]
	strb_ r0,timercounter+3
	ldrb r0,[r3,#0x06]
	strb_ r0,timermodulo
	ldrb r0,[r3,#0x07]
	strb_ r0,timerctrl
	ldrb r0,[r3,#0x0F]
	strb_ r0,gb_if
	
	@write IO registers 10-3F directly, NR52 first: with the sound off now the GBA would not take
	@the others, and a state saved with it on came back silent. Off before that: channel 3 takes
	@its wave (30-3F, next) only while it does not play
	mov r0,#0
	mov r2,#0x26
	bl_long IO_High_W
	ldrb r0,[r3,#0x26]
	mov r2,#0x26
	bl_long IO_High_W
	ldr r0,[r3,#0x30]		@(all the same: no sound, a state up to v1.20 had the wave of the bank
	ldr r1,[r3,#0x34]		@not played, mostly empty. The one there is the better guess)
	ldr r2,[r3,#0x38]
	ldr r4,[r3,#0x3C]
	cmp r0,r1
	cmpeq r0,r2
	cmpeq r0,r4
	cmpeq r0,r0,ror#8
	beq 2f
	mov r4,#0x30
1:	ldrb r0,[r3,r4]
	mov r2,r4
	bl_long IO_High_W
	add r4,r4,#1
	cmp r4,#0x40
	blt 1b
2:
	ldrb r1,[r3,#0x26]		@the channels off, those that played have to start again, whatever the
	add r2,r3,#0x14			@game wrote last to their NRx4 (Aladdin, Turok 2 and Ultimate Surfing start
	mov r4,#4			@channel 3 once and then only change its frequency: silent). Not
3:	ldrb r0,[r2]			@one whose envelope falls: NR52 has it as playing long after it is silent
	movs r1,r1,lsr#1		@(Star Hawk), and its note would be heard from the start. And a note that
	biccc r0,r0,#0x80		@was over is not heard again
	bcc 4f
	cmp r4,#2			@channel 3: no envelope
	ldrneb r5,[r2,#-2]
	tstne r5,#7
	eorne r5,r5,#8			@(rising: it stays at the top)
	tstne r5,#8
	orreq r0,r0,#0x80
4:	strb r0,[r2],#5
	subs r4,r4,#1
	bne 3b

	mov r4,#0x10
0:
	ldrb r0,[r3,r4]
	@set Initial flag on all sound registers
@	cmp r4,#0x14
@	cmpne r4,#0x19
@	cmpne r4,#0x1E
@	cmpne r4,#0x23
@	orreq r0,r0,#0x80
	mov r2,r4
	bl_long IO_High_W
	add r4,r4,#1
	cmp r4,#0x30
	blt 0b
	
	@lcd control, lcd status, scrolling
	ldrb r0,[r3,#0x40]
	strb_ r0,lcdctrl
	mov r1,r0
	bl_long FF40W_entry
	ldrb r0,[r3,#0x40]		@STAT reads as FF40_W_onoff sets them up, which the above skips: with
	tst r0,#0x80			@the LCD of the running game off at this moment STAT stayed in mode 0
	ldreq r1,=FF41_R_lcdoff		@(Millipede's title screen had the wrong picture from line 96)
	beq 1f
	ldrb_ r1,lcdhack
	cmp r1,#0
	ldreq r1,=FF41_R
	ldrne r1,=FF41_R_hack
1:	str_ r1,FF41_R_function
	ldr r0,=FF41_R_ptr
	str r1,[r0]
	ldrb r0,[r3,#0x41]
	ldr r1,=lcdstat
	strb r0,[r1]
	bl_long FF41_W
	ldrb r0,[r3,#0x42]
	bl_long FF42W_entry
	ldrb r0,[r3,#0x43]
	bl_long FF43W_entry
	
	@ignore FF44 (scanline number)
	
	@line compare
	ldrb r0,[r3,#0x45]
	bl_long FF45_W
	
	@ignore FF46 (sprite DMA transfer)
	
	@gb palettes, windows
	ldrb r0,[r3,#0x47]
	bl_long FF47_W_
	ldrb r0,[r3,#0x48]
	bl_long FF48_W_
	ldrb r0,[r3,#0x49]
	bl_long FF49_W_
	ldrb r0,[r3,#0x4A]
	bl_long FF4A_W_
	ldrb r0,[r3,#0x4B]
	bl_long FF4B_W_
	
	@double speed
	ldrb r0,[r3,#0x4D]
	ldrb_ r1,gbcmode		@a DMG game's state holds $FF for the CGB-only registers:
	cmp r1,#0			@as written, they gave it double speed and a CGB WRAM bank
	moveq r0,#0			@at $D000 (Tamagotchi 3 restarted after a quick load)
	strb_ r0,doublespeed
	bl updatespeed
	ldrb_ r0,gbcmode
	cmp r0,#0
	beq 1f
	
	@vram bank
	ldrb r0,[r3,#0x4F]
	bl_long FF4F_W
	
	@HDMA
	ldrb r0,[r3,#0x51]
	bl_long FF51_W
	ldrb r0,[r3,#0x52]
	bl_long FF52_W
	ldrb r0,[r3,#0x53]
	bl_long FF53_W
	ldrb r0,[r3,#0x54]
	bl_long FF54_W
	
	@palette index
	ldrb r0,[r3,#0x68]
	bl_long FF68_W
	ldrb r0,[r3,#0x6A]
	bl_long FF6A_W
	
	@ram bank
	ldrb r0,[r3,#0x70]
	bl_long _FF70W
1:
	
	@HRAM and IE
	mov r4,#0x80
0:
	ldrb r0,[r3,r4]
	mov r2,r4
	bl_long IO_High_W
	add r4,r4,#1
	cmp r4,#0x100
	blt 0b

	@FF0F once more: STAT and LYC were written as a game writes them, and that may raise the STAT interrupt (an old
	@Game Boy does at any write to STAT). The game had none there: Spirou had the bank of its handler not mapped then,
	@and hung
	ldrb r0,[r3,#0x0F]
	strb_ r0,gb_if
	ldr_ r0,nexttimeout		@That write also took 1,024 cycles for a look at the interrupts (timeout.s
	ldr r1,=no_more_irq_hack	@immediate_check_irq_2); LoadRegs sets the cycles anew, so they are not given back
	cmp r0,r1
	ldreq_ r0,nexttimeout_alt
	streq_ r0,nexttimeout
	
	ldmfd sp!,{r3-r11,lr}
	mov r0,#1
	bx lr

AfterLoadState:
	stmfd sp!,{r3-r11,lr}
	ldr r10,=GLOBAL_PTR_BASE
	@AF, BC, DE, HL, SP, PC, Cycles
	adr_ r2,cpuregs
	ldmia r2,{gb_flg-gb_pc,gb_sp}
	
	mov r0,#0
	str_ r0,lastbank
	
	@make VRAM all dirty
	mov r1,#0xFFFFFFFF
	ldr r0,=DIRTY_TILE_BITS
	mov r2,#48
	bl memset32_
	ldr r0,=dirty_map_words
	mov r2,#64
	bl memset32_

	@clear all VRAM packets (Shantae)
	mov r1,#0
	ldr r0,=vram_packets_incoming
	mov r2,#192
	bl memset32_
	ldr r0,=vram_packets_registered_bank0
	mov r2,#192
	bl memset32_
	ldr r0,=vram_packets_registered_bank1
	mov r2,#192
	bl memset32_
	ldr r0,=vram_packets_dirty
	mov r2,#196
	bl memset32_
	
	@load banks
	ldr_ r0,bank0
	bl_long map0123_
	ldr_ r0,bank1
	bl_long map4567_any	@(banks over 255 too)
	@ram enable/ram bank
	bl_long RamSelect
	ldrb_ r0,cartflags
	tst r0,#MBC_TIL
	blne_long MBC7restore	@MBC7: its registers, not cart RAM
	ldr_ r0,rombase
	ldrb r0,[r0,#0x147]
	cmp r0,#0x20			@MBC6: its two ROM and two RAM windows
	bleq_long mbc6_restore
	bl_long tama5_afterload	@(TAMA5: its own $A000-$BFFF handlers)
	ldr_ r0,writemem_tbl
	ldr r1,=sachen_W0
	cmp r0,r1
	bleq_long sachen_restore	@Sachen: bank 0 back into the VRAM copy, unscrambled
	ldr_ r0,writemem_tbl
	ldr r1,=nt_W0
	cmp r0,r1
	bleq_long nt_restore		@NT "new" carts: their 8KB banks
	
	adr_ r2,cpuregs
	stmia r2,{gb_flg-gb_pc,gb_sp}
	
	ldr r0,=OPL_STATE		@the state read may lie where the OBJ palettes' rows are (lcd.s
	mov r1,#0			@opl_state: a large one, Test Drive Le Mans'): no entries, no
	str r1,[r0,#4]			@rows, before the two below look at them (cleanup_ewram clears
					@the rest afterwards)
	bl_long sgb_after_load		@the state's SGB colours
	bl_long copy_gbc_palette
	bl_long transfer_palette
	bl_long display_sprites
	@these destroy r10
	bl_long render_dirty_tiles
	mov r4,#0			@(the rows in dirty_map_words)
	bl_long render_dirty_bg
	ldr r1,=bd_state		@(rows changed that bd_look has not seen, lcd.s)
	mov r0,#0
	str r0,[r1]
	
	ldmfd sp!,{r3-r11,lr}
	bx lr

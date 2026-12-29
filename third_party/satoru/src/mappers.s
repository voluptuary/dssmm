 .section .iwram.2, "ax", %progbits

@	#include "equates.h"
@	#include "memory.h"
@	#include "lcd.h"
@	#include "cart.h"
@	#include "io.h"

 .if RUMBLE
	@IMPORT DoRumble
 .endif
	global_func mbc0init
	global_func mbc1init
	global_func mbc2init
	global_func mbc3init
	global_func mbc4init
	global_func mbc5init
	global_func mbc6init
	global_func mbc6_restore
	global_func mbc7init
	global_func mmm01init
	global_func huc1init
	global_func huc3init
	global_func RamSelect
	.pushsection .text	@cart RAM enable is rare: kept out of IWRAM, which is full
 .if RUMBLE && RUMBLE_GPIO_BUILD
@----------------------------------------------------------------------------
RumbleGpio:	@r0=MBC5 rumble bit: rumble carts drive GPIO pin 3 with it, as GBA rumble carts do
@----------------------------------------------------------------------------
	ldrb_ r1,cartflags
	tst r1,#MBC_RUM
	beq RamSelect
	ldr r1,=0x080000c4
	mov r2,#8
	strh r2,[r1,#2]			@pin 3 output first, as reading the clock changes the directions
	strh r0,[r1]			@pin 3 = motor, the clock's pins low (idle)
	b RamSelect
 .endif
@----------------------------------------------------------------------------
RamSelect:
@----------------------------------------------------------------------------
	ldrb_ r0,mapperdata+2	@ram enable
@----------------------------------------------------------------------------
RamEnable:
@----------------------------------------------------------------------------
	ldr_ r2,frame			@(for the menu: sram.c ui_key)
	strb_ r2,sram_used
	ldrb_ r1,mapperdata+2
	eor r1,r1,r0
	tst r1,#0x0F
	strneb_ r2,sram_toggled
	eor r1,r1,r0
	strb_ r0,mapperdata+2
	and r0,r0,#0x0F
	cmp r0,#0x0A
	beq 1f
	@Auto save: RAM disabled after a 32KB game wrote to its cart RAM while it is not
	@written through to GBA SRAM (sram_W4 sets sram_dirty): pack it into the save
	@once it stays disabled for 20 frames (frame_work in timeout.s). Only when it was
	@enabled: a game that keeps writing the disable, or selects a RAM bank while it is
	@disabled (RamSelect: Pocket Family GB2, every 20 frames), would start the count
	@anew each time and never be saved
	and r1,r1,#0x0F
	cmp r1,#0x0A
	bne 1f
	ldrb_ r1,sram_dirty
	movs r1,r1
	movne r1,#20
	strneb_ r1,autosave_wait
1:	cmp r0,#0x0A
	ldrne r1,=empty_W
	ldreq_ r1,sramwptr
	str_ r1,writemem_tbl+40
	str_ r1,writemem_tbl+44
	ldrne r1,=empty_R
	ldreq r1,=mem_RA0
	str_ r1,readmem_tbl_-40
	str_ r1,readmem_tbl_-44
	ldrb_ r0,mapperdata+4		@rambank
	b_long mapAB_
	.popsection

	.pushsection .text
@----------------------------------------------------------------------------
mbc0init:
@----------------------------------------------------------------------------
	.word void,void,void,void
	mov pc,lr

@mapperdata for mbc1:
@0	low 5 bits of rom bank number (00-1F), 00 becomes 01.
@1	high 2 bits of rom bank number
@2	sram enabled (0A if enabled)
@3	rom/ram bankswitch mode (0 for rom, 1 for ram)
@4	sram bank
@5	2 bits for either rom bank or sram bank
@6	1 on MBC1M multicarts: BANK2 is wired to bank bits 4-5 and BANK1 uses only 4 bits

@----------------------------------------------------------------------------
mbc1init:
@----------------------------------------------------------------------------
	.word RamEnable,MBC1map0,MBC1map1,MBC1mode

	ldr r0,=empty_W					@ Disable RAM = $00
	str_ r0,writemem_tbl+40
	str_ r0,writemem_tbl+44
	ldr r0,=empty_R					@ disabled RAM reads as $FF
	str_ r0,readmem_tbl_-40
	str_ r0,readmem_tbl_-44

	@MBC1M multicart: an 8Mbit ROM whose bank $10 starts with the Nintendo logo again.
	@Its handlers live here in ROM rather than IWRAM, which has no room to spare.
	ldr r1,=INSTANT_PAGES
	ldr r0,[r1]			@bank 0
	ldrb r2,[r0,#0x148]
	cmp r2,#5
	bne 0f
	ldr r1,[r1,#0x10*4]		@bank $10
	ldr r2,[r0,#0x104]
	ldr r3,[r1,#0x104]
	cmp r2,r3
	ldreq r2,[r0,#0x110]
	ldreq r3,[r1,#0x110]
	cmpeq r2,r3
	ldreq r2,[r0,#0x120]
	ldreq r3,[r1,#0x120]
	cmpeq r2,r3
	bne 0f
	mov r2,#1
	strb_ r2,mapperdata+6
	ldr r0,=MBC1Mmap0
	str_ r0,writemem_tbl+8		@$2000-$3FFF
	str_ r0,writemem_tbl+12
0:
	mov pc,lr
@----------------------------------------------------------------------------
MBC1Mmap0:	@MBC1M BANK1 write
@----------------------------------------------------------------------------
	ands r0,r0,#0x1f
	moveq r0,#1
	strb_ r0,mapperdata
@----------------------------------------------------------------------------
MBC1Mmap4567:	@MBC1M $4000-$7FFF bank: BANK1 bits 0-3, BANK2 as bits 4-5
@----------------------------------------------------------------------------
	ldrb_ r0,mapperdata
	cmp r0,#0
	moveq r0,#1			@BANK1 not written yet
	and r0,r0,#0x0F
	ldrb_ r1,mapperdata+1
	orr r0,r0,r1,lsl#4
	b_long map4567_
	
	.popsection
@----------------------------------------------------------------------------
MBC1map0:
@----------------------------------------------------------------------------
	ands r0,r0,#0x1f
    moveq r0,#1
	strb_ r0,mapperdata
	ldrb_ r1,mapperdata+1
	orr r0,r0,r1,lsl#5
    tst r0,#0x1f  @ r0 = rom bank.  If lower 5 bits = 0s
    addeq r0,r0,#1  @ Add 1
	b map4567_
	
	.pushsection .text
@----------------------------------------------------------------------------
MBC1map1:
@----------------------------------------------------------------------------
	and r0,r0,#0x03
	ldrb_ r1,mapperdata+5		@the same BANK2 again changes no mapping (Yu-Gi-Oh! Duel
	cmp r0,r1				@Monsters writes it in each of its ~66 timer interrupts a frame)
	moveq pc,lr
	strb_ r0,mapperdata+5		@Ram/Rom bank select.
	ldrb_ r0,mapperdata+3
@----------------------------------------------------------------------------
MBC1mode:
@----------------------------------------------------------------------------
	strb_ r0,mapperdata+3
	ldrb_ r1,mapperdata+5
	strb_ r1,mapperdata+1		@BANK2 is bits 5-6 of the $4000-$7FFF bank in both modes
	tst r0,#1
	moveq r1,#0
	strb_ r1,mapperdata+4		@mode 1: BANK2 also selects the RAM bank...
	str lr,[sp,#-4]!
	ldrb_ r2,mapperdata+6
	cmp r2,#0
	moveq r0,r1,lsl#5
	movne r0,r1,lsl#4		@MBC1M
	bl map0123_			@...and the $0000-$3FFF bank (masked to 0 on carts up to 512kB)

	ldrb_ r2,mapperdata+6
	cmp r2,#0
	beq 1f
	bl MBC1Mmap4567			@(clobbers flags)
	ldr lr,[sp],#4
	b RamSelect
1:
	ldrb_ r0,mapperdata
	ldrb_ r1,mapperdata+1
	orr r0,r0,r1,lsl#5
    tst r0,#0x1f  @ r0 = rom bank.  If lower 5 bits = 0s (BANK1 not written yet)
    addeq r0,r0,#1  @ Add 1
	bl map4567_
	ldr lr,[sp],#4
	b RamSelect

@----------------------------------------------------------------------------
mbc2init:
@----------------------------------------------------------------------------
	.word MBC2map,MBC2map,void,void

	ldr r0,=empty_W					@ Disable RAM = $00
	str_ r0,writemem_tbl+40
	str_ r0,writemem_tbl+44
	ldr r0,=empty_R					@ disabled RAM reads as $FF
	str_ r0,readmem_tbl_-40
	str_ r0,readmem_tbl_-44

	mov pc,lr
	.popsection
@----------------------------------------------------------------------------
MBC2map:	@$0000-$3FFF: address bit 8 clear = RAM enable, set = ROM bank
@----------------------------------------------------------------------------
	tst addy,#0x0100
	beq_long MBC2RamEnable
	ands r0,r0,#0xf
	moveq r0,#1
	b map4567_
	.pushsection .text
@----------------------------------------------------------------------------
MBC2RamEnable:	@like RamEnable, but with MBC2's 512 x 4-bit RAM handlers
@----------------------------------------------------------------------------
	ldr_ r2,frame
	strb_ r2,sram_used
	ldrb_ r1,mapperdata+2
	eor r1,r1,r0
	tst r1,#0x0F
	strneb_ r2,sram_toggled
	strb_ r0,mapperdata+2
	and r0,r0,#0x0F
	cmp r0,#0x0A
	ldrne r1,=empty_W
	ldreq r1,=MBC2_RAM_W
	str_ r1,writemem_tbl+40
	str_ r1,writemem_tbl+44
	ldrne r1,=empty_R
	ldreq r1,=MBC2_RAM_R
	str_ r1,readmem_tbl_-40
	str_ r1,readmem_tbl_-44
	mov pc,lr
@----------------------------------------------------------------------------
MBC2_RAM_R:	@512 cells repeat across $A000-$BFFF; the upper nibble reads as 1s
@----------------------------------------------------------------------------
	ldr_ r1,memmap_tbl+40
	bic r2,addy,#0x1E00
	ldrb r0,[r1,r2]
	orr r0,r0,#0xF0
	mov pc,lr
@----------------------------------------------------------------------------
MBC2_RAM_W:	@fold the address into the 512 cells, then the normal SRAM write
@----------------------------------------------------------------------------
	bic addy,addy,#0x1E00
	ldr_ pc,sramwptr

@----------------------------------------------------------------------------
mbc3init:
@----------------------------------------------------------------------------
	.word mbc3ramenable,map4567_,mbc3bank,mbc3latchtime

	ldr r0,=empty_W					@ Disable RAM = $00
	str_ r0,writemem_tbl+40
	str_ r0,writemem_tbl+44
	ldr r0,=empty_R					@ disabled RAM reads as $FF
	str_ r0,readmem_tbl_-40
	str_ r0,readmem_tbl_-44

	stmfd sp!,{r3,r12,lr}		@the clock (rtc.c), from the GBA cart's clock if it has one
	ldr r0,=rtc_present
	mov lr,pc
	bx r0
	movs r0,r0
	beq 0f
	bl_long gettime			@-> mapperdata+24: date, time (BCD)
	ldr r1,=mapperdata+24
	add r0,globalptr,r1
0:	ldr_ r1,frame
	ldr r2,=rtc_init
	mov lr,pc
	bx r2
	ldrb_ r0,cartflags		@MBC30 (64KB cart RAM) on its own: its cart RAM is GBA SRAM
	ldr r1,=mbc30_raw_select	@(sram.c)
	mov lr,pc
	bx r1
	cmp r0,#0
	ldrne r0,=sram_W		@write the mapped byte only (sram_W2 would copy it into GBA SRAM)
	strne_ r0,sramwptr
	ldmfd sp!,{r3,r12,lr}
	mov pc,lr
@----------------------------------------------------------------------------
mbc30_map:	@MBC30 on its own (sram.c mbc30_raw): cart RAM bank 0-7 is GBA SRAM $0000 + bank * 8KB
@----------------------------------------------------------------------------
	ldr r0,=mbc30_raw
	ldrb r0,[r0]
	cmp r0,#0
	beq 3f
	ldrb_ r0,mapperdata+4
	and r0,r0,#7
	mov r1,#0x0E000000
	sub r1,r1,#0xA000
	add r1,r1,r0,lsl#13
	str_ r1,memmap_tbl+40
	str_ r1,code_tbl+40
	str_ r1,memmap_tbl+44
	str_ r1,code_tbl+44
	ldr pc,=flush
3:	@not on its own (a compilation, 32KB of GBA SRAM, another game's saves there): Satoru keeps
	@32KB of cart RAM, banks 0-3, where the game has its save and its boxes. Of banks 4 and 5
	@it keeps what Pokemon Crystal (J) has there (bank 4 $A000-$A03F and $A600-$A60F: the
	@player's gender among it; bank 5 $A000-$A10F), in a part of bank 3 the game leaves alone
	@($AFE0-$B13F, between the last box and the save's copy). The rest of banks 4-7 (the
	@Mobile Adapter's data) reads $FF and takes no writes, instead of mirroring banks 0-3
	ldrb_ r0,mapperdata+4
	tst r0,#4
	moveq pc,lr
	ldr r1,=INSTANT_PAGES
	ldr r1,[r1]
	ldrb r1,[r1,#0x149]
	cmp r1,#5
	movne pc,lr
	ldrb_ r1,mapperdata+2
	and r1,r1,#0x0F
	cmp r1,#0x0A
	movne pc,lr			@cart RAM is off: RamEnable has set that
	tst r0,#2
	bne 4f
	ldr_ r1,memmap_tbl+40		@bank 4 or 5: map bank 3 (mapAB_ mapped bank 0 or 1)
	and r0,r0,#1
	sub r1,r1,r0,lsl#13
	add r1,r1,#0x6000
	str_ r1,memmap_tbl+40
	str_ r1,code_tbl+40
	str_ r1,memmap_tbl+44
	str_ r1,code_tbl+44
	ldr r1,=mbc30_hi_W
	str_ r1,writemem_tbl+40
	str_ r1,writemem_tbl+44
	ldr r1,=mbc30_hi_R
	str_ r1,readmem_tbl_-40
	str_ r1,readmem_tbl_-44
	ldr pc,=flush
4:	ldr r1,=empty_W
	str_ r1,writemem_tbl+40
	str_ r1,writemem_tbl+44
	ldr r1,=empty_R
	str_ r1,readmem_tbl_-40
	str_ r1,readmem_tbl_-44
	mov pc,lr
@----------------------------------------------------------------------------
mbc30_hi_R:	@$A000-$BFFF read, MBC30 bank 4 or 5 while Satoru keeps 32KB (mbc30_map)
@----------------------------------------------------------------------------
	ldrb_ r1,mapperdata+4
	sub r0,addy,#0xA000
	tst r1,#1
	bne 5f
	cmp r0,#0x40			@bank 4 $A000-$A03F -> $AFE0
	bcc 8f
	sub r0,r0,#0x600		@bank 4 $A600-$A60F -> $B020
	cmp r0,#0x10
	addcc r0,r0,#0x40
	bcc 8f
	b 9f
5:	cmp r0,#0x110			@bank 5 $A000-$A10F -> $B030
	addcc r0,r0,#0x50
	bcs 9f
8:	ldr_ r1,memmap_tbl+40
	add r1,r1,#0xAF00
	add r1,r1,#0xE0
	ldrb r0,[r1,r0]
	mov pc,lr
9:	mov r0,#0xFF
	mov pc,lr
@----------------------------------------------------------------------------
mbc30_hi_W:	@$A000-$BFFF write, the same: through the cart RAM writer, so that it is saved
@----------------------------------------------------------------------------
	stmfd sp!,{r2,addy,lr}
	ldrb_ r1,mapperdata+4
	sub r2,addy,#0xA000
	tst r1,#1
	bne 5f
	cmp r2,#0x40
	bcc 8f
	sub r2,r2,#0x600
	cmp r2,#0x10
	addcc r2,r2,#0x40
	bcc 8f
	b 9f
5:	cmp r2,#0x110
	addcc r2,r2,#0x50
	bcs 9f
8:	add addy,r2,#0xAF00
	add addy,addy,#0xE0
	mov lr,pc
	ldr_ pc,sramwptr
9:	ldmfd sp!,{r2,addy,lr}
	mov pc,lr
	.ltorg
@----------------------------------------------------------------------------
mbc3ramenable:	@$0000-$1FFF: cart RAM and clock on/off
@----------------------------------------------------------------------------
	stmfd sp!,{lr}
	bl RamEnable
	ldmfd sp!,{lr}
	ldrb_ r0,mapperdata+4
	tst r0,#8
	bne mbc3rtcsel			@a clock register is selected: it, not cart RAM
	b mbc30_map
@----------------------------------------------------------------------------
mbc3latchtime:	@$6000-$7FFF: 0 then 1 latches the clock
@----------------------------------------------------------------------------
	ldrb_ r1,mapperdata+3
	strb_ r0,mapperdata+3
	eor r1,r1,r0
	and r1,r1,r0
	cmp r1,#1
	movne pc,lr
	mvn r0,#0			@latch
	b mbc3rtc_call
@----------------------------------------------------------------------------
mbc3bank:	@$4000-$5FFF: cart RAM bank 0-3, or clock register 8-C
@----------------------------------------------------------------------------
	strb_ r0,mapperdata+4
	tst r0,#8
	bne mbc3rtcsel
	stmfd sp!,{lr}
	bl RamSelect
	ldmfd sp!,{lr}
	b mbc30_map
mbc3rtcsel:	@r0 = 8-$F: the clock register, if cart RAM (and clock) is enabled
	ldrb_ r1,mapperdata+2
	and r1,r1,#0x0F
	cmp r1,#0x0A
	bne 1f
	cmp r0,#0x0C
	bhi 1f
	ldr r1,=mbc3rtc_W
	str_ r1,writemem_tbl+40
	str_ r1,writemem_tbl+44
	ldr r1,=mbc3rtc_R
	b 2f
1:	ldr r1,=empty_W
	str_ r1,writemem_tbl+40
	str_ r1,writemem_tbl+44
	ldr r1,=empty_R
2:	str_ r1,readmem_tbl_-40
	str_ r1,readmem_tbl_-44
	mov pc,lr
@----------------------------------------------------------------------------
mbc3rtc_R:	@$A000-$BFFF read, clock register selected: its latched value
@----------------------------------------------------------------------------
	ldrb_ r0,mapperdata+4
	sub r0,r0,#8
	ldr r1,=rtc_latched
	ldrb r0,[r1,r0]
	mov pc,lr
@----------------------------------------------------------------------------
mbc3rtc_W:	@$A000-$BFFF write, clock register selected: r0 = value
@----------------------------------------------------------------------------
	and r0,r0,#0xFF
	ldrb_ r1,mapperdata+4
	orr r0,r0,r1,lsl#8
	stmfd sp!,{lr}
	bl mbc3rtc_call
	ldmfd sp!,{lr}
	stmfd sp!,{r0-r3,r12,lr}	@keep the setting in the save: rtc_persist(the GBA cart clock now, or 0)
	ldr r0,=rtc_present
	mov lr,pc
	bx r0
	movs r0,r0
	beq 0f
	bl_long gettime
	ldr r1,=mapperdata+24
	add r0,globalptr,r1
0:	ldr r12,=rtc_persist		@rtc.c
	mov lr,pc
	bx r12
	ldmfd sp!,{r0-r3,r12,lr}
	mov pc,lr
mbc3rtc_call:	@rtc_access(frame, scanline | cycles a line << 8, cycles, r0: -1 latch / reg << 8 | value)
	stmfd sp!,{r0-r3,r12,lr}
	mov r3,r0
	ldr_ r0,frame
	ldr_ r1,cyclesperscanline
	mov r1,r1,lsr#4			@456, or 912 in double speed
	ldrb_ r2,scanline
	orr r1,r2,r1,lsl#8
	mov r2,cycles
	ldr r12,=rtc_access		@rtc.c
	mov lr,pc
	bx r12
	ldmfd sp!,{r0-r3,r12,lr}
	mov pc,lr
	.ltorg
	

@----------------------------------------------------------------------------
mbc5init:
@----------------------------------------------------------------------------
	.word RamEnable,MBC5map0,MBC5RAMB,void

	mov r0,#1			@ROM bank 1 at power on: a write to $3000 alone (bit 8) keeps it
	strb_ r0,mapperdata		@(Fort Boyard writes $3000 first: bank 0 there crashed it)
	ldr_ r1,rommask			@ROMs over 4MB (Densha de Go! 2, 8MB): banks 256 and up are not
	cmp r1,#0x400000		@in INSTANT_PAGES; bank writes go through map4567_any (ROM)
	ldrge r1,=MBC5map0_big
	strge_ r1,writemem_tbl+8
	strge_ r1,writemem_tbl+12
	ldr r0,=empty_W					@ Disable RAM = $00
	str_ r0,writemem_tbl+40
	str_ r0,writemem_tbl+44
	ldr r0,=empty_R					@ disabled RAM reads as $FF
	str_ r0,readmem_tbl_-40
	str_ r0,readmem_tbl_-44

	mov pc,lr
MBC5map0_big:	@MBC5map0 for ROMs over 4MB (mbc5init)
	tst addy,#0x1000
	andne r0,r0,#0x01
	strneb_ r0,mapperdata+1
	streqb_ r0,mapperdata
	ldr_ r0,mapperdata
map4567_any:	@map4567_ for any bank (also state load): INSTANT_PAGES has banks 0-255 only. Higher ones
	ldr_ r1,rommask			@(ROMs over 4MB) lie where the cart's ROM is linear, as bank 1 + (bank-1)*$4000
	and r0,r0,r1,lsr#14		@(Densha de Go! 2 loaded its landscape tiles from banks $132 and
	cmp r0,#0x100			@$18F, which read past the table: stripes in the driver's view)
	ldrlo pc,=map4567_
	str_ r0,bank1
	ldr r1,=INSTANT_PAGES
	ldr r1,[r1,#4]
	sub r0,r0,#2
	add r0,r1,r0,lsl#14
	str_ r0,memmap_tbl+16
	str_ r0,code_tbl+16
	str_ r0,memmap_tbl+20
	str_ r0,code_tbl+20
	str_ r0,memmap_tbl+24
	str_ r0,code_tbl+24
	str_ r0,memmap_tbl+28
	str_ r0,code_tbl+28
	ldr pc,=flush
	.ltorg
	.popsection
@----------------------------------------------------------------------------
MBC5map0:
@----------------------------------------------------------------------------
	tst addy,#0x1000
	andne r0,r0,#0x01
	strneb_ r0,mapperdata+1
	streqb_ r0,mapperdata
	ldr_ r0,mapperdata
	b map4567_
@----------------------------------------------------------------------------
MBC5RAMB:
@----------------------------------------------------------------------------
	strb_ r0,mapperdata+4
@	tst r0,#0x08		;rumble motor.
	and r0,r0,#0x8
 .if RUMBLE
	ldr r1,=DoRumble
	str r0,[r1]
 .if EZFLASH_DE_BUILD
	b_long ezode_ramb		@(IWRAM is full: all of it elsewhere, or .bss ends later than in the other builds)
	.pushsection .text
ezode_ramb:
	@Only rumble carts (cartflags & MBC_RUM, as in RumbleGpio above) may run
	@the DE sequence: bit 3 of a $4000-$5FFF write is the RAM-bank bit on
	@plain MBC5/HuC-3 carts and must not fire flashcart control writes (F5).
	ldrb_ r1,cartflags
	tst r1,#MBC_RUM
	beq_long RamSelect
	cmp r0,#0x8
 .if RUMBLE_GPIO_BUILD
	bne_long RumbleGpio
 .else
	bne_long RamSelect
 .endif
	stmfd sp!,{r1-r3,lr}
	bl_long ezode_rumble		@the Omega DE's rumble sequence
	ldmfd sp!,{r1-r3,lr}
 .if RUMBLE_GPIO_BUILD
	b_long RumbleGpio
 .else
	b_long RamSelect
 .endif
	.ltorg
	.popsection
	.pushsection .ewram,"ax",%progbits	@in EWRAM: not in ROM, as it addresses the cart, and not
ezode_rumble:				@in IWRAM: its 120 bytes there left the stack too short
					@(stackcheck.py on this build: -52 bytes while saving). r1-r3 = ?
	ldr 	r1,=0xD200
	ldr 	r2,=0x1500
	ldr 	r3,=0x9fe0000
	strh 	r1,[r3]
	ldr 	r3,=0x8000000
	strh  r2,[r3]
	ldr 	r3,=0x8020000
	strh 	r1,[r3]
	ldr 	r3,=0x8040000
	strh  r2,[r3]
	ldr 	r3,=0x9E20000
	mov 	r1,#0xF1
	strh  r1,[r3]
	ldr 	r3,=0x9FC0000
	strh  r2,[r3]
	
	mov		R2, #0x8000000
	add r2,#0x1000
	
	mov		r3,#2
	strh  r3,[r2]
	
set_off:
	mov		r3,#0
	strh  r3,[r2]
	bx lr
	.ltorg
	.popsection
 .endif
 .endif
 .if RUMBLE && RUMBLE_GPIO_BUILD
	b_long RumbleGpio
 .elseif !(RUMBLE && EZFLASH_DE_BUILD)
	b_long RamSelect
 .endif

	.pushsection .text
@----------------------------------------------------------------------------
mbc7init:	@MBC7 (Kirby Tilt 'n' Tumble, Command Master): MBC5-like ROM banking, a 2-axis
@----------------------------------------------------------------------------
	@accelerometer and a 93LC56/66 serial EEPROM at $A000-$AFFF (mbc7.c). The EEPROM is the
	@cart's battery save: it lives in XGB_SRAM (512 bytes, sramsize 5 as for MBC2) and is
	@written through sramwptr like cart RAM. mapperdata: see mbc7.c
	.word MBC7ramen,MBC7map,MBC7ramb,void

	ldr r0,=empty_W			@registers off until $0A to $0000 and $40 to $4000
	str_ r0,writemem_tbl+40
	str_ r0,writemem_tbl+44
	ldr r0,=empty_R
	str_ r0,readmem_tbl_-40
	str_ r0,readmem_tbl_-44
	ldrb_ r0,cartflags
	orr r0,r0,#MBC_TIL		@refreshNESjoypads: the D-pad also tilts (mbc7_joypad)
	strb_ r0,cartflags
	stmfd sp!,{r3,r12,lr}
	ldr r0,=INSTANT_PAGES
	ldr r0,[r0]			@bank 0: the header
	blx_long mbc7_reset
	ldmfd sp!,{r3,r12,lr}
	mov pc,lr
	.popsection
@----------------------------------------------------------------------------
MBC7map:
@----------------------------------------------------------------------------
	ands r0,r0,#0x7f
	moveq r0,#1
	strb_ r0,mapperdata
	b map4567_
	.pushsection .text
@----------------------------------------------------------------------------
MBC7ramen:	@$0000-$1FFF: $0A is half of the register enable, anything else clears both
@----------------------------------------------------------------------------
	ldrb_ r1,mapperdata+1
	cmp r0,#0x0A
	orreq r1,r1,#1
	movne r1,#0
	b MBC7select
@----------------------------------------------------------------------------
MBC7ramb:	@$4000-$5FFF: $40 is the other half
@----------------------------------------------------------------------------
	ldrb_ r1,mapperdata+1
	cmp r0,#0x40
	orreq r1,r1,#2
	bicne r1,r1,#2
MBC7select:
	strb_ r1,mapperdata+1
	cmp r1,#3
	ldreq r1,=MBC7_W
	ldrne r1,=empty_W
	str_ r1,writemem_tbl+40
	str_ r1,writemem_tbl+44
	ldreq r1,=MBC7_R
	ldrne r1,=empty_R
	str_ r1,readmem_tbl_-40
	str_ r1,readmem_tbl_-44
	mov pc,lr
@----------------------------------------------------------------------------
MBC7restore:	@after a state is loaded (AfterLoadState)
@----------------------------------------------------------------------------
	stmfd sp!,{r3,r12,lr}
	blx_long mbc7_restore		@the tilt sensor flag is this cart's (mbc7.c)
	ldmfd sp!,{r3,r12,lr}
	ldrb_ r1,mapperdata+1
	b MBC7select
@----------------------------------------------------------------------------
MBC7_R:	@$A000-$BFFF read, registers enabled: address bits 4-7 select the register
@----------------------------------------------------------------------------
	tst addy,#0x1000
	and r1,addy,#0xF0
	movne r1,#0xF0			@$B000-$BFFF: $FF
	subs r1,r1,#0x20
	bcc 1f				@$Ax0x, $Ax1x: $FF
	cmp r1,#0x30
	bls 2f				@$Ax2x-$Ax5x: the latched X lo, X hi, Y lo, Y hi
	cmp r1,#0x40
	moveq r0,#0			@$Ax6x
	moveq pc,lr
	cmp r1,#0x60
	ldreqb_ r0,mapperdata+2		@$Ax8x: EEPROM pins (DO in bit 0)
	moveq pc,lr
1:	mov r0,#0xFF
	mov pc,lr
2:	ldr r2,=mapperdata+20
	add r2,r2,r1,lsr#4
	ldrb r0,[globalptr,r2]
	mov pc,lr
@----------------------------------------------------------------------------
MBC7_W:	@$A000-$BFFF write, registers enabled: r0 = value
@----------------------------------------------------------------------------
	tst addy,#0x1000
	movne pc,lr
	and r1,addy,#0xF0
	cmp r1,#0x80
	cmpne r1,#0x10
	cmpne r1,#0x00
	movne pc,lr
	stmfd sp!,{r3-r5,addy,lr}
	and r0,r0,#0xFF
	ldr_ r2,XGBjoypad
	ldr_ r3,frame
	ldr_ r4,memmap_tbl+40
	add r4,r4,#0xA000		@the EEPROM: XGB_SRAM
	stmfd sp!,{r4}			@(fifth argument)
	blx_long mbc7_write		@(r0 value, r1 register, r2 GBA keys, r3 frame, eeprom)
	add sp,sp,#4
	movs r5,r0			@-1, or bytes changed << 16 | first byte
	bmi 9f
	mov r4,r5,lsl#16
	mov r4,r4,lsr#16		@first byte
	add r5,r4,r5,lsr#16		@end
3:	ldr_ r1,memmap_tbl+40
	add addy,r4,#0xA000
	ldrb r0,[r1,addy]
	mov lr,pc
	ldr_ pc,sramwptr		@XGB_SRAM and its live copy in GBA SRAM, as for cart RAM
	add r4,r4,#1
	cmp r4,r5
	bcc 3b
9:	ldmfd sp!,{r3-r5,addy,lr}
	mov pc,lr
@----------------------------------------------------------------------------
mbc7_joypad:	@from refreshNESjoypads with MBC_TIL: r0 = GB joypad state
@----------------------------------------------------------------------------
	@The D-pad tilts the cart (mbc7.c) and is hidden from the game, except while R is held
	@(no screen mode keys here: ui.c display_hotkey); in Command Master (mapperdata+10 bit 0) the other way round
	ldr_ r1,XGBjoypad
	ands r1,r1,#0x100
	movne r1,#1
	ldrb_ r2,mapperdata+10
	tst r2,#2			@a real tilt sensor (EverDrive GBA Pro): the D-pad is the game's
	bne 1f
	and r2,r2,#1
	cmp r1,r2
	biceq r0,r0,#0xF0
1:	str_ r0,joy0state
	bx lr
	.ltorg
	.popsection

	.pushsection .text
@----------------------------------------------------------------------------
huc1init:
@----------------------------------------------------------------------------
	.word HUC1ramenable,HUC1map0,HUC1ramb,void

	ldr r0,=empty_W					@ Disable RAM = $00
	str_ r0,writemem_tbl+40
	str_ r0,writemem_tbl+44
	ldr r0,=empty_R					@ disabled RAM reads as $FF
	str_ r0,readmem_tbl_-40
	str_ r0,readmem_tbl_-44

	mov pc,lr
@----------------------------------------------------------------------------
HUC1ramenable:	@$0000-$1FFF: $0E selects the infrared port, anything else cart RAM
@----------------------------------------------------------------------------
	cmp r0,#0x0E
	beq RamEnable
	and r1,r0,#0x0F
	mov r0,#0x0A
	cmp r1,#0x0A
	ldrne r1,=autosave_early
	ldrneb r1,[r1]
	cmpne r1,#0
	beq RamEnable
	@Pokemon Card GB switches it off after each access all the same, as the European version does with its MBC5, and
	@says as soon that it is saved. It stays on, but the count for the auto save starts as in RamEnable. (The other
	@games on this cart: sram.c auto_save_check. $1A: timeout.s frame_work_save)
	mov r0,#0x1A
	ldrb_ r1,mapperdata+2
	cmp r1,#0x0A
	bne RamEnable
	ldrb_ r1,sram_dirty
	cmp r1,#0
	movne r1,#20
	strneb_ r1,autosave_wait
	b RamEnable
@----------------------------------------------------------------------------
HUC1ramb:	@$4000-$5FFF: cart RAM bank only (not MBC1's upper ROM bank bits)
@----------------------------------------------------------------------------
	strb_ r0,mapperdata+4
	b RamSelect
	.popsection
@----------------------------------------------------------------------------
HUC1map0:
@----------------------------------------------------------------------------
	ands r0,r0,#0x3f
	moveq r0,#1
	strb_ r0,mapperdata
@	ldrb r1,mapperdata+1
@	orr r0,r0,r1,lsl#5
	b map4567_

	.pushsection .text
@----------------------------------------------------------------------------
huc3init:
@----------------------------------------------------------------------------
	.word huc3mode,map4567_,huc3rambank,void

	ldr r0,=empty_W					@ Disable RAM = $00
	str_ r0,writemem_tbl+40
	str_ r0,writemem_tbl+44
	ldr r0,=empty_R					@ disabled RAM reads as $FF
	str_ r0,readmem_tbl_-40
	str_ r0,readmem_tbl_-44
	mov r0,#0
	strb_ r0,mapperdata+5			@HuC-3 mode
	stmfd sp!,{r3,lr}
	blx_long huc3_reset
	ldmfd sp!,{r3,lr}
	mov pc,lr

huc3mode:	@$0000-$1FFF: $0A cart RAM, $00 cart RAM read-only, $0B-$0D the clock port (huc3.c)
	strb_ r0,mapperdata+5
	cmp r0,#0x0A
	beq RamEnable
	stmfd sp!,{r3,lr}		@the other modes: cart RAM off for writing, as RamEnable notes
	ldrb_ r3,autosave_wait		@it (mapperdata+2), which starts the auto save of a 32KB game
	bl RamEnable			@that is not written through. Robopon and Pocket Family leave
	cmp r3,#0			@cart RAM by these modes only: on 32KB of GBA SRAM what they
	strneb_ r3,autosave_wait	@saved was lost at power-off. A count that runs goes on:
	ldmfd sp!,{r3,lr}		@Robopon goes to the clock's modes and back in every frame,
	ldrb_ r0,mapperdata+5		@and frame_work saves with cart RAM on for a HuC-3 cart
huc3mode_set:	@r0 = the mode
	ldr r1,=empty_W
	ldr r2,=empty_R
	cmp r0,#0x00
	ldreq r2,=mem_RA0
	sub r0,r0,#0x0B
	cmp r0,#2
	ldrls r1,=huc3_W
	ldrls r2,=huc3_R
	str_ r1,writemem_tbl+40
	str_ r1,writemem_tbl+44
	str_ r2,readmem_tbl_-40
	str_ r2,readmem_tbl_-44
	mov pc,lr

huc3rambank:	@$4000-$5FFF: the cart RAM bank. RamSelect sets the handlers of cart RAM on or off;
	@in mode $00 the bank read $FF from then on and in $0B-$0D the clock port was gone
	strb_ r0,mapperdata+4
	stmfd sp!,{lr}
	bl RamSelect
	ldmfd sp!,{lr}
	ldrb_ r0,mapperdata+5
	cmp r0,#0x0A
	moveq pc,lr
	b huc3mode_set

huc3_W:	@$A000-$BFFF write in modes $0B-$0D
	stmfd sp!,{r3,addy,lr}
	ldrb_ r1,mapperdata+5
	blx_long huc3_write
	ldmfd sp!,{r3,addy,lr}
	mov pc,lr

huc3_R:	@$A000-$BFFF read in modes $0B-$0D
	stmfd sp!,{r3,addy,lr}
	ldrb_ r0,mapperdata+5
	blx_long huc3_read
	ldmfd sp!,{r3,addy,lr}
	mov pc,lr

@----------------------------------------------------------------------------
mbc6init:	@MBC6 (Net de Get): two 8KB ROM/flash windows, two 4KB cart RAM windows
@----------------------------------------------------------------------------
	@mapperdata: 0/1 ROM/flash bank of $4000/$6000 (8KB), 2 RAM enable, 3 flash enable,
	@4/5 RAM bank of $A000/$B000 (4KB), 6/7 $4000/$6000 select (bit 3: flash), 8 flash write enable.
	@The 1MB flash is not kept: it reads as erased ($FF), writes are ignored (as in mGBA).
	@Everything runs from ROM: the game switches banks some 10-20 times a frame.
	.word mbc6_W,mbc6_W,empty_W,empty_W

	mov r0,#2			@power on: ROM banks 2 and 3, as on a 16KB-banked cart
	strb_ r0,mapperdata
	mov r0,#3
	strb_ r0,mapperdata+1
	str lr,[sp,#-4]!
	bl mbc6_romA
	bl mbc6_romB
	ldr lr,[sp],#4
	b mbc6_ram			@(disabled)
@----------------------------------------------------------------------------
mbc6_restore:	@after a state load: the windows from mapperdata
@----------------------------------------------------------------------------
	str lr,[sp,#-4]!
	bl mbc6_romA
	bl mbc6_romB
	ldr lr,[sp],#4
	b mbc6_ram
@----------------------------------------------------------------------------
mbc6_W:		@$0000-$3FFF: register (address bits 10-13), r0 = value
@----------------------------------------------------------------------------
	and r0,r0,#0xFF
	and r1,addy,#0x3C00
	ldr pc,[pc,r1,lsr#8]
	.word 0
	.word mbc6_ramen,mbc6_rambA,mbc6_rambB,mbc6_flashen
	.word mbc6_flashwe,empty_W,empty_W,empty_W
	.word mbc6_bankA,mbc6_bankA,mbc6_selA,mbc6_selA
	.word mbc6_bankB,mbc6_bankB,mbc6_selB,mbc6_selB
mbc6_ramen:	@$0000-$03FF
	str lr,[sp,#-4]!
	bl RamEnable			@(auto save when it is disabled after writes)
	ldr lr,[sp],#4
	b mbc6_ram
mbc6_rambA:	@$0400-$07FF
	strb_ r0,mapperdata+4
	b mbc6_ram
mbc6_rambB:	@$0800-$0BFF
	strb_ r0,mapperdata+5
	b mbc6_ram
mbc6_flashen:	@$0C00-$0FFF
	strb_ r0,mapperdata+3
	mov pc,lr
mbc6_flashwe:	@$1000-$13FF
	strb_ r0,mapperdata+8
	mov pc,lr
mbc6_bankA:	@$2000-$27FF
	strb_ r0,mapperdata
	b mbc6_romA
mbc6_selA:	@$2800-$2FFF: $00 ROM, $08 flash
	strb_ r0,mapperdata+6
mbc6_romA:
	ldrb_ r0,mapperdata
	ldrb_ r2,mapperdata+6
	mov addy,#0
	b mbc6_rom
mbc6_bankB:	@$3000-$37FF
	strb_ r0,mapperdata+1
	b mbc6_romB
mbc6_selB:	@$3800-$3FFF
	strb_ r0,mapperdata+7
mbc6_romB:
	ldrb_ r0,mapperdata+1
	ldrb_ r2,mapperdata+7
	mov addy,#8
mbc6_rom:	@r0 = 8KB bank, r2 = select, addy = 0 ($4000) or 8 ($6000)
	ldrb_ r1,dma_blocks_total
	cmp r1,#0
	bne mbc6_hdma
mbc6_rom_:
	tst r2,#8
	ldrne r0,=mbc6_erased		@flash: reads as erased, also for DMA and instruction fetch
	bne 0f
	ldr_ r1,rommask
	and r1,r1,r0,lsl#13
	ldr r2,=INSTANT_PAGES
	mov r0,r1,lsr#14
	ldr r0,[r2,r0,lsl#2]
	and r1,r1,#0x2000
	add r0,r0,r1
0:	sub r0,r0,#0x4000
	sub r0,r0,addy,lsl#10		@$6000 window: 8 << 10 = $2000
	add r1,globalptr,addy
	str r0,[r1,#memmap_tbl+16]
	str r0,[r1,#memmap_tbl+20]
	str r0,[r1,#code_tbl+16]
	str r0,[r1,#code_tbl+20]
	b_long flush
mbc6_hdma:	@an HBlank DMA from this window is pending: the game starts it in HBlank, where the
	@first block moves at once, and maps the old bank back right after (the font in the minigame
	@list). Satoru moves HBlank DMA blocks at line starts later: move them now, from this bank.
	ldr r1,=_dma_src
	ldrh r1,[r1]
	mov r1,r1,lsr#13
	sub r1,r1,#2
	cmp r1,addy,lsr#3
	bne mbc6_rom_
	stmfd sp!,{r0-r3,addy,lr}
	mov r1,#0
	strb_ r1,dma_blocks_remaining
	ldrb_ r0,dma_blocks_total
	strb_ r1,dma_blocks_total
	mov r0,r0,lsl#4
	blx_long DoDma
	ldmfd sp!,{r0-r3,addy,lr}
	b mbc6_rom_
@----------------------------------------------------------------------------
mbc6_ram:	@cart RAM: enable (mapperdata+2), 4KB banks of $A000 and $B000 (mapperdata+4/5)
@----------------------------------------------------------------------------
	ldrb_ r0,mapperdata+2
	and r0,r0,#0x0F
	cmp r0,#0x0A
	ldrne r1,=empty_W
	ldrne r2,=empty_W
	ldreq_ r1,sramwptr
	ldreq r2,=mbc6_WB0
	str_ r1,writemem_tbl+40
	str_ r2,writemem_tbl+44
	ldrne r1,=empty_R
	ldrne r2,=empty_R
	ldreq r1,=mem_RA0
	ldreq r2,=mbc6_RB0
	str_ r1,readmem_tbl_-40
	str_ r2,readmem_tbl_-44
	ldr r2,=XGB_SRAM-0xA000
	ldrb_ r0,mapperdata+4
	and r0,r0,#7
	add r0,r2,r0,lsl#12
	str_ r0,memmap_tbl+40
	str_ r0,code_tbl+40
	ldrb_ r0,mapperdata+5
	and r0,r0,#7
	add r0,r2,r0,lsl#12
	sub r0,r0,#0x1000
	str_ r0,memmap_tbl+44
	str_ r0,code_tbl+44
	b_long flush
@----------------------------------------------------------------------------
mbc6_RB0:	@$B000-$BFFF read
@----------------------------------------------------------------------------
	ldr_ r1,memmap_tbl+44
	ldrb r0,[r1,addy]
	mov pc,lr
@----------------------------------------------------------------------------
mbc6_WB0:	@$B000-$BFFF write: the address as seen from the $A000 window's pointer, then
@----------------------------------------------------------------------------
	@the cart RAM writer of $A000 (sram_W, or sram_W3/sram_W4, which also keep the save)
	ldr_ r1,memmap_tbl+44
	ldr_ r2,memmap_tbl+40
	sub r1,r1,r2
	add addy,addy,r1
	ldr_ pc,sramwptr
	.ltorg
	.pushsection .rodata
	.balign 4
mbc6_erased:	@an 8KB flash bank, erased
	.fill 0x2000,1,0xFF
	.popsection

@----------------------------------------------------------------------------
@----------------------------------------------------------------------------
@Sachen multicarts (4-in-1 4B-001..009, 8-in-1): $0000-$1FFF base bank and $4000-$5FFF bank mask,
@both only while the $2000-$3FFF bank has bits 4-5 set; the masked base bank is also the
@$0000-$3FFF bank. Most scramble the address of $0100-$01FF reads (the header and the code
@after the entry point; the boot ROM's logo check unlocks them on hardware, Satoru starts
@unlocked): the bank 0 copy in VRAM (cache.c sachen_copy0) holds that page unscrambled.
@The 8-in-1 has its menus' page plain and its games' scrambled: sachen_copy0 looks at the bank.
@mapperdata: 0 base bank, 1 mask, 2 last $2000-$3FFF write, 3 1 = scrambled, 5 bank in the copy
@----------------------------------------------------------------------------
sachen_entry:
	.word 0x5AC,sachen_init
@----------------------------------------------------------------------------
wisdomtreeinit:	@Wisdom Tree: a write to $0000-$3FFF maps the 32KB bank (address & $3F) at $0000-$7FFF
@----------------------------------------------------------------------------
	.word wisdomtree_W,wisdomtree_W,void,void
	mov pc,lr
wisdomtree_W:
	and r0,addy,#0x3F
	mov r0,r0,lsl#1
	stmfd sp!,{r0,lr}
	bl map0123_
	ldmfd sp!,{r0,lr}
	add r0,r0,#1
	b map4567_
wisdomtree_entry:		@cart.s loadcart: Wisdom Tree carts (main.c wisdom_tree)
	.word 0x200,wisdomtreeinit
mbc5_entry:			@cart.s loadcart: cart types without a mapper here, as mGBA does
	.word 0x19,mbc5init
licheng_entry:			@cart.s loadcart: Li Cheng carts (main.c li_cheng)
	.word 0x19,lichenginit
lichenginit:	@Li Cheng (Tezhong Budui 2): MBC5, but writes to $2101-$2FFF do nothing (mGBA
	@GB_UNL_LI_CHENG). The game writes there ($21A6, $24BA) and would switch banks
	.word RamEnable,LiCheng_W,MBC5RAMB,void
	ldr pc,=mbc5init+16
LiCheng_W:	@$2000-$2FFF
	cmp addy,#0x2100
	movhi pc,lr
	ldr pc,=MBC5map0
rocket_entry:			@cart.s loadcart: Rocket Games carts (main.c rocket_header)
	.word 0x03,mbc1init
sachen_kind:	@in: r3 = ROM header page. out: r0 = 1 scrambled Sachen, 2 Sachen logo, 0 other
	ldr r0,[r3,#0x104]		@(main.c sachen_header: the same)
	ldr r12,=0x6666EDCE		@the plain Nintendo logo: no
	cmp r0,r12
	moveq r0,#0
	bxeq lr
	ldr r0,[r3,#0x134]		@"THUNDER BLAS(TER)", Thunder Blast Man (Unl): Sachen's logo, but it
	ldr r12,=0x4E554854		@tests whether bank 0 can be switched (reads $0143/$0142 with base
	cmp r0,r12			@banks $40 and $20) and starts Rocman X when it can, also as a GB.
	ldreq r0,[r3,#0x138]		@As in mGBA, which takes it for the MBC1 its header says: no
	ldreq r12,=0x20524544		@(nobody has seen the cart itself)
	cmpeq r0,r12
	ldreq r0,[r3,#0x13C]
	ldreq r12,=0x53414C42
	cmpeq r0,r12
	moveq r0,#0
	bxeq lr
	ldrb r0,[r3,#0x104]		@Nintendo logo, scrambled (the boot ROM reads it from +$80)
	cmp r0,#0xCE
	ldreqb r0,[r3,#0x144]
	cmpeq r0,#0xED
	ldreqb r0,[r3,#0x114]
	cmpeq r0,#0x66
	moveq r0,#1
	bxeq lr
	ldrb r0,[r3,#0x184]		@the same at $0180 (Sachen's colour carts)
	cmp r0,#0xCE
	ldreqb r0,[r3,#0x1C4]
	cmpeq r0,#0xED
	ldreqb r0,[r3,#0x194]
	cmpeq r0,#0x66
	moveq r0,#1
	bxeq lr
	ldr r0,[r3,#0x104]		@Sachen's own logo, not scrambled (8-in-1)
	ldr r12,=0x00C0E77C
	cmp r0,r12
	moveq r0,#2
	movne r0,#0
	bx lr
sachen_init:
	.word sachen_W0,sachen_W1,sachen_W2,void
	stmfd sp!,{r3,lr}
	ldr_ r3,rombase
	bl sachen_kind
	strb_ r0,mapperdata+3
	mov r0,#0
	bl sachen_load0
	ldmfd sp!,{r3,pc}
sachen_W0:	@$0000-$1FFF: base bank
	ldrb_ r1,mapperdata+2
	and r1,r1,#0x30
	cmp r1,#0x30
	movne pc,lr
	strb_ r0,mapperdata
	ldrb_ r1,mapperdata+1
	and r0,r0,r1
	b sachen_map0
sachen_W1:	@$2000-$3FFF: bank, its masked bits from the base bank
	ands r0,r0,#0xFF
	moveq r0,#1
	strb_ r0,mapperdata+2
sachen_bank1:
	ldrb_ r0,mapperdata+2
	cmp r0,#0
	moveq r0,#1
	ldrb_ r1,mapperdata+1
	bic r0,r0,r1
	ldrb_ r2,mapperdata
	and r2,r2,r1
	orr r0,r0,r2
	b_long map4567_
sachen_W2:	@$4000-$5FFF: mask
	ldrb_ r1,mapperdata+2
	and r1,r1,#0x30
	cmp r1,#0x30
	movne pc,lr
	strb_ r0,mapperdata+1
	str lr,[sp,#-4]!
	bl sachen_bank1
	ldr lr,[sp],#4
	ldrb_ r0,mapperdata
	ldrb_ r1,mapperdata+1
	and r0,r0,r1
sachen_map0:	@r0 = $0000-$3FFF bank: copy it to the bank 0 copy in VRAM if it isn't there
	ldr_ r1,rommask
	bics r2,r0,r1,lsr#14		@beyond the ROM: sachen_open0
	bne sachen_open0
	ldrb_ r1,mapperdata+5
	cmp r0,r1
	beq sachen_map0_
sachen_load0:	@r0 = bank: copy it (unscrambled) and map it
	and r0,r0,#0xFF	@INSTANT_PAGES has 256 entries (F4 audit fix)
	strb_ r0,mapperdata+5
	stmfd sp!,{r0,r3,addy,lr}
	cmp r0,#0
	ldreq_ r0,rombase		@(INSTANT_PAGES[0] is the copy)
	ldrne r1,=INSTANT_PAGES
	ldrne r0,[r1,r0,lsl#2]
	ldrb_ r1,mapperdata+3		@1 = scrambled, 2 = Sachen logo: the bank's page decides (cache.c)
	blx_long sachen_copy0
	ldmfd sp!,{r0,r3,addy,lr}
sachen_map0_:
	str_ r0,bank0
	ldr r1,=INSTANT_PAGES
	ldr r1,[r1]			@the copy (bank_1, cache.c)
	str_ r1,memmap_tbl
	str_ r1,memmap_tbl+4
	str_ r1,memmap_tbl+8
	str_ r1,memmap_tbl+12
	str_ r1,code_tbl
	str_ r1,code_tbl+4
	str_ r1,code_tbl+8
	str_ r1,code_tbl+12
	b_long flush
sachen_restore:	@after a state load: the bank in the copy is unknown
	ldr_ r0,bank0
	ldr_ r1,rommask
	bics r2,r0,r1,lsr#14
	beq sachen_load0
sachen_open0:	@r0 = a bank beyond the ROM: no chip answers there, its page reads $FF. A cart cut
	@out of a bigger multicart probes its slot so: Rocman X Gold + 4 in 1 reads $0143 with base
	@banks $40 and $20 and loops until one differs (wrapped around, all three are the same)
	ldrb_ r1,mapperdata+5		@$FF: the copy reads $FF already (with less than 4MB no bank
	cmp r1,#0xFF			@is $FF)
	beq sachen_map0_
	mov r1,#0xFF
	strb_ r1,mapperdata+5
	stmfd sp!,{r0,r3,addy,lr}
	blx_long sachen_fill0
	ldmfd sp!,{r0,r3,addy,lr}
	b sachen_map0_
	.ltorg

mmm01init:

mbc4init:
@----------------------------------------------------------------------------
	.word RamEnable,map4567_,void,void

	ldr r0,=empty_W					@ Disable RAM = $00
	str_ r0,writemem_tbl+40
	str_ r0,writemem_tbl+44
	ldr r0,=empty_R					@ disabled RAM reads as $FF
	str_ r0,readmem_tbl_-40
	str_ r0,readmem_tbl_-44

	mov pc,lr
@----------------------------------------------------------------------------
@NT "new" carts (Digimon 2, Digimon 4): MBC5 until a write to $14xx; from then on a write to
@$2000-$23FF maps an 8KB bank at $4000-$5FFF and one to $2400-$27FF maps one at $6000-$7FFF
@(banks under 2 count as 2), as in mGBA (_GBNTNew). Without it the games jump into the wrong
@half of a bank and lock up. Set up by title (gamespecific.s hack_ntnew); from ROM: a few bank
@writes a frame. mapperdata: 8 split mode, 9/10 8KB bank at $4000/$6000 (0: of the 16KB bank)
@----------------------------------------------------------------------------
nt_W0:	@$0000-$1FFF
	and r1,addy,#0xFF00
	cmp r1,#0x1400
	bne RamEnable
	mov r1,#1
	strb_ r1,mapperdata+8
	mov pc,lr
nt_W1:	@$2000-$3FFF
	ldrb_ r1,mapperdata+8
	cmp r1,#0
	beq 1f
	mov r1,addy,lsr#10
	sub r1,r1,#8
	cmp r1,#1
	bhi 0f
	and r0,r0,#0xFF
	cmp r0,#2
	movlo r0,#2
	add r2,globalptr,r1
	strb r0,[r2,#mapperdata+9]
	mov addy,r1,lsl#3
	mov r2,#0
	b mbc6_rom_
0:	mov r1,#0			@a 16KB bank again
	strb_ r1,mapperdata+9
	strb_ r1,mapperdata+10
1:	ldr pc,=MBC5map0
nt_restore:	@after a state load (state.s): the 8KB banks over the 16KB one
	ldrb_ r0,mapperdata+9
	cmp r0,#0
	beq 0f
	str lr,[sp,#-4]!
	mov addy,#0
	mov r2,#0
	bl mbc6_rom_
	ldr lr,[sp],#4
0:	ldrb_ r0,mapperdata+10
	cmp r0,#0
	moveq pc,lr
	mov addy,#8
	mov r2,#0
	b mbc6_rom_
	.ltorg
	.popsection

@----------------------------------------------------------------------------
@----------------------------------------------------------------------------
	@.end

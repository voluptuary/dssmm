@	#include "equates.h"
@	#include "memory.h"
@	#include "lcd.h"
@	#include "sound.h"
@	#include "cart.h"
@	#include "gbz80.h"
@	#include "gbz80mac.h"
@	#include "sgb.h"
	
    @.global _doing_hdma
    
	global_func _E0
	global_func _E2
	global_func _F0
	global_func _F2
	
	global_func IO_reset
	global_func IO_R
	global_func IO_High_R
	global_func IO_W
	global_func IO_High_W
	
	.global io_read_tbl
	.global io_write_tbl
	
	.global joypad_write_ptr
	global_func joy0_W
	.global joycfg
	global_func suspend
	global_func refreshNESjoypads
@	global_func serialinterrupt
@	global_func resetSIO
	global_func thumbcall_r1
	global_func gettime
	.global romsum
	.global romsum_end
	global_func vbaprint
	global_func waitframe
	global_func LZ77UnCompVram
	global_func CheckGBAVersion
@	.global gbpadress
	global_func _FF70W
	.global FF41_R_ptr
	.global FF44_R_ptr
	global_func jump_r0
 .if RESIZABLE
	@IMPORT add_exram
 .endif

	global_func doReset

 .align
 .pool
 .text
 .align
 .pool

	global_func breakpoint
breakpoint:
	mov r11,r11
	bx lr



vbaprint:
	swi 0xFF0000		@!!!!!!! Doesn't work on hardware !!!!!!!
	bx lr
LZ77UnCompVram:
	swi 0x120000
	bx lr
waitframe:
VblWait:
	mov r0,#0				@don't wait if not necessary
	mov r1,#1				@VBL wait
	swi 0x040000			@ Turn off CPU until VBLANK IRQ if not too late already.
	bx lr
CheckGBAVersion:
	ldr r0,=0x5AB07A6E		@Fool proofing
	mov r12,#0
	swi 0x0D0000			@GetBIOSChecksum
	ldr r1,=0xABBE687E		@Proto GBA
	cmp r0,r1
	moveq r12,#1
	ldr r1,=0xBAAE187F		@Normal GBA
	cmp r0,r1
	moveq r12,#2
	ldr r1,=0xBAAE1880		@Nintendo DS
	cmp r0,r1
	moveq r12,#4
	mov r0,r12
	bx lr

jump_r0:
	bx r0


@----------------------------------------------------------------------------
doReset:
	mov r1,#REG_BASE
	mov r0,#0
	strh r0,[r1,#REG_DM0CNT_H]	@stop all DMA
	strh r0,[r1,#REG_DM1CNT_H]
	strh r0,[r1,#REG_DM2CNT_H]
	strh r0,[r1,#REG_DM3CNT_H]
	add r1,r1,#0x200
	str r0,[r1,#8]		@interrupts off
	
	#if VISOLY

	@copy code to EWRAM and execute it	
	ldr r0,=XGB_VRAM		@temporary buffer for reset code
	ldr r1,=VISOLY_START	@source address
	ldr r2,=VISOLY_END	@end
	sub r2,r2,r1		@subtract to get size
	mov lr,r0
	b memcpy32_  @and jump to code too

	#include "visoly.s"

	#else

	mov		r0, #0
	ldr		r1,=0x3007ffa	@must be 0 before swi 0x00 is run, otherwise it tries to start from 0x02000000.
	strh		r0,[r1]
	mov		r0, #8		@VRAM clear
	swi		0x010000
	swi		0x000000

	#endif

@----------------------------------------------------------------------------
suspend:	@called from ui.c and timeout.s
@----------------------------------------------------------------------------
	stmfd sp!,{lr}
	ldr r1,=auto_sleep		@(sram.c: what is not packed yet, with the auto save switched off)
	mov lr,pc
	bx r1
	ldmfd sp!,{lr}
	mov r3,#REG_BASE

	ldr r1,=REG_P1CNT
	ldr r0,=0xc00c			@interrupt on start+sel
	strh r0,[r3,r1]

	ldrh r1,[r3,#REG_SGCNT_L]
	strh r3,[r3,#REG_SGCNT_L]	@sound off

	ldrh r0,[r3,#REG_DISPCNT]
	orr r0,r0,#0x80
	strh r0,[r3,#REG_DISPCNT]	@LCD off

	swi 0x030000

	ldrh r0,[r3,#REG_DISPCNT]
	bic r0,r0,#0x80
	strh r0,[r3,#REG_DISPCNT]	@LCD on

	strh r1,[r3,#REG_SGCNT_L]	@sound on

	bx lr

@----------------------------------------------------------------------------
thumbcall_r1: bx r1
@----------------------------------------------------------------------------
gettime:	@called from ui.c and mappers.s
@----------------------------------------------------------------------------
	stmfd sp!,{r4}
	ldr r3,=REG_WAITCNT		@the clock chip gets the timing it always had here: 4 and 2 ROM wait
	ldrh r4,[r3]			@states and no prefetch, whatever rom_speed (main.c) chose
	bic r1,r4,#0x4000
	bic r1,r1,#0x1C
	strh r1,[r3]
	ldr r3,=0x080000c4		@base address for RTC
	mov r1,#1
	strh r1,[r3,#4]			@enable RTC
	mov r1,#7
	strh r1,[r3,#2]			@enable write

	mov r1,#1
	strh r1,[r3]
	mov r1,#5
	strh r1,[r3]			@State=Command

	mov r2,#0x65			@r2=Command, YY:MM:DD 00 hh:mm:ss
	mov addy,#8
RTCLoop1:
	mov r1,#2
	and r1,r1,r2,lsr#6
	orr r1,r1,#4
	strh r1,[r3]
	mov r1,r2,lsr#6
	orr r1,r1,#5
	strh r1,[r3]
	mov r2,r2,lsl#1
	subs addy,addy,#1
	bne RTCLoop1

	mov r1,#5
	strh r1,[r3,#2]			@enable read
	mov r2,#0
	mov addy,#32
RTCLoop2:
	mov r1,#4
	strh r1,[r3]
	mov r1,#5
	strh r1,[r3]
	ldrh r1,[r3]
	and r1,r1,#2
	mov r2,r2,lsr#1
	orr r2,r2,r1,lsl#30
	subs addy,addy,#1
	bne RTCLoop2

	mov r0,#0
	mov addy,#24
RTCLoop3:
	mov r1,#4
	strh r1,[r3]
	mov r1,#5
	strh r1,[r3]
	ldrh r1,[r3]
	and r1,r1,#2
	mov r0,r0,lsr#1
	orr r0,r0,r1,lsl#22
	subs addy,addy,#1
	bne RTCLoop3
	str_ r2,mapperdata+24
	str_ r0,mapperdata+28
	ldr r3,=REG_WAITCNT
	strh r4,[r3]
	ldmfd sp!,{r4}
	bx lr
@----------------------------------------------------------------------------
romsum:	@r0=ROM address (word aligned), r1=bytes (a multiple of 32) -> r0=a checksum of them, read in
	@bursts (sequential accesses) and byte by byte (first accesses). rom_speed (main.c) runs a
	@copy of this in RAM: with wait states the cart is too slow for, ROM code would not survive
@----------------------------------------------------------------------------
	stmfd sp!,{r4-r10,lr}
	mov r2,#0
	mov r12,r0
	mov lr,r1
0:	ldmia r12!,{r3-r10}
	eor r2,r3,r2,ror#31
	eor r2,r4,r2,ror#31
	eor r2,r5,r2,ror#31
	eor r2,r6,r2,ror#31
	eor r2,r7,r2,ror#31
	eor r2,r8,r2,ror#31
	eor r2,r9,r2,ror#31
	eor r2,r10,r2,ror#31
	subs lr,lr,#32
	bne 0b
1:	subs r1,r1,#13
	ldrplb r3,[r0,r1]
	eorpl r2,r3,r2,ror#31
	bpl 1b
	mov r0,r2
	ldmfd sp!,{r4-r10,lr}
	bx lr
romsum_end:
	.if romsum_end - romsum > 96	@rom_speed's buffer
	.error "romsum too long"
	.endif

 .section .iwram.1, "ax", %progbits

@----------------------------------------------------------------------------
	.pushsection .text		@once a frame: out of IWRAM (joycfg stays: the menu writes it)
refreshNESjoypads:	@call every frame
@exits with Z flag clear if update incomplete (waiting for other player)
@is my multiplayer code butt-ugly?  yes, I thought so.
@i'm not trying to win any contests here.
@----------------------------------------------------------------------------
	ldr r0,=CHEAT_STATE		@cheats.c: save code may have run over the ROM banks with Game Genie
	ldrb r0,[r0,#68]		@codes in them (the menu, the save keys and the auto save are through,
	cmp r0,#0			@the CPU's registers still in cpuregs): build them again
	beq 0f
	stmfd sp!,{r12,lr}
	blx_long cheat_rebuild
	ldmfd sp!,{r12,lr}
0:
	ldrb_ r1,sgbmode		@new buttons: polling FF00 counts from here (joy0_R_subsequent_check).
	cmp r1,#0
	ldrne r1,=oaml0_on
	ldrneb r1,[r1]
	andnes r1,r1,#0x80
	mvnne r1,#JOY_POLL_SGB-1
	strb_ r1,joy_read_count		@Here, not in joy0_W_live: SGB games write FF00 through joy0_W_SGB,
					@which never reads live, and their count never cleared (Millipede/
					@Centipede: every read ended the line, its VBlank handler ran into
					@line 0 and its wait for LY 150 never ended)
	ldr_ r1,frame
	movs r0,r1,lsr#2 @C=frame&2 (autofire alternates every other frame)
	ldr_ r1,XGBjoypad
	and r0,r1,#0xf0
	ldr r2,=joycfg
	ldr r2,[r2]
	andcs r1,r1,r2
	movcss addy,r1,lsr#9	@R?
	andcs r1,r1,r2,lsr#16
	and r1,r1,#0x0f		@startselectBA
	tst r2,#0x400			@Swap A/B?
	ldrne addy,=ssba2ssab
	ldrneb r1,[addy,r1]	@startselectBA
	orr r0,r1,r0		@r0=joypad state
	ldrb_ r1,cartflags
	tst r1,#MBC_TIL
	ldrneb_ r1,mapperdata+10	@MBC7: the D-pad may tilt the cart instead (mappers.s mbc7_joypad),
	eorne r1,r1,#2			@unless the cart has a real tilt sensor (bit 1, set by the build for
	tstne r1,#2			@it only, whose mbc7_joypad and mbc7.c leave the D-pad to the game):
	bne mbc7_joypad			@then R is free, as elsewhere
	mvn r2,r2,lsr#16		@R with LEFT or RIGHT is the screen mode (line0): the game sees no
	tst r2,#3			@LEFT and RIGHT while R is held, unless R is held for autofire
	bne 1f				@(Keys menu: A or B "with R")
	ldr_ r1,XGBjoypad
	tst r1,#0x100
	bicne r0,r0,#0x30
1:	ldrb_ r1,cartflags
	tst r1,#MBC_TIL
	bne mbc7_joypad		@(with a sensor: it only keeps the state)
	
	ldrb_ r1,autoborderstate	@SGB border dry run: the loading screen hides the game, so
	cmp r1,#1			@the player's buttons don't reach it. The games that send
	bne 0f				@their border only after a key press (autoborder_wait 255)
	mov r0,#0			@get Start and A pressed in turn, 8 frames out of every 32
	ldrb_ r1,autoborder_wait	@(Pokemon TCG (E) asks for the language first)
	cmp r1,#255
	bne 0f
	ldr_ r1,frame
	tst r1,#0x18
	bne 0f
	tst r1,#0x20
	moveq r0,#0x08			@Start
	movne r0,#0x01			@A
0:
	str_ r0,joy0state
	ldrb_ r1,sgbmode		@FF00 reads the buttons as they are now, not as at the last FF00
	cmp r1,#0			@write: RoboCop writes $00 once, then reads until all are released
	bxne lr				@(it stayed on "On patrol in Detroit"). SGB: joy0_W_SGB's player logic
	stmfd sp!,{r0,lr}
	ldrb_ r0,joy0serial		@its select bits 4-5 are the last write's
	bl_long joy0_W_set
	ldmfd sp!,{r0,lr}
	tst r0,#0xFF			@a button held: the joypad interrupt, once a frame (Double Dragon 3
	ldrneb_ r1,gb_if		@reads its buttons only in that handler). Hardware raises it when an
	orrne r1,r1,#0x10		@FF00 write or a press pulls a selected line low; Satoru has no
	strneb_ r1,gb_if		@room for that in joy0_W (IWRAM), and mGBA raises it every frame here
	cmp r0,r0			@Z=1
	bx lr
	.ltorg
	.popsection

joycfg: .word 0x40ff01ff @byte0=auto mask, byte1=(saves R)bit2=SwapAB, bit3=the menu opens with L+Select (else L+R), byte2=R auto mask
@bit 31=single/multi, 30,29=1P/2P, 27=(multi) link active, 24=reset signal received
ssba2ssab: .byte 0x00,0x02,0x01,0x03, 0x04,0x06,0x05,0x07, 0x08,0x0a,0x09,0x0b, 0x0c,0xe0,0xd0,0x0f


@----------------------------------------------------------------------------
_F0:@	LD A,($FF00+nn)
@----------------------------------------------------------------------------
	ldrb r2,[gb_pc],#1
	adr lr,_after_IO_High_R
@----------------------------------------------------------------------------
_IO_High_R:	@I/O read
@----------------------------------------------------------------------------
	tst r2,#0x80
	adr r1,io_read_tbl
	ldreq pc,[r1,r2,lsl#2]
@----------------------------------------------------------------------------
_HRAM_R:@		(FF80-FFFF)
@----------------------------------------------------------------------------
	adr_ r1,xgb_hram-0x80
	ldrb r0,[r1,r2]
	ldrb r1,[gb_pc,#2]		@a jr -5 two bytes on: maybe a loop waiting for an interrupt
	cmp r1,#0xFB			@to change this byte (hram_poll)
	bleq_long hram_poll
_after_IO_High_R:
	mov gb_a,r0,lsl#24
	fetch 12

@----------------------------------------------------------------------------
_F2:@	LD A,($FF00+C)
@----------------------------------------------------------------------------
	mov r2,gb_bc,lsr#16
	and r2,r2,#0xFF
	adr lr,_after_IO_High_R_2
@----------------------------------------------------------------------------
_IO_High_R_2:	@I/O read
@----------------------------------------------------------------------------
	tst r2,#0x80
	adr r1,io_read_tbl
	ldreq pc,[r1,r2,lsl#2]
@----------------------------------------------------------------------------
_HRAM_R_2:@		(FF80-FFFF)
@----------------------------------------------------------------------------
	adr_ r1,xgb_hram-0x80
	ldrb r0,[r1,r2]
	ldrb r1,[gb_pc,#2]		@as _HRAM_R, for ld a,($FF00+c): jr -4
	cmp r1,#0xFC
	bleq_long hram_poll
_after_IO_High_R_2:
	mov gb_a,r0,lsl#24
	fetch 8


	.pushsection .text
@----------------------------------------------------------------------------
hram_poll:	@ldh a,(n) of HRAM with a jr -5 two bytes on (ld a,($FF00+c): jr -4): a loop
	@"ldh a,(n) / and a|or a|cp r / jr cc" that only waits for an interrupt to change the byte
	@(3D Pocket Pool's vblank flag; Rugrats: cp b / jr c, a frame counter) ends the line while
	@the jr is taken, as interrupts only come between lines and nothing else in the loop changes.
	@in: r0 = the byte, gb_pc after the read. Changes r1, r2
@----------------------------------------------------------------------------
hram_poll_check:
	ldrb r1,[gb_pc]
	cmp r1,#0xA7			@and a / or a: test A against 0
	cmpne r1,#0xB7
	moveq r2,#0
	beq 2f
	sub r2,r1,#0xB8			@cp r (not cp (hl)): B C D E H L - A
	cmp r2,#7
	cmpne r2,#6
	bhs 3f
9:	mov r1,gb_hl
	cmp r2,#4
	movlo r1,gb_de
	cmp r2,#2
	movlo r1,gb_bc
	tst r2,#1
	movne r1,r1,lsl#8
	mov r2,r1,lsr#24
2:	ldrb r1,[gb_pc,#1]		@the jr: is it taken? (A = r0, compared with r2)
	cmp r1,#0x28			@jr z
	beq 4f
	cmp r1,#0x20			@jr nz
	beq 5f
	cmp r1,#0x38			@jr c: A < r
	beq 6f
	cmp r1,#0x30			@jr nc
	bxne lr
	cmp r0,r2
	bxlo lr
	b 1f
3:	cmp r1,#0xBF			@cp a: always z, nc (cp (hl) compares with memory: not a wait on A)
	beq 31f
	sub r2,r1,#0x90			@sub r / jr cc: the same test as cp r (Palamedes: sub b / jr c)
	cmp r2,#6
	blo 9b
	cmp r1,#0x87			@add a,a / jr c|nc: tests bit 7 (Beauty and the Beast - A Board Game Adventure)
	beq 7f
	sub r2,r1,#0xA0			@and r / jr z|nz: tests the bits of r (Catz, Dogz: and b)
	cmp r2,#6
	blo 8f
	bx lr
31:	mov r2,r0
	b 2b
4:	cmp r0,r2
	bxne lr
	b 1f
5:	cmp r0,r2
	bxeq lr
	b 1f
6:	cmp r0,r2
	bxhs lr
1:	and cycles,cycles,#CYC_MASK	@end the line
	bx lr
7:	ldrb r1,[gb_pc,#1]
	cmp r1,#0x38			@jr c: taken while bit 7 is set
	beq 71f
	cmp r1,#0x30			@jr nc: taken while it is clear
	bxne lr
	tst r0,#0x80
	bxne lr
	b 1b
71:	tst r0,#0x80
	bxeq lr
	b 1b
8:	mov r1,gb_hl
	cmp r2,#4
	movlo r1,gb_de
	cmp r2,#2
	movlo r1,gb_bc
	tst r2,#1
	movne r1,r1,lsl#8
	and r2,r0,r1,lsr#24		@A & r
	ldrb r1,[gb_pc,#1]
	cmp r1,#0x28			@jr z: taken while no bit is set
	beq 81f
	cmp r1,#0x20			@jr nz
	bxne lr
	cmp r2,#0
	bxeq lr
	b 1b
81:	cmp r2,#0
	bxne lr
	b 1b
@----------------------------------------------------------------------------
_BE_poll:	@CP (HL) for games that wait with "cp (hl) / jr z,-3" for an interrupt to change the
	@byte (gamespecific.s hack_cphlpoll: Evel Knievel, HRAM $FF96): while it equals A, on RAM or
	@HRAM, the line ends
@----------------------------------------------------------------------------
	readmemHL
	ldrb r1,[gb_pc]
	cmp r1,#0x28
	ldreqb r1,[gb_pc,#1]
	cmpeq r1,#0xFD
	cmpeq r0,gb_a,lsr#24
	bne 1f
	cmp addy,#0xFF00		@HRAM, or VRAM / cart RAM / WRAM
	ldrhs r1,=0xFF80
	cmphs addy,r1
	bhs 2f
	cmp addy,#0x8000
	blo 1f
	cmp addy,#0xFE00
	bhs 1f
2:	and cycles,cycles,#CYC_MASK
1:	opCPb
@----------------------------------------------------------------------------
_FA_poll:	@LD A,(nnnn) for games that wait for an interrupt with "ld a,(nnnn) / and a|or a /
	@jr z|nz,-6" on RAM (gamespecific.s hack_rampoll: Die Maus' Verrueckte Olympiade, its flag
	@at $C7E7): as hram_poll, such a loop ends the line
@----------------------------------------------------------------------------
	ldrb addy,[gb_pc],#1
	ldrb r0,[gb_pc],#1
	orr addy,addy,r0,lsl#8
	readmem
	mov gb_a,r0,lsl#24
	ldrb r1,[gb_pc,#2]		@jr -6 two bytes on, from VRAM, cart RAM or WRAM?
	cmp r1,#0xFA
	bne 1f
	cmp addy,#0x8000
	rsbhss r1,addy,#0xFE00
	blhi hram_poll_check
1:	fetch 16
	.ltorg
	.popsection

@----------------------------------------------------------------------------
IO_R:		@I/O read
@----------------------------------------------------------------------------
	and r2,addy,#0xFF
	cmp addy,#0xFF00
	bmi OAM_R	@OAM, C000-DCFF mirror.
@----------------------------------------------------------------------------
IO_High_R:	@I/O read
@----------------------------------------------------------------------------
	tst r2,#0x80
	ldreq pc,[pc,r2,lsl#2]
	b HRAM_R
@----------------------------------------------------------------------------
io_read_tbl:
joypad_read_ptr:
	.word joy0_R	@$FF00: Joypad 0 read
	.word _FF01R	@SB - Serial Transfer Data
	.word _FF02R	@SC - Serial Transfer Ctrl
	.word void
	.word _FF04R	@DIV - Divider Register
	.word _FF05R	@TIMA - Timer counter
	.word _FF06R	@TMA - Timer Modulo
	.word _FF07R	@TAC - Timer Control
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word _FF0FR	@IF Interrupt flags.

	.word _FF10R	@Sound channel 1
	.word _FF11R
	.word _FF12R
	.word _FF13R
	.word _FF14R
	.word void
	.word _FF16R	@Sound channel 2
	.word _FF17R
	.word _FF18R
	.word _FF19R
	.word _FF1AR	@Sound channel 3
	.word _FF1BR
	.word _FF1CR
	.word _FF1DR
	.word _FF1ER
	.word void

	.word _FF20R	@Sound channel 4
	.word _FF21R
	.word _FF22R
	.word _FF23R
	.word _FF24R
	.word _FF25R
	.word _FF26R
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void

	.word _FF30R	@Sound channel 3 wave ram
	.word _FF30R
	.word _FF30R
	.word _FF30R
	.word _FF30R
	.word _FF30R
	.word _FF30R
	.word _FF30R
	.word _FF30R
	.word _FF30R
	.word _FF30R
	.word _FF30R
	.word _FF30R
	.word _FF30R
	.word _FF30R
	.word _FF30R

	.word FF40_R	@LCDC - LCD Control
FF41_R_ptr:
	.word FF41_R	@STAT - LCDC Status
	.word FF42_R	@SCY - Scroll Y
	.word FF43_R	@SCX - Scroll X
FF44_R_ptr:
	.word FF44_R	@LY - LCD Y-Coordinate
	.word FF45_R	@LYC - LCD Y Compare
	.word FF46_R	@DMA - DMA Transfer and Start Address
	.word FF47_R	@BGP - BG Palette Data - Non CGB Mode Only
	.word FF48_R	@OBP0 - Object Palette 0 Data - Non CGB Mode Only
	.word FF49_R	@OBP1 - Object Palette 1 Data - Non CGB Mode Only
	.word FF4A_R	@WY - Window Y Position
	.word FF4B_R	@WX - Window X Position minus 7
	.word void
	.word FF4D_R	@KEY1 - bit 7, Read current speed of CPU - CGB Mode Only
	.word void
	.word FF4F_R	@VBK - VRAM Bank - CGB Mode Only

	.word void
	.word FF51_R	@HDMA1
	.word FF52_R	@HDMA2
	.word FF53_R	@HDMA3
	.word FF54_R	@HDMA4
	.word FF55_R	@HDMA5
	.word _FF56R	@RP - Infrared Port
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void

	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word FF68_R	@BCPS - BG Color Palette Specification  CGB Mode Only
	.word FF69_R	@BCPD - BG Color Palette Data
	.word FF6A_R	@OCPS - OBJ Color Palette Specification
	.word FF6B_R	@OCPD - OBJ Color Palette Data
	.word void
	.word void
	.word void
	.word void

	.word _FF70R	@SVBK - WRAM Bank - CGB Mode Only
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void


@OAM_R
@	cmp addy,#0xFE00
@	ldrpl r1,=GBOAM_BUFFER
@	ldrplb r0,[r1,r2]
@	movpl pc,lr
@	sub addy,addy,#0x2000		;C000-DCFF mirror.
@	b mem_RC0
@OAM_W
@	cmp addy,#0xFE00
@	ldrpl r1,=GBOAM_BUFFER
@	strplb r0,[r1,r2]
@	movpl pc,lr
@	sub addy,addy,#0x2000		;C000-DCFF mirror.
@	b wram_W

@----------------------------------------------------------------------------
_E0:@	LD ($FF00+nn),A
@----------------------------------------------------------------------------
	ldrb r2,[gb_pc],#1
	mov r0,gb_a,lsr#24
	
	adr lr,_after_IO_High_W
@----------------------------------------------------------------------------
_IO_High_W:	@I/O write
@----------------------------------------------------------------------------
	tst r2,#0x80
	adr r1,io_write_tbl
	ldreq pc,[r1,r2,lsl#2]
@----------------------------------------------------------------------------
_HRAM_W:@	(FF80-FFFF)
@----------------------------------------------------------------------------
	adr_ r1,xgb_hram-0x80
	strb r0,[r1,r2]
	cmp r2,#0xFF
	beq HRAM_W_IE_
_after_IO_High_W:
	fetch 12
@----------------------------------------------------------------------------
_E2:@	LD ($FF00+C),A
@----------------------------------------------------------------------------
	mov r2,gb_bc,lsr#16
	and r2,r2,#0xFF
	mov r0,gb_a,lsr#24
	
	adr lr,_after_IO_High_W_2
@----------------------------------------------------------------------------
_IO_High_W_2:	@I/O write
@----------------------------------------------------------------------------
	tst r2,#0x80
	adr r1,io_write_tbl
	ldreq pc,[r1,r2,lsl#2]
@----------------------------------------------------------------------------
_HRAM_W_2:@	(FF80-FFFF)
@----------------------------------------------------------------------------
	adr_ r1,xgb_hram-0x80
	strb r0,[r1,r2]
	cmp r2,#0xFF
	beq HRAM_W_IE_
_after_IO_High_W_2:
	fetch 8


@----------------------------------------------------------------------------
IO_W:		@I/O write
@----------------------------------------------------------------------------
	and r2,addy,#0xFF
	cmp addy,#0xFF00
	bmi OAM_W	@OAM, C000-DCFF mirror.
@----------------------------------------------------------------------------
IO_High_W:	@I/O write
@----------------------------------------------------------------------------
	tst r2,#0x80
	ldreq pc,[pc,r2,lsl#2]
	b HRAM_W
@----------------------------------------------------------------------------
io_write_tbl:
joypad_write_ptr:
	.word joy0_W	@$FF00: Joypad write
	.word _FF01W	@SB - Serial Transfer Data
	.word _FF02W	@SC - Serial Transfer Ctrl
	.word void
	.word _FF04W	@DIV - Divider Register
	.word _FF05W	@TIMA - Timer counter
	.word _FF06W	@TMA - Timer Modulo
	.word _FF07W	@TAC - Timer Control
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word _FF0FW	@IF Interrupt flags.

	.word _FF10W	@Sound channel 1
	.word _FF11W
	.word _FF12W
	.word _FF13W
	.word _FF14W
	.word void
	.word _FF16W	@Sound channel 2
	.word _FF17W
	.word _FF18W
	.word _FF19W
	.word _FF1AW	@Sound channel 3
	.word _FF1BW
	.word _FF1CW
	.word _FF1DW
	.word _FF1EW
	.word void

	.word _FF20W	@Sound channel 4
	.word _FF21W
	.word _FF22W
	.word _FF23W
	.word _FF24W
	.word _FF25W
	.word _FF26W
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void

	.word _FF30W	@Sound channel 3 wave ram
	.word _FF30W
	.word _FF30W
	.word _FF30W
	.word _FF30W
	.word _FF30W
	.word _FF30W
	.word _FF30W
	.word _FF30W
	.word _FF30W
	.word _FF30W
	.word _FF30W
	.word _FF30W
	.word _FF30W
	.word _FF30W
	.word _FF30W

	.word FF40_W	@LCDC - LCD Control
	.word FF41_W	@STAT - LCDC Status
	.word FF42_W	@SCY - Scroll Y
	.word FF43_W	@SCX - Scroll X
	.word void  	@LY - LCD Y-Coordinate
	.word FF45_W	@LYC - LCD Y Compare
	.word FF46_W	@DMA - DMA Transfer and Start Address
	.word FF47_W	@BGP - BG Palette Data - Non CGB Mode Only
	.word FF48_W	@OBP0 - Obj Palette 0 Data - Non CGB Mode Only
	.word FF49_W	@OBP1 - Obj Palette 1 Data - Non CGB Mode Only
	.word FF4A_W	@WY - Window Y Position
	.word FF4B_W	@WX - Window X Position minus 7
	.word void
	.word FF4D_W	@KEY1 - Prepare Speed Switch - CGB Mode Only
	.word void
	.word FF4F_W	@VBK - VRAM Bank - CGB Mode Only

	.word _FF50W	@BIOS bank select
	.word FF51_W	@HDMA1
	.word FF52_W	@HDMA2
	.word FF53_W	@HDMA3
	.word FF54_W	@HDMA4
	.word FF55_W	@HDMA5
	.word _FF56W	@RP - Infrared Port
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void

	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word FF68_W	@BCPS - BG Color Palette Specification
	.word FF69_W	@BCPD - BG Color Palette Data
	.word FF6A_W	@OCPS - OBJ Color Palette Specification
	.word FF6B_W	@OCPD - OBJ Color Palette Data
	.word void
	.word void
	.word void
	.word void

	.word _FF70W	@SVBK - WRAM Bank - CGB Mode Only
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void
	.word void

@----------------------------------------------------------------------------
HRAM_W:@		(FF80-FFFF)
@----------------------------------------------------------------------------
	adr_ r1,xgb_hram-0x80
	strb r0,[r1,r2]
	cmp r2,#0xFF
	bxne lr
HRAM_W_IE_:
	strb_ r0,gb_ie
	b immediate_check_irq

@----------------------------------------------------------------------------
HRAM_R:@		(FF80-FFFF)
@----------------------------------------------------------------------------
	adr_ r1,xgb_hram-0x80
	ldrb r0,[r1,r2]
	bx lr
@----------------------------------------------------------------------------
_FF70W:@		SVBK - CGB Mode Only - WRAM Bank
@----------------------------------------------------------------------------
	strb_ r0,rambank
	and r0,r0,#7
	cmp r0,#2
	bge select_gbc_ram
	ldr_ r1,memmap_tbl+48
	str_ r1,memmap_tbl+52
	pcsite str r1,[globalptr,#code_tbl+52]
	mov r0,r0
	ldr r1,=wram_W
	str_ r1,writemem_tbl+52
    
wram_remap_pc:
	ldr_ r1,lastbank
	sub gb_pc,gb_pc,r1
	stmfd sp!,{r0}
	encodePC
	ldmfd sp!,{r0}

	mov pc,lr

select_gbc_ram:
 .if RESIZABLE
	ldr_ r1,gbc_exram
	subs r1,r1,#0xD000+0x2000
	bmi add_exram_
 .else	
	ldr r1,=GBC_EXRAM-0xD000-0x2000
 .endif
	add r1,r1,r0,lsl#12
	@D000
	str_ r1,memmap_tbl+52
	pcsite str r1,[globalptr,#code_tbl+52]
	mov r0,r0
	ldr r1,=wram_W_2
	str_ r1,writemem_tbl+52

	@mov pc,lr
    b wram_remap_pc
 .if RESIZABLE
add_exram_:
	stmfd sp!,{r0-addy,lr}
	ldr r1,=add_exram
	mov lr,pc
	bx r1
@	bl thumbcall_r1
	ldmfd sp!,{r0-addy,lr}
	ldr_ r1,lastbank
	sub gb_pc,gb_pc,r1
	stmfd sp!,{r0}
	encodePC
	ldmfd sp!,{r0}
	b select_gbc_ram
 .endif

@----------------------------------------------------------------------------
_FF70R:@		SVBK - CGB Mode Only - WRAM Bank
@----------------------------------------------------------------------------
	ldrb_ r0,rambank
	orr r0,r0,#0xf8
	mov pc,lr

@----------------------------------------------------------------------------
JOY_POLL_LIMIT = 12		@joy0_R_subsequent_check: FF00 reads between two live button reads
JOY_POLL_SGB = 24		@so many more in Battle Arena Toshinden on an SGB (hack_toshinden), which gets new buttons once a
				@frame only: it asks for four pads, 12 reads each time, twice in some frames and with interrupts
				@off. Its LYC interrupt was a line late then, and line 24 had the scroll of the lines above. Not
				@in every SGB game: the texts before Jeopardy! Teen Tournament went faster
@----------------------------------------------------------------------------
joy0_W:		@FF00 (IWRAM: Babe and Friends and Casper write it some 800 times a frame)
@----------------------------------------------------------------------------
	@the buttons as they are now, not only as at the frame's line 0 (line0): a game polling
	@every few frames sees a short press that starts after line 0 (Moorhuhn 2 skips its
	@intro video). Read again at most once every 16 lines (joy0_W_live)
	ldr_ r1,frame
	ldrb_ r2,scanline
	mov r2,r2,lsr#4
	add r2,r2,r1,lsl#4
	ldr r1,=joy_live_at
	ldr r1,[r1]
	cmp r1,r2
	ldrne pc,=joy0_W_live
joy0_W_set:
	orr r0,r0,#0xCF
	mov r2,#0x0
	ldrb_ r1,joy0state
	tst r0,#0x10		@Direction
	orreq r2,r2,r1,lsr#4
	tst r0,#0x20		@Buttons
	orreq r2,r2,r1
	and r2,r2,#0x0F
	eor r2,r2,r0
	strb_ r2,joy0serial
	bx lr

	.pushsection .text
joy0_W_live:	@the buttons now, handled as line0 and refreshNESjoypads do (L or R alone hides
	@Select/Start, autofire, swap A-B). in: r0 = value (kept), r2 = frame and line/16
	ldr r1,=joy_live_at
	str r2,[r1]
	stmfd sp!,{r0,lr}
	ldr r1,=REG_P1
	ldrh r0,[r1]
	eor r0,r0,#0xff
	eor r0,r0,#0x300
	ands r1,r0,#0x300
	eornes r1,r1,#0x300
	bicne r0,r0,#0x0c
	str_ r0,XGBjoypad
	bl refreshNESjoypads
	ldmfd sp!,{r0,lr}
	ldr pc,=joy0_W_set
	.ltorg
	.popsection
@----------------------------------------------------------------------------
joy0_R_SGB: @FF00
@----------------------------------------------------------------------------
	ldrb_ r1,lineslow
	orr r1,r1,#0x04
	strb_ r1,lineslow
	@continue to @joy0_R
@----------------------------------------------------------------------------
joy0_R:		@FF00
@----------------------------------------------------------------------------
	ldrb_ r0,joy0serial

joy0_R_subsequent_check:
	@a game reading FF00 more than JOY_POLL_LIMIT times between two live button reads (one
	@every 16 lines, refreshNESjoypads clears the count) is polling in a loop: it cannot see a
	@change before the next one, so each further read ends the line (Toy Story Racer waits for
	@Start so, calling its joypad routine over and over). Runs of ldh a,($00) count once
	ldrsb r1,[globalptr,#joy_read_count]
	cmp r1,#JOY_POLL_LIMIT
	addlt r1,r1,#1
	strltb r1,[globalptr,#joy_read_count]
	andge cycles,cycles,#CYC_MASK
	
	#if JOYSTICK_READ_HACKS
	@joystick polling speed hack
	ldrsb r1,[r10,#joy_read_count]
	adds r1,r1,#1
	andpl cycles,cycles,#CYC_MASK
@	subpl r1,r1,#16
	strb_ r1,joy_read_count
	#endif
	
	@runs of FF00 reads (very common to see 2, or 6 or 8 in a row) read the same value: skipped
	@in ROM (joy0_R_runs); a single read returns from here
	ldrb r1,[gb_pc]
	cmp r1,#0xF0
	cmpne r1,#0xF2
	bxne lr
	ldr pc,=joy0_R_runs
@----------------------------

	.pushsection .text	@DMA starts are rare: kept out of IWRAM, which is full
joy0_R_runs:	@in: r1 = next opcode, $F0 or $F2
	cmp r1,#0xF0
	bne joy0_R_c
	@subsequent F0 00 instructions
	mov r2,r9
0:
	ldreqb r1,[gb_pc,#1]
	cmpeq r1,#0x00
	ldreqb r1,[gb_pc,#2]!
	cmpeq r1,#0xF0			@(only behind a $00: ldh a,($F0) is F0 F0, and this went on for ever)
	beq 0b
	subs r2,r9,r2
	@r2 = number of bytes advanced, add half to get number of instructions * 3
	add r2,r2,r2,lsr#1
	sub cycles,cycles,r2,lsl#(CYC_SHIFT + 2)
	bx lr
joy0_R_c:	@a run of ld a,(c) reads the same value: one read, as the runs of ldh a,($00) above
	@(Uno - Small World, Pachi-Slot World Cup '94, Shin Nihon Pro Wrestling: 4 + 14 in a row)
	ldrb r2,[gb_pc,#-1]
	cmp r2,#0xF2
	bxne lr
0:
	ldrb r1,[gb_pc,#1]!
	sub cycles,cycles,#8*CYCLE
	cmp r1,#0xF2
	beq 0b
	bx lr
FF55_W:	@HDMA5
	tst r0,#0x80
@	bxne lr
	bic r0,r0,#0x80
	
	@immediately steal cycles if it's not HDMA
	bne start_hdma
    @ General DMA code below
    @ Write HDMA cancel block here
    ldrb_ r1,dma_blocks_total
    cmp r1,#0
    beq general_dma
	@An HDMA runs. In the HBlank of a visible line hardware has moved this line's block by now, which comes at the line's end here
	@(tick_hdma): now, as FF55_R does it. If that was the last one this is no stop, but the next blocks at once: The Mummy loads the
	@tiles of its figures that way, one block in the HBlank and one right behind it. Both were lost, and the hero was in pieces
	tst cycles,#CYC_LCD_ENABLED
	beq cancel_hdma
	ldrb_ r1,scanline
	cmp r1,#144
	bhs cancel_hdma
	ldr_ r2,scanline_oam_position
	cmp cycles,r2
	bge cancel_hdma
	ldr r2,=hdma_early
	ldrb r2,[r2]
	sub r2,r2,#1
	cmp r2,r1
	beq cancel_hdma			@(it has)
	stmfd sp!,{r0,lr}
	bl_long FF55_hblank
	ldmfd sp!,{r0,lr}
	ldrb_ r1,dma_blocks_total
	cmp r1,#0
	beq general_dma
cancel_hdma:
    stmfd sp!,{r0-r12,lr}
    ldrb_ r0,dma_blocks_total
    ldrb_ r1,dma_blocks_remaining
    sub r0,r0,r1
    lsls r0,r0,#4
    blne_long DoDma_hdma
    ldmfd sp!,{r0-r12,lr}
    
    ldr r1,=_dma_blocks_total
    mov r2,#0x00
    strb r2,[r1]
	@stopped: FF55 reads bit 7 set and the blocks left - 1 (Pan Docs), so a loop waiting for
	@bit 7 ends; it read as still running until the next HDMA
	ldr r1,=_dma_blocks_remaining
	ldrb r2,[r1]
	add r2,r2,#0x80
	strb r2,[r1]
    bx lr
general_dma:
	mov r1,#0				@FF55 reads $FF after it (not the blocks left of a stopped HDMA)
	strb_ r1,dma_blocks_remaining
    @ Steal cycles
	ldr_ r1,cyclesperscanline
	cmp r1,#DOUBLE_SPEED
	add r1,r0,#1
	moveq r1,r1,lsl#1
	mov r1,r1,lsl#(3 + CYC_SHIFT)
	sub cycles,cycles,r1
    
    @ Immediately call DoDma
    stmfd sp!,{r0-r12,lr}
	add r0,r0,#1
	mov r0,r0,lsl#4
	blx_long DoDma
	ldmfd sp!,{r0-r12,pc}
    
start_hdma_kind:	@start_hdma: hdma_kind is not 0
	cmp r1,#2
	beq general_dma			@For compatibility with Shantae and its multitude of speed hacks
	ldrb_ r2,lcdctrl		@1 (gamespecific.s hack_snaphdma). The sprites were switched off during the lines (Gold and
	tst r2,#0x02			@Glory, for its status bar), and tiles of sprites come ($8000-$8FFF): they are the next
	bne start_hdma_7				@frame's. This one showed them, with the sprites as they were: the hero was in pieces for
	ldr_ r2,dma_src			@a frame at every change of his pose
	mov r2,r2,lsr#28
	cmp r2,#8
	bne start_hdma_7
	stmfd sp!,{r0,r12,lr}
	ldrb_ r2,lcdctrl
	bl_long tiles_snap
	ldmfd sp!,{r0,r12,lr}
	b start_hdma_7

start_hdma:
    ldrb_ r1,hdma_kind
    tst r1,#3
    bne start_hdma_kind

    @ HDMA code below
start_hdma_7:
    ldr r1,=hdma_early
    mov r2,#0
    strb r2,[r1]
    ldr r1,=ff55_no
    str r2,[r1]
    add r0,r0,#1
    strb_ r0,dma_blocks_remaining
    strb_ r0,dma_blocks_total
	ldr r2,=HDMA_ROMMAP		@the ROM and VRAM banks it uses (DoDma_hdma)
	ldr_ r0,memmap_tbl+16
	ldr_ r1,memmap_tbl+24
	stmia r2!,{r0,r1}
	ldrb_ r1,vrambank
	str r1,[r2]
	ldrb_ r1,dma_src+1		@from $D000-$DFFF: FF70_W_hdma
	and r1,r1,#0xF0
	cmp r1,#0xD0
	beq 3f
2:	@started in the HBlank of a visible line: its first block moves now, as on hardware, not at
	@the line's end (tick_hdma). The Little Mermaid II - Pinball Frenzy sends its map rows one
	@block a line, started at the HBlank's start, and switches VBK right behind the second: the
	@attributes of the map's right half went to bank 0 and its four columns showed other tiles
	tst cycles,#CYC_LCD_ENABLED
	beq 4f
	ldrb_ r1,scanline
	cmp r1,#144
	bxhs lr
	ldr_ r2,scanline_oam_position
	cmp cycles,r2
	bxge lr
	b FF55_hblank			@(r1 = the line; hdma_early = 0: this line's block is not moved yet)
3:	ldr r1,=io_write_tbl
	ldr r2,=FF70_W_hdma
	str r2,[r1,#0x70*4]
	b 2b
4:	@with the LCD off: the first block at once, the others wait until it is on again (tick_hdma). Barca Total 2000 starts
	@11 blocks so and clears their source then: its players were gone. Worms Armageddon starts single ones
	stmfd sp!,{r3,r12,lr}
	mov r0,#16
	bl_long DoDma_hdma
	ldrb_ r0,dma_blocks_total
	subs r0,r0,#1
	strb_ r0,dma_blocks_total
	strb_ r0,dma_blocks_remaining
	ldrne r1,=hdma_early
	movne r0,#255
	strneb r0,[r1]
	ldmfd sp!,{r3,r12,pc}
	.ltorg
	.popsection
	
@r0 = dest, r1 = src, r2 = byteCount, r3 = dirtyMapBits
	global_func copy_map_and_compare
copy_map_and_compare:
	stmfd sp!,{r4,r5,r6,r7,r8,r9,r10,r11}
cmc_loop1:
	mov r12,#0
	subs r2,r2,#32
	bmi cmc_part2

	ldmia r0!,{r4,r5,r6,r7}
	ldmia r1!,{r8,r9,r10,r11}
	eors r4,r4,r8
	strne r8,[r0,#-16]
	orrne r12,r12,#0x01
	eors r5,r5,r9
	strne r9,[r0,#-12]
	orrne r12,r12,#0x02
	eors r6,r6,r10
	strne r10,[r0,#-8]
	orrne r12,r12,#0x04
	eors r7,r7,r11
	strne r11,[r0,#-4]
	orrne r12,r12,#0x08
	
	ldmia r0!,{r4,r5,r6,r7}
	ldmia r1!,{r8,r9,r10,r11}
	eors r4,r4,r8
	strne r8,[r0,#-16]
	orrne r12,r12,#0x10
	eors r5,r5,r9
	strne r9,[r0,#-12]
	orrne r12,r12,#0x20
	eors r6,r6,r10
	strne r10,[r0,#-8]
	orrne r12,r12,#0x40
	eors r7,r7,r11
	strne r11,[r0,#-4]
	orrne r12,r12,#0x80
	
	ldrb r4,[r3]
	orr r12,r12,r4
	strb r12,[r3],#1
	b cmc_loop1
cmc_part2:
	adds r2,r2,#32
	ldmlefd sp!,{r4,r5,r6,r7,r8,r9,r10,r11}
	bxle lr
	b_long _cmc_part2_
	.pushsection .text
_cmc_part2_:
	ble cmc_done
	mov r6,#1
cmc_loop2:
	ldr r4,[r0],#4
	ldr r5,[r1],#4
	eors r4,r4,r5
	strne r5,[r0,#-4]
	orrne r12,r12,r6
	mov r6,r6,lsl#1
	subs r2,r2,#4
	bgt cmc_loop2
	ldrb r4,[r3]
	orr r12,r12,r4
	strb r12,[r3],#1
cmc_done:
	ldmfd sp!,{r4,r5,r6,r7,r8,r9,r10,r11}
	bx lr
	.popsection

@	global_func UpdateTiles1
@	global_func UpdateTiles2
@	global_func UpdateTiles3
@	
@	gbcptr	.req r0
@	bytecount	.req r1
@	agbptr1	.req r2
@	agbptr2	.req r3
@	agbptr3	.req r4
@	mask	.req r5
@	gbcword	.req r6
@	dest0	.req r7
@	pixels0	.req r8
@	pixels1	.req r9
@	decodeptr .req r11
@UpdateTiles1:
@	@void UpdateTiles1(byte* gbcptr, int byteCount, int gbaVramAddress);
@	@updates bg tiles at 0x06008000
@	stmfd sp!,{r3-r9,r11}
@	ldr decodeptr,=CHR_DECODE
@	mov mask,#0xFF
@render_tiles_1_loop:
@	ldr gbcword,[gbcptr],#4
@	ands pixels0,mask,gbcword
@	ldrne pixels0,[decodeptr,pixels0,lsl#2]
@	ands pixels1,mask,gbcword,lsr#8
@	ldrne pixels1,[decodeptr,pixels1,lsl#2]
@	orr dest0,pixels0,pixels1,lsl#1
@	ands pixels0,mask,gbcword,lsr#16
@	ldrne pixels0,[decodeptr,pixels0,lsl#2]
@	ands pixels1,mask,gbcword,lsr#24
@	ldrne pixels1,[decodeptr,pixels1,lsl#2]
@	orr pixels1,pixels0,pixels1,lsl#1
@	stmia agbptr1!,{dest0,pixels1}
@	subs bytecount,bytecount,#4
@	bgt render_tiles_1_loop
@	ldmfd sp!,{r3-r9,r11}
@	bx lr
@
@UpdateTiles2:
@	@void UpdateTiles2(byte* gbcptr, int byteCount, int gbaVramAddress);
@	@updates sprite tiles at 0x06000000 and 0x06014000
@	stmfd sp!,{r3-r9,r11}
@	add agbptr2,agbptr1,#0x14000
@	ldr decodeptr,=CHR_DECODE
@	mov mask,#0xFF
@render_tiles_2_loop:
@	ldr gbcword,[gbcptr],#4
@	ands pixels0,mask,gbcword
@	ldrne pixels0,[decodeptr,pixels0,lsl#2]
@	ands pixels1,mask,gbcword,lsr#8
@	ldrne pixels1,[decodeptr,pixels1,lsl#2]
@	orr dest0,pixels0,pixels1,lsl#1
@	ands pixels0,mask,gbcword,lsr#16
@	ldrne pixels0,[decodeptr,pixels0,lsl#2]
@	ands pixels1,mask,gbcword,lsr#24
@	ldrne pixels1,[decodeptr,pixels1,lsl#2]
@	orr pixels1,pixels0,pixels1,lsl#1
@	stmia agbptr1!,{dest0,pixels1}
@	stmia agbptr2!,{dest0,pixels1}
@	subs bytecount,bytecount,#4
@	bgt render_tiles_2_loop
@	ldmfd sp!,{r3-r9,r11}
@	bx lr
@
@UpdateTiles3:
@	@void UpdateTiles3(byte* gbcptr, int byteCount, int gbaVramAddress);
@	@updates shared tiles at 0x06001000, 0x06009000, and 0x06015000
@	stmfd sp!,{r3-r9,r11}
@	add agbptr2,agbptr1,#0x8000
@	add agbptr3,agbptr1,#0x14000
@	ldr decodeptr,=CHR_DECODE
@	mov mask,#0xFF
@render_tiles_3_loop:
@	ldr gbcword,[gbcptr],#4
@	ands pixels0,mask,gbcword
@	ldrne pixels0,[decodeptr,pixels0,lsl#2]
@	ands pixels1,mask,gbcword,lsr#8
@	ldrne pixels1,[decodeptr,pixels1,lsl#2]
@	orr dest0,pixels0,pixels1,lsl#1
@	ands pixels0,mask,gbcword,lsr#16
@	ldrne pixels0,[decodeptr,pixels0,lsl#2]
@	ands pixels1,mask,gbcword,lsr#24
@	ldrne pixels1,[decodeptr,pixels1,lsl#2]
@	orr pixels1,pixels0,pixels1,lsl#1
@	stmia agbptr1!,{dest0,pixels1}
@	stmia agbptr2!,{dest0,pixels1}
@	stmia agbptr3!,{dest0,pixels1}
@	subs bytecount,bytecount,#4
@	bgt render_tiles_3_loop
@	ldmfd sp!,{r3-r9,r11}
@	bx lr
@	.unreq gbcptr
@	.unreq bytecount
@	.unreq agbptr1
@	.unreq agbptr2
@	.unreq agbptr3
@	.unreq mask
@	.unreq gbcword
@	.unreq pixels0
@	.unreq pixels1
@	.unreq dest0
@	.unreq decodeptr


	
@	add r2,r0,#1
@	mov r2,r2,lsl#4
@do_dma:
@	stmfd sp!,{r0-addy,lr}
@	@r2 = byte count
@dma_again:
@	ldr_ r3,dma_src
@	mov r4,r3,lsr#16 @r4 = dest address (16-bit word)
@	ldr r1,=0xFFFF
@	and r3,r3,r1	@r3 = source address (16-bit word)
@	
@@source: ROM0 (0000-3FF0), ROM1 (4000-7FF0), SRAM (A000-BFF0), RAM0 (C000-CFF0) or RAM1 (D000-DFF0)
@@dest: VRAM (8000-9FF0)
@
@	@will source overflow into another page?
@	add r0,r3,r2
@	sub r0,r0,#1
@	eor r0,r0,r3
@	tst r0,#0x1000
@	beq dma_source_ok
@	cmp r3,#0x8000
@	tstlt r0,#0x4000
@	beq dma_source_ok
@	and r0,r3,#0xF000
@	add r0,r0,#0x1000
@	sub r1,r0,r3
@	mov r0,r2
@	mov r2,r0
@	bl do_dma
@	sub r2,r0,r2
@	b dma_again
@dma_source_ok:
@	@will destination overflow?
@	add r0,r4,r2
@	rsbs r1,r0,#0xA000
@	mov r0,r2
@	mov r2,r1
@	bl do_dma
@	sub r2,r0,r2
@	b dma_again
@dma_dest_ok:
@	@get true source address
@	and r1,r3,#0xF000
@	adr_ r12,memmap_tbl
@	ldr r1,[r12,r1,lsr#10]
@	add r1,r1,r3
@	@get true dest address
@	and r0,r4,#0xF000
@	ldr r0,[r12,r0,lsr#10]
@	add r0,r0,r4
@	mov r5,r2
@	@copy r2 bytes from r1 to r0
@	bl memcpy32
@	@increment DMA_SRC
@	add r1,r3,r5
@	add r0,r4,r5
@	bic r0,r0,#0xE000
@	orr r0,r0,#0x8000
@	orr r0,r1,r0,lsl#16
@	str_ r0,dma_src
@	
@	@TODO: mark tiles as dirty, or mark tilemap as dirty
@	@vram address > tile number:
@	ldr_ r2,dirty_tiles
@	
@	
@	
@	
@@	@get true address
@@	and r1,r3,#0xF000
@@	adr_ r2,memmap_tbl
@@	ldr r0,[r2,r1,lsr#10]
@@	add r1,r0,r3
@	
@@	adrl_ r2,GBC_DMA_Cache
@
@
@	
@	
@	
@@dma5_loop:
@@	mov addy,r3
@@	readmem
@@	mov addy,r4
@@	writemem
@@	add r3,r3,#1
@@	add r4,r4,#1
@@	bic r4,r4,#0xE000
@@	orr r4,r4,#0x8000
@@	
@@	subs r5,r5,#1
@@	bne dma5_loop
@
@@	orr r3,r3,r4,lsl#16
@@	str_ r3,dma_src
@	
@	ldmfd sp!,{r0-addy,lr}
@	bx lr

 .align
 .pool
 .text
 .align
 .pool
@----------------------------------------------------------------------------
IO_reset:
@----------------------------------------------------------------------------
	mov r0,#0
	str_ r0,joy0state
	str_ r0,joy0serial
	strb_ r0,stctrl
	str_ r0,timercounter
	str_ r0,timermodulo


	ldrb_ r0,sgbmode
	movs r0,r0
	ldreq r0,=joy0_W
	ldrne r0,=joy0_W_SGB
	ldr r1,=joypad_write_ptr
	str r0,[r1]
	ldreq r0,=joy0_R
	ldrne r0,=joy0_R_SGB
	ldr r1,=joypad_read_ptr
	str r0,[r1]
	
	ldr r1,=io_write_tbl
	ldr r2,=io_read_tbl

	@lock GBC registers for non GBC mode (they read as $FF)
	ldrb_ r0,gbcmode
	movs r0,r0
	bne 0f

	ldr r0,=void
	str r0,[r1,#0x4D*4] @speed switch
	str r0,[r2,#0x4D*4]
	str r0,[r1,#0x4F*4] @vram bank
	str r0,[r2,#0x4F*4]
	str r0,[r1,#0x51*4] @HDMA1
	str r0,[r2,#0x51*4]
	str r0,[r1,#0x52*4] @HDMA2 
	str r0,[r2,#0x52*4]
	str r0,[r1,#0x53*4] @HDMA3 
	str r0,[r2,#0x53*4]
	str r0,[r1,#0x54*4] @HDMA4 
	str r0,[r2,#0x54*4]
	str r0,[r1,#0x55*4] @HDMA5 
	str r0,[r2,#0x55*4]
	str r0,[r1,#0x56*4] @infrared
	str r0,[r2,#0x56*4]
	str r0,[r1,#0x68*4] @bg palette index
	str r0,[r2,#0x68*4]
	str r0,[r1,#0x69*4] @bg palette data
	str r0,[r2,#0x69*4]
	str r0,[r1,#0x6A*4] @obj palette index
	str r0,[r2,#0x6A*4]
	str r0,[r1,#0x6B*4] @obj palette data
	str r0,[r2,#0x6B*4]
	str r0,[r1,#0x70*4] @wram bank
	str r0,[r2,#0x70*4]
	b 1f
	
0:	
	@Allow GBC registers in GBC mode
	ldr r0,=FF4D_W
	str r0,[r1,#0x4D*4] @speed switch
	ldr r0,=FF4F_W
	str r0,[r1,#0x4F*4] @vram bank
	ldr r0,=FF51_W
	str r0,[r1,#0x51*4] @HDMA1
	ldr r0,=FF52_W
	str r0,[r1,#0x52*4] @HDMA2 
	ldr r0,=FF53_W
	str r0,[r1,#0x53*4] @HDMA3 
	ldr r0,=FF54_W
	str r0,[r1,#0x54*4] @HDMA4 
	ldr r0,=FF55_W
	str r0,[r1,#0x55*4] @HDMA5 
	ldr r0,=_FF56W
	str r0,[r1,#0x56*4] @infrared
	ldr r0,=FF68_W
	str r0,[r1,#0x68*4] @bg palette index
	ldr r0,=FF69_W
	str r0,[r1,#0x69*4] @bg palette data
	ldr r0,=FF6A_W
	str r0,[r1,#0x6A*4] @obj palette index
	ldr r0,=FF6B_W
	str r0,[r1,#0x6B*4] @obj palette data
	ldr r0,=_FF70W
	str r0,[r1,#0x70*4] @wram bank
	ldr r0,=FF4D_R
	str r0,[r2,#0x4D*4]
	ldr r0,=FF4F_R
	str r0,[r2,#0x4F*4]
	ldr r0,=FF51_R
	str r0,[r2,#0x51*4]
	ldr r0,=FF52_R
	str r0,[r2,#0x52*4]
	ldr r0,=FF53_R
	str r0,[r2,#0x53*4]
	ldr r0,=FF54_R
	str r0,[r2,#0x54*4]
	ldr r0,=FF55_R
	str r0,[r2,#0x55*4]
	ldr r0,=_FF56R
	str r0,[r2,#0x56*4]
	ldr r0,=FF68_R
	str r0,[r2,#0x68*4]
	ldr r0,=FF69_R
	str r0,[r2,#0x69*4]
	ldr r0,=FF6A_R
	str r0,[r2,#0x6A*4]
	ldr r0,=FF6B_R
	str r0,[r2,#0x6B*4]
	ldr r0,=_FF70R
	str r0,[r2,#0x70*4]
1:
	bx lr

@----------------------------------------------------------------------------
_FF01W:@		SB - Serial Transfer Data
@----------------------------------------------------------------------------
	strb_ r0,serialdata
	mov pc,lr
@----------------------------------------------------------------------------
_FF02W:@		SC - Serial Transfer Ctrl
@----------------------------------------------------------------------------
	bic r0,r0,#0x3C		@bits 2-4 count the lines of a transfer (serial_internal)
	strb_ r0,stctrl
	mov pc,lr
@----------------------------------------------------------------------------
_FF56W:@		RP - Infrared Port
@----------------------------------------------------------------------------
	mov pc,lr
@----------------------------------------------------------------------------
_FF04W:@		DIV - Divider Register
@----------------------------------------------------------------------------
	@any write resets it: to 0 now, so less what this line has added so far (div_line).
	@The timer counts on the same counter: its next tick is a whole tick away (rtc3test
	@reads DIV and TIMA together)
	stmfd sp!,{lr}
	bl div_line
	rsb r0,r2,#0
	str_ r0,dividereg
	bl tima_now
	and r0,r0,#0xFF000000		@TIMA, at the start of a tick
	ldmfd sp!,{lr}
	b tima_set
@----------------------------------------------------------------------------
div_line:	@out: r2 = what DIV (dividereg, <<24) has gained so far on this line; r0,r1=?
@----------------------------------------------------------------------------
	@dividereg gains the whole line at its end (checkTimerIRQ): DIV runs on within the line
	ldr_ r1,cyclesperscanline
	bic r2,cycles,#CYC_MASK		@cycles left on the line
	cmp r2,#0
	movlt r2,#0
	cmp r2,r1
	movgt r2,r1
	sub r2,r1,r2
	ldr_ r0,timercyclesperscanline
	cmp r0,r1
	movne r2,r2,lsl#1		@double speed timers with a single speed CPU
	mov r2,r2,lsl#12		@as checkTimerIRQ adds a line
	mov pc,lr
@----------------------------------------------------------------------------
_FF05W:@		TIMA - Timer counter
@----------------------------------------------------------------------------
	mov r0,r0,lsl#24
	b tima_set

@While the timer runs, timercounter is TIMA<<24 plus the ticks still to come on this line
@less half a line, so checkTimerIRQ (once per line) raises the IRQ at the line start
@nearest the overflow. Stopped, it is TIMA<<24.
	.macro tima_offset	@in: r1=TAC. out: r2 = (ticks still to come on this line - half
	@a line)<<24, signed; r0,r1=?
	ands r1,r1,#3
	moveq r1,#4
	rsb r1,r1,#9
	mov r1,r1,lsl#1			@tick shift, as in checkTimerIRQ
	ldr_ r2,cyclesperscanline
	ldr_ r0,timercyclesperscanline
	cmp r0,r2
	addne r1,r1,#1			@double speed timers with a single speed CPU
	bic r0,cycles,#CYC_MASK
	cmp r0,#0
	movlt r0,#0
	sub r2,r0,r2,lsr#1
	mov r2,r2,lsl r1
	.endm

tima_set:	@in: r0 = TIMA<<24 (and fraction of a tick). r0-r2=?
	ldrb_ r1,timerctrl
	tst r1,#4
	beq 2f
	str r0,[sp,#-4]!
	tima_offset
	ldr r0,[sp],#4
	cmp r2,#0
	blt 0f
	adds r0,r0,r2
	bcs 1f				@overflows before the middle of this line: now
2:	str_ r0,timercounter
	mov pc,lr
0:	adds r0,r0,r2
	movcc r0,#0			@would start below 0: up to half a line late
	str_ r0,timercounter
	mov pc,lr
1:	ldrb_ r1,timermodulo
	adds r0,r0,r1,lsl#24
	movcs r0,r1,lsl#24		@(as in checkTimerIRQ)
	str_ r0,timercounter
	ldrb_ r0,gb_if
	orr r0,r0,#0x04		@4=Timer
	strb_ r0,gb_if
	b_long immediate_check_irq

tima_now:	@out: r0 = TIMA<<24 (and fraction of a tick). r1,r2=?
	ldrb_ r1,timerctrl
	tst r1,#4
	beq 0f
	tima_offset
	ldr_ r0,timercounter
	sub r0,r0,r2
	mov pc,lr
0:	ldr_ r0,timercounter
	mov pc,lr
@----------------------------------------------------------------------------
_FF06W:@		TMA - Timer Modulo
@----------------------------------------------------------------------------
	strb_ r0,timermodulo
	mov pc,lr
@----------------------------------------------------------------------------
_FF07W:@		TAC - Timer Control
@----------------------------------------------------------------------------
	stmfd sp!,{r0,lr}
	bl tima_now			@TIMA under the old setting...
	ldmfd sp!,{r1,lr}
	strb_ r1,timerctrl
	b tima_set			@...kept under the new one
@----------------------------------------------------------------------------
_FF0FW:
@----------------------------------------------------------------------------
	@store interrupt flags
	and r0,r0,#0x1F			@IF has 5 bits: 5-7 are not kept (they read as 1, _FF0FR)
	strb_ r0,gb_if
	b_long immediate_check_irq
@----------------------------------------------------------------------------
_FF50W:@		Undocumented BIOS banking
@----------------------------------------------------------------------------
	cmp r0,#1
	mov r0,#0
	beq map0123_
	mov pc,lr
@----------------------------------------------------------------------------
_FF01R:@		SB - Serial Transfer Data
@----------------------------------------------------------------------------
	ldrb_ r0,serialdata	@$FF after a transfer with no GB attached
	mov pc,lr
@----------------------------------------------------------------------------
_FF02R:@		SC - Serial Transfer Ctrl
@----------------------------------------------------------------------------
	ldrb_ r0,stctrl
	ldrb_ r1,gbcmode
	cmp r1,#0
	orr r0,r0,#0x7C		@unused bits read as 1...
	orreq r0,r0,#0x02	@...including bit 1 outside CGB mode
@	mov r0,#0x00		;0x80 when transfering, 0x00 when finnished.
	mov pc,lr		@Rc Pro Am ,wants 0x80, Cosmo Tank wants 0x00.
@----------------------------------------------------------------------------
_FF56R:@		RP - Infrared Port
@----------------------------------------------------------------------------
	mov r0,#0x3E			@bits 2-5 read as 1, bit 1: no light (Pocket GT has no music while this reads 0)
	mov pc,lr
@----------------------------------------------------------------------------
_FF04R:@		DIV - Divider Register
@----------------------------------------------------------------------------
	stmfd sp!,{lr}
	bl div_line
	ldr_ r0,dividereg
	add r0,r0,r2
	mov r0,r0,lsr#24
	ldmfd sp!,{pc}
@----------------------------------------------------------------------------
_FF05R:@		TIMA - Timer counter
@----------------------------------------------------------------------------
	str lr,[sp,#-4]!
	bl tima_now
	mov r0,r0,lsr#24
	ldr pc,[sp],#4
@----------------------------------------------------------------------------
_FF06R:@		TMA - Timer Modulo
@----------------------------------------------------------------------------
	ldrb_ r0,timermodulo
	mov pc,lr
@----------------------------------------------------------------------------
_FF07R:@		TAC - Timer Control
@----------------------------------------------------------------------------
	ldrb_ r0,timerctrl
	orr r0,r0,#0xF8		@unused bits read as 1
	mov pc,lr
@----------------------------------------------------------------------------
_FF0FR:
@----------------------------------------------------------------------------
	ldrb_ r0,gb_if
	orr r0,r0,#0xE0		@unused bits 5-7 read as 1
	mov pc,lr
FF46_R:	@DMA
	ldrb_ r0,oamdma_reg
	mov pc,lr

FF51_R:	@HDMA1
	ldrb_ r0,dma_src+1
	mov pc,lr
FF52_R:	@HDMA2
	ldrb_ r0,dma_src
	mov pc,lr
FF53_R:	@HDMA3
	ldrb_ r0,dma_dest+1
	mov pc,lr
FF54_R:	@HDMA4
	ldrb_ r0,dma_dest
	mov pc,lr
	.pushsection .iwram.3, "ax", %progbits
FF55_R:	@HDMA5. In IWRAM as far as a polling loop runs it (Donkey Kong Country 20% of its
	@cycles, Atlantis 10%, while all of it was in ROM); moving a block is FF55_hblank
	ldrb_ r0,dma_blocks_remaining
	sub r0,r0,#1
	tst r0,#0x80
	bxne lr				@no HDMA running
	tst cycles,#CYC_LCD_ENABLED
	beq FF55_poll
	ldrb_ r1,scanline
	cmp r1,#144
	bhs FF55_poll
	ldr_ r2,scanline_oam_position
	cmp cycles,r2
	ldrlt pc,=FF55_hblank
	orr r0,r0,#0x100		@a visible line before its HBlank: bit 8, for FF55_skip
FF55_poll:	@HDMA moves on only at line starts (tick_hdma), so a loop polling for its end reads the
	@same value until the next line: end this line now. The loops: "bit 7,a / jr z" back to
	@this read (LEGO Racers), "and $7F / jr nz" back to it (Rugrats: Typisch Angelica),
	@"cp $FF / jr nz" back to it (Supreme Snowboarding), "rlca / jr nc" back to it (Donkey
	@Kong Country). A read that is in none of them, as FF55_more found (ff55_no, until the
	@next HDMA starts), is done: Caesars Palace II polls with "inc a / ret z / jr", and the
	@way through FF55_more for every read cost it 23 %
	ldr r2,ff55_no
	cmp r2,gb_pc
	beq 9f
	ldrb r1,[gb_pc]
	ldrb r2,[gb_pc,#1]
	orr r1,r1,r2,lsl#8
	ldrb r2,[gb_pc,#2]
	orr r1,r1,r2,lsl#16
	ldrb r2,[gb_pc,#3]
	orr r1,r1,r2,lsl#24
	ldr r2,=0xFA287FCB
	cmp r1,r2
	ldrne r2,=0xFA207FE6
	cmpne r1,r2
	ldrne r2,=0xFA20FFFE
	cmpne r1,r2
	movne r1,r1,lsl#8
	ldrne r2,=0xFB300700
	cmpne r1,r2
	ldrne pc,=FF55_more		@(two more loops, in ROM; r1 = the three bytes behind the read << 8)
FF55_skip:
	@a visible line before its HBlank (bit 8 of r0, from FF55_R; FF55_more keeps it): on to the
	@HBlank (the next read moves the block)
	tst r0,#0x100
	beq 6f
	ldr_ r2,scanline_oam_position
	sub r2,r2,#CYCLE
	bic r2,r2,#CYC_MASK
	and r1,cycles,#CYC_MASK
	orr cycles,r2,r1
	b 9f
6:	and cycles,cycles,#CYC_MASK
9:	and r0,r0,#0xFF
	bx lr
ff55_no:	.word 0		@gb_pc of the read that FF55_more found to be in no loop it knows
	.ltorg
	.popsection
FF55_hblank:	@FF55_R in the HBlank of a visible line (r0 = blocks left - 1, r1 = the line)
	@read in the HBlank of a visible line: this line's block moves now, when hardware moves
	@it (tick_hdma, at the next line start, skips it). Extreme Ghostbusters' VBlank handler
	@runs one block a line and waits for each: done a line late, the handler ended after the
	@next line's mode 2 STAT interrupt was raised, which ran its status bar palette handler
	@at the top (green sky, blue bricks)
	add r1,r1,#1
	ldr r2,=hdma_early
	ldrb r2,[r2]
	cmp r2,r1
	ldreq pc,=FF55_poll		@moved already
	ldr r2,=hdma_early
	strb r1,[r2]
	ldrb_ r0,dma_blocks_remaining
	subs r0,r0,#1
	strb_ r0,dma_blocks_remaining
	subne r0,r0,#1
	andne r0,r0,#0x7F
	bxne lr
	stmfd sp!,{r2,r3,r12,lr}	@(DoDma_hdma keeps r4-r11)
	ldrb_ r0,dma_blocks_total
	mov r0,r0,lsl#4
	bl_long DoDma_hdma
	ldmfd sp!,{r2,r3,r12,lr}
	mov r0,#0
	strb_ r0,dma_blocks_total
	mov r0,#0xFF
	bx lr
FF55_more:	@FF55_poll's other loops, here in ROM (IWRAM is full): "rla / jr nc" back to the read
	@(Alfred's Adventure), and the read by "bit 7,(hl) / jr z" back to it (Toki Tori: push hl /
	@ld hl,$FF55 / bit 7,(hl) / jr z,-4 / pop hl / ret, 45 % of its time while its HBlank copies
	@run). r0 = the value read, kept
	ldr r2,=0xFB301700
	cmp r1,r2
	ldreq pc,=FF55_skip
	mov r1,r1,lsl#8			@jr z,-4
	mov r1,r1,lsr#16
	ldr r2,=0xFC28
	cmp r1,r2
	ldreqb r1,[gb_pc,#-2]		@behind bit 7,(hl)
	cmpeq r1,#0xCB
	ldreqb r1,[gb_pc,#-1]
	cmpeq r1,#0x7E
	ldreq pc,=FF55_skip
	ldr r1,=ff55_no			@none of the loops: FF55_poll leaves this read alone from now on
	str gb_pc,[r1]
	and r0,r0,#0xFF			@(without FF55_R's bit 8)
	bx lr
	.ltorg

DoDma_hdma_long:	@DoDma (r0 = bytes) for an HBlank DMA. Its blocks are copied all at once, at its end or
	@when the next DMA is set up (hdma_flush), with the ROM bank ($4000-$7FFF source) and VRAM
	@bank it started with, not the ones mapped now: Anpanman (5tsu no Tou) starts one from its
	@bank $21, waits for the blocks on STAT mode changes, which come sooner here, and maps its
	@bank $17 back before the last block (its checkered background showed bank $17's bytes),
	@and switches VBK between DMAs. HDMA_ROMMAP is in EWRAM that saves can overwrite: its
	@entries are used only if they look right: VBK 0 or 1, and one bank at $4000 and $6000 or
	@(MBC6) the same kind of memory as now. That was asked of every mapper, and bank 0 is a copy
	@in VRAM: with it mapped at $4000 before the block moved, the block came from bank 0 (Test
	@Drive Le Mans, Wacky Races)
	stmfd sp!,{r4-r7,lr}
	mov r7,r0
	ldr r4,=HDMA_ROMMAP
	ldrb_ r5,vrambank
	ldr r0,[r4,#8]			@VBK as it started (FF4F_W_ also switches the dirty tile bits)
	cmp r0,#1
	bhi 0f
	cmp r0,r5
	blne_long FF4F_W_
0:	add r12,globalptr,#memmap_tbl+16
	ldmia r12,{r0-r3}		@$4000-$7FFF now
	stmfd sp!,{r0-r3}
	ldr r6,=_dma_src
	ldrh r6,[r6]
	and r6,r6,#0xC000
	cmp r6,#0x4000
	bne 1f
	ldmia r4,{r1,r3}		@$4000, $6000 as it started
	cmp r1,r3
	bne 2f
	sub r6,r1,#0x01000000		@one bank: from EWRAM, VRAM or the cartridge ($4000 below it)
	cmp r6,#0x0D000000
	blo 3f
	b 1f
2:	eor r6,r1,r0
	tst r6,#0xFF000000
	eoreq r6,r3,r2
	tsteq r6,#0xFF000000
	bne 1f
3:	str r1,[r12]
	str r1,[r12,#4]
	str r3,[r12,#8]
	str r3,[r12,#12]
1:	mov r0,r7
	blx_long DoDma
	ldmfd sp!,{r0-r3}
	add r12,globalptr,#memmap_tbl+16
	stmia r12,{r0-r3}
	ldrb_ r0,vrambank
	cmp r0,r5
	movne r0,r5
	blne_long FF4F_W_
	ldmfd sp!,{r4-r7,pc}
	.ltorg


	.pushsection .vram1, "ax", %progbits
DoDma_hdma:	@DoDma_hdma_long's usual case, the short way: tiles, from within 4 KB, the ROM bank still as it
	@was when it started. To the VRAM bank it started with, whichever is mapped now. in: r0 = bytes.
	@r0-r3,r12=?. Racing games send 60-70 of these a frame (Wacky Races, Test Drive Le Mans)
	stmfd sp!,{r4-r11,lr}
	mov r3,r0
	ldr_ r4,dma_src			@and dma_dest behind it
	ldrb_ r6,dmamode		@0, and a target from $8000 up (bit 31): without one (FF53 never written)
	cmn r6,r4,asr#31		@this overwrote the emulator's own code
	bpl 9f
	mov r2,r4,lsr#16
	mov r4,r4,lsl#16
	mov r4,r4,lsr#16
	add r9,r2,r3
	cmp r9,#0x9800
	bhi 9f
	add r8,r4,r3
	sub r6,r8,#1
	mov r7,r4,lsr#12
	cmp r7,r6,lsr#12
	bne 9f
	ldr r12,=HDMA_ROMMAP		@$4000, $6000 and VBK as it started
	ldmia r12,{r5,r6,r11}
	cmp r11,#1
	bhi 9f
	add r12,globalptr,#memmap_tbl
	ldr r1,[r12,r7,lsl#2]
	and r0,r7,#0x0C
	cmp r0,#4			@$4000-$7FFF
	bne 0f
	tst r7,#2
	movne r5,r6
	cmp r1,r5
	bne 9f
0:	add r1,r1,r4
	tst r1,#3
	bne 9f
	add r0,r2,r11,lsl#13
	add r0,r0,#(XGB_VRAM-0x8000)&0xFF000000
	add r0,r0,#(XGB_VRAM-0x8000)&0x00FFFFFF
	mov r8,r8,lsl#16
	mov r8,r8,lsr#16
	orr r8,r8,r9,lsl#16
	str_ r8,dma_src
	add r11,r11,r11,lsl#1
	ldr lr,=DIRTY_TILE_BITS		@24 bytes a bank (lcd.s FF4F_W_)
	add lr,lr,r11,lsl#3
	b 1f
9:	mov r0,r3
	ldmfd sp!,{r4-r11,lr}
	ldr pc,=DoDma_hdma_long

	global_func CopyTiles
CopyTiles:	@dma.c: r0 = the tiles in GB VRAM, r1 = source, r2 = their GB address, r3 = bytes (16 a block)
	tst r1,#3
	ldrne r12,=CopyTiles_bytes
	bxne r12
	stmfd sp!,{r4-r11,lr}
	ldr lr,=_dirty_tile_bits
	ldr lr,[lr]
1:	mov r12,#0
	sub r2,r2,#0x8000
	mov r2,r2,lsr#4			@the tile
2:	ldmia r1!,{r4-r7}
	ldmia r0!,{r8-r11}
	cmp r4,r8
	cmpeq r5,r9
	cmpeq r6,r10
	cmpeq r7,r11
	beq 3f
	stmdb r0,{r4-r7}
	ldrb r6,[lr,r2,lsr#4]		@a bit for 2 tiles
	and r4,r2,#14
	mov r4,r4,lsr#1
	mov r5,#1
	orr r12,r6,r5,lsl r4
	strb r12,[lr,r2,lsr#4]
3:	add r2,r2,#1
	subs r3,r3,#16
	bne 2b
	cmp r12,#0
	ldrne r1,=fs_dmachg
	strne r12,[r1]
	ldmfd sp!,{r4-r11,lr}
	bx lr
	.ltorg
	.popsection

hdma_flush:	@an HBlank DMA still pending is copied now (all registers kept). Its blocks move here
	@at the start of the line after their HBlank, a line later than on hardware: a game that
	@waits for them on STAT modes sets up its next DMA before the last one moved, and that
	@one went from the new source to the new destination (Anpanman - 5tsu no Tou: three
	@back to back, the third twice, 128 bytes further on: dots on its white squares)
	stmfd sp!,{r0-r3,r12,lr}
	ldrb_ r0,dma_blocks_total
	movs r0,r0,lsl#4
	beq 0f
	ldr r1,=hdma_early		@(waits for the LCD: nothing of it is due)
	ldrb r1,[r1]
	cmp r1,#255
	blne_long DoDma_hdma
	mov r0,#0
	ldr r1,=_dma_blocks_total
	strb r0,[r1]
	ldr r1,=_dma_blocks_remaining
	strb r0,[r1]
0:	ldmfd sp!,{r0-r3,r12,pc}

FF70_W_hdma:	@SVBK, from the start of an HBlank DMA whose source is $D000-$DFFF: Satoru moves the blocks when the last one is
	@due, hardware one a line, each from the bank that is mapped then. So those that are due by now are moved before
	@another bank is mapped (Pokemon Gold and Silver (K) send their Korean letters from bank 2, two blocks, and map
	@bank 1 before Satoru had moved them: there was no text). The others go on, and FF55 counts on: Madden NFL 2000
	@waits for its 0, the last block, and its VBlank handler maps bank 0 and back meanwhile
	stmfd sp!,{r0,r2,r3,r12,lr}
	ldrb_ r1,dma_blocks_total
	cmp r1,#0
	beq 1f
	ldrb_ r1,dma_src+1
	and r1,r1,#0xF0
	cmp r1,#0xD0
	bne 1f
	ldrb_ r1,rambank
	eor r1,r1,r0
	tst r1,#7
	beq 2f
	ldr r2,=hdma_early
	ldrb r2,[r2]
	cmp r2,#255			@(started with the LCD off: none is due)
	beq 2f
	tst cycles,#CYC_LCD_ENABLED	@in the HBlank of a visible line: this line's, too (FF55_hblank)
	beq 3f
	ldrb_ r1,scanline
	cmp r1,#144
	bhs 3f
	ldr_ r3,scanline_oam_position
	cmp cycles,r3
	bge 3f
	add r3,r1,#1
	cmp r2,r3
	blne FF55_hblank
3:	ldrb_ r0,dma_blocks_total
	ldrb_ r1,dma_blocks_remaining
	subs r0,r0,r1
	beq 2f
	strb_ r1,dma_blocks_total
	mov r0,r0,lsl#4
	bl_long DoDma_hdma
	b 2f
1:	ldr r1,=io_write_tbl		@no such DMA any more
	ldr r2,=_FF70W
	str r2,[r1,#0x70*4]
2:	ldmfd sp!,{r0,r2,r3,r12,lr}
	ldr pc,=_FF70W

FF51_W:	@HDMA1  Src High
	ldrb_ r1,dma_blocks_total	@a DMA still pending: copy it first (hdma_flush)
	cmp r1,#0
	beq 9f
	stmfd sp!,{lr}
	bl hdma_flush
	ldmfd sp!,{lr}
9:
	strb_ r0,dma_src+1
	mov pc,lr
FF52_W:	@HDMA2  Src Low
	ldrb_ r1,dma_blocks_total	@a DMA still pending: copy it first (hdma_flush)
	cmp r1,#0
	beq 9f
	stmfd sp!,{lr}
	bl hdma_flush
	ldmfd sp!,{lr}
9:
	bic r0,r0,#0xF
	strb_ r0,dma_src
	mov pc,lr
FF53_W:	@HDMA3  Dest high
	ldrb_ r1,dma_blocks_total	@a DMA still pending: copy it first (hdma_flush)
	cmp r1,#0
	beq 9f
	stmfd sp!,{lr}
	bl hdma_flush
	ldmfd sp!,{lr}
9:
	bic r0,r0,#0xE0
	orr r0,r0,#0x80
	strb_ r0,dma_dest+1
	mov pc,lr
FF54_W:	@HDMA4  Dest Low
	ldrb_ r1,dma_blocks_total	@a DMA still pending: copy it first (hdma_flush)
	cmp r1,#0
	beq 9f
	stmfd sp!,{lr}
	bl hdma_flush
	ldmfd sp!,{lr}
9:
	bic r0,r0,#0xF
	strb_ r0,dma_dest
	mov pc,lr

FF4D_R:	@KEY1 - bit 7, Read current speed of CPU - CGB Mode Only
	ldrb_ r0,doublespeed
	orr r0,r0,#0x7E		@unused bits read as 1
	bx lr
FF4D_W:	@KEY1 - prepare double speed
	ldrb_ r1,doublespeed
	bic r1,r1,#0x7F
	and r0,r0,#1
	orr r0,r0,r1
	strb_ r0,doublespeed
	bx lr

	

 .section .iwram.end.103, "ax", %progbits
	 .byte 0 @joy0state
	 .byte 0 @joy1state
	 .byte 0 @joy2state
	 .byte 0 @joy3state
	 .byte 0 @joy0serial
	 .byte 0 
	 .byte 0
	 .byte 0


	@.end

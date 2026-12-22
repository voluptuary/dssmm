@ Modified in this repository; see Git history for details.
	.section .vram1, "ax", %progbits
@----------------------------------------------------------------------------
@cycles ran out
@----------------------------------------------------------------------------
line0:
	adr_ r2,cpuregs
	stmia r2,{gb_flg-gb_pc,gb_sp}	@save gbz80 state
	
	bl_long line0_work		@in ROM: the window's WY flag, frame_work when it has work
	


@waitformulti
	ldr r1,=REG_P1		@refresh input every frame
	ldrh r0,[r1]
		eor r0,r0,#0xff
		eor r0,r0,#0x300	@r0=button state (raw)
	ldr_ r3,AGBjoypad
	eor r1,r3,r0
	and r1,r1,r0		@r1=button state (0->1)
	str_ r0,AGBjoypad

	ldrb_ r2,dontstop_
	cmp r2,#0
	ldmeqfd sp!,{gb_flg-gb_pc,globalptr,r11,lr}	@exit here if doing single frame:
	bxeq lr							@return to rommenu()

	@----anything from here til line0x won't get executed while rom menu is active---

@	mov r2,#REG_BASE
@	mov r3,#0x0110				;was 0x0310
@	strh r3,[r2,#REG_BLDMOD]	;stop darkened screen,OBJ blend to BG0/1
@	mov r3,#0x1000				;BG0/1=16, OBJ=0
@	strh r3,[r2,#REG_BLDALPHA]	;Alpha values

	b_long gameplay_input
	.pushsection .text, "ax", %progbits
gameplay_input:
	orr r2,r0,r3
	tst r2,#0x300
	beq shoulder_done
	mov r4,r0
	mov r5,r1
	mov r1,r3
	ldr r2,=shoulder_hotkey
	mov lr,pc
	bx r2
	mov r0,r4
	mov r1,r5
shoulder_done:
	ldr lr,=line0x

	adr lr,line0x		@return here after doing L/R + SEL/START

	ldr r2,=joycfg		@the keys that open the menu: L+R, or L+SELECT (Keys menu, joycfg bit 11)
	ldr r2,[r2]
	tst r2,#0x800
	moveq r3,#0x300
	movne r3,#0x204
	and r2,r0,r3
	cmp r2,r3		@both are held (C set, Z set)..
	tsteq r1,r3		@and one of them was pressed now (Z clear)
	ldrhi r1,=ui
	bxhi r1			@do menu

	tst r0,#0x100		@R is held and LEFT or RIGHT pressed now: the screen mode before or the
	tstne r1,#0x30		@next one (ui.c; refreshNESjoypads hides the direction from the game;
	ldrne r1,=display_hotkey	@neither where R is the game's: tilt carts, autofire with R)
	bxne r1

	ands r3,r0,#0x300		@if either L or R is pressed (not both)
	eornes r3,r3,#0x300
	bicne r0,r0,#0x0c		@	hide sel,start from NES
	str_ r0,XGBjoypad
	beq line0x		@skip ahead if neither or both are pressed

@	tst r0,#0x200
@	tstne r1,#4		;L+SEL for BG adjust
@	ldrne r2,adjustblend
@	addne r2,r2,#1
@	strne r2,adjustblend

	@(L+START no longer switches the speed: only the menu's VSync entry does)

	tst r0,#0x100		@R?
	tstne r1,#8		@START:
	ldrne r1,=quickload_key	@(sram.c: if switched on in the Load menu)
	bxne r1

	tst r0,#0x100		@R?
	tstne r1,#4		@SELECT:
	ldrne r1,=quicksave_key	@(sram.c: if switched on in the Save menu)
	bxne r1
line0x:
	bl_long refreshNESjoypads	@Z=1 if communication ok

#if JOYSTICK_READ_HACKS
	@joystick speed hacks
	mov r1,#-64
	strb_ r1,joy_read_count
#endif

@	bne waitformulti	;waiting on other GBA..

	ldr_ r0,AGBjoypad
	ldr_ r2,fiveminutes_		@sleep after 5/10/30 minutes of inactivity
	cmp r0,#0				@(left out of the loop so waiting on multi-link
	ldrne_ r2,sleeptime_		@doesn't accelerate time)
	subs r2,r2,#1
	str_ r2,fiveminutes_
	bleq_long suspend

	mov r1,#0
	strb_ r1,scanline		@reset scanline count
	ldr r0,=cgbp_scan		@and the next BG palette write is its line's first: the last
	mov r2,#0xFF			@VBlank line counts as line 0 already (toLineZero), so what
	strb r2,[r0]			@is written in its HBlank is "for line 1", like the first
					@write of line 0's HBlank, which has to be seen (cgbp_newline)
@	bl newframe		@display update

	@now do double speed vblank stuff:
	ldr_ r0,doubletimer_
	tst r0,#0x01
	blne_long updatespeed

	adr_ r0,cpuregs
	ldmia r0,{gb_flg-gb_pc,gb_sp}	@restore GB-Z80 state

@	ldrb r1,lcdctrl		;not liked by SML.
@	tst r1,#0x80
	ldr r1,=lcdstat
	ldrb r0,[r1]		@
	and r2,r0,#0xFC		@reset lcd mode flags (vblank/hblank/oam/lcd)
	cmp r0,r2
	strneb r2,[r1]		@
	strneb r2,[r1,#-12] @FIXME

	ldr_ r0,cyclesperscanline
	add cycles,cycles,r0

	ldr r0,=line1_to_71
	str_ r0,nexttimeout

	adrl_ r1,FF41_R_function
	ldr r0,[r1]
@	ldr r0,=FF41_R
	ldr r1,=FF41_R_ptr
	str r0,[r1]

	ldr_ pc,scanlinehook

 .section .iwram.3, "ax", %progbits

line1_to_71: @------------------------
	ldr_ r0,cyclesperscanline
	add cycles,cycles,r0

	ldrb_ r1,scanline
	add r1,r1,#1
	strb_ r1,scanline
mode3_hook_a:	mov r0,r0		@gamespecific.s: bl mode3_band_hook (Pocket Love 2)
	cmp r1,#75		@was 71
	ldrmi_ pc,scanlinehook
@--------------------------------------------- between 71 and 72

	ldrb_ r0,lcdctrl
	strb_ r0,lcdctrl0midframe		@Chase HQ likes this
	
	ldrb_ r0,sgb_mask
	movs r0,r0
	bleq_long copy_gbc_palette
	
	@@@
	@@@bl gbc_chr_update
	@@@

	adr addy,line72_to_143
	str_ addy,nexttimeout
	ldr_ pc,scanlinehook
line72_to_143: @------------------------
	ldr_ r0,cyclesperscanline
	add cycles,cycles,r0

	ldrb_ r1,scanline
	add r1,r1,#1
	strb_ r1,scanline
mode3_hook_b:	mov r0,r0		@gamespecific.s: bl mode3_band_hook (Pocket Love 2)
	cmp r1,#143
	ldrmi_ pc,scanlinehook

	adr addy,line144
	str_ addy,nexttimeout
	ldr_ pc,scanlinehook

	.pushsection .iwram.3
line144: @------------------------
#if SPEEDHACKS_NEW
	@quick hack finder code
	
	ldrb_ r0,quickhackcounter	@every 3rd or 4th frame: quickhack_frame (ROM)
	add r0,r0,#1
	strb_ r0,quickhackcounter
	tst r0,#3
	bleq_long quickhack_frame
#endif	
	ldrb_ r0,doubletimer_
	tst r0,#1
	blne_long updatespeed
	bl newframe_vblank
@	stmfd sp!,{r0-addy,lr}

@ [ BUILD <> "DEBUG"
@	ldrb r2,novblankwait
@	teq r2,#1
@	beq l03
@l01
@	mov r0,#0				;don't wait if not necessary
@	mov r1,#1				;VBL wait
@	swi 0x040000			; Turn of CPU until IRQ if not too late allready.
@	teq r2,#2				;Check for slomo
@	moveq r2,#0
@	beq l01
@l03
@ ]
@	ldmfd sp!,{r0-addy,lr}


	ldr_ r0,fpsvalue
	add r0,r0,#1
	str_ r0,fpsvalue



@ [ DEBUG
@	mov r1,#REG_BASE			;darken screen during GB vblank
@	mov r0,#0x00f1
@	strh r0,[r1,#REG_BLDMOD]
@	ldrh r0,[r1,#REG_VCOUNT]
@	mov r1,#19
@	bl debug_
@ ]
	tst cycles,#CYC_LCD_ENABLED
	@ldrb_ r0,lcdctrl		@LCD turned on?
	@tst r0,#0x80
	beq novbirq
	b_long vbl_irq		@STAT mode 1, 1=VBL (and line 143's HBlank STAT first, if enabled)
vbl_irq_ret:
novbirq:
	mov r0,#24*CYCLE
	add cycles,cycles,r0

	mov r1,#144
	strb_ r1,scanline

	adr addy,VBL_Hook
	str_ addy,nexttimeout
	b _GO
VBL_Hook:
	ldr_ r0,cyclesperscanline
	sub r0,r0,#24*CYCLE
	add cycles,cycles,r0

	adr addy,line145_to_end
	str_ addy,nexttimeout
	ldr_ pc,scanlinehook
line145_to_end: @------------------------
	ldr_ r0,cyclesperscanline
	add cycles,cycles,r0

	ldrb_ r1,scanline
	add r1,r1,#1
	strb_ r1,scanline
	cmp r1,#153				@last scanline
	ldrmi_ pc,scanlinehook
	
#if !EARLY_LINE_0
	ldr addy,=line0
	str_ addy,nexttimeout
	ldr_ pc,scanlinehook
#else
	sub cycles,cycles,r0
toLineZero_modify1:
	adds cycles,cycles,#16*CYCLE  @8 for non-double speed mode
	
	@bmi toLineZero
	adr addy,toLineZero
	str_ addy,nexttimeout
	ldr_ pc,scanlinehook
	
toLineZero:
	@line 0, but still in Vblank state
	mov r0,#0
	strb_ r0,scanline
@	bl_long newframe	@display update
	
	ldr_ r0,cyclesperscanline
toLineZero_modify2:
	sub r0,r0,#16*CYCLE  @8 for non-double speed mode
	add cycles,cycles,r0
	ldr addy,=line0
	str_ addy,nexttimeout
	ldr_ r0,frame
	add r0,r0,#1
	str_ r0,frame
#if PERF_COUNTER
	ldr r1,=0x4000108
0:	ldrh r2,[r1,#4]		@TM3 high, TM2 low, TM3 again in case TM2 overflowed in between
	ldrh r0,[r1]
	ldrh addy,[r1,#4]
	cmp r2,addy
	bne 0b
	orr r0,r0,r2,lsl#16
	ldr r1,=perf_cycles
	str r0,[r1]
	ldr r1,=perf_jrcount
	ldr r0,[r1]
	ldr r1,=perf_jrcount_latched
	str r0,[r1]
#endif
	bl_long timer_line_back		@this short line and line 153 are one line for DIV and TIMA
	ldr_ pc,scanlinehook
#endif

	.pushsection .text
timer_line_back:	@toLineZero, once a frame: checkTimerIRQ adds a whole line at every line event, and the
	@frame has 155 of them (line 153 is 16 cycles, the VBlank line 0 the rest): DIV and TIMA ran
	@1/154 fast (DIV 0.65 % ahead of mGBA; rtc3test measured a second as 985 ms, div_write_trigger
	@failed). Take one line back; TIMA only where it cannot pass below zero.
	@r0-r2, addy free
	ldr_ r1,timercyclesperscanline
	ldr_ r0,dividereg
	sub r0,r0,r1,lsl#12
	str_ r0,dividereg
	ldrb_ r2,timerctrl
	tst r2,#0x4
	bxeq lr
	ands r2,r2,#3
	moveq r2,#4
	mov r0,#18
	sub r2,r0,r2,lsl#1
	mov r1,r1,lsl r2
	ldr_ r0,timercounter
	subs r0,r0,r1
	strcs r0,[globalptr,#timercounter]
	bx lr
	.popsection
	.pushsection .text
vbl_irq:	@line144, LCD on: STAT reads mode 1, raise VBlank. Line 143's HBlank STAT came at its
	@HBlank (stat_line_irq), before this, as on hardware. (Once a frame: ROM)
	adrl_ r1,FF41_R_vblank_function
	ldr r0,[r1]
	ldr r1,=FF41_R_ptr
	str r0,[r1]
	ldr r1,=lcdstat
	ldrb r0,[r1]		@vbl flag
	and r0,r0,#0xFC
	orr r0,r0,#0x01
	strb r0,[r1]		@vbl flag
	strb r0,[r1,#-12] @FIXME
	ldrb_ r0,gb_if
	orr r0,r0,#0x01		@1=VBL
	strb_ r0,gb_if
	mov r0,#0
	strb_ r0,hblank_inline	@no stale line number into the next frame
	@The VBlank interrupt is taken 24 cycles into line 144 (VBL_Hook; from Goomba): a loop polling LY
	@for 144 with the interrupt on reads it first (LEGO Racers, lcd.s ff44_want_ge; Kandume Monsters
	@(J), whose handler takes over 10 lines: after it LY is small again). But a RETI that ran past the
	@end of line 143 has looked for interrupts just before this raised VBlank: on hardware the
	@interrupt comes right behind that RETI. With 24 cycles to go Gex - Enter the Gecko as a GB ran
	@nop / ld a,(flag) of its wait first, took the interrupt before the and a, went back to HALT with
	@the flag set and, having just switched the LCD off, never woke. 4 cycles then (VBL_Hook4)
	ldrb_ r1,reti_late		@(gbz80.s _D9)
	strb_ r0,reti_late
	and r2,gb_pc,#0xFF
	cmp r1,r2
	ldrne pc,=vbl_irq_ret
	add cycles,cycles,#4*CYCLE
	mov r1,#144
	strb_ r1,scanline
	adr addy,VBL_Hook4
	str_ addy,nexttimeout
	ldr pc,=_GO
VBL_Hook4:
	ldr_ r0,cyclesperscanline
	sub r0,r0,#4*CYCLE
	add cycles,cycles,r0
	ldr addy,=line145_to_end
	str_ addy,nexttimeout
	ldr_ pc,scanlinehook
	.ltorg

lyc_changed:	@from checkScanlineIRQ: the LY=LYC bit changed (twice a frame at most)
	ldr r1,=lcdstat
	strb r2,[r1]
	strb r2,[r1,#-12] @FIXME
	@has it turned on, and interrupts are enabled?
	tst r2,#4
	tstne r2,#0x40
	ldreq pc,=lyc_checked
	ldrb_ r0,gb_if
	orr r0,r0,#0x02		@2=LCD STAT
	strb_ r0,gb_if
	ldr pc,=lyc_checked		@(stat_line_irq: no HBlank STAT on this line, nor late at the next)

stat_late:	@stat_line_irq: the previous line's HBlank STAT, now. A CPU in HALT wakes: the line is split
	ldrb_ r0,gb_if
	orr r0,r0,#0x02		@2=LCD STAT
	strb_ r0,gb_if
	ldr r0,=mode0_start
	ldr r0,[r0]			@T
	ldr pc,=hblank_split
	.ltorg

	.pushsection .iwram.3, "ax", %progbits	@every line in games with an HBlank STAT interrupt
stat_line_irq:	@from checkScanlineIRQ at a visible line's start, HBlank or mode 2 STAT interrupt
	@enabled. r2=lcdstat. Satoru has no mid-line events, so it used to raise a line's HBlank
	@STAT at the start of the next line, when STAT reads mode 2 and LY=LYC compares the next
	@line: handlers that check STAT for mode 0 and LY=LYC (Polished Crystal's window split on
	@its summary screens) never acted. Now the HBlank STAT comes at the line's HBlank: a CPU
	@waiting in HALT skips there, otherwise the line is split there (hblank_split).
	ldrb_ r1,scanline
	tst r2,#0x20			@mode 2 interrupt: at the line start
	bne 2f
	and r0,r2,#0x44			@LY=LYC with its interrupt on: the STAT line is high for the whole
	cmp r0,#0x44			@line, mode 0 is no rising edge, no interrupt (STAT blocking; Mary-Kate
	addeq r1,r1,#1			@& Ashley - Crush Course, LYC 0: its HBlank handler ran once too often
	beq 5f				@a frame and every line had the palettes of the next)
	@the previous line's HBlank, late, if it was not raised at its HBlank (the interrupt was
	@enabled during that line, as Rayman 2's LY=LYC handler at line 127 does): stat_late, in ROM
	ldrb_ r0,hblank_inline
	cmp r1,#0
	cmpne r0,r1
	ldrne pc,=stat_late		@(a STAT interrupt is due now: on at hblank_split)
	ldr r0,mode0_start		@T: STAT reads mode 0 below T
	ldrb r2,[gb_pc]
	cmp r2,#0x76			@HALT?
	bne hblank_split
	ldrb_ r2,gb_ie
	tst r2,#0x02			@and it wakes on STAT
	beq hblank_split
	ldr_ r2,cyclesperscanline
	sub r0,r2,r0
	sub cycles,cycles,r0		@nothing runs until then: to the start of mode 0
	add r1,r1,#1
	b 3f
2:	tst r2,#0x40			@LY=LYC interrupt on and the line before matched: the STAT line
	beq 4f				@is still high when mode 2 starts (STAT blocking), no rising edge,
	ldrb_ r0,lcdyc			@no interrupt (Montezuma's Return: its handler then ran a line
	add r0,r0,#1			@late from line 120 on and the game froze)
	cmp r0,r1
	ldreq pc,=noScanlineIRQ
4:	mov r1,#0
3:	ldrb_ r0,gb_if
	orr r0,r0,#0x02		@2=LCD STAT
	strb_ r0,gb_if
5:	strb_ r1,hblank_inline
	ldr pc,=noScanlineIRQ

hblank_split:	@r0=T: cycles counts down to T instead of 0 until hblank_irq. Meanwhile
	@STAT reads come from FF41_R_split and nothing is in HBlank (scanline_oam_position 0)
	sub cycles,cycles,r0
	ldr r0,=hblank_irq
	str_ r0,nexttimeout
	ldr r0,=FF41_R_split
	ldr r1,=FF41_R_ptr
	str r0,[r1]
	mov r0,#0
	str_ r0,scanline_oam_position
	ldr pc,=noScanlineIRQ
	.ltorg
	.popsection

hblank_split_now:	@from FF41_W_: HBlank STAT turned on during a visible line. r1=old STAT,
	@r2=new; r0,r3=?. Splits the line at its HBlank unless that has passed or the line's
	@timing is taken already (a split, or an interrupt delay hack in nexttimeout)
	tst r2,#0x20			@mode 2 interrupt on as well: left as it was
	bxne lr
	ldr_ r0,nexttimeout
	ldr r3,=line1_to_71
	cmp r0,r3
	ldrne r3,=line72_to_143
	cmpne r0,r3
	ldrne r3,=line144
	cmpne r0,r3
	bxne lr
	ldr r0,=mode0_start		@T, as in stat_line_irq
	ldr r0,[r0]
	cmp cycles,r0			@HBlank already?
	bxlt lr
	sub cycles,cycles,r0
	ldr r0,=hblank_irq
	str_ r0,nexttimeout
	ldr r0,=FF41_R_split
	ldr r3,=FF41_R_ptr
	str r0,[r3]
	mov r0,#0
	str_ r0,scanline_oam_position
	bx lr

serial_internal:	@from checkTimerIRQ: a transfer on the internal clock is running
	@8 bits at 8192 Hz take 4096 cycles, some 9 lines: count 8 line ends in bits 2-4 of stctrl
	@(read as 1, _FF02R; cleared by _FF02W). A game that starts the transfer and then clears
	@its "done" flag before it waits must not get the interrupt on the same line (Shin Nihon
	@Pro Wrestling Tokon Sanjushi hung at its logo after Start)
	ldrb_ r0,stctrl
	add r0,r0,#0x04
	tst r0,#0x20
	streqb_ r0,stctrl
	ldreq pc,=checkMasterIRQDelayed
	ldrb_ r1,gb_if		@IRQ flags
	orr r1,r1,#8		@8=Serial
	strb_ r1,gb_if
	mov r0,#0xFF		@no GB attached: 1s were shifted in
	strb_ r0,serialdata
	ldrb_ r0,stctrl
	and r0,r0,#0x43		@Clear Serial Transfer flag (and the line count).
	strb_ r0,stctrl
	ldr pc,=checkMasterIRQDelayed


	.pushsection .iwram.3, "ax", %progbits	@STAT polling on split lines (Pokémon Prism)
FF41_R_split:	@STAT before HBlank on a split line: mode 2, then mode 3 (never mode 0)
	ldr r1,=lcdstat
	ldrb r0,[r1]
	orr r0,r0,#0x03
	ldr_ r1,cyclesperscanline
	cmp r1,#SINGLE_SPEED
	moveq r2,#(456-80-204)*CYCLE
	movne r2,#(456-80-204)*CYCLE*2
	cmp cycles,r2			@mode 2 (OAM search) the first 80 dots
	bicge r0,r0,#0x01
	bx lr
	.popsection

	.pushsection .iwram.3, "ax", %progbits
hblank_irq:	@the split line's HBlank: back to the line's timing, raise STAT
	ldr r0,mode0_start		@T
	add cycles,cycles,r0
	ldrb_ r1,scanline		@the next line's handler, as the line handlers chain them
	cmp r1,#75
	ldrlt r0,=line1_to_71
	ldrge r0,=line72_to_143
	cmp r1,#143
	ldreq r0,=line144
	str_ r0,nexttimeout
	adrl_ r2,FF41_R_function
	ldr r0,[r2]
	ldr r2,=FF41_R_ptr
	str r0,[r2]
	ldr_ r0,cyclesperscanline
	cmp r0,#SINGLE_SPEED
	moveq r0,#SINGLE_SPEED_SCANLINE_OAM_POSITION
	movne r0,#DOUBLE_SPEED_SCANLINE_OAM_POSITION
	str_ r0,scanline_oam_position
	add r1,r1,#1
	strb_ r1,hblank_inline
	ldr r0,=lcdstat
	ldrb r0,[r0]
	tst r0,#0x08			@still enabled, LCD still on?
	tstne cycles,#CYC_LCD_ENABLED
	ldreq pc,=_GO
	ldrb_ r0,gb_if
	orr r0,r0,#0x02		@2=LCD STAT
	strb_ r0,gb_if
	ldr pc,=checkMasterIRQ
mode0_start:	.word 204*CYCLE		@cycles left in a line when mode 0 starts: FF41_modify1's threshold (updatespeed, mode3_sprites)
	.ltorg
	.popsection
	.ltorg
	.popsection

immediate_check_irq:
	ldrb_ r0,gb_ie		@0xFFFF=Interrupt Enable.
	ldrb_ r1,gb_if
	ands r1,r1,r0
	tstne cycles,#CYC_IE
	bxeq lr
	b_long immediate_check_irq_2
@	ldrb_ r0,gb_ime
@	movs r0,r0
@	bxeq lr
	@different ugly hack which doesn't mess up timing,
	@this is necessary because satoru must finish executing its instruction before checking for GB interrupts
	.pushsection .text
immediate_check_irq_2:
	ldr_ r0,nexttimeout
	@don't override checkMasterIRQ_minus12
	ldr r1,=checkMasterIRQ_minus12
	cmp r0,r1
	bxeq lr
	sub cycles,cycles,#1024*CYCLE  @this just makes it go somewhere else instead of the next instruction
	
	str_ r0,nexttimeout_alt
	ldr r1,=no_more_irq_hack
	str_ r1,nexttimeout
	bx lr

no_more_irq_hack:
	add cycles,cycles,#1024*CYCLE
	ldr_ r0,nexttimeout_alt
	str_ r0,nexttimeout
	b_long checkIRQ
	.popsection


@----------------------------------------------------------
default_scanlinehook:
checkScanlineIRQ:
default_scanlinehook_nohblank:
    ldrb_ r1,dma_blocks_total
    cmp r1,#0
    ldrne pc,=tick_hdma  @ Mid-hdma (rare): handled out of line (ROM), returns to _checkScanlineIRQ.
_checkScanlineIRQ:
	tst cycles,#CYC_LCD_ENABLED
	beq noScanlineIRQ
	
	@do LC==LYC test
	ldrb_ r1,scanline
	ldrb_ r0,lcdyc
	cmp r0,r1
	ldrb r0,lcdstat
	@LY==LYC bit must change from 0 to 1 to trigger an LY==LYC interrupt
	orreq r2,r0,#4
	bicne r2,r0,#4
	cmp r2,r0
	@ne if LYC bit has changed (rare: handled out of line, in ROM)
	ldrne pc,=lyc_changed
lyc_checked:
	@in vblank?  no Hblank or Mode 2 IRQ
	tst r2,#0x01
	bne noScanlineIRQ
	@Hblank IRQ or Mode 2 IRQ enabled? (stat_line_irq in ROM, comes back to noScanlineIRQ)
	tst r2,#0x28
	ldrne pc,=stat_line_irq
noScanlineIRQ:
@------------------

@------------------
checkTimerIRQ:
	ldr_ r2,timercyclesperscanline
	
	ldr_ r0,dividereg
	add r0,r0,r2,lsl#12		@256th cycles.
	str_ r0,dividereg

	ldrb_ r1,timerctrl
	tst r1,#0x4
	beq noTimer
	ands r1,r1,#3
	moveq r1,#4
	mov r0,#18
	sub r1,r0,r1,lsl#1
	@timercounter is TIMA<<24 half a line ahead (_FF05W), so the IRQ comes at the line
	@start nearest the overflow
	ldr_ r0,timercounter
	adds r0,r0,r2,lsl r1
	bcc noTimerIRQ
	ldrb_ r1,gb_if
	orr r1,r1,#0x04		@4=Timer
	strb_ r1,gb_if
	ldrb_ r1,timermodulo
	add r0,r0,r1,lsl#24	@keep the ticks past the overflow
noTimerIRQ:
	str_ r0,timercounter
noTimer:
	ldrb_ r1,stctrl
	and r1,r1,#0x81
	cmp r1,#0x81		@Are going to transfer on internal clock?
	ldreq pc,=serial_internal	@rare (link transfers): in ROM
checkMasterIRQDelayed:
	tst cycles,#CYC_IE
	beq _GO
checkIRQDelayed:
	ldrb_ r0,gb_ie
	ldrb_ r1,gb_if
	ands r0,r0,r1
	beq _GO
	
	tst cycles,#CYC_HALTED		@halted (the flag), or a HALT at PC: Satoru sees interrupts due at a
	bne 1f				@line's start or split only after the instruction that ran past it,
	ldrb r2,[gb_pc]			@so one due as a HALT is reached counts as due in it: it runs and
halt_at_pc_cmp:				@wakes at once (Thunderbirds' hi-colour HALT per line)
	cmp r2,#0x76			@gamespecific.s: cmp r2,#0x100 (never) for a game that needs it taken
	bne 2f				@before the HALT (Star Wars Episode I's 30 fps loop)
1:	add gb_pc,gb_pc,#1
	bic cycles,cycles,#CYC_HALTED
	b irqGBZ80_nothalt
2:

	ldr_ r12,cyclesperscanline
	sub r12,r12,#8*CYCLE
	subs r12,cycles,r12
	bmi irqGBZ80_nothalt
	mov cycles,r12
	
	ldrb r0,lcdstat
	orr r0,r0,#2
	strb r0,lcdstat
	
	ldr_ r0,nexttimeout
	str_ r0,nexttimeout_alt
	adr r0,checkMasterIRQ_minus12
	str_ r0,nexttimeout
	b _GO

	.pushsection .text
tick_hdma:
	@HBlank DMA moves on in the HBlank of lines 0-143 only: none during VBlank, so a game
	@polling FF55 after its VBlank handler still sees the last block (A Bug's Life waits for
	@"and $7F" = 0 and hung when the last block went in VBlank). LCD off: one a line, as before
	ldr r1,=hdma_early		@the line before moved its block already (FF55_R in its HBlank)
	ldrb r2,[r1]
	cmp r2,#0
	movne r2,#0
	strneb r2,[r1]
	ldrne pc,=_checkScanlineIRQ
	tst cycles,#CYC_LCD_ENABLED
	beq 0f
	ldrb_ r1,scanline
	cmp r1,#144
	ldrhs pc,=_checkScanlineIRQ
0:
    @ Decrement _dma_blocks_remaining
    ldr r1,=_dma_blocks_remaining
    ldrb r2,[r1]
    sub r2,r2,#1
    strb r2,[r1]
    
    @ If _dma_blocks_remaining == 0, call DoDma
    cmp r2,#0
    ldrne pc,=_checkScanlineIRQ
    @ Fall through to call_dodma
call_dodma:
    @ Call DoDma
    
    stmfd sp!,{r0-r12,lr}
    ldrb_ r0,dma_blocks_total
    lsl r0,r0,#4
    bl_long DoDma_hdma  @ Call DoDma if we're doing HDMA (ROM banks as it started)
    ldmfd sp!,{r0-r12,lr}
    
    @ Set _dma_blocks_remaining and _dma_blocks_total to 0
    mov r2,#0
    ldr r1,=_dma_blocks_remaining
    strb r2,[r1]
    ldr r1,=_dma_blocks_total
    strb r2,[r1]
    ldr pc,=_checkScanlineIRQ
	.ltorg
	.popsection

checkMasterIRQ_minus12:
	ldrb r0,lcdstat
	bic r0,r0,#2
	strb r0,lcdstat

	ldr_ r0,cyclesperscanline
	add r0,#8*CYCLE
	add cycles,cycles,r0
	ldr_ r0,nexttimeout_alt
	str_ r0,nexttimeout
	@proceed to checkMasterIRQ
	
@----------------------------------------------------------
checkMasterIRQ:
@----------------------------------------------------------
	tst cycles,#CYC_IE
	@ldrb_ r2,gb_ime
	@tst r2,#1
	beq _GO
@----------------------------------------------------------
checkIRQ:
@----------------------------------------------------------
	ldrb_ r0,gb_ie
	ldrb_ r1,gb_if
	ands r0,r0,r1
	beq _GO
@----------------------------------------------------------
irqGBZ80:
@----------------------------------------------------------
	tst cycles,#CYC_HALTED		@halted: the flag, not a HALT at PC. An interrupt due as the instruction
	addne gb_pc,gb_pc,#1		@before a HALT ends (here: right after EI or an IE/IF write) is taken
	bicne cycles,cycles,#CYC_HALTED	@before the HALT, which runs on return (age ei-halt). Line events: checkIRQDelayed
irqGBZ80_nothalt:
	bic cycles,cycles,#CYC_IE
@	mov r2,#0				@disable IRQ
@	strb_ r2,gb_ime

	tst r0,#0x01			@VBlank
	movne r2,#0x40
	bicne r1,r1,#0x01		@clear the IRQ flag
	bne doIRQ

	tst r0,#0x02			@LCD Stat
	movne r2,#0x48
	bicne r1,r1,#0x02		@clear the  IRQ flag
	bne doIRQ

	tst r0,#0x04			@Timer
	movne r2,#0x50
	bicne r1,r1,#0x04		@clear the  IRQ flag
@	bne doIRQ
	beq_long _irqGBZ80_
	@10 instructions moved to .text section
@	tst r0,#0x08			@Serial
@	movne r2,#0x58
@	bicne r1,r1,#0x08		@clear the  IRQ flag
@	bne doIRQ
@
@	tst r0,#0x10			@Joypad
@	movne r2,#0x60
@	bicne r1,r1,#0x10		@clear the  IRQ flag
@	bne doIRQ
@
@	and r1,r1,#0x1f			@unknown IRQ?
@	mov r2,#0x40

doIRQ:
	strb_ r1,gb_if
	str_ gb_pc,irq_pc		@for quickhackfinder: a game waiting in a loop is taken from it here
	ldr_ r0,lastbank
	sub r0,gb_pc,r0
	mov gb_pc,r2			@get IRQ vector

	push16_novram					@save PC
	cmp gb_sp,#0xFFFE0000		@SP was $0000/$0001: the push wrote IE ($FFFF)
	ldrhs pc,=ie_push
doIRQ_pushed:
	encodePC_afterpush16

	fetch 20
	.ltorg

.pushsection .text
#if SPEEDHACKS_NEW
@----------------------------------------------------------------------------
quickhack_frame:	@from line144, every 3rd or 4th frame: quickhackfinder (speedhack.c) gets what use the
	@hacks were in these frames, takes out what is not worth its cost and looks for wait
	@loops where the CPU is and where the last interrupt was taken. r0-r2,r12 = ?
@----------------------------------------------------------------------------
	mov r0,#0
	stmfd sp!,{r3,lr}
	adr_ r1,cpuregs
	stmia r1,{gb_flg-gb_pc,gb_sp}
	ldrb_ r2,quickhackused		@the first was used
	ldr_ r3,speedhack_uses2
	strb_ r0,quickhackused
	str_ r0,speedhack_uses2
	mov r0,gb_pc
	ldr_ r1,lastbank
	blx_long quickhackfinder
	strb_ r0,quickhackcounter	@0: again in 4 frames, 1: in 3
	ldmfd sp!,{r3,pc}
#endif
@----------------------------------------------------------------------------
line0_work:	@from line0, every frame. r0,r1 = ?
@----------------------------------------------------------------------------
	ldrb_ r0,lcdctrl		@line 0 starts with the window on and WY 0: WY is met for this frame
	ldrb_ r1,windowY		@(lcd.s entermode1_n). What newmode noted in VBlank does not count.
	and r0,r0,#0x20
	cmp r1,#0
	movne r0,#0
	mov r0,r0,lsr#5
	strb_ r0,wy_met
	@per-line sprites: the OAM writes go through objl_learn_W (lcd.s) only during the lines,
	@while learning or in band mode (not in full screen); ob_frame unhooks them at line 144.
	@VBlank, where most games write their sprites, costs nothing (Tomb Raider, Pang)
	ldr r0,=objl_state
	ldrb r0,[r0,#OL_MODE]
	ldr r2,=OBJL_LEARN_OFF
	cmp r0,#0
	ldreq r2,=OBJL_LEARN_ON
	cmp r0,#3
	bne 0f
	ldr_ r0,scanlinehook
	ldr r1,=full_line_hook
	cmp r0,r1
	ldrne r1,=fs_idle_hook
	cmpne r0,r1
	ldrne r2,=OBJL_LEARN_ON
0:	ldr r0,=objl_learning
	str r2,[r0]
	ldr r2,=objl_learn_W		@(objl_learn_lit: full screen has fs_oam_W there for the rest of
	str r2,[r0,#12]			@a frame with OAM writes during its lines, objl_band)
	ldrb_ r0,autoborderstate	@SGB border reboot pending (1), or the auto save counting down:
	ldrb_ r1,autosave_wait		@frame_work (otherwise nothing to do)
	cmp r0,#1
	orreq r1,r1,#1
	movs r1,r1
	bxeq lr
@----------------------------------------------------------------------------
frame_work:	@from line0, once per frame while autoborderstate is 1 or autosave_wait is set
@----------------------------------------------------------------------------
	stmfd sp!,{lr}
	ldrb_ r0,autoborderstate
	cmp r0,#1
	bne 0f
	ldrb_ r0,dontstop_		@the game runs (not the ROM menu's preview):
	cmp r0,#0
	blxne_long autoborder_frame	@loading screen, no sound, unthrottled (main.c)
	ldr_ r0,frame
	ldr_ r1,auto_border_reboot_frame
	cmp r0,r1
	blge_long loadcart_after_sgb_border
0:	@Auto save: pack the cart RAM once the game has kept it disabled for autosave_wait frames
	@(RamEnable starts the count), not at every disable: games that switch cart RAM on and
	@off for every few bytes (Polished Crystal's new game) would otherwise pack it thousands
	@of times
	@A count that runs starts again in a frame with a cart RAM write: the save comes 30 frames
	@after the last one (Robopon, HuC-3, writes in nearly every frame). sram_W4 sets
	@sram_dirty_flag to 1 at each write and this makes it 2: the count is not restarted by the
	@write itself, which cost every game that works in 32KB of cart RAM 4 instructions in ROM a
	@write (Zen-Nihon Shounen Soccer Taikai: 4.4k cycles a frame, 92.6 -> 90.3 % of full speed)
	ldrb_ r0,autosave_wait
	cmp r0,#0
	ldmeqfd sp!,{pc}
	ldr r1,=sram_dirty_flag
	ldrb r2,[r1]
	cmp r2,#1
	moveq r2,#2
	streqb r2,[r1]
	moveq r0,#30
	subs r0,r0,#1
	strb_ r0,autosave_wait
	ldmnefd sp!,{pc}
	ldrb_ r0,mapperdata+2		@cart RAM still disabled?
	and r0,r0,#0x0F
	cmp r0,#0x0A
	bne 1f
	ldr_ r0,memmap_tbl+0		@enabled again: its next disable starts a new count. Not
	ldrb r0,[r0,#0x147]		@on a HuC-3 cart ($FE; mappers.s huc3mode): Robopon has
	cmp r0,#0xFE			@cart RAM on in nearly every frame, and the count ran from
	ldmnefd sp!,{pc}		@its last write (sram_W4)
1:
	ldr r1,=sram_dirty_flag
	ldrb r1,[r1]
	movs r1,r1
	ldmeqfd sp!,{pc}
	ldr r1,=auto_save_sram_hook
	mov lr,pc
	bx r1
	ldmfd sp!,{pc}

_irqGBZ80_:
	tst r0,#0x08			@Serial
	movne r2,#0x58
	bicne r1,r1,#0x08		@clear the  IRQ flag
	bne_long doIRQ

	tst r0,#0x10			@Joypad
	movne r2,#0x60
	bicne r1,r1,#0x10		@clear the  IRQ flag
	bne_long doIRQ

	and r1,r1,#0x1f			@unknown IRQ?
	mov r2,#0x40
	b_long doIRQ

ie_push:	@in: gb_pc=vector, gb_sp=new SP, addy=memmap base for $Fxxx, r0=PC high byte
	add r1,addy,#0xFF00
	ldrb r1,[r1,#0xFF]		@the pushed byte now in $FFFF
	strb_ r1,gb_ie
	cmp gb_sp,#0xFFFF0000
	beq 2f				@only the low byte hit IE: the interrupt was already chosen
	@the high byte is pushed before the vector is chosen: pick again with the new IE
	sub r2,gb_pc,#0x40
	mov r2,r2,lsr#3
	mov r0,#1
	mov r0,r0,lsl r2		@bit of the interrupt being dispatched
	ldrb_ r2,gb_if
	orr r2,r2,r0			@IF as it was before acknowledging
	and r0,r2,r1
	ands r0,r0,#0x1F
	moveq gb_pc,#0			@nothing enabled any more: jump to $0000, IF untouched
	beq 1f
	mov gb_pc,#0x40
0:	movs r0,r0,lsr#1		@lowest pending bit = highest priority
	addcc gb_pc,gb_pc,#8
	bcc 0b
	sub r0,gb_pc,#0x40
	mov r0,r0,lsr#3
	mov r1,#1
	bic r2,r2,r1,lsl r0		@acknowledge the new choice
1:	strb_ r2,gb_if
2:	adr_ r2,memmap_tbl
	ldr pc,=doIRQ_pushed
	.ltorg
.popsection


 .section .iwram.end.105, "ax", %progbits
@----------------------------------------------------------------------------
fiveminutes: .word 0x7F000000 @fiveminutes_
sleeptime: .word 0x7F000000 @sleeptime_
dontstop: .byte 0 @dontstop_
g_hackflags: .byte 0 @hackflags
g_hackflags2: .byte 0 @hackflags2
 .byte 0
@----------------------------------------------------------------------------

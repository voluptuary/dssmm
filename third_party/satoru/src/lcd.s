/* Original project: Satoru by Excalica, GPL-2.0, see LICENSE. DSSMM modification: refresh to Merkin’s Mix v1.13 and retain the dated DSSMM runtime adjustments below. Date: 2026-12-18. */
@ Modified in this repository; see Git history for details.
@TODO:
@Workaround for screen garbage on UI

@check all reset code, and make sure it's resetting everything!!!

@option to use color 0 as border color
@Fix the damn UI shaking, fix the darkened UI when changing between SGB and non SGB
@Still a couple bugs involving applying the ui/border

@newer todo:
@fix flickering???

@SGB STUFF:
@do SGB colors correctly
@do sgb attributes

@other border stuff:
@custom borders



@TODO:
@* = written, + = tested
@fake bios, init sound like the real bios
@fix STOP instruction
@Save options per game, like palette, double speed mode
@Custom palettes
@Palette changes per line using vcount, may up to 4 palettes per frame total
@Savestates
@Real HDMA
@re-add GBAMP support
@Possibly separate gbz80 core from gb system stuff?
@Port to NDS
@ROM Compression

@dma: scrolling, dispcnt, bgXcnt, windowx
@border GFX takes up 1E00 bytes [240 tiles] per border

@vram usage:
@1a
@2a
@solid tiles, border tiles
@4 maps
@1b
@2b
@font, (2 maps) bg0,bg00
@(4 maps) bg0H,bg1,bg10,bg1H
@
@26, 27, 28, 29, 30, 31


@
@
@maps:
@6 GB maps
@2 UI maps
@1 border map
@1 free map

	VRAM_BASE	= 0x06000000
	OBJ_BASE	= 0x14000
	VRAM_OBJ_BASE	= VRAM_BASE+OBJ_BASE
	SCREEN_X_START	= 40
	SCREEN_Y_START	= 8
	OAM_BASE	= 0x07000000
	PALETTE_BASE	= AGB_PALETTE
	
	TILEMAP1	= 10 @formerly 26
	TILEMAP2	= 13 @formerly 29
	UI_TILEMAP	= 9 @formerly 30
@	UI_TILEMAP	= 30 @formerly 15
	BORDER_TILEMAP = 29 @formerly 13
	COLORZERO_CHARBASE = 2 @formerly 0
	BORDER_CHARBASE = 3 @formerly 1
	UI_CHARBASE = 1 @formerly 3
	UI_ROW = 11 @formerly 0
@	DEBUGSCREEN = VRAM_BASE+(UI_TILEMAP+1)*2048
	DEBUGSCREEN = VRAM_BASE+(UI_TILEMAP)*2048 + UI_ROW*64

 .if RUMBLE
	@IMPORT RumbleInterrupt
	@IMPORT StartRumbleComs
 .endif
 	global_func update_ui_border_masks
 	global_func bgp_reset
 	
 	global_func lcdstat
 	global_func FF41_modify1
 	global_func FF41_R_vblank
 	
 	.global g_lcdhack
 	global_func update_lcdhack
 	.global _dmamode
 	
	.global ui_border_visible
	.global ui_y_real
	.global ui_x
	.global darkness
	.global sgb_palette_number
	
	global_func move_ui_asm
	
	global_func newframe_vblank
	@global_func gbc_chr_update
	
	.global g_scanline
	.global _gb_oam_buffer_screen
	.global _gb_oam_buffer_writing
	.global _gb_oam_buffer_alt
	.global _gboamdirty
	
	global_func GFX_init
	global_func GFX_init_irq
	global_func GFX_reset
	global_func FF40_R
	global_func FF40_W
	global_func FF41_R
	global_func FF41_W
	global_func FF42_R
	global_func FF42_W
	global_func FF43_R
	global_func FF43_W
	global_func FF44_R
	global_func FF44_W
	global_func FF45_R
	global_func FF45_W
	global_func FF46_W
	global_func FF47_R
	global_func FF47_W
	global_func FF48_R
	global_func FF48_W
	global_func FF49_R
	global_func FF49_W
	global_func FF4A_R
	global_func FF4A_W
	global_func FF4B_R
	global_func FF4B_W
	global_func FF4F_W
	global_func FF4F_R

	global_func FF68_R	@BCPS - BG Color Palette Specification
	global_func FF69_R	@BCPD - BG Color Palette Data
	global_func FF6A_R	@OCPS - OBJ Color Palette Specification
	global_func FF6B_R	@OCPD - OBJ Color Palette Data

	global_func FF68_W	@BCPS - BG Color Palette Specification
	global_func FF69_W	@BCPD - BG Color Palette Data
	global_func FF6A_W	@OCPS - OBJ Color Palette Specification
	global_func FF6B_W	@OCPD - OBJ Color Palette Data

	global_func OAM_W
	global_func OAM_R

	global_func vram_W_8
	global_func vram_W_9
	global_func vram_W2
	global_func debug_
	.global AGBinput
	.global EMUinput
	global_func paletteinit
	global_func PaletteTxAll
	global_func transfer_palette
	global_func update_sgb_palette
	global_func newframe
	.global lcdstate
	.global gammavalue
	.global palettebank
	global_func resetlcdregs
	.global fpsenabled
	.global FPSValue
	global_func vbldummy
	.global vblankfptr
	.global vcountfptr
	.global hblankfptr
	global_func vblankinterrupt
	.global gbc_palette
	global_func vcountinterrupt
	.global WINDOWBUFF
	
	.global _dma_src
	.global _dma_dest
	.global _dirty_tile_bits
@	.global _dirty_tiles
@	.global _dirty_rows
	
	.global _vrambank
	
@	global_func _set_bg_cache_full

	.global _vram_packet_dest
	.global _vram_packet_source
@	.global vram_packets
	.global dirty_map_words
	
	.global vram_packets_incoming
	.global vram_packets_registered_bank0
	.global vram_packets_registered_bank1
	.global vram_packets_dirty
	
	.global TEXTMEM
	.global DIRTY_TILE_BITS
	.global RECENT_TILENUM


	.global DISPCNTBUFF		@(ui.c: the icon menu turns sprites on in every line)
	.global DISPCNTBUFF2
@	EXPORT BG0CNTBUFF
@	EXPORT SCROLLBUFF1
@	EXPORT SCROLLBUFF2
@	EXPORT DMA0BUFF


 .align
 .pool
 .text
 .align
 .pool

@----------------------------------------------------------------------------

move_ui_asm:
	stmfd sp!,{globalptr}
	ldr globalptr,=GLOBAL_PTR_BASE
	ldr_ r1,_ui_y
	ldr_ r0,_ui_x
	mov r0,r0,lsl#8
	bic r0,r0,#0xFF000000
	orr r0,r0,r1,lsl#24
	ldrb_ r1,_ui_border_visible
	orr r0,r0,r1
	str_ r0,_ui_border_request
	ldmfd sp!,{globalptr}
	bx lr
	.ltorg

GFX_init_irq:
	@install IRQ handler
	ldr r1,=AGB_IRQVECT
	ldr r2,=irqhandler
	str r2,[r1]

	mov r1,#REG_BASE
	mov r0,#0x0018		@vblank IRQ, plus the HBlank request (IE decides)
@	mov r0,#0x0028
	strh r0,[r1,#REG_DISPSTAT]	@vblank en

	add r2,r1,#REG_IE
	mov r0,#-1
	strh r0,[r2,#2]		@stop pending interrupts
@	ldr r0,=0x1081
@	strh r0,[r2]		;key,vblank,serial interrupt enable
#if PERF_PROFILE
	ldr r0,=0x1095		@+timer 1 (profiler)
#else
	ldr r0,=0x1085
#endif
	strh r0,[r2]		@key,vcount,vblank,serial interrupt enable
	mov r0,#1
	strh r0,[r2,#8]		@master irq enable

	bx lr
	.ltorg

@----------------------------------------------------------------------------
GFX_init:	@(called from main.c) only need to call once
@----------------------------------------------------------------------------
	mov addy,lr
	bl build_chr_decode

	mov r1,#0
	ldr r0,=PALETTE_BASE			@clear some of the AGB Palette
	mov r2,#0x80
	bl memset32_

	ldr r1,=0x5F605F60		@DISPCNT bit 5: see per-line sprites
	ldr r0,=DISPCNTBUFF			@clear DISPCNT+DMA1BUFF
	mov r2,#288
	bl memset32_
	ldr r0,=DISPCNTBUFF2			@clear DISPCNT+DMA1BUFF
	mov r2,#288
	bl memset32_

@	mov r1,#REG_BASE
@	mov r0,#8
@	strh r0,[r1,#REG_BLDY]		;darkness setting for faded screens (bigger number=darker)
@	ldr r0,=0x353A
@	strh r0,[r1,#REG_WININ]		;WinIN0/1, BG0 not enable in Win0
@	ldr r0,=0x3F20
@	strh r0,[r1,#REG_WINOUT]	;WinOUT0/1, Everything enabled outside Windows


@	add r0,r1,#REG_BG0HOFS		;DMA0 always goes here
@	str r0,[r1,#REG_DM0DAD]
@	mov r0,#1					;1 word transfer
@	strh r0,[r1,#REG_DM0CNT_L]
@@	ldr r0,=DMA0BUFF			;DMA0 src=
@@	str r0,[r1,#REG_DM0SAD]
@
@	str r1,[r1,#REG_DM1DAD]		;DMA1 goes here
@	mov r0,#1					;1 word transfer
@	strh r0,[r1,#REG_DM1CNT_L]

	bx addy
	.ltorg
build_chr_decode:
	mov r1,#0xffffff00			@build chr decode tbl
	ldr r2,=CHR_DECODE
ppi0:	mov r0,#0
	tst r1,#0x01
	orrne r0,r0,#0x10000000
	tst r1,#0x02
	orrne r0,r0,#0x01000000
	tst r1,#0x04
	orrne r0,r0,#0x00100000
	tst r1,#0x08
	orrne r0,r0,#0x00010000
	tst r1,#0x10
	orrne r0,r0,#0x00001000
	tst r1,#0x20
	orrne r0,r0,#0x00000100
	tst r1,#0x40
	orrne r0,r0,#0x00000010
	tst r1,#0x80
	orrne r0,r0,#0x00000001
	str r0,[r2],#4
	adds r1,r1,#1
	bne ppi0
	
	@set canary at end of chr_decode table
	ldr r0,=0xDEADBEEF
	str r0,[r2],#4
	
	bx lr


@----------------------------------------------------------------------------
GFX_reset:	@called with CPU reset
@----------------------------------------------------------------------------
	stmfd sp!,{r3,addy,lr}
	bl bgp_reset

	ldrb_ r0,gbcmode		@GBC game: all 64 colours white, as the CGB boot ROM leaves the BG
	cmp r0,#0			@palettes (mGBA sets all of them). A game that hangs before it sets
	ldrne r0,=gbc_palette		@any (Hai Zhan Qi Bing, Digimon Yellow Jade) showed black, mGBA white
	ldrne r1,=0x7FFF7FFF
	movne r2,#128
	blne memset32_
	ldrb_ r0,gbcmode
	movs r0,r0
	bne 1f
	
	@get GBC palette
	ldr_ r0,memmap_tbl
	blx_long GetGamePaletteNumber	@chosen by hand for this game (sram.c), else GBC or SGB built-in
	@0 is Pea Soup, a valid choice (the automatic palette is never 0: SGB 1-A at least)
	ldr r1,=palettebank
	strb r0,[r1]
	bl paletteinit
1:
	
	mov r1,#0

@	ldr r0,=AGB_BG		;clear most of the GB VRAM
@	mov r2,#0x2000
@	bl memset32_

@@--------
	@clear dirty tile bits
	ldr r0,=DIRTY_TILE_BITS
	mov r2,#48
	bl memset32_

	@whole map dirty: its colour 0 and priority layers need entries even where the GB map stays 0
	mvn r1,#0
	ldr r0,=dirty_map_words
	mov r2,#64
	bl memset32_
	mov r1,#0

	@clear all VRAM packets
	ldr r0,=vram_packets_incoming
	mov r2,#128
	bl memset32_
	ldr r0,=vram_packets_registered_bank0
	mov r2,#128
	bl memset32_
	ldr r0,=vram_packets_registered_bank1
	mov r2,#128
	bl memset32_
	ldr r0,=vram_packets_dirty
	mov r2,#132
	bl memset32_
	

	
	
@	ldr r0,=DIRTY_TILES
@	mov r2,#(768+48+4)
@	bl memset32_
	
@	@clear RECENT_TILENUM
@	mvn r1,#0
@	ldr r0,=RECENT_TILENUM
@	mov r2,#(MAX_RECENT_TILES*2)+4
@	bl memset32_
	
@	@clear RECENT_TILES for no reason
@	mov r1,#0
@	ldr r0,=RECENT_TILES
@	mov r2,#MAX_RECENT_TILES*16
@	bl memset32_
	
	.if RESIZABLE
	ldr_ r0,xgb_vram
	ldr_ r2,xgb_vramsize
	bl memset32_
	.else
	@clear XGB_VRAM
	ldr r0,=XGB_VRAM
	mov r2,#0x4000   @maybe this needs to change for 'resizable'
	bl memset32_
	.endif
	
	@clear GBA vram corresponding to XGB_VRAM
	ldr r0,=VRAM_BASE
	mov r2,#0x4000
	bl memset32_
	ldr r0,=VRAM_BASE+0x8000
	mov r2,#0x4000
	bl memset32_
	ldr r0,=VRAM_OBJ_BASE
	mov r2,#0x4000
	bl memset32_
	@clear GBA tilemaps corresponding to XGB_VRAM
	ldr r0,=VRAM_BASE+TILEMAP1*2048
	mov r2,#0x3000
	bl memset32_
	
	@clear GB OAM
	mov r1,#200
	ldr r0,=GBOAMBUFF1
	mov r2,#160
	bl memset32_
	ldr r0,=GBOAMBUFF2
	mov r2,#160
	bl memset32_
	ldr r0,=GBOAMBUFF3
	mov r2,#160
	bl memset32_

@@--------


	mov r0,#0
	bl_long FF4F_W
	
	@reset emu buffers FIXME
@	mov r0,#0
@	strb r0,frame_windowy
@	strb r0,active_windowy
@	strb r0,gboamdirty
	

	
	mov r2,#0x80		@STAT: flags off, unused bit 7 reads as 1
	ldr r1,=lcdstat
	strb r2,[r1]@lcdstat
	strb r2,[r1,#-12] @fixme
	mov r0,#0
	strb_ r0,scrollX
	strb_ r0,scrollY
	strb_ r0,windowX
	strb_ r0,windowY
	strb_ r0,lcdyc
	strb_ r0,vrambank
	strb_ r0,BCPS_index
	strb_ r0,OCPS_index
	ldrb_ r1,gbcmode		@GBC games: $80, as the CGB boot ROM leaves it (as in mGBA). Jurassic
	cmp r1,#0			@Boy 2 writes its BG palettes to FF69 without setting FF68 (black
	strneb_ r2,BCPS_index		@background). Not for DMG games: their FF69 writes would then
					@reach all 32 colours of the automatic palette (age m3-bg-*-nocgb)
	strb_ r0,doublespeed
	str_ r0,dma_src @and dma_dest

	mov r0,#0x91
	strb_ r0,lcdctrl		@LCDC
	orr cycles,cycles,#CYC_LCD_ENABLED

	mov r1,#REG_BASE
	ldr r0,=(SCREEN_X_START*256 + (SCREEN_X_START+160))
	strh r0,[r1,#REG_WIN1H]		@Win0H
	ldr r0,=(SCREEN_Y_START*256 + (SCREEN_Y_START+144))
	strh r0,[r1,#REG_WIN1V]		@Win0V

@	mov r0,#0x0000
@	strh r0,[r1,#REG_BG3CNT]	;Border

	bl paletteinit
	mov r0,#0xfc
	strb_ r0,bgpalette
	mov r0,#0xff
	strb_ r0,ob0palette
	strb_ r0,ob1palette
	bl resetlcdregs
	@init the buffer filling engine
	mov r0,#0xFF
	strb_ r0,rendermode
	bl_long newframeinit

	bl_long update_ui_border_masks
	
	bl selfmodify_reset
	
	
	ldmfd sp!,{r3,addy,lr}


	bx lr

selfmodify_reset:
@	ldrb_ r1,gbcmode
@	adr r2,0f
@	add r2,r2,r1,lsl#3
@	ldr r0,[r2],#4
@	ldr r1,=bgcache_modify1
@	str r0,[r1]
@	ldr r0,[r2],#4
@	ldr r1,=bgcache_modify2
@	str r0,[r1]
	bx lr



0:
	mov r1,#0
	mov r4,#0
	ldrh r1,[r2]
	ldr r4,[addy,r7,lsr#3]


@@----------------------------------------------------------------------------
@move_ui
@@----------------------------------------------------------------------------
@	stmfd sp!,{r0-addy,lr}
@	ldr r0,=ui_x
@	ldr r0,[r0]
@	ldr r3,=ui_y_real
@	ldr r3,[r3]
@	orr r0,r0,r3,lsl#16
@	ldr r3,=BG0CNTBUFF+6
@	ldr r4,=DISPCNTBUFF
@	mov r1,#160
@	ldr r2,=dmascrollbuff
@	ldr r2,[r2]
@	add r2,r2,#12
@@	ldr r7,=DMA0BUFF
@@	add r7,r7,#12
@	ldr r8,=scrollbuff
@	ldr r8,[r8]
@	add r8,r8,#12
@@	ldr r7,=
@@	ldr r2,=DMA0BUFF
@@	ldr r6,=dmascrollbuff
@@	str r2,[r6]
@@	ldr r2,=DMA0BUFF+12
@	ldr r6,=0x5A0C
@move_ui_loop
@	str r0,[r2],#16
@@	str r0,[r7],#16
@	str r0,[r8],#16
@	ldrh r5,[r4]
@	orr r5,r5,#0x0800
@	strh r5,[r4],#2
@	strh r6,[r3],#8
@	subs r1,r1,#1
@	bne move_ui_loop
@
@	ldmfd sp!,{r0-addy,lr}
@	bx lr

@----------------------------------------------------------------------------
resetlcdregs:
@----------------------------------------------------------------------------
	str lr,[sp,#-4]!

@	ldrb r0,lcdctrl
@	bl_long FF40_W
	ldr r1,=lcdstat
	ldrb r0,[r1]@lcdstat
	bl_long FF41_W
@	ldrb r0,scrollY
@	bl_long FF42_W
@	ldrb r0,scrollX
@	bl_long FF43_W
	ldrb_ r0,lcdyc
	bl_long FF45_W
@	ldrb r0,windowY
@	bl_long FF4A_W
@	ldrb r0,windowX
@	bl_long FF4B_W
	bl PaletteTxAll
	
	ldr pc,[sp],#4
@----------------------------------------------------------------------------
PaletteTxAll:@		also called from UI.c
@----------------------------------------------------------------------------
	str lr,[sp,#-4]!
	ldrb_ r0,bgpalette
	bl_long FF47_W_
	ldrb_ r0,ob0palette
	bl_long FF48_W_
	ldrb_ r0,ob1palette
	bl_long FF49_W_
	bl copy_gbc_palette
	ldr lr,[sp],#4
	bx lr

copy_gbc_palette:	@once a GB frame: the CGB palettes transfer_palette_ shows (r0-r2 changed)
	ldr pc,=copy_gbc_palette_t

	.pushsection .text
copy_gbc_palette_t:
	ldr r1,=opl_state		@OBJ palettes selected in the lines, or rows on screen
	ldr r0,[r1]
	bic r0,r0,#0xFF000000
	ldrb r2,[r1,#OPL_OFF]
	orrs r0,r0,r2
	beq 0f
	ldr r0,[r1,#-4]			@(and the state is intact: OPL_MAGIC)
	ldr r2,=OPL_MAGIC
	cmp r0,r2
	bne 0f
	str lr,[sp,#-4]!
	bl_long opl_frame_end
	ldr lr,[sp],#4
0:	ldr r1,=colorcorrect
	ldrb r1,[r1]
	ldrb_ r0,gbcmode
	cmp r0,#0
	cmpne r1,#0
	ldr r1,=gbc_palette
	ldr r0,=gbc_palette2
	mov r2,#128
	beq_long memcpy32
	b_long copy_gbc_palette_cc
	.ltorg
	.macro cc_colour c, t1, t2, t3, t4	@in: \c = CGB colour; out: \c = as the GBC's LCD shows it
	and \t1,\c,#0x1F		@r
	mov \t2,\c,lsr#5
	and \t2,\t2,#0x1F		@g
	mov \t3,\c,lsr#10
	and \t3,\t3,#0x1F		@b
	mov \t4,#26			@R = (26r + 4g + 2b) / 32
	mul \c,\t1,\t4
	add \c,\c,\t2,lsl#2
	add \c,\c,\t3,lsl#1
	mov \c,\c,lsr#5
	add \t4,\t2,\t2,lsl#1	@G = (24g + 8b) / 32
	add \t4,\t4,\t3
	mov \t4,\t4,lsr#2
	orr \c,\c,\t4,lsl#5
	mov \t4,#22			@B = (6r + 4g + 22b) / 32
	mul \t4,\t3,\t4
	add \t4,\t4,\t1,lsl#2
	add \t4,\t4,\t1,lsl#1
	add \t4,\t4,\t2,lsl#2
	mov \t4,\t4,lsr#5
	orr \c,\c,\t4,lsl#10
	.endm
copy_gbc_palette_cc:	@GBC colours on: convert the colours that changed since the last time
	@(COLOR_CACHE), all of them when colorcorrect is 1 (cache stale). in: r0=gbc_palette2, r1=gbc_palette
	stmfd sp!,{r3-r9,lr}
	ldr r2,=colorcorrect
	ldrb r9,[r2]
	mov r3,#2
	strb r3,[r2]			@the cache is valid from now on
	sub r9,r9,#1			@0: convert everything
	ldr r2,=COLOR_CACHE
	mov r8,#32
0:	ldr r3,[r1],#4			@2 colours
	ldr r4,[r2]
	cmp r3,r4
	cmpeq r9,#1
	beq 1f
	str r3,[r2]
	mov r4,r3,lsr#16
	cc_colour r3, r5,r6,r7,lr
	cc_colour r4, r5,r6,r7,lr
	orr r3,r3,r4,lsl#16
	str r3,[r0]
1:	add r0,r0,#4
	add r2,r2,#4
	subs r8,r8,#1
	bne 0b
	ldmfd sp!,{r3-r9,pc}

	global_func color_correct_refresh	@a function: ui.c (Thumb) calls it through an interworking veneer
color_correct_refresh:	@void color_correct_refresh(void), ui.c: redo gbc_palette2 now
	stmfd sp!,{r4-r11,lr}
	ldr globalptr,=GLOBAL_PTR_BASE
	bl_long copy_gbc_palette
	ldmfd sp!,{r4-r11,lr}
	bx lr
	.ltorg
	.popsection

@	@copy GBC palette
@	ldr r1,=gbc_palette
@	ldr r2,=gbc_palette2
@	mov addy,#128
@palcopyloop:
@	ldr r0,[r1],#4
@	str r0,[r2],#4
@	subs addy,addy,#4
@	bne palcopyloop
@	bx lr

@----------------------------------------------------------------------------
paletteinit:@	r0-r3 modified.
@called by ui.c:  void map_palette(char gammavalue)
@----------------------------------------------------------------------------
	stmfd sp!,{r4-r7,globalptr,lr}
	ldr globalptr,=GLOBAL_PTR_BASE
	ldr r7,=GBPalettes
	ldr_ r1,_palettebank	@Which color set (yellow, grey...)
	add r2,r1,r1,lsl#1	@r1 x 3
	add r7,r7,r2,lsl#4	@r7 + r1 x 16
	ldr r6,=SGB_PALETTE
	ldr r2,=GBPalettes_end	@past the built-in ones: an own palette (sram.c)
	cmp r7,r2
	bhs 9f
@	ldrb r1,gammavalue	;gamma value = 0 -> 4
	mov r4,#16
nomap:					@map rrrrrrrrggggggggbbbbbbbb  ->  0bbbbbgggggrrrrr
	ldrb r0,[r7],#1		@Red ready
@	bl gammaconvert
	mov r0,r0,lsr#3
	mov r5,r0

	ldrb r0,[r7],#1		@Green ready
@	bl gammaconvert
	mov r0,r0,lsr#3
	orr r5,r5,r0,lsl#5

	ldrb r0,[r7],#1		@Blue ready
@	bl gammaconvert
	mov r0,r0,lsr#3
	orr r5,r5,r0,lsl#10

	strh r5,[r6],#2
	subs r4,r4,#1
	bpl nomap

	ldmfd sp!,{r4-r7,globalptr,lr}
	bx lr
9:	mov r0,r6
	stmfd sp!,{r12}
	blx_long custom_paletteinit	@(r0 = SGB_PALETTE, r1 = palette number; Thumb C)
	ldmfd sp!,{r12}
	ldmfd sp!,{r4-r7,globalptr,lr}
	bx lr

transfer_palette:
	b_long transfer_palette_

@----------------------------------------------------------------------------
showfps_:		@fps output, r0-r3=used.
@----------------------------------------------------------------------------
	ldr r2,=fpsenabled
	ldrb r0,[r2,#1] @fpschk
	subs r0,r0,#1
	movmi r0,#59
	strb r0,[r2,#1]
	bxpl lr					@End if not 60 frames has passed

 .if RUMBLE
	str lr,[sp,#-4]!
	ldr r1,=StartRumbleComs
	adr lr,ret_
	bx r1
ret_:
	ldr lr,[sp],#4
	ldr r2,=fpsenabled
 .endif


	ldrb r0,[r2,#0]
	tst r0,#1
	bxeq lr					@End if not enabled

	@must be drawn with UI not at left position
	ldr r0,=ui_x
	ldr r0,[r0]
	cmp r0,#0
	bxeq lr
	
	ldr_ r0,fpsvalue
	cmp r0,#0
	bxeq lr					@End if fps==0, to keep it from appearing in the menu
	mov r1,#0
	str_ r1,fpsvalue

	mov r1,#100
	swi 0x060000			@Division r0/r1, r0=result, r1=remainder.
	add r0,r0,#0x30
	strb r0,[r2,#-3]@fpstext+5
	mov r0,r1
	mov r1,#10
	swi 0x060000			@Division r0/r1, r0=result, r1=remainder.
	add r0,r0,#0x30
	strb r0,[r2,#-2]@fpstext+6
	add r1,r1,#0x30
	strb r1,[r2,#-1]@fpstext+7
	

	ldr r0,=fpstext
	ldr r2,=DEBUGSCREEN
@	add r2,r2,r1,lsl#6
db1:
	ldrb r1,[r0],#1
	subs r1,r1,#32 + 10 * REDUCED_FONT
	movlt r1,#0
	orr r1,r1,#0x5000
	
	strh r1,[r2],#2
	tst r2,#15
	bne db1

	ldr pc,=fps_sprites	@full screen: no BG for the text there (fullscreen.s)
@----------------------------------------------------------------------------
debug_:		@debug output, r0=val, r1=line, r2=used.
@----------------------------------------------------------------------------
 .if DEBUG
	ldr r2,=DEBUGSCREEN
	add r2,r2,r1,lsl#6
db0:
	mov r0,r0,ror#28
	and r1,r0,#0x0f
	cmp r1,#9
	addhi r1,r1,#7
	add r1,r1,#0x30
	sub r1,r1,#32 + 10 * REDUCED_FONT
	orr r1,r1,#0x5000
	strh r1,[r2],#2
	tst r2,#15
	bne db0
 .endif
	bx lr

update_sgb_palette:
	stmfd sp!,{lr}
	bl update_sgb_bg_palette
	bl update_sgb_obj0_palette
	bl update_sgb_obj1_palette
	ldmfd sp!,{pc}

update_sgb_bg_palette:
	stmfd sp!,{lr}
	ldrb_ r0,bgpalette
	ldr r2,=gbc_palette
	ldr addy,=SGB_PALETTE
	bl_long dopalette
	ldr r2,=gbc_palette+8
	ldr addy,=SGB_PALETTE+8
	bl_long dopalette
	ldr r2,=gbc_palette+16
	ldr addy,=SGB_PALETTE+16
	bl_long dopalette
	ldr r2,=gbc_palette+24
	ldr addy,=SGB_PALETTE+24
	bl_long dopalette
	ldmfd sp!,{pc}

update_sgb_obj0_palette:
	stmfd sp!,{lr}
	ldrb_ r0,ob0palette
	ldr r2,=gbc_palette+64
	ldr addy,=SGB_PALETTE
	bl_long dopalette
	ldr r2,=gbc_palette+80
	ldr addy,=SGB_PALETTE+8
	bl_long dopalette
	ldr r2,=gbc_palette+96
	ldr addy,=SGB_PALETTE+16
	bl_long dopalette
	ldr r2,=gbc_palette+112
	ldr addy,=SGB_PALETTE+24
	bl_long dopalette
	ldmfd sp!,{pc}
update_sgb_obj1_palette:
	stmfd sp!,{lr}
	ldrb_ r0,ob1palette
	ldr r2,=gbc_palette+64+8
	ldr addy,=SGB_PALETTE
	bl_long dopalette
	ldr r2,=gbc_palette+80+8
	ldr addy,=SGB_PALETTE+8
	bl_long dopalette
	ldr r2,=gbc_palette+96+8
	ldr addy,=SGB_PALETTE+16
	bl_long dopalette
	ldr r2,=gbc_palette+112+8
	ldr addy,=SGB_PALETTE+24
	bl_long dopalette
	ldmfd sp!,{pc}


 .section .iwram.2, "ax", %progbits
	tileNumber		.req r12
	bits			.req r11
	bits_ptr		.req r0
	mask			.req r8
	decodePtr		.req r9
	sourceAddress	.req r1
	byteCount		.req r2
	destAddress		.req r3
	destAddress2	.req r0
	destAddress3	.req r10
@	zero			.req r1
	tileNumberMasked .req r0
	gbaWord			.req r4
	pixels0			.req r5
	dest0			.req r6
	pixels1			.req r7

consume_dirty_tiles:
	@todo: wait for okay and no SGB MASK
	ldrb_ r0,sgb_mask
	eor r0,r0,#1
	ldrb_ r1,consume_dirty
	ands r0,r0,r1
	bxeq lr
	mov r0,#0
	strb_ r0,consume_dirty


render_dirty_tiles:
	@destroys all registers
	stmfd sp!,{r10,lr}

	ldr decodePtr,=CHR_DECODE
	@mov mask,#0xFF
	bl GetNextTileAndLength_dirty_first
	beq render_dirty_tiles_done2
0:
	bl render_tiles_vram
	bl GetNextTileAndLength_dirty
	bne 0b
render_dirty_tiles_done:
	bl ClearDirtyTiles
render_dirty_tiles_done2:
	ldmfd sp!,{r10,pc}


	recentTileNumber .req r4
	recentTilenumPointer	.req r5
	recentTilenumLimit	.req r6
	recentTilesBase .req r7

	.pushsection .text	@once a frame, and called from ROM: out of IWRAM (at most 0.05% of a game's
				@cycles in 249 games while it was there)
store_recent_tiles:
	stmfd sp!,{r3-r11,lr}
	ldr recentTilenumPointer,=RECENT_TILENUM
	add recentTilenumLimit,recentTilenumPointer,#RECENT_TILENUM_SIZE - 4
	ldr recentTilesBase,=RECENT_TILES
	mov recentTileNumber,#0
	bl_long GetNextTileAndLength_dirty_first
	beq store_recent_tiles_done
0:
	add r3,recentTileNumber,byteCount,lsr#4
	cmp r3,#MAX_RECENT_TILES
	bgt recent_tiles_full
	cmp recentTilenumPointer, recentTilenumLimit
	bge recent_tiles_full_
	strh byteCount,[recentTilenumPointer],#2
	strh tileNumber,[recentTilenumPointer],#2
	subs r0,tileNumber,#384
	movmi r0,tileNumber
	ldr r1,=XGB_VRAM
	add r1,r0,lsl#4
	addpl r1,r1,#0x2000
	add r0,recentTilesBase,recentTileNumber,lsl#4
	mov recentTileNumber,r3
	add r3,tileNumber,byteCount,lsr#4
	bl_long memcpy32
	mov tileNumber,r3
	mov byteCount,#0
	bl_long GetNextTileAndLength_dirty
	bne 0b

store_recent_tiles_done:
	mov r1,#0
	str r1,[recentTilenumPointer]
	bl_long ClearDirtyTiles
store_recent_tiles_abort:
	ldmfd sp!,{r3-r11,pc}

recent_tiles_full_:
	mov r11,r11
recent_tiles_full:
	ldmfd sp!,{r3-r11,lr}
	ldr r0,=RECENT_TILENUM
	mov r1,#0
	str r1,[r0]
	@want to consume dirty because storing to the buffer failed
	mov r0,#1
	strb_ r0,consume_dirty
	bx lr
	b store_recent_tiles_abort
	.ltorg
	.popsection


	.unreq recentTileNumber
	.unreq recentTilenumPointer
	.unreq recentTilenumLimit
	.unreq recentTilesBase

consume_recent_tiles:
	ldrb_ r0,consume_buffer
	movs r0,r0
	bxeq lr
render_recent_tiles_:
	mov r0,#0
	strb_ r0,consume_buffer

render_recent_tiles:
	stmfd sp!,{r10,lr}
	mov mask,#0xFF
	ldr bits,=RECENT_TILENUM
	ldr sourceAddress,=RECENT_TILES
	ldr decodePtr,=CHR_DECODE
0:
	ldrh byteCount,[bits],#2
	ldrh tileNumber,[bits],#2
	movs byteCount,byteCount
	beq render_recent_tiles_done
	
	adr lr,0b
	subs tileNumberMasked,tileNumber,#384
	movmi tileNumberMasked,tileNumber
	b render_tiles_entry
render_recent_tiles_done:
	@clear recent tilenum to mark it as clean
	mov r0,#0
	ldr r1,=RECENT_TILENUM
	str r0,[r1]
	ldmfd sp!,{r10,pc}
	
ClearDirtyTiles:
	ldr r0,=DIRTY_TILE_BITS
	mov r1,#0
	mov r2,#48
	b memset32
	
	
@GetNextTileAndLength_dirty:
@	Inputs: bits, tileNumber
@	Returns the next tile number as tileNumber, and the next length as byteCount
@	Zero flag set (byteCount == 0) if done

GetNextTileAndLength_dirty_first:
	mov mask,#0xFF
	ldr r1,=VRAM_chr_lastAddr
	strb mask,[r1]
	mov byteCount,#0
	mov tileNumber,#0
update_dirty_tiles_loop:
	@total tile numbers: 384 per bank (768 total)
	@word number for tile number / 2:
	@(tile_number/2) / 32
	ldr bits_ptr,=DIRTY_TILE_BITS
	mov bits,tileNumber,lsr#6
	add bits_ptr,bits,lsl#2
1:
	ldr bits,[bits_ptr],#4
	movs bits,bits
	bne row_contains_dirty_tiles
	add tileNumber,tileNumber,#2*32
	cmp tileNumber,#768
	blt 1b
update_dirty_tiles_done:
	movs byteCount,byteCount
	bx lr
	
row_contains_dirty_tiles:
	@mov zero,#0
	@strne zero,[bits_ptr,#-4]
GetNextTileAndLength_dirty:
row_contains_dirty_tiles_loop:
	movs bits,bits,lsr#1
	bcs found_dirty_tile
	beq dirty_tiles_row_finished
	add tileNumber,tileNumber,#2
	b row_contains_dirty_tiles_loop
found_dirty_tile:
0:
	addcs byteCount,byteCount,#32
	@count consecutive dirty tiles
	movs bits,bits,lsr#1
	bcs 0b
	movs bits,bits,lsl#1
	bxne lr
	@check if we're moving from 64->65, 192->193, etc...
	add r1,tileNumber,byteCount,lsr#4
	tst r1,#0x3F
	bne update_dirty_tiles_done
	tst r1,#0x40
	beq update_dirty_tiles_done
	@peek ahead to see if next bit is set
	ldr bits_ptr,=DIRTY_TILE_BITS
	ldrb r1,[bits_ptr,r1,lsr#4]!
	tst r1,#1
	beq update_dirty_tiles_done
	b 1b
	
dirty_tiles_row_finished:
	ands tileNumberMasked,tileNumber,#0x3F
	rsbne tileNumberMasked,tileNumberMasked,#0x40
	addne tileNumber,tileNumber,tileNumberMasked
	cmp tileNumber,#768
	blt update_dirty_tiles_loop
	bx lr

render_tiles_vram:
	@calculate source address
	subs tileNumberMasked,tileNumber,#384
	@pl if bank 1, mi if bank 0
	movmi tileNumberMasked,tileNumber
	add tileNumber,tileNumber,byteCount,lsr#4
	
	ldr sourceAddress,=XGB_VRAM
	add sourceAddress,tileNumberMasked,lsl#4
	addpl sourceAddress,sourceAddress,#0x2000
render_tiles_entry:
	@r0 = tileNumberMasked, r8 = 0xFF, r9 = CHR_DECODE
	
	@select destination address:
	@8000-87FF: (tiles 00-7F) sprite tiles (06000000, 06014000)
	@8800-8FFF: (tiles 80-FF) shared tiles (06001000, 06009000, 06015000)
	@9000-97FF: (tiles 100-17F) bg tiles   (06008000)
	mov destAddress,#VRAM_BASE
	addpl destAddress,destAddress,#0x2000
	add destAddress,destAddress,tileNumberMasked,lsl#5
	cmp tileNumberMasked,#0x80
	blt render_tiles_2
	cmp tileNumberMasked,#0x100
	blt render_tiles_3
	@change 06002000 -> 06008000
	add destAddress,destAddress,#0x6000
render_tiles_1:
@	ldr decodePtr,=CHR_DECODE
@	mov mask,#0xFF
render_tiles_1_loop:
	ldr gbaWord,[sourceAddress],#4
	ands pixels0,mask,gbaWord
	ldrne pixels0,[decodePtr,pixels0,lsl#2]
	ands pixels1,mask,gbaWord,lsr#8
	ldrne pixels1,[decodePtr,pixels1,lsl#2]
	orr dest0,pixels0,pixels1,lsl#1
	ands pixels0,mask,gbaWord,lsr#16
	ldrne pixels0,[decodePtr,pixels0,lsl#2]
	ands pixels1,mask,gbaWord,lsr#24
	ldrne pixels1,[decodePtr,pixels1,lsl#2]
	orr pixels1,pixels0,pixels1,lsl#1
	stmia destAddress!,{dest0,pixels1}
	subs byteCount,byteCount,#4
	bgt render_tiles_1_loop
	bx lr
render_tiles_2:
	@change 06000000 -> 060
	add destAddress2,destAddress,#OBJ_BASE
@	ldr decodePtr,=CHR_DECODE
@	mov mask,#0xFF
render_tiles_2_loop:
	ldr gbaWord,[sourceAddress],#4
	ands pixels0,mask,gbaWord
	ldrne pixels0,[decodePtr,pixels0,lsl#2]
	ands pixels1,mask,gbaWord,lsr#8
	ldrne pixels1,[decodePtr,pixels1,lsl#2]
	orr dest0,pixels0,pixels1,lsl#1
	ands pixels0,mask,gbaWord,lsr#16
	ldrne pixels0,[decodePtr,pixels0,lsl#2]
	ands pixels1,mask,gbaWord,lsr#24
	ldrne pixels1,[decodePtr,pixels1,lsl#2]
	orr pixels1,pixels0,pixels1,lsl#1
	stmia destAddress!,{dest0,pixels1}
	stmia destAddress2!,{dest0,pixels1}
	subs byteCount,byteCount,#4
	bgt render_tiles_2_loop
	bx lr
render_tiles_3:
	@change 06001000 -> 06009000, 06015000
	add destAddress2,destAddress,#0x8000
	add destAddress3,destAddress,#OBJ_BASE
@	ldr decodePtr,=CHR_DECODE
@	mov mask,#0xFF
render_tiles_3_loop:
	ldr gbaWord,[sourceAddress],#4
	ands pixels0,mask,gbaWord
	ldrne pixels0,[decodePtr,pixels0,lsl#2]
	ands pixels1,mask,gbaWord,lsr#8
	ldrne pixels1,[decodePtr,pixels1,lsl#2]
	orr dest0,pixels0,pixels1,lsl#1
	ands pixels0,mask,gbaWord,lsr#16
	ldrne pixels0,[decodePtr,pixels0,lsl#2]
	ands pixels1,mask,gbaWord,lsr#24
	ldrne pixels1,[decodePtr,pixels1,lsl#2]
	orr pixels1,pixels0,pixels1,lsl#1
	stmia destAddress!,{dest0,pixels1}
	stmia destAddress2!,{dest0,pixels1}
	stmia destAddress3!,{dest0,pixels1}
	subs byteCount,byteCount,#4
	bgt render_tiles_3_loop
	bx lr

@GetNextTileAndLength_recent_first:
@	mov mask,#0xFF
@	ldr bits,=RECENT_TILENUM
@	ldr sourceAddress,=RECENT_TILES
@	ldr decodePtr,=CHR_DECODE
@GetNextTileAndLength_recent:
@	ldrh byteCount,[bits],#2
@	ldrh tileNumber,[bits],#2
@	movs byteCount,byteCount
@	bx lr

	.unreq tileNumber
	.unreq bits
	.unreq bits_ptr
	.unreq mask
	.unreq decodePtr
	.unreq sourceAddress
	.unreq byteCount
	.unreq destAddress
	.unreq destAddress2
	.unreq destAddress3
@	.unreq zero
	.unreq tileNumberMasked
	.unreq gbaWord
	.unreq pixels0
	.unreq dest0
	.unreq pixels1

	.text

store_dirty_packets:
	stmfd sp!,{r3,r4,lr}
	ldrb_ r0,consume_buffer
	movs r0,r0
	blne flush_recent_tiles
	
	@are sprite tiles dirty from writes separate from the packets system?
	ldr r0,=DIRTY_TILE_BITS
	ldr r1,[r0]
	ldr r2,[r0,#0x18]
	orrs r1,r2
	beq 0f
	mov r0,#0
	@invalidate registered packets if tiles are dirty
	ldr r1,=vram_packets_registered_bank0
	str r0,[r1]
	ldr r1,=vram_packets_registered_bank1
	str r0,[r1]
0:
	
	ldr r0,=RECENT_TILES
	ldr r3,=vram_packets_dirty
	ldr r4,=RECENT_TILENUM
store_dirty_packets_loop:
	ldr r2,[r3],#4
	str r2,[r4],#4
	movs r2,r2,lsl#16
	beq store_dirty_packets_finished
	mov r2,r2,lsr#16
	ldr r1,[r3],#4
	bl memcpy_unaligned_src
	b store_dirty_packets_loop
store_dirty_packets_finished:
	mov r0,#1
	strb_ r0,consume_dirty
	strb_ r0,consume_buffer
	ldmfd sp!,{r3,r4,pc}

flush_recent_tiles:
	ldr_ r0,scanlinehook		@full screen (fullscreen.s): the GBA tiles are not kept up, so
	ldr r1,=full_line_hook		@drop the recent tiles (leaving it rebuilds all of them)
	cmp r0,r1
	ldrne r1,=fs_idle_hook
	cmpne r0,r1
	bne 0f
	ldr r1,=RECENT_TILENUM
	ldr r0,[r1]
	cmp r0,#0
	ldrne r0,=FS_VCHG_ADDR		@tiles changed: the full screen (fullscreen.s) draws again
	strne r1,[r0]
	ldr r1,=RECENT_TILENUM
	mov r0,#0
	str r0,[r1]
	strb_ r0,consume_buffer
	bx lr
0:
	stmfd sp!,{r3-r11,lr}
	bl_long render_recent_tiles_
	ldmfd sp!,{r3-r11,pc}


































@ decodeptr	.req r2 @mem_chr_decode
@ gbcptr		.req r4 @chr src
@ d_tiles		.req r5 @dirtytiles
@ d_rows		.req r6 @dirtyrows
@ tilenum		.req r8
@ r_tiles 	.req r9
@ r_tnum		.req r7
@ tilesleft	.req r11
@ agbptr_1	.req r3  @shared with ldmia/stmia copy registers
@ agbptr_2	.req r12
@ agbptr_3	.req r11 @shared with tilesleft
@
@@So here's the new tile update system
@
@@update_tile_hook isn't used yet, but I could replace storing/drawing with just drawing.  Probably should do that.
@update_tile_hook: .word store_recent_tile
@@this determines whether to draw stored tiles, or just fail when the tile buffer gets full.  When I replace storing/drawing with just drawing, I won't need this.
@@recent_tiles_full_hook DCD abort_recent_tiles
@init_hook: .word storetiles_init
@
@consumedirty_init:
@	ldr r0,=render_dirty_tile
@	str r0,update_tile_hook
@	mov r_tnum,#0
@	ldr decodeptr,=CHR_DECODE
@	bx lr
@storetiles_init:
@	ldr r0,=store_recent_tile
@	str r0,update_tile_hook
@@	ldr r0,=abort_recent_tiles
@@	str r0,recent_tiles_full_hook
@	ldr r_tiles,=RECENT_TILES
@	ldr r_tnum,=RECENT_TILENUM
@	mov tilesleft,#MAX_RECENT_TILES
@	
@	@seek through recent tiles for first empty slot
@storetiles_init_seek_empty_loop:
@	ldrh r0,[r_tnum]
@	tst r0,#0x8000
@	bne storetiles_init_firstempty
@	subs tilesleft,tilesleft,#1
@	beq storetiles_init_full
@	add r_tnum,r_tnum,#2
@	add r_tiles,r_tiles,#16
@	b storetiles_init_seek_empty_loop
@	
@storetiles_init_firstempty:
@	bx lr
@
@storetiles_init_full:
@	bx lr
@
@@Directly consume dirty tiles
@consume_dirty_tiles:
@	ldrb_ r0,consume_dirty
@	movs r0,r0
@	bxeq lr
@	mov r0,#0
@	strb_ r0,consume_dirty
@
@	ldr r0,=consumedirty_init
@	b set_init_hook_
@@Store dirty tiles into a cache
@gbc_chr_update:
@	ldr r0,=storetiles_init
@set_init_hook_:
@	str r0,init_hook
@check_dirty_rows:
@	@first - check if any tiles are dirty the fast way, look at all rows
@	ldr addy,=DIRTY_ROWS
@	ldmia addy!,{r0-r2}
@	orrs r0,r0,r1
@	orreqs r0,r0,r2
@	ldmeqia addy!,{r0-r2}
@	orreqs r0,r0,r1
@	orreqs r0,r0,r2
@	ldmeqia addy!,{r0-r2}
@	orreqs r0,r0,r1
@	orreqs r0,r0,r2
@	ldmeqia addy!,{r0-r2}
@	orreqs r0,r0,r1
@	orreqs r0,r0,r2
@	bxeq lr @quit if tiles are clean
@	
@	stmfd sp!,{r0-r12,lr}
@	bl process_dirty_tiles
@	ldmfd sp!,{r0-r12,pc}
@
@process_dirty_tiles:
@	stmfd sp!,{lr}
@	mov lr,pc
@	ldr pc,init_hook
@update_tiles:
@	@push lr before entering here
@	ldr d_rows,=DIRTY_ROWS
@	ldr d_tiles,=DIRTY_TILES
@updatetiles:
@	@coarse version on words
@	mov tilenum,#0
@updatetiles_loop:
@	cmp tilenum,#768
@	bge updatetiles_done
@	ldr r0,[d_rows,tilenum,lsr#4]
@	movs r0,r0
@	bne updatetiles_fine
@	add tilenum,tilenum,#64
@	b updatetiles_loop
@
@updatetiles_fine:
@	@fine - operates on bytes
@	@jump here only from 64-aligned tilenum, r0=word from dirtyrows
@	tst r0,#0x000000FF
@	addeq tilenum,tilenum,#16
@	tsteq r0,#0x0000FF00
@	addeq tilenum,tilenum,#16
@	tsteq r0,#0x00FF0000
@	addeq tilenum,tilenum,#16
@
@updaterow_loop:
@	ldrb r0,[d_tiles,tilenum]
@	movs r0,r0
@@@
@	ldrne pc,update_tile_hook
@@was	bne store_recent_tile
@	add tilenum,tilenum,#1
@backto_updaterow_loop:
@	tst tilenum,#0x0F
@	bne updaterow_loop
@updatetiles_resume:
@	tst tilenum,#63
@	beq updatetiles_loop
@updatetiles_fine2:
@	@byte aligned version of updatetiles, jumps back once aligned
@	ldrb r0,[d_rows,tilenum,lsr#4]
@	movs r0,r0
@	bne updaterow_loop
@	add tilenum,tilenum,#16
@	b updatetiles_resume
@
@get_agb_vram_address:
@	ldr agbptr_1,=VRAM_BASE
@	and r1,tilenum,#0x7F
@	add agbptr_1,agbptr_1,r1,lsl#5
@	subs r0,tilenum,#384
@	movlt r0,tilenum
@	addge agbptr_1,agbptr_1,#0x2000
@	tst r0,#0x100
@	addne agbptr_3,agbptr_1,#0x8000  @255-383: bg 8000
@	addne agbptr_2,agbptr_1,#0x8000
@	addne agbptr_1,agbptr_1,#0x8000
@	bxne lr
@	tst r0,#0x080
@	addeq agbptr_3,agbptr_1,#OBJ_BASE @0-127: sprite 0000, bg 0000
@	addeq agbptr_2,agbptr_1,#0x0000
@	addeq agbptr_1,agbptr_1,#0x0000
@
@	addne agbptr_3,agbptr_1,#OBJ_BASE+0x1000 @128-255: sprite 1000, bg 1000, bg 9000
@	addne agbptr_2,agbptr_1,#0x9000
@	addne agbptr_1,agbptr_1,#0x1000
@
@	bx lr
@
@render_dirty_tile:
@	bl get_agb_vram_address
@	.if RESIZABLE
@	ldr_ gbcptr,xgb_vram
@	.else
@	ldr gbcptr,=XGB_VRAM
@	.endif
@	add gbcptr,gbcptr,r0,lsl#4
@	cmp tilenum,#384
@	addge gbcptr,gbcptr,#0x2000
@
@render_dirty_tile_loop:
@	ldrb r0,[gbcptr],#1  @first plane
@	ldrb r1,[gbcptr],#1  @second plane
@	
@	ldr r0,[decodeptr,r0,lsl#2]
@	ldr r1,[decodeptr,r1,lsl#2]
@	orr r0,r0,r1,lsl#1
@	
@	str r0,[agbptr_1],#4
@	str r0,[agbptr_2],#4
@	str r0,[agbptr_3],#4
@	tst agbptr_1,#0x1F @finished with AGB tile?
@	bne render_dirty_tile_loop
@	@next tile
@	mov r0,#0
@	strb r0,[d_tiles,tilenum]
@	add tilenum,tilenum,#1
@	ldrb r0,[d_tiles,tilenum]
@	movs r0,r0
@	beq backto_updaterow_loop
@	tst tilenum,#0x7F
@	bne render_dirty_tile_loop
@	b render_dirty_tile
@
@store_recent_tile:
@	.if RESIZABLE
@	ldr_ gbcptr,xgb_vram
@	.else
@	ldr gbcptr,=XGB_VRAM
@	.endif
@	subs r0,tilenum,#384
@	movlt r0,tilenum
@	add gbcptr,gbcptr,r0,lsl#4
@	addge gbcptr,gbcptr,#0x2000
@storetileloop:
@	subs tilesleft,tilesleft,#1
@@@@@
@@@	movmi lr,pc
@@@	ldrmi pc,recent_tiles_full_hook
@@was	blmi flush_recent_tiles
@	bmi abort_recent_tiles
@
@	ldmia gbcptr!,{r0-r3}
@	stmia r_tiles!,{r0-r3}
@	strh tilenum,[r_tnum],#2
@	mov r0,#0
@	strb r0,[d_tiles,tilenum]
@	add tilenum,tilenum,#1
@	ldrb r0,[d_tiles,tilenum]
@	movs r0,r0
@	beq backto_updaterow_loop
@	cmp tilenum,#384
@	bne storetileloop
@	b store_recent_tile
@
@abort_recent_tiles:
@	mov r0,#1
@	strb_ r0,consume_dirty
@@@	strb r0,recenttilesfull
@	mov r0,#0x8000
@	strh r0,[r_tnum]
@	ldmfd sp!,{pc}
@	
@updatetiles_done:
@	mov r0,#0x8000
@	movs r_tnum,r_tnum
@	strneh r0,[r_tnum]
@	mov r1,#12
@	mov r0,#0
@0:	
@	str r0,[d_rows],#4
@	subs r1,r1,#1
@	bne 0b
@	ldmfd sp!,{pc}
@
@@flush_recent_tiles
@@	stmfd sp!,{r4,r7-r9,lr}
@@	bl consume_recent_tiles_entry
@@	ldr r_tiles,recent_tiles
@@	ldr r_tnum,recent_tilenum
@@	stmfd sp!,{r5,r6}
@@	bl render_recent_tiles
@@	mov tilesleft,#MAX_RECENT_TILES-1
@@	ldmfd sp!,{r5,r6}
@@	ldmfd sp!,{r4,r7-r9,pc}
@
@consume_recent_tiles:
@	ldrb_ r0,consume_buffer
@	movs r0,r0
@	bxeq lr
@	mov r0,#0
@	strb_ r0,consume_buffer
@	
@	stmfd sp!,{lr}
@	
@@	ldrb r0,recenttilesfull
@@	movs r0,r0
@@	beq consume_recent_tiles_entry
@@	
@@	stmfd sp!,{r0-addy,lr}
@@	bl consume_recent_tiles_entry
@@	mov r0,#0
@@	str r0,recenttilesfull
@@	ldr r0,=flush_recent_tiles
@@	str r0,recent_tiles_full_hook
@@	bl flush_dirty_tiles
@@	bl flush_recent_tiles
@@	ldmfd sp!,{r0-addy,pc}
@@consume_recent_tiles_entry
@	ldr decodeptr,=CHR_DECODE
@	ldr r_tiles,=RECENT_TILES
@	ldr r_tnum,=RECENT_TILENUM
@	mov r0,#0x8000
@	ldrh tilenum,[r_tnum]
@	strh r0,[r_tnum],#2
@@	b render_next_tile
@@	
@@render_recent_tiles
@@	ldr decodeptr,=CHR_DECODE
@@	ldrh tilenum,[r_tnum],#2
@consume_next_tile:
@	tst tilenum,#0x8000
@	ldmnefd sp!,{pc}
@	
@	bl get_agb_vram_address
@consume_tile_loop:
@	ldrb r0,[r_tiles],#1  @first plane
@	ldrb r1,[r_tiles],#1  @second plane
@
@	ldr r0,[decodeptr,r0,lsl#2]
@	ldr r1,[decodeptr,r1,lsl#2]
@	orr r0,r0,r1,lsl#1
@	
@	str r0,[agbptr_1],#4
@	str r0,[agbptr_2],#4
@	str r0,[agbptr_3],#4
@	tst agbptr_1,#0x1F @finished with AGB tile?
@	bne consume_tile_loop
@	@next tile
@	add r0,tilenum,#1
@	ldrh tilenum,[r_tnum],#2
@	cmp r0,tilenum
@	bne consume_next_tile
@	tst tilenum,#0x7F  @crossing 128 tile boundary?
@	bne consume_tile_loop
@	b consume_next_tile
@
@ 	.unreq decodeptr
@ 	.unreq gbcptr
@ 	.unreq d_tiles
@ 	.unreq d_rows
@ 	.unreq tilenum
@ 	.unreq r_tiles
@ 	.unreq r_tnum
@ 	.unreq tilesleft
@ 	.unreq agbptr_1
@ 	.unreq agbptr_2
@ 	.unreq agbptr_3

 .section .iwram.1, "ax", %progbits
irqhandler:	@r0-r3,r12 are safe to use
@----------------------------------------------------------------------------
	mov r2,#REG_BASE
	mov r3,#REG_BASE
	ldr r1,[r2,#REG_IE]!
	and r1,r1,r1,lsr#16	@r1=IE&IF
	ldrh r0,[r3,#-8]	@0x04000000-8 = 0x03FFFFF8: the IWRAM mirror of
	orr r0,r0,r1		@0x03007FF8 (REG_IFBIOS), updated with the pending
	strh r0,[r3,#-8]	@bits OR-ed in - intentional, not a wrong REG_IF
#if PERF_PROFILE
	tst r1,#0x10		@timer 1: record interrupted PC (BIOS saved lr_irq at sp+20)
	beq 0f
	mov r0,#0x10
	strh r0,[r2,#2]		@IF clear
	ldr r0,[sp,#20]
	sub r0,r0,#4
	ldr r12,=perf_sample_count
	ldr r3,[r12]
	add r3,r3,#1
	str r3,[r12]
	sub r3,r3,#1
	mov r3,r3,lsl#20		@count&4095, scaled to a word offset below
	ldr r12,=perf_samples
	str r0,[r12,r3,lsr#18]
	bics r1,r1,#0x10
	bxeq lr
0:
#endif

		@---this CAN'T be interrupted
		ands r0,r1,#0x02		@HBlank: per-line BG palette (only enabled when a game changes BGP mid-frame)
		strneh r0,[r2,#2]		@IF clear
		ldrne pc,hblankfptr		@hblank_palette, or fs_hblank (fullscreen.s)
		ands r0,r1,#0x80
		strneh r0,[r2,#2]		@IF clear
		ldrne r12,serialfptr
		bxne r12
		@---
		adr r12,irq0

		@---this CAN be interrupted
		ands r0,r1,#0x01
		ldrne r12,vblankfptr
		bne jmpintr
		ands r0,r1,#0x04
		ldrne r12,vcountfptr
		bne jmpintr
		
		@----
		moveq r0,r1				@if unknown interrupt occured clear it.
jmpintr:
	strh r0,[r2,#2]				@IF clear

	mrs r3,spsr
	stmfd sp!,{r3,lr}
	mrs r3,cpsr
	bic r3,r3,#0x9f
	orr r3,r3,#0x1f				@--> Enable IRQ & FIQ. Set CPU mode to System.
	msr cpsr_cf,r3
	stmfd sp!,{lr}
	adr lr,irq0

	bx r12


irq0:
	ldmfd sp!,{lr}
	mrs r3,cpsr
	bic r3,r3,#0x9f
	orr r3,r3,#0x92        		@--> Disable IRQ. Enable FIQ. Set CPU mode to IRQ
	msr cpsr_cf,r3
	ldmfd sp!,{r0,lr}
	msr spsr_cf,r0
vbldummy:
	bx lr
@----------------------------------------------------------------------------
vblankfptr: .word vbldummy			@later switched to vblankinterrupt
@serialfptr DCD serialinterrupt
 .if RUMBLE
serialfptr: .word RumbleInterrupt
 .else
serialfptr: .word vbldummy
 .endif
vcountfptr: .word vcountinterrupt
hblankfptr: .word hblank_palette
vcountstate: .word 0
	.pushsection .text		@once a frame: out of IWRAM (room for the HBlank STAT path)
vblankinterrupt:@
@----------------------------------------------------------------------------
	stmfd sp!,{r4-addy,lr}
	ldr globalptr,=GLOBAL_PTR_BASE
	
	@check canary: the stack ran into CHR_DECODE (canary_value_doesnt_match, ROM). Not while
	@the stack is below the canary: then it is live stack data
	ldr r0,=CANARY2
	cmp sp,r0
	bls 0f
	ldr r1,=0xDEADBEEF
	ldr r0,[r0]
	cmp r0,r1
	blne_long canary_value_doesnt_match
0:
	ldrb_ r0,vblank_happened	@the vblanks since the game's last frame ended (up to 3: full
	cmp r0,#3			@screen takes one a frame, so that the frames after a long one
	addlo r0,r0,#1			@do not each wait for the next; the normal picture clears it)
	strb_ r0,vblank_happened
	
	bl_long vbl_display		@display_frame, sprites, tiles (fullscreen.s: or the full screen)
	ldr r1,=vcountfptr		@from vbl_display: do_gba_hdma, or bgp_vcount (full screen)
	str r0,[r1]

	bl_long showfps_

	ldmfd sp!,{r4-addy,pc}
	.ltorg
	.popsection

@@@@@@@
@@@@@@
@@@@@
@@@@
@@@
@@
@
	.ltorg

	.pushsection .text
canary_value_doesnt_match:	@vblankinterrupt: rebuild what the stack overwrote
	mov r11,r11
	b_long build_chr_decode

force_ui_at_top:
	@force first 8 scnalines to contain UI
	@part 1 - save old, find out NEW
	adr_ r4,ui_border_cnt_bic
	ldmia r4,{r0-r3}
	stmfd sp!,{r0-r4,lr}
	ldr_ r1,_ui_border_screen
	orr r1,r1,#1
	bl_long update_ui_border_masks_2
	
	mov r2,#REG_BASE
	@write buffer values for scanline 0
	ldr_ r1,bigbufferbase2
	ldmia r1,{r3-r8}
	
	@force UI visible in first 8 scanlines
	@part 2: Apply changes
	ldr_ r1,ui_border_cnt_bic
	bic r4,r4,r1
	ldr_ r1,ui_border_cnt_orr
	orr r4,r4,r1
	ldr_ r1,_ui_border_screen
	ands r1,r1,#2
	ldr_ r0,_ui_y
	ldr_ r8,_ui_x
	orr r8,r8,r0,lsl#16
	movne r7,r8
	ldrne_ r8,ui_border_scroll3
	
	orr r1,r1,#1
	@update WININ register
	cmp r1,#2
	ldrle r0,=0xFFE8FFFA @one layer
	cmp r1,#3
	ldreq r0,=0xFFECFFFE @two layers
	ldr r1,=ui_icons	@(the clock menu's sprites show outside the game's window too)
	ldr r1,[r1]
	cmp r1,#0
	orrne r0,r0,#0x00100000
	str r0,[r2,#REG_WININ]
	
	add r1,r2,#REG_BG0CNT
	stmia r1,{r3-r8}
	
	mov r0,#0
	strh r0,[r2,#REG_WIN0H]
	
	ldr_ r1,dispcntbase2
	ldrh r0,[r1]
	bic r0,r0,#0x2000 @remove window 0 if present
	strh r0,[r2,#REG_DISPCNT]
	
	@finish up the job at scanline 7, writing new values as scanline 8 starts
	@ldr r0,=do_gba_hdma
	@ldr r1,=vcountfptr
	@str r0,[r1]

	ldr r0,=0x38  + 256*(SCREEN_Y_START-1) @scanline 7, enable vblank+vcount (+hblank request) interrupts
	strh r0,[r2,#REG_DISPSTAT]

	@Force UI visible in first 8 scanlines
	@part 3: Restore old values
	ldmfd sp!,{r0-r4,lr}
	stmia r4,{r0-r3}
	bx lr
	.popsection

	.pushsection .vram1, "ax", %progbits
newframeinit:
	mov r0,#0
	str_ r0,buffer_lastscanline	@and wy_met

	ldr_ r0,bigbufferbase@2
	str_ r0,bigbuffer
	ldr_ r0,dispcntbase@2
	str_ r0,dispcntaddr

	mvn r0,#(SCREEN_Y_START-1)  @-8
	mov r0,r0,lsl#16
	str_ r0,windowyscroll
	b_long newmode
	.popsection

	
	
	@fall thru to newmode  (calls newmode then returns)

newmode:
	ldrb_ r0,lcdctrl
	tst r0,#0x20
	beq entermode0
	ldr_ r0,scanline_oam_position  @if cycles >=scanline_oam_position, inside hblank
	cmp cycles,r0
	ldrb_ r0,scanline
	addmi r0,r0,#1
	cmp r0,#144
	movge r0,#0
	ldrb_ r1,windowY
	cmp r0,r1
	blt entermode0
	
	ldrb_ r1,windowX
	cmp r1,#166
	bgt entermode0
	cmp r1,#7
	ldrle pc,=entermode1_n
	b_long entermode2_n

	@r1=bigbuffer
	@r2=bg01cnt
	@r3=bg23cnt
	@r4=xyscroll
	@r5=xyscroll2
	
	@dispcntdata
	@windata
	@dispcntaddr
	.pushsection .text	@a window from the middle of the line: rare (no game measured uses it)
entermode2_n:	@from newmode, r0 = line (>= WY). Past WY the window shows only if a line of this frame
	ldrb_ r1,windowY	@met WY with the window on, as on the hardware (4 in 1 4B-007 turns it on
	cmp r0,r1		@at line 112 with WY 0, over its status bar: it must stay hidden)
	ldrneb_ r0,scanline	@(in HBlank r0 is the next line: the line itself counts too)
	cmpne r0,r1
	ldrneb_ r1,wy_met
	cmpne r1,#1
	ldrne pc,=entermode0_
entermode2_t:	@from tobuffer: the line reached WY with the window on
	mov r1,#1
	strb_ r1,wy_met
entermode2_:
	mov r0,#2
	strb_ r0,rendermode
	@get LCDC
	ldrb_ r0,lcdctrl
	@default dispcnt | enable win 0, win 1, all 4 bg layers
	ldr r1,=0x5F60 | 0x6F00	@bit 5: OAM access in HBlank (per-line sprites)
	tst r0,#0x02 @sprite enable
	biceq r1,r1,#0x1000
	tst r0,#0x80 @screen off?
@	orreq r1,r1,#0x0F00  ;enable all layers, not necessary since they are on
	biceq r1,r1,#0x3000  @disable win 0, sprites, let the white palette mask the screen
	orr r1,r1,r1,lsl#16
	str_ r1,dispcntdata
	
	@default bgXcnt: 000mmmmm0000ccpp
	ldr r1,= TILEMAP1*0x100 + 0x02	@formerly 1A02
	tst r0,#0x10 @Tile Select
	orreq r1,r1,#0x0008

	orr r1,r1,r1,lsl#16
	tst r0,#0x08 @BG Tilemap
	addne r1,r1,#0x0300
	tst r0,#0x40 @Win Tilemap
	addne r1,r1,#0x03000000

	orr r1,r1,#0x00010000 @priority fix?

	tst r0,#0x01 @BG enable
	bne 0f
	ldrb_ r0,gbcmode	@(GBC: the BG loses its priority over the sprites. Not by low priority for
	cmp r0,#1		@all layers here, as modes 0 and 1 do it: the window's tiles, BG1, would lie
				@over BG2, the BG's colour 0, left of the window: Moorhuhn 2's wipe after a
				@round, LCDC $E6, had the window's black for its sky. The sprites are put in
				@front instead, display_sprites)
	addne r1,r1,#0x0100	@For non-gbc, make all tiles color zero
	.if COLORZERO_CHARBASE == 2
	orrne r1,r1,#0x0008
	.else
	bicne r1,r1,#0x000C
	.endif
0:
	str_ r1,bg01cnt
	add r1,r1,#0x00000100 @for color 0 tiles (BG)
	add r1,r1,#0x01000000
	.if COLORZERO_CHARBASE == 2
	orr r1,r1,#0x00000008
	orr r1,r1,#0x00080000
	.else
	bic r1,r1,#0x0000000C
	bic r1,r1,#0x000C0000
	.endif
	str_ r1,bg23cnt
	@(mode2_update_scroll: in ROM with this. Run by scroll and window writes in the window
	@mode only; at most 0.07% of a game's cycles in 249 games while it was in IWRAM)
mode2_update_scroll:
	ldr_ r1,windowyscroll
	
	@get wx
	ldrb_ r0,windowX
	
	@wx to screen scroll
	rsb r0,r0,#0
	sub r0,r0,#(SCREEN_X_START-7)
	mov r0,r0,lsl#16
	orr r1,r1,r0,lsr#16
	str_ r1,xyscroll2
	
	@wx to GBA window position
	rsb r0,r0,#0
	mov r0,r0,lsr#8
	orr r0,r0,#(SCREEN_X_START+160)
	orr r0,r0,r0,lsl#16
	str_ r0,windata
	
	@get y pos
	ldrb_ r0,scrollY
	sub r0,r0,#SCREEN_Y_START
	mov r1,r0,lsl#16
	
	@get x pos
	ldrb_ r0,scrollX
	sub r0,r0,#SCREEN_X_START
	mov r0,r0,lsl#16
	orr r1,r1,r0,lsr#16
	str_ r1,xyscroll
	bx lr
	.ltorg
	.popsection
	
@nowindow
entermode0:
entermode0_:
	mov r0,#0
	strb_ r0,rendermode
	@get LCDC
	ldrb_ r0,lcdctrl
	
	@default dispcnt, win 1, all 4 bg layers
	ldr r1,=0x5F60			@bit 5: OAM access in HBlank (per-line sprites)
	tst r0,#0x02 @sprite enable
	biceq r1,r1,#0x1000
	orr r1,r1,r1,lsl#16
	str_ r1,dispcntdata
	
	@default bgXcnt: 000mmmmm000cccpp
	ldr r1,= TILEMAP1*0x100 + 0x02	@formerly 1A02
	tst r0,#0x10 @Tile Select
	orreq r1,r1,#0x0008
	tst r0,#0x08 @BG Tilemap
	addne r1,r1,#0x0300
	orr r1,r1,r1,lsl#16
	add r1,r1,#0x01000000 @for color 0 tiles
	orr r1,r1,#0x00010000
	.if COLORZERO_CHARBASE == 2
	orr r1,r1,#0x00080000
	.else
	bic r1,r1,#0x000C0000
	.endif
	tst r0,#0x01 @BG enable
	bne 0f
	ldrb_ r0,gbcmode
	cmp r0,#1
	addne r1,r1,#0x0100
@	orrne r1,r1,#0x0001  ;because there's the unconditional right below this
	.if COLORZERO_CHARBASE == 2
	orrne r1,r1,#0x0008
	.else
	bicne r1,r1,#0x000C
	.endif
	orr r1,r1,#0x0001
	movs r0,#0
0:	
	str_ r1,bg01cnt
	addne r1,r1,#0x0200
	subne r1,r1,#1
	str_ r1,bg23cnt
mode0_update_scroll:
	@get y pos
	ldrb_ r0,scrollY
	sub r0,r0,#SCREEN_Y_START
	mov r1,r0,lsl#16
	
	@get x pos
	ldrb_ r0,scrollX
	sub r0,r0,#SCREEN_X_START
	mov r0,r0,lsl#16
	orr r1,r1,r0,lsr#16
	str_ r1,xyscroll
	bx lr

@nobg
	.pushsection .text	@a window from the line start (Pokémon's text boxes): a few times a frame
tob_wy_hidden:	@tobuffer: the line reaches WY with the window on, but off screen (WX > 166). r0,r2 kept
	mov r1,#1
	strb_ r1,wy_met
	ldr pc,=tob_lines
entermode1_n:	@from newmode, r0 = line (>= WY). Past WY the window shows only if a line of this frame
	ldrb_ r1,windowY	@met WY with the window on, as on the hardware (4 in 1 4B-007 turns it on
	cmp r0,r1		@at line 112 with WY 0, over its status bar: it must stay hidden)
	ldrneb_ r0,scanline	@(in HBlank r0 is the next line: the line itself counts too)
	cmpne r0,r1
	ldrneb_ r1,wy_met
	cmpne r1,#1
	ldrne pc,=entermode0_
entermode1_t:	@from tobuffer: the line reached WY with the window on
	mov r1,#1
	strb_ r1,wy_met
entermode1_:
	mov r0,#1
	strb_ r0,rendermode
	@get LCDC
	ldrb_ r0,lcdctrl
	
	@default dispcnt, win 1, all 4 bg layers
	ldr r1,=0x5F60			@bit 5: OAM access in HBlank (per-line sprites)
	tst r0,#0x02 @sprite enable
	biceq r1,r1,#0x1000
	orr r1,r1,r1,lsl#16
	str_ r1,dispcntdata
	
	@default bgXcnt: 000mmmmm000cccpp
	ldr r1,= TILEMAP1*0x100 + 0x02	@formerly 1A02
	tst r0,#0x10 @Tile Select
	orreq r1,r1,#0x0008
	tst r0,#0x40 @Window Tilemap
	addne r1,r1,#0x0300
	orr r1,r1,r1,lsl#16
	add r1,r1,#0x01000000 @for color 0 tiles
	orr r1,r1,#0x00010000
	.if COLORZERO_CHARBASE == 2
	orr r1,r1,#0x00080000
	.else
	bic r1,r1,#0x000C0000
	.endif
	tst r0,#0x01 @BG enable
	bne 0f
	ldrb_ r0,gbcmode
	cmp r0,#1
	orreq r1,r1,#0x0001
0:	
	str_ r1,bg01cnt
	addne r1,r1,#0x0200
	subne r1,r1,#1
	str_ r1,bg23cnt
	b_long mode1_update_scroll
	.ltorg
	.popsection
	
mode1_update_scroll:
	ldr_ r1,windowyscroll
	@get wx
	ldrb_ r0,windowX
	
	@wx to screen scroll
	rsb r0,r0,#0
	sub r0,r0,#(SCREEN_X_START-7)
	mov r0,r0,lsl#16
	orr r1,r1,r0,lsr#16
	str_ r1,xyscroll
	bx lr
 .pushsection .iwram.3

bufferfinish:
	mov r2,#144
	b 0f
tobuffer:
	ldrb_ r2,scanline
	
	@if in vblank time, always treat scanline as zero
	ldrb r0,lcdstat
	tst r0,#0x01
	movne r2,#0
	bne 0f
	
	@fixme: make it not add 1 for the pre-scanline
	ldr_ r0,scanline_oam_position  @if cycles >=scanline_oam_position, inside hblank
	cmp cycles,r0
	bpl 1f
	@want to know if we are in vblank but scanline 0
	addmi r2,r2,#1
3:
	cmp r2,#145
	b 2f
1:	
	cmp r2,#144
2:
	movge r2,#0
0:
	ldrb_ r1,buffer_lastscanline
	subs r0,r2,r1
	
	bxeq lr
	ble bufferfinish
	
	@check if will reach wy
	ldrb_ addy,windowY
	@it will reach if:
	@s0<wy && s1>=wy
	cmp r1,addy
	bge 0f
	cmp r2,addy
	blt 0f
	@check if will reach a new mode, can only be in "no window" since window wasn't hit yet
	ldrb_ r1,lcdctrl
	tst r1,#0x20
	beq 0f
	ldrb_ r1,windowX
	cmp r1,#166
	ldrgt pc,=tob_wy_hidden	@(WY is met all the same: wy_met, in ROM)
	
	ldrb_ r1,buffer_lastscanline
	@Will enter a window mode, so call rest of routine, then come back to finish
	sub r0,addy,r1
	stmfd sp!,{r2,addy,lr}
	bl 0f
	ldrb_ r1,windowX
	cmp r1,#7
	bgt 1f
	bl_long entermode1_t
	cmp r0,r0
1:
	movgt lr,pc
	ldrgt pc,=entermode2_t
	ldmfd sp!,{r2,addy,lr}

	subs r0,r2,addy
	bxeq lr
0:	
tob_lines:
	strb_ r2,buffer_lastscanline
	ldrb_ r1,rendermode
	cmp r1,#1
	bgt tobuffer_split
	ldrlt_ addy,windowyscroll
	sublt addy,addy,r0,lsl#16
	strlt_ addy,windowyscroll
	
	@r0 = scanlines remaining
	
	@r1=bigbuffer
	@r2=bg01cnt
	@r3=bg23cnt
	@r4=xyscroll
	@r5=xyscroll2
	
	@dispcntdata
	@windata
	@dispcntaddr
	
	@windowyscroll
	
	stmfd sp!,{r3-r8,lr}
	@now we need intervention of UI and Border here
	adr_ addy,bigbuffer
	ldmia addy,{r1-r4}
	mov r5,r4
	mov r6,r4
	mov r7,r4
	
	ldr_ r8,ui_border_cnt_bic
	tst r8,#0xFF000000
	beq 0f
	bic r3,r3,r8
	ldr_ r8,ui_border_cnt_orr
	orr r3,r3,r8
	tst r8,#0x0000FF00
	ldrne_ r6,ui_border_scroll2
	ldr_ r7,ui_border_scroll3
0:	
	mov r8,r0
	ldr_ addy,scanlinehook		@full screen (fullscreen.s) shows none of this: its lines
	ldr lr,=full_line_hook		@are not written (144 lines of 6 words to EWRAM a frame,
	cmp addy,lr			@5,800 cycles), only counted
	ldrne lr,=fs_idle_hook
	cmpne addy,lr
	addeq r1,r1,r0,lsl#3
	addeq r1,r1,r0,lsl#4
	beq 2f
	cmp r0,#144			@a whole frame with one set of registers: not written if
	ldreq pc,=tobuffer_full		@this buffer holds just that (back at tb_fill or tb_skip)
	ldr addy,=tb_state		@else no buffer is known to hold one set
	mov lr,#0
	str lr,[addy]
tb_fill:
1:
	stmia r1!,{r2,r3,r4,r5,r6,r7}
	subs r0,r0,#1
	beq 2f
	stmia r1!,{r2,r3,r4,r5,r6,r7}
	subs r0,r0,#1
	beq 2f
	stmia r1!,{r2,r3,r4,r5,r6,r7}
	subs r0,r0,#1
	beq 2f
	stmia r1!,{r2,r3,r4,r5,r6,r7}
	subs r0,r0,#1
	bne 1b
tb_skip:
2:
	str_ r1,bigbuffer
	
	adrl_ addy,dispcntdata
	ldr_ r2,dispcntaddr
@	add r4,r2,#144*2
	bl apply16
	str_ r2,dispcntaddr
@	mov r2,r4
@	bl apply16
	ldmfd sp!,{r3-r8,pc}
.popsection

	.pushsection .vram1, "ax", %progbits
tb_state:	@the per-line register buffers (BG0CNT_SCROLL_BUFF, ..2) that hold one set of
	@registers in all 144 lines: nonzero if any, the 6 words, the buffers (0: none).
	@Cleared by whatever else writes into them (tobuffer_split, move_ui_2, full_leave)
	@or may have (cleanup_ewram). In VRAM: not where the save code works
	.global tb_state
	.space 36
	.popsection
	.pushsection .text
tobuffer_full:	@tobuffer with all 144 lines to write (once a frame; in ROM). r1 = the buffer,
	@r2-r7 = a line's words. A still picture writes the same 864 words to EWRAM frame
	@after frame (5,800 cycles): on to tb_skip if the buffer holds them, else tb_fill.
	@addy,lr=?
	ldr addy,=tb_state
	ldr lr,[addy]
	cmp lr,#0
	beq 1f
	ldr lr,[addy,#4]
	cmp lr,r2
	ldreq lr,[addy,#8]
	cmpeq lr,r3
	ldreq lr,[addy,#12]
	cmpeq lr,r4
	ldreq lr,[addy,#16]
	cmpeq lr,r5
	ldreq lr,[addy,#20]
	cmpeq lr,r6
	ldreq lr,[addy,#24]
	cmpeq lr,r7
	bne 1f
	ldr lr,[addy,#28]
	cmp lr,r1
	ldrne lr,[addy,#32]
	cmpne lr,r1
	addeq r1,r1,#144*24
	ldreq pc,=tb_skip
	ldr lr,[addy,#28]		@the same words, into the other buffer
	cmp lr,#0
	streq r1,[addy,#28]
	strne r1,[addy,#32]
	ldr pc,=tb_fill
1:	mov lr,#1			@other words: this buffer only
	str lr,[addy],#4
	stmia addy!,{r2-r7}
	mov lr,#0
	stmia addy,{r1,lr}
	ldr pc,=tb_fill
	.ltorg
	.popsection

tobuffer_split:
	stmfd sp!,{r3-r8,lr}
	ldr addy,=tb_state
	mov r1,#0
	str r1,[addy]
	adr_ addy,bigbuffer
	ldmia addy,{r1-r5}
	mov r6,r4
	mov r7,r5

	ldr_ r8,ui_border_cnt_bic
	tst r8,#0xFF000000
	beq 0f
	bic r3,r3,r8
	ldr_ r8,ui_border_cnt_orr
	orr r3,r3,r8
	tst r8,#0x0000FF00
	ldrne_ r6,ui_border_scroll2
	ldr_ r7,ui_border_scroll3
0:	
	mov r8,r0

1:
	stmia r1!,{r2,r3,r4,r5,r6,r7}
	subs r0,r0,#1
	beq 2f
	stmia r1!,{r2,r3,r4,r5,r6,r7}
	subs r0,r0,#1
	beq 2f
	stmia r1!,{r2,r3,r4,r5,r6,r7}
	subs r0,r0,#1
	beq 2f
	stmia r1!,{r2,r3,r4,r5,r6,r7}
	subs r0,r0,#1
	bne 1b
2:
	str_ r1,bigbuffer

	adrl_ addy,dispcntdata
	ldr_ r2,dispcntaddr
	add r4,r2,#144*2
	bl apply16
	str_ r2,dispcntaddr
	mov r2,r4
	adrl_ addy,windata
	bl apply16
	ldmfd sp!,{r3-r8,pc}

apply16:
	@sets halfwords, plus one extra one if end is not aligned
	@r8 = count (in halfwords)
	@r2 = dest, does not have to be word aligned
	@addy = pointer to halfword repeated - 4
	
	@out: r2 = next halfword to write to
	mov r0,r8,lsl#1
	
	@make aligned
	tst r2,#2
	ldrne r1,[addy]!
	strneh r1,[r2],#2
	subne r0,r0,#2
	
apply16_sel:
	mov r0,r0			@b apply16_cpu (APPLY16_CPU) while DMA3 copies per-line
					@sprites (objl_show)
	@DMA transfer, possibly plus one extra halfword
	add r3,r0,#2  @add extra halfword if final halfword is not word aligned
	movs r3,r3,lsr#2
	orrne r3,r3,#0x85000000 @enable, fixed src, inc dest
	movne r1,addy
	movne addy,#REG_BASE
	addne addy,addy,#REG_DM3SAD
	stmneia addy,{r1-r3}		@one store: no interrupt between the registers
	add r2,r2,r0
	bx lr
apply16_cpu:
	ldr r1,[addy]
	add r3,r2,r0
0:	cmp r2,r3
	strlo r1,[r2],#4
	blo 0b
	mov r2,r3
	bx lr
 APPLY16_CPU	= 0xEA000000 + ((apply16_cpu - apply16_sel - 8) >> 2)	@b apply16_cpu there
 APPLY16_DMA	= 0xE1A00000					@mov r0,r0

	.ltorg
	
@
@@
@@@
@@@@
@@@@@
@@@@@@
@@@@@@@

	.pushsection .text
move_ui_2:
	adr_ r2,ui_border_cnt_bic
	ldmia r2,{r4-r7}
@	ldr r4,ui_border_cnt_bic
@	ldr r5,ui_border_cnt_orr
@	ldr r6,ui_border_scroll2
@	ldr r7,ui_border_scroll3
	tst r4,#0xFF000000
	bxeq lr
	ldr r2,=tb_state		@(the buffer's lines change)
	mov r1,#0
	str r1,[r2]
	ldr_ r1,bigbufferbase2
	mov r2,#144
	tst r4,#0x0000FF00
	beq_long _move_ui_2_core
1:
0:
	str r5,[r1,#4]
	str r6,[r1,#16]
	str r7,[r1,#20]
	add r1,r1,#24
	subs r2,r2,#1
	bne 0b
	bx lr
	.popsection
_move_ui_2_core:
0:
	ldr r0,[r1,#4]
	bic r0,r0,r4
	orr r0,r0,r5
	str r0,[r1,#4]
	str r7,[r1,#20]
	add r1,r1,#24
	subs r2,r2,#1
	bne 0b
	bx lr

	.pushsection .text	@once a frame: in ROM
add_ui_border:
	@Check if state of UI and border is correct
	ldr_ r1,_ui_border_screen
	ldr_ r0,_ui_border_request
	str_ r0,_ui_border_screen
	
	and r12,r0,#3
	@update WININ and WINOUT registers
	cmp r12,#2
	ldrle r2,=0xFFE8FFFA @one layer
	cmp r12,#3
	ldreq r2,=0xFFECFFFE @two layers
	cmp r12,#0
	ldreq r2,=0xFFE0FFFA @no extra layers
	mov r3,#REG_BASE
	str r2,[r3,#REG_WININ]

	@set BLDY
	ldrb_ r2,_darkness
	strh r2,[r3,#REG_BLDY]
	tst r2,#0x1F
	moveq r2,#0x0000
	bne_long _add_ui_border_2
_add_ui_border_3:
	str r2,[r3,#REG_BLDMOD]
	
	@now check if UI or border has moved
	cmp r1,r0
	bxeq lr
	b _add_ui_border_4		@(all of this is in .text now: around _add_ui_border_2)

	.pushsection .text
_add_ui_border_2:
	beq 0f
	tst r2,#0x80	@if set the MSBit, brightness up instead of down, all layers + obj + backdrop
	movne r2,#0x00BF
	bne 0f
	@Set BLDMOD: brightness down, all layers + obj + backdrop (the SGB border's transparent
	@pixels show the backdrop). The menu design "Easteregg" (ui.h DESIGN_EGG, bits 3-6 of
	@satoru_border) is white: brightness up instead
	ldrb_ r2,satoru_border
	and r2,r2,#0x78
	cmp r2,#10<<3
	moveq r2,#0x00BF
	movne r2,#0x00FF
	orr r2,r2,#0x3F00	@all of them second targets too: the icon menu's sprites (ui.c) are
	orr r2,r2,#0x00100000	@semi-transparent ones, which blend with BLDALPHA (here 16:0, all
			@sprite and nothing of what is below) instead of being darkened
	cmp r12,#3	@UI and Border visible?
	biceq r2,r2,#0x0004 @no dark for BG2
	cmp r12,#1	@only UI visible?
	biceq r2,r2,#0x0008 @no dark for BG3
0:
	ldr r12,=ui_icons	@the icon menu's sprites show outside the game's window too
	ldr r12,[r12]
	cmp r12,#0
	ldrneh r12,[r3,#REG_WININ+2]	@(WINOUT)
	orrne r12,r12,#0x10
	strneh r12,[r3,#REG_WININ+2]
	b_long _add_ui_border_3
	.popsection
	.ltorg
	.popsection
	.pushsection .text
_add_ui_border_4:
	@now apply the settings to the active (to be displayed) scanline buffers
	adr_ r12,ui_border_cnt_bic
	ldmia r12,{r0-r3}
	stmfd sp!,{r0-r3,lr}		@push old
	ldr_ r1,_ui_border_screen
	bl_long update_ui_border_masks_2	@this gets restored afterwards
	bl_long move_ui_2
	ldmfd sp!,{r0-r3,lr}
	stmia r12,{r0-r3}		@restore old
	bx lr
	.popsection

	.pushsection .text	@a few times a frame: out of IWRAM (room for the Omega DE rumble code
				@in mappers.s and fullscreen.s's fs_tiles_line)
update_ui_border_masks:
	ldr_ r1,_ui_border_request
	str_ r1,_ui_border_buffer
update_ui_border_masks_2:	
	and r0,r1,#3
	cmp r0,#1
	beq 1f
	cmp r0,#2
	beq 2f
	cmp r0,#3
	beq 3f
0: @neither visible
	mov r0,#0
	str_ r0,ui_border_cnt_bic
	str_ r0,ui_border_cnt_orr
	bx lr
1: @UI visible
	ldr r0,=0xFFFF0000
	str_ r0,ui_border_cnt_bic
	@ldr r0,=0x40000000 + UI_TILEMAP*0x1000000 + UI_CHARBASE*0x40000
	ldr r0,=0x00000000 + UI_TILEMAP*0x1000000 + UI_CHARBASE*0x40000
	str_ r0,ui_border_cnt_orr

	mov r0,r1,lsr#8    @ui_x
	bic r0,r0,#0x00FF0000
	mov r1,r1,lsr#24   @ui_y
	orr r0,r0,r1,lsl#16
	
	str_ r0,ui_border_scroll3
	bx lr
2: @Border visible
	ldr r0,=0xFFFF0000
	str_ r0,ui_border_cnt_bic
	ldr r0,= BORDER_TILEMAP*0x1000000 + BORDER_CHARBASE*0x40000
	str_ r0,ui_border_cnt_orr
@snes_screen_y = (224-144)/2 = 40
@gba_screen_y = (160-144)/2 = 8
@snes y >> gba y: 40-8
@snes x >> gba x: 48-40
	ldr r0,= (40-SCREEN_Y_START)*65536 + (48-SCREEN_X_START)
	str_ r0,ui_border_scroll3
	bx lr
3: @UI and Border visible
	mvn r0,#0
	str_ r0,ui_border_cnt_bic
	@ldr r0,=0x00004000 + BORDER_TILEMAP*0x1000000 + BORDER_CHARBASE*0x40000 + UI_TILEMAP*0x100 + UI_CHARBASE*0x04
	ldr r0,=0x00000000 + BORDER_TILEMAP*0x1000000 + BORDER_CHARBASE*0x40000 + UI_TILEMAP*0x100 + UI_CHARBASE*0x04
	str_ r0,ui_border_cnt_orr
	ldr r0,= (40-SCREEN_Y_START)*65536 + (48-SCREEN_X_START)
	str_ r0,ui_border_scroll3

	mov r0,r1,lsr#8    @ui_x
	bic r0,r0,#0x00FF0000
	mov r1,r1,lsr#24   @ui_y
	orr r0,r0,r1,lsl#16

	str_ r0,ui_border_scroll2

	bx lr
	.ltorg
	.popsection


	.pushsection .text
dirty_map_latch:	@newframe_vblank, a frame's lines are through (GBA VBlank interrupt off), then on to
	@update_ui_border_masks. The map rows written up to here go on screen with this frame's
	@registers; what the game writes from here on belongs to the next frame.
	@In step with the GBA the emulator waits for the GBA's VBlank now, and display_bg takes
	@dirty_map_words there (waitframe2: map_off 0). A game behind real time does not wait:
	@the VBlank comes in the middle of a later frame, and took the rows written by then too.
	@Pokemon Prism opens a text box by redrawing the map behind a window over the whole
	@screen (WY 0 for one frame), while it is a frame behind: the new map showed for a frame
	@with the old scroll. So then the rows of the finished frame move to dirty_map_pending,
	@which display_bg takes outside the wait (map_off 64). Not in full screen, which reads
	@dirty_map_words itself (fullscreen.s). r0-r7,r9,r11=?
	ldrb_ r0,novblankwait_
	cmp r0,#1
	ldrneb_ r0,vblank_happened
	cmp r0,#0
	ldr r0,=dirty_map_words
	bne 5f
	ldrb_ r1,map_pending		@in step: rows left in dirty_map_pending go back first
	cmp r1,#0
	beq 9f
	mov r5,#16
0:	ldr r1,[r0,#dirty_map_pending-dirty_map_words]
	ldr r2,[r0]
	mov r3,#0
	str r3,[r0,#dirty_map_pending-dirty_map_words]
	orr r2,r2,r1
	str r2,[r0],#4
	subs r5,r5,#1
	bne 0b
	strb_ r3,map_pending
	b 9f
5:	ldr_ r1,scanlinehook		@behind
	ldr r2,=full_line_hook
	cmp r1,r2
	ldrne r2,=fs_idle_hook
	cmpne r1,r2
	beq 9f
	mov r1,#dirty_map_words-dirty_map_pending
	strb_ r1,map_off
	ldmia r0,{r1-r7,r9}		@most frames write no map row: the 16 words at once
	orr r1,r1,r2			@(r8 is cycles: newframe_vblank goes on with it)
	orr r3,r3,r4
	orr r5,r5,r6
	orr r7,r7,r9
	orr r1,r1,r3
	orr r5,r5,r7
	orr r11,r1,r5
	add r1,r0,#32
	ldmia r1,{r1-r7,r9}
	orr r1,r1,r2
	orr r3,r3,r4
	orr r5,r5,r6
	orr r7,r7,r9
	orr r1,r1,r3
	orr r5,r5,r7
	orr r1,r1,r5
	orrs r1,r1,r11
	beq 9f
	mov r5,#16
0:	ldr r1,[r0]
	cmp r1,#0
	beq 1f
	ldr r2,[r0,#dirty_map_pending-dirty_map_words]
	mov r3,#0
	str r3,[r0]
	orr r2,r2,r1
	str r2,[r0,#dirty_map_pending-dirty_map_words]
	strb_ r5,map_pending
1:	add r0,r0,#4
	subs r5,r5,#1
	bne 0b
9:	b_long update_ui_border_masks
	.ltorg
	.popsection

	.pushsection .text		@once a frame: out of IWRAM
display_frame:	@called at vblank
	stmfd sp!,{globalptr,lr}
	@init windows
	mov r1,#REG_BASE
	ldr r0,=(SCREEN_X_START*256 + (SCREEN_X_START+160))
	strh r0,[r1,#REG_WIN1H]		@Win1H
	ldr r0,=(SCREEN_Y_START*256 + (SCREEN_Y_START+144))*0x10001
	str r0,[r1,#REG_WIN0V]		@Win0V

	@fill line buffers
@	bl fill_line_buffers
	bl_long add_ui_border
	ldrb_ r0,bg_cache_updateok
	movs r0,r0
	blne_long transfer_palette_

	bl_long display_bg
	
	ldmfd sp!,{globalptr,pc}
	.ltorg
	.popsection

display_bg:
	ldrb_ r0,bg_cache_updateok
	ldrb_ r1,sgb_mask
	eor r1,r1,#1
	ands r0,r0,r1
	bxeq lr
	ldrb_ r4,map_off		@(dirty_map_latch)
render_dirty_bg:	@r4 = 0: the rows in dirty_map_words, 64: dirty_map_pending
	ldr r5,=0x00680068
	ldr r6,=0x00070007
	ldr r7,=0x00010001
	ldr r8,=0x72007200
	ldr r9,=0xFDFF
	
	stmfd sp!,{r0,lr}		@[sp]: the dirty words' base. On the stack, not in a variable: the
					@VBlank interrupt's display_bg can come in the middle of a call
					@from full_leave or a state load and left its own base behind
					@(dirty_map_pending): the rest of the map stayed as it was
	.if RESIZABLE
	ldr addy,=XGB_vram_1800
	ldr addy,[addy]
	.else
	ldr addy,=XGB_VRAM+0x1800
	.endif
	
	ldr r1,=dirty_map_words
	sub r1,r1,r4
	str r1,[sp]

	ldr r11,=VRAM_BASE+TILEMAP1*2048 @0x06005000
	bl update_whole_map_2
	.if RESIZABLE
	ldr addy,=XGB_vram_1C00
	ldr addy,[addy]
	.else
	ldr addy,=XGB_VRAM+0x1800+0x400
	.endif
	
	ldr r1,[sp]
	add r1,r1,#32
	str r1,[sp]
	
	ldr r11,=VRAM_BASE+TILEMAP2*2048 @0x06006800
	bl update_whole_map_2
	ldmfd sp!,{r0,pc}

update_whole_map_2:
	ldr r1,[sp]
0:
	and r2,r11,#0x700  @tile number (aligned to multiple of 128)
	ldr r10,[r1,r2,lsr#6]
	
	@clear the word
	mov r0,#0
	str r0,[r1,r2,lsr#6]
	
	movs r10,r10
	bne row_contains_dirty
	@increment destination address and source address by a row
	add r11,r11,#0x100
	add addy,addy,#0x80
	tst r11,#0x7C0
	bne 0b
	bx lr
row_contains_dirty:
	movs r10,r10,lsr#1
	bcs this_word_dirty
	beq no_dirty_remaining
	add addy,addy,#4
	add r11,r11,#8
	b row_contains_dirty
this_word_dirty:
	ldr r4,[addy,r7,lsr#3] @constant 0x2000
	ldr r3,[addy],#4
1:
	and r2,r3,#0xFF00
	and r0,r3,#0xFF
	orr r0,r0,r2,lsl#8
	and r2,r4,#0xFF00
	and r1,r4,#0xFF
	orr r1,r1,r2,lsl#8
	
	@destroys: r0,r1,r2
	@increments: r11 += 4
	@uses masks: r5,r6,r7,r8,r9
	@preserves carry flag
	and r2,r1,r5 @#0x00680068 ;vflip, hflip, +100
	orr r0,r0,r2,lsl#5
	and r2,r1,r6 @#0x00070007 ;palette
	add r2,r2,r7,lsl#3 @#0x00080008 ;+8
	orr r0,r0,r2,lsl#12
	
	add r2,r2,r8 @#0x72007200 ;color 0 tile
	
	str r0,[r11],#4
	str r2,[r11,#0x800-4]
	
	tst r1,#0x80	@high priority tile
	biceq r0,r0,r9	@0xFDFF ;set to tile 512
	orreq r0,r0,#0x200
	tst r1,#0x800000
	biceq r0,r0,r9,lsl#16
	orreq r0,r0,#0x2000000
	str r0,[r11,#0x1000-4]
	
	tst r11,#4
	movne r3,r3,lsr#16
	movne r4,r4,lsr#16
	bne 1b
	b row_contains_dirty

no_dirty_remaining:
	ands r0,r11,#0xFE @tile number 
	movne r1,#0x80
	subne r1,r1,r0,lsr#1
	addne r11,r11,r1,lsl#1
	addne r12,r12,r1
	tst r11,#0x7C0
	bne update_whole_map_2
	bx lr
	
@----------------------------------------------------------------------------
transfer_palette_:
@----------------------------------------------------------------------------
	stmfd sp!,{r0-r9,globalptr,lr}
	ldr globalptr,=GLOBAL_PTR_BASE
	
	ldrb_ r0,update_border_palette
	movs r0,r0
	blne_long _update_the_border_palette
	
	ldr r4,=PALETTE_BASE+256

	ldrb_ r2,sgb_mask
	cmp r2,#2
	bge_long sgb_screen_blank

	ldrb_ r2,lcdctrl0frame
	tst r2,#0x80 @screen off?
	beq_long white_palette
	
	ldr r5,=gbc_palette2
	
	mov r8,#16 @16 palettes

	ldrb_ r1,_gammavalue
	movs r1,r1   
	beq nogamma1
	
pal_loop1:
	mov r9,#4
pal_loop11:
	bl gamma_convert_one
	
	subs r9,r9,#1
	bne pal_loop11
	add r4,r4,#24
	subs r8,r8,#1
	bne pal_loop1
	b aftergamma
nogamma1:
pal_loop2:
	ldmia r5!,{r0,r1}
	stmia r4,{r0,r1}
	add r4,r4,#32
	subs r8,r8,#1
	bne pal_loop2
aftergamma:	
	
	@Copy SGB palette to first entry based on UI selection, this will be removed when proper colorizing is supported
	ldrb_ r0,sgbmode
	movs r0,r0
	beq 9f
	ldrb_ r0,_sgb_palette_number
	movs r0,r0
@	beq 9f
	bne_long _transfer_palette_sgb
_transfer_palette_sgb_2:
9:	
	@for the hell of it, copy first transparent color to color zero
	@DELETEME?
	@only do it if SGB border is visible
	ldrb_ r0,_ui_border_screen
	tst r0,#2
	
	@otherwise pick black border?
	ldr r0,=PALETTE_BASE
	ldr r1,=PALETTE_BASE+0x100
	ldrneh r3,[r1]
	moveq r3,#0
	strh r3,[r0]
	
	@now copy first 8 transparent colors to solid blocks
	ldr r0,=PALETTE_BASE+0xF0
	ldr r1,=PALETTE_BASE+0x100
	mov r2,#8
pal_loop3:
	ldrh r3,[r1],#32
	strh r3,[r0],#2
	
	subs r2,r2,#1
	bne pal_loop3
	
	ldmfd sp!,{r0-r9,globalptr,lr}
	bx lr

	.pushsection .text
_transfer_palette_sgb:	
	ldr r2,=PALETTE_BASE+0x100
	ldr r1,[r2,r0,lsl#5]
	str r1,[r2]
	add r2,r2,#4
	ldr r1,[r2,r0,lsl#5]
	str r1,[r2]
	ldr r2,=PALETTE_BASE+0x200
	ldr r1,[r2,r0,lsl#6]
	str r1,[r2]
	add r2,r2,#4
	ldr r1,[r2,r0,lsl#6]
	str r1,[r2]
	add r2,r2,#0x1C
	ldr r1,[r2,r0,lsl#6]
	str r1,[r2]
	add r2,r2,#4
	ldr r1,[r2,r0,lsl#6]
	str r1,[r2]
	b_long _transfer_palette_sgb_2
	.popsection


	.pushsection .text
white_palette:
	ldrb_ r0,gbcmode
	movs r0,r0
	mvn r0,#0
	bne 3f
	mov r2,#4
sgb_screen_blank:	@SGB screen blanking: 2 = black, 3 = SGB colour 0; 4 = screen off
	mov r0,#0
	cmp r2,#2
	ldrne r0,=SGB_PALETTE @not 2: SGB colour 0
	ldrneh r0,[r0]
	orrne r0,r0,r0,lsl#16
3:
	mov r1,r0
	mov r2,#16
	b_long whitepal_loop
	.popsection
whitepal_loop:
	stmia r4,{r0,r1}
	add r4,r4,#32
	subs r2,r2,#1
	bne whitepal_loop
	b aftergamma

	.pushsection .text

_update_the_border_palette:
	mov r0,#0
	strb_ r0,update_border_palette

update_the_border_palette:
	stmfd sp!,{lr}
	
	ldr r4,=PALETTE_BASE+32
	ldr r5,=BORDER_PALETTE
	
	mov r9,#64 @64 colors

	ldrb_ r1,_gammavalue
	movs r1,r1
	beq 1f
	
0:
	bl_long gamma_convert_one
	subs r9,r9,#1
	bne 0b
	ldmfd sp!,{pc}
	
1:
	ldr r0,[r5],#4
	str r0,[r4],#4
	subs r9,r9,#2
	bne 1b
	ldmfd sp!,{pc}
	.popsection

gamma_convert_one:
	@r5 = src, r4 = dest
	stmfd sp!,{lr}

	ldrh r6,[r5],#2 @read color
	ands r0,r6,#0x1F  @red gamma
	addne r0,r0,#1
	mov r0,r0,lsl#3
	subne r0,r0,#1
	bl gammaconvert
	mov r7,r0
	ands r0,r6,#0x3E0 @green gamma
	addne r0,r0,#0x20
	mov r0,r0,lsr#2
	subne r0,r0,#1
	bl gammaconvert
	orr r7,r7,r0,lsl#5
	ands r0,r6,#0x7C00 @blue gamma
	addne r0,r0,#0x400
	mov r0,r0,lsr#7
	subne r0,r0,#1
	bl gammaconvert
	orr r7,r7,r0,lsl#10 @all combined
	strh r7,[r4],#2
	
	ldmfd sp!,{pc}
@----------------------------------------------------------------------------
gammaconvert:@	takes value in r0(0-0xFF), gamma in r1(0-4),returns new value in r0=0x1F
@----------------------------------------------------------------------------
	rsb r2,r0,#0x100
	mul r3,r2,r2
	rsbs r2,r3,#0x10000
	rsb r3,r1,#4
	orr r0,r0,r0,lsl#8
	mul r2,r1,r2
	mla r0,r3,r0,r2
	mov r0,r0,lsr#13
	bx lr

.pushsection .text
FF46_dma_wait:	@from FF46_W: ld a,n / dec a / jr nz,-3 / ret after the DMA write runs at once.
	@It takes 2 + 4*n - 1 M-cycles (n=$28: 161, not the 163 charged before: Daedalean Opus
	@and Puzzle Road's VBlank handlers ended 8 dots late and their wait for LY=145 missed it,
	@every frame)
	ldrb r0,[gb_pc,#1]
	mov r0,r0,lsl#2
	add r0,r0,#1
	sub cycles,cycles,r0,lsl#(CYC_SHIFT+2)
	mov gb_a,#0			@and leaves A = 0 with the flags of its last dec a (Z and n set,
	and gb_flg,gb_flg,#PSR_C	@h clear, carry as it was): Sei Hai Densetsu's VBlank handler
	orr gb_flg,gb_flg,#PSR_n+PSR_Z	@stores A after the call as its "DMA running" flag; with the
					@DMA's source left in A it never did a DMA again (no sprites)
	ldr lr,[r10,#0xC9*4]		@return to the RET instruction, _C9
	ldr pc,=FF46_W_wait_done
	.ltorg
.popsection

@----------------------------------------------------------------------------
	.pushsection .text	@once a frame (a few times in some games): out of IWRAM
FF46_W:@		sprite DMA transfer
@----------------------------------------------------------------------------
	strb_ r0,oamdma_reg		@reads of $FF46 return the last value written
@	and r0,r0,#0xff		;not needed?
	cmp r0,#0xE0			@$E000-$FFFF sources read WRAM through the echo,
	subhs r0,r0,#0x20		@not HRAM/IO as memmap_tbl maps them for the CPU
	and r1,r0,#0xF0
	adr_ r2,memmap_tbl
	ldr r1,[r2,r1,lsr#2]	@in: addy,r1=addy&0xE000 (for rom_R)
	add r1,r1,r0,lsl#8	@r1=DMA source
	
	@new code: check for 3E 28 3D 20 FD C9
	ldrb r0,[gb_pc,#0]
	cmp r0,#0x3E
	ldreqb r0,[gb_pc,#5]
	cmpeq r0,#0xC9
	ldreqb r0,[gb_pc,#2]
	cmpeq r0,#0x3D
	ldreq pc,=FF46_dma_wait		@(ROM) the wait loop runs at once, back to FF46_W_wait_done
FF46_W_wait_done:
	@are we on scanline 100 or higher (but not in vblank time)
	ldrb_ r0,scanline
	tst cycles,#CYC_LCD_ENABLED
	moveq r0,#0
	cmp r0,#144
	movge r0,#0
	cmp r0,#0
	bne_long ob_dma			@during the lines: sprite bands, or uploaded early
	ldr r2,=oaml0_on		@in VBlank or at line 0 with oaml0_hold on (Lucky Luke): note it
	ldrb r12,[r2]
	tst r12,#1
	beq 4f
	tst cycles,#CYC_LCD_ENABLED
	beq 4f
	ldrb r12,[r2,#1]		@(in VBlank too: Lucky Luke's DMA moves between lines 144-150
	and r12,r12,#0xC0		@and 0, all after newframe_vblank; bits 7, 6: tiles held, an
	orr r12,r12,#OAML0_FRAMES	@OAM DMA at line 143 since)
	strb r12,[r2,#1]
4:	ldr r2,=oband_state		@in VBlank (or with the LCD off): the OAM the next frame's
	mov r12,#1			@lines show until its first DMA during the lines (ob_dma)
	strb r12,[r2,#OB_VBL]
2:
	mov r0,#1
	strb_ r0,gboamdirty
	ldr_ r0,gb_oam_buffer_writing
	b_long after_upload_sprites_early
	.ltorg
	.popsection
after_upload_sprites_early:
	mov r2,#160		@number of sprites on the GB
	stmfd sp!,{r0,r3,r4,lr}
	bl memcpy32
	ldr r1,[sp]
	ldrb r0,mode3_band_on		@Pocket Love 2 (gamespecific.s): per 8-line band
	cmp r0,#0
	bne mode3_bands_go
	@most sprites starting in one 8-line band (Y 1-159), for mode3_sprites
	mov r0,#0
	sub sp,sp,#20			@20 band counts
	str r0,[sp]
	str r0,[sp,#4]
	str r0,[sp,#8]
	str r0,[sp,#12]
	str r0,[sp,#16]
	mov r2,#40
0:	ldrb r3,[r1],#4
	sub r3,r3,#1
	cmp r3,#159
	bhs 1f
	mov r3,r3,lsr#3
	ldrb r4,[sp,r3]
	add r4,r4,#1
	strb r4,[sp,r3]
	cmp r4,r0
	movhi r0,r4
1:	subs r2,r2,#1
	bne 0b
	add sp,sp,#24
	ldmfd sp!,{r3,r4,lr}
	b_long mode3_set
mode3_count:	.word 0		@byte 0: sprites of the band mode3_sprites is set for (0 after updatespeed, and
				@while LCDC has the sprites off); byte 1: those of the last OAM DMA (mode3_set)
mode3_bands:	.skip 20	@sprites on each 8-line band (lines 0-143: 18), at the last OAM DMA
mode3_banded:	.byte 0		@1: the bands differ, mode3_band_hook follows them line by line
mode3_band_on:	.byte 0		@1: count the bands at each OAM DMA (set per game in gamespecific.s)
oaml0_on:	.byte 0		@bit 0: oaml0_hold, bit 1: objoff_snap, bit 2: no rows per OBJ palette (opl_ocps), bit 3: not told it runs on a GBA (gbamode_now) (set per game in gamespecific.s); the next byte: frames
	.byte 0			@left since a sprite DMA at line 0, bit 7 = tiles held
	.align 2
mode3_band_hook:	@from the line handlers (timeout.s mode3_hook_a/b, Pocket Love 2), r1 = the line (kept):
	cmp r1,#1		@at line 1 (band 0) and lines 8, 16, ... 136 the band changes
	tstne r1,#7
	bxne lr
	ldrb r0,mode3_banded
	cmp r0,#0
	bxeq lr
	ldr pc,=mode3_band_next
mode3_bands_go:
	ldmfd sp!,{r1,r3,r4,lr}		@r1 = the OAM copied
	ldr pc,=mode3_count_bands

.pushsection .text
 OAML0_FRAMES = 8		@oaml0_hold stays on this many frames after a sprite DMA at line 0
oaml0_hold:	@newframe_vblank at line 144 (normal screen), r0 = vblank_happened (kept): returns if it is
	@nonzero, else goes on at dirty_ok_and_wait, as before. Lucky Luke writes its hero's tiles at
	@lines 127-140 and copies the OAM for them at line 0 of the next frame (at line 143 when it
	@keeps up, which upload_sprites_early takes): with the OAM of line 144 the new tiles tore the
	@hero apart for a frame. While it does so (a DMA at line 0 in the last OAML0_FRAMES frames)
	@the dirty tiles wait: oaml0_vbl stores them as recent tiles at the vblank, and the vblank
	@after the next line 144 shows them with the OAM copied for them. Then on at after_wait or
	@reenable_vblank. On for the game in gamespecific.s (oaml0_on).
	ldr r2,=oaml0_on
	ldrb r1,[r2]
	tst r1,#1
	beq 8f
	ldrb r1,[r2,#1]
	tst r1,#0x3F			@(on:) the ones let go at the last line 144 still wait, no
	beq 1f				@vblank came between (the GBA frame for that OAM is skipped):
	ldrb_ r3,consume_buffer		@to the screen now
	cmp r3,#1
	bne 1f
	stmfd sp!,{r0,r2,lr}
	bl_long flush_recent_tiles
	ldmfd sp!,{r0,r2,lr}
	ldrb r1,[r2,#1]
1:	ldrb_ r3,consume_buffer
	tst r1,#0x80			@recent tiles held since the vblank (or stored at a DMA at line
	movne r3,#2			@143, upload_sprites_early): to the screen at the next vblank,
	cmp r3,#2			@with the OAM of this line 144
	moveq r3,#1
	streqb_ r3,consume_buffer
	tst r1,#0x40			@an OAM DMA at line 143 (upload_sprites_early) with tiles held:
	movne r12,#1			@this frame's dirty tiles go with them, after them
	moveq r12,#0
	bic r1,r1,#0xC0
	tst cycles,#CYC_LCD_ENABLED	@(the LCD off: nothing waits)
	moveq r1,#0
	subs r1,r1,#1
	movmi r1,#0
	strb r1,[r2,#1]
	bmi 8f				@no DMA at line 0 lately: as before
	ldrb_ r3,dmamode		@(Shantae's DMA packets: as before)
	cmp r3,#2
	beq 8f
	strb_ r12,consume_dirty		@else this frame's dirty tiles wait for oaml0_vbl
	cmp r0,#0			@the vblank came already: on after it, else wait for it
	ldreq pc,=reenable_vblank
	mov r0,#0
	strb_ r0,vblank_happened
	ldr pc,=after_wait
8:	movs r0,r0
	ldreq pc,=dirty_ok_and_wait
	bx lr

oaml0_vbl:	@vbl_display (normal screen), after consume_recent_tiles: while oaml0_hold is on, the dirty
	@tiles go to the recent tiles, held until the next line 144 (when none are held or waiting).
	ldr r2,=oaml0_on
	ldrb r1,[r2]
	tst r1,#1
	bxeq lr
	ldrb r1,[r2,#1]
	tst r1,#0x3F			@(frames left)
	bxeq lr
	tst r1,#0x80
	bxne lr
	ldrb_ r0,consume_buffer
	cmp r0,#0
	bxne lr
	stmfd sp!,{r2,lr}
	bl_long store_recent_tiles
	ldmfd sp!,{r2,lr}
	ldrb r1,[r2,#1]
	orr r1,r1,#0x80
	strb r1,[r2,#1]
	bx lr

ob_dma:	@a sprite DMA during the lines (FF46_W). in: r0 = line (1-143), r1 = source
	@Moorhuhn 2 loads OAM three times a frame (lines 14, 82, 127: field, crosshair, status
	@bar and shells). The sprites of the OAM before such a DMA that are on the lines since
	@the one before go to the band list (oband_state); ob_show puts them after the 40.
	ldr r2,=oband_state
	ldrb r12,[r2,#OB_FIRST]
	cmp r12,#0
	bne 1f
	cmp r0,#100			@the first one in this frame, at line 100 or later: the next
	bge upload_sprites_early	@frame's sprites, uploaded early (Donkey Kong Land)
	ldrb r12,[r2,#OB_VBL]		@with a DMA in VBlank (Chiki Chiki Machine Mou Race: its status
	cmp r12,#0			@bar's sprites at lines 0-45, the race's from line 46) the
	movne r12,#1			@lines before show that OAM: a band from line 0 (the 40 are
	strneb r12,[r2,#OB_FIRST]	@hidden from line 1 on)
	movne r12,#0
	strneb r12,[r2,#OB_START]
	bne 1f
	strb r0,[r2,#OB_FIRST]		@else they show the frame's last OAM (and so did they in the
	strb r0,[r2,#OB_START]		@frame before)
	b 9f
1:	str lr,[sp,#-4]!
	bl ob_collect
	ldr lr,[sp],#4
9:	mov r0,#1
	strb_ r0,gboamdirty
	ldr_ r0,gb_oam_buffer_writing
	b_long after_upload_sprites_early

ob_collect:	@ob_dma, objl_band: the sprites of the OAM the game sees that are on the lines from
	@OB_START to r0-1 go to the band list; OB_START = r0. in: r0 = line, r2 = oband_state.
	@r12=?
	stmfd sp!,{r1,r3-r7}
	ldr_ r12,scanlinehook		@full screen (fullscreen.s) draws from its own copies of
	ldr r3,=full_line_hook		@the OAM (fs_oamsnap) and only needs OB_START: no list
	cmp r12,r3
	ldrne r3,=fs_idle_hook
	cmpne r12,r3
	ldrb r3,[r2,#OB_START]		@lines r3 to r0-1 showed the OAM before this DMA
	strb r0,[r2,#OB_START]
	beq 5f
	ldrb_ r4,gboamdirty		@the OAM the game sees (as OAM_R)
	tst r4,#0x80
	ldreq_ r4,gb_oam_buffer_writing
	ldrne_ r4,gb_oam_buffer_screen
	ldrb_ r5,lcdctrl
	tst r5,#4
	moveq r5,#8			@sprite height
	movne r5,#16
	ldrb r6,[r2,#OB_N]
	add r12,r2,#OB_ENT
	add r12,r12,r6,lsl#2
	add r7,r4,#160
2:	cmp r6,#OB_MAX
	bhs 4f
	ldrb r1,[r4],#4			@Y: lines Y-16 to Y-16+height-1
	sub r1,r1,#16
	cmp r1,r0
	bge 3f				@starts at this line or later
	add r1,r1,r5
	cmp r1,r3
	ble 3f				@ends before the band
	ldr r1,[r4,#-4]
	str r1,[r12],#4
	add r6,r6,#1
3:	cmp r4,r7
	bne 2b
4:	strb r6,[r2,#OB_N]
5:	ldmfd sp!,{r1,r3-r7}
	bx lr

upload_sprites_early:
	@donkey kong land, beavis and butthead, etc upload sprites early (before vblank time)
	mov r0,#3
	strb_ r0,gboamdirty
	@swap oam_buffer_alt and oam_buffer_writing and
	@write new OAM data to oam_buffer_writing
	ldr_ r0,gb_oam_buffer_alt
	ldr_ r2,gb_oam_buffer_writing
	str_ r2,gb_oam_buffer_alt
	str_ r0,gb_oam_buffer_writing
	
	stmfd sp!,{r0,r1,r12,lr}
	ldr r0,=oaml0_on+1		@recent tiles held (oaml0_hold): they and this OAM's dirty tiles
	ldrb r1,[r0]			@go to the screen together at the vblank after line 144, not now
	tst r1,#0x80			@(that would change them under the picture on screen)
	orrne r1,r1,#0x40
	strneb r1,[r0]
	bne 1f
	bl flush_recent_tiles   @preserves registers
	bl_long store_recent_tiles
	mov r0,#2
	strb_ r0,consume_buffer
1:	ldmfd sp!,{r0,r1,r12,lr}
	b_long after_upload_sprites_early
.popsection

.pushsection .text
mode3_count_bands:	@from after_upload_sprites_early (Pocket Love 2: every OAM DMA): r1 = the OAM.
	@Sprites on each 8-line band, so mode3_sprites makes mode 3 longer only on the bands with
	@sprites: with one value for all lines (the busiest band's), Pocket Love 2's VRAM copy, which
	@checks STAT after each byte and retries in mode 2/3, failed on every line; on hardware (and
	@mGBA) it fails on its portrait lines and gets done on the others. r0-r2 = ?
	stmfd sp!,{r3-r6,lr}
	ldr r6,=mode3_bands
	mov r0,#0
	mov r2,#20
1:	subs r2,r2,#1
	strb r0,[r6,r2]
	bne 1b
	ldrb_ r2,lcdctrl
	tst r2,#4
	moveq r5,#7
	movne r5,#15		@height - 1
	mov r2,#40
0:	ldrb r3,[r1],#4
	subs r3,r3,#16			@top line
	add r4,r3,r5			@bottom line
	movmi r3,#0
	cmp r4,#0
	blt 1f
	cmp r3,#143
	bgt 1f
	cmp r4,#143
	movgt r4,#143
	mov r3,r3,lsr#3
	mov r4,r4,lsr#3
2:	ldrb r0,[r6,r3]			@(mode3_sprites caps at 10)
	add r0,r0,#1
	strb r0,[r6,r3]
	add r3,r3,#1
	cmp r3,r4
	ble 2b
1:	subs r2,r2,#1
	bne 0b
	ldmfd sp!,{r3-r6,lr}
mode3_bands_done:	@from mode3_count_bands: do the 18 bands differ? Then the current line's band
	stmfd sp!,{r3,lr}
	ldr r2,=mode3_bands
	ldrb r0,[r2]
	mov r1,#17
1:	ldrb r3,[r2,r1]
	cmp r3,r0
	bne 2f
	subs r1,r1,#1
	bne 1b
2:	movs r1,r1
	movne r1,#1
	strb r1,[r2,#20]		@mode3_banded
	ldrb_ r1,scanline		@(band 0 outside the lines)
	tst cycles,#CYC_LCD_ENABLED
	moveq r1,#0
	cmp r1,#144
	movhs r1,#0
	bl mode3_band_next
	ldmfd sp!,{r3,pc}
mode3_band_next:	@r1 = a line (kept): mode3_sprites for its band if that differs
	stmfd sp!,{r1,lr}
	ldr r2,=mode3_bands
	ldrb r0,[r2,r1,lsr#3]
	ldr r2,=mode3_count
	ldr r1,[r2]
	cmp r0,r1
	ldmeqfd sp!,{r1,pc}
	str r0,[r2]
	bl mode3_sprites
	ldmfd sp!,{r1,pc}
	.ltorg
.popsection

	.pushsection .text
mode3_set:	@after_upload_sprites_early: r0 = sprites in the busiest 8-line band of this OAM DMA
	ldr r2,=mode3_count
	strb r0,[r2,#1]
	ldrb_ r1,lcdctrl
mode3_obj:	@FF40_W_rare: r1 = LCDC, its sprite bit having changed. With the sprites switched off
	@mode 3 is as short as without any (as on hardware and in mGBA): Rainbow Islands' title has LCDC
	@$80 on lines 0-57 with ten sprites in a band of its OAM, waits for mode 0 and writes 32 palette
	@bytes from there into the next line's mode 2. With mode 0 seen 52 dots late the last bytes came
	@in mode 3 and were dropped: wrong colours in the logo, a black bar below it. r0-r2 = ?
	ldr r2,=mode3_count
	ldrb r0,[r2,#1]
	tst r1,#0x02
	moveq r0,#0
	ldrb r1,[r2]
	cmp r0,r1
	bxeq lr
	strb r0,[r2]
mode3_sprites:	@sprites make mode 3 longer (about 6 dots each, up to 10 a line). Approximated
	@for all lines from the busiest 8-line band at the last OAM DMA: STAT reads see mode 0
	@later. Turok 3 compares STAT samples taken with and without sprites (an emulator
	@check). in: r0=sprites in that band. r0-r2=?
	cmp r0,#10
	movhi r0,#10
	add r0,r0,r0,lsl#1
	mov r0,r0,lsr#1			@imm8 steps (4 dots single speed, 2 double) the thresholds move
	ldr r2,=FF41_modifydata
	ldr_ r1,cyclesperscanline
	cmp r1,#SINGLE_SPEED
	movne r0,r0,lsl#1
	ldreq r1,[r2]			@cmp cycles,#204*CYCLE
	ldrne r1,[r2,#8]
	sub r1,r1,r0
	addeq r2,r2,#40			@subs r2,cycles,#204*CYCLE
	addne r2,r2,#44
	ldr r2,[r2]
	sub r2,r2,r0
	ldr r0,=FF41_modify1
	str r1,[r0]
	ldr r0,=FF41_hack_setmode0
	str r2,[r0]
	and r0,r1,#0xF00		@mode0_start, as in updatespeed
	and r1,r1,#0xFF
	mov r0,r0,lsr#7
	mov r1,r1,ror r0
	ldr r0,=mode0_start
	str r1,[r0]
	bx lr

ob_split_conv:	@ob_show, the sprite size having been switched at line r0 (OL_SSPLIT): sprites that
	@start above that line have the other size than the frame's end (r6, r7). One at a time by dm_conv.
	@in: as dm_conv
	stmfd sp!,{r4,r8,r11,lr}
	add r4,r0,#16
	mov r8,r9
	mov r11,r6
1:	ldrb r0,[addy]
	mov r6,r11
	cmp r0,r4
	eorlo r6,r6,#0x8000
	cmp r6,#0
	mvneq r7,#0
	mvnne r7,#1
	add r9,addy,#4
	bl_long dm_conv
	cmp addy,r8
	bne 1b
	ldmfd sp!,{r4,r8,r11,pc}
ds_range_conv:	@display_sprites: the sprites whose Y byte is from r0's low byte up to below its second
	@byte (lines + 16) have one size, the others the other (r6, r7: the frame's). in: as dm_conv
	stmfd sp!,{r4,r8,r11,lr}
	mov r4,r0
	mov r8,r9
	mov r11,r6
	and r3,r4,#0xFF			@r6 is the size line 75 started with (lcdctrl0midframe, line1_to_71):
	rsb r1,r3,r4,lsr#8		@with that line among them, they have it and the others have not
	rsb r3,r3,#75+16
	cmp r3,r1
	eorlo r11,r11,#0x8000
1:	mov r0,addy			@the sprites from here on that are on one side, in one go
	mov r1,r8
	mov r3,r4
	adr r9,ds_run+1
	mov lr,pc
	bx r9
	mov r9,r0
	mov r6,r11
	cmp r1,#0
	eorne r6,r6,#0x8000
	cmp r6,#0
	orr r7,r7,#1			@(the other bits as obj_front left them)
	bicne r7,r7,#1
	bl_long dm_conv
	cmp addy,r8
	bne 1b
	ldmfd sp!,{r4,r8,r11,pc}
	.thumb
	.thumb_func
ds_run:	@Thumb (ROM: half an ARM instruction's time). in: r0 = GB OAM entry, r1 = end of the entries, r3 = the
	@two Y bytes as ds_range_conv takes them. out: r0 = the first entry on that entry's other side (or r1),
	@r1 = not 0: these are between the two. r3=?
	push {r4-r6}
	lsl r4,r3,#24
	lsr r4,r4,#24
	lsr r3,r3,#8
	sub r3,r3,r4
	mov r5,r1
	ldrb r6,[r0]
	sub r6,r6,r4
	cmp r6,r3
	bhs 2f
	mov r1,#1			@between: on to the first that is not (four at a time: a branch taken
0:	ldrb r6,[r0,#4]
	sub r6,r6,r4
	cmp r6,r3
	bhs 6f
	ldrb r6,[r0,#8]
	sub r6,r6,r4
	cmp r6,r3
	bhs 5f
	ldrb r6,[r0,#12]
	sub r6,r6,r4
	cmp r6,r3
	bhs 4f
	ldrb r6,[r0,#16]
	sub r6,r6,r4
	cmp r6,r3
	bhs 3f
	add r0,#16
	cmp r0,r5
	blo 0b
	b 7f
2:	mov r1,#0			@costs as much as three instructions; it may look at up to three
0:	ldrb r6,[r0,#4]
	sub r6,r6,r4
	cmp r6,r3
	blo 6f
	ldrb r6,[r0,#8]
	sub r6,r6,r4
	cmp r6,r3
	blo 5f
	ldrb r6,[r0,#12]
	sub r6,r6,r4
	cmp r6,r3
	blo 4f
	ldrb r6,[r0,#16]
	sub r6,r6,r4
	cmp r6,r3
	blo 3f
	add r0,#16
	cmp r0,r5
	blo 0b
	b 7f
3:	add r0,#4			@entries behind the end, which count for nothing)
4:	add r0,#4
5:	add r0,#4
6:	add r0,#4
7:	cmp r0,r5
	bls 8f
	mov r0,r5
8:	pop {r4-r6}
	bx lr
	.arm
	.align 2
	.ltorg
	.popsection


	.macro obj_front reg	@in: \reg = lcdctrl0frame, r5 = gbcmode, r7 = dm_conv's mask for attribute 2.
	@GBC with LCDC bit 0 clear at the frame's start and now, at its end: the BG has no priority
	@over the sprites, none is behind it (the mask takes their bit 10: OBJ priority 2 for all)
	ldrb_ r1,lcdctrl
	orr \reg,\reg,r1
	tst \reg,#0x01
	cmpeq r5,#1
	biceq r7,r7,#PRIORITY>>1
	.endm
	.pushsection .text	@(once a frame: in ROM)
display_sprites:
@----------------------------------------------------------------------------
OAMfinish:@		transfer OAM from GB to GBA
@----------------------------------------------------------------------------
 PRIORITY = 0x800	@0x800=AGB OBJ priority 2
	ldr_ addy,gb_oam_buffer_screen
	add r9,addy,#0xA0
	mov r2,#AGB_OAM
 	
	ldrb_ r5,gbcmode

	ldrb_ r0,lcdctrl0frame
@	ldr r0,active_lcdcbuff
@	ldrb r0,[r0,#71]	;8x16?
@	ldrb r0,lcdctrl		;8x16?
	ands r6,r0,#0x04		@8x16: tall shape, even tiles
	movne r6,#0x8000
	mvneq r7,#0
	mvnne r7,#1
	obj_front r0
	ldr r0,=opl_state
	ldrb r1,[r0,#OPL_MASK]
	ldr r0,[r0,#-4]
	ldr r3,=OPL_MAGIC
	cmp r0,r3
	movne r1,#0
	ldreq r0,=objl_state		@the sprite size was switched during the lines (not while save code
	ldreqb r0,[r0,#OL_SSPLIT]	@has its data in the state: no magic)
	orreq r1,r1,r0,lsl#8
	cmp r1,#0
	ldreq pc,=dm_conv
	str lr,[sp,#-4]!
	str r1,[sp,#-4]!
	movs r0,r1,lsr#8		@the first line after the last switch,
	beq 2f
	ldr r3,=opl_state
	ldrb r3,[r3,#OPL_SSZ1]		@and after the first
	cmp r3,#0xFF			@more than twice: the frame's size for all, as before
	cmpne r3,#0
	beq 2f
	cmp r3,r0			@once: the sprites that start above that line have another size than
	moveq r3,#0			@those below (Star Ocean - Blue Sphere's title: 8x16 from the VBlank,
	addne r3,r3,#16			@8x8 from line 64: the planet showed its upper halves). Twice: those that
	add r0,r0,#16			@start between the two than the others (dmg-acid2's mouth)
	orr r0,r3,r0,lsl#8
	bl_long ds_range_conv
	b 1f
2:	bl_long dm_conv
1:	ldr r1,[sp],#4
	ldr lr,[sp],#4
	tst r1,#0xFF
	bxeq lr
	ldr pc,=opl_sprites		@OBJ palettes with two sets (FF6B_W)
	.ltorg
	.popsection
dm_conv:	@display_sprites, ob_show, ob_split_conv: addy = GB OAM entries, r9 = their end, r2 = GBA OAM, r5-r7 as there
dm11:
	ldr r3,[addy],#4
	ands r0,r3,#0xff
	beq dm10		@skip if sprite Y=0
	cmp r0,#159
	bhi dm10		@skip if sprite Y>159

	add r0,r0,#(-16+SCREEN_Y_START)
	and r0,r0,#0xff

	and r1,r3,#0xff00
	add r1,r1,#(SCREEN_X_START-8)*256	@adjusted x
	orr r0,r0,r1,lsl#8
	and r1,r3,#0x60000000	@flip
	orr r0,r0,r1,lsr#1
	orr r0,r0,r6
	str r0,[r2],#4		@store OBJ Atr 0,1

@  Bit7   OBJ-to-BG Priority (0=OBJ Above BG, 1=OBJ Behind BG color 1-3)
@         (Used for both BG and Window. BG color 0 is always behind OBJ)
@  Bit6   Y flip          (0=Normal, 1=Vertically mirrored)
@  Bit5   X flip          (0=Normal, 1=Horizontally mirrored)
@  Bit4   Palette number  **Non CGB Mode Only** (0=OBP0, 1=OBP1)
@  Bit3   Tile VRAM-Bank  **CGB Mode Only**     (0=Bank 0, 1=Bank 1)
@  Bit2-0 Palette number  **CGB Mode Only**     (OBP0-7)

@  Bit   Expl.
@  0-9   Character Name          (0-1023=Tile Number)
@  10-11 Priority relative to BG (0-3; 0=Highest)
@  12-15 Palette Number   (0-15) (Not used in 256 color/1 palette mode)


	mov r1,#PRIORITY
	tst r3,#0x80000000	@priority
	orrne r1,r1,#PRIORITY>>1
	cmp r5,#0
	@gbc vram bank
	andne r0,r3,#0x08000000
	orrne r1,r1,r0,lsr#19
	@gbc color
	andne r0,r3,#0x07000000
	orrne r1,r1,r0,lsr#12
@	;gb color
	andeq r0,r3,#0x10000000
	orreq r1,r1,r0,lsr#16
	@tile
	and r0,r3,#0x00FF0000
	orr r1,r1,r0,lsr#16
	and r1,r1,r7
	.if OBJ_BASE == 0x14000	
	add r1,r1,#512
	.endif
	strh r1,[r2],#4		@store OBJ Atr 2
dm9:
	cmp addy,r9
	bne dm11
	bx lr
dm10:
	mov r0,#0x2a0		@double, y=160
	str r0,[r2],#8
	b dm9




	.pushsection .vram1, "ax", %progbits	@runs twice per frame: out of IWRAM
@----------------------------------------------------------------------------
vcountinterrupt:
@----------------------------------------------------------------------------

do_gba_hdma:
	mov r12,globalptr
	ldr globalptr,=GLOBAL_PTR_BASE
	mov r1,#REG_BASE		@stop the DMAs (end_gba_hdma normally has) so the
	strh r1,[r1,#REG_DM0CNT_H]	@starts below always latch the new sources
	strh r1,[r1,#REG_DM1CNT_H]
	strh r1,[r1,#REG_DM2CNT_H]
	ldr r0,=REG_BASE+REG_DM0SAD
	ldr_ r1,bigbufferbase2
@	add r1,r1,#24  ;because first scanline was already displayed
	ldr r2,=REG_BASE+REG_BG0CNT
	ldr r3,=0xA6600006
	stmia r0!,{r1-r3}
	ldr_ r1,dispcntbase2
@	add r1,r1,#2   ;because first scanline was already displayed
	ldr r2,=REG_BASE+REG_DISPCNT
	ldr r3,=0xA2600001
	stmia r0!,{r1-r3}
@	ldr_ r1,dispcntbase2
	add r1,r1,#288
@	add r1,r1,#2   ;because first scanline was already displayed
	ldr r2,=REG_BASE+REG_WIN0H
	ldr r3,=0xA2600001
	stmia r0!,{r1-r3}

	ldr r0,=end_gba_hdma
	ldr r1,=vcountfptr
	str r0,[r1]

	mov r2,#REG_BASE
	ldr r0,=0x38 + 256*(SCREEN_Y_START+144-1) @scanline 144+8-1, enable vblank+vcount (+hblank request) interrupts
	strh r0,[r2,#REG_DISPSTAT]

	str lr,[sp,#-4]!
	ldr r0,=bgp_state		@per-line BG palettes for this frame (or the last one)?
	ldr r1,[r0,#BGP_DISPLAY]
	ldr r0,[r0,#BGP_SHOW]
	orrs r0,r0,r1
	blne_long bgp_line7
	ldr r0,=cgbp_state
	ldr r1,[r0,#CP_DISPLAY]
	ldr r0,[r0,#CP_SHOW]
	orrs r0,r0,r1
	blne_long cgbp_line7
	ldr lr,[sp],#4

	ldr_ r0,_ui_border_screen
	and r0,r0,#3
	@update WININ and WINOUT registers
	cmp r0,#2
	ldrle r1,=0xFFE8FFFA @one layer
	cmp r0,#3
	ldreq r1,=0xFFECFFFE @two layers
	cmp r0,#0
	ldreq r1,=0xFFE0FFFA @no extra layers
	ldr r0,=ui_icons	@(the clock menu's sprites show outside the game's window too)
	ldr r0,[r0]
	cmp r0,#0
	orrne r1,r1,#0x00100000
	str r1,[r2,#REG_WININ]



	mov globalptr,r12
	bx lr
	
	.ltorg
	.popsection

	.pushsection .text	@once a frame: kept out of .vram1, which is full
end_gba_hdma:
	mov r2,#REG_BASE
	strh r2,[r2,#REG_DM0CNT_H]	@DMA stop
	strh r2,[r2,#REG_DM1CNT_H]
	strh r2,[r2,#REG_DM2CNT_H]
	strh r2,[r2,#REG_DM3CNT_H]	@per-line sprites (objl_show), if on

	ldr r0,=vbldummy
	ldr r1,=vcountfptr
	str r0,[r1]

	mov r0,#0x0018 @scanline 0, enable vblank interrupt (+hblank request)
	strh r0,[r2,#REG_DISPSTAT]

	ldrb r0,[r2,#REG_IE]
	bic r0,r0,#2			@per-line BG palette off until line 7
	strb r0,[r2,#REG_IE]

	bx lr
	.ltorg
	.popsection
	
	


@@----------------------------------------------------------------------------
@vcountinterrupt; for palette changes
@@----------------------------------------------------------------------------
@	stmfd sp!,{r4-r7}
@	ldr r4,=PALETTE_BASE
@	adr r0,palrptr
@	ldr r1,[r0]
@	ldr r6,[r0,#4]
@	cmp r1,r6
@	beq vci_return
@	
@	ldr r2,=palbuff
@	ldr r12,[r1,r2]
@vci_loop1
@	mov r5,r12,lsr#16
@	;bg color?
@	tst r12,#0x00000600
@	and r3,r12,#0x00007800
@	moveq r7,r3,lsr#10
@	streqh r5,[r4,r7]
@	mov r3,r3,lsr#6
@	and r7,r12,#0x00000600
@	mov r7,r7,lsr#8
@	orr r3,r3,r7
@	add r3,r3,#256
@	strh r5,[r4,r3]
@	add r1,r1,#4
@	bic r1,r1,#0x200
@	str r1,[r0]
@	cmp r1,r6
@	beq vci_return
@	and r3,r12,#0x000000FF
@	ldr r12,[r1,r2]
@	and r5,r12,#0x000000FF
@	cmp r3,r5
@	beq vci_loop1
@	ldr r7,=REG_BASE+REG_DISPSTAT
@	ldrh r0,[r7]
@	bic r0,r0,#0xFF00
@	orr r0,r0,r12,lsl#8
@	strh r0,[r7]	
@vci_return	
@	ldmfd sp!,{r4-r7}
@	bx lr
	



@this code is broken...
@merge_recent_tiles
@	ldrb r0,recenttilesfull
@	movs r0,r0
@	bxne lr
@
@	;This shouldn't happen when VSYNC is on, but it does anyway!  Find out why!
@	
@	;Only used when vsync is off, fixes garbage when there are two tile updates before a GBA vblank.
@	
@	;psuedocode:
@	;if len1*2+len2*2>max_len*2, then just give up and flush buffer1
@	;copy tile numbers and tile data from buffer2 to buffer1, then swap again
@	
@	;find length of buffer2
@	ldr r1,dmarecent_tilenum  ;buffer2
@	sub r1,r1,#2
@strlen1
@	ldrh r0,[r1,#2]!
@	tst r0,#0x8000
@	beq strlen1
@	ldr r0,dmarecent_tilenum  ;buffer2
@	subs r0,r1,r0
@	;if buffer2 is empty, just swap.
@	beq just_unswap
@	
@	;now r0=length of buffer2*2, r1=buffer2+r0
@	
@	;find length of buffer1
@	stmfd sp!,{r2-addy,lr}
@	ldr r3,recent_tilenum
@	sub r4,r3,#2
@strlen2
@	ldrh r6,[r4,#2]!
@	tst r6,#0x8000
@	beq strlen2
@	sub r5,r4,r3
@	add r6,r0,r5
@	cmp r6,#MAX_RECENT_TILES*2
@	bgt merge_giveup
@
@	;r0 = length of buffer2*2
@	;r5 = length of buffer1*2
@	
@	ldr r0,recent_tilenum
@	ldr r1,recent_tiles
@	add r0,r0,r5
@	add r1,r1,r5,lsl#3
@	ldr r2,dmarecent_tilenum
@	ldr r3,dmarecent_tiles
@	;r0 = dest inside buffer2
@	;r1 = dest position inside buffer2
@	;r2 = src inside buffer1
@	;r3 = src position inside buffer1
@	
@	
@	
@	ldr r2,dmarecent_tiles
@	add r0,r2,r0,lsl#3
@	ldr r2,recent_tiles
@	
@	;copy!
@	ldrh r6,[r2]
@	mov r7,#0x8000 ;mark as empty
@	strh r7,[r2],#2
@mergeloop
@	strh r6,[r0],#2
@	ldmia r3!,{r6,r7,r8,r9}
@	stmia r1!,{r6,r7,r8,r9}
@	ldrh r6,[r2],#2
@	subs r5,r5,#2
@	bne mergeloop
@	ldmfd sp!,{r2-addy,lr}
@	b just_unswap
@merge_giveup
@	bl flush_recent_tiles
@	ldmfd sp!,{r2-addy,pc}


	.pushsection .vram1, "ax", %progbits
@----------------------------------------------------------------------------
	.pushsection .text
sgb_attr_bufferfinish:	@newframe_vblank: SGB colour attributes of the BG and window, bufferfinish, and the
	@the sprite bands (ob_frame)
	stmfd sp!,{lr}
	bl ob_frame
	bl_long bufferfinish		@first: the lines of the frame (sgb_attr_frame reads their scroll)
	ldrb_ r0,sgbmode
	movs r0,r0
	ldmeqfd sp!,{pc}
	ldrb_ r0,scrollX
	ldrb_ r1,scrollY
	orr r0,r0,r1,lsl#8
	ldrb_ r1,lcdctrl
	orr r0,r0,r1,lsl#16
	ldrb_ r1,windowX
	ldrb_ r2,windowY
	orr r1,r1,r2,lsl#8
	.if RESIZABLE
	ldr_ r2,sgb_attributes
	.else
	ldr r2,=SGB_ATTRIBUTES
	.endif
	ldr_ r3,bigbufferbase		@the frame's lines (6 words each), none in full screen
	ldr_ r12,scanlinehook
	ldr lr,=full_line_hook
	cmp r12,lr
	ldrne lr,=fs_idle_hook
	cmpne r12,lr
	moveq r3,#0
	ldr r12,=sgb_attr_frame		@sgbattr.c
	mov lr,pc
	bx r12
	ldmfd sp!,{pc}
@----------------------------------------------------------------------------
sgb_attr_sprites:	@after display_sprites: SGB palette of each sprite from the cell under its centre
@----------------------------------------------------------------------------
	ldr r0,=sgb_attr_used
	ldrb r0,[r0]
	ldrb_ r1,sgbmode
	ands r0,r0,r1
	bxeq lr
	.if RESIZABLE
	ldr_ r12,sgb_attributes
	.else
	ldr r12,=SGB_ATTRIBUTES
	.endif
	mov r1,#AGB_OAM
	mov r2,#40
0:	ldrh r3,[r1]			@attribute 0
	tst r3,#0x200			@hidden (display_sprites: double size without rotation)
	bne 1f
	and r0,r3,#0xFF			@Y
	tst r3,#0x8000			@8x16: centre 8 lines down, else 4
	add r0,r0,#4
	addne r0,r0,#4
	subs r0,r0,#SCREEN_Y_START
	movmi r0,#0
	cmp r0,#143
	movgt r0,#143
	mov r0,r0,lsr#3			@cell row
	ldrh r3,[r1,#2]			@attribute 1: X
	mov r3,r3,lsl#23
	mov r3,r3,lsr#23
	subs r3,r3,#SCREEN_X_START-4
	movmi r3,#0
	cmp r3,#159
	movgt r3,#159
	add r0,r0,r0,lsl#2		@row*5
	add r0,r12,r0,lsl#2		@row*20
	ldrb r0,[r0,r3,lsr#3]		@the cell's palette
	ldrh r3,[r1,#4]			@attribute 2: palette 0/1 (OBP0/OBP1) -> 2n/2n+1
	add r3,r3,r0,lsl#13
	strh r3,[r1,#4]
1:	add r1,r1,#8
	subs r2,r2,#1
	bne 0b
	bx lr
	.ltorg

	.global sgb_put_cells
	.thumb_func
sgb_put_cells:	@Thumb, for sgbattr.c: u32 sgb_put_cells(u8 *a, const u8 *attr, int n), n > 0:
	@a[i] = (a[i] & ~7) | attr[i]; returns nonzero if an entry changed
	push {r4-r6}
	mov r3,#0
	add r2,r0,r2			@end
0:	ldrb r4,[r0]
	ldrb r5,[r1]
	add r1,#1
	lsr r6,r4,#3
	lsl r6,r6,#3
	orr r5,r6
	strb r5,[r0]
	eor r4,r5
	orr r3,r4
	add r0,#1
	cmp r0,r2
	bne 0b
	mov r0,r3
	pop {r4-r6}
	bx lr
	.align 2
	.arm
	.popsection

newframe_vblank:	@called at line 144	(??? safe to use)
@----------------------------------------------------------------------------
	stmfd sp!,{r0-r12,lr}

@	ldrb r0,windowY
@	strb r0,frame_windowy

	@Finish buffers: Part 1  (remember to do part 2)
	bl_long sgb_attr_bufferfinish

@	;finish dispcontrol buffer
@	ldr addy,lcdcbuff
@	ldrb r1,lcdctrl
@	ldrb r0,lcdctrlline
@	mov r2,#144
@	bl fill_byte_buff
@	
@	;finish yscroll buffer
@	ldr addy,yscrollbuff
@	ldrb r1,scrollY
@	ldrb r0,yscrollline
@	mov r2,#144
@	bl fill_byte_buff
@	
@	;finish xscroll buffer
@	ldr addy,xscrollbuff
@	ldrb r1,scrollX
@	ldrb r0,xscrollline
@	mov r2,#144
@	bl fill_byte_buff
@
@	;finish windowx buffer
@	ldr addy,wxbuff
@	ldrb r1,windowX
@	ldrb r0,wxline
@	mov r2,#144
@	bl fill_byte_buff
@	
@
@	mov r0,#0
@	str r0,lcdctrlline ;also writes yscrollline, xscrollline


	@disable GBA vblank interrupts while swapping buffers
	mov r0,#REG_BASE
	ldrb r1,[r0,#REG_IE]
	bic r1,r1,#1
	strb r1,[r0,#REG_IE]
	
	@reset the bios's vblank happened flag
	ldrb r1,[r0,#-8]
	bic r1,r1,#1
	strb r1,[r0,#-8]
	
	@---
	@check for SGB MASKING
	@---
	ldrb_ r0,sgb_mask
	movs r0,r0
	bne no_swap

	@rotate out ui_border visibility flags
	ldr_ r0,_ui_border_buffer
	str_ r0,_ui_border_screen
	bl_long dirty_map_latch		@(and update_ui_border_masks)

	@copy lcdctrl0's mid-frame status
	ldrb_ r0,lcdctrl
	@screen on?
	tst r0,#0x80
	streqb_ r0,lcdctrl0midframe
	ldrneb_ r0,lcdctrl0midframe	
	ldr_ r1,lcd_fresh		@(the frame the LCD was turned on in: as off)
	bic r0,r0,r1
	strb_ r0,lcdctrl0frame
	mov r1,#0
	str_ r1,lcd_fresh
	
	@swap "big" buffer
	ldr_ r0,bigbufferbase
	ldr_ r1,bigbufferbase2
	str_ r1,bigbufferbase
	str_ r0,bigbufferbase2

	@swap dispcnt+window buffer
	ldr_ r0,dispcntbase
	ldr_ r1,dispcntbase2
	str_ r1,dispcntbase
	str_ r0,dispcntbase2

	@per-line BG palettes for the frame just finished; most frames have nothing to do
	ldr r12,=bgp_state
	ldrb_ r0,bgpalette
	strb r0,[r12,#BGP_CUR]
	ldrb r0,[r12,#BGP_MID]
	ldr r1,[r12,#BGP_DISPLAY]
	orrs r0,r0,r1
	blne_long bgp_frame_end
	ldr r12,=cgbp_state
	ldrb r0,[r12,#CP_MID]
	ldrb r1,[r12,#CP_SKIP]
	orr r0,r0,r1
	ldr r1,[r12,#CP_DISPLAY]
	orrs r0,r0,r1
	ldreq r1,=cgbp_scan
	moveq r0,#0xFF
	streqb r0,[r1]			@the next FF69 write starts a new line
	blne_long cgbp_frame_end

	@@advance 
	@ldr_ r0,bg_cache_cursor
	@str_ r0,bg_cache_base
	mov r0,#1
	strb_ r0,bg_cache_updateok
	
	

@	;swap xscroll buffer
@	ldr r0,xscrollbuff
@	ldr r1,active_xscrollbuff
@	str r1,xscrollbuff
@	str r0,active_xscrollbuff
@
@	;swap yscroll buffer
@	ldr r0,yscrollbuff
@	ldr r1,active_yscrollbuff
@	str r1,yscrollbuff
@	str r0,active_yscrollbuff
@
@	;swap control buffer
@	ldr r0,lcdcbuff
@	ldr r1,active_lcdcbuff
@	str r1,lcdcbuff
@	str r0,active_lcdcbuff
@	
@	;swap windowx buffer
@	ldr r0,wxbuff
@	ldr r1,active_wxbuff
@	str r1,wxbuff
@	str r0,active_wxbuff

@	;copy window coordinates
@	ldrb r0,frame_windowy
@	strb r0,active_windowy

	@swap gb oam buffer if not dirty
	ldrb_ r0,gboamdirty
	movs r0,r0,lsl#25 @ignore bit 7 (writing buffer is stale)
	beq gb_oam_is_clean
	cmp r0,#2<<25 @use copy instead of buffer swap?
	beq 0f
	cmp r0,#3<<25 @Late sprite DMA, want to make put the ALT buffer on the screen
	beq 1f


	ldr_ r0,gb_oam_buffer_writing
	ldr_ r1,gb_oam_buffer_screen
	str_ r1,gb_oam_buffer_writing
	str_ r0,gb_oam_buffer_screen
	@writing now holds the previous frame's OAM: OAM_R reads the screen buffer
	@and OAM_W refreshes writing first, until the next DMA
	mov r0,#0x80
	b 3f
1:
	ldr_ r0,gb_oam_buffer_alt
	ldr_ r1,gb_oam_buffer_screen
	str_ r1,gb_oam_buffer_alt
	str_ r0,gb_oam_buffer_screen
	b 2f
0:
	bl_long copyoam
2:

	mov r0,#0
3:
	strb_ r0,gboamdirty
gb_oam_is_clean:
@	bl_long copy_gbc_palette
	
	@new code
@	if v=1 then
@		add tiles to buffer
@		B=1
@		if buffer becomes full, D=1
@		do not wait for vblank
@	else
@		D=1
@		wait for vblank
@	v=0
	
	ldrb_ r0,novblankwait_
	cmp r0,#1
	@fast mode overrides vblank system
	ldrneb_ r0,vblank_happened
	ldr_ r1,scanlinehook		@full screen (fullscreen.s) reads the tiles' dirty bits itself
	ldr r2,=full_line_hook		@(fs_vramcheck): nothing here takes them, only the wait
	cmp r1,r2
	ldrne r2,=fs_idle_hook
	cmpne r1,r2
	bne 0f
	cmp r0,#0
	beq reenable_vblank
	sub r0,r0,#1			@(one of the vblanks this frame and the ones before took)
	strb_ r0,vblank_happened
	b after_wait
0:	bl_long oaml0_hold		@r0 = 0: on at dirty_ok_and_wait, else back here (Lucky Luke's
					@tiles held: on at after_wait or reenable_vblank)
	
	@dma mode 2 (SHANTAE): store dma tiles as recent tiles
	ldrb_ r0,dmamode
	cmp r0,#2
	bne 0f
	
	bl_long store_dirty_packets
	b 1f
0:
	@don't use recent tiles if screen is off
	@ldrb_ r0,lcdctrl
	@tst r0,#0x80
	tst cycles,#CYC_LCD_ENABLED
	moveq r0,#1
	streqb_ r0,consume_dirty
	beq after_wait
	
	ldrb_ r0,consume_buffer
	cmp r0,#2
	@2: stored earlier in frame, allow it to be consumed now
	@1: something remaining in the buffer
	beq 2f
	movs r0,r0
	blne_long flush_recent_tiles
	
	bl_long store_recent_tiles
2:
	mov r0,#1
	strb_ r0,consume_buffer
1:
	mov r0,#0
	strb_ r0,vblank_happened
	
@reenable_vblank:
@	adr lr,after_wait
@	b_long reenable_gba_vblank
	b after_wait
dirty_ok_and_wait:
	@if buffer contains earlier tiles, allow them to be consumed
	ldrb_ r0,consume_buffer
	cmp r0,#2
	mov r0,#1
	streqb_ r0,consume_buffer
	@do not allow consuming dirty tiles in that case
	
	strneb_ r0,consume_dirty
	@dma mode 2 (SHANTAE): store dma tiles as recent tiles
	ldrb_ r0,dmamode
	cmp r0,#2
	bleq_long store_dirty_packets

reenable_vblank:
no_swap:
	bl_long waitframe2

	mov r0,#0
	strb_ r0,vblank_happened
	
after_wait:

	@Finish buffers: Part 2  (after doing part 1)
	bl_long newframeinit

	@slow motion? Vsync again...
	ldrb_ r0,novblankwait_
	cmp r0,#2
	bne 1f
	bl_long waitframe2
	mov r0,#0
	strb_ r0,vblank_happened
1:
	@ensure that GBA vblank is enabled when this function exits (bl_long: a bl from .vram1 reaches
	@only 32 MB, to 0x0800F900 from here; the ROM code in front of all.o grows past that)
	bl_long reenable_gba_vblank
	ldmfd sp!,{r0-r12,pc}

@no_swap:
@	b reenable_vblank

@	
@	;sgb display is masked off...
@	ldrb r0,novblankwait_
@	cmp r0,#1
	.popsection

	.pushsection .text
reenable_gba_vblank:
	@reenable GBA vblank interrupt
	mov r0,#REG_BASE
	ldrb r1,[r0,#REG_IE]
	orr r1,r1,#1
	strb r1,[r0,#REG_IE]
	@reenable GBA interrupt master enable, and ARM interrupt enable flag
	strb r1,[r0,#REG_IME]
	@clear ARM interrupt disable flag
	mrs r0,cpsr
	bic r0,r0,#0x80
	msr cpsr,r0
	bx lr

waitframe2:
	mov r12,lr
	mov r0,#0			@the GBA's VBlank at this wait: display_bg takes the map rows in
	strb_ r0,map_off		@dirty_map_words, all of a finished frame (dirty_map_latch)
	bl reenable_gba_vblank
	mov lr,r12

	@VSYNC!
	mov r0,#0				@wait if needed
	mov r1,#1				@VBL wait
	swi 0x040000			@Turn off CPU until IRQ
	
	@clear the BIOS's vblank happened flag
	mov r1,#REG_BASE
	ldrb r0,[r1,#-8]
	bic r0,r0,#1
	strb r0,[r1,#-8]
	mov r0,#dirty_map_words-dirty_map_pending
	strb_ r0,map_off
	
	bx lr
	
	
	.popsection
	
	
@@----------------------------------------------------------------------------
@newframe:	@called at line 0	(r0-r9 safe to use)
@@----------------------------------------------------------------------------
@	str lr,[sp,#-4]!
	
@	bl OAMfinish
@-----------------------
@	ldr r0,ctrl1old
@	ldr r1,ctrl1line
@	mov addy,#159
@	ldr r3,chrold
@	ldr r5,chrold2
@	bl ctrl1finish
@------------------------
@	ldr r0,scrollXold
@	ldr r1,scrollXline
@	mov addy,#159
@	bl scrollXfinish
@--------------------------
@	ldr r0,scrollYold
@	ldr r1,scrollYline
@	mov addy,#159
@	bl scrollYfinish
@--------------------------
@	ldr r0,windowXold
@	ldr r1,windowXline
@	mov addy,#159
@	bl windowXfinish
@--------------------------
@	ldr r0,windowYold
@	ldr r1,windowYline
@	mov addy,#159
@	bl windowYfinish
@--------------------------
@	mov r0,#0
@	str r0,ctrl1line
@	str r0,scrollXline
@	str r0,scrollYline
@	str r0,windowXline
@	str r0,windowYline
@--------------------------

@	ldrb r2,windowX
@	strb r2,windowXbuf
@
@	ldr r0,scrollbuff
@	ldr r1,dmascrollbuff
@	str r1,scrollbuff
@	str r0,dmascrollbuff
@
@	ldr r0,oambuffer
@	str r0,dmaoambuffer
@
@	ldr pc,[sp],#4

@----------------------------------------------------------------------------
FF40_R:@		LCD Control
@----------------------------------------------------------------------------
	ldrb_ r0,lcdctrl
	mov pc,lr
@----------------------------------------------------------------------------
.pushsection .text
FF40_W_onoff:	@from FF40_W: LCDC bit 7 changed. r0 = new LCDC, r1 = old; r2 free
	tst r0,#0x80
	beq 1f
#if EARLY_LINE_0
	ldr r2,=toLineZero
	str_ r2,nexttimeout
	mov r2,#0
	strb_ r2,scanline
	ldrb_ r2,lcdctrl0frame		@the screen is white, the LCD having been off: it stays so for
	mvn r2,r2			@the frame that starts here, as on hardware (blank for the
	and r2,r2,#0x80			@first frame after LCD on). Games do not set that frame up
	str_ r2,lcd_fresh		@(Bionic Commando: half-loaded tiles), and a hi-colour picture
					@has no palettes for its first lines yet (Army Men). A picture
					@still on screen (off and on within a frame) goes on as before
#else
	ldr r2,=line145_to_end
	str_ r2,nexttimeout
	mov r2,#152
	strb_ r2,scanline
#endif
	and cycles,cycles,#CYC_MASK
	ldrb_ r2,lcdhack		@STAT reads as the line handlers set them up again
	cmp r2,#0
	ldreq r2,=FF41_R
	ldrne r2,=FF41_R_hack
	b 2f
1:	ldr r2,=cgbp_state		@off with a table of line palettes on screen: white with the
	ldr r2,[r2,#CP_DISPLAY]		@next GBA frame, not a frame later. The game replaces the tiles
	cmp r2,#0			@at once, and they showed with the old picture's lines
	strneb_ r0,lcdctrl0frame
	ldr r2,=FF41_R_lcdoff		@STAT reads mode 0 (as on hardware) until it is turned on.
2:	str_ r2,FF41_R_function		@Looney Tunes Racing waits with HALT, the LCD off, for STAT to leave
	stmfd sp!,{r1}			@modes 2 and 3: they never did, nothing woke it (white screen)
	ldr r1,=FF41_R_ptr
	str r2,[r1]
	ldmfd sp!,{r1}
	ldr pc,=FF40_W_onoff_done
FF40_W_rare:	@from FF40_W: r0 = new LCDC, r1 = old, r2 = changed bits (free)
	tst r2,#0x02		@sprites switched: mode 3 gets shorter or longer (mode3_obj)
	beq 4f
	stmfd sp!,{r0-r3,r12,lr}
	ldr r3,=mode3_band_on	@(not with the bands of Pocket Love 2, which set the word)
	ldrb r3,[r3]
	cmp r3,#0
	moveq r1,r0
	bleq mode3_obj
	ldr r0,[sp]
	tst r0,#0x02		@switched off during the lines, objoff_snap on (The Smurfs 2): the game hides
	bne 5f			@the sprites at line 128 and writes the hero's tiles from there to line 144,
				@every 8th frame on to line 150, after the vblank that takes the dirty tiles:
				@the hero had half his new tiles for a frame. The tiles as they are at the
				@switch (the batch before, complete) go to the recent tiles and to the screen
				@at the vblank (consume_buffer 2, as upload_sprites_early); what is written
	ldr r3,=oaml0_on	@from here on waits for the next switch
	ldrb r3,[r3]
	tst r3,#2
	beq 5f
	tst r0,#0x80
	beq 5f
	ldrb_ r3,scanline
	sub r3,r3,#1
	cmp r3,#143
	bhs 5f
	ldrb_ r3,consume_buffer
	cmp r3,#0
	bne 5f
	ldrb_ r3,dmamode
	cmp r3,#2
	beq 5f
	ldr_ r3,scanlinehook		@(not in full screen, which reads the tiles' dirty bits itself)
	ldr r12,=full_line_hook
	cmp r3,r12
	ldrne r12,=fs_idle_hook
	cmpne r3,r12
	beq 5f
	bl_long store_recent_tiles
	mov r0,#2
	strb_ r0,consume_buffer
5:	ldmfd sp!,{r0-r3,r12,lr}
4:
	tst r2,#0x04		@sprite size switched while lines are drawn: Donkey Kong 2001's map has 8x8
	beq 3f			@sprites down to line 20 (the place's name) and 8x16 below. The GBA's
	tst r2,#0x80		@sprites get their size once a frame, from the LCDC of the frame's end:
	bne 3f			@the name was 16 lines high, each letter with the next tile under it.
	tst r0,#0x80		@OL_SPLIT = the first line with the new size; ob_show gives the sprites
	beq 3f			@of a sprite DMA's band that start above it the other size (ob_split_conv)
	stmfd sp!,{r0-r3}
	ldrb_ r1,scanline
	cmp r1,#143
	bhs 6f
	ldr_ r2,scanline_oam_position	@in the line's HBlank (or its interrupt's part of a split line: 0): from
	cmp r2,#0			@the next line on. Before that this line has the new size too (Rainbow
	beq 8f				@Islands' title: 8x16 at the start of line 58, where two sprites begin)
	cmp cycles,r2
	bpl 9f
8:	add r1,r1,#1
9:	ldr r2,=objl_state
	ldrb r3,[r2,#OL_SPLIT]
	strb r1,[r2,#OL_SPLIT]
	ldr r2,=opl_state		@OPL_SZ1 for display_sprites: the first line after the frame's first
	ldr r0,[r2,#-4]			@switch; $FF when it was switched more than twice, or twice in a line
	ldr r2,=OPL_MAGIC		@(not while save code has its data in the state)
	cmp r0,r2
	bne 6f
	ldr r2,=opl_state
	ldrb r0,[r2,#OPL_SZ1]
	cmp r3,#0
	moveq r0,r1			@the frame's first
	beq 7f
	cmp r0,#0xFF
	beq 6f
	cmp r3,r0			@the last one was the first: this is the second
	movne r0,#0xFF
	bne 7f
	cmp r1,r0
	moveq r0,#0xFF
7:	strb r0,[r2,#OPL_SZ1]
6:	ldmfd sp!,{r0-r3}
3:	tst r2,#0xD8
	ldreq pc,=FF40_W_onoff_done
	tst r2,#0x58		@BG/window map or tile data switched in VBlank: a hi-colour game may show
	beq FF40_W_onoff		@its other buffer, with other line palettes (Jungle Book's film flips every
	stmfd sp!,{r0-r2}		@4th frame; it was scrambled for 2 frames). The line palettes reused from
	ldrb_ r1,scanline		@a recorded frame (CP_SKIP) stop if the coming frame starts with other
	cmp r1,#144			@bits than that frame did (CP_L0). Not for a split screen that switches
	blo 1f				@mid-frame and back in VBlank (Thunderbirds' map, every frame)
	ldr r2,=cgbp_state
	and r0,r0,#0x58
	ldrb r1,[r2,#CP_SKIP]
	cmp r1,#0
	beq 0f
	ldrb r1,[r2,#CP_L0]
	cmp r1,r0
	beq 1f
	mov r1,#0
	strb r1,[r2,#CP_SKIP]
	ldr r1,=io_write_tbl
	stmfd sp!,{r0}
	ldr r0,=FF69_W
	str r0,[r1,#0x69*4]
	ldmfd sp!,{r0}
0:	strb r0,[r2,#CP_L0]		@a frame that records: its bits
1:	ldmfd sp!,{r0-r2}
	tst r2,#0x80
	bne FF40_W_onoff
	ldr pc,=FF40_W_onoff_done
FF41_R_lcdoff:
	ldr r1,=lcdstat			@the flags as kept, mode 0
	ldrb r0,[r1]
	bic r0,r0,#0x03
	orr r0,r0,#0x80
	bx lr
	.ltorg
.popsection
FF40_W:@		LCD Control
@----------------------------------------------------------------------------
	ldrb_ r1,lcdctrl
	cmp r0,r1
	bxeq lr
FF40W_entry:
	tst r0,#0x80
	orrne cycles,#CYC_LCD_ENABLED
	biceq cycles,#CYC_LCD_ENABLED
	eor r2,r1,r0
	tst r2,#0xDE		@LCD turned on or off, BG/window map, tile data, sprites or their size switched? (ROM)
	ldrne pc,=FF40_W_rare
FF40_W_onoff_done:
	stmfd sp!,{r0,lr}
	bl tobuffer
	ldr r0,[sp]
	strb_ r0,lcdctrl
	bl newmode
@	mov r2,r1,lsr#16
@	cmp r2,#0x0300
@	bxeq r1
	ldmfd sp!,{r0,pc}


 .pushsection .iwram.3
@----------------------------------------------------------------------------
FF41_W:@		LCD Status
@----------------------------------------------------------------------------
	ldr pc,=FF41_W_		@STAT writes are rare: in ROM
	.ltorg
	.pushsection .text
FF41_W_:
	@On DMG/SGB a STAT write acts for a moment as if every source were enabled (as in mGBA):
	@it raises the STAT interrupt in HBlank, VBlank or on LY=LYC unless the STAT line was up
	@already. Road Rash starts its raster effect chain with it in VBlank. (Mode 2 is left out:
	@its timing is too rough here and test ROMs for it got worse.) CGB: only stored.
	stmfd sp!,{r3,r4,lr}
	ldr r3,=lcdstat
	ldrb r1,[r3]			@old STAT
	and r2,r1,#0x07			@Preserve VBlank bit, mode flags, and LCDYC bit
	and r0,r0,#0x78			@only use new interrupt and LCDYC test flags
	orr r2,r2,r0
	orr r2,r2,#0x80			@bit 7 unused, reads as 1
	strb r2,[r3]
	ldr r3,=lcdstat2
	strb r2,[r3]
	bic r0,r2,r1			@HBlank interrupt turned on in a visible line before its
	and r0,r0,#0x08			@HBlank (Rayman 2's LY=LYC handler at line 143): split the
	tst r1,#0x01			@line so it still comes at this line's HBlank (stat_line_irq)
	movne r0,#0
	tst cycles,#CYC_LCD_ENABLED
	moveq r0,#0
	cmp r0,#0
	blne_long hblank_split_now
	mov r0,#0			@sources active now, as their STAT enable bits
	ldrb_ r3,gbcmode
	cmp r3,#0
	bne 9f
	tst cycles,#CYC_LCD_ENABLED
	beq 9f
	tst r1,#0x04
	orrne r0,r0,#0x40		@LY=LYC
	tst r1,#0x01
	orrne r0,r0,#0x10		@VBlank
	bne 1f
	ldr_ r3,scanline_oam_position
	cmp cycles,r3
	orrlt r0,r0,#0x08		@HBlank
	blt 1f
1:	tst r0,r1			@STAT line already up: no new interrupt
	bne 9f
	cmp r0,#0
	beq 9f
	ldrb_ r0,gb_if
	orr r0,r0,#0x02			@2=LCD STAT
	strb_ r0,gb_if
	ldmfd sp!,{r3,r4,lr}
	b_long immediate_check_irq
9:	ldmfd sp!,{r3,r4,pc}
	.ltorg
	.popsection

#if 0	
	ands r1,r2,r0       @which bits have changed from 0 to 1?
	ldrb_ r0,lcdyc
	tst r1,#0x28		@turned on HBLANK or MODE 2 interrupt?
	beq lcdyc_check
0:	
	@TODO: real hblank interrupts
	@in hblank time?  No HBLANK or MODE 2 interrupt now.
	and r1,r2,#3
	cmp r1,#0x01
	beq lcdyc_check
	
	ldrb_ r1,gb_if
	orr r1,r1,#0x02
	strb_ r1,gb_if
	
	stmfd sp!,{lr}
	bl lcdyc_check
	bl immediate_check_irq
	ldmfd sp!,{pc}
	
@	mov pc,lr
#endif

FF41_R_vblank_hack:
	sub cycles,cycles,#21*CYCLE
FF41_R_vblank:
lcdstat2:
	mov r0,#1
#if LCD_HACKS
	b FF41_R_look_at_top_3
#else
	bx lr
#endif
FF41_R_hack:
	sub cycles,cycles,#21*CYCLE
@@----------------------------------------------------------------------------
@FF41_R:@		LCD Status
@@----------------------------------------------------------------------------
@lcdstat:
@	mov r0,#1
@FF41_modify1:	cmp cycles,#204*CYCLE
@	bxlt lr				@return if after VRAM access
@	orr r0,r0,#2
@FF41_modify2:	cmp cycles,#376*CYCLE
@@	bxlt lr				;return if after OAM access
@@	orr r0,r0,#3
@	orrge r0,r0,#3
@	bx lr
	
@----------------------------------------------------------------------------
FF41_R:@		LCD Status
@----------------------------------------------------------------------------
lcdstat:
	mov r0,#0x81		@bit 7 unused, reads as 1
FF41_modify1:
	cmp cycles,#204*CYCLE	@mode 0 HBLANK if 0-203
#if LCD_HACKS
	blt 0f
#else
	bxlt lr
#endif
	orr r0,r0,#3
FF41_modify2:
	cmp cycles,#376*CYCLE	@mode 3 OAM + VRAM if 204-375, otherwise mode 2 OAM if 375-455
	bicge r0,r0,#1
#if !LCD_HACKS
	bx lr
 .popsection
#else  //LCD_HACKS
0:
FF41_R_look_at_top_3:
	@the handler of the polling loop this read is in: the last one used or the one last added
	@before it, else from FF41_CACHE
	@(256 x 2 loops by PC), else FF41_more (ROM) looks at the code and adds one. in: r0 = STAT.
	@Was a list of 6: Road Rash's road has two loops for each of its 48 strips and 30 more
	@for its palettes, and each one was looked at again every frame (14% of its time). r1,r2 = ?
	ldr_ r1,FF41_PC
	cmp gb_pc,r1
	ldreq_ pc,FF41_handler
	ldr_ r1,FF41_PC_2		@(most games poll from one or two places)
	cmp gb_pc,r1
	ldreq_ pc,FF41_handler_2
	ldr r1,=FF41_CACHE
	add r2,gb_pc,gb_pc,lsr#8	@(V-Rally's 160 loops are in blocks $100 apart)
	and r2,r2,#255
	add r1,r1,r2,lsl#4
	ldr r2,[r1]
	cmp r2,gb_pc
	ldrne r2,[r1,#8]!		@the second of the two with these PC bits
	cmpne r2,gb_pc
	ldreq r2,[r1,#4]
	streq_ gb_pc,FF41_PC
	streq_ r2,FF41_handler
	bxeq r2
	b_long FF41_more
@	b_long FF41_lookup_last_5
 .popsection
	.pushsection .text
FF41_more:
@	@look at remaining 5 handlers
@	ldr r1,=_FF41_PC_4
	stmfd sp!,{r0,r12}
@	mov r12,#21  @24 handlers total besides top 3
@0:
@	ldr r2,[r1],#8
@	cmp gb_pc,r1
@	beq found_ff41_handler
@	subs r12,r12,#1
@	bne 0b
@	@not found: analyze the code and store a handler

	@are we 'ld a,(FF00 + 41)' F0 41?
	ldrb r0,[gb_pc,#-2]
	ldrb r1,[gb_pc,#-1]
	cmp r0,#0xF0
	cmpeq r1,#0x41
	beq .L_we_are_ld_a
	@are we 'bit 1,(hl)' CB 4E?  
	cmp r0,#0xCB
	cmpeq r1,#0x4E
	beq .L_we_are_bit_1_hl
	
	@are we A6 'and (hl)'
	cmp r1,#0xA6
	beq .L_we_are_and_hl
	
	@are we F2 'ld a,(FF00+c)' with c=$41?
	cmp r1,#0xF2
	beq .L_we_are_ld_a_c
	
	b ff41_notsupported

.L_we_are_ld_a_c:
	@ld a,(ff00+c) \ and 3 \ dec a \ jr nz/z, back (c=$41; Mickey's Racing Adventure waits
	@for VBlank so): 8 * 4 cycles per repetition
	and r0,gb_bc,#0x00FF0000
	cmp r0,#0x00410000
	bne ff41_notsupported
	ldrb r0,[gb_pc]
	ldrb r1,[gb_pc,#1]
	ldrb r2,[gb_pc,#2]
	cmp r0,#0xE6			@and 3 \ jr z|nz,-5: while mode 0, until mode 0 (Road Rash waits
	cmpeq r1,#0x03			@so for the HBlank of every line of its road, one pair of loops
	bne 3f				@for each strip: a third of its time went into these passes)
	ldrb r12,[gb_pc,#3]
	cmp r12,#0xFB
	bne 3f
	cmp r2,#0x20
	ldreq r12,=FF41_want_mode0_7
	beq add_handler
	cmp r2,#0x28
	ldreq r12,=FF41_want_mode123_7
	beq add_handler
3:
	cmp r0,#0xCB			@bit 0,a \ jr z|nz,-5 (Barbie Pet Rescue: mode 3, then HBlank)
	cmpeq r1,#0x47
	beq .L_ld_a_c_bit0
	cmp r0,#0xA0			@and b \ jr z|nz,-4 (Hugo 2 1/2: B = 3, around each byte to VRAM)
	cmpeq r2,#0xFC
	bne 44f
	cmp r1,#0x20
	ldreq r12,=FF41_want_modeBc_nz
	beq add_handler
	cmp r1,#0x28
	ldreq r12,=FF41_want_modeBc_z
	beq add_handler
44:
	cmp r0,#0xE6			@and 2 \ jr nz,-5: until mode 0 or 1 (Goraku Ou Tango!: before each
	cmpeq r1,#0x02			@byte it writes to VRAM)
	cmpeq r2,#0x20
	ldreqb r12,[gb_pc,#3]
	cmpeq r12,#0xFB
	ldreq r12,=FF41_want_mode01_7
	beq add_handler
	cmp r0,#0xCB			@bit 1,a \ jr nz,-5: the same
	cmpeq r1,#0x4F
	cmpeq r2,#0x20
	ldreqb r12,[gb_pc,#3]
	cmpeq r12,#0xFB
	ldreq r12,=FF41_want_mode01_7
	beq add_handler
	cmp r0,#0xE6
	cmpeq r1,#0x02
	cmpeq r2,#0x28
	beq .L_ld_a_c_and2
	cmp r0,#0xE6
	cmpeq r1,#0x03
	cmpeq r2,#0x3D
	bne ff41_notsupported
	ldrb r0,[gb_pc,#3]
	ldrb r1,[gb_pc,#4]
	cmp r1,#0xFA
	bne ff41_notsupported
	cmp r0,#0x20			@jr nz: until mode 1
	ldreq r12,=FF41_want_mode1_line
	beq add_handler
	cmp r0,#0x28			@jr z: while mode 1
	ldreq r12,=FF41_want_not_mode1_8
	beq add_handler
	b ff41_notsupported

.L_ld_a_c_bit0:
	ldrb r0,[gb_pc,#3]
	cmp r0,#0xFB
	bne ff41_notsupported
	cmp r2,#0x28			@jr z: until bit 0 (mode 3 or 1)
	ldreq r12,=FF41_want_bit0_7
	beq add_handler
	cmp r2,#0x20			@jr nz: while bit 0 (until mode 0 or 2)
	ldreq r12,=FF41_want_nobit0_7
	beq add_handler
	b ff41_notsupported
FF41_want_modeBc_nz:	@ROM: ld a,(c) \ and b \ jr nz,-4 (6 M-cycles a pass): until the bits of B are clear
	ldr r1,=0x00062AAB
	and r2,gb_bc,#0xFF000000
	cmp r2,#0x03000000
	ldreq pc,=FF41_want_mode0
	cmp r2,#0x02000000
	ldreq pc,=FF41_want_mode01
	bx lr
FF41_want_modeBc_z:	@ROM: ld a,(c) \ and b \ jr z,-4: while they are clear
	ldr r1,=0x00062AAB
	and r2,gb_bc,#0xFF000000
	cmp r2,#0x03000000
	ldreq pc,=FF41_want_mode123
	cmp r2,#0x02000000
	ldreq pc,=FF41_want_mode23
	bx lr
.L_and2_jr_nz_12:
	adr r2,.L_and2_jr_z_6
	mov r1,#0
0:	sub r0,gb_pc,#8
	ldrb r0,[r0,r1]
	ldrb r12,[r2,r1]
	cmp r0,r12
	bne ff41_notsupported
	add r1,r1,#1
	cmp r1,#6
	blo 0b
	ldr r12,=FF41_want_mode01_15
	b add_handler
.L_and2_jr_z_6:
	.byte 0xF0,0x41,0xE6,0x02,0x28,0xFA
	.align 2
FF41_want_mode01_15:	@ROM: ld a,(ff00+41) \ and 2 \ jr nz,-12 to ld a,(ff00+41) \ and 2 \ jr z,-6: a pass
	@through both while in mode 2 or 3 is 15 M-cycles
	ldr r1,=0x000F1112
	ldr pc,=FF41_want_mode01
FF41_want_mode01_7:	@ROM: ld a,(c) \ and 2 \ jr nz,-5 (7 M-cycles a pass) waits for mode 0 or 1
	ldr r1,=0x00072493
	ldr pc,=FF41_want_mode01
FF41_want_mode0_7:	@ROM: ld a,(c) \ and 3 \ jr nz,-5 (7 M-cycles a pass) waits for mode 0
	ldr r1,=0x00072493
	ldr pc,=FF41_want_mode0
FF41_want_mode123_7:	@ROM: ld a,(c) \ and 3 \ jr z,-5 waits while mode 0
	ldr r1,=0x00072493
	ldr pc,=FF41_want_mode123
FF41_want_bit0_7:	@ROM: ld a,(c) \ bit 0,a \ jr z,-5 (7 M-cycles a pass) waits for mode 3 (or 1):
	@mode 2 skips whole passes to mode 3, mode 0 to the end of the line
	ldr r1,=0x00072493
	and r2,r0,#3
	tst r2,#1
	bxne lr
	cmp r2,#2
	ldrne pc,=stealcycles
	ldr r2,=FF41_modify2
	ldr r2,[r2]			@cmp cycles,#(start of mode 2), as FF41_want_mode3_11
	stmfd sp!,{r3}
	and r3,r2,#0xF00
	and r2,r2,#0xFF
	mov r3,r3,lsr#7
	mov r2,r2,ror r3
	ldmfd sp!,{r3}
	subs r2,cycles,r2
	bxlt lr
	ldr pc,=FF41_steal_r2
FF41_want_mode23_8:	@ROM: ld a,(ff00+41) \ and 2 \ jr z,-6 waits for mode 2 or 3: mode 0 and 1
	@skip to the end of the line (the next line starts in mode 2, VBlank lines go by)
	ldr r1,=0x00082000
FF41_want_mode23:
	tst r0,#2
	bxne lr
	ldr pc,=stealcycles
FF41_want_nobit0_7:	@ROM: ld a,(c) \ bit 0,a \ jr nz,-5 waits while mode 3 (or 1): mode 3 skips
	@whole passes to mode 0, mode 1 to the end of the line
	ldr r1,=0x00072493
	and r2,r0,#3
	cmp r2,#3
	ldreq pc,=FF41_hack_setmode0
	cmp r2,#1
	ldreq pc,=stealcycles
	bx lr
	.ltorg

.L_ld_a_c_and2:
	@ld a,(ff00+c) \ and 2 \ jr z,-5 \ ld a,(ff00+c) \ and 2 \ jr nz: waits for the end of
	@mode 3 (Rugrats: one byte to VRAM a line, at the start of HBlank)
	ldrb r0,[gb_pc,#3]
	ldrb r1,[gb_pc,#4]
	ldrb r2,[gb_pc,#5]
	cmp r0,#0xFB
	cmpeq r1,#0xF2
	cmpeq r2,#0xE6
	ldrb r0,[gb_pc,#6]
	ldrb r1,[gb_pc,#7]
	cmpeq r0,#0x02
	cmpeq r1,#0x20
	ldreq r12,=FF41_end_of_mode3
	beq add_handler
	b ff41_notsupported

FF41_end_of_mode3:	@ROM: the first read of that loop. The loop catches the change to mode 0
	@between its two reads; Satoru's LY hack starts it at the same point of every line, so
	@with mode 3 longer (mode3_sprites) it could miss the change on every line and copy a
	@byte only now and then (Rugrats stayed black for minutes). A read in the first pass
	@of mode 0 still sees mode 3, as the read before the change would have.
	@in: r0 = STAT (mode 0). r1,r2 free
	ldr r1,=FF41_modify1
	ldr r1,[r1]			@cmp cycles,#(start of mode 0)
	and r2,r1,#0xFF
	and r1,r1,#0xF00
	mov r1,r1,lsr#7
	mov r2,r2,ror r1
	sub r2,r2,#64*CYCLE		@one pass of the loop: 56 dots
	cmp cycles,r2
	orrge r0,r0,#3
	bx lr

FF41_want_mode1_line:	@ROM: a loop waiting for STAT mode 1 (VBlank) ends this line, except
	@line 143: skipping that left the loop's last instructions for line 144, where the
	@VBlank interrupt then came before the loop saw mode 1 (as in ff44_want_ge)
	and r2,r0,#3
	cmp r2,#1
	bxeq lr
	ldrb_ r2,scanline
	cmp r2,#143
	andne cycles,cycles,#CYC_MASK
	bx lr

FF41_want_not_mode1_8:	@ROM: a loop waiting while STAT is mode 1 (VBlank) skips 8 M-cycles per pass
	ldr r1,=0x00082000
FF41_want_not_mode1:
	and r2,r0,#3
	cmp r2,#1
	ldreq pc,=stealcycles
	bx lr
	
.L_we_are_ld_a:
	@we are ld a,(FF00+41) ...
	@read first 4 bytes at PC
	ldrb r0,[gb_pc]
	ldrb r1,[gb_pc,#1]
	ldrb r2,[gb_pc,#2]
	ldrb r12,[gb_pc,#3]
	
	@'and 2', 'and 3', etc...
	cmp r0,#0xE6
	beq .L_ld_a_and_x

	@'bit 1,a'
	cmp r0,#0xCB
	cmpeq r1,#0x4F
	beq .L_bit_1_a
	
	@'and c'
	cmp r0,#0xA1
	beq .L_and_c

	@'and b' \ jr nz,-5: as 'and c', the mask in B (Radikal Bikers waits so with B = 2
	@before each block it sends by GDMA)
	cmp r0,#0xA0
	cmpeq r1,#0x20
	cmpeq r2,#0xFB
	ldreq r12,=FF41_want_modeB_7
	beq add_handler

	@'ld e,a' \ ld a,n \ and e: compiled C
	cmp r0,#0x5F
	cmpeq r1,#0x3E
	cmpeq r12,#0xA3
	beq .L_c_stat

	@'rra' \ jr c|nc,-5: STAT bit 0 (Austin Powers: jr c, while mode 3 or 1)
	cmp r0,#0x1F
	cmpeq r2,#0xFB
	bne ff41_notsupported
	cmp r1,#0x38
	ldreq r12,=FF41_want_nobit0_7	@(ldh + rra + jr: 7 M-cycles, as ld a,(c) / bit 0,a / jr)
	beq add_handler
	cmp r1,#0x30
	ldreq r12,=FF41_want_bit0_7
	beq add_handler
	b ff41_notsupported

.L_c_stat:
	@ld a,(ff00+41) \ ld e,a \ ld a,n \ and e \ ld e,a \ cp v \ jp z|nz,back: what GBDK's
	@compiler makes of "while ((STAT_REG & n) == v);" and of "!= v", 14 M-cycles a pass.
	@Kaept'n Blaubaer waits so for mode 0 on every line of its title, menus and map (37
	@such loops), LEGO Stunt Rally, Suske en Wiske - De Tijdtemmers, Tiny Toon Adventures -
	@Dizzy's Candy Quest and Tiny One for mode 0, HBlank or VBlank. r2 = n
	ldrb r0,[gb_pc,#4]
	ldrb r1,[gb_pc,#5]
	cmp r0,#0x5F
	cmpeq r1,#0xFE
	bne ff41_notsupported
	ldrb r0,[gb_pc,#8]
	ldrb r1,[gb_pc,#9]
	orr r0,r0,r1,lsl#8
	ldr_ r1,lastbank
	sub r1,gb_pc,r1
	sub r1,r1,#2			@GB address of the ld: the jump must go back to it
	cmp r0,r1
	bne ff41_notsupported
	ldrb r0,[gb_pc,#6]		@v
	ldrb r1,[gb_pc,#7]		@jp z (CA): while it is v. jp nz (C2): until it is v
	cmp r0,#4
	cmplo r2,#4
	bhs ff41_notsupported
	orr r0,r0,r2,lsl#4
	cmp r1,#0xC2
	beq 1f
	cmp r1,#0xCA
	bne ff41_notsupported
	cmp r0,#0x30			@while mode 0
	ldreq r12,=FF41_want_mode123_14
	beq add_handler
	cmp r0,#0x33			@while mode 3
	ldreq r12,=FF41_want_not_mode3_14
	beq add_handler
	cmp r0,#0x31			@while mode 1
	ldreq r12,=FF41_want_not_mode1_14
	beq add_handler
	cmp r0,#0x20			@while mode 0 or 1
	ldreq r12,=FF41_want_mode23_14
	beq add_handler
	b ff41_notsupported
1:
	cmp r0,#0x30			@until mode 0
	ldreq r12,=FF41_want_mode0_14
	beq add_handler
	cmp r0,#0x31			@until mode 1
	ldreq r12,=FF41_want_mode1_line
	beq add_handler
	cmp r0,#0x20			@until mode 0 or 1
	ldreq r12,=FF41_want_mode01_14
	beq add_handler
	b ff41_notsupported
FF41_want_modeB_7:	@ROM: ld a,(ff00+41) \ and b \ jr nz,-5 (7 M-cycles a pass): as FF41_want_modeC
	ldr r1,=0x00072493
	and r2,gb_bc,#0xFF000000
	cmp r2,#0x03000000
	ldreq pc,=FF41_want_mode0
	cmp r2,#0x02000000
	ldreq pc,=FF41_want_mode01
	bx lr
FF41_want_mode0_14:	@ROM: the handlers of these loops
	ldr r1,=0x000E124A
	ldr pc,=FF41_want_mode0
FF41_want_mode123_14:
	ldr r1,=0x000E124A
	ldr pc,=FF41_want_mode123
FF41_want_mode01_14:
	ldr r1,=0x000E124A
	ldr pc,=FF41_want_mode01
FF41_want_mode23_14:
	ldr r1,=0x000E124A
	b FF41_want_mode23
FF41_want_not_mode1_14:
	ldr r1,=0x000E124A
	b FF41_want_not_mode1
FF41_want_not_mode3_14:	@mode 3 skips whole passes to mode 0
	ldr r1,=0x000E124A
	and r2,r0,#3
	cmp r2,#3
	ldreq pc,=FF41_hack_setmode0
	bx lr
	.ltorg

.L_ld_a_and_x:	
	@ld a,(ff00+41) \ and x
	
	@'and 2, jr nz,-12' back to an 'ld a,(ff00+41), and 2, jr z,-6' just before: together they
	@wait for the fall of bit 1, the start of HBlank (FIFA 2000 copies 2 bytes to VRAM in each)
	cmp r1,#0x02
	cmpeq r2,#0x20
	cmpeq r12,#0xF4
	beq .L_and2_jr_nz_12
	
	@check for 'jr nz, -5'
	cmp r2,#0x20
	cmpeq r12,#0xFA
	beq .L_andx_jr_nz_neg5
	
	cmp r2,#0x28
	cmpeq r12,#0xFA
	beq .L_andx_jr_z_neg5
	
	@'and 3, cp 01'
	cmp r1,#0x03
	cmpeq r2,#0xFE
	cmpeq r12,#0x01
	beq .L_jr_nz_8
	
	@'and 3, dec a, ret z, jr -8'
	cmp r1,#0x03
	cmpeq r2,#0x3D
	cmpeq r12,#0xC8
	beq .L_dec_a_ret_z_jr_8
	@'and 3, dec a, jr nz,-7': until mode 1 (Penta Dragon)
	cmp r1,#0x03
	cmpeq r2,#0x3D
	cmpeq r12,#0x20
	ldreqb r12,[gb_pc,#4]
	cmpeq r12,#0xF9
	ldreq r12,=FF41_want_mode1_line
	beq add_handler
	ldrb r12,[gb_pc,#3]
.L_andx_jp:
	@ld a,(ff00+41) \ and 2 \ jp nz,back (9 M-cycles a pass) or ld a,(ff00+41) \ and 3 \
	@cp 3 \ jp nz,back (11): Alone in the Dark's hi-colour frames wait for mode 3 on every
	@line, then for HBlank. The jump must go back to the ld
	ldr_ r0,lastbank
	sub r0,gb_pc,r0
	sub r0,r0,#2			@GB address of the ld
	cmp r2,#0xC2
	bne 1f
	ldrb r2,[gb_pc,#4]
	orr r12,r12,r2,lsl#8
	cmp r12,r0
	cmpeq r1,#0x02
	ldreq r12,=FF41_want_mode01_9
	beq add_handler
	b ff41_notsupported
1:
	cmp r1,#0x03
	cmpeq r2,#0xFE
	cmpeq r12,#0x03
	bne ff41_notsupported
	ldrb r2,[gb_pc,#4]
	cmp r2,#0xC2
	bne ff41_notsupported
	ldrb r2,[gb_pc,#5]
	ldrb r12,[gb_pc,#6]
	orr r2,r2,r12,lsl#8
	cmp r2,r0
	ldreq r12,=FF41_want_mode3_11
	beq add_handler
	b ff41_notsupported

FF41_want_mode01_9:	@ROM
	ldr r1,=0x00091C72
	ldr pc,=FF41_want_mode01
FF41_want_mode3_11:	@ROM: a loop waiting for mode 3. Mode 2 skips whole passes to mode 3;
	@mode 0 and 1 skip to the end of the line (the next line's read sees mode 2)
	ldr r1,=0x000B1746
	and r2,r0,#3
	cmp r2,#3
	bxeq lr
	cmp r2,#2
	ldrne pc,=stealcycles
	ldr r2,=FF41_modify2
	ldr r2,[r2]			@cmp cycles,#(start of mode 2): 376 or, in double speed, 752 dots
	stmfd sp!,{r3}
	and r3,r2,#0xF00
	and r2,r2,#0xFF
	mov r3,r3,lsr#7
	mov r2,r2,ror r3
	ldmfd sp!,{r3}
	subs r2,cycles,r2
	bxlt lr
	ldr pc,=FF41_steal_r2

.L_andx_jr_nz_neg5:
	@ld a,(ff00+41) \ and x \ jr nz, back
	@8 * 4 cycles per repetition
	cmp r1,#0x02
	beq add_wantmode01_handler_8
	cmp r1,#0x03
	beq add_wantmode0_handler_8
@	cmp r1,#0x04
@	beq add_wantlyc_handler_8
	
	b ff41_notsupported
.L_andx_jr_z_neg5:
	@ld a,(ff00+41) \ and x \ jr z, back
	@8 * 4 cycles per repetition
	cmp r1,#0x03
	beq add_wantmode123_handler_8
	cmp r1,#0x02			@and 2: waits for mode 2 or 3 (3D Pocket Pool, Freestyle Scooter)
	ldreq r12,=FF41_want_mode23_8
	beq add_handler
	
	b ff41_notsupported

.L_jr_nz_8:
	@ld a,(ff00+41) \ and 3 \ cp 1 \ jr nz, back
	@8 * 4 cycles per repetition
	@check for 'jr nz, -8'
	ldrb r1,[gb_pc,#4]
	ldrb r2,[gb_pc,#5]
	cmp r1,#0x20
	cmpeq r2,#0xF8
	beq add_wantmode1_handler_8
	
	b ff41_notsupported

.L_dec_a_ret_z_jr_8:
	@ld a,(ff00+41) \ and 3 \ dec a \ ret z \ jr back
	@11 * 4 cycles per repetition
	@check for 'jr -8'
	ldrb r1,[gb_pc,#4]
	ldrb r2,[gb_pc,#5]
	cmp r1,#0x18
	cmpeq r2,#0xF8
	beq add_wantmode1_handler_11
	
	b ff41_notsupported


.L_bit_1_a:
	@ld a,(ff00+41) \ bit 1,a \ jr nz, back
	@8 * 4 cycles per repetition
	@check for 'jr nz, -5'
	cmp r2,#0x20
	cmpeq r12,#0xFA
	beq add_wantmode01_handler_8
	
	ldrb r0,[gb_pc,#4]
	@check for 'ret z, jr -7'
	@10 * 4 cycles per repetition
	@(the ret z was compared with $4F, the second byte of the bit 1,a before it: never found)
	cmp r2,#0xC8
	cmpeq r12,#0x18
	cmpeq r0,#0xF9
	beq add_wantmode01_handler_10
	
	b ff41_notsupported

.L_and_c:
	@ld a,(ff00+41) \ and c \ jr nz, back
	@check for 'jr nz, -4'
	@7 * 4 cycles per repetition
	cmp r1,#0x20
	cmpeq r2,#0xFB
	beq add_wantmodeC_handler_7

.L_we_are_bit_1_hl:
	@bit 1,(hl) \ jr nz, back
	@6 * 4 cycles per repetition
	ldrb r0,[gb_pc]
	ldrb r1,[gb_pc,#1]
	cmp r0,#0x20
	cmpeq r1,#0xFC
	beq add_wantmode01_handler_6
	
	b ff41_notsupported
.L_we_are_and_hl:
	@and (hl) \ jr nz,-3 with HL = $FF41: a wait for HBlank (A = 2) or mode 0 (A = 3). Fish
	@Files' and New Addams Family's hi-colour code polls so before each line's palette
	@writes. 5 M-cycles a pass
	ldrb r0,[gb_pc]
	ldrb r1,[gb_pc,#1]
	cmp r0,#0x20
	cmpeq r1,#0xFD
	bne ff41_notsupported
	mov r0,gb_a,lsr#24
	cmp r0,#2
	ldreq r12,=FF41_want_mode01_5
	beq add_handler
	cmp r0,#3
	ldreq r12,=FF41_want_mode0_5
	beq add_handler
	b ff41_notsupported

add_wantmode0_handler_8:
	ldr r12,=FF41_want_mode0_8
	b add_handler
	
add_wantmode01_handler_6:
	ldr r12,=FF41_want_mode01_6
	b add_handler

add_wantmode01_handler_8:
	ldr r12,=FF41_want_mode01_8
	b add_handler

add_wantmode01_handler_10:
	ldr r12,=FF41_want_mode01_10
	b add_handler

add_wantmode1_handler_8:
	ldr r12,=FF41_want_mode1_8
	b add_handler
	
add_wantmode1_handler_11:
	ldr r12,=FF41_want_mode1_11
	b add_handler
	
add_wantmodeC_handler_7:
	ldr r12,=FF41_want_modeC_7
	b add_handler

add_wantmode123_handler_8:
	ldr r12,=FF41_want_mode123_8
	b add_handler

@add_wantlyc_handler_8:
@	ldr r12,=FF41_want_lyc_8
@	b add_handler


	global_func ff41_cache_clear
ff41_cache_clear:	@no polling loops known (cpu_reset, cleanup_ewram). r0-r2 = ?
	ldr r0,=FF41_CACHE
	mov r1,#0
	mov r2,#1024
0:	str r1,[r0],#4
	subs r2,r2,#1
	bne 0b
	ldr r0,=_FF41_PC		@(called from C: no globalptr)
	str r1,[r0]
	str r1,[r0,#8]			@FF41_PC_2
	bx lr
ff41_notsupported:
@	mov r11,r11
	ldr r12,=FF41_null_handler
add_handler:
	@r12 = address of handler, gb_pc = value of PC associated with this handler
	ldr r1,=FF41_CACHE		@first of its two; the one there becomes the second
	add r2,gb_pc,gb_pc,lsr#8
	and r2,r2,#255
	add r1,r1,r2,lsl#4
	ldmia r1,{r0,r2}
	str r0,[r1,#8]
	str r2,[r1,#12]
	str gb_pc,[r1]
	str r12,[r1,#4]
	ldr_ r0,FF41_PC
	str_ r0,FF41_PC_2
	ldr_ r0,FF41_handler
	str_ r0,FF41_handler_2
	str_ gb_pc,FF41_PC
	str_ r12,FF41_handler
	mov r1,r12
	ldmfd sp!,{r0,r12}
	bx r1



	.popsection

#if LCD_HACKS_ACCURATE

#if LCD_HACKS_ACCURATE_DIV
	
FF41_null_handler:
	bx lr
FF41_want_mode01_6:
	ldr r1,=0x00062AAB
	b FF41_want_mode01
FF41_want_mode01_10:
	ldr r1,=0x000A199A
	b FF41_want_mode01
FF41_want_mode01_8:
	ldr r1,=0x00082000
	b FF41_want_mode01
FF41_want_mode01_5:
	ldr r1,=0x00053334
FF41_want_mode01:
	@are we mode 0 or 1 already?  Nothing to do if we are.
	tst r0,#0x02
	bxeq lr
FF41_hack_setmode0:
	subs r2,cycles,#204*CYCLE
	bxlt lr
FF41_steal_r2:
0:
	bic r12,r1,#0x00FF0000
	mov r2,r2,asr#(2+CYC_SHIFT)
	mul r12,r2,r12
	mov r12,r12,asr#16
	mov r1,r1,lsr#16
	mul r12,r1,r12
	sub cycles,cycles,r12,lsl#(2+CYC_SHIFT)
	bx lr
FF41_want_mode0_5:
	ldr r1,=0x00053334
	b FF41_want_mode0
FF41_want_mode0_8:
	ldr r1,=0x00082000
FF41_want_mode0:
	@in mode 0 already?  Nothing to do if we are
	ands r2,r0,#3
	bxeq lr
	@if we aren't in mode 1 (vblank), proceed to hblank time
	cmp r2,#1
	bne FF41_hack_setmode0
	@otherwise proceed to next scanline
@	mov r11,r11
	b stealcycles
	@and cycles,cycles,#CYC_MASK
	bx lr
FF41_want_mode1_11:
	ldr r1,=0x000B1746
	b FF41_want_mode1
FF41_want_mode1_8:
	ldr r1,=0x00082000
FF41_want_mode1:
	and r2,r0,#3
	cmp r2,#1
	bne stealcycles
	@andne cycles,cycles,#CYC_MASK
	bx lr

FF41_want_modeC_7:
	ldr r1,=0x00072493
FF41_want_modeC:
	and r2,gb_bc,#0x00FF0000
	@check for 'and 03' or 'and 02'
	cmp r2,#0x030000
	beq FF41_want_mode0
	cmp r2,#0x020000
	beq FF41_want_mode01
	bx lr

FF41_want_mode123_8:
	ldr r1,=0x00082000
FF41_want_mode123:
	@not in mode 0?  We're done here
	ands r2,r0,#3
	@we are in mode 0, proceed to end of scanline
	beq stealcycles
	@andeq cycles,cycles,#CYC_MASK
@	orreq r0,r0,#2
	bx lr

@FF41_want_lyc_8:
@	ldr r1,=0x00082000
@FF41_want_lyc:
@	ands r2,r0,#4
@	beq stealcycles
@	@andeq cycles,cycles,#CYC_MASK
@	bx lr

stealcycles:
	bic r2,r1,#0x00FF0000
	mov r12,cycles,asr#(2+CYC_SHIFT)
	mul r2,r12,r2
	mov r2,r2,asr#16
	mov r1,r1,lsr#16
	mul r2,r1,r2
	sub cycles,cycles,r2,lsl#(2+CYC_SHIFT)
	bx lr
@	subs cycles,cycles,r1,lsl#(2+CYC_SHIFT)
@	bpl stealcycles
@	add cycles,cycles,r1,lsl#(2+CYC_SHIFT)
@	bx lr

#else
FF41_null_handler:
	bx lr
FF41_want_mode01_6:
	mov r1,#6
	b FF41_want_mode01
FF41_want_mode01_10:
	mov r1,#10
	b FF41_want_mode01
FF41_want_mode01_8:
	mov r1,#8
	b FF41_want_mode01
FF41_want_mode01_5:
	mov r1,#5
FF41_want_mode01:
	@are we mode 0 or 1 already?  Nothing to do if we are.
	tst r0,#0x02
	bxeq lr
FF41_hack_setmode0:
	subs r2,cycles,#204*CYCLE
	bxlt lr
0:
	subs r2,r2,r1,lsl#(2+CYC_SHIFT)
	bpl 0b
	add cycles,r2,r1,lsl#(2+CYC_SHIFT)
FF41_modify1b:
	add cycles,cycles,#204*CYCLE
@	bic r0,r0,#0x03
	bx lr
FF41_want_mode0_5:
	mov r1,#5
	b FF41_want_mode0
FF41_want_mode0_8:
	mov r1,#8
FF41_want_mode0:
	@in mode 0 already?  Nothing to do if we are
	ands r2,r0,#3
	bxeq lr
	@if we aren't in mode 1 (vblank), proceed to hblank time
	cmp r2,#1
	bne FF41_hack_setmode0
	@otherwise proceed to next scanline
@	mov r11,r11
	b stealcycles
	@and cycles,cycles,#CYC_MASK
	bx lr
FF41_want_mode1_11:
	mov r1,#11
	b FF41_want_mode1
FF41_want_mode1_8:
	mov r1,#8
FF41_want_mode1:
	and r2,r0,#3
	cmp r2,#1
	bne stealcycles
	@andne cycles,cycles,#CYC_MASK
	bx lr

FF41_want_modeC_7:
	mov r1,#7
FF41_want_modeC:
	and r2,gb_bc,#0x00FF0000
	@check for 'and 03' or 'and 02'
	cmp r2,#0x030000
	beq FF41_want_mode0
	cmp r2,#0x020000
	beq FF41_want_mode01
	bx lr

FF41_want_mode123_8:
	mov r1,#8
FF41_want_mode123:
	@not in mode 0?  We're done here
	ands r2,r0,#3
	@we are in mode 0, proceed to end of scanline
	beq stealcycles
	@andeq cycles,cycles,#CYC_MASK
@	orreq r0,r0,#2
	bx lr

@FF41_want_lyc_8:
@	mov r1,#8
@FF41_want_lyc:
@	ands r2,r0,#4
@	beq stealcycles
@	@andeq cycles,cycles,#CYC_MASK
@	bx lr

stealcycles:
	subs cycles,cycles,r1,lsl#(2+CYC_SHIFT)
	bpl stealcycles
	add cycles,cycles,r1,lsl#(2+CYC_SHIFT)
	bx lr
#endif

#else  //not LCD_HACKS_ACCURATE

FF41_null_handler:
	bx lr
FF41_want_mode01_6:
FF41_want_mode01_10:
FF41_want_mode01_8:
FF41_want_mode01_5:
FF41_want_mode01:
	@are we mode 0 or 1 already?  Nothing to do if we are.
	tst r0,#0x02
	bxeq lr
FF41_hack_setmode0:
	@set cycles to beginning of hblank
	and cycles,cycles,#CYC_MASK
FF41_modify1b:
	add cycles,cycles,#204*CYCLE
	bic r0,r0,#0x03
	bx lr
FF41_want_mode0_8:
FF41_want_mode0_5:
FF41_want_mode0:
	@in mode 0 already?  Nothing to do if we are
	ands r2,r0,#3
	bxeq lr
	@if we aren't in mode 1 (vblank), proceed to hblank time
	cmp r2,#1
	bne FF41_hack_setmode0
	@otherwise proceed to next scanline
@	mov r11,r11
	and cycles,cycles,#CYC_MASK
	bx lr
FF41_want_mode1_11:
FF41_want_mode1_8:
FF41_want_mode1:
	and r2,r0,#3
	cmp r2,#1
	andne cycles,cycles,#CYC_MASK
	bx lr

FF41_want_modeC_7:
FF41_want_modeC:
	and r2,gb_bc,#0x00FF0000
	@check for 'and 03' or 'and 02'
	cmp r2,#0x030000
	beq FF41_want_mode0
	cmp r2,#0x020000
	beq FF41_want_mode01
	bx lr

FF41_want_mode123_8:
FF41_want_mode123:
	@not in mode 0?  We're done here
	ands r2,r0,#3
	@we are in mode 0, proceed to end of scanline
	andeq cycles,cycles,#CYC_MASK
@	orreq r0,r0,#2
	bx lr

@FF41_want_lyc_8:
@FF41_want_lyc:
@	ands r2,r0,#4
@	andeq cycles,cycles,#CYC_MASK
@	bx lr
#endif

#endif  //LCD_HACKS
	
 .section .iwram.1, "ax", %progbits




@----------------------------------------------------------------------------
FF42_W:@		SCY - Scroll Y
@----------------------------------------------------------------------------
	ldrb_ r1,scrollY
	cmp r0,r1
	bxeq lr
FF42W_entry:
	stmfd sp!,{r0,lr}
	bl tobuffer
	ldr r0,[sp]
	strb_ r0,scrollY
	ldmfd sp!,{r0,lr}
	b scrollx_entry
@----------------------------------------------------------------------------
FF43_W:@		SCX - Scroll X
@----------------------------------------------------------------------------
	ldrb_ r1,scrollX
	cmp r0,r1
	bxeq lr
FF43W_entry:
	stmfd sp!,{r0,lr}
	bl tobuffer
	ldr r0,[sp]
	strb_ r0,scrollX
	ldmfd sp!,{r0,lr}

scrollx_entry:
	ldrb_ r0,rendermode
	cmp r0,#1
	blt mode0_update_scroll
	ldrgt pc,=mode2_update_scroll	@(ROM)
	bx lr

#if 0
@----------------------------------------------------------------------------
FF44_R:@      LCD Scanline
@----------------------------------------------------------------------------
	ands r0,cycles,#CYC_LCD_ENABLED
@	ldrb_ r0,lcdctrl
@	ands r0,r0,#0x80
	ldrneb_ r0,scanline
	@ldr r0,scanline
	mov pc,lr
#endif

@----------------------------------------------------------------------------
FF44_R:@      LCD Scanline
@----------------------------------------------------------------------------
	ands r0,cycles,#CYC_LCD_ENABLED
	ldrneb_ r0,scanline
#if !LCD_HACKS
	bx lr
#else //LCD_HACKS

	@check for recent PC
@	mov r11,r11
	
	ldr_ r1,FF44_PC
	cmp gb_pc,r1
	ldreq_ pc,FF44_handler
	ldr_ r1,FF44_PC_2
	cmp gb_pc,r1
	ldreq_ pc,FF44_handler_2
	b_long FF44_analyze_code

.pushsection .text
FF44_analyze_code:
	ldr_ r1,FF41_PC_4		@the third LY polling place known: Ice Age (Unl) reads LY at three places of
	cmp gb_pc,r1			@one loop (cp $70, cp $8F, cp 0), and with two known each read was looked at again
	ldreq_ pc,FF41_handler_4
@	mov r11,r11
	@supports these:
	@ld a,(FF00+44)
	@cp [xx, b, c]
	@jr [c,nz,nc], back
	@
	@cp (hl)
	@jr nz, back
	@
	@check which instruction is executing this
	@ld a,(FF00+44)  F0 44
	ldrb r1,[gb_pc,#-2]
	ldrb r2,[gb_pc,#-1]
	cmp r1,#0xF0
	cmpeq r2,#0x44
	beq ff44_ld_a
	@cp (hl)  BE
	cmp r2,#0xBE
	beq ff44_cp_hl
	@ld a,(FF00+c)  F2, c = $44
	cmp r2,#0xF2
	beq ff44_ld_a_c
	@ld a,(hl)  7E, hl = $FF44 (not bit 7,(hl): CB 7E)
	cmp r2,#0x7E
	bne ff44_not_supported
	cmp r1,#0xCB
	bne ff44_ld_a_hl
	b ff44_not_supported
ff44_ld_a_hl:
	@ld a,(hl) \ cp xx \ jp cc,T with T this ld and HL = LY: as ld a,(LY) \ cp xx \ jp cc
	@(King James Bible, Exodus, Joshua: jp nz waits for line xx, jp nc for the end of
	@VBlank. They had a wait loop hack by mistake while quickhackfinder read JP loops
	@from their second byte)
	ldrb r1,[gb_pc]
	ldrb r2,[gb_pc,#2]
	cmp r1,#0xFE
	bne ff44_not_supported
	stmfd sp!,{r3}
	ldrb r1,[gb_pc,#3]
	ldrb r3,[gb_pc,#4]
	orr r1,r1,r3,lsl#8		@T
	ldr_ r3,lastbank
	sub r3,gb_pc,r3
	sub r3,r3,#1			@GB address of the ld
	cmp r1,r3
	ldmfd sp!,{r3}
	beq .L_cp_x_jp_cc
	b ff44_not_supported
ff44_ld_a_c:
	@ld a,(c) \ cp xx \ jr nc,+2 \ jr nz,-7: waits for LY >= xx (Gold and Glory)
	and r1,gb_bc,#0x00FF0000
	cmp r1,#0x00440000
	bne ff44_not_supported
	@ld a,(c) \ cp r \ jr nz,-4: waits for line r (Final Fantasy Legend II: cp b; r = b, c, d or e);
	@jr c,-4: for LY >= r. As ld a,(LY) \ cp r \ jr nz,-5 (ff44_cp_reg)
	ldrb r2,[gb_pc,#2]
	cmp r2,#0xFC
	bne 3f
	ldrb r1,[gb_pc]
	ldrb r2,[gb_pc,#1]
	sub r1,r1,#0xB8
	cmp r1,#3
	bhi 3f
	cmp r2,#0x20
	adreq r2,.L_ld_a_c_eq
	beq 2f
	cmp r2,#0x38
	bne 3f
	adr r2,.L_ld_a_c_ge
2:	ldr r1,[r2,r1,lsl#2]
	b ff44_install_handler
.L_ld_a_c_eq:
	.word ff44_want_eq_b_handler,ff44_want_eq_c_handler,ff44_want_eq_d_handler,ff44_want_eq_e_handler
.L_ld_a_c_ge:
	.word ff44_want_ge_b_handler,ff44_want_ge_c_handler,ff44_want_ge_d_handler,ff44_want_ge_e_handler
3:	ldrb r1,[gb_pc]
	ldrb r2,[gb_pc,#2]
	cmp r1,#0xFE			@ld a,(c) \ cp xx \ jr nz,-5: waits for line xx (Les Visiteurs)
	cmpeq r2,#0x20
	ldreqb r2,[gb_pc,#3]
	cmpeq r2,#0xFB
	ldreq r1,=ff44_want_eq_x_handler
	beq ff44_install_handler
	ldrb r2,[gb_pc,#2]
	cmp r1,#0xFE
	cmpeq r2,#0x30
	ldreqb r1,[gb_pc,#3]
	ldreqb r2,[gb_pc,#4]
	cmpeq r1,#0x02
	cmpeq r2,#0x20
	ldreqb r1,[gb_pc,#5]
	cmpeq r1,#0xF9
	bne ff44_not_supported
	ldr r1,=ff44_want_ge_x_handler
	b ff44_install_handler
ff44_ld_a:
	ldrb r1,[gb_pc,#0]
	ldrb r2,[gb_pc,#2]
	@or a / and a  B7 / A7
	cmp r1,#0xB7
	cmpne r1,#0xA7
	beq .L_or_a
	@cp xx  FE xx
	cmp r1,#0xFE
	beq .L_cp_x
	@cp b   B8
	ldrb r2,[gb_pc,#1]
	cmp r1,#0xB8
	beq .L_cp_b
	@cp c   B9
	cmp r1,#0xB9
	beq .L_cp_c
	@cp c   BA
	cmp r1,#0xBA
	beq .L_cp_d
	@cp c   BB
	cmp r1,#0xBB
	beq .L_cp_e
	b ff44_not_supported
.L_cp_x:
	cmp r2,#0xC2			@jp nz / jp c / jp nc
	cmpne r2,#0xDA
	cmpne r2,#0xD2
	beq .L_cp_x_jp
	ldrb r1,[gb_pc,#3]
	cmp r2,#0x20
	bne 1f
	cmp r1,#0xE7			@jr nz,-25 (Pooh and Tigger)
	beq .L_cp_x_pooh
	cmp r1,#0xEB			@jr nz,-21 (Tarzan: the same without the LCDC check)
	beq .L_cp_x_tarzan
1:
	cmp r2,#0x38
	cmpeq r1,#0xF5			@jr c,-11 (Tomb Raider)
	beq .L_cp_x_lcdc
	@branch value of -6 (FA)
	cmp r1,#0xFA
	bne ff44_not_supported
	ldr r1,=ff44_null_handler
	cmp r2,#0x20  @jr nz
	ldreq r1,=ff44_want_eq_x_handler
	cmp r2,#0x38  @jr c
	ldreq r1,=ff44_want_ge_x_handler
	cmp r2,#0x30  @jr nc
	ldreq r1,=ff44_want_lt_x_handler
	cmp r2,#0x28  @jr z: wait while LY is this line (LEGO Racers' LY=LYC handlers)
	ldreq r1,=ff44_want_ne_x_handler
	b ff44_install_handler

.L_or_a:
	@ld a,(LY) \ or a \ jr nz,-5: waits for line 0 (Doug's Big Game); jr z,-5: while line 0
	cmp r2,#0xFB
	bne ff44_not_supported
	ldrb r1,[gb_pc,#1]
	cmp r1,#0x20
	ldreq r1,=ff44_want_eq_0_handler
	beq ff44_install_handler
	cmp r1,#0x28
	ldreq r1,=ff44_want_ne_0_handler
	beq ff44_install_handler
	b ff44_not_supported
ff44_want_eq_0_handler:
	mov r1,#0
	b_long ff44_want_eq
ff44_want_ne_0_handler:
	cmp r0,#0
	andeq cycles,cycles,#CYC_MASK
	bx lr

.L_cp_x_jp:
	@ld a,(LY) \ cp xx \ jp cc,T with T this ld: as jr cc,-6 (Bibi Blocksberg: jp nz)
	stmfd sp!,{r3}
	ldrb r1,[gb_pc,#3]
	ldrb r3,[gb_pc,#4]
	orr r1,r1,r3,lsl#8		@T
	ldr_ r3,lastbank
	sub r3,gb_pc,r3
	sub r3,r3,#2			@GB address of the ld
	cmp r1,r3
	ldmfd sp!,{r3}
	beq 0f
	cmp r2,#0xDA
	beq .L_cp_x_jpc
	b ff44_not_supported
0:
.L_cp_x_jp_cc:
	ldr r1,=ff44_null_handler
	cmp r2,#0xC2
	ldreq r1,=ff44_want_eq_x_handler
	cmp r2,#0xDA
	ldreq r1,=ff44_want_ge_x_handler
	cmp r2,#0xD2
	ldreq r1,=ff44_want_lt_x_handler
	b ff44_install_handler
.L_cp_x_lcdc:
	@T: ld a,(LCDC) \ add a \ jr nc,out \ ld a,(LY) \ cp xx \ jr c,T: waits for LY >= xx
	@unless the LCD is off (Tomb Raider: VBlank). LCDC only changes in the interrupts
	sub r2,gb_pc,#2+5
	ldrb r1,[r2]
	cmp r1,#0xF0
	ldreqb r1,[r2,#1]
	cmpeq r1,#0x40
	ldreqb r1,[r2,#2]
	cmpeq r1,#0x87
	ldreqb r1,[r2,#3]
	cmpeq r1,#0x30
	bne ff44_not_supported
	ldr r1,=ff44_want_ge_x_handler
	b ff44_install_handler
.L_cp_x_tarzan:
	sub r1,gb_pc,#2+0x0F		@T
	stmfd sp!,{r3-r5}
	adr r3,.L_pooh_bytes+4
	mov r4,#18-4
	b 0f
.L_cp_x_pooh:
	@T: ld a,(LCDC) \ add a \ ret nc \ ld a,1 \ ld (VBK),a \ ld a,(nn) \ ld c,a \ ld hl,nn \
	@cp 0 \ jr z,out \ ld a,(LY) \ cp xx \ jr nz,T (Pooh and Tigger's Hunny Safari): each pass
	@the same, the flag at nn changes in its interrupts (at line ends here)
	sub r1,gb_pc,#2+0x13		@T
	stmfd sp!,{r3-r5}
	adr r3,.L_pooh_bytes
	mov r4,#18
0:	sub r1,r1,r3			@r1+r3 = T, counting r3 up to the end
	add r4,r3,r4
1:	ldrb r2,[r3]
	cmp r2,#0xFF			@any byte
	ldrneb r2,[r1,r3]
	ldrneb r5,[r3]
	cmpne r2,r5
	bne 2f
	add r3,r3,#1
	cmp r3,r4
	bne 1b
	ldmfd sp!,{r3-r5}
	ldr r1,=ff44_want_eq_x_handler
	b ff44_install_handler
2:	ldmfd sp!,{r3-r5}
	b ff44_not_supported
.L_pooh_bytes:
	.byte 0xF0,0x40,0x87,0xD0,0x3E,0x01,0xE0,0x4F,0xFA,0xFF,0xFF,0x4F,0x21,0xFF,0xFF,0xFE,0x00,0x28
	.align 2
.L_cp_x_jpc:
	@ld a,(LY) \ cp xx \ jp c,T, T the STAT poll just before it, ld a,(STAT) \ and 3 \
	@cp 3 \ jp nz,T: waits for line xx (Antz World Sportz, Alone in the Dark: VBlank). With
	@HBlank interrupts on, its STAT reads go to FF41_R_split, not to the STAT handlers
	ldrb r1,[gb_pc,#3]
	ldrb r2,[gb_pc,#4]
	orr r1,r1,r2,lsl#8		@T
	ldr_ r2,lastbank
	sub r2,gb_pc,r2
	sub r2,r2,#2+9			@GB address of the poll before
	cmp r1,r2
	bne ff44_not_supported
	sub r2,gb_pc,#2+9
	ldrb r1,[r2]
	cmp r1,#0xF0
	ldreqb r1,[r2,#1]
	cmpeq r1,#0x41
	ldreqb r1,[r2,#2]
	cmpeq r1,#0xE6
	ldreqb r1,[r2,#3]
	cmpeq r1,#0x03
	ldreqb r1,[r2,#4]
	cmpeq r1,#0xFE
	ldreqb r1,[r2,#5]
	cmpeq r1,#0x03
	ldreqb r1,[r2,#6]
	cmpeq r1,#0xC2
	bne ff44_not_supported
	ldr r1,=ff44_want_ge_x_handler
	b ff44_install_handler
ff44_want_ne_x_handler:	@ld a,(LY) / cp xx / jr z: the line ends now, the loop reads the next
	ldrb r1,[gb_pc,#1]
	cmp r0,r1
	andeq cycles,cycles,#CYC_MASK
	bx lr
	.macro ff44_cp_reg eq_handler, ge_handler
	@ld a,(LY) \ cp r \ jr nz,-5 or jr c,-5; or jp nz,T / jp c,T with T this ld (Pachi-Slot
	@Hisshou Guide GB: cp d \ jp nz. It had a wait loop hack by mistake while
	@quickhackfinder read JP loops from their second byte)
	ldrb r1,[gb_pc,#2]
	cmp r2,#0xC2
	cmpne r2,#0xDA
	beq 5f
	@branch value of -5 (FB)
	cmp r1,#0xFB
	bne ff44_not_supported
4:	ldr r1,=ff44_null_handler
	cmp r2,#0x20  @jr nz
	cmpne r2,#0xC2
	ldreq r1,=\eq_handler
	cmp r2,#0x38  @jr c
	cmpne r2,#0xDA
	ldreq r1,=\ge_handler
	b ff44_install_handler
5:	stmfd sp!,{r3}
	ldrb r3,[gb_pc,#3]
	orr r1,r1,r3,lsl#8		@T
	ldr_ r3,lastbank
	sub r3,gb_pc,r3
	sub r3,r3,#2			@GB address of the ld
	cmp r1,r3
	ldmfd sp!,{r3}
	beq 4b
	b ff44_not_supported
	.endm
.L_cp_b:
	ff44_cp_reg ff44_want_eq_b_handler, ff44_want_ge_b_handler
.L_cp_c:
	ff44_cp_reg ff44_want_eq_c_handler, ff44_want_ge_c_handler
.L_cp_d:
	ff44_cp_reg ff44_want_eq_d_handler, ff44_want_ge_d_handler
.L_cp_e:
	ff44_cp_reg ff44_want_eq_e_handler, ff44_want_ge_e_handler
ff44_cp_hl:
	ldrb r1,[gb_pc,#1]
	@branch value of -3 (FD)
	cmp r1,#0xFD
	bne ff44_not_supported
	ldr r1,=ff44_null_handler
	ldrb r2,[gb_pc,#0]
	cmp r2,#0x20  @jr nz
	ldreq r1,=ff44_want_eq_a_handler
	cmp r2,#0x30  @jr nc: waits for LY > A (Bust-A-Move Millennium: ld a,$8F / cp (hl) / jr nc)
	ldreq r1,=ff44_want_gt_a_handler
	cmp r2,#0x38  @jr c: waits for LY <= A
	ldreq r1,=ff44_want_le_a_handler
	b ff44_install_handler
ff44_want_gt_a_handler:	@lines before A end at once; line A runs normally (as ff44_want_ge)
	mov r1,gb_a,lsr#24
	cmp r0,r1
	andlt cycles,cycles,#CYC_MASK
	bx lr
ff44_want_le_a_handler:
	mov r1,gb_a,lsr#24
	cmp r0,r1
	andgt cycles,cycles,#CYC_MASK
	bx lr

ff44_not_supported:
	ldr r1,=ff44_null_handler
ff44_install_handler:
	ldr_ r2,FF44_PC_2
	str_ r2,FF41_PC_4
	ldr_ r2,FF44_handler_2
	str_ r2,FF41_handler_4
	ldr_ r2,FF44_PC
	str_ r2,FF44_PC_2
	ldr_ r2,FF44_handler
	str_ r2,FF44_handler_2
	str_ gb_pc,FF44_PC
	str_ r1,FF44_handler
	bx r1
	
.popsection


ff44_want_ge_x_handler:
	ldrb r1,[gb_pc,#1]
ff44_want_ge:	@LY polling loop: skip to the next line until the line before the one it waits for,
	@which runs normally. Skipping that one too left the loop's last instructions for the
	@target line, so a loop waiting for LY>=144 never read it before the VBlank interrupt
	@(LEGO Racers hung on its first logo)
	sub r1,r1,#1
	cmp r0,r1
	andlt cycles,cycles,#CYC_MASK
	bx lr

ff44_want_lt_x_handler:
	ldrb r1,[gb_pc,#1]
ff44_want_lt:
@	mov r11,r11
	cmp r0,r1
	andge cycles,cycles,#CYC_MASK
	bx lr

ff44_want_eq_x_handler:
	ldrb r1,[gb_pc,#1]
ff44_want_eq:
@mov r11,r11
	cmp r0,r1
	andne cycles,cycles,#CYC_MASK
	addne r0,r0,#1
	bx lr

ff44_want_eq_a_handler:
	mov r1,gb_a,lsr#24
	b ff44_want_eq

ff44_want_ge_c_handler:
	mov r1,gb_bc,lsr#16
	and r1,r1,#0xFF
	b ff44_want_ge
	
ff44_want_ge_b_handler:
	mov r1,gb_bc,lsr#24
	b ff44_want_ge

ff44_want_ge_e_handler:
	mov r1,gb_de,lsr#16
	and r1,r1,#0xFF
	b ff44_want_ge
	
ff44_want_ge_d_handler:
	mov r1,gb_de,lsr#24
	b ff44_want_ge

ff44_want_eq_c_handler:
	mov r1,gb_bc,lsr#16
	and r1,r1,#0xFF
	b ff44_want_eq
	
ff44_want_eq_b_handler:
	mov r1,gb_bc,lsr#24
	b ff44_want_eq
	
ff44_want_eq_e_handler:
	mov r1,gb_de,lsr#16
	and r1,r1,#0xFF
	b ff44_want_eq
	
ff44_want_eq_d_handler:
	mov r1,gb_de,lsr#24
	b ff44_want_eq
	
ff44_null_handler:
	bx lr
#endif

@----------------------------------------------------------------------------
FF44_R_hack:@		LCD Scanline
@----------------------------------------------------------------------------
	ands r0,cycles,#CYC_LCD_ENABLED
@	ldrb_ r0,lcdctrl
@	ands r0,r0,#0x80
	ldrneb_ r0,scanline
	ldrb r1,[gb_pc]
	cmp r1,#0xFE		@CP instruction
	bne 0f
	ldrb r1,[gb_pc,#1]
	cmp r0,r1
	beq 0f
number_of_times:
	mov r1,#1
	add r1,r1,#1
	strb r1,number_of_times
	cmp r1,#2
	bxne lr
	and cycles,cycles,#CYC_MASK  @LCD HACK
0:
	mov r1,#0
	strb r1,number_of_times
 	bx lr
 
 
   
   
 .pushsection .iwram.3

@----------------------------------------------------------------------------
FF45_R:@		LCD Y Compare
@----------------------------------------------------------------------------
	ldrb_ r0,lcdyc
	mov pc,lr
@----------------------------------------------------------------------------
FF45_W:@		LCD Y Compare
@----------------------------------------------------------------------------
	strb_ r0,lcdyc
	tst cycles,#CYC_LCD_ENABLED	@LCD off: LY=LYC keeps its value (as in mGBA). Mr. Do! sets
	bxeq lr				@LYC with the LCD off and waits for the flag before turning it on
lcdyc_check:
	ldrb_ r1,scanline
	cmp r0,r1
	ldrb r0,lcdstat
	orreq r2,r0,#4
	bicne r2,r0,#4
	strb r2,lcdstat
	strb r2,lcdstat2
	bxne lr
	b_long _lcdyc_check_2
	.popsection
	.pushsection .text
	@moved to .text section
_lcdyc_check_2:
	tst r2,#0x40
	bxeq lr
	
	@new code: don't cause multiple interrupts while signal stays high
	tst r0,#0x04
	bxne lr
	
	ldrb_ r0,gb_if
	orr r0,r0,#0x02		@2=LCD STAT
	strb_ r0,gb_if
	
	b_long immediate_check_irq
	.popsection

 .section .iwram.1, "ax", %progbits

@----------------------------------------------------------------------------
FF47_W:@		BGP - BG Palette Data  (GB MODE ONLY)
@----------------------------------------------------------------------------
	ldrb_ r1,bgpalette
	cmp r0,r1
	bxeq lr
	b_long FF47_W_
	.pushsection .text
FF47_W_:
	strb_ r0,bgpalette
	
	ldrb_ r1,gbcmode
	cmp r1,#0
	bxne lr
	ldrb_ r1,sgbmode
	cmp r1,#0
	bne sgb_bgp_w

	str lr,[sp,#-4]!
	ldr_ r1,scanlinehook		@full screen (fullscreen.s): its back buffer is in bgp_state's
	ldr r2,=full_line_hook		@EWRAM block (and it shows a frame with one BGP)
	cmp r1,r2
	ldrne r2,=fs_idle_hook
	cmpne r1,r2
	blne_long bgp_record		@remember which lines use which BGP
	ldr r2,=gbc_palette
	ldr addy,=SGB_PALETTE
	bl_long dopalette
	ldr lr,[sp],#4
	
	ldr r2,=gbc_palette+4*2
	ldr addy,=SGB_PALETTE+16
	b_long dopalette

@----------------------------------------------------------------------------
@Per-line BG palettes. DMG: some games (V-Rally, Lemmings 2) change BGP while
@lines are being drawn, but Satoru draws a frame with one palette. bgp_record notes
@which GB lines use which BGP and the lines where it changes. At the end of such a
@frame bgp_frame_end hands the line list to the display: bgp_line7 (from do_gba_hdma)
@sets line 0's colours and arms a VCOUNT interrupt for the first change; bgp_vcount
@enables the HBlank interrupt, and hblank_palette writes the changed line's colours
@(from a table of all 256 BGP values) just before the line is drawn, staying on while
@consecutive lines change and re-arming VCOUNT for the next change otherwise.
@CGB: hi-colour games (Rainbow Islands, Tomb Raider, Turok 3) rewrite the BG palettes
@(FF69) on many lines. The first FF69 write on a new scanline calls cgbp_newline, which
@closes the current entry with a 64-byte snapshot of the BG palettes and opens one at
@that line; the display writes each entry's 8 palettes (cgbp_put) at its first line
@through the same VCOUNT/HBlank chain. Gamma is not applied to these lines.
@To keep this cheap: a line whose palettes equal the line above is merged into it, each
@entry writes only the palettes that changed, and after a recorded frame the next one
@reuses its table with FF69 writes going straight to FF69_W_write (hi-colour screens
@are mostly static; palette animation on them updates at 30Hz, and leaving hi-colour
@shows the old palettes for one frame).
@Frames without mid-frame palette changes cost nothing.
	.macro d1h_put ptr		@r1 = the BG palettes change mid-frame; uses r2 and \ptr
	cmp r1,#0			@POP DE: _D1h while the palettes change mid-frame, once the
	ldr r2,=_D1			@game has shown a run for it (d1h_seen: d1h_scan_). Until
	beq 0f				@then in one recorded frame of 8 only: the check costs every
	ldr \ptr,=d1h_from		@other POP DE (Tomb Raider's palette code pops BC and DE:
	ldr r2,[\ptr,#8]			@+5 % with _D1h in every frame)
	cmp r2,#0x01000000
	bhs 1f
	add r2,r2,#1
	str r2,[\ptr,#8]
	and r2,r2,#7			@(the first recorded frame of 8, then every 8th)
	cmp r2,#1
	ldrne r2,=_D1
	bne 0f
1:	ldr r2,=_D1h
0:	str r2,[globalptr,#0xD1*4]
	cmp r1,#0			@POP BC: _C1h likewise, for the runs that start with it
	ldr r2,=_C1			@(d1h_seenbc)
	beq 0f
	ldr \ptr,=d1h_from
	ldr r2,[\ptr,#56]
	cmp r2,#0x01000000
	bhs 1f
	add r2,r2,#1
	str r2,[\ptr,#56]
	and r2,r2,#7			@(the first recorded frame of 8, then every 8th)
	cmp r2,#1
	ldrne r2,=_C1
	bne 0f
1:	ldr r2,=_C1h
0:	str r2,[globalptr,#0xC1*4]
	cmp r1,#0			@LD (HL),n: _36h likewise (d1h_seen36)
	ldr r2,=_36
	beq 0f
	ldr \ptr,=d1h_from
	ldr r2,[\ptr,#60]
	cmp r2,#0x01000000
	bhs 1f
	add r2,r2,#1
	str r2,[\ptr,#60]
	and r2,r2,#7			@(the first recorded frame of 8, then every 8th)
	cmp r2,#1
	ldrne r2,=_36
	bne 0f
1:	ldr r2,=_36h
0:	str r2,[globalptr,#0x36*4]
	ldrb_ \ptr,pr_flags		@LD (BC),A, LD (DE),A, LD (C),A: _02h, _12h, _E2h likewise, each
	cmp \ptr,#0			@in the games that have a run of them (pr_flags; the others
	beq 59f				@are done here), while one
	cmp r1,#0
	moveq \ptr,#0			@was done at once in the last two frames here; else in every
	cmp \ptr,#0			@8th frame (pr_age): the check costs every other
	beq 2f				@LD (C),A (3D Pocket Pool, whose run is for another screen:
	ldr_ r2,pr_credit		@+0.2 % with _E2h in every frame). From 64 on, where pr_in
	cmp r2,#1020			@puts it when they did not pay (pr_credit, kept to 1020
	movgt r2,#1020			@here): out, until it wraps
	strgt_ r2,pr_credit
	ldrb_ r2,pr_age
	add r2,r2,#1
	cmp r2,#64
	moveq r2,#8
	strb_ r2,pr_age
	and r2,r2,#0xFF
	cmp r2,#3
	blo 2f
	cmp r2,#64
	movhs \ptr,#0
	bhs 2f
	tst r2,#7
	movne \ptr,#0
2:	tst \ptr,#4
	ldr r2,=_02
	ldrne r2,=_02h
	str r2,[globalptr,#0x02*4]
	tst \ptr,#1
	ldr r2,=_12
	ldrne r2,=_12h
	str r2,[globalptr,#0x12*4]
	tst \ptr,#2
	ldr r2,=_E2
	ldrne r2,=_E2h
	str r2,[globalptr,#0xE2*4]
59:
	.endm
@----------------------------------------------------------------------------
 BGP_CUR	= 0		@BGP as of the last recorded write
 BGP_LAST	= 1		@lines before this one are recorded for this frame
 BGP_MID	= 2		@BGP changed mid-frame
 BGP_WHICH	= 3		@line buffer being recorded (0/1)
 BGP_SHOW	= 4		@line buffer of the frame on screen
 BGP_DISPLAY	= 8		@line buffer for the next frame shown, 0 = one palette
 BGP_SHADES	= 12		@GBA colours of shades 0-3 the colour table was built for
 BGP_TABVALID	= 20		@colour table built
 BGP_NEWSHADES	= 24		@this frame's shade colours
 BGP_NCHG	= 32		@change lines recorded this frame
 BGP_CP		= 36		@next entry of the change list, for the HBlank handler
 BGP_LINES	= 40		@2 buffers: BGP per GB line (144), change lines ($FF-terminated)
 BGP_BUF	= 292
 BGP_COLTAB	= BGP_LINES + 2*BGP_BUF	@BGP -> 4 colours (8 bytes each)
 BGP_SIZE	= BGP_COLTAB + 256*8

 CP_LAST	= 0		@lines before this one are recorded for this frame
 CP_MID		= 1		@BG palettes changed mid-frame
 CP_WHICH	= 2		@buffer being recorded (0/1)
 CP_N		= 3		@open entry
 CP_SHOW	= 4		@buffer of the frame on screen
 CP_DISPLAY	= 8		@buffer for the next frame shown, 0 = one palette set
 CP_NEXT	= 12		@HBlank handler: start line of the current entry
 CP_PAL		= 16		@HBlank handler: its palettes
 CP_SKIP	= 20		@this frame reuses the last recorded table
 CP_L0		= 21		@LCDC bits $58 at the start of the last frame recorded (FF40_W_rare)
 CP_BUFS	= 24		@2 buffers: entry start lines (148, $FF-terminated), which palettes
 CP_MASKS	= 148		@each entry changes (148 bytes), 144 x 64-byte palettes
 CP_PALS	= 296
 CP_BUFSIZE	= CP_PALS + 144*64
 CP_SIZE	= CP_BUFS + 2*CP_BUFSIZE

bgp_reset:	@CPU reset, and from C (cleanup_ewram) after save code used the EWRAM where this
	@state lives: per-line palettes off. r0-r2=?
	mov r0,#0
	ldr r1,=opl_state		@no OBJ palette with other sets, FF6A_W as it is
	str r0,[r1]
	str r0,[r1,#OPL_OFF]
	ldr r2,=OPL_MAGIC
	str r2,[r1,#-4]
	ldr r1,=io_write_tbl
	ldr r2,=FF6A_W
	str r2,[r1,#0x6A*4]
	ldr r2,=_gbcmode		@(a GB has no OCPS and no BCPD: they stay locked, io.s IO_reset. Babe and
	ldrb r2,[r2]			@Friends as a GB writes $00 to them all the time: the low byte of colour 0
	cmp r2,#0			@was cleared, its logo's white was light blue)
	ldreq r2,=void
	streq r2,[r1,#0x6A*4]
	streq r2,[r1,#0x69*4]
	adrl_ r1,pr_from		@no run of palette writes known (_02h)
	mov r2,#8
0:	str r0,[r1],#4
	subs r2,r2,#1
	bne 0b
	mov r0,#REG_BASE
	ldrb r1,[r0,#REG_IE]
	bic r1,r1,#2
	strb r1,[r0,#REG_IE]
	ldr r0,=io_write_tbl		@a reused frame left FF69 unhooked: hook it again
	ldr r1,[r0,#0x69*4]
	ldr r2,=FF69_W_write
	cmp r1,r2
	ldreq r1,=FF69_W
	streq r1,[r0,#0x69*4]
	ldr r2,=oband_state		@no sprite bands; the next ob_show hides any shown
	mov r1,#0
	str r1,[r2]
	mov r1,#OB_MAX<<24
	str r1,[r2,#4]
	ldr r0,=bgp_state
	mov r1,#0
	str r1,[r0]
	str r1,[r0,#BGP_SHOW]
	str r1,[r0,#BGP_DISPLAY]
	str r1,[r0,#BGP_TABVALID]
	str r1,[r0,#BGP_NCHG]
	ldr r0,=cgbp_state
	str r1,[r0]
	strb r1,[r0,#CP_SKIP]
	str r1,[r0,#CP_SHOW]
	str r1,[r0,#CP_DISPLAY]
	ldr r2,=_scanlinehook		@full screen: the buffers are its back buffer (FS_BK0,
	ldr r2,[r2]			@fullscreen.s), where an entry written is the first pixel of
	ldr r3,=full_line_hook		@line 54, shown with the next sprite that moves there; and
	cmp r2,r3			@save code may have run over it. No entries then, and every
	ldrne r3,=fs_idle_hook		@line is drawn again (FS_VCHG)
	cmpne r2,r3
	ldreq r2,=FS_VCHG_ADDR
	streq r2,[r2]
	beq 0f
	strb r1,[r0,#CP_BUFS]		@entry 0 starts at line 0
	ldr r2,=CP_BUFSIZE
	add r2,r2,#CP_BUFS
	strb r1,[r0,r2]
0:
	ldr r0,=objl_state		@per-line sprites: learning, nothing to show, DMA3 is
	strb r1,[r0,#OL_MODE]		@apply16's
	strb r1,[r0,#OL_DONE]
	strb r1,[r0,#OL_READY]
	strb r1,[r0,#OL_SHOW]
	strb r1,[r0,#OL_HDMA]
	mov r2,#REG_BASE
	strh r1,[r2,#REG_DM3CNT_H]
	ldr r2,=apply16_sel
	ldr r3,=APPLY16_DMA
	str r3,[r2]
	mvn r2,#0
	str r2,[r0,#OL_LEARNF]
	ldr r0,=objl_learning
	ldr r2,=OBJL_LEARN_ON
	str r2,[r0]
	ldr r0,=objl_src
	mov r2,#0
	str r2,[r0]
	ldr r0,=_scanlinehook		@stop tracking (C callers: no globalptr)
	ldr r1,[r0]
	ldr r2,=objl_scanline
	cmp r1,r2
	ldreq r1,=default_scanlinehook
	streq r1,[r0]
	mov r1,#0
	ldr r0,=cgbp_scan
	mov r1,#0xFF
	strb r1,[r0]
	bx lr

bgp_frame_end:	@called at line 144 after the line buffers are swapped
	ldr r12,=bgp_state
	ldrb_ r0,bgpalette
	strb r0,[r12,#BGP_CUR]
	ldrb r1,[r12,#BGP_MID]
	cmp r1,#0
	bne 5f
	@usual case, one palette all frame: nothing recorded, nothing to show
	strb r1,[r12,#BGP_LAST]
	strb r1,[r12,#BGP_NCHG]
	str r1,[r12,#BGP_DISPLAY]
	bx lr
5:	stmfd sp!,{r4-r9,lr}
	ldrb r1,[r12,#BGP_WHICH]
	add r4,r12,#BGP_LINES
	cmp r1,#0
	addne r4,r4,#BGP_BUF		@this frame's line buffer
	ldrb r3,[r12,#BGP_LAST]
0:	cmp r3,#144
	strltb r0,[r4,r3]		@the rest of the frame used the current value
	addlt r3,r3,#1
	blt 0b
	ldrb r2,[r12,#BGP_NCHG]
	add r2,r2,#144
	mov r0,#0xFF
	strb r0,[r4,r2]			@end of the change list
	ldrb r5,[r12,#BGP_MID]
	mov r0,#0
	strb r0,[r12,#BGP_LAST]
	strb r0,[r12,#BGP_MID]
	strb r0,[r12,#BGP_NCHG]
	@only DMG frames with the LCD on whose BGP changed mid-frame
	ldrb_ r0,gbcmode
	ldrb_ r2,sgbmode
	orr r0,r0,r2
	ldrb_ r2,lcdctrl0frame
	eor r2,r2,#0x80
	orr r0,r0,r2,lsr#7
	cmp r5,#0
	moveq r0,#1
	cmp r0,#0
	movne r0,#0
	strne r0,[r12,#BGP_DISPLAY]
	ldmnefd sp!,{r4-r9,pc}
	eor r1,r1,#1
	strb r1,[r12,#BGP_WHICH]	@record the next frame in the other buffer

	@GBA colours of shades 0-3, as transfer_palette_ makes them
	ldr r5,=SGB_PALETTE
	add r6,r12,#BGP_NEWSHADES
	mov r8,r4
	mov r4,r6
	ldrb_ r1,_gammavalue
	movs r1,r1
	ldmeqia r5,{r6,r7}
	stmeqia r4,{r6,r7}
	beq 1f
	mov r9,#4
2:	bl_long gamma_convert_one	@[r5]+ -> [r4]+, gamma in r1
	subs r9,r9,#1
	bne 2b
	sub r4,r4,#8
1:	@rebuild the BGP -> colours table when the shades changed
	ldmia r4,{r6,r7}
	add r5,r12,#BGP_SHADES
	ldmia r5,{r0,r1}
	ldr r2,[r12,#BGP_TABVALID]
	cmp r0,r6
	cmpeq r1,r7
	cmpeq r2,#1
	beq 4f
	stmia r5,{r6,r7}
	mov r2,#1
	str r2,[r12,#BGP_TABVALID]
	add r6,r12,#BGP_COLTAB
	mov r0,#0
3:	and r2,r0,#0x03
	add r2,r4,r2,lsl#1
	ldrh r1,[r2]
	and r2,r0,#0x0C
	add r2,r4,r2,lsr#1
	ldrh r2,[r2]
	orr r1,r1,r2,lsl#16
	and r9,r0,#0x30
	add r9,r4,r9,lsr#3
	ldrh r2,[r9]
	and r9,r0,#0xC0
	add r9,r4,r9,lsr#5
	ldrh r9,[r9]
	orr r2,r2,r9,lsl#16
	stmia r6!,{r1,r2}
	add r0,r0,#1
	cmp r0,#256
	blt 3b
4:	str r8,[r12,#BGP_DISPLAY]	@the buffer just finished
	ldmfd sp!,{r4-r9,pc}

bgp_line7:	@do_gba_hdma: per-line palettes for this frame? in: r2=REG_BASE (kept)
	@Not while save code has its data here: savestate2 packs a large state (Test Drive Le Mans':
	@23 KB) into the EWRAM from below OPL_STATE up into bgp_state and cgbp_state, over several
	@frames, and this interrupt took the bytes passing through for a table to show and wrote
	@BGP_SHOW and BGP_CP (cgbp_line7: CP_SHOW, CP_NEXT, CP_PAL) into them: the state saved could
	@not be unpacked. OPL_MAGIC, below this state, is gone by then
	ldr r0,=OPL_STATE
	ldr r0,[r0]
	ldr r1,=OPL_MAGIC
	cmp r0,r1
	bxne lr
	ldr r0,=bgp_state
	ldr r1,[r0,#BGP_DISPLAY]
	str r1,[r0,#BGP_SHOW]
	cmp r1,#0
	bxeq lr
	add r3,r1,#144
	str r3,[r0,#BGP_CP]
	ldrb r3,[r3]			@first change line
	ldrb r1,[r1]			@line 0's BGP: set it now
	add r0,r0,#BGP_COLTAB
	add r0,r0,r1,lsl#3
	ldmia r0,{r0,r1}
	add r2,r2,#PALETTE_BASE-REG_BASE
	add r2,r2,#0x100
	stmia r2,{r0,r1}
	strh r0,[r2,#-0x10]
	mov r2,#REG_BASE
	cmp r3,#0xFF
	bxeq lr
	ldr r0,=bgp_vcount
	ldr r1,=vcountfptr
	str r0,[r1]
	add r3,r3,#SCREEN_Y_START-1
	mov r0,#0x38
	orr r0,r0,r3,lsl#8
	strh r0,[r2,#REG_DISPSTAT]
	bx lr

bgp_vcount:	@VCOUNT interrupt on the GBA line before a change: HBlank interrupt on
	mov r2,#REG_BASE
	add r0,r2,#REG_IE
	mov r1,#2
	strh r1,[r0,#2]			@drop HBlank requests from earlier lines
	ldrb r1,[r0]
	orr r1,r1,#2
	strb r1,[r0]
	bx lr

	.macro cgbp_close	@close the open entry: in r4=buffer, r3=entry. out r3=next entry
	@(r3+1, or r3 when its palettes equal the entry above and it is merged), r1,r5-r9,lr=?
	add r5,r4,#CP_PALS
	add r5,r5,r3,lsl#6
	ldr lr,=gbc_palette
	mov r1,#0
	.irp p,0,1,2,3,4,5,6,7
	ldmia lr!,{r6,r7}
	ldr r8,[r5,#-64]		@the entry above
	ldr r9,[r5,#-60]
	cmp r6,r8
	cmpeq r7,r9
	orrne r1,r1,#1<<\p
	stmia r5!,{r6,r7}
	.endr
	cmp r3,#0
	moveq r1,#0xFF			@entry 0: all palettes
	movs r1,r1
	addne r5,r4,#CP_MASKS
	strneb r1,[r5,r3]
	addne r3,r3,#1
	.endm

sgb_bgp_w:	@FF47_W_, SGB: BGP changed. Mid-frame (Animaniacs' coloured text lines, Elite Soccer's
	@grass, Link's Awakening's thunderstorm) the SGB palettes before the change are kept for the
	@lines above it, as the CGB per-line palettes do (cgbp_newline); the full screen draws
	@by lines and has them anyway. r0 = BGP
	stmfd sp!,{r3-r9,lr}
	ldr_ r1,scanlinehook		@full screen: no per-line palettes needed
	ldr r2,=full_line_hook
	cmp r1,r2
	ldrne r2,=fs_idle_hook
	cmpne r1,r2
	beq 9f
	tst cycles,#CYC_LCD_ENABLED
	beq 9f
	ldr r1,=lcdstat			@not in VBlank
	ldrb r1,[r1]
	tst r1,#0x01
	bne 9f
	ldrb_ r2,scanline		@the line the change takes effect on (+1 in HBlank)
	ldr_ r1,scanline_oam_position
	cmp cycles,r1
	addmi r2,r2,#1
	cmp r2,#145
	bge 9f
	ldr addy,=cgbp_state
	ldrb r1,[addy,#CP_SKIP]		@a frame that reuses the last recorded table
	cmp r1,#0
	bne 9f
	ldr r1,=cgbp_scan
	strb r2,[r1]
	ldrb r3,[addy,#CP_LAST]
	cmp r2,r3
	ble 9f
	strb r2,[addy,#CP_LAST]
	mov r1,#1
	strb r1,[addy,#CP_MID]
	ldrb r1,[addy,#CP_WHICH]
	add r4,addy,#CP_BUFS
	cmp r1,#0
	ldrne r5,=CP_BUFSIZE
	addne r4,r4,r5
	ldrb r3,[addy,#CP_N]
	cgbp_close			@palettes before this change
	strb r3,[addy,#CP_N]
	strb r2,[r4,r3]			@the open entry starts on this line
9:	ldmfd sp!,{r3-r9,lr}
	b update_sgb_bg_palette
	.ltorg

cgbp_frame_end:	@called at line 144 after the line buffers are swapped
	ldr r12,=cgbp_state
	ldr r0,=cgbp_scan
	mov r1,#0xFF
	strb r1,[r0]			@the next write starts a new line
	mov r0,#0
	ldrb r2,[r12,#CP_SKIP]
	cmp r2,#0
	beq 1f
	@a reused frame (FF69 writes went straight to FF69_W_write): keep showing the
	@last recorded table; record again once CP_SKIP frames have reused it.
	@Not with the LCD off: the game is changing the picture, and for up to 3 frames
	@the screen stayed on and showed the tiles being replaced with the old picture's
	@lines (Army Men's pictures went away scrambled). The reuse ends, and 1: shows
	@one palette set, white
	ldrb_ r1,lcdctrl0frame
	tst r1,#0x80
	moveq r2,#1
	subs r2,r2,#1
	strb r2,[r12,#CP_SKIP]
	bxne lr
	ldr r1,=io_write_tbl
	ldr r2,=FF69_W
	str r2,[r1,#0x69*4]
	ldrb_ r1,lcdctrl0frame
	tst r1,#0x80
	bxne lr
1:	ldrb r1,[r12,#CP_MID]
	ldrb_ r2,lcdctrl0frame
	tst r2,#0x80
	moveq r1,#0			@LCD off: nothing to show
	d1h_put r3
	ldrb r2,[r12,#CP_LAST]
	strb r0,[r12,#CP_LAST]
	strb r0,[r12,#CP_MID]
	cmp r1,#0
	streq r0,[r12,#CP_DISPLAY]	@usual case: one palette set all frame
	streqb r0,[r12,#CP_N]
	bxeq lr
	stmfd sp!,{r4-r9,lr}
	ldrb r1,[r12,#CP_WHICH]
	add r4,r12,#CP_BUFS
	ldr r5,=CP_BUFSIZE
	cmp r1,#0
	addne r4,r4,r5			@this frame's buffer
	ldrb r3,[r12,#CP_N]
	cmp r2,#144
	beq 2f				@already closed on line 144 (cgbp_newline)
	cgbp_close
2:	mov r0,#0
	strb r0,[r12,#CP_N]
	ldrb_ r1,sgbmode		@SGB (BGP changes, sgb_bgp_w): no reuse. A fade changes BGP a few
	cmp r1,#0			@lines into one frame only; the next shows one palette set
	bne 3f
	mov r1,#1			@the next frame reuses this result, without the FF69 hook
	strb r1,[r12,#CP_SKIP]
	bl_long cgbp_same_as_shown	@the same table as the one shown: the next 3 frames reuse it
	ldr r1,=io_write_tbl
	ldr r2,=FF69_W_write
	str r2,[r1,#0x69*4]
3:
	cmp r3,#1
	strle r0,[r12,#CP_DISPLAY]	@every change merged away: one palette set
	ldmlefd sp!,{r4-r9,pc}
	mov r0,#0xFF
	strb r0,[r4,r3]			@end of the start list
	str r4,[r12,#CP_DISPLAY]
	ldrb r1,[r12,#CP_WHICH]		@the frame after next records in the other buffer
	eor r1,r1,#1
	strb r1,[r12,#CP_WHICH]
	add r4,r12,#CP_BUFS
	ldr r5,=CP_BUFSIZE
	cmp r1,#0
	addne r4,r4,r5
	mov r0,#0
	strb r0,[r4]			@entry 0 starts at line 0
	ldmfd sp!,{r4-r9,pc}

	.pushsection .vram1, "ax", %progbits	@VRAM: it compares whole tables (ROM: 13 cycles an instruction)
cgbp_same_as_shown:	@cgbp_frame_end: r4=this frame's buffer, r3=its entries (CP_DISPLAY not yet
	@updated). A hi-colour screen that stays the same (LEGO Racers' screens) is recorded
	@only every 4th frame then, as recording costs FF69_W and cgbp_newline on every line.
	@r1,r5-r9=?
	ldr r1,[r12,#CP_DISPLAY]
	cmp r1,#0
	cmpne r3,#1
	bxle lr
	cmp r1,r4
	bxeq lr
	ldrb r6,[r1,r3]			@start lines: the shown list ends after r3 entries too
	cmp r6,#0xFF
	bxne lr
	mov r5,#0
1:	ldrb r6,[r4,r5]
	ldrb r7,[r1,r5]
	cmp r6,r7
	bxne lr
	add r5,r5,#1
	cmp r5,r3
	bne 1b
	add r5,r4,#CP_MASKS		@masks, r3 bytes
	add r6,r1,#CP_MASKS
	mov r7,r3
2:	ldrb r8,[r5],#1
	ldrb r9,[r6],#1
	cmp r8,r9
	bxne lr
	subs r7,r7,#1
	bne 2b
	add r5,r4,#CP_PALS		@palettes, 64 bytes each, 16 bytes a step
	add r6,r1,#CP_PALS
	mov r1,r3,lsl#2
	stmfd sp!,{r0,r2,r10,r11,lr}
3:	ldmia r5!,{r0,r2,r7,r8}
	ldmia r6!,{r9,r10,r11,lr}
	cmp r0,r9
	cmpeq r2,r10
	cmpeq r7,r11
	cmpeq r8,lr
	bne 4f
	subs r1,r1,#1
	bne 3b
	mov r5,#3
	strb r5,[r12,#CP_SKIP]
4:	ldmfd sp!,{r0,r2,r10,r11,pc}
	.popsection

cgbp_line7:	@do_gba_hdma: per-line palettes for this frame? in: r2=REG_BASE (kept), r12 kept
	ldr r0,=OPL_STATE		@(not while save code has its data here: bgp_line7)
	ldr r0,[r0]
	ldr r1,=OPL_MAGIC
	cmp r0,r1
	bxne lr
	ldr r0,=cgbp_state
	ldr r1,[r0,#CP_DISPLAY]
	str r1,[r0,#CP_SHOW]
	cmp r1,#0
	bxeq lr
	stmfd sp!,{r2,r12,lr}
	add r3,r1,#CP_PALS
	ldrb r12,[r1,#CP_MASKS]
	add r1,r1,#1
	str r1,[r0,#CP_NEXT]		@entry 1's start line
	bl_long cgbp_put		@entry 0: lines from 0
	ldr r0,=cgbp_state
	str r3,[r0,#CP_PAL]
	ldr r1,[r0,#CP_NEXT]
	ldrb r3,[r1]			@first change line
	ldmfd sp!,{r2,r12,lr}
	cmp r3,#0xFF
	bxeq lr
	ldr r0,=bgp_vcount
	ldr r1,=vcountfptr
	str r0,[r1]
	add r3,r3,#SCREEN_Y_START-1
	mov r0,#0x38
	orr r0,r0,r3,lsl#8
	strh r0,[r2,#REG_DISPSTAT]
	bx lr

	.ltorg
	.popsection

@----------------------------------------------------------------------------
@Per-line sprites. Some screens move sprites between lines: Polished Crystal's music
@player sets sprites 0-2 to Y=LY+17 every line, so each line shows row 0 of the note
@tile at that line's X (falling note bars). Satoru shows one OAM a frame, which then
@has them off screen. Writes to OAM while lines are drawn are too many (about 670 a frame
@there) to log from ROM, so: the first frame with such writes only notes which sprites
@they touch (objl_learn_W). If that is at most 3 consecutive sprites, a scanline hook
@(objl_scanline, IWRAM) copies the OAM words of 3 sprites from there at the start of
@every line, and at line 144 objl_convert turns them into GBA OAM entries for every line.
@While the display shows such a table, DMA3 copies each line's 3 entries to OAM in
@HBlank, so the GBA changes those sprites between lines as the GB did. Only every other
@frame is sampled and converted (each table shows for 2 frames): converting all 144 lines
@costs about 22K cycles, too much to do every frame.
@DMA3 is otherwise apply16's: while OL_HDMA is set apply16 fills by CPU (apply16_sel). It
@is set a frame before DMA3 is first armed, so an apply16 DMA set up before it cannot be
@overwritten.
@DISPCNT always has bit 5 (OAM access in HBlank), which lowers the OBJ cycles per line
@from 1210 to 954; Satoru's sprites (40, 8 pixels wide) need far fewer.
@The GBA draws sprites a line ahead: entries written in HBlank of line y show on line
@y+OBJL_K: 2 on a GBA (checked with tools/gbtest/testroms/objl); mGBA draws a line at
@its HBlank before the DMA, so 1 there.
@Tracking stops after 2 frames whose sprites do not change between lines; learning waits
@OBJL_WAIT frames after a frame that did not start tracking. Frames without OAM writes
@during lines cost nothing.
@----------------------------------------------------------------------------
#ifndef OBJL_LEAD
#define OBJL_LEAD 2
#endif
 OBJL_K		= OBJL_LEAD
 OL_MODE	= 0		@0 learning, 1 tracking, 2 waiting, 3 bands (objl_band)
 OL_SKIP	= 1		@the next frame is not sampled (every other frame is)
 OL_FIRST	= 2		@first of the 3 sprites tracked
 OL_VALID	= 3		@samples of this frame start at line 0
 OL_READY	= 4		@table converted for the display: 1 or 2, 0 = none
 OL_DMIN	= 5		@first and last sprite written in the last complete frame with writes
 OL_DMAX	= 6
 OL_DONE	= 7		@1: OL_DMIN/OL_DMAX are set
 OL_LEARNF	= 8		@frame learning noted writes in, -1 = none
 OL_LMIN	= 12		@first and last sprite written
 OL_LMAX	= 13
 OL_IDLE	= 14		@tracked frames without changes between lines
 OL_SHOW	= 15		@table the display shows: 1 or 2, 0 = none
 OL_HDMA	= 16		@1: DMA3 copies the table's entries (from the next frame on, if
				@just set). apply16 reads it
 OL_GBC		= 17		@for objl_conv: gbcmode
 OL_SPLIT	= 18		@sprite bands (their state is full): first line after LCDC bit 2 (sprite
				@size) was switched during this frame's lines, 0 = none (FF40_W_rare)
 OL_SSPLIT	= 19		@	that of the frame on screen (ob_frame; ob_show)
 OL_TALL	= 20		@	attribute 0 shape bit (0x8000 for 8x16 sprites)
 OL_TMASK	= 24		@	tile mask (~1 for 8x16 sprites)
 OL_REARM	= 28		@frame learning resumes (waiting)
 OL_SAMP	= 32		@145 lines x 4 words: OAM words of the 3 sprites (line 144: unused)
 OL_TAB		= OL_SAMP + 145*16	@2 tables of rows of 3 GBA OAM entries (attributes 0-3):
 TAB_ROW	= 24		@rows 0-7 = GB line 0, row 8+g = line g, row 152 = line 143
 TAB_SIZE	= 153*TAB_ROW
 OL_SIZE	= OL_TAB + 2*TAB_SIZE
 OBJL_WAIT	= 120
 OBJL_LEARN_ON	= 0xE59FF004	@ldr pc,[pc,#4]: objl_learning -> objl_learn_W
 OBJL_LEARN_OFF	= 0xE35200A0	@cmp r2,#0xA0

	.pushsection .text
objl_learn_W:	@OAM_W while learning or in band mode, instead of its store. in: r0=value, r1=the
	@writing buffer, r2=OAM offset
	cmp r2,#0xA0
	bxhs lr
	ldrb_ r12,scanline		@outside lines 1-142 (VBlank: most writes) or with the LCD
	sub r12,r12,#1			@off: just the store
	cmp r12,#142
	strhsb r0,[r1,r2]
	bxhs lr
	tst cycles,#CYC_LCD_ENABLED
	streqb r0,[r1,r2]
	bxeq lr
	stmfd sp!,{r0-r2,lr}
	ldr r1,=objl_state
	ldrb r1,[r1,#OL_MODE]
	cmp r1,#3
	ldrne_ r1,scanlinehook		@full screen (it does not switch modes): a band as well, whose
	ldrne r12,=full_line_hook	@OAM fs_line144 takes (NBA Jam 2001 writes its players' sprites
	cmpne r1,r12			@at lines 5-15; full screen showed line 0's OAM, without them)
	ldrne r12,=fs_idle_hook
	cmpne r1,r12
	bleq objl_band			@band mode: the OAM before this write, for the lines above
	ldmia sp,{r0-r2}
	bl objl_note
	ldmfd sp!,{r0-r2,lr}
	strb r0,[r1,r2]
	bx lr

objl_band:	@band mode (Test Drive Off-Road 3: it sets the priority bit of its trucks' sprites
	@at lines 108-113, behind the status bar; Satoru showed the frame's last OAM, so the
	@trucks hid behind the track all over the screen): the first OAM write during the lines
	@of a frame puts the sprites of the OAM before it, on the lines above, in a band (ob_dma),
	@as a DMA there would. r0-r2,r12=?
	ldrb_ r0,scanline
	cmp r0,#143
	bxhs lr
	cmp r0,#1
	bxlo lr
	tst cycles,#CYC_LCD_ENABLED
	bxeq lr
	ldr r2,=oband_state
	ldrb r1,[r2,#OB_FIRST]
	cmp r1,#0
	bne 8f				@this frame has its band (or DMA bands)
	mov r1,#1			@a band from line 0 (the 40 hidden from line 1 on), as
	strb r1,[r2,#OB_FIRST]		@ob_dma after a DMA in VBlank
	mov r1,#0
	strb r1,[r2,#OB_START]
	ldr_ r1,scanlinehook
	ldr r12,=full_line_hook
	cmp r1,r12
	ldrne r12,=fs_idle_hook
	cmpne r1,r12
	ldr r12,=objl_learning
	ldrne r1,=OBJL_LEARN_OFF	@the frame's other writes go straight to the OAM; line0_work
	strne r1,[r12]			@hooks the next frame's again
	ldrne pc,=ob_collect
7:	ldr r1,=fs_oam_W		@full screen: through fs_oam_W, which notes them for the lines
	str r1,[r12,#12]		@below (objl_learn_lit; line0_work puts objl_learn_W back)
	stmfd sp!,{r0,r2,lr}
	bl_long fs_oam_mark
	ldmfd sp!,{r0,r2,lr}
	b_long ob_collect
8:	ldr_ r1,scanlinehook		@a band already, from a sprite DMA during the lines: in full screen
	ldr r12,=full_line_hook		@the lines from this write on show the OAM with what is written
	cmp r1,r12			@now, as after the first write of a frame without one (OB_START,
	ldrne r12,=fs_idle_hook		@fs_line144, and fs_oam_W for lines drawn as they start). NBA Jam
	cmpne r1,r12			@2001 runs late in every third frame: its sprite DMA comes at
	bxne lr				@line 2 and the players' sprites from line 14 on, and full screen
	ldr r12,=objl_learning		@showed those frames without the players
	b 7b

objl_note:	@objl_learn_W: note the sprites written while lines are drawn.
	@in: r0=value, r2=OAM offset. r1=?
	ldrb_ r1,scanline
	cmp r1,#143
	cmplo r2,#0xA0
	bxhs lr
	tst cycles,#CYC_LCD_ENABLED
	bxeq lr
	stmfd sp!,{r0,r3}
	ldr r3,=objl_state
	ldr_ r0,frame
	ldr r1,[r3,#OL_LEARNF]
	cmp r1,r0
	beq 0f
	cmn r1,#1			@a new frame: the one with writes before it is complete
	ldrneb r1,[r3,#OL_LMIN]
	strneb r1,[r3,#OL_DMIN]
	ldrneb r1,[r3,#OL_LMAX]
	strneb r1,[r3,#OL_DMAX]
	movne r1,#1
	strneb r1,[r3,#OL_DONE]
	str r0,[r3,#OL_LEARNF]
	mov r1,#0xFF
	strb r1,[r3,#OL_LMIN]
	mov r1,#0
	strb r1,[r3,#OL_LMAX]
0:	mov r0,r2,lsr#2
	ldrb r1,[r3,#OL_LMIN]
	cmp r0,r1
	strlob r0,[r3,#OL_LMIN]
	ldrb r1,[r3,#OL_LMAX]
	cmp r0,r1
	strhib r0,[r3,#OL_LMAX]
	ldmfd sp!,{r0,r3}
	bx lr

objl_vblank_line:	@objl_scanline at lines 144 and 145. in: r1=scanline
	cmp r1,#144
	bne 1f
	stmfd sp!,{r3-r9,r11,lr}	@line 144: the frame's samples are complete. Keep
	bl objl_convert			@this stack short: a vblank interrupt here goes on top
	ldmfd sp!,{r3-r9,r11,lr}
	ldr pc,=default_scanlinehook
1:	@where the next frame's samples come from (the frame end may have swapped buffers)
	ldr r12,=objl_state
	ldrb r0,[r12,#OL_SKIP]
	cmp r0,#0
	movne r0,#0			@not this one
	ldrne r1,=objl_src
	strne r0,[r1]
	strneb r0,[r12,#OL_VALID]
	ldrne pc,=default_scanlinehook
	ldrb_ r0,gboamdirty
	tst r0,#0x80
	bne 2f
	ldr_ r0,gb_oam_buffer_writing
	ldrb r1,[r12,#OL_FIRST]
	add r0,r0,r1,lsl#2
	ldr r1,=objl_src
	str r0,[r1]
	mov r0,#1
	strb r0,[r12,#OL_VALID]
	ldr pc,=default_scanlinehook
2:	stmfd sp!,{lr}			@the writing buffer is stale: refresh it, as OAM_W does
	ldr_ r0,gb_oam_buffer_writing
	ldr_ r1,gb_oam_buffer_screen
	mov r2,#160
	bl_long memcpy32
	ldmfd sp!,{lr}
	ldrb_ r0,gboamdirty
	bic r0,r0,#0x80
	strb_ r0,gboamdirty
	b 1b

objl_convert:	@line 144 while tracking: this frame's samples -> a table for the display.
	@r0-r9,r11,r12 free
	ldr r9,=objl_state
	ldrb r0,[r9,#OL_VALID]
	cmp r0,#0
	strb r0,[r9,#OL_SKIP]		@sampled this frame: not the next one
	bxeq lr
	str lr,[sp,#-4]!
	ldrb r0,[r9,#OL_SHOW]
	cmp r0,#1			@write the table not shown
	moveq r11,#1
	movne r11,#0
	ldrb r0,[r9,#OL_READY]
	sub r0,r0,#1
	cmp r0,r11
	moveq r0,#0
	streqb r0,[r9,#OL_READY]	@(it was ready: not while it changes)
	add r12,r9,#OL_TAB
	cmp r11,#0
	ldrne r0,=TAB_SIZE
	addne r12,r12,r0
	ldrb_ r0,gbcmode
	strb r0,[r9,#OL_GBC]
	ldrb_ r0,lcdctrl0frame
	ands r0,r0,#0x04
	movne r0,#0x8000
	str r0,[r9,#OL_TALL]
	mvneq r0,#0
	mvnne r0,#1
	str r0,[r9,#OL_TMASK]
	mov r8,#0			@nonzero: a sprite changes between lines
	.irp k,0,1,2
	add r0,r9,#OL_SAMP+\k*4
	add r5,r0,#144*16
	add r1,r12,#8*TAB_ROW+\k*8
	ldr r3,=objl_column
	mov lr,pc
	bx r3
	.endr
	add r0,r12,#8*TAB_ROW		@rows 0-7: line 0, row 152: line 143
	ldmia r0,{r1-r6}
	mov r0,r12
	.rept 8
	stmia r0!,{r1-r6}
	.endr
	ldr r0,=151*TAB_ROW
	add r0,r12,r0
	ldmia r0!,{r1-r6}
	stmia r0,{r1-r6}
	add r0,r11,#1
	strb r0,[r9,#OL_READY]
	cmp r8,#0
	movne r0,#0
	strneb r0,[r9,#OL_IDLE]
	ldrne pc,[sp],#4
	ldrb r0,[r9,#OL_IDLE]		@no changes between lines: stop tracking after 2 such
	add r0,r0,#1			@frames
	strb r0,[r9,#OL_IDLE]
	cmp r0,#2
	ldrlo pc,[sp],#4
	ldr_ r0,frame
	bl objl_wait
	ldr r0,=default_scanlinehook
	str_ r0,scanlinehook
	ldr pc,[sp],#4

	.thumb
	.thumb_func
objl_column:	@Thumb (ROM fetches are 16 bits): one sprite's entries for lines 0-143. in:
	@r0=its line 0 sample (16 bytes a line), r1=its entry in row 8 (TAB_ROW a row),
	@r5=r0+144*16. out: r8=nonzero if the sprite changes between lines. r0-r7=?
	push {lr}
	ldr r6,[r0]
	mov r2,r6
	bl objl_conv			@line 0
	stmia r1!,{r3,r4}
	add r1,#TAB_ROW-8
	add r0,#16
	ldr r7,=objl_fast		@the others (IWRAM)
	bl 0f
	pop {r0}
	bx r0
0:	bx r7

	.thumb_func
objl_conv:	@Thumb: the GBA OAM entry of a GB OAM word, as display_sprites makes it.
	@in: r6=word, r2=the line above's word, r3,r4=its entry (objl_fast; objl_column:
	@r2=r6). out: r3=attributes 0-1, r4=attribute 2 (attribute 3: 0). r7=?
	push {r0-r2,lr}
	mov r0,r6			@only Y and X differ from the line above, which was shown
	eor r0,r2			@and still is: move that entry
	lsr r0,r0,#16
	bne 0f
	cmp r2,r6
	beq 0f
	lsl r0,r3,#22
	lsr r0,r0,#22			@its Y (attribute 0 bits 0-9: shown, not near the top)
	cmp r0,#151
	bhi 0f
	lsl r1,r6,#24
	lsr r1,r1,#24
	sub r1,#16-SCREEN_Y_START	@new Y
	cmp r1,#151
	bhi 0f
	sub r3,r0
	add r3,r1
	lsr r0,r3,#16
	lsl r0,r0,#23
	lsr r0,r0,#7			@its X (attribute 1 bits 0-8)
	sub r3,r0
	lsl r0,r6,#16
	lsr r0,r0,#24
	add r0,#SCREEN_X_START-8	@new X
	lsl r0,r0,#16
	add r3,r0
	pop {r0-r2,pc}
0:	lsl r0,r6,#24
	lsr r0,r0,#24			@Y
	beq 9f
	cmp r0,#159
	bhi 9f
	sub r0,#16-SCREEN_Y_START
	lsl r0,r0,#24
	lsr r0,r0,#24
	lsl r1,r6,#16
	lsr r1,r1,#24			@X
	add r1,#SCREEN_X_START-8
	lsl r1,r1,#16
	orr r0,r1
	lsr r1,r6,#29			@flips: attribute 1 bits 12-13
	lsl r1,r1,#30
	lsr r1,r1,#2
	orr r0,r1
	ldr r7,=objl_state
	ldr r1,[r7,#OL_TALL]
	orr r0,r1
	mov r3,r0
	lsl r1,r6,#8
	lsr r1,r1,#24			@tile
	ldr r2,[r7,#OL_TMASK]
	and r1,r2
	ldr r2,=512+PRIORITY
	add r1,r2
	lsr r2,r6,#31			@behind BG colours 1-3
	lsl r2,r2,#10
	orr r1,r2
	ldrb r2,[r7,#OL_GBC]
	cmp r2,#0
	beq 1f
	lsl r2,r6,#4
	lsr r2,r2,#31
	lsl r2,r2,#8			@VRAM bank
	orr r1,r2
	lsl r2,r6,#5
	lsr r2,r2,#29
	lsl r2,r2,#12			@palette
	orr r1,r2
	mov r4,r1
	pop {r0-r2,pc}
1:	lsl r2,r6,#3
	lsr r2,r2,#31
	lsl r2,r2,#12			@OBP1
	orr r1,r2
	mov r4,r1
	pop {r0-r2,pc}
9:	ldr r3,=0x2a0			@hidden, as display_sprites does it
	mov r4,#0
	pop {r0-r2,pc}
	.align 2
	.ltorg
	.arm

objl_wait:	@stop learning or tracking for a while. in: r0=frame, r9=objl_state
	add r0,r0,#OBJL_WAIT
	str r0,[r9,#OL_REARM]
	mov r0,#2
	strb r0,[r9,#OL_MODE]
	mov r0,#0
	strb r0,[r9,#OL_READY]
	ldr r0,=OBJL_LEARN_OFF
	ldr r1,=objl_learning
	str r0,[r1]
	bx lr

ob_frame:	@line 144, as the OAM buffers swap: the frame's sprite bands go to the screen copy,
	@the next frame starts without. r0-r2,r12=?
	ldr r0,=OBJL_LEARN_OFF		@the OAM writes of VBlank go straight to the OAM; line 0
	ldr r1,=objl_learning		@(line0_work) hooks them again while learning or in band mode
	str r0,[r1]
	ldr r2,=oband_state
	mov r1,#0			@the next frame's OAM from VBlank: not yet
	strb r1,[r2,#OB_VBL]
	ldr r12,=objl_state		@the line the sprite size was switched at (FF40_W_rare)
	ldrb r0,[r12,#OL_SPLIT]
	strb r0,[r12,#OL_SSPLIT]
	strb r1,[r12,#OL_SPLIT]
	cmp r0,#0
	bne ob_frame_sz			@(and its first switch: OPL_SZ1)
ob_frame_szr:
	ldrb r0,[r2,#OB_FIRST]
	ldrb r1,[r2,#OB_SFIRST]
	orrs r1,r1,r0
	bxeq lr				@no bands, nor on screen: nothing to do
	strb r0,[r2,#OB_SFIRST]
	ldrb r0,[r2,#OB_START]
	strb r0,[r2,#OB_SLAST]
	ldrb r0,[r2,#OB_N]
	strb r0,[r2,#OB_SN]
	mov r1,#0
	strb r1,[r2,#OB_FIRST]
	strb r1,[r2,#OB_START]
	strb r1,[r2,#OB_N]
	add r1,r2,#OB_ENT
	add r2,r2,#OB_SENT
0:	subs r0,r0,#1
	ldrpl r12,[r1],#4
	strpl r12,[r2],#4
	bpl 0b
	bx lr

ob_frame_sz:	@ob_frame, the sprite size having been switched in the frame: the line of its first switch for
	@the frame on screen. r0,r1,r12=?; r1 = 0 on return
	ldr r0,=opl_state
	ldr r12,[r0,#-4]
	ldr r1,=OPL_MAGIC
	cmp r12,r1
	ldreqb r1,[r0,#OPL_SZ1]
	streqb r1,[r0,#OPL_SSZ1]
	mov r1,#0
	b ob_frame_szr

ob_show:	@vblank, after display_sprites: the band sprites of the frame on screen as GBA OAM
	@40 on, and the 40 hidden where only the bands' lines show them
	stmfd sp!,{r4-r9,lr}
	ldr r9,=oband_state
	ldrb r8,[r9,#OB_SN]
	ldrb r1,[r9,#OB_SFIRST]
	ldrb r2,[r9,#OB_SLAST]
	cmp r1,r2
	bhs 2f
	mov r3,#AGB_OAM			@40 sprites: hide those within lines SFIRST to SLAST-1 (the
	mov r4,#40			@bands show what was there)
	ldr r5,=0x2a0
0:	ldrh r0,[r3]
	tst r0,#0x200
	bne 1f				@hidden
	add r6,r0,#16-SCREEN_Y_START
	and r6,r6,#0xFF
	sub r6,r6,#16			@top line (-16 to 239)
	cmp r6,r1
	blt 1f
	tst r0,#0x8000
	addeq r6,r6,#8
	addne r6,r6,#16
	cmp r6,r2
	strle r5,[r3]
1:	add r3,r3,#8
	subs r4,r4,#1
	bne 0b
2:	cmp r8,#0
	beq 3f
	add addy,r9,#OB_SENT		@the bands' sprites: GBA OAM 40 on
	add r9,addy,r8,lsl#2
	mov r2,#AGB_OAM
	add r2,r2,#40*8
	ldrb_ r5,gbcmode
	ldrb_ r0,lcdctrl0frame
	ands r6,r0,#0x04		@8x16: tall shape, even tiles
	movne r6,#0x8000
	mvneq r7,#0
	mvnne r7,#1
	obj_front r0
	ldr r0,=objl_state		@the size was switched during the lines (Donkey Kong 2001's map
	ldrb r0,[r0,#OL_SSPLIT]		@shows the place's name from an OAM of its own, with 8x8 sprites)
	cmp r0,#0
	bne 5f
	bl_long dm_conv
	b 6f
5:	bl_long ob_split_conv
6:	ldr r0,=opl_state		@OBJ palettes with other sets (FF6A_W), the state intact
	ldrb r1,[r0,#OPL_MASK]
	ldr r0,[r0,#-4]
	ldr r3,=OPL_MAGIC
	cmp r0,r3
	movne r1,#0
	cmp r1,#0
	beq 6f
	ldr r9,=oband_state
	add r9,r9,#OB_SENT
	mov r2,#AGB_OAM
	add r2,r2,#40*8
	mov r3,r8
	mov r1,#4
	bl_long opl_sprites_n
6:	ldr r9,=oband_state
3:	ldrb r1,[r9,#OB_SHOWN]		@hide the rest shown last time
	strb r8,[r9,#OB_SHOWN]
	mov r3,#AGB_OAM
	add r3,r3,#40*8
	add r3,r3,r8,lsl#3
	ldr r5,=0x2a0
4:	cmp r8,r1
	strlo r5,[r3],#8
	addlo r8,r8,#1
	blo 4b
	ldmfd sp!,{r4-r9,pc}

display_sprites_lines:	@vblank: GB sprites, then the per-line ones of the frame on screen
	stmfd sp!,{lr}
	bl_long display_sprites
	bl sgb_attr_sprites
	ldr r0,=OPL_STATE		@(not while save code has its data here: bgp_line7; ob_show and
	ldr r0,[r0]			@objl_show write their state)
	ldr r1,=OPL_MAGIC
	cmp r0,r1
	ldmnefd sp!,{pc}
	ldr r0,=oband_state		@sprite bands, on screen or shown last time?
	ldr r0,[r0,#OB_SFIRST]
	cmp r0,#0
	blne ob_show
	ldr r9,=objl_state
	ldrb r0,[r9,#OL_MODE]
	cmp r0,#1
	beq objl_show
	ldr_ r1,frame
	cmp r0,#3
	beq 8f
	cmp r0,#0
	bne 2f
	ldr r0,[r9,#OL_LEARNF]		@learning: a frame with writes during lines has ended?
	cmp r0,r1
	blo 0f
	ldrb r0,[r9,#OL_DONE]		@or one before the frame still being written (a game
	cmp r0,#0			@that writes on every line of every frame)
	bne 5f
	ldrb r0,[r9,#OL_HDMA]		@no (or none: -1). Usually nothing to stop either
	cmp r0,#0
	ldmeqfd sp!,{pc}
	b objl_show
0:
	mvn r0,#0
	str r0,[r9,#OL_LEARNF]
	ldrb r2,[r9,#OL_LMIN]
	ldrb r3,[r9,#OL_LMAX]
	b 6f
5:	ldrb r2,[r9,#OL_DMIN]
	ldrb r3,[r9,#OL_DMAX]
6:	mov r0,#0
	strb r0,[r9,#OL_DONE]
	sub r3,r3,r2
	cmp r3,#3			@3 sprites at most, and no other scanline hook
	bhs 1f
	ldr_ r0,scanlinehook
	ldr r12,=default_scanlinehook
	cmp r0,r12
	beq 3f
1:	cmp r3,#3			@more than 3 sprites: band mode (objl_band), the hook stays on
	blo 7f
	mov r0,#3
	strb r0,[r9,#OL_MODE]
	b objl_show
7:	mov r0,r1
	bl objl_wait
	b objl_show
8:	ldr r0,[r9,#OL_LEARNF]		@band mode: learn again after OBJL_WAIT frames without
	sub r0,r1,r0			@writes during the lines
	cmp r0,#OBJL_WAIT
	blo objl_show
	mov r0,#0
	strb r0,[r9,#OL_MODE]
	strb r0,[r9,#OL_DONE]
	mvn r0,#0
	str r0,[r9,#OL_LEARNF]
	ldr r0,=OBJL_LEARN_ON		@(objl_band may have unhooked them)
	ldr r1,=objl_learning
	str r0,[r1]
	b objl_show
3:	cmp r2,#37
	movhi r2,#37
	strb r2,[r9,#OL_FIRST]
	mov r0,#0
	strb r0,[r9,#OL_VALID]		@from the next vblank line
	strb r0,[r9,#OL_SKIP]
	strb r0,[r9,#OL_IDLE]
	strb r0,[r9,#OL_READY]
	strb r0,[r9,#OL_SHOW]
	ldr r0,=OBJL_LEARN_OFF
	ldr r1,=objl_learning
	str r0,[r1]
	mov r0,#1
	strb r0,[r9,#OL_MODE]
	ldr r0,=objl_scanline
	str_ r0,scanlinehook
	b objl_show
2:	ldr r0,[r9,#OL_REARM]		@waiting: learn again after a while
	cmp r1,r0
	blo objl_show
	mov r0,#0
	strb r0,[r9,#OL_MODE]
	strb r0,[r9,#OL_DONE]
	mvn r0,#0
	str r0,[r9,#OL_LEARNF]
	ldr r0,=OBJL_LEARN_ON
	ldr r1,=objl_learning
	str r0,[r1]
objl_show:	@the newest table: line 0's entries now, DMA3 the others. r9=objl_state
	ldrb r0,[r9,#OL_MODE]
	cmp r0,#1
	bne objl_off
	ldrb r0,[r9,#OL_READY]
	cmp r0,#0
	strneb r0,[r9,#OL_SHOW]
	movne r1,#0
	strneb r1,[r9,#OL_READY]
	ldrb r0,[r9,#OL_SHOW]
	cmp r0,#0
	beq objl_off
	add r8,r9,#OL_TAB
	cmp r0,#2
	ldreq r0,=TAB_SIZE
	addeq r8,r8,r0
	ldrb r0,[r9,#OL_FIRST]
	mov r7,#AGB_OAM
	add r7,r7,r0,lsl#3
	add r0,r8,#8*TAB_ROW
	ldmia r0,{r1-r6}
	stmia r7,{r1-r6}
	ldrb r0,[r9,#OL_HDMA]
	cmp r0,#0
	bne 1f
	mov r0,#1			@DMA3 from the next frame on: apply16 stops using it now
	strb r0,[r9,#OL_HDMA]
	ldr r0,=APPLY16_CPU
	ldr r1,=apply16_sel
	str r0,[r1]
	ldmfd sp!,{pc}
1:
	mov r2,#REG_BASE
	strh r2,[r2,#REG_DM3CNT_H]	@stopped (end_gba_hdma has), so the start latches
	ldrh r0,[r2,#REG_VCOUNT]
	cmp r0,#160			@first HBlank: line 0's, or the next line's if late
	movhs r0,#0
	addlo r0,r0,#1
	add r0,r0,#OBJL_K		@its entries show OBJL_K lines later
	mov r1,#TAB_ROW
	mla r6,r0,r1,r8
	ldr r8,=0xA6600006		@HBlank, repeat, 6 words, destination reloaded
	add r2,r2,#REG_DM3SAD
	stmia r2,{r6-r8}
	ldmfd sp!,{pc}
objl_off:
	mov r0,#0
	strb r0,[r9,#OL_SHOW]
	ldrb r1,[r9,#OL_HDMA]
	cmp r1,#0
	ldmeqfd sp!,{pc}
	strb r0,[r9,#OL_HDMA]		@DMA3 is apply16's again
	mov r2,#REG_BASE
	strh r2,[r2,#REG_DM3CNT_H]
	ldr r0,=APPLY16_DMA
	ldr r1,=apply16_sel
	str r0,[r1]
	ldmfd sp!,{pc}
	.ltorg
	.popsection

 bgp_state = perline_state	@fixed EWRAM block (equates.h), cleared by bgp_reset
 cgbp_state = perline_state + BGP_SIZE
 objl_state = cgbp_state + CP_SIZE
 OB_FIRST	= 0		@sprite bands (ob_dma): line of the frame's first DMA during the
				@lines, 0 = none
 OB_START	= 1		@first line of the band of the current OAM
 OB_N		= 2		@band sprites of this frame
 OB_VBL		= 3		@the OAM was loaded since line 144 (FF46_W)
 OB_SFIRST	= 4		@the frame on screen (ob_frame): OB_FIRST, OB_START, OB_N
 OB_SLAST	= 5
 OB_SN		= 6
 OB_SHOWN	= 7		@ob_show: GBA OAM entries from 40 on it showed (4-7: one word,
				@0 = nothing to do)
 OB_MAX		= 40
 OB_ENT		= 8		@this frame's band sprites (GB OAM entries)
 OB_SENT	= OB_ENT + OB_MAX*4	@the frame on screen
 OB_SIZE	= OB_SENT + OB_MAX*4
 oband_state = objl_state + OL_SIZE
@OBJ palettes changed during the lines (opl_ocps): GBC. A round goes from one copy_gbc_palette
@(line 75) to the next; a line's key counts from there (line 75: 0, line 74: 153)
 OPL_N		= 0		@entries of this round
 OPL_SN		= 1		@not 0: the rows are valid, sprites get their palettes from them
 OPL_MASK	= 2		@the palettes that have a row
 OPL_NEXT	= 3		@GBA OBJ palettes 8 on in use (0-8); bit 7: new rows, the entries' palettes
				@are looked up again (opl_newslots; the same colours get the same one);
				@bit 6: and all eight are free again (with new rows, and every 64th
				@frame; in full screen, whose bitmap holds them, only when all are taken)
 OPL_SUM	= 4		@checksum of the entries the rows were made from
 OPL_RSUM	= 8		@and of this round's
 OPL_CF		= 12		@the GB frames the two lists of OPL_CACHE are of
 OPL_MAXN	= 48
 OPL_KEY	= 20		@per entry: the key of the line OCPS was written at,
 OPL_P		= OPL_KEY + OPL_MAXN	@the palette it selects,
 OPL_COL	= OPL_P + OPL_MAXN	@and that palette's colours before (8 bytes)
 OPL_SCOL	= OPL_COL + OPL_MAXN*8	@the colours of the entries the rows were made from
 OPL_SLOT	= OPL_SCOL + OPL_MAXN*8	@per entry + 1: its GBA OBJ palette, 0 none yet (52 bytes)
 OPL_SLOTID	= OPL_SLOT + 52		@per GBA OBJ palette 8 on: its entry + 1
 OPL_GBA	= OPL_SLOTID + 8	@and its colours,
 OPL_VRAW	= OPL_GBA + 64		@and those as the game wrote them
 OPL_CACHE	= OPL_VRAW + 64		@per sprite (40 of the OAM, 40 of the bands): its GBA palette, or 0
 OPL_ROWS	= OPL_CACHE + 80	@8 x 144: per palette and line, 0 (the current colours) or entry + 1
 OPL_OFF	= OPL_ROWS + 8*144	@not 0: FF6A_W leaves opl_ocps out for this many more frames
 OPL_QUIET	= OPL_OFF + 1		@rounds in a row whose entries all had the current colours: from
				@the 4th on 64 frames off (Croc 2 and Mega Man Xtreme write OCPS in
				@the lines and change nothing: 3 to 5 % for nothing)
 OPL_SZ1	= OPL_OFF + 2		@LCDC bit 2 (sprite size) switched during the frame's lines: the first line
				@after the first switch, $FF = more than twice (FF40_W_rare; the last: OL_SPLIT)
 OPL_SSZ1	= OPL_OFF + 3		@that of the frame on screen (ob_frame_sz; display_sprites)
 OPL_PREV	= OPL_OFF + 4		@the OBJ palettes at the end of the round before (64 bytes)
 OPL_SIZE	= OPL_PREV + 64
 opl_state = OPL_STATE + 4	@its own EWRAM block (equates.h), cleared by bgp_reset. Its first
 OPL_MAGIC	= 0x314C504F	@word is OPL_MAGIC while it is intact: save code runs over the block
				@from below (a large state: Test Drive Le Mans'), and the vblank
				@interrupt, which comes during a save too, must not give palettes
				@then (opl_assign writes here: the state saved was damaged)
	.if OPL_SIZE + 4 > OPL_STATE_SIZE
	.error "opl_state does not fit OPL_STATE_SIZE"
	.endif
	.if BGP_SIZE + CP_SIZE + OL_SIZE + OB_SIZE > PERLINE_STATE_SIZE
	.error "per-line palette and sprite state does not fit PERLINE_STATE_SIZE"
	.endif
	.if perline_state & 3
	.error "perline_state must be word aligned"
	.endif

	.pushsection .vram1, "ax", %progbits
bgp_record:	@in: r0=new BGP (kept). out: r1,r2,addy=?
	stmfd sp!,{r3,r4,lr}
	ldr addy,=bgp_state
	ldrb r1,[addy,#BGP_CUR]
	cmp r1,r0
	beq 9f
	strb r0,[addy,#BGP_CUR]
	@the line the new value starts on, as tobuffer counts it (vblank = line 0)
	ldr r3,=lcdstat
	ldrb r3,[r3]
	tst r3,#0x01
	bne 9f
	ldrb_ r2,scanline
	ldr_ r3,scanline_oam_position
	cmp cycles,r3
	addmi r2,r2,#1
	cmp r2,#144
	bge 9f
	ldrb r3,[addy,#BGP_LAST]
	cmp r2,r3
	ble 9f
	strb r2,[addy,#BGP_LAST]
	mov lr,#1
	strb lr,[addy,#BGP_MID]
	ldrb lr,[addy,#BGP_NCHG]
	add r4,lr,#1
	strb r4,[addy,#BGP_NCHG]
	ldrb r4,[addy,#BGP_WHICH]
	add addy,addy,#BGP_LINES
	cmp r4,#0
	addne addy,addy,#BGP_BUF	@this frame's line buffer
	add r4,addy,#144
	strb r2,[r4,lr]			@list the change line
0:	strb r1,[addy,r3]		@lines up to here used the old value
	add r3,r3,#1
	cmp r3,r2
	blt 0b
9:	ldmfd sp!,{r3,r4,pc}

hblank_palette:	@IRQ mode, IRQs off, r0-r3,r12 free; returns to the BIOS
	ldr r12,=cgbp_state
	ldr r0,[r12,#CP_SHOW]
	cmp r0,#0
	bne cgbp_hblank
	ldr r12,=bgp_state
	ldr r3,[r12,#BGP_CP]
	ldrb r0,[r3],#1			@GB line about to be drawn
	str r3,[r12,#BGP_CP]
	ldr r1,[r12,#BGP_SHOW]
	ldrb r1,[r1,r0]
	add r12,r12,#BGP_COLTAB
	add r12,r12,r1,lsl#3
	ldmia r12,{r1,r2}
	mov r12,#PALETTE_BASE
	add r12,r12,#0x100
	stmia r12,{r1,r2}		@BG palette 8, colours 0-3
	strh r1,[r12,#-0x10]		@colour 0 copy used by the colour-0 tiles
	ldrb r1,[r3]			@next change line
	add r0,r0,#1
hbl_next:	@in: r0=line after the one just set, r1=next change line ($FF = none)
	cmp r1,r0
	bxeq lr				@the next line changes too: stay on
	mov r2,#REG_BASE
	ldrb r0,[r2,#REG_IE]
	bic r0,r0,#2
	strb r0,[r2,#REG_IE]
	cmp r1,#0xFF
	ldreq r0,=end_gba_hdma		@no more changes: back to the line 151 interrupt
	moveq r1,#144
	ldrne r0,=bgp_vcount
	ldr r3,=vcountfptr
	str r0,[r3]
	add r1,r1,#SCREEN_Y_START-1	@VCOUNT interrupt at the start of the GBA line before it
	mov r3,#0x38
	orr r3,r3,r1,lsl#8
	strh r3,[r2,#REG_DISPSTAT]
	ldrh r3,[r2,#REG_VCOUNT]
	cmp r3,r1
	bxlo lr
	bx r0				@that line has begun (a late HBlank interrupt): no VCOUNT
					@interrupt will come, so run its handler now

cgbp_newline:	@first FF69 write on a scanline, entered by branch from FF69_W and returning
	@to FF69_W_write. in: r0=value (kept), r2=line, lr=FF69_W's caller (kept)
	stmfd sp!,{r3-r9,lr}
	ldr r1,=cgbp_scan
	strb r2,[r1]
	@r2 = the line the write takes effect on, as tobuffer counts it (vblank = line 0)
	ldr r1,=lcdstat
	ldrb r1,[r1]
	tst r1,#0x01
	bne 9f
	cmp r2,#145			@line 144 (HBlank of line 143) closes the last entry, so
	bge 9f				@writes for the next frame don't leak into it
	ldr addy,=cgbp_state
	ldrb r3,[addy,#CP_LAST]
	cmp r2,r3
	ble 9f
	strb r2,[addy,#CP_LAST]
	mov r1,#1
	strb r1,[addy,#CP_MID]
	ldrb r1,[addy,#CP_WHICH]
	add r4,addy,#CP_BUFS
	cmp r1,#0
	ldrne r5,=CP_BUFSIZE
	addne r4,r4,r5			@this frame's buffer
	ldrb r3,[addy,#CP_N]
	cgbp_close			@palettes before this write
	strb r3,[addy,#CP_N]
	strb r2,[r4,r3]			@the open entry starts on this line
9:	ldmfd sp!,{r3-r9,lr}
	ldr pc,=FF69_W_write

cgbp_hblank:	@IRQ mode, r12=cgbp_state: write the entry starting on the next line
	stmfd sp!,{r4,lr}
	ldr r4,[r12,#CP_NEXT]
	ldr r3,[r12,#CP_PAL]
	ldrb r12,[r4,#CP_MASKS]
	bl cgbp_put
	ldr r12,=cgbp_state
	str r3,[r12,#CP_PAL]
	ldrb r0,[r4],#1			@this entry's start line
	str r4,[r12,#CP_NEXT]
	ldrb r1,[r4]			@the next entry's
	add r0,r0,#1
	ldmfd sp!,{r4,lr}
	b hbl_next

cgbp_put:	@in: r3=64 bytes of CGB BG palettes, r12=which of them to write. out: those
	@GBA BG palettes (8-15, colours 0-3, and their colour-0 copies) set, r3+=64, r0-r2=?
	mov r2,#PALETTE_BASE
	add r2,r2,#0x100
	.irp k,0,1,2,3,4,5,6,7
	tst r12,#1<<\k
	ldrne r0,[r3,#8*\k]
	ldrne r1,[r3,#8*\k+4]
	strne r0,[r2,#32*\k]
	strne r1,[r2,#32*\k+4]
	strneh r0,[r2,#-16+2*\k]
	.endr
	add r3,r3,#64
	bx lr

	.ltorg
	.popsection
dopalette:
	and r1,r0,#0x03
	add r1,addy,r1,lsl#1
	ldrh r1,[r1]
	strh r1,[r2]		@store in agb palette
	and r1,r0,#0x0C
	add r1,addy,r1,lsr#1
	ldrh r1,[r1]
	strh r1,[r2,#2]		@store in agb palette
	and r1,r0,#0x30
	add r1,addy,r1,lsr#3
	ldrh r1,[r1]
	strh r1,[r2,#4]		@store in agb palette
	and r1,r0,#0xC0
	add r1,addy,r1,lsr#5
	ldrh r1,[r1]
	strh r1,[r2,#6]		@store in agb palette

	bx lr	

@dopalette_invert
@	and r1,r0,#0x03
@	eor r1,r1,#0x03
@	add r1,addy,r1,lsl#1
@	ldrh r1,[r1]
@	strh r1,[r2]		;store in agb palette
@	and r1,r0,#0x0C
@	eor r1,r1,#0x0C
@	add r1,addy,r1,lsr#1
@	ldrh r1,[r1]
@	strh r1,[r2,#2]		;store in agb palette
@	and r1,r0,#0x30
@	eor r1,r1,#0x30
@	add r1,addy,r1,lsr#3
@	ldrh r1,[r1]
@	strh r1,[r2,#4]		;store in agb palette
@	and r1,r0,#0xC0
@	eor r1,r1,#0xC0
@	add r1,addy,r1,lsr#5
@	ldrh r1,[r1]
@	strh r1,[r2,#6]		;store in agb palette
@
@	bx lr	

@----------------------------------------------------------------------------
FF48_W:@		OBP0 - OBJ 0 Palette Data
@----------------------------------------------------------------------------
	ldrb_ r1,ob0palette
	cmp r1,r0
	bxeq lr
	b_long FF48_W_
	.pushsection .text
FF48_W_:
	strb_ r0,ob0palette
	
	ldrb_ r1,gbcmode
	cmp r1,#0
	bxne lr
	ldrb_ r1,sgbmode
	cmp r1,#0
	bne update_sgb_obj0_palette

	ldr r2,=gbc_palette+64
	ldr addy,=SGB_PALETTE+16
	b_long dopalette
	.popsection
@----------------------------------------------------------------------------
FF49_W:@		OBP1 - OBJ 1 Palette Data
@----------------------------------------------------------------------------
	ldrb_ r1,ob1palette
	cmp r1,r0
	bxeq lr
	b_long FF49_W_
	.pushsection .text
FF49_W_:
	strb_ r0,ob1palette

	ldrb_ r1,gbcmode
	cmp r1,#0
	bxne lr
	ldrb_ r1,sgbmode
	cmp r1,#0
	bne update_sgb_obj1_palette

	ldr r2,=gbc_palette+64+8
	ldr addy,=SGB_PALETTE+24
	b_long dopalette
	.popsection
@----------------------------------------------------------------------------
FF4A_W:@		WINY - Window Y
@----------------------------------------------------------------------------
	ldrb_ r1,windowY
	cmp r0,r1
	bxeq lr
FF4A_W_:
	stmfd sp!,{r0,lr}
	bl tobuffer
	ldr r0,[sp]
	strb_ r0,windowY
	bl newmode
	ldmfd sp!,{r0,pc}

@----------------------------------------------------------------------------
FF4F_W:@		VBK - VRAM Bank - CGB Mode Only
@----------------------------------------------------------------------------
	ldrb_ r1,gbcmode
	cmp r1,#0
	moveq r0,#0
FF4F_W_:
	ands r0,r0,#1
	strb_ r0,vrambank
	
	
	
 .if RESIZABLE
 	ldr_ addy,xgb_vram
 	sub addy,addy,#0x8000
 .else
	ldr addy,=XGB_VRAM-0x8000
 .endif
	addne addy,addy,r0,lsl#13	
	str_ addy,memmap_tbl+32	@8000
	str_ addy,memmap_tbl+36	@9000
	
@	mov addy,#AGB_VRAM
@	addne addy,addy,r0,lsl#13
@@	sub addy,addy,#0x2000
@	str addy,agb_vrambank
	ldr addy,=DIRTY_TILE_BITS
	addne addy,addy,#24
	str_ addy,dirty_tile_bits
	
	mov r0,#0xFF
	strb r0,VRAM_chr_lastAddr
	
	mov pc,lr
@----------------------------------------------------------------------------
FF4F_R:@		VBK - VRAM Bank - CGB Mode Only
@----------------------------------------------------------------------------
	ldrb_ r0,vrambank
	orr r0,r0,#0xfe
	mov pc,lr

@----------------------------------------------------------------------------
FF4B_W:@		WINX - Window X
@----------------------------------------------------------------------------
	ldrb_ r1,windowX
	cmp r0,r1
	bxeq lr
FF4B_W_:
	stmfd sp!,{r0,lr}
	bl tobuffer
	ldr r0,[sp]
	strb_ r0,windowX
	bl newmode
	ldmfd sp!,{r0,pc}

@----------------------------------------------------------------------------
vram_W_8:@  8000-8FFF
@----------------------------------------------------------------------------
	ldr_ r2,memmap_tbl+32
	ldrb r1,[r2,addy]		@the byte that is there already: not dirty (games write
	cmp r1,r0			@tiles and maps again and again: Pokemon a third of its map
	bxeq lr				@every frame)
	strb r0,[r2,addy]
@----------------------------------------------------------------------------
VRAM_chr:@	8000-97FF
@----------------------------------------------------------------------------
	@r1 = tile number / 2 (00-BF)
	mov r1,addy,lsr#5
	and r1,r1,#0xFF
VRAM_chr_lastAddr:
	teq r1,#0xFF
	bxeq lr
	strb r1,VRAM_chr_lastAddr
	ldr_ addy,dirty_tile_bits
	ldrb r0,[addy,r1,lsr#3]!
	and r1,r1,#0x07
	mov r2,#1
	orr r0,r0,r2,lsl r1
	strb r0,[addy]
	bx lr

@----------------------------------------------------------------------------
vram_W_9:@   9000-9FFF
@----------------------------------------------------------------------------
	ldr_ r2,memmap_tbl+32
	ldrb r1,[r2,addy]		@(as vram_W_8)
	cmp r1,r0
	bxeq lr
	strb r0,[r2,addy]
	subs r1,addy,#0x9800
	bmi VRAM_chr
@----------------------------------------------------------------------------
VRAM_name0:	@(9800-9FFF)
@----------------------------------------------------------------------------
	ldr r2,=dirty_map_words
	@get byte number for map word 
	@address = (tile number / 4) / 8
	ldrb r0,[r2,r1,lsr#5]!
	@r1 = tile number, want to get bit within word
	@bitmask = (r1 >> 2) & 7
	mov r1,r1,lsr#2
	and r1,r1,#7
	mov r12,#1
	orr r0,r0,r12,lsl r1
	strb r0,[r2]
	bx lr

@----------------------------------------------------------------------------
vram_W2:
@----------------------------------------------------------------------------
	@may enter with (addy<<16) in 0000 or 8000-9FFF
	@most likely not writing to nametables
	movs addy,addy,lsr#16
	bxeq lr @null pointer test
	subs r1,addy,#0x9800
	bmi VRAM_chr
	cmp r1,#0x2000
	bmi VRAM_name0
	bx lr
@@----------------------------------------------------------------------------
@VRAM_nameD:	@(9800-9FFF)    Bloody Hack for Push16.
@@----------------------------------------------------------------------------
@	stmfd sp!,{addy,lr}
@	bl VRAM_name0
@	ldmfd sp!,{addy,lr}
@	add addy,addy,#1
@	tst addy,#0x2000 @For games which stack crash, prevent the VRAM code from seeing the write to A000
@	beq VRAM_name0
@	bx lr
@	
@	ldr r2,memmap_tbl+32
@	ldrb r1,vrambank
@	tst r1,#1
@	movne pc,lr  ;hack for GBC mode...
@	
@	
@	sub addy,addy,#1
@	ldrb r0,[r2,addy]!	;read 1st char
@	ldrb r1,[r2,#1]		;read 2nd char
@
@	ldr r2,agb_nt0
@	bic addy,addy,#0xf800	;AND $07ff
@	add addy,addy,addy	;lsl#1
@	tst addy,#0x0800	;for WIN color.
@	addne addy,addy,#0x1800
@	orr r0,r0,#0x300
@	orr r1,r1,#0x300
@	strh r0,[r2,addy]!	;write tile#
@	strh r1,[r2,#2]		;write tile#
@
@	bic r0,r0,#0x100	;for BG color.
@	bic r1,r1,#0x100	;for BG color.
@	add r2,r2,#0x1800
@	strh r0,[r2]		;write tile#
@	strh r1,[r2,#2]		;write tile#
@	mov pc,lr

@----------------------------------------------------------------------------

FF69_W:	@BCPD - BG Color Palette Data
	ldrb_ r2,scanline
	ldr_ r1,scanline_oam_position
	cmp cycles,r1
	addmi r2,r2,#1			@in HBlank: the write is for the next line
	ldrb r1,cgbp_scan
	cmp r1,r2
	ldrne pc,=cgbp_newline		@first write for this line: per-line palettes (comes back)
FF69_W_write:
	tst cycles,#CYC_LCD_ENABLED	@a write in mode 3 is ignored (below): not in
	beq FF69_W_store		@HBlank, nor in the line's first 3/16 (mode 2, 80 dots,
	ldr_ r1,scanline_oam_position	@plus 5 for the line start Satoru sees late)
	cmp cycles,r1
	blt FF69_W_store
	ldr_ r2,cyclesperscanline
	sub r1,r2,r2,lsr#3
	sub r1,r1,r2,lsr#4
	cmp cycles,r1
	bge FF69_W_store
	ldr r1,=lcdstat			@mode 3: on hardware the write is ignored and BCPS still counts
	ldrb r1,[r1]			@on (as in mGBA; LEGO Racers' race colours). Thunderbirds writes
	tst r1,#0x01			@~200 a frame there. Kept: VBlank (STAT mode 1) and split lines
	bne FF69_W_store
	ldr_ r1,scanline_oam_position	@(hblank_split: their mode is only roughly known; Crystal
	cmp r1,#0			@Clear writes there)
	beq FF69_W_store
	ldrb_ r1,BCPS_index
	b FF69_W_count
FF69_W_store:
	ldrb_ r1,BCPS_index
	and r2,r1,#0x3F
	ldr addy,=gbc_palette
	strb r0,[addy,r2]
FF69_W_count:
	tst r1,#0x80
	addne r1,r1,#1
	bicne r1,r1,#0x40		@index $3F wraps to 0 (Minucce), auto-increment stays on
	strneb_ r1,BCPS_index
	bx lr
cgbp_scan: .byte 0xFF		@line (scanline, +1 in HBlank) of the last FF69 write
	.align 2
@----------------------------------------------------------------------------
_D1h:	@POP DE (and _C1h, below: POP BC) while the BG palettes change mid-frame (cgbp_frame_end puts them into the opcode table).
	@Hi-colour pictures write 16 colours a line with HL=$FF69 as a run of one of these units, from
	@HBlank into the next line's mode 2 (double speed):
	@  pop de / ld (hl),e / ld (hl),d				57 games (Moorhuhn, Fish Files, Hugo ...)
	@  pop bc / pop de / ld (hl),c / ld (hl),b / ld (hl),e / ld (hl),d	Beach'n Ball, Magical Drop,
	@								Barbie - Pet Rescue, Tom and Jerry - Mouse Hunt
	@  pop bc / ld (hl),c / ld (hl),b				Donkey Kong Country, Resident Evil Gaiden
	@  pop de / pop bc / ld (hl),e / ld (hl),d / ld (hl),c / ld (hl),b	Tomb Raider (both), Bionic Commando -
	@								Elite Forces
	@150 cycles a pair of bytes through FF69_W. Where FF69_W_write would store all of them (HBlank,
	@or the line's first 3/16) the pairs of a run go straight from the table SP points at into
	@gbc_palette here, 17 cycles each, and BC and DE get what the last pops would have left
	@(Moorhuhn Jagd, Fish Files, The New Addams Family, Diva Starz: 40 % of all work was those
	@three instructions)
@----------------------------------------------------------------------------
	eor r0,gb_hl,#0xFF000000
	cmp r0,#0x00690000		@HL = BCPD
	bne _D1
	ldrb r0,[gb_pc]			@and what follows is a unit's second instruction: pop bc
	cmp r0,#0xC1			@(first: Tomb Raider comes here 580 times a frame),
	beq d1h_in
	cmp r0,#0x73			@or ld (hl),e / ld (hl),d (not ld (hl),e alone: Alfred's
	ldreqb r0,[gb_pc,#1]		@Adventure has pop de / ld (hl),e / ld a,d / ld (c),a
	cmpeq r0,#0x72			@between its runs)
	bne _D1
d1h_in:	ldrb_ r1,BCPS_index
	tst r1,#0x80			@with auto-increment
	beq d1h_plain
	@r12: cycles left after a pair's second write (20 cycles on) in the phase the writes
	@are stored in. r0: the line they are for
	ldr_ r2,scanline_oam_position
	ldrb_ r0,scanline
	sub r12,cycles,#20*CYCLE
	cmp cycles,r2
	ldr_ r2,cyclesperscanline
	subge r12,r12,r2		@within a line's first 3/16, as FF69_W_write,
	cmpge r2,r2
	bge 0f
	add r0,r0,#1			@or in HBlank: to the end of the line, and where no
	cmp r0,#144			@interrupt can be taken (they are off, or none is enabled)
	bhs 1f				@on through the next line's first 3/16: nothing can come
	tst cycles,#CYC_IE		@between, the line's end is taken behind the run, as it is
	ldrneb_ lr,gb_ie		@behind an instruction that runs across it (not into line
	tstne lr,#0x1F			@144, where the frame's table is closed)
0:	addeq r12,r12,r2,lsr#3
	addeq r12,r12,r2,lsr#4
1:	cmp r12,#0
	blt d1h_plain
	ldr r2,=io_write_tbl+0x69*4
	ldr r2,[r2]
	adr lr,FF69_W_write
	cmp r2,lr
	beq d1h_ok
	adr lr,FF69_W			@a recorded frame: after the line's first write (cgbp_newline)
	cmp r2,lr
	ldreqb r2,cgbp_scan
	cmpeq r2,r0
	ldrne pc,=d1h_fs		@(full screen: fullscreen.s, back at d1h_ok or d1h_plain)
d1h_ok:	@the run this pop is in: d1h_from (after its first pop) to d1h_to, of the kind d1h_kind
	ldr r0,d1h_from
	cmp gb_pc,r0
	ldrhs r0,d1h_to
	cmphs r0,gb_pc
	ldrhib r2,d1h_kind
	blls d1h_miss			@another one: -> r0 = its end, r2 = its kind (none: d1h_plain)
	sub r0,r0,gb_pc
	add r0,r0,#1			@3 bytes a pair
	mov lr,#171
	mul r0,lr,r0
	mov r0,r0,lsr#9			@pairs left in the run
	mov r12,r12,lsr#6		@as many as fit the phase: 28 cycles each (x*9/4096 <= x/448)
	add r12,r12,r12,lsl#3
	mov r12,r12,lsr#6
	add r12,r12,#1
	cmp r12,r0
	movhi r12,r0
	mov lr,gb_sp,lsl#4		@and up to the end of SP's 4 KB (its memory is looked up
	rsb lr,lr,#0			@again there)
	movs lr,lr,lsr#21
	adc lr,lr,#0			@(a pair across the end reads on, like pop16)
	cmp lr,#0			@(0: SP at the start of a 4 KB)
	cmpne r12,lr
	movhi r12,lr
	cmp r2,#0
	bne d1h_k2			@(units of two pairs: whole ones)
d1h_go:	and r0,gb_sp,#0xF0000000
	adr_ lr,memmap_tbl
	ldr lr,[lr,r0,lsr#26]
	add r0,lr,gb_sp,lsr#16		@the table
	add gb_sp,gb_sp,r12,lsl#17
	add gb_pc,gb_pc,r12
	add gb_pc,gb_pc,r12,lsl#1
	sub gb_pc,gb_pc,#1
	rsb lr,r12,r12,lsl#3
	sub cycles,cycles,lr,lsl#6	@28 cycles a pair; the last instruction's 8 come with the fetch
	add cycles,cycles,#8*CYCLE
	cmp r2,#0
	bne d1h_k3			@(pop bc in the unit)
d1h_copy:
	ldr r2,=gbc_palette
	mov r1,r1,lsl#26		@BCPS: the index in the top 6 bits
	tst r0,#1
	bne 3f
0:	ldrh gb_de,[r0],#2
	strb gb_de,[r2,r1,lsr#26]
	add r1,r1,#1<<26
	mov lr,gb_de,lsr#8
	strb lr,[r2,r1,lsr#26]
	add r1,r1,#1<<26
	subs r12,r12,#1
	bne 0b
2:	mov gb_de,gb_de,lsl#16
4:	mov r1,r1,lsr#26
	orr r1,r1,#0x80
	strb_ r1,BCPS_index
	fetch 8
3:	ldrb gb_de,[r0],#1		@(a table at an odd address)
	ldrb lr,[r0],#1
	strb gb_de,[r2,r1,lsr#26]
	add r1,r1,#1<<26
	strb lr,[r2,r1,lsr#26]
	add r1,r1,#1<<26
	orr gb_de,gb_de,lr,lsl#8
	subs r12,r12,#1
	bne 3b
	b 2b
d1h_k2:	@in: r0 = pairs left in the run, r12 = those to do
	tst r2,#1			@units of two pairs:
	beq d1h_go
	tst r0,#1			@not from a unit's second pop,
	bne d1h_plain
	bics r12,r12,#1			@whole units
	bne d1h_go
d1h_plain:	@the pop itself
	ldrb r0,[gb_pc,#-1]
	cmp r0,#0xD1
	beq _D1
	b _C1
d1h_k3:	@in: r0 = the table, r12 = pairs
	movs r2,r2,lsr#1		@r2: the last pair goes to BC. Carry: units of two pairs,
	beq 5f				@the pair before the last goes to the other register
	bcc 6f
	add lr,r0,r12,lsl#1
	ldrb gb_de,[lr,#-4]
	ldrb lr,[lr,#-3]
	orr gb_de,gb_de,lr,lsl#8
	mov gb_de,gb_de,lsl#16
6:	ldr r2,=gbc_palette
	mov r1,r1,lsl#26
0:	ldrb gb_bc,[r0],#1
	ldrb lr,[r0],#1
	strb gb_bc,[r2,r1,lsr#26]
	add r1,r1,#1<<26
	strb lr,[r2,r1,lsr#26]
	add r1,r1,#1<<26
	orr gb_bc,gb_bc,lr,lsl#8
	subs r12,r12,#1
	bne 0b
	mov gb_bc,gb_bc,lsl#16
	b 4b
5:	add lr,r0,r12,lsl#1
	ldrb gb_bc,[lr,#-4]
	ldrb lr,[lr,#-3]
	orr gb_bc,gb_bc,lr,lsl#8
	mov gb_bc,gb_bc,lsl#16
	b d1h_copy
_C1h:	@POP BC while the BG palettes change mid-frame
	eor r0,gb_hl,#0xFF000000
	cmp r0,#0x00690000
	bne _C1
	ldrb r0,[gb_pc]
	cmp r0,#0xD1
	cmpne r0,#0x71
	bne _C1
	b d1h_in
d1h_miss:	@-> r0 = the end of the run gb_pc is in, r2 = its kind: one of the three others known
	@(d1h_more: Beach'n Ball writes each line with two runs, Alfred's Adventure with three), or
	@it is counted (ROM). d1h_not: the pop looked at last that starts none
	ldr r0,d1h_not
	cmp r0,gb_pc
	beq d1h_plain
	adr r2,d1h_more
0:	ldr r0,[r2],#12
	cmp gb_pc,r0
	ldrhs r0,[r2,#-8]
	cmphs r0,gb_pc
	ldrhib r2,[r2,#-4]
	bxhi lr
	adr r0,d1h_more+36
	cmp r2,r0
	blo 0b
	ldr pc,=d1h_miss_
d1h_from: .word 0		@the run met last: after its first pop,
d1h_to: .word 0			@and behind its last ld (hl),r (ROM addresses only: 0 = none)
d1h_seen: .word 0		@a run was counted (an address), or the frames cgbp_frame_end has tried
d1h_kind: .word 0		@its unit: bit 0 two pairs, bit 1 the last pair goes to BC
d1h_not: .word 0
d1h_more: .space 36		@three more runs: from, to, kind
d1h_seenbc: .word 0		@as d1h_seen, for the runs that start with pop bc (_C1h)
d1h_seen36: .word 0		@and for runs of ld (hl),n (_36h)
@----------------------------------------------------------------------------
_36h:	@LD (HL),n while the BG palettes change mid-frame (cgbp_frame_end). Other hi-colour pictures
	@write their 32 or 64 bytes a line as a run of ld (hl),n with HL=$FF69, the code in RAM and
	@the bytes patched into it (Thunderbirds, European Super League: 30 to 60 % of their work
	@in such frames). As _D1h: the writes that start where FF69_W_write stores them (HBlank,
	@or the line's first 3/16), one every 12 cycles, go straight to gbc_palette, as long as
	@the next instruction is another ld (hl),n. The code is read as it runs (it changes)
@----------------------------------------------------------------------------
	eor r0,gb_hl,#0xFF000000
	cmp r0,#0x00690000		@HL = BCPD
	bne _36
	ldrb_ r1,BCPS_index
	tst r1,#0x80			@with auto-increment
	beq _36
	@r12: cycles left in the phase the writes are stored in. r0: the line they are for
	ldr_ r2,scanline_oam_position
	ldrb_ r0,scanline
	cmp cycles,r2
	movlt r12,cycles		@HBlank: to the end of the line
	addlt r0,r0,#1
	ldrge_ r2,cyclesperscanline	@or the line's first 3/16
	subge r12,cycles,r2
	addge r12,r12,r2,lsr#3
	addge r12,r12,r2,lsr#4
	cmp r12,#0
	blt _36
	ldr r2,=io_write_tbl+0x69*4
	ldr r2,[r2]
	ldr lr,=FF69_W_write
	cmp r2,lr
	beq h36_ok
	ldr lr,=FF69_W			@a recorded frame: after the line's first write (cgbp_newline)
	cmp r2,lr
	ldreq r2,=cgbp_scan
	ldreqb r2,[r2]
	cmpeq r2,r0
	ldrne pc,=h36_fs		@(full screen: fullscreen.s, back at h36_ok or _36)
h36_ok:	str gb_pc,d1h_seen36
	mov r12,r12,lsr#6		@a write every 12 cycles: (x >> 6) / 3 + 1
	mov r2,#171
	mul r12,r2,r12
	mov r12,r12,lsr#9
	add r12,r12,#1
	mov lr,r12
	ldr r2,=gbc_palette
	mov r1,r1,lsl#26		@BCPS: the index in the top 6 bits
0:	ldrb r0,[gb_pc],#1
	strb r0,[r2,r1,lsr#26]
	add r1,r1,#1<<26
	subs r12,r12,#1
	beq 1f
	ldrb r0,[gb_pc],#1
	cmp r0,#0x36
	beq 0b
	sub gb_pc,gb_pc,#1
1:	sub lr,lr,r12			@the writes done
	add lr,lr,lr,lsl#1
	sub cycles,cycles,lr,lsl#6	@12 cycles each; the last one's come with the fetch
	add cycles,cycles,#12*CYCLE
	mov r1,r1,lsr#26
	orr r1,r1,#0x80
	strb_ r1,BCPS_index
	fetch 12
	.ltorg
	.pushsection .text
d1h_miss_:	@gb_pc: after a pop de or pop bc, HL = BCPD: in none of the runs known.
	@-> r0 = the end of the run it is in, r2 = its kind: counted from this pop on and, if this is
	@ROM, kept as the first, the others moving down (RAM code can change). No unit there: d1h_not
	@(ROM), the plain pop
	ldrb r0,[gb_pc,#-1]
	ldrb r2,[gb_pc]
	cmp r0,#0xD1
	bne 5f
	cmp r2,#0x73
	bne 4f
	ldrb r2,[gb_pc,#1]		@pop de / ld (hl),e / ld (hl),d
	cmp r2,#0x72
	bne 9f
	add r0,gb_pc,#2
0:	ldrb r2,[r0]
	cmp r2,#0xD1
	ldreqb r2,[r0,#1]
	cmpeq r2,#0x73
	ldreqb r2,[r0,#2]
	cmpeq r2,#0x72
	addeq r0,r0,#3
	beq 0b
	ldr r2,=d1h_from
	str gb_pc,[r2,#8]		@d1h_seen
	cmp gb_pc,#0x06000000		@(GB ROM: the cart, or bank 0's copy in VRAM)
	mov r2,#0
	bxlo lr
	b 8f
4:	cmp r2,#0xC1			@pop de / pop bc / ...
	bne 9f
	adr r2,d1h_unit3
	b 6f
5:	cmp r2,#0xD1			@pop bc / pop de / ...
	adreq r2,d1h_unit1
	beq 6f
	cmp r2,#0x71			@pop bc / ld (hl),c / ld (hl),b
	bne 9f
	adr r2,d1h_unit2
6:	@the units equal to r2's (bytes, kind, the unit) from this pop on
	stmfd sp!,{r1,r3,r4,r12,lr}
	sub r0,gb_pc,#1
	ldrb r4,[r2],#2
7:	mov lr,#0
1:	ldrb r3,[r2,lr]
	ldrb r1,[r0],#1
	cmp r3,r1
	bne 2f
	add lr,lr,#1
	cmp lr,r4
	blo 1b
	b 7b
2:	sub r0,r0,lr
	sub r0,r0,#1			@behind the last whole unit
	ldrb r2,[r2,#-1]
	ldmfd sp!,{r1,r3,r4,r12,lr}
	cmp r0,gb_pc
	blo 9f				@none
	stmfd sp!,{r1}
	ldr r1,=d1h_from
	cmp r2,#3
	streq gb_pc,[r1,#8]		@d1h_seen,
	strne gb_pc,[r1,#56]		@or d1h_seenbc: the run starts with pop bc
	ldmfd sp!,{r1}
	cmp gb_pc,#0x06000000
	bxlo lr
8:	@ROM: the first, the others move down
	stmfd sp!,{r1,r3,r12}
	ldr r1,=d1h_from
	add r3,r1,#20
	ldr r12,[r3,#12]
	str r12,[r3,#24]
	ldr r12,[r3,#16]
	str r12,[r3,#28]
	ldr r12,[r3,#20]
	str r12,[r3,#32]
	ldr r12,[r3]
	str r12,[r3,#12]
	ldr r12,[r3,#4]
	str r12,[r3,#16]
	ldr r12,[r3,#8]
	str r12,[r3,#20]
	ldr r12,[r1]
	str r12,[r3]
	ldr r12,[r1,#4]
	str r12,[r3,#4]
	ldr r12,[r1,#12]
	str r12,[r3,#8]
	str gb_pc,[r1]
	str r0,[r1,#4]
	str r2,[r1,#12]
	ldmfd sp!,{r1,r3,r12}
	bx lr
9:	cmp gb_pc,#0x06000000
	ldrhs r2,=d1h_from
	strhs gb_pc,[r2,#16]		@d1h_not
	ldr pc,=d1h_plain
d1h_unit1: .byte 6,1, 0xC1,0xD1,0x71,0x70,0x73,0x72
d1h_unit2: .byte 3,2, 0xC1,0x71,0x70, 0,0,0
d1h_unit3: .byte 6,3, 0xD1,0xC1,0x73,0x72,0x71,0x70
	.align 2
@----------------------------------------------------------------------------
_02h:	@LD (BC),A (and _12h, _E2h below: LD (DE),A, LD (C),A) while the BG palettes change mid-frame
	@(d1h_put), in the games that have such a run in bank 0 (gamespecific.s hack_palruns). They
	@write a line's colours as a run of
	@  ld a,(hl+) / ld (bc),a	BC = $FF69	Mary-Kate & Ashley - Crush Course: 24 a line in its
	@					HBlank routine, 55 % of all work
	@  ld a,(hl+) / ld (de),a	DE = $FF69	Jim Henson's Bear in the Big Blue House
	@  ld a,(hl+) / ld (c),a	C = $69		Puzzle Bobble Millennium, Taxi 2
	@some 90 cycles a byte through the two instructions and FF69_W. The write itself goes the usual
	@way (a line's first: cgbp_newline, fs_ff69). The units behind it whose writes FF69_W_write would
	@store as well (as _D1h: HBlank, on through the next line's first 3/16 where no interrupt can
	@come between, or that part of a line; a split line before its HBlank; in VBlank or with the
	@LCD off up to the next HBlank) are done at once: their bytes go from (HL) straight to
	@gbc_palette, A is the last one, 16 cycles each. Likewise those it would ignore (mode 3): only
	@BCPS, HL and A move on. BCPS without auto-increment: the last byte is the one left
@----------------------------------------------------------------------------
	ldrb r0,[gb_pc]			@a unit follows: ld a,(hl+) and this instruction again
	cmp r0,#0x2A
	ldrne pc,=_02
	ldrb r0,[gb_pc,#1]
	cmp r0,#0x02
	eoreq r0,gb_bc,#0xFF000000
	cmpeq r0,#0x00690000		@and BC = BCPD
	ldrne pc,=_02
	b pr_in
_12h:	ldrb r0,[gb_pc]
	cmp r0,#0x2A
	ldrne pc,=_12
	ldrb r0,[gb_pc,#1]
	cmp r0,#0x12
	eoreq r0,gb_de,#0xFF000000
	cmpeq r0,#0x00690000		@DE = BCPD
	ldrne pc,=_12
	b pr_in
_E2h:	ldrb r0,[gb_pc]
	cmp r0,#0x2A
	ldrne pc,=_E2
	ldrb r0,[gb_pc,#1]
	cmp r0,#0xE2
	andeq r0,gb_bc,#0x00FF0000
	cmpeq r0,#0x00690000		@C = BCPD
	ldrne pc,=_E2
pr_in:	mov r0,gb_a,lsr#24		@this write
	ldr r2,=io_write_tbl+0x69*4
	mov lr,pc
	ldr pc,[r2]
	ldrb r0,[gb_pc,#3]		@one unit behind and no more (a loop of two, or BCPS set for
	ldrb r2,[gb_pc,#1]		@each colour: this instruction is not there again two bytes
	cmp r0,r2			@on): not worth the way, see 8
	bne 7f
	ldrb_ r1,BCPS_index
	@r12: cycles left, from this write on, in the part of the line it is in (FF69_W_write's)
	ldr_ r2,scanline_oam_position
	cmp r2,#0
	moveq r12,cycles		@a split line before its HBlank: all stored
	beq 1f
	cmp cycles,r2
	ldr_ r0,cyclesperscanline
	blt 4f
	tst cycles,#CYC_LCD_ENABLED	@(the LCD off: stored)
	beq 6f
	sub r12,cycles,r0		@a line's first 3/16: stored
	add r12,r12,r0,lsr#3
	adds r12,r12,r0,lsr#4
	bpl 1f
	ldr r0,=lcdstat
	ldrb r0,[r0]
	tst r0,#0x01			@then up to HBlank: mode 3, ignored, BCPS counts on (bit 8 of
	orreq r1,r1,#0x100		@r1); VBlank: stored
6:	sub r12,cycles,r2		@(the writes in HBlank are for the next line: its first one
	b 1f				@goes the usual way again)
4:	mov r12,cycles			@HBlank: stored, to the end of the line
	ldrb_ r2,scanline
	cmp r2,#143			@(not into line 144, where the frame's table is closed)
	bhs 1f
	tst cycles,#CYC_IE		@no interrupt can be taken: on through the next line's first
	ldrneb_ lr,gb_ie		@3/16, the line's end is taken behind the run
	tstne lr,#0x1F
	addeq r12,r12,r0,lsr#3
	addeq r12,r12,r0,lsr#4
1:	movs r12,r12,asr#8		@a unit's write comes 16 cycles after the one before
	ble 8f
	ldr r2,=io_write_tbl+0x69*4	@FF69's handler lets the rest of a line's writes through to
	ldr r2,[r2]			@FF69_W_write (not fs_ff69b: it looks at every write)
	ldr lr,=FF69_W_write
	cmp r2,lr
	ldrne lr,=FF69_W
	cmpne r2,lr
	ldrne lr,=fs_ff69
	cmpne r2,lr
	bne 8f
	ldr_ r0,pr_from			@the run this write is in: one of the four known (a game has
	ldr_ lr,pr_to			@a run for each of its screens, and may write a line with two)
	cmp gb_pc,r0
	cmphs lr,gb_pc
	bhs 3f
	adrl_ r2,pr_from
	.rept 3
	ldr r0,[r2,#8]!
	ldr lr,[r2,#4]
	cmp gb_pc,r0
	cmphs lr,gb_pc
	bhs 3f
	.endr
	b 5f				@another one: counted
3:	sub r0,lr,gb_pc
	mov r0,r0,lsr#1			@units left in it
	cmp r12,r0
	movhi r12,r0
	mov lr,gb_hl,lsl#4		@and up to the end of HL's 4 KB (its memory is looked up
	rsb lr,lr,#0			@again there)
	movs lr,lr,lsr#20
	cmpne r12,lr
	movhi r12,lr
	mov r0,gb_hl,lsr#28		@from ROM or work RAM
	cmp r0,#8
	subhs r0,r0,#0x0C
	cmphs r0,#2
	bhs 8f
	and r2,r1,#0x3F
	tst r1,#0x80			@BCPS counts: up to the last colour (it wraps there)
	rsbne lr,r2,#64
	cmpne r12,lr
	movhi r12,lr
	mov r0,#0			@(one unit or more done at once: d1h_put keeps the handlers in)
	strb_ r0,pr_age
	ldr_ r0,pr_credit		@credit: its units, less the six that the way here costs
	add r0,r0,r12
	sub r0,r0,#6
	str_ r0,pr_credit
	ldr r0,=gbc_palette
	add r0,r0,r2
	tst r1,#0x80
	addne r2,r1,r12
	bicne r2,r2,#0x40
	strneb_ r2,BCPS_index
	and r2,gb_hl,#0xF0000000
	adr_ lr,memmap_tbl
	ldr r2,[lr,r2,lsr#26]
	add lr,r2,gb_hl,lsr#16		@the bytes
	add gb_hl,gb_hl,r12,lsl#16
	add gb_pc,gb_pc,r12,lsl#1
	sub cycles,cycles,r12,lsl#8	@16 cycles a unit; this instruction's 8 come with the fetch
	sub r2,r12,#1
	ldrb gb_a,[lr,r2]
	mov gb_a,gb_a,lsl#24
	tst r1,#0x100
	bne 9f				@(ignored)
	tst r1,#0x80
	moveq r1,gb_a,lsr#24		@BCPS stays: one colour byte gets them all, the last one is left
	streqb r1,[r0]
	beq 9f
	mov r1,lr
	mov r2,r12
	mov lr,pc
	ldr pc,=bytecopy
9:	fetch 8
8:	@nothing to do at once. The way through here is ROM code, some 590 cycles: what six units
	@cost the usual way (94 each; measured: runs of 32 behind a STAT wait come in pieces of 4, 1,
	@4, 10, 12, 10, 4, 10 units and gain 220 cycles each). pr_credit keeps the account: units
	@done at once put themselves up, less those six; a write that comes here for nothing takes
	@three, and one with a single unit behind it two (7: it and the unit's own write, which looks
	@for a unit behind it as well). Puzzle Bobble Millennium has a counted loop of two units, 32
	@passes in every VBlank, and its runs of 32 in the picture: the handlers stay. The Lion King
	@- Simba's Mighty Adventure has only loops of two, from RAM (+31 % with every one "at once"):
	@no credit left, the handlers do not pay, they go out for a second (d1h_put, pr_age from 193
	@on) and come back with credit for 128. d1h_put keeps no more than 1020 from one frame to the
	@next: a few frames that do not pay (the selftest's, with a line's 16 units in pieces of 6
	@and 8) do not put them out
	ldr_ r0,pr_credit
	subs r0,r0,#3
	b 0f
pr_ram:	ldr_ r0,pr_credit		@(a short run in RAM, counted for nothing: six)
	subs r0,r0,#6
	b 0f
7:	ldr_ r0,pr_credit
	subs r0,r0,#2
0:	str_ r0,pr_credit
	bpl 9b
	ldr r0,=_02
	str r0,[globalptr,#0x02*4]
	ldr r0,=_12
	str r0,[globalptr,#0x12*4]
	ldr r0,=_E2
	str r0,[globalptr,#0xE2*4]
	mov r0,#193
	strb_ r0,pr_age
	mov r0,#128
	str_ r0,pr_credit
	b 9b
5:	@gb_pc: behind a write to BCPD that a unit follows, in no run known. -> lr = the run's end; the
	@run is kept as the first of the four, from its first unit on, if this is ROM (the cart, or
	@bank 0's copy in VRAM: RAM code can change)
	ldrb r2,[gb_pc,#-1]
	mov lr,gb_pc
0:	ldrb r0,[lr]
	cmp r0,#0x2A
	ldreqb r0,[lr,#1]
	cmpeq r0,r2
	addeq lr,lr,#2
	beq 0b
	cmp gb_pc,#0x06000000
	bhs 1f
	sub r0,lr,gb_pc			@RAM code is counted every time, which costs half of what its
	cmp r0,#16			@units gain (pr_credit: NBA Hoopz, a run of 32 in RAM, +3.4 %
	blo pr_ram			@with all of it put up): eight units or more
	ldr_ r2,pr_credit
	sub r2,r2,r0,lsr#2
	str_ r2,pr_credit
	b 3b
1:	stmfd sp!,{r1,r3}
	mov r3,gb_pc
0:	ldrb r0,[r3,#-2]
	ldrb r1,[r3,#-1]
	cmp r0,#0x2A
	cmpeq r1,r2
	subeq r3,r3,#2
	beq 0b
	adrl_ r2,pr_from
	ldmia r2,{r0,r1}
	stmia r2!,{r3,lr}
	.rept 3
	ldmia r2,{r3}
	str r0,[r2],#4
	ldr r0,[r2]
	str r1,[r2],#4
	mov r1,r0
	mov r0,r3
	.endr
	ldmfd sp!,{r1,r3}
	b 3b
	.ltorg
	.popsection
@FF69_W	;BCPD - BG Color Palette Data
@	ldrb r1,BCPS_index
@	and r2,r1,#0x3F
@	ldr addy,=gbc_palette
@	add addy,addy,r2
@	ldrb r2,[addy]
@	strb r0,[addy]
@	tst r1,#0x80
@	addne r1,r1,#1
@	strneb r1,BCPS_index
@	and r1,r1,#0x3E
@in_ff69
@	cmp r2,r0
@	bxeq lr
@store_palette
@	ldr addy,=gbc_palette
@	ldr r0,scanline
@	add r0,r0,#8
@	orr r0,r0,r1,lsl#8
@	ldrh r2,[addy,r1]
@	orr r0,r0,r2,lsl#16
@	ldr addy,=palrptr
@	ldr r1,[addy],#4
@	ldr r2,[addy]
@	cmp r1,r2
@	ldr r1,=palbuff
@	str r0,[r1,r2]
@	add r2,r2,#4
@	bic r2,r2,#0x200
@	str r2,[addy]
@	bxne lr
@	ldr r1,=REG_BASE+REG_DISPSTAT
@	ldrh r2,[r1]
@	bic r2,r2,#0xFF00
@	and r0,r0,#0xFF
@	orr r2,r2,r0,lsl#8
@	strh r2,[r1]
@	bx lr
FF6B_W:	@OCPD - OBJ Color Palette Data
	ldrb_ r1,OCPS_index
	and r2,r1,#0x3F
	ldr addy,=gbc_palette+64
	strb r0,[addy,r2]
	tst r1,#0x80
	addne r1,r1,#1
    @ Minucce's tweaks
    andne r1, r1, #0x3F
    orrne r1,r1,#0x80
    
	strneb_ r1,OCPS_index
	bx lr
	.pushsection .text
opl_ocps:	@FF6A_W at lines 0-143: r0 = OCPS (kept), r1,r2,addy = ?. Games give an OBJ palette other
	@colours during the lines: Halloween Racer at line 53 (the racers) and back at line 140 (the
	@numbers, pumpkins and the skull at the top); Test Drive Le Mans on every other line of its
	@instruments; Suzuki Alstare for each row of its start lights. With one set a frame, the one
	@of line 75, those sprites had the wrong colours. Each OCPS write in the lines makes an entry:
	@the line, the palette selected and its colours before the game writes new ones. At line 75
	@opl_frame_end makes a row per palette that says for each line which entry's colours it has
	@(or the current ones); opl_sprites gives each sprite the colours of its middle line, in a GBA
	@OBJ palette from 8 on (eight at a time)
	ldr r12,=oaml0_on		@not for a game that writes OCPS in the lines and gains nothing
	ldrb r1,[r12]			@(gamespecific.s hack_noopl): FF6A_W leaves this out from now on
	tst r1,#4
	ldrne r1,=io_write_tbl
	ldrne r2,=FF6A_W_plain
	strne r2,[r1,#0x6A*4]
	bne 9f
	tst cycles,#CYC_LCD_ENABLED
	ldrneb_ r1,gbcmode
	cmpne r1,#0
	beq 9f
	ldrb_ r1,scanline
	ldr_ r2,scanline_oam_position
	cmp cycles,r2
	addmi r1,r1,#1			@(in HBlank: for the next line)
	cmp r1,#144
	bhs 9f
	cmp r1,#75
	subhs r1,r1,#75
	addlo r1,r1,#79			@key
	ldr r12,=opl_state
	ldrb r2,[r12,#OPL_N]
	cmp r2,#OPL_MAXN
	bhs 9f
	stmfd sp!,{r3,r4}
	and r3,r0,#0x38
	mov r3,r3,lsr#3
	cmp r2,#0			@the same palette on the same line again: one entry
	beq 1f
	add r4,r12,#OPL_KEY-1
	ldrb r4,[r4,r2]
	cmp r4,r1
	bne 1f
	add r4,r12,#OPL_P-1
	ldrb r4,[r4,r2]
	cmp r4,r3
	beq 8f
1:	add r4,r12,#OPL_KEY
	strb r1,[r4,r2]
	add r4,r12,#OPL_P
	strb r3,[r4,r2]
	orr r1,r1,r3,lsl#8
	ldr r4,[r12,#OPL_RSUM]
	add r4,r4,r1
	ldr r1,=gbc_palette+64
	add r1,r1,r3,lsl#3
	ldmia r1,{r1,r3}
	eor r4,r4,r1
	add r4,r4,r3,ror#7
	mov r4,r4,ror#5
	str r4,[r12,#OPL_RSUM]
	add r4,r12,#OPL_COL
	add r4,r4,r2,lsl#3
	stmia r4,{r1,r3}
	add r2,r2,#1
	strb r2,[r12,#OPL_N]
8:	ldmfd sp!,{r3,r4}
9:	strb_ r0,OCPS_index
	bx lr

opl_frame_end:	@copy_gbc_palette, OCPS having been written in this round's lines or rows being on
	@screen. r0-r2 = ?
	stmfd sp!,{r3-r9,r12,lr}
	ldr r12,=opl_state
	ldrb r0,[r12,#OPL_OFF]
	cmp r0,#0
	beq 1f
	subs r0,r0,#1			@off: back on when the frames are over
	strb r0,[r12,#OPL_OFF]
	ldreq r1,=io_write_tbl
	ldreq r2,=FF6A_W
	streq r2,[r1,#0x6A*4]
	ldmfd sp!,{r3-r9,r12,pc}
1:	ldrb r8,[r12,#OPL_N]
	ldr r0,[r12,#OPL_RSUM]
	mov r1,#0
	str r1,[r12,#OPL_RSUM]
	strb r1,[r12,#OPL_N]
	cmp r8,#OPL_MAXN		@(save code may have run over the state)
	movhi r8,#OPL_MAXN
	cmp r8,#0
	streqb r8,[r12,#OPL_SN]		@none: one set again
	streqb r8,[r12,#OPL_MASK]
	beq 0f
	add r0,r0,r8			@the same entries and current colours as the rows were made
	ldr r5,=gbc_palette+64		@from (a checksum): nothing to do
	mov r4,#16
1:	ldr r1,[r5],#4
	eor r0,r0,r1
	mov r0,r0,ror#3
	subs r4,r4,#1
	bne 1b
	ldrb r2,[r12,#OPL_SN]
	cmp r2,#0
	beq 1f
	ldr r1,[r12,#OPL_SUM]
	cmp r0,r1
	beq 9f
1:	str r0,[r12,#OPL_SUM]
	mov r0,#0			@per palette: the key its last entry ended at
	str r0,[sp,#-4]!
	str r0,[sp,#-4]!
	@A palette gets a row only if it has its first colours of the round again at the round's
	@end: the game does this every frame (Halloween Racer, Le Mans, Suzuki's lights). Colours
	@loaded or faded once during the lines differ at the end (Croc 2's title fades in with OCPS
	@written at lines 26-85, Asterix - Search for Dogmatix at 69-75): rows of such a round showed
	@the next frame's sprites a fade step late (Croc 2's "PUSH START" came ten frames late).
	@Or if it has the colours of the round's end before: Chiki Chiki Machine Mou Race writes a
	@colour of OBJ palette 5 in the vblank too, which makes no entry, so the colours before its
	@first entry (line 0) are never those of line 75; its driver's picture was grey, the colours
	@of line 52 on. A fade changes the colours at the round's end, so its rounds get no rows
	@as before. r9 = the palettes that do not (bit 8: one differs from the round before; then
	@the next round makes the rows again, with the same entries too)
	mov r9,#0
	mov r3,#0			@(palettes seen)
	mov r4,#0
2:	add r5,r12,#OPL_P
	ldrb r6,[r5,r4]
	mov r0,#1
	mov r0,r0,lsl r6
	tst r3,r0
	bne 3f
	orr r3,r3,r0
	add r5,r12,#OPL_COL
	add r5,r5,r4,lsl#3
	ldmia r5,{r1,r2}
	ldr r5,=gbc_palette+64
	add r5,r5,r6,lsl#3
	ldmia r5,{r5,lr}
	cmp r1,r5
	cmpeq r2,lr
	moveq r1,#0
	movne r1,#1			@(not its first colours)
	add r2,r12,#OPL_PREV & 0xFF00
	add r2,r2,#OPL_PREV & 0xFF
	add r2,r2,r6,lsl#3
	ldmia r2,{r2,r7}
	cmp r2,r5
	cmpeq r7,lr
	orrne r9,r9,#0x100
	cmpne r1,#0
	orrne r9,r9,r0
3:	add r4,r4,#1
	cmp r4,r8
	blt 2b
	ldr r5,=gbc_palette+64		@this round's end, for the next
	add r2,r12,#OPL_PREV & 0xFF00
	add r2,r2,#OPL_PREV & 0xFF
	mov r4,#16
2:	ldr r1,[r5],#4
	str r1,[r2],#4
	subs r4,r4,#1
	bne 2b
	tst r9,#0x100
	ldrne r0,[r12,#OPL_SUM]
	mvnne r0,r0
	strne r0,[r12,#OPL_SUM]
	mov r7,#0			@palettes with a row
	mov r4,#0
2:	add r5,r12,#OPL_P
	ldrb r6,[r5,r4]
	add r5,r12,#OPL_COL
	add r5,r5,r4,lsl#3
	ldmia r5,{r1,r2}		@the colours up to this entry's line
	add r5,r12,#OPL_SCOL
	add r5,r5,r4,lsl#3
	stmia r5,{r1,r2}
	ldr r5,=gbc_palette+64
	add r5,r5,r6,lsl#3
	ldmia r5,{r0,lr}
	add r3,r4,#1
	cmp r0,r1			@(the current ones: 0)
	cmpeq lr,r2
	moveq r3,#0
	mov r0,#1
	tst r9,r0,lsl r6		@(not back to its first colours: the current ones on every line)
	movne r3,#0
	cmp r3,#0
	orrne r7,r7,r0,lsl r6
	add r5,r12,#OPL_KEY
	ldrb r1,[r5,r4]
	ldrb r0,[sp,r6]
	strb r1,[sp,r6]
	add r5,r12,#OPL_ROWS
	add r2,r6,r6,lsl#3
	add r5,r5,r2,lsl#4
	bl opl_fill
	add r4,r4,#1
	cmp r4,r8
	blt 2b
	mov r6,#0			@from a palette's last entry to the round's end: the current ones
6:	mov r0,#1
	tst r7,r0,lsl r6
	beq 7f
	ldrb r0,[sp,r6]
	mov r1,#154
	mov r3,#0
	add r5,r12,#OPL_ROWS
	add r2,r6,r6,lsl#3
	add r5,r5,r2,lsl#4
	bl opl_fill
7:	add r6,r6,#1
	cmp r6,#8
	blt 6b
	add sp,sp,#8
	strb r7,[r12,#OPL_MASK]
	bl_long fs_hooked		@new rows: the palettes are given anew. In full screen, whose
	ldrb r0,[r12,#OPL_NEXT]		@bitmap holds them, they stay while there is room (the same
	orr r0,r0,#0x80			@colours get the same one again); a fade's colours of the frame
	orrne r0,r0,#0x40		@before would be the nearest ones else (Driver, Croc 2)
	bne 1f
	and r1,r0,#0x0F
	cmp r1,#8
	orrhs r0,r0,#0x40
1:	strb r0,[r12,#OPL_NEXT]
	mov r0,#1
	strb r0,[r12,#OPL_SN]
9:	ldrb r0,[r12,#OPL_MASK]		@nothing but the current colours?
	ldrb r1,[r12,#OPL_QUIET]
	cmp r0,#0
	addeq r1,r1,#1
	movne r1,#0
	cmp r1,#4
	blo 1f
	mov r1,#0
	strb r1,[r12,#OPL_SN]
	mov r0,#64
	strb r0,[r12,#OPL_OFF]
	ldr r0,=io_write_tbl
	ldr r2,=FF6A_W_plain
	str r2,[r0,#0x6A*4]
1:	strb r1,[r12,#OPL_QUIET]
0:	bl_long fs_opl_patch		@full screen: its sprites as well, or no more (ne: not that mode)
	ldrne_ r0,frame
	tstne r0,#63
	bne 1f
	bl_long fs_hooked
	ldrneb r0,[r12,#OPL_NEXT]
	orrne r0,r0,#0xC0
	strneb r0,[r12,#OPL_NEXT]
1:	ldmfd sp!,{r3-r9,r12,pc}
opl_newslots:	@OPL_NEXT's bit 6 or 7 is set: no entry has a palette (and with bit 6 no palette
	@is taken); the sprite lists are made again. r12 = opl_state. r0,r1,r5 = ?
	ldrb r0,[r12,#OPL_NEXT]
	tst r0,#0x40
	and r0,r0,#0x0F
	movne r0,#0
	strb r0,[r12,#OPL_NEXT]
	mov r0,#0
	add r1,r12,#OPL_SLOT
	mov r5,#13
0:	str r0,[r1],#4
	subs r5,r5,#1
	bne 0b
	mvn r0,#0
	str r0,[r12,#OPL_CF]
	str r0,[r12,#OPL_CF+4]
	bx lr
opl_fill:	@r5 = a palette's row, r3 = what its lines with keys r0 to r1-1 get. r0,r2 = ?
	stmfd sp!,{r1,lr}
	cmp r1,#69			@keys 0-68: lines 75-143
	movhi r1,#69
	subs r2,r1,r0
	ble 2f
	add lr,r5,#75
	add lr,lr,r0
1:	strb r3,[lr],#1
	subs r2,r2,#1
	bne 1b
2:	ldmfd sp!,{r1,lr}
	cmp r0,#79			@keys 79-153: lines 0-74
	movlo r0,#79
	subs r2,r1,r0
	bxle lr
	add r0,r5,r0
	sub r0,r0,#79
1:	strb r3,[r0],#1
	subs r2,r2,#1
	bne 1b
	bx lr
opl_assign:	@opl_sprites: r1 = an entry + 1 that has no GBA palette yet. out: r0 = its palette (one
	@that has the same colours already, or the next; all eight taken: the one whose colours are
	@nearest, Le Mans' instruments need nine). r1,lr = ?
	stmfd sp!,{r2,r3,r5-r7,lr}
	add r5,r12,#OPL_SCOL-8
	add r5,r5,r1,lsl#3
	ldmia r5,{r6,r7}
	ldrb r3,[r12,#OPL_NEXT]
	and r3,r3,#0x0F
	add r5,r12,#OPL_VRAW
	mov r0,#0
1:	cmp r0,r3
	bhs 2f
	ldmia r5!,{r2,lr}
	cmp r2,r6
	cmpeq lr,r7
	addne r0,r0,#1
	bne 1b
	add r0,r0,#8
	b 3f
2:	cmp r3,#8
	blo 2f
	bl opl_near
	b 3f
2:	ldrb r0,[r12,#OPL_NEXT]
	add r0,r0,#1
	strb r0,[r12,#OPL_NEXT]
	add r5,r12,#OPL_VRAW
	add r5,r5,r3,lsl#3
	stmia r5,{r6,r7}
	add r5,r12,#OPL_GBA
	add r5,r5,r3,lsl#3
	stmia r5,{r6,r7}
	add r3,r3,#8
	stmfd sp!,{r1,r3}
	bl opl_conv
	ldmfd sp!,{r1,r3}
	mov r0,r3
3:	add r2,r12,#OPL_SLOT
	strb r0,[r2,r1]
	ldmfd sp!,{r2,r3,r5-r7,pc}
	.macro opl_cmp a, b, sh
	mov r1,\a,lsr#\sh
	and r1,r1,#31
	mov lr,\b,lsr#\sh
	and lr,lr,#31
	subs r1,r1,lr
	rsbmi r1,r1,#0
	add r0,r0,r1
	.endm
opl_near:	@opl_assign: r6,r7 = 4 colours. out: r0 = the GBA palette of the eight (OPL_VRAW) that
	@differs least from them (sum over red, green and blue). r2,r3,r5 = ?
	stmfd sp!,{r1,r4,r8,r9,lr}
	add r5,r12,#OPL_VRAW
	mov r9,#0x10000
	mov r8,#0
	mov r4,#0
1:	ldmia r5!,{r2,r3}
	mov r0,#0
	.irp sh,0,5,10,16,21,26
	opl_cmp r2,r6,\sh
	opl_cmp r3,r7,\sh
	.endr
	cmp r0,r9
	movlo r9,r0
	movlo r8,r4
	add r4,r4,#1
	cmp r4,#8
	blt 1b
	add r0,r8,#8
	ldmfd sp!,{r1,r4,r8,r9,pc}
opl_conv:	@r5 = 4 GBC colours (kept) -> as transfer_palette_ shows them: the GBC's LCD, gamma. r0-r2,r6,r7 = ?
	stmfd sp!,{r3,r4,r8,r9,lr}
	ldr r0,=colorcorrect
	ldrb r0,[r0]
	cmp r0,#0
	beq 2f
	mov r8,#4
	mov r4,r5
1:	ldrh r0,[r4]
	cc_colour r0, r1, r2, r3, r6
	strh r0,[r4],#2
	subs r8,r8,#1
	bne 1b
2:	ldrb_ r1,_gammavalue
	movs r1,r1
	beq 4f
	mov r4,r5
	mov r9,r5
	mov r8,#4
3:	bl_long gamma_convert_one	@[r5]+ -> [r4]+, gamma in r1
	subs r8,r8,#1
	bne 3b
	mov r5,r9
4:	ldmfd sp!,{r3,r4,r8,r9,pc}

opl_sprites:	@OAMfinish, behind dm_conv, OPL_MASK not 0: each sprite of a palette with a row gets the
	@colours its middle line has there, in a GBA OBJ palette from 8 on (attribute 2, bits 12-15);
	@those go to the GBA's palettes. r0-r3,r5-r7,r9,addy = ?
	ldr_ r9,gb_oam_buffer_screen
	mov r2,#AGB_OAM
	mov r3,#40
	mov r1,#0
opl_sprites_n:	@ob_show: r9 = GB OAM entries, r2 = their GBA ones, r3 = how many (not 0), r1 = 4
	@(their list; the OAM's: 0)
	str lr,[sp,#-4]!
	ldr r12,=opl_state
	add r6,r12,#OPL_CF
	add r6,r6,r1			@the list's frame, and its palettes
	add r7,r12,#OPL_CACHE
	add r7,r7,r1,lsl#3
	add r7,r7,r1,lsl#1
	ldrb r0,[r12,#OPL_NEXT]
	tst r0,#0xC0
	blne opl_newslots
	ldr r0,[r6]
	ldr_ r1,frame
	cmp r0,r1
	beq 5f				@the same GB frame as last time: its palettes again
	str r1,[r6]
	ldrb r5,[r12,#OPL_MASK]
	add r6,r12,#OPL_ROWS
	ldrb_ r0,lcdctrl0frame
	tst r0,#4
	moveq r0,#12			@Y - 16 + half the height
	movne r0,#8
	str r0,[sp,#-4]!
1:	ldr r0,[r9],#4
	mov r1,r0,lsr#24
	and r1,r1,#7
	mov lr,r5,lsr r1
	tst lr,#1
	moveq r0,#0
	beq 2f
	and r0,r0,#0xFF
	ldr lr,[sp]
	subs r0,r0,lr
	movmi r0,#0
	cmp r0,#143
	movhi r0,#143
	add r1,r1,r1,lsl#3
	add r1,r6,r1,lsl#4
	ldrb r1,[r1,r0]
	movs r0,r1
	beq 2f
	add lr,r12,#OPL_SLOT
	ldrb r0,[lr,r1]
	cmp r0,#0
	bleq opl_assign
	cmp r0,#0
	ldrneh r1,[r2,#4]
	bicne r1,r1,#0xF000
	orrne r1,r1,r0,lsl#12
	strneh r1,[r2,#4]
2:	strb r0,[r7],#1
	add r2,r2,#8
	subs r3,r3,#1
	bne 1b
	add sp,sp,#4
	b 6f
5:	ldrb r0,[r7],#1
	cmp r0,#0
	ldrneh r1,[r2,#4]
	bicne r1,r1,#0xF000
	orrne r1,r1,r0,lsl#12
	strneh r1,[r2,#4]
	add r2,r2,#8
	subs r3,r3,#1
	bne 5b
6:	ldrb r5,[r12,#OPL_NEXT]
	and r5,r5,#0x0F
	ldr r2,=PALETTE_BASE+0x200+8*32
	add r3,r12,#OPL_GBA
3:	subs r5,r5,#1
	ldmplia r3!,{r0,r1}
	stmplia r2,{r0,r1}
	addpl r2,r2,#32
	bpl 3b
	ldr pc,[sp],#4
	.ltorg
	.popsection
@FF6B_W	;OCPD - OBJ Color Palette Data
@	ldrb r1,OCPS_index
@	and r2,r1,#0x3F
@	ldr addy,=gbc_palette+64
@	add addy,addy,r2
@	ldrb r2,[addy]
@	strb r0,[addy]
@	tst r1,#0x80
@	addne r1,r1,#1
@	strneb r1,OCPS_index
@	and r1,r1,#0x3E
@	add r1,r1,#0x40
@	b in_ff69
@@	adr addy,agb_pal+256
@@	mov r1,r2,lsr#3
@@	mov r1,r1,lsl#5
@@	and r2,r2,#0x07
@@	add r2,r2,r1
@@	strb r0,[addy,r2]
@@	bx lr

	.pushsection .text		@rare: out of IWRAM
copyoam:
	stmfd sp!,{r0,r1,r2,addy,lr}
	ldr_ r1,gb_oam_buffer_writing
	ldr_ r0,gb_oam_buffer_screen
	mov r2,#160
	bl_long memcpy32
	ldmfd sp!,{r0,r1,r2,addy,pc}
	.ltorg
	.popsection

OAM_R:
	ldr pc,=OAM_R_rom		@in ROM: games rarely read OAM or echo RAM
OAM_W:
	cmp addy,#0xFE00
	bmi echo_W
	ldrb_ r1,gboamdirty
	tst r1,#0x80
	ldrne pc,=oam_refresh_W	@writing buffer is stale: refresh it first
OAM_W_fresh:
	mov r1,#2
	strb_ r1,gboamdirty
	ldr_ r1,gb_oam_buffer_writing
objl_learning:
	cmp r2,#0xA0		@do not write out of bounds. While learning per-line sprites (or
	strltb r0,[r1,r2]	@in band mode): ldr pc,objl_learn_lit (OBJL_LEARN_ON), which stores
	mov pc,lr
objl_learn_lit:	.word objl_learn_W
	.if objl_learn_lit - objl_learning - 12
	.error "OBJL_LEARN_ON loads the word 12 bytes after objl_learning"
	.endif

objl_scanline:	@scanline hook while tracking per-line sprites: the tracked sprites' OAM
	@for this line. r0-r2,r12 free
	ldrb_ r1,scanline
	cmp r1,#144
	bhs 0f
	ldr r12,objl_src
	cmp r12,#0
	beq default_scanlinehook	@not sampled (the frame started before tracking)
	ldr r2,=objl_state+OL_SAMP
	add r2,r2,r1,lsl#4
	ldmia r12,{r0,r1,r12}
	stmia r2,{r0,r1,r12}
	b default_scanlinehook
0:	cmp r1,#145
	ldrls pc,=objl_vblank_line	@lines 144-145 (ROM)
	b default_scanlinehook
objl_src:	.word 0			@OAM of the first tracked sprite, 0 = not sampled

	.thumb
	.thumb_func
objl_fast:	@Thumb, for objl_column: one sprite's entries for lines 1-143. in: r0=its line 1
	@sample, r1=its entry in row 9, r2=its line 0 sample, r3,r4=that line's entry, r5=end
	@of its samples. out: r8=nonzero if it changes between lines. r0-r7=?
	push {lr}
0:	ldr r6,[r0]
	add r0,#16
	sub r7,r6,r2
	beq 2f				@as the line above
	mov r8,r1
	cmp r7,#1
	bne 1f
	lsl r7,r3,#22			@Y one lower, and the entry above was shown and not
	lsr r7,r7,#22			@near the bottom: that entry one lower
	cmp r7,#150
	bhi 1f
	add r3,#1
	b 2f
1:	ldr r7,3f
	bl 4f				@objl_conv (ROM)
2:	mov r2,r6
	stmia r1!,{r3,r4}
	add r1,#TAB_ROW-8
	cmp r0,r5
	blo 0b
	pop {pc}
4:	bx r7
	.align 2
3:	.word objl_conv
	.arm
	.ltorg

.pushsection .text
OAM_R_rom:
	cmp addy,#0xFE00
	ldrmi pc,=echo_R
	ldrb_ r1,gboamdirty
	tst r1,#0x80			@after a buffer swap the latest OAM is on screen
	ldreq_ r1,gb_oam_buffer_writing
	ldrne_ r1,gb_oam_buffer_screen
	ldrb r0,[r1,r2]
	mov pc,lr

oam_refresh_W:
	stmfd sp!,{r0-r3,addy,lr}
	ldr_ r0,gb_oam_buffer_writing
	ldr_ r1,gb_oam_buffer_screen
	mov r2,#160
	bl_long memcpy32
	ldmfd sp!,{r0-r3,addy,lr}
	ldr pc,=OAM_W_fresh		@sets gboamdirty to 2, which clears the stale bit
	.ltorg
.popsection


@----------------------------------------------------------------------------
@no, you're not going in a READ_ONLY area!
fpstext: .ascii "FPS:    "
fpsenabled: .byte 0
fpschk:	.byte 0
	.byte 0
		.byte 0

@----------------------------------------------------------------------------

@gbc_palette:	.skip 128	@CGB $FF68-$FF6D???
@gbc_palette2:	.skip 128

@----------------------------------------------------------------------------

 .align
 .pool
 .text
 .align
 .pool
@----------------------------------------------------------------------------
FF42_R:@		SCY - Scroll Y
@----------------------------------------------------------------------------
	ldrb_ r0,scrollY
	mov pc,lr
@----------------------------------------------------------------------------
FF43_R:@		SCX - Scroll X
@----------------------------------------------------------------------------
	ldrb_ r0,scrollX
	mov pc,lr
@----------------------------------------------------------------------------
FF44_W:@		LCD Scanline
@----------------------------------------------------------------------------
	mov pc,lr
@----------------------------------------------------------------------------
FF47_R:@		BGP - BG Palette Data
@----------------------------------------------------------------------------
	ldrb_ r0,bgpalette
	mov pc,lr
@----------------------------------------------------------------------------
FF48_R:@		OBP0 - OBJ 0 Palette Data
@----------------------------------------------------------------------------
	ldrb_ r0,ob0palette
	mov pc,lr
@----------------------------------------------------------------------------
FF49_R:@		OBP1 - OBJ 1 Palette Data
@----------------------------------------------------------------------------
	ldrb_ r0,ob1palette
	mov pc,lr
@----------------------------------------------------------------------------
FF4A_R:@		WINY - Window Y
@----------------------------------------------------------------------------
	ldrb_ r0,windowY
	mov pc,lr
@----------------------------------------------------------------------------
FF4B_R:@		WINX - Window X
@----------------------------------------------------------------------------
	ldrb_ r0,windowX
	mov pc,lr
FF68_R:	@BCPS - BG Color Palette Specification
	ldrb_ r0,BCPS_index
	bx lr
FF69_R:	@BCPD - BG Color Palette Data
	ldrb_ r1,BCPS_index
	and r1,r1,#0x3F
	ldr r0,=gbc_palette
	ldrb r0,[r0,r1]
	bx lr
FF6A_R:	@OCPS - OBJ Color Palette Specification
	ldrb_ r0,OCPS_index
	bx lr
FF6B_R:	@OCPD - OBJ Color Palette Data
	ldrb_ r1,OCPS_index
	and r1,r1,#0x3F
	ldr r0,=gbc_palette+64
	ldrb r0,[r0,r1]
	bx lr
FF68_W:	@BCPS - BG Color Palette Specification
	strb_ r0,BCPS_index
	bx lr
FF6A_W:	@OCPS - OBJ Color Palette Specification
	ldrb_ r1,scanline
	cmp r1,#144
	ldrlo pc,=opl_ocps		@during the lines (ROM)
FF6A_W_plain:
	strb_ r0,OCPS_index
	bx lr

update_lcdhack:
	stmfd sp!,{r3,r4,r10,lr}
	ldr r10,=GLOBAL_PTR_BASE
	
	ldrb_ r0,lcdhack
	movs r0,r0
	adrne r1,hack_cycle_subtractions-4
	ldrne r4,[r1,r0,lsl#2]
	movne r0,#1
	
	
	adr r3,lcdhacks
	ldr r2,[r3,r0,lsl#2]!
	ldr r1,=FF44_R_ptr
	str r2,[r1]
	
	adrl_ r1,FF41_R_function
	ldr r2,[r3,#8]!
	str r2,[r1]
	strne r4,[r2]
	ldr r2,[r3,#8]!
	str r2,[r1,#4]
	strne r4,[r2]
	
	ldmfd sp!,{r3,r4,r10,lr}
	bx lr
hack_cycle_subtractions:
	sub cycles,cycles,#0*CYCLE
	sub cycles,cycles,#32*CYCLE
	sub cycles,cycles,#240*CYCLE
lcdhacks:
	.word FF44_R,FF44_R_hack
FF41_R_functions:
	.word FF41_R,FF41_R_hack
	.word FF41_R_vblank,FF41_R_vblank_hack




 .section .iwram.end.101, "ax", %progbits

FPSValue:
	.word 0
AGBinput:		@this label here for main.c to use
	.word 0 @AGBjoypad (why is this in lcd.s again?  um.. i forgot)
EMUinput:	.word 0 @XGBjoypad (this is what GB sees)

lcdstate:
	.byte 0 @lcdctrl  ff40
_lcdstat_save:
	.byte 0 @lcdstat_save
_scrollX:
	.byte 0 @scrollX
_scrollY:
	.byte 0 @scrollY
	
_scanline:
g_scanline:	.byte 0 @scanline
_lcdyc:
	.byte 0 @lcdyc
_dma_blocks_total:	.byte 0 @[unused] dma start address
_bgpalette:
	.byte 0 @bgpalette
_ob0palette:
	.byte 0 @ob0palette
_ob1palette:
	.byte 0 @ob1palette
_windowX:
	.byte 0 @windowX
_windowY:
	.byte 0 @windowY
_BCPS_index:	
	.byte 0 @BCPS_index  ;actually ff68
_doublespeed:
	.byte 0 @doublespeed
_OCPS_index:
	.byte 0 @OCPS_index  ;actually ff6a
_vrambank:
	.byte 0 @vrambank

_dma_src:	.word 0 @dma_src, dma_dest
_dma_dest = _dma_src + 2
@@end of lcdstate

_dirty_tile_bits:	.word DIRTY_TILE_BITS
_gb_oam_buffer_alt:	.word GBOAMBUFF3		@secondary OAM buffer for games which writre
@_dirty_rows:	.word DIRTY_ROWS		@dirty_rows

@_dirty_tiles:	.word DIRTY_TILES		@dirty_tiles
@_dirty_rows:	.word DIRTY_ROWS		@dirty_rows

_bigbuffer:
	.word 0 @bigbuffer
_bg01cnt:
	.word 0 @bg01cnt
_bg23cnt:
	.word 0 @bg23cnt
_xyscroll:
	.word 0 @xyscroll
_xyscroll2:
	.word 0 @xyscroll2
_dispcntdata:
	.word 0 @dispcntdata
_windata:
	.word 0 @windata
_dispcntaddr:
	.word 0 @dispcntaddr
_windowyscroll:
	.word 0 @windowyscroll
_buffer_lastscanline:
	.word 0 @buffer_lastscanline
_lcdctrl0midframe:
	.byte 0 @lcdctrl0midframe
_lcdctrl0frame:
lcdctrl0frame_:
	.byte 0 @lcdctrl0frame
_rendermode:
	.byte 0 @rendermode
ui_border_visible:	.byte 0 @_ui_border_visible

sgb_palette_number: .byte 0 @_sgb_palette_number
gammavalue:	.byte 0 @_gammavalue
darkness:	.byte 0 @_darkness
_dma_blocks_remaining:	.byte 0


_ui_border_cnt_bic:
	.word 0 @ui_border_cnt_bic
_ui_border_cnt_orr:
	.word 0 @ui_border_cnt_orr
_ui_border_scroll2:
	.word 0 @ui_border_scroll2
_ui_border_scroll3:
	.word 0 @ui_border_scroll3
ui_x:	.word 0 @_ui_x
ui_y_real:	.word 0 @_ui_y
ui_border_request:	.word 0 @_ui_border_request # 4
ui_border_screen:	.word 0 @_ui_border_screen # 4
ui_border_buffer:	.word 0 @_ui_border_buffer # 4

_dispcntbase:
	.word DISPCNTBUFF		@dispcntbase
_dispcntbase2:
	.word DISPCNTBUFF2		@dispcntbase2
_bigbufferbase:
	.word BG0CNT_SCROLL_BUFF	@bigbufferbase
_bigbufferbase2:
	.word BG0CNT_SCROLL_BUFF2	@bigbufferbase2

_gboamdirty:
	.byte 0				@gboamdirty
_consume_dirty:
	.byte 0				@consume_dirty
_consume_buffer:
	.byte 0				@consume_buffer
_vblank_happened:
	.byte 0				@vblank_happened

_gb_oam_buffer_screen:	.word GBOAMBUFF1		@finished OAM buffer for the screen
_gb_oam_buffer_writing:	.word GBOAMBUFF2		@OAM buffer we are writing to

palettebank:	.word 1			@_palettebank
	.word 0 @unused, was bg_cache_cursor
	.word 0 @unused, was bg_cache_base
	.word 0 @unused, was bg_cache_limit

	.byte 0 @unused, was bg_cache_full
_bg_cache_updateok:
	.byte 0 @bg_cache_updateok
_lcdhack:
g_lcdhack:	.byte 0	@lcdhack
_dmamode:	.byte 0	@dmamode

 .section .iwram.end.106, "ax", %progbits
	.word FF41_R 	@FF41_R_function
	.word FF41_R_vblank @FF41_R_vblank_function
_vram_packet_dest:	
	.word 0			@vram_packet_dest
_vram_packet_source:
	.word 0			@vram_packet_src

_FF41_PC: 			.word 0		@the polling loop of the last STAT read (FF41_R_look_at_top_3)
_FF41_handler:		.word 0
_FF41_PC_2:			.word 0		@the one added before it
_FF41_handler_2:	.word 0
	.global _speedhack_pc2
	.global _irq_pc
_speedhack_pc2:		.word 0		@the wait loop found before speedhack_pc's (gbz80.s install_speedhack)
_irq_pc:			.word 0		@PC at which the last interrupt was taken (timeout.s doIRQ), for quickhackfinder
	.word 0,0			@FF41_PC_4, FF41_handler_4: the third LY polling place (FF44_analyze_code)
_speedhack_uses:
	.word 0				@(unused)
	.word 0				@speedhack_uses2: times the second hack ended a line since quickhack_frame
	.word -1			@speedhack_pattern2: the second's loop for the second chance (gbz80.s)
_FF41_handler_6:	.word 0		@unused (the last of the list of 6 before FF41_CACHE)

_FF44_PC:
	.word 0
_FF44_handler:
	.word 0
_FF44_PC_2:
	.word 0
_FF44_handler_2:
	.word 0
	.word 0,0			@pr_from, pr_to
	.space 24			@pr_more
g_pr_flags:
	.byte 0				@pr_flags
	.byte 0				@pr_age
	.byte 0,0
	.word delay_apply1,delay_apply2	@hack_vec1, hack_vec2
	.word 128			@pr_credit



@...update load/savestate if you move things around in here
@----------------------------------------------------------------------------
	@.end

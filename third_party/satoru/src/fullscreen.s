@ Modified in this repository; see Git history for details.
@----------------------------------------------------------------------------
@Screen: Full. The GB screen fills the GBA's 240x160: each GB line is drawn in software
@(BG, window, sprites) into a 160x144 8-bit bitmap (GBA mode 4, page 0 at 0x06000000, 240 bytes a
@row, the picture from column 8), which BG2's affine scaling stretches to 240x160 at no cost.
@Expensive: only some games keep full speed (the menu says so when it is switched on).
@
@ - State and tile buffers in free VRAM (FS_STATE): EWRAM costs 6-9 cycles a word here.
@ - A frame is recorded, then drawn at once: full_line_hook (IWRAM), the scanline hook of a frame
@   to draw, notes at the start of each line the registers the game left it (FS_LNEW) if they are
@   not those the line was drawn with (FS_LREG). At line 144, after Satoru has waited for the
@   GBA's vblank, fs_burst sets the palettes and draws the lines noted straight into the bitmap,
@   top first: it stays ahead of the display while a frame takes less than about 280,000 cycles
@   to draw (no tearing). A frame drawn while the game is behind real time starts anywhere and
@   can tear once.
@ - That draws with the tiles and maps of line 144. A game that writes them during the lines
@   (Moorhuhn 2 moves its intro's words by rewriting their tiles ahead of the display) gets its
@   lines drawn as they start instead, as long as it does so and 8 frames more (FS_SYNC): into
@   a back buffer in EWRAM (FS_BK0/FS_BK1), which full_vblank copies to the bitmap with the
@   frame's palettes; no frame is started while one waits there. The frame in which the writes
@   are first seen is not drawn.
@ - Sprites are drawn onto a line after its BG and window. When only the OAM changes, a line
@   with sprites is taken back from a copy without them (back buffer, FS_BK0/FS_BK1) and gets
@   its sprites again; the BG is not drawn again (fs_burst). The copy is made when sprites
@   come onto a line whose BG is not new; a line that gets a new BG and sprites has none,
@   and gets its BG once more the first time only its sprites change.
@ - The OAM is the one of line 0, or of the line after a sprite DMA during the lines that
@   starts a band (ob_dma; 3 a frame: fs_oamsnap. Moorhuhn 2: lines 14, 82, 127).
@   OAM written by the CPU during the lines (objl_band) makes a band too: from its line on
@   the frame's last OAM (fs_line144; NBA Jam 2001's players).
@ - Colours: pixel = 128 + palette*16 + c in GBA BG palette RAM, whose banks 8-15 hold the GB BG
@   palettes 0-7 (transfer_palette). fs_present copies OBJ palette p to entries 4-7 of bank 8+p
@   (sprites: +4) and the BG colours to entries 8-11 (CGB BG tiles with the priority bit: +8, so
@   sprites can tell them apart).
@ - Tiles and maps written draw again only the lines that show them: those whose BG or window
@   map row has a cell written or holds a tile written (fs_rowdirty, at line 0).
@ - Frames drawn: every 2nd one (30 a second) while the game keeps up, every 4th while it is
@   behind (fs_line0). A frame that is not drawn, or has nothing new (no register
@   write since the last one checked, same tiles, maps, OAM and palettes at line 0), costs
@   nothing but fs_idle_hook's test for line 0.
@ - A palette change alone draws no line: the bitmap holds palette entries (fs_present).
@ - Not shown: DMG BGP changes within a frame (the frame's palettes), more than two CGB BG
@   palette sets a frame without per-line palettes (lines after the first change use the
@   second), OBJ palette changes within a frame, changes within a line.
@ - The mode is on while scanlinehook is full_line_hook or fs_idle_hook (fs_hooked; a game reset
@   sets the default one; the next vblank sets it up again).
@ - The tile cache (GBA tiles and maps) is not kept up while the mode is on: its VRAM holds the
@   bitmap and this code (.vramfs, copied by full_enter). full_leave (menu) rebuilds it like a
@   state load does.
@----------------------------------------------------------------------------

	.if RESIZABLE
	.error "fullscreen.s assumes fixed XGB_VRAM"
	.endif

 FS_STATE	= 0x0600BFC4	@VRAM (word access only; free while the mode is on): state, buffers,
				@after this code (.vramfs) and up to $0600C200
 FS_N		= 0		@line being drawn
 FS_LCDC	= 4
 FS_FLAGS	= 8		@bit 0 CGB, bit 1 SGB, bit 4 tiles 8800-97FF
 FS_SCX		= 12
 FS_WINLINE	= 16		@window's own line counter
 FS_WX0		= 20		@window's first column (-7..159)
 FS_DST		= 24		@the line in the bitmap (column 8)
 FS_SEL		= 28		@sprites on the line: OAM offsets, 10 words
 FS_SKIP	= 68		@this frame is not drawn
 FS_EVN		= 100		@fs_tilesnow: times this frame the lines were marked during it
 FS_TEV		= 120		@tiles were written before a VRAM bank switch (fs_w4f) since the
				@last line
 FS_EVP		= 128		@frames to go in which tiles written during the lines have every
				@line after them drawn: the game writes them too often to mark
 FS_TBURST	= 72		@tiles were written at the last line: fs_tilesnow marks at the
				@first line without (not at 132: the window's tiles overwrite the
				@word before FS_WINBUF)
 FS_EVSYNC	= 0x40000000	@FS_EVT: lines are drawn as they start (FS_SYNC), fs_rec_slow
				@looks at the maps before each (set at line 0 and by itself)
 FS_VBL		= 76		@GBA vblanks (full_vblank)
 FS_BASE	= 80		@GBA vblanks - GB frames when the game last kept up
 FS_SKIPS	= 84		@frames not drawn in a row
 FS_FINE	= 88		@fs_call_tiles: first byte of the first tile (fine scroll, 0-7)
 FS_FORCE	= 92		@nonzero: draw every frame (tests: tools/gbtest)
 FS_DFRAME	= 96		@GB frame the decision was made for (line 0 can come twice)
 FS_PAL0	= 328		@CGB BG palettes at line 0 (64 bytes)
 FS_NREC	= 456		@per-line palettes (fs_palrec): entries recorded for the frame drawn
 FS_NSHOW	= 460		@entries of the frame shown (0: one palette set; bit 31: a frame without
				@palette writes was not drawn, fs_line144)
 FS_HCUR	= 464		@fs_hblank: the next entry to write
 FS_RECP	= 468		@fs_palrec: end of the entries recorded (FS_PAL1: the palettes
				@as of the last entry)
 FS_RECB	= 472		@buffer recorded into
 FS_SHOWB	= 476		@buffer on screen (FS_NSHOW > 1)
 FS_SNAPL	= 480		@line (scanline, +1 in HBlank) of the last BG palette write (fs_ff69,
				@fs_ff47); FS_PAL0: the palettes before its first write
 FS_PAL1	= 392		@and at their first change in the frame (lines from there on use
				@GBA palette banks 0-7 for the BG: a status bar with its own colours)
 FS_WINBUF	= FS_STATE + 136	@window tiles (192 bytes; fs_tiles_line writes up to 8 bytes before them)

 FS_ROW		= 240		@bitmap row length
 FS_LPSIZE	= 68		@per-line palette entry, at most: GB line, mask of the palettes
				@changed, its size, the GBA line showing the GB line first
				@(ceil(g*256/231), BG2PD), then those palettes (8 bytes each;
				@entry 0: all 8). Word access only (VRAM)
 FS_LPBUF	= 0x06014200	@2 buffers of entries (FS_RECB records, FS_SHOWB is on screen),
 FS_LPBYTES	= 0x1C00	@GBA sprite tiles past the GB ROM bank 0 copy (cache.c bank_1):
				@unused in this mode (software sprites), rebuilt by full_leave.
				@A buffer ends with an entry at GBA line $FF
 FS_LNEW	= FS_LPBUF + 2*FS_LPBYTES	@per line: the registers to draw it with (2 words:
				@LCDC, SCX, SCY, WX; WY, bit 8 the window is on the line, bit 9
				@the BG palettes' second set, bits 10-11 the OAM, from bit 12
				@the frame: FS_STAMP), noted by full_line_hook
 FS_OAMS2	= FS_LNEW + 1152	@the OAM after the frame's second and third sprite DMA
 FS_OAMS3	= FS_OAMS2 + 160
 FS_DTILES	= FS_OAMS3 + 160	@fs_rowdirty: the tiles written, by tile number (32 bytes)
 FS_PAR		= FS_DTILES + 32	@fs_parity: GB frame in which line 144 last saw tiles or maps written
				@during the lines, for even frames and for odd ones (2 words)
 FS_PPREF	= 8		@nonzero: only frames of this kind are checked (2 | frame & 1)
 FS_PWIN	= 12		@frames for which the other kind counts as written during too
 FS_PTRY	= 16		@the next frame noted is the first of the kind preferred
 FS_PWIN2	= 20		@the same, doubled by a kind preferred that lasted less than 64 frames
 FS_PFLIP	= 24		@GB frame in which the kind preferred was chosen
	.if FS_PAR + 28 > 0x06018000
	.error "full screen tables past VRAM"
	.endif
 FS_BASECHG	= 108		@tiles, maps, OAM or palettes changed since the last frame checked
				@(fs_basecheck, line 0): else lines with the same registers
				@as drawn are kept
 FS_DRAWN	= 112		@a line of this frame was drawn
 FS_VCHG	= 116		@tiles changed (flush_recent_tiles, lcd.s)
 FS_STALE	= 484		@the bitmap is from before the game's LCD went off: white until
				@a new frame is ready (Zelda DX: the title, between its white frames)
 FS_SMH		= 488		@sprite height FS_SMASK was built for, | line of the last DMA << 8
 FS_REGW	= 492		@LCDC, SCX, SCY, WX or WY changed (fs_w40..) since line 0 of the last
				@frame checked: with FS_BASECHG clear, a frame has nothing to draw
 FS_PALW	= 496		@a BG palette was written (fs_ff69, fs_ff47) since the last line
				@recorded with the palettes as they are
 FS_RA		= 500		@fs_render: the line's registers (its FS_LNEW words)
 FS_RB		= 504
 FS_STAMP	= 508		@frame being recorded << 12 | its OAM so far << 10
 FS_WINREC	= 512		@full_line_hook: the window's line counter << 16, | bit 9 after
				@the BG palettes' first change in the frame (no per-line palettes)
 FS_ANY		= 516		@a line of the frame was noted: fs_burst draws
 FS_EVT		= 520		@fs_rec_slow has work at the next line (FS_PALW, FS_DMAW)
 FS_DMAW	= 524		@a sprite DMA since line 0 (fs_w46)
 FS_WMASK	= 528		@LCDC bits that put the window on ($20; DMG: and the BG's, $21)
 FS_OAMP	= 532		@the OAM FS_SMASK was built from
 FS_DMAL	= 536		@oband_state's OB_START (line of the last sprite DMA that started
				@a band) as of the last OAM kept
 FS_SYNC	= 540		@frames to go with the lines drawn as they start (0: fs_burst)
 FS_OAMCHG	= 548		@the OAM changed since the last frame checked (fs_basecheck,
				@FS_SNAPCHG): sprites are drawn again. A bit for 8 lines (bit 0:
				@lines 0-7), set for those an entry that changed has, as it was
				@and as it is (fs_bandtab); every bit for the other reasons
 FS_SELN	= 552		@fs_sprsel: sprites on the line (FS_SEL)
 FS_SNL		= 556		@lines from which the frame's 2nd, 3rd and 4th OAM count (a byte
				@each, $FF: none)
 FS_SNAPCHG	= 560		@an OAM after a sprite DMA is not the one of the last frame
				@noted, or starts at another line (fs_oamsnap, fs_line144)
 FS_SNLP	= 564		@FS_SNL of the last frame noted
 FS_PALCHG	= 568		@palettes changed since the last frame checked: fs_present, but no
				@line is drawn again for it (the bitmap holds palette entries)
 FS_MIDW	= 544		@tiles written by the CPU since line 0 (full_line_hook, fs_w4f)
 FS_READY	= 104		@a finished frame waits for the vblank: 1 in the back buffer
				@(FS_SYNC), 2 drawn by fs_burst, its palettes to be set
 FS_BKROW	= 176		@back buffer: a line with 8 bytes before and after it, which
 FS_BK0		= cgbp_state + CP_BUFS	@fs_tiles_line writes too. In EWRAM: the per-line
 FS_BK1		= objl_state + OL_SAMP	@palette and sprite buffers, idle in this mode (full_enter
				@stops their recording; their headers stay out of it, as
				@cgbp_frame_end still runs at line 144): lines 0 to FS_SPLIT-1 in
				@the CGB palette buffers, the rest in the sprite tables
 FS_SPLIT	= (objl_state - FS_BK0) / FS_BKROW
	.if (FS_BK0 & 3) || (FS_BK1 & 3)
	.error "the full screen back buffer must be word aligned"
	.endif
	.if FS_BK1 + FS_BKROW*(144 - FS_SPLIT) > objl_state + OL_SIZE
	.error "the full screen back buffer does not fit the per-line sprite state"
	.endif
 FS_VCHG_ADDR	= FS_STATE + FS_VCHG
 FS_X		= 0x06008800	@more state in page 0's lines 144-159 (never shown): per line the
 FS_LREG	= FS_X		@registers it was drawn with (2 words: fs_bg; bits 10-11 of the 2nd: 0 no
				@sprites on it, 1 sprites and a copy of the line without them in the
				@back buffer, 2 sprites and no copy), the OAM and the palettes
 FS_OAMC	= FS_X + 1152	@at line 0 of the last frame checked
 FS_PALC	= FS_X + 1312
 FS_CBG		= FS_X + 1448	@tile row caches (fs_call_tiles), BG and window: 32 tiles x 2
 FS_CWIN	= FS_CBG + 264	@words (address and flips, colour base), key at -8 (map row and
				@tile addressing, FS_GEN)
 FS_GEN		= 124		@maps written: the tile row caches are stale
 FS_SMASK	= FS_CWIN + 264	@sprites on each line (fs_render, line 0): 144 x 2 words
 FS_OAMS	= FS_SMASK + 1152	@the OAM after the frame's first sprite DMA (160 bytes)
 FS_PALS	= FS_OAMS + 160	@the palettes fs_present showed last (gbc_palette2, 128 bytes)
 FS_PKTB	= FS_PALS + 128	@sprites to draw again in the next frame drawn (as FS_OAMCHG): they
				@show tiles of packets changed since the last one (fs_pkttiles)
	.if FS_PKTB + 4 > 0x06000000 + 160*FS_ROW
	.error "full screen state past page 0"
	.endif

	.global full_line_hook
	.global FS_STATE		@(the linker scripts check that .vramfs ends before it)
	.if FS_STATE + 572 > 0x0600C200
	.error "the full screen state runs into the SGB border tiles (it may only cover the 16 solid tiles, fs_solid)"
	.endif
	global_func full_leave

@----------------------------------------------------------------------------
	.pushsection .vramfs, "ax", %progbits
@----------------------------------------------------------------------------
	.align 2
fs_tab:		@GB tile row byte -> 8 pixels (0/1), one byte each, leftmost first
	.set fsb,0
	.rept 256
	.word ((fsb>>7)&1) | (((fsb>>6)&1)<<8) | (((fsb>>5)&1)<<16) | (((fsb>>4)&1)<<24)
	.word ((fsb>>3)&1) | (((fsb>>2)&1)<<8) | (((fsb>>1)&1)<<16) | ((fsb&1)<<24)
	.set fsb,fsb+1
	.endr
fs_tabr:	@the same, horizontally flipped (fs_tab + 2048)
	.set fsb,0
	.rept 256
	.word (fsb&1) | (((fsb>>1)&1)<<8) | (((fsb>>2)&1)<<16) | (((fsb>>3)&1)<<24)
	.word ((fsb>>4)&1) | (((fsb>>5)&1)<<8) | (((fsb>>6)&1)<<16) | (((fsb>>7)&1)<<24)
	.set fsb,fsb+1
	.endr

	.pushsection .text	@(read when a tile row is cached, fs_call_tiles: in ROM)
	.align 2
fs_attrbase:	@BG attribute byte -> colour base of its 4 pixels: 128 + palette*16, +8 with the
	@priority bit
	.set fsb,0
	.rept 256
	.word (0x80 | ((fsb&7)<<4) | ((fsb&0x80)>>4)) * 0x01010101
	.set fsb,fsb+1
	.endr
	.popsection

	.pushsection .iwram.3, "ax", %progbits
@----------------------------------------------------------------------------
full_line_hook:	@scanline hook of a frame to draw. r0-r2,r12 free. Lines 0-143: note the line's
	@registers (FS_LNEW) unless they are those it was drawn with (FS_LREG) and nothing else
	@is new (FS_BASECHG). Line 144: draw (fs_line144)
@----------------------------------------------------------------------------
	ldrb_ r1,scanline
	cmp r1,#144
	bhi default_scanlinehook
	ldreq pc,=fs_line144
	tst cycles,#CYC_LCD_ENABLED
	beq default_scanlinehook
	cmp r1,#0
	ldreq pc,=fs_line0		@the frame's decision; back at fs_rec
fs_rec:	ldr r12,=FS_STATE
	ldr r0,=VRAM_chr_lastAddr	@a tile written since line 0 (VRAM_chr: not $FF): this game
	ldrb r0,[r0]			@writes tiles during the lines (fs_line144)
	cmp r0,#0xFF
	strne r12,[r12,#FS_MIDW]
	strne r12,[r12,#FS_EVT]		@(and the lines from here on may show them: fs_tilesnow)
	ldr r0,fs_dmachg		@the same for tiles an HBlank DMA has changed (not for one
	cmp r0,#0			@that writes what is there: Hugo's, every frame)
	strne r12,[r12,#FS_BASECHG]
	ldr r0,[r12,#FS_EVT]		@a palette write or a sprite DMA since the last line, and
	cmp r1,#1			@at line 1 line 0's palettes: fs_rec_slow first
	orreq r0,r0,#1
	cmp r0,#0
	ldrne pc,=fs_rec_slow
fs_rec2:	stmfd sp!,{r3-r5}
	ldrb_ r0,lcdctrl
	ldrb_ r2,scrollX
	orr r0,r0,r2,lsl#8
	ldrb_ r2,scrollY
	orr r0,r0,r2,lsl#16
	ldrb_ r2,windowX
	orr r0,r0,r2,lsl#24
	ldr r5,=FS_LREG
	add r5,r5,r1,lsl#3
	ldmia r5,{r3,r4}		@as drawn
	ldrb_ r2,windowY
	ldr r5,[r12,#FS_WINREC]
	orr r2,r2,r5
	cmp r0,r3
	biceq r3,r4,#0xD00		@(not: window on the line, sprites)
	cmpeq r2,r3
	ldreq r3,[r12,#FS_BASECHG]
	cmpeq r3,#0
	bne 2f
	tst r4,#0x100			@kept: the window's line counter as if drawn
	addne r5,r5,#0x10000
	strne r5,[r12,#FS_WINREC]
1:	ldmfd sp!,{r3-r5}
	b default_scanlinehook
2:	ldr r3,[r12,#FS_WMASK]		@to draw. The window is on this line? LCDC bit 5 (DMG: and
	and r4,r0,r3			@bit 0), line >= WY, WX <= 166
	cmp r4,r3
	bne 3f
	and r4,r2,#0xFF
	cmp r1,r4
	blo 3f
	beq 4f				@past WY: only a window that is being drawn, or one
	tst r5,#0xFF0000		@whose WY was met with the window on (lcd.s wy_met)
	ldreqb_ r4,wy_met
	cmpeq r4,#0
	beq 3f
4:	cmp r0,#0xA7000000
	orrlo r2,r2,#0x100
	addlo r5,r5,#0x10000
	strlo r5,[r12,#FS_WINREC]
	ldrlo pc,=fs_rec3		@(it may cover the line)
3:	bic r2,r2,#0xFF0000
	ldr r3,[r12,#FS_STAMP]
	orr r2,r2,r3
	ldr r3,=FS_LNEW
	add r3,r3,r1,lsl#3
	stmia r3,{r0,r2}
	str r12,[r12,#FS_ANY]
	ldr r3,[r12,#FS_SYNC]		@drawn now, as the line starts?
	cmp r3,#0
	beq 1b
	ldmfd sp!,{r3-r5}
	ldr pc,=fs_sync_line
	.global fs_dmachg
fs_dmachg:	.word 0			@a DMA has changed tiles (CopyTiles, dma.c) since line 0 of
					@the last frame checked (fs_basecheck)
	.ltorg
	.popsection

	.pushsection .text	@(once a frame: in ROM)
@----------------------------------------------------------------------------
fs_line0:	@full_line_hook at line 0 (twice a frame: LY reads 0 early in line 153 too): draw
	@this frame? r1 = 0, r0-r2,r12 free
@----------------------------------------------------------------------------
	ldr r12,=FS_STATE
	ldr_ r0,frame
	ldr r2,[r12,#FS_DFRAME]
	cmp r0,r2
	beq 3f
	str r0,[r12,#FS_DFRAME]
	ldr r0,=io_write_tbl		@full_enter runs in the GBA vblank interrupt: an FF69 write of
	ldr r2,[r0,#0x69*4]		@the game it cut into may go on as in the normal picture
	ldr r0,=FF69_W			@(FF69_W, cgbp_newline: per-line palettes recorded), which
	cmp r2,r0			@then keeps itself going (cgbp_frame_end at line 144) and the
	ldrne r0,=FF69_W_write		@full screen gets no per-line palettes: Frogger 2 all in
	cmpne r2,r0			@wrong colours, depending on where the interrupt fell
	bleq fs_unrecord
	@Auto (fs_rate 0, ui.c): every 2nd frame while the game keeps up with real time (GBA
	@vblanks - GB frames not above the last low), every 4th while it is behind (frame
	@skip). Else every fs_rate-th
	stmfd sp!,{r3}
	ldr r0,[r12,#FS_VBL]
	ldr_ r2,frame
	sub r0,r0,r2
	ldr r2,[r12,#FS_BASE]
	subs r3,r0,r2			@frames behind
	strle r0,[r12,#FS_BASE]
	movle r3,#0
	cmp r3,#8			@far behind (the game is too slow even without drawing):
	subgt r2,r0,#8			@keep the lag at 8
	strgt r2,[r12,#FS_BASE]
	ldr_ r2,frame			@a frame of lag forgiven every 32 GB frames: a game that
	tst r2,#31			@keeps up again (it never runs ahead to catch up) is drawn
	bne 4f				@more often again
	cmp r3,#0
	ldrgt r2,[r12,#FS_BASE]
	addgt r2,r2,#1
	strgt r2,[r12,#FS_BASE]
4:
	ldrb_ r2,lcdctrl0frame		@the game's LCD is off: nothing to draw, the screen is white
	tst r2,#0x80			@(full_vblank). What changes meanwhile is drawn with the first
	moveq r0,#1			@frame of the LCD on, whole (FS_VCHG)
	beq 8f
	ldrb_ r2,sgb_mask		@SGB screen freeze (MASK_EN 1): the picture stays as it is,
	cmp r2,#1			@as in the normal screen (consume_dirty_tiles, display_bg).
	moveq r0,#1			@Madden '95 changes tiles and maps under it and sends the new
	beq 8f				@palettes and attributes last: old colours, half-drawn screens
	ldr r2,[r12,#FS_READY]		@(FS_SYNC) the last frame drawn is not on screen yet: not
	cmp r2,#0			@this one
	movne r0,#1
	bne 8f
	ldr r2,=fs_rate
	ldrb r2,[r2]
	subs r2,r2,#1			@frames skipped between two drawn
	movpl r3,r2
	bpl 5f
	cmp r3,#1			@auto, keeping up (1 frame of lag is the vblank and line 0
	movgt r3,#3			@not coming at the same time): draw every 2nd frame (30 per
	movle r3,#1			@second), behind: every 4th
5:	ldr r2,[r12,#FS_FORCE]
	cmp r2,#0
	movne r3,#0
	ldr r2,[r12,#FS_SKIPS]
	cmp r2,r3
	blo 52f
	tst r3,#1			@due. At a rate that keeps to every 2nd frame: only if it is
	beq 51f				@of the kind fs_parity prefers, else the next one
	ldr r0,=FS_PAR
	ldr r0,[r0,#FS_PPREF]
	cmp r0,#0
	beq 51f
	ldr_ r1,frame
	eor r0,r0,r1
	tst r0,#1
	bne 52f
51:	mov r2,#0			@draw
	mov r0,#0
	b 53f
52:	add r2,r2,#1			@skip
	mov r0,#1
53:	str r2,[r12,#FS_SKIPS]
8:	str r0,[r12,#FS_SKIP]
	ldmfd sp!,{r3}
	cmp r0,#0
	bne 7f
	stmfd sp!,{r3-r9,r11,lr}	@a frame to draw: anything new since the last one checked?
	bl_long fs_basecheck			@(r0 = FS_BASECHG | FS_REGW)
	ldr r12,=FS_STATE
	ldr r2,=FS_PKTB			@and the sprites that show tiles of packets changed since
	ldr r1,[r2]			@(fs_pkttiles)
	cmp r1,#0
	beq 0f
	mov r0,#0
	str r0,[r2]
	ldr r0,[r12,#FS_OAMCHG]
	orr r0,r0,r1
	str r0,[r12,#FS_OAMCHG]
	bl_long fs_sprmark
	ldr r12,=FS_STATE
	mov r0,#1
0:	cmp r0,#0
	moveq r0,#1			@no: as a frame that is not drawn
	streq r0,[r12,#FS_SKIP]
	beq 6f
	ldr r1,[r12,#FS_SYNC]		@yes. Lines drawn as they start: those the last frame noted had
	cmp r1,#0			@after its first sprite DMA (FS_SNLP) are marked, as fs_rowdirty
	ldrneb r0,[r12,#FS_SNLP]	@does. The DMA may come at a later line this time, or not at
	rsbnes r2,r0,#144		@all, and the OAM a line shows is not among its registers: the
	ble 31f				@lines in between kept the other OAM's sprites. From the DMA
	ldr r1,=FS_LREG+4		@on every line is drawn anyway (fs_oamsnap); fs_burst has
	add r1,r1,r0,lsl#3		@fs_line144's FS_OAMCHG for it
30:	ldr r0,[r1]
	orr r0,r0,#0x1000
	str r0,[r1],#8
	subs r2,r2,#1
	bne 30b
31:	ldr_ r0,frame			@its lines are noted from here on
	mov r0,r0,lsl#12
	str r0,[r12,#FS_STAMP]
	mov r0,#0
	str r0,[r12,#FS_ANY]
	ldrb_ r1,gbcmode
	cmp r1,#0
	moveq r2,#0x21
	movne r2,#0x20
	str r2,[r12,#FS_WMASK]
	ldr r2,=fs_linepal_off		@no per-line palettes: the palettes of line 0 (the first
	ldrb r2,[r2]			@change from them starts the second set, fs_rec_slow)
	cmp r2,#0
	beq 6f
	str r0,[r12,#FS_PALW]
	str r0,[r12,#FS_EVT]
	cmp r1,#0
	beq 6f
	ldr r0,=gbc_palette
	add r2,r12,#FS_PAL0
	ldmia r0!,{r3-r7,r9}
	stmia r2!,{r3-r7,r9}
	ldmia r0!,{r3-r7,r9}
	stmia r2!,{r3-r7,r9}
	ldmia r0!,{r3-r6}
	stmia r2!,{r3-r6}
	mov r0,#0
6:	ldmfd sp!,{r3-r9,r11,lr}
7:	cmp r0,#0			@nothing to draw: the lines of this frame only cost
	ldrne r0,=fs_idle_hook		@fs_idle_hook
	ldreq r0,=full_line_hook
	str_ r0,scanlinehook
1:	ldr r0,[r12,#FS_SKIP]
	cmp r0,#0
	ldrne pc,=default_scanlinehook
	ldr r1,[r12,#FS_SNAPL]		@the last frame wrote BG palettes during the lines (2-143), with
	sub r1,r1,#2			@per-line palettes: the hi-colour fast paths as cgbp_frame_end
	cmp r1,#142			@puts them in (d1h_put, lcd.s), which does not run in this mode
	movhs r1,#0
	movlo r1,#1
	ldr r0,[r12,#FS_NREC]		@or the frame drawn last has three entries or more for them
	cmp r0,#2			@(FS_SNAPL is the line of the last write: 147 in Mary-Kate &
	movhi r1,#1			@Ashley - Crush Course, which writes palettes in VBlank too)
	ldr r0,=fs_linepal_off
	ldrb r0,[r0]
	cmp r0,#0
	movne r1,#0
	d1h_put r0
	ldr r0,[r12,#FS_SNAPL]		@per-line palettes: no writes seen yet (-1), or none but in the
	cmp r0,#145			@VBlank before this frame (-2: the last write, of a frame drawn
	mvnge r0,#1			@or not, was at line 145 or later; line 143's can come at 144).
	mvnlt r0,#0			@fs_line144 tells a frame the game left out from a picture's end
fs_line0b:	@line 0 itself comes back here (not to 1: d1h_put has its own, behind which _36h went
		@in and _02h, _12h, _E2h out in every frame drawn), r0 = FS_SNAPL
	str r0,[r12,#FS_SNAPL]
	mvn r0,#0
	str r0,[r12,#FS_SMH]		@(FS_SMASK is built at the first line drawn)
	mov r0,#0
	str r0,[r12,#FS_WINREC]
	str r0,[r12,#FS_DMAW]		@(the OAM of line 0 is fs_basecheck's copy)
	str r0,[r12,#FS_MIDW]
	str r0,[r12,#FS_EVN]
	str r0,[r12,#FS_TEV]
	str r0,[r12,#FS_TBURST]
	str r0,[r12,#FS_SNAPCHG]
	ldr r0,[r12,#FS_EVP]
	subs r0,r0,#1
	strpl r0,[r12,#FS_EVP]
	ldr r0,[r12,#FS_EVT]		@(fs_rec_slow before every line drawn as it starts)
	bic r0,r0,#FS_EVSYNC
	ldr r1,[r12,#FS_SYNC]
	cmp r1,#0
	orrne r0,r0,#FS_EVSYNC
	str r0,[r12,#FS_EVT]
	mvn r0,#0xFF000000
	str r0,[r12,#FS_SNL]
	ldr r0,=oband_state
	ldrb r0,[r0,#OB_START]
	str r0,[r12,#FS_DMAL]
	mov r1,#0
	ldr pc,=fs_rec
	.ltorg
3:	ldr r0,[r12,#FS_SKIP]		@line 0 itself (the frame was decided in line 153): tiles
	cmp r0,#0			@and maps written since then are still before the lines
	ldrne pc,=default_scanlinehook
	stmfd sp!,{r3-r9,r11,lr}
	bl_long fs_vramcheck
	ldr r12,=FS_STATE
	cmp r8,#0			@(tiles: sprites may show them)
	blne_long fs_sprmark
	ldr r12,=FS_STATE		@and a sprite DMA since then (fs_w46): its OAM
	ldr r0,[r12,#FS_DMAW]
	cmp r0,#0
	blne fs_oamline0
	ldmfd sp!,{r3-r9,r11,lr}
	ldr r0,=FS_LNEW+4		@what line 153 noted for line 0 (its registers then) does
	ldr r1,[r0]			@not count: noted again now, or kept (Dragon Warrior III
	ldr r2,[r12,#FS_STAMP]		@sets SCY in between: its line 0 was right every 2nd frame).
	eor r1,r1,r2			@Drawn then (FS_SYNC), it is as its registers say but not in
	movs r1,r1,lsr#12		@the bitmap, where only lines noted get (fs_copyback): noted
	bne 4f				@again
	ldr r1,[r12,#FS_SYNC]
	cmp r1,#0
	ldrne r1,=FS_LREG+4
	ldrne r2,[r1]
	orrne r2,r2,#0x1000
	strne r2,[r1]
4:	mov r1,#0
	str r1,[r0]
	ldr r0,[r12,#FS_SNAPL]		@(a palette written since line 153: as in the VBlank)
	cmp r0,#0
	mvnge r0,#1
	b fs_line0b
	.ltorg

	.popsection

fs_rec3:	@fs_rec2: the window is on line r1, whose registers (r0, r2: as they are noted; r3-r5
	@on the stack) are not those it was drawn with. Nothing to draw if the window covered
	@the line then as now (WX <= 7, the same line of the window) and it is SCX, SCY or the
	@BG's map that differ: FS_LREG takes them. A status bar over a scrolling BG
	ldr r3,[r12,#FS_BASECHG]
	cmp r3,#0
	bne 3f
	cmp r0,#0x08000000		@WX <= 7
	bhs 3f
	ldr r5,=FS_LREG
	add r5,r5,r1,lsl#3
	ldmia r5,{r3,r4}		@as drawn
	eor r4,r4,r2
	bics r4,r4,#0xC00		@(sprites drawn on it.) The window on it, its line, WY and
	bne 3f				@the palettes' set as drawn, and not marked to draw
	eor r3,r3,r0
	bic r3,r3,#0x00FF0000
	bic r3,r3,#0x0000FF00
	bics r3,r3,#0x08
	streq r0,[r5]
	ldmeqfd sp!,{r3-r5}
	ldreq pc,=default_scanlinehook
3:	bic r2,r2,#0xFF0000		@to draw: noted, as fs_rec2 does
	ldr r3,[r12,#FS_STAMP]
	orr r2,r2,r3
	ldr r3,=FS_LNEW
	add r3,r3,r1,lsl#3
	stmia r3,{r0,r2}
	str r12,[r12,#FS_ANY]
	ldr r3,[r12,#FS_SYNC]		@drawn now, as the line starts?
	cmp r3,#0
	ldmfd sp!,{r3-r5}
	ldreq pc,=default_scanlinehook

fs_sync_line:	@full_line_hook has noted line r1 and lines are drawn as they start (FS_SYNC):
	@into the back buffer
	stmfd sp!,{r3-r9,r11,lr}
	ldr r12,=FS_STATE
	ldr r2,=FS_LNEW
	add r2,r2,r1,lsl#3
	ldmia r2,{r3,r4}
	str r3,[r12,#FS_RA]
	str r4,[r12,#FS_RB]
	ldr r0,[r12,#FS_WINREC]		@the window's line counter before this line
	mov r0,r0,lsr#16
	and r0,r0,#0xFF
	tst r4,#0x100
	subne r0,r0,#1
	str r0,[r12,#FS_WINLINE]
	bl fs_render
	ldmfd sp!,{r3-r9,r11,lr}
	ldr pc,=default_scanlinehook
	.ltorg

@----------------------------------------------------------------------------
fs_rec_slow:	@full_line_hook, before line r1 is noted: the OAM after a sprite DMA, the
	@palettes of the line above (per-line palettes) or the BG palettes' second set.
	@Back at fs_rec2
@----------------------------------------------------------------------------
	cmp r0,#FS_EVSYNC		@(r0: FS_EVT) nothing but lines drawn as they start, and this
	bne 69f				@one starts no map row, of the BG or of the window: nothing
	ldr r2,=FS_LREG			@to look at (7 lines of 8)
	add r2,r2,r1,lsl#3
	ldmia r2,{r0,r2}
	add r0,r1,r0,lsr#16
	tst r0,#7
	beq 69f
	tst r2,#0x100
	ldreq pc,=fs_rec2
	tst r2,#0x70000
	ldrne pc,=fs_rec2
69:	ldr r2,[r12,#FS_SYNC]		@lines drawn as they start: the CPU has written cells of a
	cmp r2,#0			@map row since the last check (fs_vramcheck clears the dirty
	beq 66f				@bits)? Looked at where the line starts a row of the BG or of
	ldr r2,=FS_LREG			@the window, as it was drawn (with other registers it is
	add r2,r2,r1,lsl#3		@noted anyway): then the row's 8 lines are marked, and drawn
	ldmia r2,{r0,r2}		@with the row cached again (FS_GEN). As when every line was
	tst r2,#0x100			@drawn: a row written after its first line shows in the next
	beq 60f				@frame (fs_rowdirty then). Prisma opens a text box from the
	mov r2,r2,lsr#16		@top down while the picture is drawn
	tst r2,#7
	bne 60f
	mov r2,r2,lsr#3
	and r2,r2,#31
	tst r0,#0x40
	orrne r2,r2,#32
	ldr r12,=dirty_map_words
	ldrb r2,[r12,r2]
	ldr r12,=FS_STATE
	cmp r2,#0
	ldrne pc,=fs_rowmark
60:	add r2,r1,r0,lsr#16		@(SCY + line)
	tst r2,#7
	bne 65f
	mov r2,r2,lsr#3
	and r2,r2,#31
	tst r0,#0x08
	orrne r2,r2,#32
	ldr r0,=dirty_map_words
	ldrb r0,[r0,r2]
	cmp r0,#0
	ldrne pc,=fs_rowmark
fs_rowmarked:
65:	ldr r0,[r12,#FS_EVT]		@nothing else since the last line: back
	bic r0,r0,#FS_EVSYNC
	cmp r1,#1
	orreq r0,r0,#1
	cmp r0,#0
	ldreq pc,=fs_rec2
66:	stmfd sp!,{r1,r3-r9,r11,lr}
	ldr r12,=FS_STATE
	ldr r0,=VRAM_chr_lastAddr	@tiles written since the last line (r0), or up to it
	ldrb r0,[r0]
	eor r0,r0,#0xFF
	ldr r2,[r12,#FS_TEV]
	orr r0,r0,r2
	ldr r2,[r12,#FS_TBURST]
	orrs r2,r2,r0
	blne fs_tilesnow
	ldr r12,=FS_STATE
	ldr r1,[sp]
	ldr r0,[r12,#FS_DMAW]
	cmp r0,#0
	blne fs_oamsnap
	ldr r12,=FS_STATE
	ldr r1,[sp]
	cmp r1,#0
	beq 8f
	ldr r0,=fs_linepal_off		@per-line palettes (ui.c): the line above's (a game writes
	ldrb r0,[r0]			@a line's palettes in the HBlank before it and in its mode
	cmp r0,#0			@2), with the palettes before the first write for this line
	bne 5f				@(FS_PAL0) if there was one. Line 0's (all palettes) at
	ldr r0,[r12,#FS_PALW]		@line 1, then only after a write (FS_PALW)
	cmp r1,#1
	moveq r0,#1
	cmp r0,#0
	blne fs_palline
	b 8f
5:	@CGB without per-line palettes: the BG palettes changed since line 0? Then the BG of the
	@lines from here on uses banks 0-7, filled with the palettes as they are now (FS_PAL1)
	@by fs_present (two sets a frame: enough for a status bar with its own colours)
	ldr r0,[r12,#FS_PALW]
	cmp r0,#0
	beq 8f
	mov r0,#0
	str r0,[r12,#FS_PALW]
	ldr r0,[r12,#FS_WINREC]
	tst r0,#0x200
	bne 8f
	ldrb_ r0,gbcmode
	cmp r0,#0
	beq 8f
	ldr r0,=gbc_palette
	add r2,r12,#FS_PAL0
	mov r3,#16
2:	ldr r4,[r0],#4
	ldr r6,[r2],#4
	cmp r4,r6
	bne 4f
	subs r3,r3,#1
	bne 2b
	b 8f
4:	ldr r0,=gbc_palette		@changed: keep them
	add r2,r12,#FS_PAL1
	ldmia r0!,{r3-r7,r9}
	stmia r2!,{r3-r7,r9}
	ldmia r0!,{r3-r7,r9}
	stmia r2!,{r3-r7,r9}
	ldmia r0!,{r3-r6}
	stmia r2!,{r3-r6}
	ldr r0,[r12,#FS_WINREC]
	orr r0,r0,#0x200
	str r0,[r12,#FS_WINREC]
8:	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_PALW]
	ldr r1,[r12,#FS_TBURST]
	orr r0,r0,r1
	ldr r1,[r12,#FS_SYNC]
	cmp r1,#0
	orrne r0,r0,#FS_EVSYNC
	str r0,[r12,#FS_EVT]
	ldmfd sp!,{r1,r3-r9,r11,lr}
	ldr pc,=fs_rec2
	.pushsection .text		@(rare, and 8 lines are drawn for it: in ROM)
fs_rowmark:	@fs_rec_slow: a map row written, this line (r1) and the 7 below it are drawn
	ldr r0,[r12,#FS_GEN]
	add r0,r0,#1
	str r0,[r12,#FS_GEN]
	ldr r2,=FS_LREG+4
	add r2,r2,r1,lsl#3
	rsb r0,r1,#144
	cmp r0,#8
	movhi r0,#8
68:	ldr r12,[r2]
	orr r12,r12,#0x1000
	str r12,[r2],#8
	subs r0,r0,#1
	bne 68b
	ldr r12,=FS_STATE
	ldr pc,=fs_rowmarked
	.ltorg
	.popsection

fs_oamsnap:	@a sprite DMA since the last line (r1). If it started a band (ob_dma: not a first
	@one at line 100 or later, which brings the next frame's sprites, Donkey Kong Land), the
	@OAM the game sees now is for the lines from here on: the frame's first one to FS_OAMS,
	@then FS_OAMS2, FS_OAMS3 (and later ones there too). Uses r0-r3,r12
	ldr r12,=FS_STATE
	ldr r2,[r12,#FS_DMAW]		@(1: OAM written by the CPU since the last line, fs_oam_W: the
	mov r0,#0			@OAM as it is now for the lines from this one on, as a band of
	str r0,[r12,#FS_DMAW]		@its own)
	cmp r2,#1
	moveq r2,r1
	ldrne r2,=oband_state
	ldrneb r2,[r2,#OB_START]
fs_oamsnap_r2:	@fs_line144: r2 = the band's first line (ob_frame has already reset OB_START)
	ldr r0,[r12,#FS_DMAL]
	cmp r0,r2
	bxeq lr
	str r2,[r12,#FS_DMAL]
	str r12,[r12,#FS_SMH]		@(FS_SMASK is built again: the third OAM copy takes the later ones too)
	ldr r0,[r12,#FS_SYNC]		@(lines drawn as they start: those from here on with the
	cmp r0,#0			@new OAM's sprites)
	strne r12,[r12,#FS_BASECHG]
	ldr r0,[r12,#FS_STAMP]
	and r3,r0,#0xC00
	cmp r3,#0xC00
	addne r0,r0,#0x400
	strne r0,[r12,#FS_STAMP]
	beq 2f
	and r3,r0,#0xC00		@its first line (FS_SNL)
	mov r3,r3,lsr#7
	sub r3,r3,#8
	ldr r2,[r12,#FS_SNL]
	mov r0,#0xFF
	bic r2,r2,r0,lsl r3
	orr r2,r2,r1,lsl r3
	str r2,[r12,#FS_SNL]
2:	ldr r0,[r12,#FS_STAMP]
	and r3,r0,#0xC00
	cmp r3,#0x800
	ldrlo r2,=FS_OAMS
	ldreq r2,=FS_OAMS2
	ldrhi r2,=FS_OAMS3
	ldrb_ r0,gboamdirty		@(as OAM_R_rom)
	tst r0,#0x80
	ldreq_ r1,gb_oam_buffer_writing
	ldrne_ r1,gb_oam_buffer_screen
	stmfd sp!,{r4,r5}
	mov r3,#40
	mov r5,#0
1:	ldr r0,[r1],#4
	ldr r4,[r2]
	eor r4,r4,r0
	orr r5,r5,r4
	str r0,[r2],#4
	subs r3,r3,#1
	bne 1b
	ldr r0,[r12,#FS_SNAPCHG]
	orr r0,r0,r5
	str r0,[r12,#FS_SNAPCHG]
	ldmfd sp!,{r4,r5}
	bx lr
	.ltorg

	.pushsection .text
fs_oamline0:	@fs_line0 in line 0 itself: a sprite DMA since line 153, where fs_basecheck took the
	@OAM (the VBlank ends in line 0). Its sprites are compared again (FS_OAMC, FS_OAMCHG).
	@Link's Awakening writes Link's tiles in the VBlank and loads the OAM after them: drawn
	@with the OAM before, Link came apart when he turned while walking (shield, sword)
	stmfd sp!,{r3-r6,r11,lr}
	mov r11,#0
	ldrb_ r0,gboamdirty		@(as OAM_R_rom)
	tst r0,#0x80
	ldreq_ r1,gb_oam_buffer_writing
	ldrne_ r1,gb_oam_buffer_screen
	ldr r2,=FS_OAMC
	adr lr,0f
	ldr pc,=fs_oamcmp
0:	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_OAMCHG]
	orr r0,r0,r11
	str r0,[r12,#FS_OAMCHG]
	ldr r0,[r12,#FS_SYNC]		@(lines drawn as they start: all of them)
	cmp r0,#0
	cmpne r11,#0
	strne r12,[r12,#FS_BASECHG]
	ldmfd sp!,{r3-r6,r11,pc}

@----------------------------------------------------------------------------
fs_line144:	@full_line_hook at line 144, where Satoru has just waited for the GBA's vblank
	@(newframe_vblank) unless the game is behind: draw the frame noted
@----------------------------------------------------------------------------
	ldr r0,=fs_idle_hook		@(nothing more until line 0)
	str_ r0,scanlinehook
	stmfd sp!,{r3-r9,r11,lr}
	ldr r2,=oband_state		@OAM written by the CPU during the lines (objl_band: NBA Jam 2001
	ldrb r1,[r2,#OB_SFIRST]		@writes its players' sprites at lines 5-15, after the VBlank's
	cmp r1,#0			@DMA): the lines from its band on show the OAM as it is now, as
	ldrneb r1,[r2,#OB_SLAST]	@in the normal screen (ob_frame has just put the frame's band
	cmpne r1,#0			@in OB_SFIRST/OB_SLAST; a DMA band was taken at its line: no change)
	beq 0f
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_DMAL]
	cmp r0,r1
	beq 0f
	mov r6,r1
	mov r2,r1
	bl_long fs_oamsnap_r2
	ldr r12,=FS_STATE		@the lines noted from the band on (they were noted with the OAM
	ldr r0,[r12,#FS_STAMP]		@of line 0) take the new one
	and r5,r0,#0xC00
	ldr r2,=FS_LNEW+4
	add r2,r2,r6,lsl#3
	rsbs r3,r6,#144
	ble 0f
1:	ldr r4,[r2]
	eor r1,r4,r0
	movs r1,r1,lsr#12		@noted in this frame
	biceq r4,r4,#0xC00
	orreq r4,r4,r5
	streq r4,[r2]
	add r2,r2,#8
	subs r3,r3,#1
	bne 1b
0:
	ldr r12,=FS_STATE		@tiles (FS_MIDW) or maps (their dirty bits, which fs_dirtyscan
	ldr r0,[r12,#FS_MIDW]		@cleared at line 0) written by the CPU during the lines, or
	ldrb_ r2,dma_blocks_total	@an HBlank DMA still going on? Then the lines of the next 8
	orr r0,r0,r2			@frames are drawn as they start (FS_SYNC). An HBlank DMA
	ldr r1,=dirty_map_words		@that is through by now (Donkey Kong Country: 38 lines of
	mov r3,#16			@tiles every frame) has left whole tiles: drawn with them,
0:	ldr r2,[r1],#4			@the lines above it show them a frame early. Not the tiles'
	orr r0,r0,r2			@dirty bits: store_recent_tiles or store_dirty_packets
	subs r3,r3,#1			@(lcd.s) have taken them at line 144, with those of the
	bne 0b				@vblank before
	ldr r12,=FS_STATE
	ldr r1,[r12,#FS_SYNC]
	bl fs_parity			@(r2: 8 for those written, else one less)
	str r2,[r12,#FS_SYNC]
	ldr r2,[r12,#FS_SNL]		@the OAMs after sprite DMAs are not those of the last frame
	ldr r3,[r12,#FS_SNLP]		@noted, or start at other lines: sprites are drawn again
	str r2,[r12,#FS_SNLP]		@(fs_basecheck compares line 0's)
	eor r2,r2,r3
	ldr r3,[r12,#FS_SNAPCHG]
	orrs r3,r2,r3
	ldr r2,[r12,#FS_OAMCHG]		@(then on every line; else fs_basecheck's lines)
	mvnne r2,#0
	str r2,[r12,#FS_OAMCHG]
	ldr r3,[r12,#FS_NREC]		@no palette written during this frame's lines nor in the VBlank
	cmp r3,#1			@before it (FS_SNAPL still -1, fs_line0), and the picture on
	bhi 2f				@screen has entries for more than 16 lines: the game left one
	ldr r3,[r12,#FS_SNAPL]		@frame's writes out. Alone in the Dark - The New Nightmare fills
	cmn r3,#1			@memory at a change of scene, from line 76 on into the next
	bne 2f				@frame, whose start it misses: no palette writes from line 143
	ldr r3,[r12,#FS_NSHOW]		@of the one to line 146 of the other, and all its lines came in
	cmp r3,#16			@the colours of line 0, for the four or five frames until the
	ble 2f				@next one drawn (the normal picture shows such a frame with the
	ldr r4,=gbc_palette		@table of the one before, cgbp_frame_end). So this frame is not
	ldr r5,[r4]			@drawn, the next one draws all its lines, with its entries or,
	cmp r5,r5,ror#16		@if it has none either, as the one set (bit 31 of FS_NSHOW,
	bne 3f				@signed above: put off once; fs_present clears it). Not where
	mov r6,#15			@a picture ends: with palettes written in VBlank (FS_SNAPL -2),
4:	ldr r7,[r4,#4]!			@or with all 32 BG colours the same, the screen blanked (Tomb
	cmp r7,r5			@Raider - Curse of the Sword writes them black at line 142 of
	bne 3f				@its last frame and then tiles, for frames that are not drawn:
	subs r6,r6,#1			@the old picture stayed for 9 or 10 frames). That one changes
	bne 4b				@at once, as before
	b 2f
3:	orr r3,r3,#0x80000000
	str r3,[r12,#FS_NSHOW]
	str r12,[r12,#FS_VCHG]
	b 9f
2:
	ldr r3,[r12,#FS_ANY]
	cmp r1,#0
	bne 1f
	cmp r0,#0			@seen first: this frame is not drawn, and the next one
	strne r12,[r12,#FS_VCHG]	@draws all its lines
	bne 9f
	orr r3,r3,r2			@lines noted, sprites to draw again, or new palettes
	ldr r2,[r12,#FS_PALCHG]		@(per-line ones: recorded for this frame, whatever they are)
	orr r3,r3,r2
	ldr r2,[r12,#FS_NREC]
	cmp r2,#1
	orrhi r3,r3,#1
	cmp r3,#0
	blne_long fs_burst
	b 9f
1:	ldr r2,[r12,#FS_PALCHG]
	orr r3,r3,r2			@drawn as they started: the frame waits for the vblank
	ldr r2,[r12,#FS_NREC]
	cmp r2,#1
	orrhi r3,r3,#1
	cmp r3,#0
	movne r3,#1
	strne r3,[r12,#FS_READY]
9:	ldmfd sp!,{r3-r9,r11,lr}
	ldr pc,=default_scanlinehook
	.ltorg

@----------------------------------------------------------------------------
fs_parity:	@fs_line144: FS_SYNC for the next frame. in: r0 = nonzero if tiles or maps were written
	@during this frame's lines, r1 = FS_SYNC, r12 = FS_STATE. out: r2. Uses r3-r8.
	@Every 2nd or 4th frame is drawn, so the frames drawn are all even or all odd, and a
	@game that writes during the lines of every 2nd frame only (Final Fantasy Legend III:
	@the odd ones) is drawn by fs_burst for good or line by line for good, at half the
	@frames, depending on which it started with; and lines drawn as they start settle on
	@the frames written during (2 frames until the vblank shows them, 1 after the others).
	@So: written during this frame, but not during one of the other kind for FS_PWIN
	@frames: those are drawn from now on (FS_PPREF, fs_line0), by fs_burst. If the first
	@of them is written during too, lines are drawn as they start, as before, and the next
	@try comes after twice the frames (a game that writes in every frame: one frame noted
	@and not drawn every 17 seconds), until 8 frames in a row were not written during (a
	@game that wrote in every frame while it loaded: Tiny Toon Adventures - Dizzy's Candy
	@Quest). A frame of the kind preferred written during once in a while (Darkman: a map
	@row every 30 frames) is not drawn, and the kind stays. Twice in 16 frames: the other
	@kind, or both. A kind that lasted less than 64 frames (a game that writes during
	@frames of both kinds, now and then: SD Gundam Gaiden, Tip Off; every change costs
	@frames not drawn) doubles FS_PWIN2, which counts as FS_PWIN does, until one lasts.
	@(8 frames in a row not written during do not undo that: a game that writes in every
	@3rd frame is drawn line by line at every 3rd, the ones in between)
@----------------------------------------------------------------------------
	ldr r3,=FS_PAR
	cmp r0,#0
	bne 1f
	subs r2,r1,#1
	movmi r2,#0
	ldr r4,[r3,#FS_PTRY]
	cmp r4,#0
	bne 3f
	cmp r1,#1			@the 8th frame in a row not written during
	moveq r4,#16
	streq r4,[r3,#FS_PWIN]
	bx lr
3:	mov r4,#0			@the first of its kind, and not written during: it stays
	str r4,[r3,#FS_PTRY]
	mov r4,#16
	str r4,[r3,#FS_PWIN]
	bx lr
1:	mov r2,#8
	ldr r4,=fs_rate			@(every frame or every 3rd: no kind to keep to)
	ldrb r4,[r4]
	tst r4,#1
	ldreq r4,[r12,#FS_FORCE]
	cmpeq r4,#0
	bxne lr
	ldr_ r4,frame
	and r5,r4,#1
	ldr r6,[r3,r5,lsl#2]
	str r4,[r3,r5,lsl#2]
	sub r6,r4,r6			@(frames since this kind was last written during)
	eor r5,r5,#1
	ldr r7,[r3,r5,lsl#2]
	sub r7,r4,r7
	ldr r8,[r3,#FS_PPREF]		@the kind preferred, not its first frame, and not written
	eor r8,r8,r5			@during in the last 16 frames: this frame is not drawn
	cmp r8,#3			@(fs_line144), the kind stays. (The other kind is looked at
	ldreq r8,[r3,#FS_PTRY]		@again when it was last seen written 17 seconds ago)
	cmpeq r8,#0
	bne 7f
	cmp r6,#16
	bls 7f
	cmp r7,#1024
	movls r2,#0
	bxls lr
	b 4f
7:	ldr r4,[r3,#FS_PWIN]
	ldr r8,[r3,#FS_PWIN2]
	cmp r8,r4
	movlo r8,r4
	cmp r7,r8
	bls 2f
4:	mov r8,lr			@the other kind, by fs_burst, starting with the next frame
	bl fs_parlast
	mov lr,r8
	orr r5,r5,#2
	str r5,[r3,#FS_PPREF]
	str r5,[r3,#FS_PTRY]
	ldr_ r4,frame
	str r4,[r3,#FS_PFLIP]
	mov r2,#8
	str r2,[r12,#FS_SKIPS]
	mov r2,#0
	bx lr
2:	ldr r6,[r3,#FS_PTRY]		@both kinds
	cmp r6,#0
	beq 5f
	mov r4,r4,lsl#1			@(the first frame of the kind tried)
	cmp r4,#1024
	movhi r4,#1024
	str r4,[r3,#FS_PWIN]
	b 6f
5:	mov r8,lr
	bl fs_parlast
	mov lr,r8
6:	mov r6,#0
	str r6,[r3,#FS_PTRY]
	str r6,[r3,#FS_PPREF]
	bx lr
fs_parlast:	@the kind preferred, if there is one and it is past its first frame, ends: FS_PWIN2
	@doubled if it lasted less than 64 frames, else 16 again. Uses r4,r6,r7
	ldr r4,[r3,#FS_PPREF]
	cmp r4,#0
	bxeq lr
	ldr r4,[r3,#FS_PTRY]
	cmp r4,#0
	bxne lr
	ldr_ r4,frame
	ldr r6,[r3,#FS_PFLIP]
	sub r6,r4,r6
	ldr r7,[r3,#FS_PWIN2]
	cmp r6,#64
	movhs r7,#16
	movlo r7,r7,lsl#1
	cmp r7,#1024
	movhi r7,#1024
	str r7,[r3,#FS_PWIN2]
	bx lr
	.ltorg
	.popsection

@----------------------------------------------------------------------------
fs_burst:	@the palettes of the frame noted, then its lines into the bitmap, top first.
	@Uses r0-r9,r11,r12
@----------------------------------------------------------------------------
	stmfd sp!,{lr}
	mov r2,#REG_BASE		@the palettes now, in the GBA's vblank. If the game is
	ldrh r0,[r2,#REG_VCOUNT]	@behind and this is not the vblank: at the next one
	sub r0,r0,#160			@(full_vblank, FS_READY 2), so per-line palettes are not
	cmp r0,#66			@started again in the middle of the picture
	bhs_long fs_behind		@(FS_READY 2, and back at fs_burst_go)
	mov r0,#0			@(the vblank and HBlank interrupts use the per-line
	strb r0,[r2,#REG_IME]		@palettes fs_present swaps)
	bl_long fs_present
	mov r2,#REG_BASE
	mov r0,#1
	strb r0,[r2,#REG_IME]
fs_burst_go:
0:	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_ANY]		@no line noted and no sprites to draw again: it was for
	ldr r1,[r12,#FS_OAMCHG]		@the palettes only (Godzilla: per-line ones on a still
	orrs r0,r0,r1			@picture, every frame)
	ldmeqfd sp!,{pc}
	mov r0,#0
	str r0,[r12,#FS_WINLINE]
	mvn r0,#0
	str r0,[r12,#FS_SMH]		@(FS_SMASK is built at the first line drawn)
	mov r1,#0
1:	stmfd sp!,{r1}
	ldr r12,=FS_STATE
	ldr r2,=FS_LNEW
	add r2,r2,r1,lsl#3
	ldmia r2,{r3,r4}
	ldr r0,[r12,#FS_STAMP]
	eor r0,r0,r4
	movs r0,r0,lsr#12
	bne 0f
	str r3,[r12,#FS_RA]		@noted: its BG and its sprites
	str r4,[r12,#FS_RB]
	bl fs_render
	b 8f
0:	mov r8,#1			@r8: its BG is drawn
	ldr r2,=FS_LREG			@not noted for this frame: as it was drawn
	add r2,r2,r1,lsl#3
	ldmia r2,{r3,r4}
	ldr r0,[r12,#FS_OAMCHG]
	cmp r0,#0
	beq 7f				@and the sprites as they were: kept
	and r7,r4,#0xC00
	mov r4,r4,lsl#22
	mov r4,r4,lsr#22
	ldr r0,[r12,#FS_SNL]		@the line's OAM
	and r2,r0,#0xFF
	cmp r1,r2
	addhs r4,r4,#0x400
	mov r0,r0,lsr#8
	and r2,r0,#0xFF
	cmp r1,r2
	addhs r4,r4,#0x400
	mov r0,r0,lsr#8
	cmp r1,r0
	addhs r4,r4,#0x400
	cmp r7,#0x800			@sprites were drawn onto it without a copy: the BG again
	movne r8,#0
	cmp r7,#0			@no sprites on it, and none now (its bits of FS_SMASK,
	bne 4f				@if that is built for this line's OAM and sprite height:
	tst r3,#4			@fs_sprsel): kept. Most lines of most frames
	moveq r5,#8
	movne r5,#16
	mov r0,r4,lsr#10
	and r0,r0,#3
	orr r5,r5,r0,lsl#8
	ldr r0,[r12,#FS_SMH]
	cmp r0,r5
	bne 4f
	ldr r2,=FS_SMASK
	add r2,r2,r1,lsl#3
	ldmia r2,{r0,r2}
	orrs r0,r0,r2
	beq 7f
4:	ldr r0,[r12,#FS_OAMCHG]		@(only where an entry that changed is or was)
	mov r2,r1,lsr#3
	mov r0,r0,lsr r2
	tst r0,#1
	beq 7f
	str r3,[r12,#FS_RA]
	str r4,[r12,#FS_RB]
	bl fs_head
	cmp r8,#0
	beq 5f
	stmfd sp!,{r7,r8}
	bl fs_bg
	ldmfd sp!,{r7,r8}
	b 6f
5:	ldr r12,=FS_STATE		@BG kept: the window's line counter as if drawn, the line
	ldr r0,[r12,#FS_RB]		@without the sprites it has
	tst r0,#0x100
	ldrne r0,[r12,#FS_WINLINE]
	addne r0,r0,#1
	strne r0,[r12,#FS_WINLINE]
	cmp r7,#0x400
	moveq r0,#1
	bleq fs_bkline
6:	stmfd sp!,{r7,r8}
	bl fs_sprsel
	ldmfd sp!,{r7,r8}
	cmp r0,#0			@(r0: 0, no sprites on the line)
	bleq fs_setst
	beq 8f
	ldr r12,=FS_STATE
	cmp r8,#0			@the copy without sprites is there (BG kept), or made now
	cmpeq r7,#0x400			@(a line noted gets none, fs_render: a scrolling game would
	moveq r0,#1			@make one for every such line of every frame)
	beq 3f
	mov r0,#0
	bl fs_bkline
	mov r0,#1
3:	stmfd sp!,{r0}
	bl fs_sprdraw
	ldmfd sp!,{r0}
	bl fs_setst
8:	ldr r12,=FS_STATE
	mov r0,#1
	str r0,[r12,#FS_DRAWN]
	b 9f
7:	tst r4,#0x100			@kept: the window's line counter as if drawn
	ldrne r0,[r12,#FS_WINLINE]
	addne r0,r0,#1
	strne r0,[r12,#FS_WINLINE]
9:	ldmfd sp!,{r1}
	add r1,r1,#1
	cmp r1,#144
	bne 1b
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_DRAWN]		@(the bitmap is the game's again after its LCD was off)
	cmp r0,#0
	movne r0,#0
	strne r0,[r12,#FS_STALE]
	ldmfd sp!,{pc}

	.pushsection .vram1, "ax", %progbits	@(always in VRAM, and short: 2 cycles an instruction)
fs_idle_hook:	@scanline hook of a frame with nothing to draw: full_line_hook decides again
	ldrb_ r1,scanline		@at line 0
	cmp r1,#0
	ldrne pc,=default_scanlinehook
	ldr pc,=full_line_hook
	.ltorg
	.global ui_icons
ui_icons:	.word 0			@nonzero: the clock menu (ui.c) shows its card as GBA sprites,
					@vbl_display does not write the game's
	.popsection

@----------------------------------------------------------------------------
fs_render:	@draw a line with its sprites (fs_sync_line). in: r1 = line (0-143), FS_RA, FS_RB =
	@its registers (FS_LNEW). Uses r0-r9,r11,r12
@----------------------------------------------------------------------------
	stmfd sp!,{lr}
	bl fs_head
	bl fs_bg
	bl fs_sprsel
	cmp r0,#0
	ldmeqfd sp!,{pc}
	mov r0,#2			@(sprites on it, and no copy without them)
	bl fs_setst
	bl fs_sprdraw
	ldmfd sp!,{pc}

fs_setst:	@the line's sprite state (FS_LREG) = r0. Uses r1-r3,r12
	ldr r12,=FS_STATE
	ldr r1,[r12,#FS_N]
	ldr r2,=FS_LREG+4
	ldr r3,[r2,r1,lsl#3]
	bic r3,r3,#0xC00
	orr r3,r3,r0,lsl#10
	str r3,[r2,r1,lsl#3]
	bx lr

fs_bkline:	@the line's 160 bytes in the bitmap to its place in the back buffer (r0 = 0), or
	@back from there (1). Uses r0-r3,r12
	stmfd sp!,{r4-r10,lr}
	ldr r12,=FS_STATE
	ldr r1,[r12,#FS_N]
	add r2,r1,r1,lsl#1
	add r2,r2,r1,lsl#3
	mov r2,r2,lsl#4
	ldr r3,=FS_BK0+8
	cmp r1,#FS_SPLIT
	ldrge r3,=FS_BK1+8-FS_SPLIT*FS_BKROW
	add r2,r2,r3
	ldr r1,[r12,#FS_DST]
	cmp r0,#0
	moveq r0,r1
	moveq r1,r2
	movne r0,r2
	.rept 5
	ldmia r0!,{r3-r10}
	stmia r1!,{r3-r10}
	.endr
	ldmfd sp!,{r4-r10,pc}

fs_head:	@a line's state for fs_bg, fs_sprsel, fs_sprdraw. in: r1 = line, FS_RA, FS_RB.
	@Uses r0,r2,r5,r9,r12
	ldr r12,=FS_STATE
	ldrb r9,[r12,#FS_RA]		@LCDC
	ldrb_ r0,gbcmode
	ldrb_ r2,sgbmode
	mov r5,#0
	cmp r0,#0
	movne r5,#1			@CGB
	bne 0f
	cmp r2,#0
	movne r5,#2			@SGB
0:
	tst r9,#0x10
	orreq r5,r5,#0x10
	str r1,[r12,#FS_N]
	str r9,[r12,#FS_LCDC]
	str r5,[r12,#FS_FLAGS]
	ldr r0,[r12,#FS_SYNC]
	cmp r0,#0
	rsbeq r2,r1,r1,lsl#4		@the line in the bitmap (line * 240, from column 8)
	moveq r2,r2,lsl#4
	addeq r2,r2,#0x06000000
	addeq r2,r2,#8
	beq 0f
	add r2,r1,r1,lsl#1		@or in the back buffer (line * 176)
	add r2,r2,r1,lsl#3
	mov r2,r2,lsl#4
	ldr r0,=FS_BK0+8
	cmp r1,#FS_SPLIT
	ldrge r0,=FS_BK1+8-FS_SPLIT*FS_BKROW
	add r2,r2,r0
0:	str r2,[r12,#FS_DST]
	bx lr

@----------------------------------------------------------------------------
fs_bg:	@the line's BG and window (after fs_head). Uses r0-r9,r11,r12
@----------------------------------------------------------------------------
	stmfd sp!,{lr}
	ldr r12,=FS_STATE
	ldr r1,[r12,#FS_N]
	ldr r9,[r12,#FS_LCDC]
	ldr r5,[r12,#FS_FLAGS]
	@window on this line? FS_WX0 = its first column (-7..159), else 160
	ldr r4,[r12,#FS_RB]
	mov r7,#160
	tst r4,#0x100
	ldrneb r0,[r12,#FS_RA+3]
	subne r7,r0,#7
	str r7,[r12,#FS_WX0]
	ldr r3,[r12,#FS_RA]		@drawn with these (FS_LREG: LCDC, SCX, SCY, WX; WY, bit 8
	ldr r0,[r12,#FS_WINLINE]	@the window is on this line, bit 9 the BG palettes' second
	mov r4,r4,lsl#22		@set, the window's line from bit 16), as full_line_hook
	mov r4,r4,lsr#22		@compares them
	orr r4,r4,r0,lsl#16
	ldr r2,=FS_LREG
	add r2,r2,r1,lsl#3
	stmia r2,{r3,r4}
	mov r0,#1
	str r0,[r12,#FS_DRAWN]

	@--- BG, as far as the window leaves it visible
	tst r5,#1
	tsteq r9,#1
	beq 5f				@DMG with the BG off: colour 0
	cmp r7,#0
	ble 6f				@all window
	ldrb r0,[r12,#FS_RA+2]		@SCY
	add r0,r0,r1
	and r0,r0,#0xFF
	and r4,r0,#7
	mov r4,r4,lsl#1			@tile row offset
	mov r0,r0,lsr#3
	ldr r2,=XGB_VRAM+0x1800
	tst r9,#0x08
	addne r2,r2,#0x400
	add r0,r2,r0,lsl#5		@map row
	ldrb r1,[r12,#FS_RA+1]		@SCX
	and r3,r1,#7			@fine scroll
	str r3,[r12,#FS_FINE]
	add r2,r7,#3
	mov r2,r2,lsr#2			@words up to the window, straight into the line
	ldr r3,[r12,#FS_DST]
	mov r1,r1,lsr#3
	ldr r6,=0x80808080
	ldr r7,=FS_CBG
	bl fs_call_tiles
	b 6f
5:	ldr r2,[r12,#FS_DST]
	ldr r0,=0x80808080
	mov r3,#40
0:	str r0,[r2],#4
	subs r3,r3,#1
	bne 0b
6:
	@--- window
	ldr r12,=FS_STATE
	ldr r9,[r12,#FS_LCDC]
	ldr r5,[r12,#FS_FLAGS]
	ldr r0,[r12,#FS_WX0]
	cmp r0,#160
	bge 8f
	ldr r7,[r12,#FS_WINLINE]
	add r1,r7,#1
	str r1,[r12,#FS_WINLINE]
	and r4,r7,#7
	mov r4,r4,lsl#1
	mov r7,r7,lsr#3
	and r7,r7,#31
	ldr r2,=XGB_VRAM+0x1800
	tst r9,#0x40
	addne r2,r2,#0x400
	add r0,r2,r7,lsl#5
	ldr r2,[r12,#FS_WX0]
	rsb r2,r2,#167
	mov r2,r2,lsr#3			@tiles to draw: 2 words each
	mov r2,r2,lsl#1
	mov r1,#0
	str r1,[r12,#FS_FINE]
	ldr r3,=FS_WINBUF
	ldr r6,=0x80808080		@DMG: BGP's colours, as the BG (palette 1 holds OBJ0's colours:
					@Top Rank Tennis' court and crowd came out blue and white)
	ldr r7,=FS_CWIN
	bl fs_call_tiles
	mov r0,#0			@a word after the tiles (read by fs_funnel)
	str r0,[r3]
	@onto the line from column max(x0,0), word by word: the first word keeps the BG bytes
	@before x0, the last may run into the unused columns past 160
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_WX0]
	ldr r2,[r12,#FS_DST]
	movs r4,r0
	movmi r4,#0			@first column
	and r6,r4,#3			@BG bytes kept in the first word
	bic r4,r4,#3
	add r2,r2,r4			@first word
	ldr r7,[r2]
	ldr r1,=FS_WINBUF
	add r1,r1,r4
	sub r1,r1,r0			@window byte for it (at most 3 before WINBUF)
	and r0,r1,#3
	bic r1,r1,#3
	rsb r3,r4,#163
	mov r3,r3,lsr#2
	stmfd sp!,{r2,r6,r7}
	bl fs_funnel
	ldmfd sp!,{r2,r6,r7}
	cmp r6,#0
	beq 8f
	ldr r0,[r2]
	mov r6,r6,lsl#3
	mvn r1,#0
	mov r1,r1,lsl r6		@the window's bytes
	and r0,r0,r1
	bic r7,r7,r1
	orr r0,r0,r7
	str r0,[r2]
8:
	@--- CGB without per-line palettes, after the BG palettes' first change in the frame
	@(fs_rec_slow): this line's BG uses banks 0-7
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_RB]
	tst r0,#0x200
	beq 9f
	ldr r2,[r12,#FS_DST]		@BG colours 128+ -> 0+
	ldr r1,=0x80808080
	mov r3,#40
5:	ldr r0,[r2]
	eor r0,r0,r1
	str r0,[r2],#4
	subs r3,r3,#1
	bne 5b
9:
	ldmfd sp!,{pc}

@----------------------------------------------------------------------------
fs_sprsel:	@the line's sprites (after fs_head), at most 10, lowest priority last: FS_SEL,
	@FS_SELN. Out: r0 = how many. Uses r0-r9,r11,r12
@----------------------------------------------------------------------------
	stmfd sp!,{lr}
	ldr r12,=FS_STATE
	ldr r9,[r12,#FS_LCDC]
	ldr r11,[r12,#FS_N]
	tst r9,#4
	moveq r7,#8
	movne r7,#16
	ldr r0,[r12,#FS_RB]		@the OAM of this line (0: line 0's, then after the sprite
	mov r0,r0,lsr#10		@DMAs: Shantae, Moorhuhn 2)
	and r0,r0,#3
	orr r0,r7,r0,lsl#8
	ldr r1,[r12,#FS_SMH]		@which of its sprites are on which line (FS_SMASK: 2 words a
	cmp r1,r0			@line, bit = OAM entry), so a line only reads its own: at the
	beq 0f				@first line drawn, and again when the OAM or the sprite
	str r0,[r12,#FS_SMH]		@height changes (Dragon Warrior III: 8x8 at line 0, 8x16
	mov r0,r0,lsr#8			@below its text box)
	ldr r6,=FS_OAMC
	cmp r0,#1
	ldreq r6,=FS_OAMS
	cmp r0,#2
	ldreq r6,=FS_OAMS2
	ldrhi r6,=FS_OAMS3
	str r6,[r12,#FS_OAMP]
	ldr r2,=FS_SMASK		@from this line on (the lines before are drawn), cleared
	bic r3,r11,#1			@2 lines at a time
	add r2,r2,r3,lsl#3
	rsb r3,r3,#144
	mov r0,#0
	mov r1,#0
1:	stmia r2!,{r0,r1}
	stmia r2!,{r0,r1}
	subs r3,r3,#2
	bne 1b
	mov r5,#0
1:	ldrb r0,[r6,r5]			@Y
	subs r0,r0,#16			@top
	add r1,r0,r7			@bottom
	cmp r1,r11
	ble 3f
	cmp r0,#144
	bge 3f
	cmp r0,r11
	movlt r0,r11
	cmp r1,#144
	movgt r1,#144
	mov r8,r5,lsr#2			@OAM entry
	ldr r2,=FS_SMASK
	add r2,r2,r0,lsl#3
	cmp r8,#32
	addhs r2,r2,#4
	and r8,r8,#31
	mov r3,#1
	mov r8,r3,lsl r8
	sub r1,r1,r0
2:	ldr r3,[r2]
	orr r3,r3,r8
	str r3,[r2],#8
	subs r1,r1,#1
	bne 2b
3:	add r5,r5,#4
	cmp r5,#160
	bne 1b
0:	ldr r6,[r12,#FS_OAMP]
	tst r9,#2			@sprites off on this line (the mask is built either way:
	beq 4f				@Mortal Kombat 4 turns them on at line 14)
	ldr r2,=FS_SMASK		@this line's sprites, at most 10 in OAM order
	add r2,r2,r11,lsl#3
	ldr r8,[r2]			@OAM 0-31
	ldr r2,[r2,#4]			@OAM 32-39
	add r3,r12,#FS_SEL
	mov r4,#0
	mov r5,#0
	mov r0,#2
6:	cmp r8,#0
	beq 7f
5:	movs r8,r8,lsr#1		@(an entry not on the line: there is one after it)
	addcc r5,r5,#4
	bcc 5b
	str r5,[r3,r4,lsl#2]
	add r5,r5,#4
	add r4,r4,#1
	cmp r4,#10
	bne 6b
	b 2f
7:	subs r0,r0,#1
	beq 2f
	mov r8,r2
	mov r5,#128
	b 6b
2:	cmp r4,#0
	beq 4f
	ldr r0,[r12,#FS_FLAGS]
	tst r0,#1
	bne 3f
	@DMG: the sprite with the smaller X wins, then the lower OAM entry: sort by X (stable)
	mov r5,#1
0:	cmp r5,r4
	bhs 3f
	ldr r0,[r3,r5,lsl#2]		@entry
	add r1,r6,r0
	ldrb r1,[r1,#1]			@its X
	mov r2,r5
1:	subs r2,r2,#1
	bmi 2f
	ldr r8,[r3,r2,lsl#2]
	add lr,r6,r8
	ldrb lr,[lr,#1]
	cmp lr,r1
	bls 2f
	add lr,r2,#1
	str r8,[r3,lr,lsl#2]
	b 1b
2:	add r2,r2,#1
	str r0,[r3,r2,lsl#2]
	add r5,r5,#1
	b 0b
3:	str r4,[r12,#FS_SELN]
	mov r0,r4
	ldmfd sp!,{pc}
4:	mov r4,#0
	b 3b

fs_sprdraw:	@fs_sprsel's sprites onto the line, the lowest priority first. Uses r0-r4,r6,r12
	stmfd sp!,{lr}
	ldr r12,=FS_STATE
	add r3,r12,#FS_SEL
	ldr r4,[r12,#FS_SELN]
	ldr r6,[r12,#FS_OAMP]
3:	subs r4,r4,#1
	ldmmifd sp!,{pc}
	ldr r0,[r3,r4,lsl#2]
	add r0,r6,r0
	bl fs_sprite
	b 3b

@----------------------------------------------------------------------------
fs_basecheck:	@line 0 of a frame to draw (fs_line0): what is new since the last frame checked.
	@OAM (FS_OAMCHG) and palettes (FS_PALCHG), whose copies it keeps; tiles and maps
	@(fs_vramcheck). Out: r0 = nonzero for any of them or a register written (FS_REGW,
	@cleared): zero when the frame has nothing to draw. Uses r0-r9,r11,r12
@----------------------------------------------------------------------------
	stmfd sp!,{lr}
	ldr r12,=FS_STATE
	mov r0,#0
	str r0,[r12,#FS_DRAWN]
	mov r11,#0
	ldrb_ r0,gboamdirty		@OAM (the one the game sees, as OAM_R_rom)
	tst r0,#0x80
	ldr_ r1,gb_oam_buffer_writing
	beq 0f
	ldr_ r1,gb_oam_buffer_screen
0:	ldr r2,=FS_OAMC
	bl fs_oamcmp
	mov r7,r11
	str r7,[r12,#FS_OAMCHG]		@sprites to draw again
	mov r11,#0
	ldr r1,=gbc_palette		@palettes (DMG and SGB ones too): only shown (fs_present)
	ldr r2,=FS_PALC
	mov r3,#32
	bl fs_cmpcopy
	ldr r1,=gbc_palette2		@and the copy transfer_palette_ shows (copy_gbc_palette, line
	ldr r2,=FS_PALS			@75) against the one shown last: a frame put on screen in
	mov r3,#32			@the vblank (FS_READY) shows a newer copy than line 0 saw.
1:	ldr r4,[r1],#4			@Beetlejuice fades by swapping two BGPs frame by frame, ended
	ldr r5,[r2],#4			@on the one line 0 had seen last and kept the other on screen
	eor r5,r5,r4
	orr r11,r11,r5
	subs r3,r3,#1
	bne 1b
	str r11,[r12,#FS_PALCHG]
	orr r7,r7,r11
	mov r0,#0
	str r0,[r12,#FS_BASECHG]
	ldr r1,=fs_dmachg		@(tiles changed up to here: their dirty bits, fs_vramcheck)
	str r0,[r1]
	stmfd sp!,{r7}
	bl fs_vramcheck
	ldr r12,=FS_STATE
	stmfd sp!,{r0}
	bl fs_sprmark
	ldmfd sp!,{r0,r7}
	ldr r12,=FS_STATE
	ldr r1,[r12,#FS_REGW]		@registers written since the last frame checked
	mov r2,#0
	str r2,[r12,#FS_REGW]
	orr r0,r0,r1
	orr r0,r0,r7
	ldr r1,[r12,#FS_NSHOW]		@per-line palettes on screen: the game may change those of
	cmp r1,#1			@later lines only (Hugo's sky), which line 0 does not show
	orrhi r0,r0,#1
	ldmfd sp!,{pc}

@----------------------------------------------------------------------------
fs_vramcheck:	@tiles and maps written since the last time (their dirty bits, which this mode
	@clears itself; full screen keeps lcd.s from taking them at line 144, newframe_vblank).
	@The lines that show a map row with a cell or a tile written are marked (fs_rowdirty)
	@and sprites are drawn again (FS_OAMCHG); FS_BASECHG (every line again) only for
	@FS_VCHG or tiles noted by flush_recent_tiles. Out: r0 = nonzero if anything.
	@r12 = FS_STATE. Uses r0-r9,r11,r12
@----------------------------------------------------------------------------
	stmfd sp!,{lr}
	mov r0,#0
	ldr r11,[r12,#FS_VCHG]
	str r0,[r12,#FS_VCHG]
	ldr r1,=dirty_map_words		@64 bytes, a map row each; then DIRTY_TILE_BITS (48, a bit
	ldr r2,[r1,#RECENT_TILENUM-dirty_map_words]	@for 2 tiles, bank 1 from byte 24): equates.h
	orr r11,r11,r2
	str r0,[r1,#RECENT_TILENUM-dirty_map_words]
	mov r3,#16
	mov r6,#0
0:	ldr r2,[r1],#4
	orr r6,r6,r2
	subs r3,r3,#1
	bne 0b
	ldr r2,[r1]			@sprite tiles of the packets' (dma.c, tiles 0-63 of a bank)
	ldr r8,[r1,#0x18]		@written apart from them: the packets registered count as
	orrs r2,r2,r8			@new, as store_dirty_packets (lcd.s) has it; RegisterDmaPackets
	strne r3,[r1,#vram_packets_registered_bank0-DIRTY_TILE_BITS]	@for those not taken yet
	strne r3,[r1,#vram_packets_registered_bank1-DIRTY_TILE_BITS]
	mov r3,#12
	mov r8,#0
0:	ldr r2,[r1],#4
	orr r8,r8,r2
	subs r3,r3,#1
	bne 0b
	cmp r6,#0			@(maps written: the tile row caches are stale)
	ldrne r1,[r12,#FS_GEN]
	addne r1,r1,#1
	strne r1,[r12,#FS_GEN]
	orrs r0,r6,r8
	beq 8f
	cmp r11,#0
	bleq fs_rowdirty
	ldr r12,=FS_STATE
	cmp r8,#0			@tiles: the sprites that show one
	blne fs_sprtiles
	mov r0,#0
	ldr r1,=dirty_map_words
	mov r3,#28
0:	str r0,[r1],#4
	subs r3,r3,#1
	bne 0b
	ldr r1,=VRAM_chr_lastAddr	@VRAM_chr marks a tile again only after this is reset
	mov r2,#0xFF			@(as GetNextTileAndLength_dirty_first does)
	strb r2,[r1]
8:	ldr r0,[r12,#FS_BASECHG]
	orr r0,r0,r11
	str r0,[r12,#FS_BASECHG]
	orr r0,r0,r6
	orr r0,r0,r8
	ldmfd sp!,{pc}

fs_sprtiles:	@fs_vramcheck: tiles were written (DIRTY_TILE_BITS: a bit for 2 tiles, bank 1 from bit
	@192). Sprites are drawn again (FS_OAMCHG) if one of the frame's (FS_OAMC; not one
	@above or below the screen) shows such a tile: a game that animates BG tiles every
	@frame had every line with a sprite drawn again for the same picture (Kirby Tilt 'n'
	@Tumble). With OAMs after sprite DMAs (FS_SNL, FS_SNLP), which are not looked at:
	@always. r12 = FS_STATE. Uses r0-r5,r7,r9
	ldr r0,[r12,#FS_SNL]
	ldr r1,[r12,#FS_SNLP]
	and r0,r0,r1
	mvn r1,#0xFF000000
	cmp r0,r1
	bne 2f
	ldr r2,=DIRTY_TILE_BITS
fs_sprtiles2:	@(fs_pkttiles: the tiles at r2)
	ldr r1,=FS_OAMC
	ldrb_ r5,gbcmode
	ldr r7,=fs_bandtab
	ldr r9,[r12,#FS_OAMCHG]
	mov r3,#40
0:	ldr r0,[r1],#4			@Y, X, tile, attributes
	and r4,r0,#0xFF
	sub r4,r4,#1
	cmp r4,#159
	bhs 1f
	mov r4,r0,lsr#17
	and r4,r4,#0x7F
	tst r0,#0x08000000		@(CGB: VRAM bank 1)
	cmpne r5,#0
	addne r4,r4,#192
	ldrb r0,[r2,r4,lsr#3]
	and r4,r4,#7
	mov r0,r0,lsr r4
	tst r0,#1
	ldrneb r4,[r1,#-4]		@its lines
	ldrne r4,[r7,r4,lsl#2]
	orrne r9,r9,r4
1:	subs r3,r3,#1
	bne 0b
	str r9,[r12,#FS_OAMCHG]
	bx lr
2:	mvn r0,#0
	str r0,[r12,#FS_OAMCHG]
	bx lr

fs_sprmark:	@lines drawn as they start (FS_SYNC) and sprites to draw again (FS_OAMCHG): the lines
	@with sprites, now (the OAM of line 0, 16 lines a sprite) or as they were drawn, are
	@marked like fs_rowdirty's; the others are kept. A frame with OAMs after sprite DMAs
	@(FS_SNLP): every line. Only in FS_OAMCHG's lines. r12 = FS_STATE. Uses r0-r6
	ldr r0,[r12,#FS_SYNC]
	cmp r0,#0
	ldrne r5,[r12,#FS_OAMCHG]
	cmpne r5,#0
	bxeq lr
	ldr r0,[r12,#FS_SNLP]
	mvn r1,#0xFF000000
	cmp r0,r1
	strne r12,[r12,#FS_BASECHG]
	bxne lr
	ldr r2,=FS_LREG+4
	mov r3,#0
1:	ldr r0,[r2],#8
	mov r1,r3,lsr#3
	mov r1,r5,lsr r1
	tst r1,#1
	tstne r0,#0xC00
	orrne r0,r0,#0x1000
	strne r0,[r2,#-8]
	add r3,r3,#1
	cmp r3,#144
	bne 1b
	ldr r4,=FS_OAMC
	ldr r6,=fs_bandtab
	mov r3,#40
2:	ldrb r1,[r4],#4			@Y: lines Y-16 to Y-1
	ldr r0,[r6,r1,lsl#2]
	tst r0,r5
	beq 4f
	subs r0,r1,#16
	movmi r0,#0
	cmp r1,#144
	movhi r1,#144
	subs r1,r1,r0
	ble 4f
	ldr r2,=FS_LREG+4
	add r2,r2,r0,lsl#3
3:	ldr r0,[r2]
	orr r0,r0,#0x1000
	str r0,[r2],#8
	subs r1,r1,#1
	bne 3b
4:	subs r3,r3,#1
	bne 2b
	bx lr

fs_tilesnow:	@fs_rec_slow at line r1: the CPU wrote tiles since the last line (r0 nonzero) or up to
	@it (FS_TBURST). Lines drawn as they start (FS_SYNC): while it writes, the lines are
	@drawn (marked here); at the first line without, the lines that show what it wrote, or
	@sprites, are marked (fs_vramcheck) and the others kept. That twice a frame; a game
	@that writes at more places has every line after them noted, as in a frame fs_burst
	@would draw (which is not drawn then, fs_line144), and for the next 30 frames from the
	@first write on (FS_EVP). r12 = FS_STATE. Uses r0-r9,r11,r12
	stmfd sp!,{lr}
	mov r2,#0
	str r2,[r12,#FS_TEV]
	cmp r0,#0
	ldrne r2,=VRAM_chr_lastAddr	@(seen: the next write shows again)
	movne r3,#0xFF
	strneb r3,[r2]
	ldr r2,[r12,#FS_SYNC]
	cmp r2,#0
	beq 0f
	ldr r2,[r12,#FS_EVP]
	cmp r2,#0
	bgt 0f
	cmp r1,#128			@(or too far down to be worth it)
	blo 1f
0:	mov r2,#0
	str r2,[r12,#FS_TBURST]
	str r12,[r12,#FS_BASECHG]
	ldmfd sp!,{pc}
1:	cmp r0,#0
	beq 3f
	ldr r0,[r12,#FS_EVN]
	cmp r0,#2
	bhs 2f
	str r12,[r12,#FS_TBURST]
	ldr r2,=FS_LREG+4
	ldr r0,[r2,r1,lsl#3]
	orr r0,r0,#0x1000
	str r0,[r2,r1,lsl#3]
	ldmfd sp!,{pc}
2:	mov r0,#60			@the third place (line 0 counts twice a frame)
	str r0,[r12,#FS_EVP]
	b 0b
3:	str r0,[r12,#FS_TBURST]		@written up to the last line
	ldr r0,[r12,#FS_EVN]
	add r0,r0,#1
	str r0,[r12,#FS_EVN]
	bl fs_vramcheck
	ldr r12,=FS_STATE
	bl fs_sprmark
	ldmfd sp!,{pc}

fs_rowdirty:	@marks (FS_LREG, bit 12 of the 2nd word: full_line_hook then notes the line) the
	@lines whose BG or window, as they were drawn, shows a map row with a cell written or
	@a tile written. A map row is looked at once (r9, r11: rows done of the maps at 9800
	@and 9C00; r4, r5: those found written). Keeps r6, r8, r11. Uses r0-r5,r7,r9,r12
	stmfd sp!,{r6,r8,r11,lr}
	ldr r0,=DIRTY_TILE_BITS		@the tiles written by tile number, a bit for 2, for each
	ldr r1,=FS_DTILES		@VRAM bank (16 bytes): numbers 0-127 are tiles 256-383 too
	mov r2,#2			@(bytes 16-23), with the other addressing
0:	ldmia r0!,{r3-r8}
	orr r3,r3,r7
	orr r4,r4,r8
	stmia r1!,{r3-r6}
	subs r2,r2,#1
	bne 0b
	sub r1,r1,#32			@and which sixteens of tile numbers have one written, in
	mov r4,#0			@either bank (bit n: 16n..16n+15): fs_roweval passes over
	mov r2,#0			@the other cells
0:	ldrb r3,[r1,r2]
	add r12,r1,#16
	ldrb r12,[r12,r2]
	orrs r3,r3,r12
	movne r3,#1
	orrne r4,r4,r3,lsl r2
	add r2,r2,#1
	cmp r2,#16
	bne 0b
	stmfd sp!,{r4}			@(fs_roweval: [sp,#28] there)
	mov r4,#0
	mov r5,#0
	mov r9,#0
	mov r11,#0
	mov r7,#0
	ldr r0,=FS_LREG
	ldr r12,[r0]
	mvn r12,r12			@r12: the registers of the line above, r3: its BG written
1:	ldr r0,=FS_LREG
	add r0,r0,r7,lsl#3
	ldmia r0,{r6,r8}
	cmp r6,r12			@the registers of the line above, no window and the same
	bne 4f				@map row (SCY + line): as that one. 7 lines of 8
	tst r8,#0x100
	bne 4f
	add r1,r7,r6,lsr#16
	tst r1,#7
	beq 4f
	cmp r3,#0
	bne 2f
	b 3f
4:	mov r1,r6,lsr#16		@BG: map row of SCY + line, map by LCDC bit 3
	and r1,r1,#0xFF
	add r1,r1,r7
	mov r1,r1,lsr#3
	and r1,r1,#31
	mov r0,r6,lsr#3
	and r0,r0,#1
	bl fs_rowtest
	mov r12,r6
	movne r3,#1
	moveq r3,#0
	bne 2f
	tst r8,#0x100			@window: map row of its line, map by LCDC bit 6
	beq 3f
	mov r1,r8,lsr#19
	and r1,r1,#31
	mov r0,r6,lsr#6
	and r0,r0,#1
	bl fs_rowtest
	mov r12,r6
	mov r3,#0
	beq 3f
2:	orr r8,r8,#0x1000
	ldr r0,=FS_LREG+4
	str r8,[r0,r7,lsl#3]
3:	add r7,r7,#1
	cmp r7,#144
	bne 1b
	add sp,sp,#4
	ldmfd sp!,{r6,r8,r11,pc}

fs_rowtest:	@r0 = map (0: 9800, 1: 9C00), r1 = its row. Out: ne if written. Uses r0-r3,r12
	mov r2,#1
	mov r2,r2,lsl r1
	cmp r0,#0
	bne 1f
	tst r9,r2
	bne 0f
	orr r9,r9,r2
	mov r3,lr
	bl fs_roweval
	mov lr,r3
	orrne r4,r4,r2
0:	tst r4,r2
	bx lr
1:	tst r11,r2
	bne 0f
	orr r11,r11,r2
	mov r3,lr
	bl fs_roweval
	mov lr,r3
	orrne r5,r5,r2
0:	tst r5,r2
	bx lr

fs_roweval:	@r0 = map, r1 = row: ne if one of its 32 cells was written, or shows a tile that
	@was (with either tile addressing: tiles 0-127 are 256-383 too; CGB: the attributes'
	@VRAM bank). Keeps r2-r11. Uses r0,r1,r12
	stmfd sp!,{r2-r8}
	add r3,r1,r0,lsl#5
	ldr r2,=dirty_map_words
	ldrb r2,[r2,r3]
	cmp r2,#0
	bne 9f
	ldr r2,=XGB_VRAM+0x1800
	add r2,r2,r3,lsl#5
	ldr r4,=FS_DTILES
	ldr r5,[sp,#28]			@(fs_rowdirty's sixteens)
	cmp r5,#0
	beq 9f				@no tile written
	mov r12,#1
	mov r3,#28
4:	ldr r0,[r2,r3]			@4 cells at a time: the sixteens of their tiles. Most rows
	mov r1,r0,lsr#28		@of most games show none of a sixteen written (Kirby Tilt
	mov r8,r12,lsl r1		@'n' Tumble: 1 cell in 170)
	mov r1,r0,lsr#20
	and r1,r1,#15
	orr r8,r8,r12,lsl r1
	mov r1,r0,lsr#12
	and r1,r1,#15
	orr r8,r8,r12,lsl r1
	mov r1,r0,lsr#4
	and r1,r1,#15
	orr r8,r8,r12,lsl r1
	tst r8,r5
	bne 5f
6:	subs r3,r3,#4
	bpl 4b
	cmp r0,r0
9:	ldmfd sp!,{r2-r8}
	bx lr
5:	add r3,r3,#3			@one of them: the 4 cells one by one
	mov r8,#4
1:	ldrb r0,[r2,r3]
	mov r1,r0,lsr#4
	tst r5,r12,lsl r1
	beq 3f
	mov r6,r4
	ldrb_ r1,gbcmode
	cmp r1,#0
	beq 2f
	add r1,r2,#0x2000
	ldrb r1,[r1,r3]
	tst r1,#8
	addne r6,r4,#16
2:	mov r1,r0,lsr#1
	and r1,r1,#7
	ldrb r7,[r6,r0,lsr#4]
	tst r7,r12,lsl r1
	bne 9b
3:	sub r3,r3,#1
	subs r8,r8,#1
	bne 1b
	add r3,r3,#1
	b 6b
	.ltorg

fs_copyback:	@the lines noted for the frame from the back buffer to the bitmap (full_vblank; here,
	@not in ROM with it: 144 lines of 10 instructions). Uses r0-r3,r12
	stmfd sp!,{r4-r11}
	ldr r12,=FS_STATE
	ldr r11,[r12,#FS_STAMP]
	ldr r0,=FS_BK0+8
	ldr r1,=0x06000008
	ldr r2,=FS_LNEW+4
	mov r3,#0
1:	ldr r4,[r2],#8
	eor r4,r4,r11
	movs r4,r4,lsr#12
	bne 2f
	.rept 5
	ldmia r0!,{r4-r10,r12}
	stmia r1!,{r4-r10,r12}
	.endr
	sub r0,r0,#160
	sub r1,r1,#160
2:	add r0,r0,#FS_BKROW
	add r1,r1,#FS_ROW
	add r3,r3,#1
	cmp r3,#FS_SPLIT
	ldreq r0,=FS_BK1+8
	cmp r3,#144
	bne 1b
	ldmfd sp!,{r4-r11}
	bx lr
	.ltorg

	.pushsection .text	@(read for the entries that changed: in ROM)
	.align 2
fs_bandtab:	@FS_OAMCHG's bits for a sprite with OAM Y: lines Y-16 to Y-1 (16 high or 8), 8 lines a bit
	.set fs_bt_y, 0
	.rept 256
	.if (fs_bt_y == 0) || (fs_bt_y >= 160)
	.word 0
	.else
	.if fs_bt_y > 16
	.set fs_bt_t, (fs_bt_y - 16) >> 3
	.else
	.set fs_bt_t, 0
	.endif
	.if fs_bt_y > 144
	.set fs_bt_b, 17
	.else
	.set fs_bt_b, (fs_bt_y - 1) >> 3
	.endif
	.word (2 << fs_bt_b) - (1 << fs_bt_t)
	.endif
	.set fs_bt_y, fs_bt_y + 1
	.endr
	.popsection

fs_oamcmp:	@the OAM at r1 vs the one kept at r2, copied there; r11 |= the lines (FS_OAMCHG) of
	@the entries that differ, as they were and as they are. Uses r1-r6
	ldr r6,=fs_bandtab
	mov r3,#40
1:	ldr r4,[r1],#4
	ldr r5,[r2],#4
	cmp r4,r5
	bne 2f
3:	subs r3,r3,#1
	bne 1b
	bx lr
2:	str r4,[r2,#-4]
	and r4,r4,#0xFF
	and r5,r5,#0xFF
	ldr r4,[r6,r4,lsl#2]
	ldr r5,[r6,r5,lsl#2]
	orr r11,r11,r4
	orr r11,r11,r5
	b 3b

fs_cmpcopy:	@r3 words at r1 vs r2, copied there; r11 |= the differences
1:	ldr r4,[r1],#4
	ldr r5,[r2]
	eor r5,r5,r4
	orr r11,r11,r5
	str r4,[r2],#4
	subs r3,r3,#1
	bne 1b
	bx lr

@----------------------------------------------------------------------------
fs_call_tiles:	@a row of tiles. in: r0 = map row, r1 = first column, r2 = words out, r3 = out,
	@r4 = row offset in the tile (0-14), r5 = FS_FLAGS, r6 = DMG colour base (4 bytes), r7 =
	@its tile row cache (FS_CBG/FS_CWIN), FS_FINE = the first byte of the first tile (0-7).
	@Out: r3 = past the words. Uses r0-r9,r11,r12. Writes up to 2 words before the output
	@and one after it
	@The cache holds the 22 tiles from the first column on as the address of the tile's row 0
	@(VRAM bank included; bit 0 H flip, bit 1 V flip) and its colour base, made again when
	@the map row, the first column, the tile addressing or the maps (FS_GEN) change: the 8
	@lines of a tile row only read their pixels (fs_tiles_line, IWRAM).
@----------------------------------------------------------------------------
	stmfd sp!,{r10,lr}
	ldr r12,=FS_STATE
	ldr r8,[r12,#FS_GEN]
	and r1,r1,#31
	orr r9,r0,r1			@map row | first column | 8800 addressing
	tst r5,#0x10
	orrne r9,r9,#0x80000000
	ldmdb r7,{r10,r11}
	cmp r10,r9
	cmpeq r11,r8
	beq 2f
	str r9,[r7,#-8]			@new key
	str r8,[r7,#-4]
	stmfd sp!,{r2-r4}
	tst r5,#0x10
	movne r2,#0x80
	moveq r2,#0
	ldr r12,=XGB_VRAM
	add r3,r0,#0x2000		@attributes
	ldr r11,=fs_attrbase
	mov r4,#22
	mov r10,r7
1:	ldrb r8,[r0,r1]
	eor r8,r8,r2
	add r8,r8,r2			@8800 addressing: 0-127 are tiles 256-383
	add r8,r12,r8,lsl#4
	mov r9,r6
	tst r5,#3
	beq 0f
	ldrb lr,[r3,r1]			@CGB/SGB: attributes (SGB: palettes in bank 1, sgbattr.c)
	tst lr,#0x08
	addne r8,r8,#0x2000		@VRAM bank 1
	tst lr,#0x20
	orrne r8,r8,#1			@H flip
	tst lr,#0x40
	orrne r8,r8,#2			@V flip
	ldr r9,[r11,lr,lsl#2]		@colour base
0:	stmia r10!,{r8,r9}
	add r1,r1,#1
	and r1,r1,#31
	subs r4,r4,#1
	bne 1b
	ldmfd sp!,{r2-r4}
2:	b_long fs_tiles_line

	.pushsection .iwram.3, "ax", %progbits	@the renderer's inner loops: twice as fast as from VRAM
fs_tiles_line:	@fs_call_tiles from its cache, shifted by FS_FINE bytes as it goes: each tile's
	@8 bytes make 2 words out of the last word and them. The first 1-2 words (before the
	@first byte wanted) go to the 2 words before the output
	ldr r12,=FS_STATE
	ldr r6,[r12,#FS_FINE]
	add r1,r3,r2,lsl#2		@end of the output
	mov r5,r6,lsr#2
	add r5,r5,#1
	sub r3,r3,r5,lsl#2		@1 word (fine 0-3) or 2 words (4-7) before it
	add r10,r2,r5
	add r10,r10,#1
	mov r10,r10,lsr#1		@tiles: 2 words each
	and r6,r6,#3
	mov r5,r6,lsl#3			@right shift (bits)
	rsb r6,r5,#32			@left shift (32: none, the word is 0)
	mov r2,#0			@the last word, shifted
	ldr r12,=fs_tab
1:	ldmia r7!,{r8,r11}		@row 0 and flips, colour base
	tst r8,#3
	bne 5f
	ldrh r9,[r8,r4]
4:	and r8,r9,#0xFF
	add r8,r12,r8,lsl#3
	bic r9,r9,#0xFF
	add r9,r12,r9,lsr#5
	ldmia r8,{r0,r8}
	ldmia r9,{r9,lr}
	subne r12,r12,#2048		@(after an H flipped tile: fs_tab again)
	orr r0,r0,r9,lsl#1
	orr r8,r8,lr,lsl#1
	add r0,r0,r11			@the tile's 8 bytes: r0, r8
	add r8,r8,r11
	orr r9,r2,r0,lsl r6		@the last word and the first
	mov lr,r0,lsr r5		@the first and the second
	orr lr,lr,r8,lsl r6
	mov r2,r8,lsr r5
	stmia r3!,{r9,lr}
	subs r10,r10,#1
	bne 1b
	mov r3,r1
	ldmfd sp!,{r10,pc}
5:	bic r9,r8,#3			@flipped: V from the last row up, H by fs_tabr
	tst r8,#2
	rsbne lr,r4,#14
	moveq lr,r4
	ldrh r9,[r9,lr]
	tst r8,#1
	addne r12,r12,#2048
	b 4b

fs_spr_put:	@fs_sprite: 3 words of sprite pixels (r2, r11, r9: bytes 0-3) onto the line at r6.
	@r5 = their colour base (4 bytes), r7 = $01010101, r1 = 0 on top, 1 only over BG
	@colour 0 and other sprites, 2 the same or over BG tiles without the priority bit.
	@Uses r0,r2-r4,r6,r8,r11,r12
	mov r4,#3
1:	cmp r2,#0
	beq 3f
	ldr r12,[r6]
	add r3,r2,r7
	add r3,r3,r7,lsl#1
	and r3,r7,r3,lsr#2		@1 for each pixel of the sprite
	cmp r1,#1
	blo 2f
	orr r0,r12,r12,lsr#1		@(bit 0 of a byte: its BG colour is not 0)
	mvn r0,r0
	orr r0,r0,r12,lsr#2		@(a sprite's pixel)
	mvnhi r8,r12
	orrhi r0,r0,r8,lsr#3		@(no priority bit)
	and r3,r3,r0
2:	rsb r3,r3,r3,lsl#8		@$FF for each pixel drawn
	add r0,r2,r5
	eor r0,r0,r12
	and r0,r0,r3
	eor r12,r12,r0
	str r12,[r6]
3:	add r6,r6,#4
	mov r2,r11
	mov r11,r9
	subs r4,r4,#1
	bne 1b
	bx lr
	.ltorg
	.popsection

@----------------------------------------------------------------------------
fs_funnel:	@r3 words to r2 from byte r0 (0-7) of the words at r1. Uses r4,r5,r12
@----------------------------------------------------------------------------
	bic r12,r0,#3
	add r1,r1,r12
	ands r0,r0,#3
	beq 2f
	mov r0,r0,lsl#3
	rsb r12,r0,#32
	ldr r4,[r1],#4
1:	ldr r5,[r1],#4
	mov r4,r4,lsr r0
	orr r4,r4,r5,lsl r12
	str r4,[r2],#4
	mov r4,r5
	subs r3,r3,#1
	bne 1b
	bx lr
2:	ldr r4,[r1],#4
	str r4,[r2],#4
	subs r3,r3,#1
	bne 2b
	bx lr

@----------------------------------------------------------------------------
fs_sprite:	@one sprite on the line. in: r0 = its OAM entry. Uses r0-r2,r12
@----------------------------------------------------------------------------
	stmfd sp!,{r3-r9,r11,lr}
	ldr r12,=FS_STATE
	ldr r11,[r12,#FS_N]
	ldr r9,[r12,#FS_LCDC]
	ldr r7,[r12,#FS_FLAGS]
	ldrb r1,[r0]			@Y
	ldrb r2,[r0,#2]			@tile
	ldrb r3,[r0,#3]			@attributes
	ldrb r4,[r0,#1]			@X
	@palette -> r5 = colour base
	tst r7,#1
	andne r5,r3,#7			@CGB
	bne 5f
	mov r5,r3,lsr#4
	and r5,r5,#1			@OBP0/OBP1
	tst r7,#2
	beq 5f
	sub r12,r1,#12			@SGB: palette 2n/2n+1 of the cell under the centre
	tst r9,#4			@(as sgb_attr_sprites)
	addne r12,r12,#4
	bic r12,r12,r12,asr#31		@(below 0: 0)
	cmp r12,#143
	movgt r12,#143
	mov r12,r12,lsr#3
	add r12,r12,r12,lsl#2
	mov r12,r12,lsl#2
	subs lr,r4,#4
	movlt lr,#0
	cmp lr,#159
	movgt lr,#159
	add r12,r12,lr,lsr#3
	ldr lr,=SGB_ATTRIBUTES
	ldrb r12,[lr,r12]
	add r5,r5,r12,lsl#1
5:	mov r5,r5,lsl#4
fs_opl_ins:
	add r5,r5,#0x84			@(fs_opl_patch: b fs_opl_tramp while OBJ palettes have other sets)
fs_opl_back:
	@the row
	sub r1,r11,r1
	add r1,r1,#16
	tst r9,#4
	moveq r6,#7			@height - 1
	movne r6,#15
	bicne r2,r2,#1
	tst r3,#0x40
	rsbne r1,r1,r6
	tst r9,#4
	addne r2,r2,r1,lsr#3
	and r1,r1,#7
	ldr r6,=XGB_VRAM
	add r6,r6,r2,lsl#4
	tst r7,#1
	tstne r3,#8
	addne r6,r6,#0x2000
	add r6,r6,r1,lsl#1
	ldrh r6,[r6]
	ldr lr,=fs_tab
	tst r3,#0x20
	addne lr,lr,#2048
	and r2,r6,#0xFF
	mov r6,r6,lsr#8
	add r2,lr,r2,lsl#3
	add r6,lr,r6,lsl#3
	ldmia r2,{r2,r11}
	ldmia r6,{r6,lr}
	orr r2,r2,r6,lsl#1		@pixels 0-3
	orr r11,r11,lr,lsl#1		@pixels 4-7
	@onto the line: bitmap column X (the picture is in columns 8-167; a sprite partly off
	@it writes columns that are never shown)
	cmp r4,#0
	cmpne r4,#168
	bhs 0f				@(X 0 or 168+: not on the screen)
	mov r1,#0			@on top: DMG without the attribute's bit 7, CGB with the
	tst r7,#1			@master priority off (LCDC bit 0)
	beq 7f
	tst r9,#1
	beq 9f
	mov r1,#2			@CGB: under BG colours 1-3 of tiles with the priority bit,
7:	tst r3,#0x80			@with bit 7 under all BG colours 1-3 (never under a
	movne r1,#1			@sprite's pixel)
9:	ldr r6,=FS_STATE
	ldr r6,[r6,#FS_DST]
	sub r6,r6,#8
	and r0,r4,#3
	bic r4,r4,#3
	add r6,r6,r4			@the first word
	orr r5,r5,r5,lsl#8
	orr r5,r5,r5,lsl#16
	mov r9,#0
	movs r0,r0,lsl#3
	beq 8f
	rsb r3,r0,#32
	mov r9,r11,lsr r3
	mov r11,r11,lsl r0
	orr r11,r11,r2,lsr r3
	mov r2,r2,lsl r0
8:	ldr r7,=0x01010101
	mov lr,pc
	ldr pc,=fs_spr_put
0:	ldmfd sp!,{r3-r9,r11,pc}
fs_opl_tramp:
	ldr pc,fs_opl_adr
fs_opl_adr:	.word fs_opl

@----------------------------------------------------------------------------
fs_palline:	@per-line palettes at the start of line r1 (1-143): the palettes of the line above,
	@which are those before this line's first write if it had one already (FS_PAL0, and the
	@palettes as they are stay to be recorded: FS_PALW). Line 143's own too. r1 is kept.
	@Uses r0,r2-r9,r11,r12
@----------------------------------------------------------------------------
	stmfd sp!,{r1,lr}
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_SNAPL]
	cmp r0,r1
	addeq r0,r12,#FS_PAL0
	ldrne r0,=gbc_palette
	movne r2,#0
	strne r2,[r12,#FS_PALW]
	sub r1,r1,#1
	bl fs_palrec
	ldr r1,[sp]
	cmp r1,#143
	ldmnefd sp!,{r1,pc}
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_PALW]
	cmp r0,#0
	ldmeqfd sp!,{r1,pc}
	mov r0,#0
	str r0,[r12,#FS_PALW]
	ldr r0,=gbc_palette
	bl fs_palrec
	ldmfd sp!,{r1,pc}

@----------------------------------------------------------------------------
fs_palrec:	@per-line palettes: the BG palettes a line is drawn with, a new entry
	@(FS_RECB) with those that differ from the last entry. in: r0 = the palettes (64
	@bytes), r1 = line. Uses r0-r9,r11,r12
@----------------------------------------------------------------------------
	ldr r12,=FS_STATE
	add r4,r12,#FS_PAL1		@the palettes as of the last entry
	cmp r1,#0
	bne 2f
	ldr r3,[r12,#FS_RECB]		@line 0: entry 0, all palettes
	add r5,r3,#4
	.rept 4
	ldmia r0!,{r6-r9}
	stmia r4!,{r6-r9}
	stmia r5!,{r6-r9}
	.endr
	ldr r2,=0x0044FF00		@line 0, all 8, 68 bytes
	str r2,[r3]
	str r5,[r12,#FS_RECP]
	mov r2,#1
	str r2,[r12,#FS_NREC]
	bx lr
2:	ldr r3,[r12,#FS_RECP]
	ldr r2,[r12,#FS_RECB]
	add r2,r2,#FS_LPBYTES - 0x100	@room for one more entry and the end
	cmp r3,r2
	bxhi lr				@full: the last entry stays on to the end
	add r5,r3,#4
	mov r6,#0
	ldmia r0!,{r7,r8}
	ldmia r4,{r9,r11}
	cmp r7,r9
	cmpeq r8,r11
	stmneia r4,{r7,r8}
	stmneia r5!,{r7,r8}
	orrne r6,r6,#1
	add r4,r4,#8
	ldmia r0!,{r7,r8}
	ldmia r4,{r9,r11}
	cmp r7,r9
	cmpeq r8,r11
	stmneia r4,{r7,r8}
	stmneia r5!,{r7,r8}
	orrne r6,r6,#2
	add r4,r4,#8
	ldmia r0!,{r7,r8}
	ldmia r4,{r9,r11}
	cmp r7,r9
	cmpeq r8,r11
	stmneia r4,{r7,r8}
	stmneia r5!,{r7,r8}
	orrne r6,r6,#4
	add r4,r4,#8
	ldmia r0!,{r7,r8}
	ldmia r4,{r9,r11}
	cmp r7,r9
	cmpeq r8,r11
	stmneia r4,{r7,r8}
	stmneia r5!,{r7,r8}
	orrne r6,r6,#8
	add r4,r4,#8
	ldmia r0!,{r7,r8}
	ldmia r4,{r9,r11}
	cmp r7,r9
	cmpeq r8,r11
	stmneia r4,{r7,r8}
	stmneia r5!,{r7,r8}
	orrne r6,r6,#16
	add r4,r4,#8
	ldmia r0!,{r7,r8}
	ldmia r4,{r9,r11}
	cmp r7,r9
	cmpeq r8,r11
	stmneia r4,{r7,r8}
	stmneia r5!,{r7,r8}
	orrne r6,r6,#32
	add r4,r4,#8
	ldmia r0!,{r7,r8}
	ldmia r4,{r9,r11}
	cmp r7,r9
	cmpeq r8,r11
	stmneia r4,{r7,r8}
	stmneia r5!,{r7,r8}
	orrne r6,r6,#64
	add r4,r4,#8
	ldmia r0!,{r7,r8}
	ldmia r4,{r9,r11}
	cmp r7,r9
	cmpeq r8,r11
	stmneia r4,{r7,r8}
	stmneia r5!,{r7,r8}
	orrne r6,r6,#128
	add r4,r4,#8
	cmp r6,#0
	bxeq lr				@the same
	ldr r2,=1135			@GBA line: (g*1135 + 1013) >> 10
	mul r2,r1,r2
	add r2,r2,#1012
	add r2,r2,#1
	mov r2,r2,lsr#10
	mov r2,r2,lsl#24
	sub r7,r5,r3			@size
	orr r2,r2,r7,lsl#16
	orr r2,r2,r6,lsl#8
	orr r2,r2,r1
	str r2,[r3]
	str r5,[r12,#FS_RECP]
	ldr r2,[r12,#FS_NREC]
	add r2,r2,#1
	str r2,[r12,#FS_NREC]
	bx lr

@----------------------------------------------------------------------------
fs_ff69:	@FF69 (BCPD) with per-line palettes (io_write_tbl, full_enter): the first write
	@for a line (scanline, +1 in HBlank, as FF69_W) keeps the palettes before it for the
	@line above (fs_render). r0 = value, kept; r1,r2,r12 free (r3-r9: the GB registers)
@----------------------------------------------------------------------------
	ldrb_ r2,scanline
	ldr_ r1,scanline_oam_position
	cmp cycles,r1
	addmi r2,r2,#1
	ldr r12,=FS_STATE
	str r12,[r12,#FS_PALW]
	str r12,[r12,#FS_EVT]
	ldr r1,[r12,#FS_SNAPL]
	cmp r1,r2
	ldreq pc,=FF69_W_write
	adr r1,0f
	b fs_snap
0:	ldr pc,=FF69_W_write

	.pushsection .text
d1h_fs:	@lcd.s _D1h/_C1h, FF69 not theirs. r2 = its handler, r0 = the line the run's writes are for:
	@after fs_ff69's first write for that line (FS_SNAPL; FS_PALW and FS_EVT stay set until the
	@line is recorded) the rest of the run goes as in the normal picture. r12 is kept
	ldr lr,=fs_ff69
	cmp r2,lr
	ldreq r2,=FS_STATE
	ldreq r2,[r2,#FS_SNAPL]
	cmpeq r2,r0
	ldreq pc,=d1h_ok
	ldr pc,=d1h_plain
h36_fs:	@the same for _36h
	ldr lr,=fs_ff69
	cmp r2,lr
	ldreq r2,=FS_STATE
	ldreq r2,[r2,#FS_SNAPL]
	cmpeq r2,r0
	ldreq pc,=h36_ok
	ldr pc,=_36
	.ltorg
	.popsection

fs_ff47:	@FF47 (BGP) with per-line palettes: as fs_ff69 (DMG, SGB: BGP makes the BG
	@palettes)
	ldrb_ r2,scanline
	ldr_ r1,scanline_oam_position
	cmp cycles,r1
	addmi r2,r2,#1
	ldr r12,=FS_STATE
	str r12,[r12,#FS_PALW]
	str r12,[r12,#FS_EVT]
	ldr r1,[r12,#FS_SNAPL]
	cmp r1,r2
	ldreq pc,=FF47_W
	adr r1,0f
	b fs_snap
0:	ldr pc,=FF47_W

fs_snap:	@r2 = line of the write, r12 = FS_STATE: the palettes before it. Returns to r1
	str r2,[r12,#FS_SNAPL]
	stmfd sp!,{r3-r6}
	ldr r2,=gbc_palette
	add r12,r12,#FS_PAL0
	.rept 4
	ldmia r2!,{r3-r6}
	stmia r12!,{r3-r6}
	.endr
	ldmfd sp!,{r3-r6}
	bx r1

@LCDC, SCY, SCX, WY, WX (io_write_tbl, full_enter): a write that changes one makes the next
@frame checked draw its lines (FS_REGW). r0 = value, kept; r1,r2,r12 free
	.macro fs_regw reg entry
	ldrb_ r1,\reg
	cmp r0,r1
	bxeq lr
	ldr r12,=FS_STATE
	str r12,[r12,#FS_REGW]
	ldr pc,=\entry
	.endm
fs_w40:	fs_regw lcdctrl fs_w40t
fs_w42:	fs_regw scrollY fs_w42t
fs_w43:	fs_regw scrollX fs_w43t
fs_w4a:	fs_regw windowY FF4A_W_
fs_w4b:	fs_regw windowX FF4B_W_

	.pushsection .text		@(.vramfs is full; the HBlank's writes leave after 3 instructions)
fs_w40t:	@LCDC changed (fs_w40): the tile data or the BG map alone (bits 4, 3), before the
	@line's HBlank: this line is drawn with it, as SCY and SCX below. Frommer's Travel Guide
	@switches the tile data at LY 96 by LYC interrupt, every frame: the line was drawn with
	@the tiles of the lines above (a dashed line, or a row of pixels wrong under its text)
	ldrb_ r1,lcdctrl		@(FF40W_entry takes the old value in r1)
	eor r2,r1,r0
	bics r2,r2,#0x18
	ldrne pc,=FF40W_entry
	ldr r2,[r12,#FS_SYNC]		@lines drawn as they start are drawn again for it (fs_scroll_now):
	cmp r2,#0			@only for the tile data. Logical (U) switches the BG map on every
	beq 1f				@second line, 60 times a frame, and writes HDMA all the while:
	eor r2,r1,r0			@60 lines drawn twice were 34k cycles a frame (71 -> 66 % of
	tst r2,#0x10			@full speed), with nothing to see for it
	ldreq pc,=FF40W_entry
1:	ldr_ r2,scanline_oam_position
	cmp cycles,r2
	ldrmi pc,=FF40W_entry
	adr r1,0f
	mov r2,#0
	b fs_scroll_now
0:	ldrb_ r1,lcdctrl
	ldr pc,=FF40W_entry
fs_w42t:	@SCY changed (fs_w42). r0 = value, kept; r1,r2 free, r12 = FS_STATE
	ldr_ r1,scanline_oam_position
	cmp cycles,r1
	ldrmi pc,=FF42W_entry		@in the HBlank: from the next line on
	ldr r1,=FF42W_entry
	mov r2,#16
	b fs_scroll_now
fs_w43t:	@SCX changed (fs_w43)
	ldr_ r1,scanline_oam_position
	cmp cycles,r1
	ldrmi pc,=FF43W_entry
	ldr r1,=FF43W_entry
	mov r2,#8
fs_scroll_now:	@SCY/SCX (or LCDC, fs_w40t) written in lines 1-143 of a frame to draw, before the line's HBlank (as
	@tobuffer counts it): the line is drawn with the new value, as in the normal picture.
	@full_line_hook noted the line's registers as it started (or kept the line as drawn).
	@Super Mario Land writes SCX=0 for its status bar at LY 1 in the frames that write a map
	@column in the VBlank: the bar's second pixel row was drawn with the playfield's SCX.
	@Lines drawn as they start (FS_SYNC): not for SCY/SCX. r0 = value, kept; r1 = the write's handler,
	@r2 = the register's bit in FS_LNEW's first word, r12 = FS_STATE
	stmfd sp!,{r1,r3-r5}
	ldr_ r3,scanlinehook
	ldr r4,=full_line_hook
	cmp r3,r4
	bne 9f
	tst cycles,#CYC_LCD_ENABLED
	beq 9f
	ldr r3,[r12,#FS_SYNC]		@lines drawn as they start: LCDC only (r2 = 0), and the
	cmp r3,#0			@line is drawn again below
	cmpne r2,#0
	bne 9f
	ldrb_ r3,scanline
	sub r4,r3,#1
	cmp r4,#143
	bhs 9f
	ldr r1,=FS_LNEW
	add r1,r1,r3,lsl#3
	ldr r4,[r12,#FS_STAMP]
	ldr r5,[r1,#4]
	eor r5,r5,r4
	movs r5,r5,lsr#12
	beq 1f
	ldr r5,=FS_LREG			@kept as drawn: noted now, with the registers it was
	add r5,r5,r3,lsl#3		@drawn with (they are the line's) and the new value
	ldmia r5,{r3,r5}
	mov r5,r5,lsl#22		@(WY, the window, the palette set: as fs_rec2 notes them)
	orr r4,r4,r5,lsr#22
	stmia r1,{r3,r4}
	str r12,[r12,#FS_ANY]
1:	ldr r3,[r1]			@(VRAM: words only)
	mov r4,#0xFF
	bic r3,r3,r4,lsl r2
	orr r3,r3,r0,lsl r2
	str r3,[r1]
	ldr r3,[r12,#FS_SYNC]
	cmp r3,#0
	beq 9f
	stmfd sp!,{r0-r2,r6-r9,r11,r12,lr}	@drawn as it started, with the old value: again
	ldrb_ r1,scanline			@now, as fs_sync_line does it (Frommer's Travel
	ldr r2,=FS_LNEW				@Guide writes a map row during the lines of
	add r2,r2,r1,lsl#3			@every frame, so its lines are drawn that way)
	ldmia r2,{r3,r4}
	str r3,[r12,#FS_RA]
	str r4,[r12,#FS_RB]
	ldr r0,[r12,#FS_WINREC]
	mov r0,r0,lsr#16
	and r0,r0,#0xFF
	tst r4,#0x100
	subne r0,r0,#1
	str r0,[r12,#FS_WINLINE]
	bl_long fs_render
	ldmfd sp!,{r0-r2,r6-r9,r11,r12,lr}
9:	ldmfd sp!,{r1,r3-r5}
	bx r1
	.ltorg
	.popsection

fs_w46:	@FF46 (sprite DMA): the lines after it get the OAM as it is then (fs_rec_slow)
	ldr r12,=FS_STATE
	str r12,[r12,#FS_DMAW]
	str r12,[r12,#FS_EVT]
	ldr pc,=FF46_W

	.pushsection .text
fs_oam_W:	@OAM_W's store (lcd.s objl_learning, objl_learn_lit) for the rest of a frame's lines after
	@its first OAM write during them (objl_band): the next line and those below get the OAM as
	@it is then (fs_rec_slow, fs_oamsnap). Lines drawn as they start (FS_SYNC) showed line 0's
	@OAM all the way down: NBA Jam 2001, which writes its players' sprites at lines 5 to 18
	@and sprite tiles at lines 132 to 143, had no players and no ball.
	@in: r0 = value, r1 = the writing buffer, r2 = OAM offset. r1, r12 = ?
	cmp r2,#0xA0
	bxhs lr
	strb r0,[r1,r2]
fs_oam_mark:	@objl_band: the frame's first such write. r1, r12 = ?
	ldr r12,=FS_STATE
	ldr r1,[r12,#FS_SYNC]		@(only for lines drawn as they start. A frame drawn at line 144
	cmp r1,#0			@has the frame's last OAM from the first write's line on,
	bxeq lr				@fs_line144; copies taken in between would have its sprites
	mov r1,#1			@drawn again in every frame)
	str r1,[r12,#FS_DMAW]
	str r12,[r12,#FS_EVT]
	bx lr
	.ltorg
	.popsection

fs_w55:	@FF55 (HDMA5, CGB): a transfer writes tiles or maps. What it changes is seen at the
	@next line (fs_dmachg, full_line_hook)
	ldr pc,=FF55_W

fs_w4f:	@FF4F (VBK, CGB): the VRAM bank switch resets VRAM_chr_lastAddr, by which
	@full_line_hook sees tiles written since the last line. Seen here then (Atlantis writes
	@tiles and switches the bank back before the next line)
	ldr r1,=VRAM_chr_lastAddr
	ldrb r1,[r1]
	cmp r1,#0xFF
	ldrne r12,=FS_STATE
	strne r12,[r12,#FS_MIDW]
	strne r12,[r12,#FS_TEV]
	strne r12,[r12,#FS_EVT]
	ldr pc,=FF4F_W

fs_ff69b:	@FF69 (BCPD) without per-line palettes: fs_rec_slow looks for the second set
	ldr r12,=FS_STATE
	str r12,[r12,#FS_PALW]
	str r12,[r12,#FS_EVT]
	ldr pc,=FF69_W_write

@----------------------------------------------------------------------------
fs_hblank:	@HBlank interrupt (hblankfptr, lcd.s) before a GBA line whose GB line starts a
	@per-line palette entry: its changed palettes to banks 8-15 (colours 0-3, and 8-11
	@for tiles over sprites). Then on for the next line if that one has an entry too,
	@else a VCOUNT interrupt (bgp_vcount) on the line before the next entry's.
	@IRQ mode, IRQs off, r0-r3,r12 free; returns to the BIOS
@----------------------------------------------------------------------------
	ldr r12,=FS_STATE
	ldr r3,[r12,#FS_HCUR]
	ldr r0,[r3],#4			@its GBA line (bits 24-31), palettes changed (8-15)
	mov r2,#AGB_PALETTE
	add r2,r2,#0x100
	tst r0,#256
	ldmneia r3!,{r1,r12}
	strne r1,[r2,#0]
	strne r12,[r2,#4]
	strne r1,[r2,#16]
	strne r12,[r2,#20]
	tst r0,#512
	ldmneia r3!,{r1,r12}
	strne r1,[r2,#32]
	strne r12,[r2,#36]
	strne r1,[r2,#48]
	strne r12,[r2,#52]
	tst r0,#1024
	ldmneia r3!,{r1,r12}
	strne r1,[r2,#64]
	strne r12,[r2,#68]
	strne r1,[r2,#80]
	strne r12,[r2,#84]
	tst r0,#2048
	ldmneia r3!,{r1,r12}
	strne r1,[r2,#96]
	strne r12,[r2,#100]
	strne r1,[r2,#112]
	strne r12,[r2,#116]
	tst r0,#4096
	ldmneia r3!,{r1,r12}
	strne r1,[r2,#128]
	strne r12,[r2,#132]
	strne r1,[r2,#144]
	strne r12,[r2,#148]
	tst r0,#8192
	ldmneia r3!,{r1,r12}
	strne r1,[r2,#160]
	strne r12,[r2,#164]
	strne r1,[r2,#176]
	strne r12,[r2,#180]
	tst r0,#16384
	ldmneia r3!,{r1,r12}
	strne r1,[r2,#192]
	strne r12,[r2,#196]
	strne r1,[r2,#208]
	strne r12,[r2,#212]
	tst r0,#32768
	ldmneia r3!,{r1,r12}
	strne r1,[r2,#224]
	strne r12,[r2,#228]
	strne r1,[r2,#240]
	strne r12,[r2,#244]
	ldr r12,=FS_STATE
	str r3,[r12,#FS_HCUR]		@the next entry
	ldrb r1,[r3,#3]			@its GBA line ($FF: none)
	sub r1,r1,#1			@its HBlank
	mov r0,r0,lsr#24
	cmp r1,r0
	bxeq lr				@the next line: stay on
fs_hbl_arm:	@r1 = the GBA line whose HBlank writes the next entry ($FE: none): a VCOUNT
	@interrupt on it, or HBlank on now if that line has begun. r0,r2=?
	mov r2,#REG_BASE
	ldrh r0,[r2,#REG_VCOUNT]	@(read late in an HBlank, it may be the next line already)
	cmp r0,#160			@(vblank: the frame's lines are all to come)
	bhs 1f
	cmp r0,r1
	bxhs lr				@begun: stay on (or on now: the caller enables it)
1:	ldrb r0,[r2,#REG_IE]
	bic r0,r0,#2
	strb r0,[r2,#REG_IE]
	cmp r1,#0xFE
	moveq r0,#0x18			@no more: vblank interrupt only
	movne r0,#0x38			@VCOUNT interrupt on that line
	orrne r0,r0,r1,lsl#8
	strh r0,[r2,#REG_DISPSTAT]
	bx lr
	.ltorg
	.if FS_STATE + 572 > 0x0600C200
	.error "the full screen state runs past its VRAM"
	.endif
	.popsection

@----------------------------------------------------------------------------
	.pushsection .text
@----------------------------------------------------------------------------
vbl_display:	@vblank: the display, normal or full screen
	stmfd sp!,{lr}
	ldr r0,=stretchmode
	ldrb r0,[r0]
	cmp r0,#0			@1, 2 (4:3), 3 (10:9)
	beq 1f
	ldrb_ r1,_ui_border_visible
	tst r1,#1
	bne 1f
	bl fs_hooked			@set up (renderer in VRAM, hook on)? A game reset
	blne full_enter			@unhooks it: then again
	bl full_vblank
	ldr r0,=bgp_vcount		@VCOUNT interrupt: per-line palettes (fs_hblank)
	ldmfd sp!,{pc}
1:	bl_long display_frame
	ldr r0,=ui_icons		@(the clock menu has the GBA sprites: ui.c)
	ldr r0,[r0]
	cmp r0,#0
	bleq_long display_sprites_lines
	bl_long consume_recent_tiles
	bl_long oaml0_vbl		@(Lucky Luke: the dirty tiles wait for the OAM copied for them)
	bl_long consume_dirty_tiles
	bl_long force_ui_at_top
	ldr r0,=do_gba_hdma		@the VCOUNT interrupt (vblankinterrupt)
	ldmfd sp!,{pc}

fps_sprites:	@from showfps_ (lcd.s), r0-r3 free: in full screen the 8 characters of fpstext as
	ldr r0,=stretchmode		@8x8 sprites at the top left (cells from full_enter)
	ldrb r0,[r0]
	cmp r0,#0
	bxeq lr
	ldr r0,=fpstext
	mov r2,#0x07000000
	mov r3,#0
1:	ldrb r1,[r0,r3]
	sub r1,r1,#0x30
	cmp r1,#10			@0-9 and ':': cells 512-522
	bls 2f
	cmp r1,#0x46-0x30
	moveq r1,#11
	beq 2f
	cmp r1,#0x50-0x30
	moveq r1,#12
	beq 2f
	cmp r1,#0x53-0x30
	moveq r1,#13
	beq 2f
	mov r1,#0x02A0			@a space: no sprite
	strh r1,[r2]
	b 3f
2:	add r1,r1,#512
	orr r1,r1,#0xF000		@palette 15, priority 0
	strh r1,[r2,#4]
	mov r1,r3,lsl#3
	strh r1,[r2,#2]			@x, 8x8
	mov r1,#0
	strh r1,[r2]			@y 0
3:	add r2,r2,#8
	add r3,r3,#1
	cmp r3,#8
	blo 1b
	bx lr

full_enter:	@renderer to VRAM, bitmap cleared, hook on (vblank)
	stmfd sp!,{r4,lr}
	ldr r0,=loadfont		@the font to 0x06004000 (a game's tiles may be there), for the
	mov lr,pc
	bx r0
	ldr r1,=0x06004000+6*32		@FPS meter (fps_sprites): the font's 0-9 and ':' (font tiles 6-16,
	ldr r0,=0x06014000		@at 0x06004000 under the bitmap) and F, P, S (28, 38, 41) to sprite
	mov r2,#11*32			@cells 512-525, unused in this mode (software sprites); full_leave
	bl_long memcpy32		@rebuilds them
	ldr r1,=0x06004000+28*32
	ldr r0,=0x06014000+11*32
	mov r2,#32
	bl_long memcpy32
	ldr r1,=0x06004000+38*32
	ldr r0,=0x06014000+12*32
	mov r2,#32
	bl_long memcpy32
	ldr r1,=0x06004000+41*32
	ldr r0,=0x06014000+13*32
	mov r2,#32
	bl_long memcpy32
	ldr r0,=design_colours		@sprite palette 15: the menu design's font palette (the icon
	mov lr,pc			@menu loads its own again)
	bx r0
	add r1,r0,#64
	ldr r0,=0x05000200+15*32
	mov r2,#32
	bl_long memcpy32
	ldr r0,=0x07000000		@no other sprite: the OAM still has the normal display's
	ldr r1,=0x02A0
	mov r2,#128
0:	strh r1,[r0],#8
	subs r2,r2,#1
	bne 0b
	ldr r0,=__vramfs_start
	ldr r1,=__vramfs_lma
	ldr r2,=__vramfs_end
	sub r2,r2,r0
	bl_long memcpy32
	mov r0,#0x06000000
	mov r1,#0
	ldr r2,=FS_ROW*160
	bl_long memset32
	ldr r0,=FS_STATE		@(FS_FORCE and the counters: whatever was in this VRAM)
	mov r1,#0
	mov r2,#572
	bl_long memset32
	mov r1,#0			@WayForward games (dma.c): the packets registered so far have
	ldr r0,=vram_packets_registered_bank0	@their tiles in the tile cache, not in GB VRAM: as
	str r1,[r0]			@new when the game sends them again (fs_pkttiles)
	ldr r0,=vram_packets_registered_bank1
	str r1,[r0]
	bl_long bgp_reset		@per-line palettes and sprites off (unhooks objl)
	ldr r0,=GLOBAL_PTR_BASE		@POP DE, POP BC and LD (HL),n as plain: cgbp_frame_end, which
	ldr r1,=_D1			@puts the hi-colour fast paths (lcd.s _D1h, _C1h, _36h) in and
	str r1,[r0,#0xD1*4]		@out, does not run in this mode. fs_line0 puts them in when a
	ldr r1,=_C1			@frame has written BG palettes during the lines (with per-line
	str r1,[r0,#0xC1*4]		@palettes: their runs go on after fs_ff69's first write, d1h_fs)
	ldr r1,=_36
	str r1,[r0,#0x36*4]
	ldr r1,=_02
	str r1,[r0,#0x02*4]
	ldr r1,=_12
	str r1,[r0,#0x12*4]
	ldr r1,=_E2
	str r1,[r0,#0xE2*4]
	ldr r0,=objl_learning		@their state's EWRAM holds the back buffer: no learning of
	ldr r1,=OBJL_LEARN_OFF		@per-line sprites, no recording of per-line CGB palettes
	str r1,[r0]			@(FF69 straight to FF69_W_write; DMG: FF47_W_ skips
	ldr r0,=io_write_tbl		@bgp_record); with per-line palettes, FF69 and FF47 note
	ldr r1,=fs_ff69b		@the palettes before a line's first write (fs_ff69)
	ldr r2,=fs_linepal_off
	ldrb r2,[r2]
	cmp r2,#0
	ldreq r1,=fs_ff69
	str r1,[r0,#0x69*4]
	ldreq r1,=fs_ff47
	streq r1,[r0,#0x47*4]
	ldr r1,=_gbcmode		@(a GB has no BCPD: the register stays locked, io.s IO_reset)
	ldrb r1,[r1]
	cmp r1,#0
	ldreq r1,=void
	streq r1,[r0,#0x69*4]
	ldr r1,=fs_w46			@sprite DMAs noted (FS_DMAW)
	str r1,[r0,#0x46*4]
	ldr r1,[r0,#0x4F*4]		@VRAM bank switches (CGB: the DMG has none)
	ldr r2,=FF4F_W
	cmp r1,r2
	ldreq r1,=fs_w4f
	streq r1,[r0,#0x4F*4]
	ldr r1,[r0,#0x55*4]		@and HDMAs
	ldr r2,=FF55_W
	cmp r1,r2
	ldreq r1,=fs_w55
	streq r1,[r0,#0x55*4]
	ldr r1,=fs_w40			@register writes noted (FS_REGW)
	str r1,[r0,#0x40*4]
	ldr r1,=fs_w42
	str r1,[r0,#0x42*4]
	ldr r1,=fs_w43
	str r1,[r0,#0x43*4]
	ldr r1,=fs_w4a
	str r1,[r0,#0x4A*4]
	ldr r1,=fs_w4b
	str r1,[r0,#0x4B*4]
	ldr r1,=FS_STATE
	mov r0,#0
	str r0,[r1,#FS_STALE]
	str r0,[r1,#FS_NSHOW]
	str r0,[r1,#FS_SYNC]
	str r0,[r1,#FS_SNLP]
	str r0,[r1,#FS_READY]
	str r0,[r1,#FS_WINREC]
	str r0,[r1,#FS_EVT]
	str r0,[r1,#FS_DMAW]
	ldr r2,=FS_PAR			@fs_parity: neither kind of frame written during yet
	str r0,[r2,#FS_PPREF]
	str r0,[r2,#FS_PTRY]
	str r0,[r2,#FS_PFLIP]
	mov r0,#16
	str r0,[r2,#FS_PWIN]
	str r0,[r2,#FS_PWIN2]
	mov r0,#0x80000000
	str r0,[r2]
	str r0,[r2,#4]
	ldr r0,=FS_LPBUF
	str r0,[r1,#FS_RECB]
	ldr r0,=fs_hblank		@HBlank interrupt: per-line palettes
	ldr r2,=hblankfptr
	str r0,[r2]
	str r0,[r1,#FS_PALW]
	str r0,[r1,#FS_REGW]
	mov r0,#1			@the back buffer holds nothing yet: draw everything
	str r0,[r1,#FS_VCHG]
	str r0,[r1,#FS_SKIP]		@(nothing drawn before the next line 0 decides)
	ldr r0,=fs_idle_hook
	str_ r0,scanlinehook
	ldmfd sp!,{r4,pc}

full_vblank:	@vblank: the display registers, per-line palettes from the top again
	stmfd sp!,{lr}
	ldr r1,=FS_STATE+FS_VBL
	ldr r0,[r1]
	add r0,r0,#1
	str r0,[r1]
	ldr r12,=FS_STATE		@a finished frame in the back buffer (FS_SYNC)? Its palettes
	ldr r0,[r12,#FS_READY]		@and its lines go on screen together (no tearing): the lines
	cmp r0,#0			@noted for it, top first, ahead of the display if it runs
	beq 7f				@past vblank. By the CPU, so sound DMA keeps running
	mov r1,#0			@(FS_READY 2: only the palettes, of a frame fs_burst drew
	str r1,[r12,#FS_READY]		@outside the vblank)
	cmp r0,#2
	strne r1,[r12,#FS_STALE]
	stmfd sp!,{r0}
	bl fs_present
	ldmfd sp!,{r0}
	cmp r0,#2
	beq 3f
	mov lr,pc
	ldr pc,=fs_copyback
	b 3f
7:	bl fs_lparm
3:	mov r2,#REG_BASE
	mov r1,#0
	strh r1,[r2,#REG_DM0CNT_H]	@no per-line DMAs (do_gba_hdma is not armed)
	strh r1,[r2,#0xC6]
	strh r1,[r2,#0xD2]
	strh r1,[r2,#REG_DM3CNT_H]
	ldr r12,=FS_STATE
	ldrb_ r0,lcdctrl0frame		@the game's LCD off: white, as on hardware (forced blank),
	tst r0,#0x80			@and on until a new frame is ready
	moveq r0,#1
	streq r0,[r12,#FS_STALE]
	streq r12,[r12,#FS_VCHG]	@and the next frame is drawn whole: a picture that stands
					@still has nothing new to draw and stayed white when the last
					@frame drawn was one of the LCD off (Frogger 2's logos, at times)
	ldr r0,[r12,#FS_STALE]
	ldr r1,=0x0404			@mode 4, BG2
	cmp r0,#0
	orrne r1,r1,#0x80
	ldr r0,=fpsenabled		@FPS meter: its text as GBA sprites (fps_sprites)
	ldrb r0,[r0]
	tst r0,#1
	orrne r1,r1,#0x1040		@sprites on, 1D
	strh r1,[r2,#REG_DISPCNT]
	mov r1,#0
	strh r1,[r2,#REG_BG2CNT]
	strh r1,[r2,#0x22]		@BG2PB
	strh r1,[r2,#0x24]		@BG2PC
	str r1,[r2,#0x2C]		@BG2Y
	strh r1,[r2,#REG_BLDMOD]
	ldr r0,=stretchmode
	ldrb r0,[r0]
	mov r1,#8*256			@BG2X: the picture starts at column 8 of the bitmap
	cmp r0,#2			@4:3: 160 -> 213 columns (256/192) in the middle, from column 13
	ldreq r1,=8*256-13*192		@(the columns left and right show the backdrop, black)
	cmp r0,#3			@10:9 (the GB's own shape): 160 -> 177 columns, scaled as the
	ldreq r1,=8*256-31*231		@lines (256/231), from column 31
	str r1,[r2,#0x28]		@BG2X
	cmp r0,#2
	moveq r1,#192
	movlo r1,#171			@160 -> 240 columns (256/171)
	movhi r1,#231
	strh r1,[r2,#0x20]		@BG2PA
	mov r1,#231			@144 -> 160 lines
	strh r1,[r2,#0x26]		@BG2PD
	ldmlofd sp!,{pc}
	@4:3 and 10:9: BG2 in window 0 (columns 13-226 or 31-207). Outside it the backdrop, which is
	@palette entry 0 (a game colour here), darkened to black. The normal display sets these
	@registers again
	ldrh r1,[r2,#REG_DISPCNT]
	orr r1,r1,#0x2000
	strh r1,[r2,#REG_DISPCNT]
	cmp r0,#2
	ldreq r1,=(13<<8)|227
	ldrne r1,=(31<<8)|208
	strh r1,[r2,#REG_WIN0H]
	mov r1,#160
	strh r1,[r2,#REG_WIN0V]
	ldr r1,=0x00300014		@WININ BG2 and sprites, WINOUT effects and sprites (the FPS meter)
	str r1,[r2,#REG_WININ]
	mov r1,#0xE0			@brightness decrease of the backdrop
	strh r1,[r2,#REG_BLDMOD]
	mov r1,#16
	strh r1,[r2,#REG_BLDY]
	ldmfd sp!,{pc}

fs_present:	@fs_burst, interrupts off: the palettes of the frame it draws. Uses r0-r3,r12
	stmfd sp!,{lr}
	bl_long transfer_palette_
	ldr r0,=gbc_palette2		@what it showed, for fs_basecheck
	ldr r1,=FS_PALS
	mov r2,#32
0:	ldr r3,[r0],#4
	str r3,[r1],#4
	subs r2,r2,#1
	bne 0b
	ldr r0,=AGB_PALETTE+0x100	@bank 8+p: OBJ palette p at 4-7, BG colours again at 8-11
	mov r3,#8
1:	ldr r1,[r0,#0x100]
	ldr r2,[r0,#0x104]
	str r1,[r0,#8]
	str r2,[r0,#12]
	ldmia r0,{r1,r2}
	str r1,[r0,#16]
	str r2,[r0,#20]
	add r0,r0,#32
	subs r3,r3,#1
	bne 1b
	ldr r12,=opl_state		@OBJ palettes with other sets on some lines (fs_opl): those at
	ldrb r3,[r12,#OPL_MASK]		@entries 12-15 of the banks from 8 on
	cmp r3,#0
	beq 2f
	ldrb r3,[r12,#OPL_NEXT]
	and r3,r3,#0x0F
	add r12,r12,#OPL_GBA
	ldr r0,=AGB_PALETTE+0x100+24
1:	subs r3,r3,#1
	ldmplia r12!,{r1,r2}
	stmplia r0,{r1,r2}
	addpl r0,r0,#32
	bpl 1b
2:
	ldr r12,=FS_STATE		@per-line palettes (fs_palrec): the frame's entries for the
	mov r0,#0			@HBlank interrupts, with the GBA line of their GB line
	str r0,[r12,#FS_NSHOW]		@(ceil(g*256/231), BG2PD), as the game wrote them (no gamma)
	ldr r0,=fs_linepal_off
	ldrb r0,[r0]
	cmp r0,#0
	bne 5f
	ldrb_ r0,sgb_mask		@SGB screen mask or LCD off: not on top of those
	cmp r0,#2
	bhs 4f
	ldrb_ r0,lcdctrl0frame
	tst r0,#0x80
	beq 4f
	ldr r3,[r12,#FS_NREC]
	cmp r3,#1
	bls 4f				@one palette set
	str r3,[r12,#FS_NSHOW]
	ldr r1,[r12,#FS_RECP]		@the end, then the buffers swap
	mov r0,#0xFF000000
	str r0,[r1]
	ldr r0,[r12,#FS_RECB]
	str r0,[r12,#FS_SHOWB]
	ldr r1,=FS_LPBUF
	cmp r0,r1
	addeq r0,r0,#FS_LPBYTES
	movne r0,r1
	str r0,[r12,#FS_RECB]
	b 4f
5:	ldr r12,=FS_STATE		@CGB with two BG palette sets (fs_rec_slow): both as the
	ldr r0,[r12,#FS_WINREC]		@game wrote them (no gamma), the first in banks 8-15, the
	tst r0,#0x200			@second in banks 0-7 (entries 0-3, and 8-11 for tiles over
	beq 4f				@sprites)
	add r1,r12,#FS_PAL0
	ldr r0,=AGB_PALETTE+0x100
	bl fs_palset
	ldr r12,=FS_STATE
	add r1,r12,#FS_PAL1
	ldr r0,=AGB_PALETTE
	bl fs_palset
4:	bl fs_lparm
	ldmfd sp!,{pc}

fs_lparm:	@vblank: per-line palettes on screen? Line 0's back (the HBlank interrupts changed
	@them), the first change armed (fs_hbl_arm). Uses r0-r3,r12
	stmfd sp!,{lr}
	mov r2,#REG_BASE
	ldrb r1,[r2,#REG_IE]
	bic r1,r1,#2			@no HBlank interrupt until armed
	strb r1,[r2,#REG_IE]
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_NSHOW]
	cmp r0,#1
	movls r0,#0x08			@none: vblank interrupt only
	strlsh r0,[r2,#REG_DISPSTAT]
	ldmlsfd sp!,{pc}
	ldr r1,[r12,#FS_SHOWB]
	add r1,r1,#4
	ldr r0,=AGB_PALETTE+0x100
	bl fs_palset
	ldr r12,=FS_STATE
	ldr r1,[r12,#FS_SHOWB]
	add r1,r1,#FS_LPSIZE
	str r1,[r12,#FS_HCUR]
	ldrb r1,[r1,#3]
	sub r1,r1,#1
	mov r0,#0x18			@HBlank requests on (IE decides), no VCOUNT yet
	mov r2,#REG_BASE
	strh r0,[r2,#REG_DISPSTAT]
	ldr r0,=fs_hbl_arm
	mov lr,pc
	bx r0
	mov r2,#REG_BASE		@that line has begun (the copy ran late): HBlank on now
	ldrh r0,[r2,#REG_VCOUNT]
	cmp r0,#160
	ldmhsfd sp!,{pc}
	ldr r12,=FS_STATE
	ldr r1,[r12,#FS_HCUR]
	ldrb r1,[r1,#3]
	sub r1,r1,#1
	cmp r0,r1
	ldrhsb r1,[r2,#REG_IE]
	orrhs r1,r1,#2
	strhsb r1,[r2,#REG_IE]
	ldmfd sp!,{pc}

fs_palset:	@8 CGB palettes at r1 to the 8 palette banks at r0 (entries 0-3 and 8-11)
	mov r3,#8
1:	ldmia r1!,{r2,r12}
	str r2,[r0]
	str r12,[r0,#4]
	str r2,[r0,#16]
	str r12,[r0,#20]
	add r0,r0,#32
	subs r3,r3,#1
	bne 1b
	bx lr
	.ltorg

full_stop:	@emu_reset (loadcart, e.g. Auto SGB border's restart in GBC mode), before and after
	@GFX_reset, which clears VRAM where the renderer and fs_hblank live: no HBlank interrupt
	@may reach them and the line hook comes off, so vbl_display copies the renderer again.
	@The VCOUNT interrupt goes off too, so end_gba_hdma would miss line 151: the per-line DMAs
	@stop here (do_gba_hdma starts them at line 7), or they run on into lines 152-7 and leave
	@white rows (the ROM menu's preview, a loadcart per selection). r0-r2=?
	mov r2,#REG_BASE
	ldrb r1,[r2,#REG_IE]
	bic r1,r1,#2
	strb r1,[r2,#REG_IE]
	mov r1,#0x18
	strh r1,[r2,#REG_DISPSTAT]
	strh r2,[r2,#REG_DM0CNT_H]
	strh r2,[r2,#REG_DM1CNT_H]
	strh r2,[r2,#REG_DM2CNT_H]
	strh r2,[r2,#REG_DM3CNT_H]
	ldr r0,=hblank_palette
	ldr r1,=hblankfptr
	str r0,[r1]
	stmfd sp!,{lr}
	bl fs_iotbl_off
	bl fs_hooked
	ldreq r1,=default_scanlinehook
	streq_ r1,scanlinehook
	bleq fs_solid
	ldmfd sp!,{pc}

fs_solid:	@the 16 one-colour tiles at 0x0600C000 (main.c: "make 16 solid tiles"), which the tile
	@display shows where a BG tile is transparent. FS_STATE lies over them while the mode
	@is on (it ends at 0x0600C200): made again when the mode ends. r0-r2=?
	ldr r0,=0x0600C000
	mov r1,#0
	ldr r2,=0x11111111
0:	.rept 8
	str r1,[r0],#4
	.endr
	add r1,r1,r2
	tst r0,#0x200
	beq 0b
	bx lr

fs_unrecord:	@fs_line0: per-line palettes recorded as in the normal picture after full_enter.
	@Off again (as bgp_reset, cgbp part) and FF69 to the full screen's handler. r0,r2=?
	stmfd sp!,{r1,lr}
	ldr r0,=cgbp_state
	mov r1,#0
	str r1,[r0]
	strb r1,[r0,#CP_SKIP]
	str r1,[r0,#CP_SHOW]
	str r1,[r0,#CP_DISPLAY]
	ldr r0,=io_write_tbl
	ldr r1,=fs_ff69b
	ldr r2,=fs_linepal_off
	ldrb r2,[r2]
	cmp r2,#0
	ldreq r1,=fs_ff69
	str r1,[r0,#0x69*4]
	ldr r1,=_gbcmode		@(a GB has no BCPD: the register stays locked, io.s IO_reset)
	ldrb r1,[r1]
	cmp r1,#0
	ldreq r1,=void
	streq r1,[r0,#0x69*4]
	ldmfd sp!,{r1,pc}

fs_iotbl_off:	@the I/O write handlers as normal. r0-r2=?
	ldr r0,=io_write_tbl
	ldr r1,=FF47_W
	str r1,[r0,#0x47*4]
	ldr r1,=FF69_W
	str r1,[r0,#0x69*4]
	ldr r1,=_gbcmode		@(a GB has no BCPD: the register stays locked, io.s IO_reset)
	ldrb r1,[r1]
	cmp r1,#0
	ldreq r1,=void
	streq r1,[r0,#0x69*4]
	ldr r1,=FF40_W
	str r1,[r0,#0x40*4]
	ldr r1,=FF42_W
	str r1,[r0,#0x42*4]
	ldr r1,=FF43_W
	str r1,[r0,#0x43*4]
	ldr r1,=FF4A_W
	str r1,[r0,#0x4A*4]
	ldr r1,=FF4B_W
	str r1,[r0,#0x4B*4]
	ldr r1,=FF46_W
	str r1,[r0,#0x46*4]
	ldr r1,[r0,#0x4F*4]
	ldr r2,=fs_w4f
	cmp r1,r2
	ldreq r1,=FF4F_W
	streq r1,[r0,#0x4F*4]
	ldr r1,[r0,#0x55*4]
	ldr r2,=fs_w55
	cmp r1,r2
	ldreq r1,=FF55_W
	streq r1,[r0,#0x55*4]
	bx lr

fs_opl:	@fs_sprite (fs_opl_ins patched): r5 = the sprite's palette << 4, r3 = its attributes, r11 = the
	@line, r7 = FS_FLAGS. out: r5 = its colour base: entries 4-7 of bank 8 + palette, or, where
	@lcd.s' rows (opl_frame_end) give the palette other colours on this line, entries 12-15 of
	@the bank 8 + n that holds them (n: the GBA OBJ palette 8 + n of the normal picture). Test
	@Drive Le Mans' instruments and car, Wacky Races' driver and numbers had one set a frame
	@here. r6,r12,lr = ?
	add r5,r5,#0x84
	tst r7,#1
	beq 9f
	ldr r12,=opl_state
	ldrb r6,[r12,#OPL_MASK]
	and lr,r3,#7
	mov r6,r6,lsr lr
	tst r6,#1
	beq 9f
	ldrb r6,[r12,#OPL_NEXT]
	tst r6,#0xC0
	beq 1f
	stmfd sp!,{r0,r1,r5,lr}
	tst r6,#0x40			@all free again: the bitmap may hold their entries, every
	ldrne r0,=FS_VCHG_ADDR		@line is drawn again
	strne r0,[r0]
	bl_long opl_newslots
	ldmfd sp!,{r0,r1,r5,lr}
1:	add r6,lr,lr,lsl#3
	add r6,r12,r6,lsl#4
	add r6,r6,#OPL_ROWS
	ldrb r6,[r6,r11]
	cmp r6,#0
	beq 9f
	add lr,r12,#OPL_SLOT
	ldrb lr,[lr,r6]
	cmp lr,#0
	bne 2f
	stmfd sp!,{r0,r1}
	mov r1,r6
	bl_long opl_assign
	movs lr,r0
	subne r0,r0,#8			@its colours to the palette now: the lines are drawn after
	addne r1,r12,#OPL_GBA		@fs_present
	addne r1,r1,r0,lsl#3
	ldrne r6,=AGB_PALETTE+0x100+24
	addne r6,r6,r0,lsl#5
	ldmneia r1,{r0,r1}
	stmneia r6,{r0,r1}
	ldmfd sp!,{r0,r1}
	cmp lr,#0
	beq 9f
2:	sub lr,lr,#8
	mov r5,lr,lsl#4
	add r5,r5,#0x8C
9:	ldr pc,=fs_opl_back
fs_opl_patch:	@opl_frame_end: fs_sprite goes through fs_opl while a palette has a row (OPL_MASK),
	@else not. out: ne if the full screen is not on. r0-r2 = ?
	str lr,[sp,#-4]!
	bl fs_hooked
	ldrne pc,[sp],#4
	ldr r0,=opl_state
	ldrb r0,[r0,#OPL_MASK]
	ldr r1,=fs_opl_ins
	cmp r0,#0
	ldreq r0,fs_opl_orig
	ldrne r0,=fs_opl_tramp
	subne r0,r0,r1
	subne r0,r0,#8
	movne r0,r0,lsl#6
	movne r0,r0,lsr#8
	orrne r0,r0,#0xEA000000
	str r0,[r1]
	cmp r0,r0			@(eq)
	ldr pc,[sp],#4
fs_opl_orig:	add r5,r5,#0x84
fs_hooked:	@the mode is set up (one of its scanline hooks is on)? eq: yes. r0,r1=?
	ldr_ r0,scanlinehook
	ldr r1,=full_line_hook
	cmp r0,r1
	ldrne r1,=fs_idle_hook
	cmpne r0,r1
	bx lr

	.global fs_pkttiles
fs_pkttiles:	@void fs_pkttiles(u32 *bits), dma.c (RegisterDmaPackets, WayForward games): packets
	@with other tiles than those registered went to GB VRAM, bits = their tiles (as
	@DIRTY_TILE_BITS, which they do not set: the dirty bits of sprite tiles have BG rows
	@drawn again, fs_roweval). The sprites that show one are drawn again: of a frame
	@being drawn (from its line 153 on) as fs_vramcheck would have them, else with the
	@next one drawn (FS_PKTB, fs_line0). Shantae's figure showed each new pose a frame
	@drawn late: its OAM entries stay as they are
	stmfd sp!,{r4-r11,lr}
	ldr r10,=GLOBAL_PTR_BASE
	mov r4,r0
	bl fs_hooked
	bne 9f
	ldr r12,=FS_STATE
	ldr r6,[r12,#FS_OAMCHG]
	ldr r0,[r12,#FS_SNL]		@(OAMs after sprite DMAs are not looked at: every sprite,
	ldr r1,[r12,#FS_SNLP]		@as fs_sprtiles)
	and r0,r0,r1
	mvn r1,#0xFF000000
	cmp r0,r1
	mvnne r8,#0
	bne 1f
	mov r0,#0
	str r0,[r12,#FS_OAMCHG]
	mov r2,r4
	bl_long fs_sprtiles2
	ldr r12,=FS_STATE
	ldr r8,[r12,#FS_OAMCHG]
	str r6,[r12,#FS_OAMCHG]
1:	cmp r8,#0
	beq 9f
	ldr_ r0,scanlinehook
	ldr r1,=full_line_hook
	cmp r0,r1
	beq 2f
	ldr r1,=FS_PKTB			@no frame being drawn
	ldr r0,[r1]
	orr r0,r0,r8
	str r0,[r1]
	b 9f
2:	orr r6,r6,r8			@fs_burst draws them at line 144; lines drawn as they
	str r6,[r12,#FS_OAMCHG]		@start are marked, and those above are drawn with the
	ldr r0,[r12,#FS_SYNC]		@next frame (FS_REGW: it has something to draw)
	cmp r0,#0
	strne r12,[r12,#FS_REGW]
	bl_long fs_sprmark
9:	ldmfd sp!,{r4-r11,lr}
	bx lr

full_leave:	@void full_leave(void), ui.c (menu): back to the tile cache, rebuilt like a state load
	stmfd sp!,{r3-r11,lr}
	ldr r10,=GLOBAL_PTR_BASE
	bl fs_hooked
	bne not_hooked
	ldr r1,=default_scanlinehook
	str_ r1,scanlinehook
	bl fs_solid
	mov r2,#REG_BASE		@per-line palettes stopped (fs_hblank): no HBlank or VCOUNT
	ldrb r1,[r2,#REG_IE]		@interrupt until the normal display sets them up again
	bic r1,r1,#2
	strb r1,[r2,#REG_IE]
	mov r1,#0x18
	strh r1,[r2,#REG_DISPSTAT]
	ldr r0,=hblank_palette		@HBlank interrupt: the normal per-line palettes
	ldr r1,=hblankfptr
	str r0,[r1]
	bl fs_iotbl_off			@the I/O write handlers as normal (bgp_reset below: FF69)
not_hooked:
	adr_ addy,bigbuffer		@the per-line BG registers of the tile display, which
	ldmia addy,{r1-r4}		@tobuffer (lcd.s) does not write in this mode: every line
	mov r5,r4			@as the registers are now, in both buffers, for the frames
	mov r6,r4			@shown until the game runs again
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
0:	ldr_ r0,bigbufferbase
	ldr_ r1,bigbufferbase2
	mov r8,#144
0:	stmia r0!,{r2-r7}
	stmia r1!,{r2-r7}
	subs r8,r8,#1
	bne 0b
	ldr r0,=tb_state		@(lcd.s: what the buffers hold is not known to tobuffer)
	str r8,[r0]
	mov r1,#0xFFFFFFFF
	ldr r0,=DIRTY_TILE_BITS
	mov r2,#48
	bl_long memset32
	ldr r0,=dirty_map_words
	mov r2,#64
	bl_long memset32
	mov r1,#0
	ldr r0,=vram_packets_incoming
	mov r2,#128
	bl_long memset32
	ldr r0,=vram_packets_registered_bank0
	mov r2,#128
	bl_long memset32
	ldr r0,=vram_packets_registered_bank1
	mov r2,#128
	bl_long memset32
	ldr r0,=vram_packets_dirty
	mov r2,#132
	bl_long memset32
	ldr r0,=RECENT_TILENUM
	str r1,[r0]
	strb_ r1,consume_buffer
	bl_long bgp_reset		@per-line palettes back (and their state cleared: it held the
	bl_long copy_gbc_palette	@back buffer)
	bl_long transfer_palette
	bl_long display_sprites
	mov r0,#1			@banks 0-7 may hold BG palettes (fs_palset): the SGB
	strb_ r0,update_border_palette	@border's and the menu font's back
	bl_long transfer_palette
	bl_long render_dirty_tiles	@these destroy r10
	mov r4,#0			@(the rows in dirty_map_words)
	bl_long render_dirty_bg
	ldr r0,=loadfont		@0x06004000-0x06004FFF, under the bitmap too: the menu font and
	mov lr,pc			@the menu's text map (pocketnes_text.h). A game drawn with
	bx r0				@tiles from 0x06000000 (LCDC bit 4) shows cells 512 on from
	ldr r0,=0x06004AC0		@there: Alice in Wonderland's book had dots for a picture
	ldr r1,=0x50005000		@after R+Left back to the normal screen (the menu loads the
	mov r2,#0x540			@font itself). The map: empty, as cls() leaves it
	bl_long memset32
	ldr r0,=loadfontpal
	mov lr,pc
	bx r0
9:	ldmfd sp!,{r3-r11,lr}
	bx lr
	.ltorg
	.popsection

	.pushsection .text
fs_behind:	@fs_burst, the game is behind real time and the GBA is in the middle of its picture:
	@the palettes at the next vblank (FS_READY 2). The lines are drawn into the bitmap on
	@screen, and the display passing through them shows the upper ones new and the rest old
	@for a frame. Seen where the first line to draw is far down: Pokemon Prism closes its
	@text box (lines 96-143) a frame behind, and a strip of the box stayed under the map:
	@its lines take about 3,300 cycles each, the display 1,369, so it catches up even from
	@the top of the screen. When the first line noted is in the lower two thirds (48 on),
	@the lines wait for the vblank and are drawn from there, as in a frame in step. A frame
	@noted from further up (scrolling) is drawn at once as before. r0-r3,r12=?
	ldr r12,=FS_STATE
	mov r0,#2
	str r0,[r12,#FS_READY]
	ldr r0,[r12,#FS_STAMP]
	ldr r2,=FS_LNEW+4
	mov r1,#0
0:	ldr r3,[r2],#8
	eor r3,r3,r0
	movs r3,r3,lsr#12
	beq 1f				@noted in this frame
	add r1,r1,#1
	cmp r1,#144
	blo 0b
	b 9f
1:	cmp r1,#48
	blo 9f
	mov r2,#REG_BASE
	ldrh r0,[r2,#REG_VCOUNT]
	cmp r0,#160
	bhs 9f
	mov r0,#1			@(not a vblank before this)
	mov r1,#1
	swi 0x040000
	mov r1,#REG_BASE		@the BIOS's vblank flag, as waitframe2
	ldrb r0,[r1,#-8]
	bic r0,r0,#1
	strb r0,[r1,#-8]
9:	ldr pc,=fs_burst_go
	.ltorg
	.popsection

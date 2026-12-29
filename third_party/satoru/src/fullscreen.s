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
 FS_SKIPS	= 84		@frames not drawn in a row. FS_SKIP2, + 1: the next two, the next one are not either, then one is
 FS_SKIP2	= 12		@Bit 31: the LCD was off or the screen frozen, the next frame is drawn in any case
 FS_FINE	= 88		@fs_call_tiles: first byte of the first tile (fine scroll, 0-7)
 FS_FORCE	= 92		@nonzero: draw every frame (tests: tools/gbtest)
 FS_DFRAME	= 96		@GB frame the decision was made for (line 0 can come twice)
 FS_PAL0	= 328		@CGB BG palettes at line 0 (64 bytes)
 FS_NREC	= 456		@per-line palettes (fs_palrec): entries recorded for the frame drawn
 FS_NSHOW	= 460		@entries of the frame shown (0: one palette set; bit 31: a frame without
				@palette writes was not drawn, fs_line144)
 FS_RECON	= 464		@this frame's per-line palettes are recorded (fs_newline)
 fs_ff69	= FF69_W		@FF69 with per-line palettes: a line's first write goes to fs_newline (ff69_new)
 FS_RECP	= 468		@fs_palrec: end of the entries recorded (FS_PAL1: the palettes
				@as of the last entry)
 FS_RECB	= 472		@buffer recorded into
 FS_SHOWB	= 476		@buffer on screen (FS_NSHOW > 1)
 FS_SNAPL	= 480		@line (scanline, +1 in HBlank) of the last BG palette write (fs_ff69,
				@fs_ff47); FS_PAL0: the palettes before its first write
 FS_PAL1	= 392		@and at their first change in the frame (lines from there on use
				@GBA palette banks 0-7 for the BG: a status bar with its own colours)
 FS_WINBUF	= FS_STATE + 136	@window tiles (192 bytes; fs_tiles_line writes up to 8 bytes before them)

 FS_LATE	= 196		@fs_burst: from this GBA line on
 FS_LATEROWS	= 176		@with palettes by the line that are new
 FS_LATELINES	= 100		@so many lines to draw take longer than the display
 FS_ROW		= 240		@bitmap row length
 FS_LPSIZE	= 68		@per-line palette entry, at most: GB line, mask of the palettes
				@changed, its size, the GBA line showing the GB line first
				@(ceil(g*256/231), BG2PD), then those palettes (8 bytes each;
				@entry 0: all 8). Word access only (VRAM)
 FS_LPBUF	= 0x06014200	@2 buffers of entries (FS_RECB records, FS_SHOWB is on screen),
 FS_LPBYTES	= 0x1C00	@GBA sprite tiles past the GB ROM bank 0 copy (cache.c bank_1):
				@unused in this mode (software sprites), rebuilt by full_leave.
				@A buffer ends with an entry at GBA line $FF
@Per-line palettes. A buffer: line 0's palettes (64 bytes), then the GBA line of the first row, how many rows, where the
@palettes that change begin (bytes) and how many bytes they are, then a row of those palettes for every GBA line from the first
@change to the last (and some more of the last). DMA 1 copies a row in every HBlank from the first line on (DMA 2 the same
@row for tiles over sprites), and a VCOUNT interrupt stops it: no work by the line
 LP_FIRST	= 64
 LP_N		= 68
 LP_OFF		= 72
 LP_SIZE	= 76
 LP_ROWS	= 80
 LP_PAD		= 4
 FS_ROWSZ	= 64
 LP_BYTES	= LP_ROWS + (161+LP_PAD)*FS_ROWSZ
@Where the rows go (fs_rowbuf, line 0), never over those on screen. Up to FS_ROWHALF bytes a row: two buffers in
@FS_LPBUF. More (a CGB game with six to eight palettes; one frame in 250, when all of them are looked at): one takes
@all of FS_LPBUF, the other one is in EWRAM, in the per-line buffers of the normal picture (equates.h)
 FS_ROWHALF	= 40
 FS_ROWSA	= FS_LPBUF
 FS_ROWSB	= FS_LPBUF + 0x1BC0
 FS_ROWSE	= BG0CNT_SCROLL_BUFF2
 FS_PTMP	= FS_LPBUF + 0x3780	@fs_present: 128 bytes to sort palettes in
	.if LP_ROWS + (161+LP_PAD)*FS_ROWHALF > FS_ROWSB - FS_ROWSA || FS_ROWSB + LP_ROWS + (161+LP_PAD)*FS_ROWHALF > FS_PTMP || FS_ROWSA + LP_BYTES > FS_PTMP || FS_ROWSE + LP_BYTES > SGB_PALS
	.error "the full screen's rows of palettes do not fit"
	.endif
 FS_SEL		= FS_ROWSB + LP_ROWS + (161+LP_PAD)*FS_ROWHALF	@(behind them) fs_sprsel: sprites on the line: OAM offsets, FS_SELMAX words
 FS_SELMAX	= 20		@(10, but for fs_blink's: Battle Zone's mountains are 10 in every even and 10 in every odd frame)
 FS_DLS		= FS_SEL + 4*FS_SELMAX	@fs_dl's sprites, 5 words each
	.if FS_PTMP - FS_SEL < 416
	.error "fs_blink: no room for the stack"
	.endif
	.if FS_DLS + 20*FS_SELMAX > FS_PTMP + 128	@(fs_present sorts palettes in FS_PTMP, and fs_dl knows no sprites then. The VBlank can come
@in the middle of a line's sprites, though: if that has 18 or more, with gamma or on a Super Game Boy, one of them can be wrong once)
	.error "the sprites of a line do not fit"
	.endif
 FS_LPG		= FS_PAL0	@(FS_PAL0 is only used without per-line palettes) the GBA line of the next row
 FS_LPOFF	= FS_PAL0 + 4	@the palettes recorded: first one and size (bytes); FS_LPWIN = 0: all, to see which change
 FS_LPSZ	= FS_PAL0 + 8
 FS_LPWIN	= FS_PAL0 + 12
 FS_LPCHG	= FS_PAL0 + 16	@those seen changed (a bit each)
 FS_LPAGE	= FS_PAL0 + 20	@frames until all are looked at again
 FS_IDLEP	= FS_PAL0 + 24	@this frame is not drawn and has written BG palettes during its lines: those before are in
				@FS_PAL1 (only used without per-line palettes, too), fs_idle69
 FS_IDLEGO	= FS_PAL0 + 28	@where a BGP write goes in a frame that is not drawn: fs_idle47 or FF47_W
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
 FS_DRAWN	= 112		@a line of this frame was drawn: the last one + 1 (fs_head)
 FS_VCHG	= 116		@tiles changed (flush_recent_tiles, lcd.s)
 FS_ONECOL	= PAL_NEXT	@(EWRAM, the normal screen's) vblanks the screen has been of one colour
 FS_PAGE	= PAL_NEXT + 4	@(as FS_ONECOL) fs_burst, pages: the frame in which one that scrolled had new colours last
 FS_PAGEAT	= FS_PAGE + 4	@after a wait: when this one was begun, FS_VBL << 8, VCOUNT (0: at once)
 FS_PAGET	= FS_PAGE + 8	@how many lines the longest of the last few took
 FS_PAGEN	= FS_PAGE + 24	@0: none yet, FS_PAGET is a guess
 FS_PAGEMIN	= 120		@(a page takes longer)
 FS_PAGEOVER	= 234		@begun at this line of the vblank less its lines, a page is overtaken 14 lines above its end
 FS_PAGELEFT	= FS_PAGE + 12	@the frame from which on the frames count for a wait without spare time
 FS_PAGEW	= FS_PAGE + 16	@how many lines the last one waited, + 4 this one
 FS_EARLY	= FS_PAGE + 28	@fs_framewait: this page is drawn before the wait. When it was begun (as FS_PAGEAT), else 0
 FS_BEHLEFT	= FS_PAGE + 32	@fs_behind: the frame from which on the frames count for a wait
 FS_UNNOTED	= FS_PAGE + 36	@fs_asdrawn: FS_STAMP when it left out a line above line 48
 FS_BEHMAX	= 320		@so many at most, 2 for a line
 FS_OAMLAST	= FS_PAGE + 40	@fs_oam_W: the line of the last OAM write by the CPU during the lines (fs_bandline)
 FS_LLINE	= FS_PAGE + 44	@fs_sync_known: nonzero: this game writes SCY, SCX or LCDC in lines that have begun
 FS_LPEND	= 4		@(from here on relative to it) the line to draw when the next one starts, + 1, or 0
 FS_LREC	= 8		@FS_WINREC before it
 FS_LGOT	= 12		@nonzero: it was written to
 FS_LN		= 16		@lines of this frame that were not known, for SCY or SCX
 FS_LFIRST	= 20		@the first line known, 255: none
 FS_LBITS	= 24		@5 words: the lines known
 FS_LMARK	= FS_LLINE + 44	@fs_scroll_now: FS_STAMP | the line that counted a write last
 FS_PAGESPARE	= 8		@lines to spare besides those of the wait
 FS_PAGEMAX	= 300		@so many frames count at most, 2 for a line
 FS_PAGELOOK	= 16		@and so many for looking at a page
 FS_PAGEGAP	= 9		@(scrolling) frames without new colours before
 FS_PAGESEEN	= FS_PAGE + 92		@fs_ontime: the frame of the last one (FS_LMARK is before it)
 FS_ONT		= FS_PAGE + 96		@how long this one should take (1/16 of a GBA line, 0: not looked at), + 4 how much longer it did (64:
					@as long): the most of the last ones, + 8 the least
 FS_ONTLEFT	= FS_PAGE + 108		@fs_ontime: the frame from which on the frames count for a wait or a picture aside without spare time
 FS_ONTV	= FS_PAGE + 112		@the vblank after which the display shows the lines the last time as they were (fs_backbeam)
 FS_ONTHOLD	= FS_PAGE + 116		@1: a line is not to be drawn before the display is past it (fs_beam), 2: it waited for that
 FS_ONTD	= FS_PAGE + 120		@the frame drawn last << 12 | how many lines that took (the last word before Next)
 FS_ONTMAX	= 256
 FS_ONTR	= ONT_STATE	@(equates.h) fs_ontjudge: the frame that would have been torn last << 12, bit 0: it was the second within
 FS_ONTK	= OPH_HEAD + 52		@(free there) fs_ontjudge, the last frame it looked at, in one piece: how many GBA lines it had to spare, | the
				@line after the vblank it was begun in << 8 | how many it took << 16 | so many more like it are not looked at << 28
 FS_ONTRISS	= 128		@so many: fs_ontime looks from then on, until there was none for
 FS_ONTRUHE	= 256		@so many
 FS_PAGENEW	= 90		@so many lines more for one with new colours
 FS_PAGETOP	= 3		@GBA lines between which a page is begun: behind the display, and done before the
 FS_PAGELAST	= 123		@display is through the next picture
 FS_STALE	= 484		@the bitmap is from before the game's LCD went off: white until
				@a new frame is ready (Zelda DX: the title, between its white frames)
 FS_SMH		= 488		@sprite height FS_SMASK was built for, | the number of its OAM << 8 | the line it ends before << 16
 FS_REGW	= 492		@LCDC, SCX, SCY, WX or WY changed (fs_w40..) since line 0 of the last
				@frame checked: with FS_BASECHG clear, a frame has nothing to draw
 FS_PALW	= 496		@a BG palette was written (fs_ff69, fs_ff47) since the last line
				@recorded with the palettes as they are
 FS_RA		= 500		@fs_render: the line's registers (its FS_LNEW words)
 FS_RB		= 504
 FS_STAMP	= 508		@frame being recorded << 12 | its OAM so far << 10
 FS_WINREC	= 512		@full_line_hook: the window's line counter << 16, | bit 9 after
				@the BG palettes' first change in the frame (no per-line palettes)
 FS_ANY		= 516		@a line of the frame was noted: fs_burst draws (2: not sure, fs_asdrawn, fs_anylook)
 FS_EVT		= 520		@fs_rec_slow has work at the next line (FS_PALW, FS_DMAW)
 FS_DMAW	= 524		@a sprite DMA since line 0 (fs_w46)
 FS_WMASK	= 528		@LCDC bits that put the window on ($20; DMG: and the BG's, $21)
 FS_OAMP	= 532		@the OAM FS_SMASK was built from
 FS_DMAL	= 536		@oband_state's OB_START (line of the last sprite DMA that started
				@a band) as of the last OAM kept
 FS_SYNC	= 540		@frames to go with the lines drawn as they start (0: fs_burst). Bit 31: one waits (fs_latepend)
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
 FS_BEAM	= 4		@fs_beam: GBA lines the display may be ahead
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
 FS_ASIDE	= FS_BK1 + FS_BKROW*(144 - FS_SPLIT)	@one more: a line drawn aside (fs_beamline)
 FS_ONCE	= FS_ASIDE + FS_BKROW		@$3E: fs_firstlines had the next frame drawn; else more
	.if FS_ONCE + 4 > objl_state + OL_SIZE
	.error "the full screen back buffer does not fit the per-line sprite state"
	.endif
 FS_XN		= FS_XSTATE	@fs_oamx: how many OAMs there are behind FS_OAMS3 in this frame,
 FS_XS		= 1		@(relative to it) fs_oam_y: the first line with the OAM as it is now, 0: none kept before it in this frame,
 FS_XNP		= 2		@how many there were in the last one noted,
 FS_XBL		= 3		@fs_smask: the line it was called for last,
 FS_XL		= 4		@the lines they start at,
 FS_HDF		= 14		@fs_hnote: the last frame with FF55 written during its lines (its low 8 bits),
 FS_HDR		= 15		@and how many frames in a row before that one had one
 FS_XOAM	= 16		@and the OAMs
 FS_HS		= SGB_PALS		@fs_hsave (CGB games only: they have no use for this): how many DMAs, bytes of
				@tiles, the frame (FS_STAMP), the frame before which it does nothing, for
				@fs_hbeam the next DMA and its tiles;
 FS_HSE		= FS_HS + 24		@per DMA where in GB VRAM, the line that shows its tiles first << 16 | bytes;
 FS_HSMAX	= 16
 FS_HSD		= FS_HSE + 8*FS_HSMAX	@the tiles it overwrote
 FS_HSBYTES	= 1024
	.if FS_HSD + FS_HSBYTES + 16 > SGB_PALS + 4096
	.error "fs_hsave: no room"
	.endif
 FS_BLINK	= 1			@0: without fs_blink
 BL_OAM		= 0x06008700		@fs_blink (VRAM, word access: page 0's line 144, which is never shown): the OAM of an even frame, 160 bytes,
 BL_ODD		= 0x3800		@and so far behind it that of an odd one (the end of the place for .vramfs: gba_cart_my.ld). Not in the
					@normal picture's line buffers: full_leave does not fill all of them
 BL_F		= BL_OAM + 160		@the frames they are of
 BL_TILL	= 8		@(from here on relative to it) every frame is looked at up to this one, else BL_EACH
 BL_EACH	= 12		@15 or 31: 2 frames of 16 are looked at, or of 32. Bits 26 to 31: how often it was, for whose turn it is
 BL_PAD		= 92
	.global FS_OAMC
 BL_NEW		= 16		@a bit for every entry of the OAM (2 words each): those that were something else in the frame before it, and
				@the same in the one before that
 BL_ONCE	= 24		@of these: the frame drawn had it not
 BL_OK		= 32		@nor the one drawn before that
 BL_NO		= 40		@they had only moved
 BL_NOT		= 48		@the frame up to which none is added
 BL_ADD		= 52		@those added last time; from 60 on: fsblink.c's struct group
 BL_ALIGNED	= 64		@(of that: fs_blinkalign)
 BL_SIZE	= 96
	.if BL_F + BL_SIZE > 0x06008800 || BL_OAM + BL_ODD + 160 > FS_STATE - 28
	.error "fs_blink: no room"
	.endif
	.global fs_blink_odd, fs_turn, fs_kind, fs_beat, fs_beat2
 fs_kind	= FS_PAR + FS_PPREF
 fs_beat	= BL_OAM + BL_ODD - 4	@(word access) fsblink.c
 fs_beat2	= fs_beat - 4		@(word access) fsblink.c
 fs_blink_odd	= fs_beat2		@(the linker script checks that .vramfs ends before it)
 fs_turn	= BL_OAM + BL_ODD + 160	@(word access) bits 0-1: the number of the next frame drawn less that of the last one is to have this bit
 FS_TURN	= fs_turn		@(fsblink.c)
	.global fs_told, fs_dirty
 fs_told	= FS_TURN + 4		@(word access) fs_blinkkeep: the sprite tiles written up to the frame left out, a bit for 16
 fs_dirty	= DIRTY_TILE_BITS
	.if FS_TURN + 8 > FS_STATE - 28
	.error "FS_TURN: no room"
	.endif
 FS_COLDONE	= 1			@0: colours that a game loads during the lines stay as the picture has them
 FS_COLSTEADY	= 16		@(fs_line0) so many frames drawn in a row with palettes by the line: not a fade
 FS_COLONCE	= OPH_HEAD + 61		@(a byte that is free there) the buffer of the last frame drawn that has a step of a fade in its lines, until it gets the new colours all over (fs_line0, fs_coldone); behind it: the last frame was drawn
 FS_VCHG_ADDR	= FS_STATE + FS_VCHG
 FS_READY_ADDR	= FS_STATE + FS_READY
 FS_WAITM	= FS_STATE - 28		@(word access; free behind .vramfs: below) FS_READY 6: the lines of the frame that waits, a bit each
 FS_LEN0	= FS_STATE - 8		@when line 0 of the last frame noted was (FS_VBL << 8 | VCOUNT)
 FS_LENF	= FS_STATE - 4		@GBA lines from there to its line 144, the fewer of the last two
	.pushsection .text
	.extern __vramfs_end
	.popsection
	.global fs_lnew, fs_lreg, fs_stamp, fs_winrec, fs_gen	@sgbattr.c
 fs_lnew	= FS_LNEW
 fs_lreg	= 0x06008800		@(FS_LREG, below)
 fs_stamp	= FS_STATE + FS_STAMP
 fs_winrec	= FS_STATE + FS_WINREC
 FS_X		= 0x06008800	@more state in page 0's lines 144-159 (never shown): per line the
	.if FS_X != fs_lreg
	.error "fs_lreg"
	.endif
 FS_LREG	= FS_X		@registers it was drawn with (2 words: fs_bg; bits 10-11 of the 2nd: 0 no
				@sprites on it, 1 sprites and a copy of the line without them in the
				@back buffer, 2 sprites and no copy), the OAM and the palettes
 FS_OAMC	= FS_X + 1152	@at line 0 of the last frame checked
 FS_PALC	= FS_X + 1312
 FS_CBG		= FS_X + 1448	@tile row caches (fs_call_tiles), BG and window: 32 tiles x 2
 FS_CWIN	= FS_CBG + 264	@words (address and flips, colour base), key at -8 (map row and
				@tile addressing, FS_GEN)
 FS_GEN		= 124		@maps written: the tile row caches are stale
 fs_gen		= FS_STATE + FS_GEN
 FS_SMASK	= FS_CWIN + 264	@sprites on each line (fs_render, line 0): 144 x 2 words
 FS_OAMS	= FS_SMASK + 1152	@the OAM after the frame's first sprite DMA (160 bytes)
 FS_PALS	= FS_OAMS + 160	@the palettes fs_present showed last (gbc_palette2, 128 bytes)
 FS_PALNONE	= 0x80008000	@all of it: the screen is of one colour, and not of the game's (fs_blanked)
 FS_PKTB	= FS_PALS + 128	@sprites to draw again in the next frame drawn (as FS_OAMCHG): they
				@show tiles of packets changed since the last one (fs_pkttiles)
 FS_BSUM	= FS_PKTB + 4	@fs_oamperm: per 8 lines, a sum of FS_OAMC's sprites there (18 words; bits
				@0-1: 0 not looked at, 1 their order does not matter, 2 it does); 18 to work with
	.global fs_pktb			@(sgbattr.c)
 fs_pktb	= FS_PKTB
 FS_HALF	= FS_BSUM + 144		@fs_tilesnow, lines drawn as they start: a row of the tiles written last (2
				@words: 2 tiles, the row flipped), the next line, their address; 1 + the first line
				@drawn half written maybe, 0: none
	.if FS_HALF + 20 > 0x06000000 + 160*FS_ROW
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
	.word (0x80 | ((fsb&7)<<2) | ((fsb&0x80)>>2)) * 0x01010101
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
	and r4,r2,#0xFF			@(above it, too: WY may have been another before. The nop: as in lcd.s newmode)
	cmp r1,r4
	nop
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
3:
fs_rec4:	bic r2,r2,#0xFF0000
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
	ldr pc,fs_syncvec
fs_syncvec:	.word fs_sync_line	@or fs_sync_late, while a line waits to be drawn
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
	ldr r0,=FF69_W_write		@(cgbp_newline: per-line palettes recorded), which then keeps
	cmp r2,r0			@itself going (cgbp_frame_end at line 144) and the full screen
	bleq fs_unrecord		@gets no per-line palettes: Frogger 2 all in wrong colours,
	ldr r0,=cgbp_state		@depending on where the interrupt fell
	ldrb r2,[r0,#CP_SKIP]
	ldrb r0,[r0,#CP_MID]
	orrs r0,r0,r2
	blne fs_unrecord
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
	beq 41f				@frame of the LCD on, whole (FS_VCHG), whatever the rate: Slam Dunk 2 has it on for
					@three frames, freezes the black screen and turns it off again. White it stayed if
					@none of them was drawn
	@SGB screen freeze (MASK_EN 1): the picture stays as it is, as in the normal screen (consume_dirty_tiles, display_bg). Madden '95
	@changes tiles and maps under it and sends the new palettes and attributes last: old colours, half-drawn screens. The first frame
	@after it is drawn, whatever the rate: Pac-In-Time shows 2 or 3 between two freezes for each step of a fade, and none of those
	@drawn was whole (fs_line144)
	ldrb_ r2,sgb_mask
	cmp r2,#1
	bne 42f
41:	ldr r0,[r12,#FS_SKIPS]		@(either: the next frame that can be drawn is)
	orr r0,r0,#0x80000000
	str r0,[r12,#FS_SKIPS]
	mov r0,#1
	b 8f
42:
	ldr r2,[r12,#FS_READY]		@(FS_SYNC) the last frame drawn is not on screen yet: not
	cmp r2,#0			@this one, but for when it is by line 144
	blne fs_maywait
	beq 54f
	ldr r0,[r12,#FS_SYNC]		@(counted as left out, or the next one is, too: Beach Volleyball showed every 4th one, for a frame's
	cmp r0,#0			@new colours wait for the vblank)
	ldr r2,[r12,#FS_SKIPS]
	bne 55f
	ldr r0,=FS_ONTR			@(but only while frames are torn, fs_ontjudge: a game without that showed its frames less evenly, for
	ldr r0,[r0]			@the next one was not a frame later. 3147 Tennis: 214 of them for a single picture of the display)
	tst r0,#1
	beq 55f
	ldr_ r1,frame
	sub r1,r1,r0,lsr#12
	mov r1,r1,lsl#12
	cmp r1,#FS_ONTRUHE<<12
	addlo r2,r2,#1
55:	mov r0,#1
	b 53f
54:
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
	bic r2,r2,#0x80000000
	sub r0,r2,#FS_SKIP2
	cmp r0,#1
	bls 52f
	cmp r2,#0x10
	bhs 51f
	cmp r2,r3
	blo 52f
	tst r3,#1			@due. At a rate that keeps to every 2nd frame: only if it is
	beq 51f				@of the kind fs_parity prefers, else the next one
	ldr r3,=FS_PAR
	ldr r0,[r3,#FS_PPREF]
	cmp r0,#0
	beq 51f
	ldr_ r1,frame
	eor r0,r0,r1
	tst r0,#1
	beq 51f
	and r0,r1,#1			@this one is of the other kind. Last written during 17 seconds ago, that is over: none
	ldr r0,[r3,r0,lsl#2]		@is preferred. (Nobody sees whether it still is while none of them is drawn. If so, the
	sub r0,r1,r0			@first one drawn brings it back. Nintendo World Cup writes while it loads: only even
	cmp r0,#1024			@frames for good, depending on when it started, more of them half done)
	bls 52f
	mov r0,#0
	str r0,[r3,#FS_PPREF]
	str r0,[r3,#FS_PTRY]
	mov r0,#16
	str r0,[r3,#FS_PWIN2]
51:	ldr r0,=fs_rate			@draw. (Automatic only: a fixed rate stays as it is, and what was asked for before it was set is forgotten)
	ldrb r0,[r0]
	cmp r0,#0
	bne 57f
	ldr r1,=FS_TURN			@If other frames are to be drawn from now on (fsblink.c), not one that comes a multiple of 4 after the last
	ldr r3,[r1]			@one, but of 2 (the bit of FS_TURN is 2), or not a multiple of 2 (1: the other half of the frames, even or odd)
	ands r0,r3,#3
	beq 56f
	cmp r2,#8
	bhs 56f
	ldr r1,[r12,#FS_STAMP]
	ldr_ r3,frame
	sub r3,r3,r1,lsr#12
	tst r3,r0
	beq 52f
56:	ldr r1,=BL_F			@What fs_blink adds is from the frame before. If its tiles are new since then, the next frame is drawn instead:
	ldr r0,[r1,#BL_ADD+40]		@it has them itself (fsblink.c: struct group, taken)
	cmp r0,#0
	beq 57f
	stmfd sp!,{r2,r12}
	ldr_ r0,frame
	add r1,r1,#BL_NEW
	ldr r2,=fs_blinkrenewed
	mov lr,pc
	bx r2
	ldmfd sp!,{r2,r12}
	cmp r0,#0
	bne 52f
57:	ldr r1,=FS_TURN
	ldr r3,[r1]
	bic r3,r3,#3
	str r3,[r1]
	mov r2,#0
	mov r0,#0
	b 53f
52:	ldr r0,[r12,#FS_SKIPS]		@skip. But not the first one after the LCD was off: that is one more (its turn it is not), two are not
	add r2,r2,#1			@drawn after it, and the frames drawn stay the even ones, or the odd. A game's own counter stood
	cmp r0,#0			@while there was no VBlank: Obelix was torn, and Honmei Boy's bar missing
	movge r0,#1
	movlt r2,#FS_SKIP2
	movlt r0,#0
53:	str r2,[r12,#FS_SKIPS]
8:	str r0,[r12,#FS_SKIP]
	ldmfd sp!,{r3}
	cmp r0,#0
	bne 7f
	stmfd sp!,{r3-r9,r11,lr}	@a frame to draw: anything new since the last one checked?
	bl_long fs_basecheck1			@(r0 = FS_BASECHG | FS_REGW)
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
31:	bl fs_waitlist
	ldr_ r0,frame			@its lines are noted from here on
	mov r0,r0,lsl#12
	str r0,[r12,#FS_STAMP]
	mov r0,#0
	str r0,[r12,#FS_ANY]
	ldr r1,=FS_HALF			@(the last frame's: no more)
	str r0,[r1,#8]
	str r0,[r1,#16]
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
	ldr r0,=fs_newline		@(and its palette writes are only looked at for a change. Not with per-line
	ldr r2,=FF47_W			@palettes on screen: the next one is drawn anyway, fs_basecheck)
	ldrne r1,[r12,#FS_NSHOW]
	cmpne r1,#2
	ldrlo r0,=fs_idle69
	ldrlo r2,=fs_idle47
	str r2,[r12,#FS_IDLEGO]
	ldr r1,=ff69_new
	str r0,[r1]
1:
	.if FS_COLDONE
	ldr r1,[r12,#FS_SNAPL]		@A game that loads new colours while the lines are drawn (a step of a fade: Pro Pool, Power Pro
	ldr r2,=FS_COLONCE		@Kun Pocket 2, one GBC game in ten) has one frame with the old ones above and the new ones
	cmp r1,#0x100			@below, 1/60 s on a GBC. Drawn here it stayed for 2 to 20 pictures of the GBA. It gets the
	bhs 61f				@colours of the next frame that has one set of them (fs_col75, fs_coldone), all over. Noted here:
	ldrb r0,[r2,#1]			@the buffer of its rows, if the frame before was drawn (one that was not leaves the note there: a
	tst r0,#1			@fade can go on before the picture is on screen, Test Drive 2001) and has palettes by the line,
	beq 63f				@but no write behind them in the VBlank, where a sky or a status bar gets its first line's again
	cmp r1,#143			@(144 can be that already: RoboCop)
	movhi r0,#0
	bhi 62f
	ldr r1,[r12,#FS_NREC]
	cmp r1,#1
	movls r0,#1
	strlsb r0,[r2,#1]
	movls r0,#0
	bls 62f
	cmp r0,#FS_COLSTEADY*2		@Not if so many drawn in a row had them: no fade, a status bar with colours of its own. fs_colnote
	movhs r0,#0			@looks at four rows, 2 % of a frame each time: NBA 3 on 3 fell behind for that, and was torn
	bhs 62f
	add r0,r0,#2
	strb r0,[r2,#1]
	bl fs_colnote
	b 62f
61:	ldr r0,=colorcorrect		@none written in the frame before: what the game has now is that frame's
	ldrb r0,[r0]
	cmp r0,#0			@(as the GBC's LCD shows them: copied at line 75)
	ldreq r1,=gbc_palette
	bleq fs_coldone
	ldr r0,[r12,#FS_SKIP]
	ldr r2,=FS_COLONCE
	rsbs r1,r0,#1
	movmi r1,#0
	b 64f
62:	strb r0,[r2]
63:	ldr r0,[r12,#FS_SKIP]
	ldrb r1,[r2,#1]			@(how many in a row * 2 | this frame is drawn)
	bic r1,r1,#1
	cmp r0,#0
	orreq r1,r1,#1
64:	strb r1,[r2,#1]
	cmp r0,#0
	beq 65f
	ldr r1,[r12,#FS_SNAPL]		@a frame that is not drawn: none seen yet. For the next one drawn that is the same (fs_line0b: -1, or -2
	cmp r1,#145			@if the last one was in the VBlank)
	mvnlt r1,#0
	orrge r1,r1,#0x100
	str r1,[r12,#FS_SNAPL]
	ldr pc,=default_scanlinehook
65:
	.else
	ldr r0,[r12,#FS_SKIP]
	cmp r0,#0
	ldrne pc,=default_scanlinehook
	.endif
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
	mov r0,#0			@per-line palettes: no row yet
	str r0,[r12,#FS_LPCHG]
	bl_long fs_rowbuf
	ldr r0,=fs_linepal_off
	ldrb r0,[r0]
	eor r0,r0,#1
	str r0,[r12,#FS_RECON]
	mvn r0,#0
	str r0,[r12,#FS_SMH]		@(FS_SMASK is built at the first line drawn)
	mov r0,#0
	str r0,[r12,#FS_NREC]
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
	ldreq r0,=fs_hsave		@lines drawn at line 144: the tiles an HBlank DMA overwrites are kept
	ldreq r1,=fs_w55to
	streq r0,[r1]
	mvn r0,#0xFF000000
	str r0,[r12,#FS_SNL]
	ldr r0,=FS_XN			@(and FS_XS)
	mov r1,#0
	strh r1,[r0]
	ldr r0,=oband_state
	ldrb r0,[r0,#OB_START]
	str r0,[r12,#FS_DMAL]
	mov r1,#0
	ldr pc,=fs_rec
	.ltorg
3:	ldr r0,[r12,#FS_SKIP]		@line 0 itself (the frame was decided in line 153): tiles
	cmp r0,#0			@and maps written since then are still before the lines
	.if FS_BLINK
	ldrne pc,=fs_blinkskip
	.else
	ldrne pc,=default_scanlinehook
	.endif
	stmfd sp!,{r3-r9,r11,lr}
	bl_long fs_vramcheck
	ldr r12,=FS_STATE
	cmp r8,#0			@(tiles: sprites may show them)
	blne_long fs_sprmark
	ldr r12,=FS_STATE		@and a sprite DMA since then (fs_w46): its OAM
	ldr r0,[r12,#FS_DMAW]
	cmp r0,#0
	blne fs_oamline0
	.if FS_BLINK
	bl_long fs_blinkkeep
	.endif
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
3:	ldr pc,=fs_rec4			@to draw: noted, as fs_rec2 does

fs_sync_line:	@full_line_hook has noted line r1 (r0, r2; r12 = FS_STATE) and lines are drawn as they start
	@(FS_SYNC): into the back buffer
	stmfd sp!,{r3-r9,r11,lr}
	ldr r3,fs_latel			@one that is written to later?
	cmp r1,r3
	ldreq pc,=fs_sync_known
	str r0,[r12,#FS_RA]
	str r2,[r12,#FS_RB]
	ldr r0,[r12,#FS_WINREC]		@the window's line counter before this line
	mov r0,r0,lsr#16
	and r0,r0,#0xFF
	tst r2,#0x100
	subne r0,r0,#1
	str r0,[r12,#FS_WINLINE]
	bl fs_render
fs_sync_end:	ldmfd sp!,{r3-r9,r11,lr}
	ldr pc,=default_scanlinehook
fs_latel:	.word 255		@the next line of this frame that is known (fs_sync_known), 255: none
	.ltorg

	.pushsection .text
fs_sync_known:	@fs_sync_line: a line the game writes SCY, SCX or LCDC in after it has begun, as a rule the first one of its
	@status bar. It is drawn when the next one starts, with what it was given. It was drawn with the playfield's SCY and
	@SCX: a line of coloured dots over the bar of The Lion King - Simba's Mighty Adventure
	ldr r5,=FS_LLINE
	mov r3,#0
	str r3,[r5,#FS_LGOT]
	bl fs_latepend
	bl fs_latenext
	ldr r3,=fs_latel
	str r2,[r3]
	ldr pc,=fs_sync_end

fs_sync_late:	@fs_syncvec while a line waits: it is drawn, then line r1 as ever
	stmfd sp!,{r0-r9,r11,r12,lr}
	ldr r5,=FS_LLINE
	bl fs_latedraw
	ldmfd sp!,{r0-r9,r11,r12,lr}
	ldr pc,=fs_sync_line

fs_latepend:	@line r1, noted, waits. r5 = FS_LLINE, r12 = FS_STATE. r0,r2 = ?
	add r0,r1,#1
	str r0,[r5,#FS_LPEND]
	ldr r0,=fs_syncvec
	ldr r2,=fs_sync_late
	str r2,[r0]
	ldr r2,=FS_LNEW+4
	ldr r2,[r2,r1,lsl#3]
	ldr r0,[r12,#FS_WINREC]
	tst r2,#0x100
	subne r0,r0,#0x10000
	str r0,[r5,#FS_LREC]
	ldr r0,[r12,#FS_SYNC]		@(fs_w40t)
	orr r0,r0,#0x80000000
	str r0,[r12,#FS_SYNC]
	bx lr

fs_latenext:	@r2 = the next line known behind r1, 255: none. r5 = FS_LLINE. r3,r4 = ?
	add r2,r1,#1
0:	cmp r2,#144
	movhs r2,#255
	bxhs lr
	mov r3,r2,lsr#5
	add r3,r5,r3,lsl#2
	ldr r3,[r3,#FS_LBITS]
	and r4,r2,#31
	movs r3,r3,lsr r4
	orreq r2,r2,#31
	addeq r2,r2,#1
	beq 0b
1:	tst r3,#1
	bxne lr
	mov r3,r3,lsr#1
	add r2,r2,#1
	b 1b

fs_lateclr:	@line r1 is known no more. r5 = FS_LLINE. r0,r2-r4 = ?
	mov r2,r1,lsr#5
	add r2,r5,r2,lsl#2
	ldr r3,[r2,#FS_LBITS]
	and r4,r1,#31
	mov r0,#1
	bic r3,r3,r0,lsl r4
	str r3,[r2,#FS_LBITS]
	stmfd sp!,{r1,lr}
	mvn r1,#0
	bl fs_latenext
	str r2,[r5,#FS_LFIRST]
	ldmfd sp!,{r1,pc}

fs_late144:	@fs_line144: the last one that waits, and the next frame's first one. r5 = FS_LLINE. r0-r9,r11,r12 = ?
	str lr,[sp,#-4]!
	ldr r12,=FS_STATE
	mov r0,#0
	str r0,[r5,#FS_LN]
	ldr r0,[r12,#FS_SYNC]
	cmp r0,#0
	beq 1f
	ldr r1,=fs_latel		@one known that began as it was drawn and was not written to
	ldr r1,[r1]
	cmp r1,#144
	bllo fs_lateclr
1:	ldr r0,[r5,#FS_LPEND]
	cmp r0,#0
	blne fs_latedraw
	ldr r5,=FS_LLINE
	ldr r0,[r5,#FS_LFIRST]
	ldr r1,=fs_latel
	str r0,[r1]
	ldr pc,[sp],#4

fs_latedraw:	@the line that waits. r5 = FS_LLINE, r12 = FS_STATE. r0-r9,r11,r12 = ?
	str lr,[sp,#-4]!
	ldr r0,=fs_syncvec
	ldr r1,=fs_sync_line
	str r1,[r0]
	ldr r1,[r5,#FS_LPEND]
	mov r0,#0
	str r0,[r5,#FS_LPEND]
	ldr r0,[r12,#FS_SYNC]
	bic r0,r0,#0x80000000
	str r0,[r12,#FS_SYNC]
	sub r1,r1,#1
	cmp r1,#144			@(save code may have had its data here)
	ldrhs pc,[sp],#4
	ldr r0,[r5,#FS_LGOT]
	cmp r0,#0
	bleq fs_lateclr			@not written to this time
	ldr r2,=FS_LNEW
	add r2,r2,r1,lsl#3
	ldmia r2,{r3,r4}
	ldr r0,[r12,#FS_STAMP]
	eor r0,r0,r4
	movs r0,r0,lsr#12
	ldrne pc,[sp],#4		@(not of this frame)
	ldr r0,[r5,#FS_LREC]
	ldr r6,=FS_LREG			@as it was drawn, after all? (fs_asdrawn)
	add r6,r6,r1,lsl#3
	ldmia r6,{r6,r7}
	cmp r6,r3
	ldreq r8,[r12,#FS_BASECHG]
	cmpeq r8,#0
	bne 2f
	eor r8,r4,r7
	tst r8,#0x100
	bne 2f
	and r8,r4,#0xFF
	orr r8,r8,r0
	bic r7,r7,#0xD00
	cmp r8,r7
	subeq r4,r4,#0x1000		@(noted in the frame before)
	streq r4,[r2,#4]
	ldreq pc,[sp],#4
2:	str r3,[r12,#FS_RA]
	str r4,[r12,#FS_RB]
	mov r0,r0,lsr#16
	and r0,r0,#0xFF
	str r0,[r12,#FS_WINLINE]
	bl_long fs_render
	ldr pc,[sp],#4

fs_lateask:	@fs_scroll_now: line r3 has begun and lines are drawn as they start. r2 = 0: LCDC. Z set: note the value, it is
	@drawn when the next one starts. If it was not known, it was drawn for nothing: SCY or SCX in more than four of
	@those in a frame count from the next frame on. r0,r1,r4,r5 = ?
	ldr r5,=FS_LLINE
	ldr r0,[r5,#FS_LPEND]
	sub r0,r0,#1
	cmp r0,r3
	bxeq lr				@known, not drawn yet
	mov r4,r3,lsr#5
	add r4,r5,r4,lsl#2
	ldr r0,[r4,#FS_LBITS]
	mov r1,r0,ror r3
	tst r1,#1
	bne 1f				@known, and it began as it was drawn
	ldrb_ r1,hdma_kind		@NBA Jam 2001 (hack_nowait) never gets to know one: LCDC counts, as before, SCY and SCX do not.
	tst r1,#0x40			@It has no time left, and lost more sprites by the looking than this line is worth
	beq 2f
	cmp r2,#0
	bx lr
2:
	rsb r5,r3,#0
	mov r1,#1
	orr r0,r0,r1,ror r5
	str r0,[r4,#FS_LBITS]
	ldr r5,=FS_LLINE
	str r12,[r5]
	ldr r0,[r5,#FS_LFIRST]
	cmp r3,r0
	strlo r3,[r5,#FS_LFIRST]
	cmp r2,#0
	bxeq lr
	ldr r0,[r5,#FS_LN]
	add r0,r0,#1
	str r0,[r5,#FS_LN]
	cmp r0,#4
	bxhs lr				@(4: Z is set)
1:	cmp r0,r0
	bx lr

fs_lateput:	@fs_scroll_now, behind fs_lateask: line r1 is noted with the value. r0-r9,r11,r12 = ?
	ldr r12,=FS_STATE
	ldr r5,=FS_LLINE
	ldr r0,[r5,#FS_LPEND]
	sub r2,r0,#1
	cmp r2,r1
	streq r12,[r5,#FS_LGOT]
	bxeq lr
	stmfd sp!,{r1,lr}
	cmp r0,#0			@another one waits (all lines since were as drawn)
	blne fs_latedraw
	ldr r1,[sp]
	ldr r12,=FS_STATE
	ldr r5,=FS_LLINE
	str r12,[r5,#FS_LGOT]
	bl fs_latepend
	ldr r0,=fs_latel		@(known, but it had begun as it was drawn: the next one, then)
	ldr r2,[r0]
	cmp r2,r1
	ldmnefd sp!,{r1,pc}
	bl fs_latenext
	ldr r0,=fs_latel
	str r2,[r0]
	ldmfd sp!,{r1,pc}
	.ltorg
	.popsection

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
	ldr r0,=VRAM_chr_lastAddr	@tiles written since the last line (r0), or up to it
	ldrb r0,[r0]
	eor r0,r0,#0xFF
	ldr r2,[r12,#FS_TEV]
	orr r0,r0,r2
	ldr r2,[r12,#FS_TBURST]
	orrs r2,r2,r0
	blne fs_tilesnow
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
	mov r0,#0			@line 1, then only after a write: fs_newline
	str r0,[r12,#FS_PALW]
	b 8f
5:	@CGB without per-line palettes: the BG palettes changed since line 0? Then the BG of the
	@lines from here on uses banks 0-7, filled with the palettes as they are now (FS_PAL1)
	@by fs_present (two sets a frame: enough for a status bar with its own colours)
	ldr r0,[r12,#FS_PALW]
	cmp r0,#0
	beq 8f
	bl_long fs_secondset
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
	.pushsection .text
fs_secondset:	@fs_rec_slow, a palette written: the BG palettes as they are now to FS_PAL1 if they are
	@not line 0's (FS_PAL0). In ROM: only without per-line palettes. Uses r0,r2-r7,r9
	mov r0,#0
	str r0,[r12,#FS_PALW]
	ldr r0,[r12,#FS_WINREC]
	tst r0,#0x200
	bxne lr
	ldrb_ r0,gbcmode
	cmp r0,#0
	bxeq lr
	ldr r0,=gbc_palette
	add r2,r12,#FS_PAL0
	mov r3,#16
2:	ldr r4,[r0],#4
	ldr r6,[r2],#4
	cmp r4,r6
	bne 4f
	subs r3,r3,#1
	bne 2b
	bx lr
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
	bx lr
	.ltorg
	.popsection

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
	@then FS_OAMS2, FS_OAMS3, and later ones behind it (fs_oamx). Uses r0-r3,r12
	ldr r12,=FS_STATE
	ldr r2,[r12,#FS_DMAW]		@(1: OAM written by the CPU since the last line, fs_oam_W: the
	mov r0,#0			@OAM as it is now for the lines from this one on, as a band of
	str r0,[r12,#FS_DMAW]		@its own)
	cmp r2,#1
	orreq r2,r1,#0x100		@(bit 8: written by the CPU. Hoyle Card Games does it from line 0 to line 27: what it
	ldrne r2,=oband_state		@wrote after line 1 was missing, fs_line144 took the band for a DMA's)
	ldrneb r2,[r2,#OB_START]
fs_oamsnap_r2:	@fs_line144: r2 = the band's first line (ob_frame has already reset OB_START)
	ldr r0,[r12,#FS_DMAL]
	cmp r0,r2
	bxeq lr
	str r2,[r12,#FS_DMAL]
	str r12,[r12,#FS_SMH]		@(FS_SMASK is built again)
	ldr r0,[r12,#FS_SYNC]		@(lines drawn as they start: those from here on with the
	cmp r0,#0			@new OAM's sprites)
	strne r12,[r12,#FS_BASECHG]
	ldr r0,[r12,#FS_STAMP]
	and r3,r0,#0xC00
	cmp r3,#0xC00
	addne r0,r0,#0x400
	strne r0,[r12,#FS_STAMP]
	ldreq pc,=fs_oamx		@(the 4th or a later one)
	and r3,r0,#0xC00		@its first line (FS_SNL)
	mov r3,r3,lsr#7
	sub r3,r3,#8
	ldr r2,[r12,#FS_SNL]
	mov r0,#0xFF
	bic r2,r2,r0,lsl r3
	orr r2,r2,r1,lsl r3
	str r2,[r12,#FS_SNL]
	cmp r3,#8			@(its number * 8 - 8)
	ldrlo r2,=FS_OAMS
	ldreq r2,=FS_OAMS2
	ldrhi r2,=FS_OAMS3
	ldrb_ r0,gboamdirty		@(as OAM_R_rom)
	tst r0,#0x80
	ldreq_ r1,gb_oam_buffer_writing
	ldrne_ r1,gb_oam_buffer_screen
	.if FS_BLINK
	ldr r0,=FS_OAMS			@(the frame's first one)
	cmp r2,r0
	ldreq pc,=fs_blinksnap
	.endif
fs_oamsnap1:
	ldr r3,=fs_oamcopy+1
	mov r0,#0
	bx r3
	.ltorg

	.pushsection .text
fs_oamx:	@fs_oamsnap, the 4th sprite DMA during the frame's lines or a later one: the lines have the number of the third one
	@(FS_STAMP, 2 bits), and fs_smask looks for theirs by the line. FS_OAMS3 took them all: Hugo - Black Diamond Fever's
	@language menu has one per language, and showed 3 of 11; Rugrats in Paris' title had four. r1 = the line, r0,r2,r3 = ?
	ldr r3,=FS_XN
	ldrb r2,[r3]
	cmp r2,#FS_XMAX			@(all taken: the last one)
	movhi r2,#FS_XMAX
	subhs r2,r2,#1
	add r0,r2,#1
	strb r0,[r3]
	add r3,r3,#FS_XL
	ldrb r0,[r3,r2]
	strb r1,[r3,r2]
	eor r0,r0,r1			@not 0: another line, or another OAM, than in the last frame noted
	mov r1,#160
	mla r2,r1,r2,r3
	add r2,r2,#FS_XOAM-FS_XL
	ldrb_ r1,gboamdirty		@(as OAM_R_rom)
	tst r1,#0x80
	ldreq_ r1,gb_oam_buffer_writing
	ldrne_ r1,gb_oam_buffer_screen
	ldr r3,=fs_oamcopy+1
	bx r3
	.thumb
	.thumb_func
fs_oamcopy:	@fs_oamsnap: r2 = the 40 sprites at r1, FS_SNAPCHG |= r0 or what has changed there. r12 = FS_STATE. r0-r3 = ?
	push {r4-r7,lr}
	mov r7,#10
1:	.rept 2
	ldmia r1!,{r3,r4}
	ldr r5,[r2]
	ldr r6,[r2,#4]
	eor r5,r3
	eor r6,r4
	orr r0,r5
	orr r0,r6
	stmia r2!,{r3,r4}
	.endr
	sub r7,#1
	bne 1b
	ldr r1,=FS_STATE+FS_SNAPCHG
	ldr r2,[r1]
	orr r0,r2
	str r0,[r1]
	pop {r4-r7}
	pop {r3}
	bx r3

	.thumb_func
fs_smask:	@fs_sprsel: FS_SMASK from line r11 up to the line at which the next OAM begins (FS_SNL, FS_XL). First only a sprite's
	@first line and the one behind its last are changed, then each line gets the ones before it, too. in: r0 = the sprites'
	@height | the number of the line's OAM << 8 (3: the third one or a later one, fs_oamx), r7 = the height. r0-r6,r8,lr = ?
	push {lr}
	mov r4,r11
	mov r5,#144
	lsr r1,r0,#8
	cmp r1,#3
	beq 3f
	ldr r2,=FS_STATE+FS_SNL
	ldrb r6,[r2,r1]
	ldr r3,=FS_OAMC
	cmp r1,#1
	blo 6f
	ldr r3,=FS_OAMS
	beq 6f
	ldr r3,=FS_OAMS2
	b 6f
3:	ldr r2,=FS_XSTATE
	ldr r3,=FS_OAMS3
	ldrb r1,[r2]
	cmp r1,#FS_XMAX
	bls 4f
	mov r1,#FS_XMAX
4:	mov r6,#255
	sub r1,#1
	bmi 5f
	ldrb r6,[r2,#FS_XL]
	cmp r6,r4
	bhi 5f
	add r2,#1
	b 4b
5:	ldr r1,=FS_XSTATE
	sub r2,r1
	beq 6f
	mov r3,#160
	mul r3,r2
	add r3,r1
	sub r3,#160-FS_XOAM
6:	cmp r6,r4
	bls 7f
	cmp r6,r5
	bhs 7f
	mov r5,r6
7:	ldr r2,=FS_XSTATE		@Built one or two lines before, too? Then the next one comes soon, and only 8 lines are done:
	ldrb r6,[r2,#FS_XBL]		@Aladdin writes two sprites a line in twelve lines, each time it was built to the end
	strb r4,[r2,#FS_XBL]
	sub r6,r4,r6
	sub r6,#1
	cmp r6,#2
	bhs 7f
	mov r6,r4
	add r6,#8
	cmp r6,r5
	bhs 7f
	mov r5,r6
7:	ldr r2,=FS_STATE+FS_SMH
	lsl r1,r5,#16
	orr r1,r0
	str r1,[r2]
	str r3,[r2,#FS_OAMP-FS_SMH]
	ldr r2,=fs_dl			@(no line's sprites known)
	mov r1,#0
	mvn r1,r1
	str r1,[r2,#8]
	ldr r6,=FS_SMASK		@cleared, 2 lines at a time (the line before is drawn, the one behind is not built)
	mov r8,r6
	lsr r0,r4,#1
	lsl r0,r0,#4
	add r0,r6
	lsl r1,r5,#3
	add r1,r6
	mov r2,#0
	mov r6,#0
8:	stmia r0!,{r2,r6}
	stmia r0!,{r2,r6}
	cmp r0,r1
	blo 8b
	mov lr,r5			@the first line changed,
	mov r12,r4			@the last one
	mov r11,r6			@entries 0-31, then 32-39
	mov r6,#1
1:	ldrb r0,[r3]			@Y
	add r3,#4
	sub r0,#16			@top
	add r1,r0,r7			@bottom
	cmp r1,r4
	ble 4f
	cmp r0,r5
	bge 4f
	cmp r0,r4
	bge 2f
	mov r0,r4
2:	cmp r0,lr
	bge 2f
	mov lr,r0
2:	lsl r0,r0,#3
	add r0,r8
	ldr r2,[r0]
	eor r2,r6
	str r2,[r0]
	cmp r1,r5
	bge 3f
	lsl r0,r1,#3
	add r0,r8
	ldr r2,[r0]
	eor r2,r6
	str r2,[r0]
	add r1,#1
3:	cmp r1,r12
	ble 4f
	mov r12,r1
4:	lsl r6,r6,#1
	cmp r6,r11
	bne 1b
	cmp r6,#0
	bne 5f
	mov r0,#4
	add r8,r0
	lsl r0,r0,#6
	mov r11,r0
	mov r6,#1
	b 1b
5:	mov r11,r4
	mov r0,lr
	mov r1,r12
	cmp r1,r5
	ble 6f
	mov r1,r5
6:	sub r1,r1,r0
	ble 9f
	lsl r0,r0,#3
	ldr r2,=FS_SMASK
	add r0,r2
	mov r2,#0
	mov r6,#0
	lsr r1,r1,#1
	bcc 8f
	ldr r3,[r0]
	eor r2,r3
	ldr r3,[r0,#4]
	eor r6,r3
	stmia r0!,{r2,r6}
	cmp r1,#0
	beq 9f
8:	ldr r3,[r0]
	eor r2,r3
	ldr r3,[r0,#4]
	eor r6,r3
	stmia r0!,{r2,r6}
	ldr r3,[r0]
	eor r2,r3
	ldr r3,[r0,#4]
	eor r6,r3
	stmia r0!,{r2,r6}
	sub r1,#1
	bne 8b
9:	ldr r2,=FS_STATE
	mov r12,r2
	pop {r2}
	bx r2
	.align 2
	.ltorg
	.arm
fs_oamline0:	@fs_line0 in line 0 itself: a sprite DMA since line 153, where fs_basecheck took the
	@OAM (the VBlank ends in line 0). Its sprites are compared again (FS_OAMC, FS_OAMCHG).
	@Link's Awakening writes Link's tiles in the VBlank and loads the OAM after them: drawn
	@with the OAM before, Link came apart when he turned while walking (shield, sword)
	stmfd sp!,{r3-r6,r11,lr}
	bl fs_oamcheck
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_OAMCHG]
	orr r0,r0,r11
	str r0,[r12,#FS_OAMCHG]
	ldr r0,[r12,#FS_SYNC]		@(lines drawn as they start: all of them)
	cmp r0,#0
	cmpne r11,#0
	strne r12,[r12,#FS_BASECHG]
	ldmfd sp!,{r3-r6,r11,pc}

	.macro bl_vis w,t,to		@to "to" if this OAM entry is not on the screen
	and \t,\w,#0xFF
	sub \t,\t,#1
	cmp \t,#159
	bhs \to
	mov \t,\w,lsl#16
	mov \t,\t,lsr#24
	sub \t,\t,#1
	cmp \t,#167
	bhs \to
	.endm
	.macro bl_inner w,t,to		@to "to" if this entry is not near the edge of the screen (6 pixels from where it is off it)
	and \t,\w,#0xFF
	sub \t,\t,#23
	cmp \t,#115
	movlo \t,\w,lsl#16
	movlo \t,\t,lsr#24
	sublo \t,\t,#15
	cmplo \t,#139
	blo \to
	.endm
	.macro bl_near a,b,t,u		@"ls": these two are at most 6 pixels from each other, up or down and to the side
	and \t,\a,#0xFF
	and \u,\b,#0xFF
	sub \t,\t,\u
	add \t,\t,#6
	cmp \t,#12
	movls \u,\b,lsl#16
	movls \t,\a,lsl#16
	movls \u,\u,lsr#24
	rsbls \t,\u,\t,lsr#24
	addls \t,\t,#6
	cmpls \t,#12
	.endm
fs_blinksnap:	stmfd sp!,{r4,r5}	@fs_oamsnap, the frame's first sprite DMA after line 0: r1 = the OAM from here on. The one up to here was the last
	@frame's (Choplifter II loads it at line 7): as if this were line 0 of the next one
	ldr r4,=BL_F
	ldr_ r0,frame
	ldr r5,[r4,#BL_TILL]
	sub r5,r5,r0
	cmp r5,#64
	ldrhi r5,[r4,#BL_EACH]
	andhi r5,r5,r0
	subhi r5,r5,#2
	cmphi r5,#3
	bhi 1f
	stmfd sp!,{r2,r6,lr}
	ldr r2,=oband_state		@only if it is the only one of this frame, and that was the only one of the last, at about the same line
	ldrb r4,[r2,#OB_VBL]
	ldrb r5,[r2,#OB_SFIRST]
	ldrb r6,[r2,#OB_SLAST]
	ldrb r2,[r2,#OB_FIRST]		@(0: this one was written by the CPU)
	cmp r2,#0
	cmpne r5,#0
	moveq r4,#1
	cmp r5,r6
	beq 2f
	ldr r4,=fs_rate			@(automatic only)
	ldrb r4,[r4]
	cmp r4,#0
	mov r4,#1
	bne 2f
	stmfd sp!,{r0,r1,r12}		@several: fs_blinkhalf(frame, BL_NEW)
	ldr r1,=BL_F+BL_NEW
	ldr r3,=fs_blinkhalf
	mov lr,pc
	bx r3
	ldmfd sp!,{r0,r1,r12}
	ldr r2,=oband_state
	ldrb r2,[r2,#OB_FIRST]
2:
	sub r5,r5,r2
	add r5,r5,#8
	cmp r5,#16
	movhi r4,#1
	add r0,r0,#1
	cmp r4,#0
	mvnne r0,#0
	bl fs_blink
	ldmfd sp!,{r2,r6,lr}
1:	ldmfd sp!,{r4,r5}
	ldr pc,=fs_oamsnap1
fs_blinkdma:	@ob_dma: r1 = the list of the frame's first sprite DMA during its lines, r12 = the frame, one of the first four of 16. If the last one had several:
	@fsblink.c fs_blinklist. Keeps r0-r3
	stmfd sp!,{r0-r3,lr}
	ldr_ r0,scanlinehook
	ldr r3,=full_line_hook
	cmp r0,r3
	ldrne r3,=fs_idle_hook
	cmpne r0,r3
	bne 1f
	ldr r0,=fs_rate			@(automatic only)
	ldrb r0,[r0]
	cmp r0,#0
	bne 1f
	ldrb r0,[r2,#OB_SFIRST]
	ldrb r3,[r2,#OB_SLAST]
	cmp r0,r3
	beq 1f
	mov r0,r1
	mov r1,r12
	ldr r3,=fs_blinklist
	mov lr,pc
	bx r3
1:	ldmfd sp!,{r0-r3,lr}
	ldr pc,=ob_band1
fs_blinkskip:	@line 0 of a frame that is not drawn
	stmfd sp!,{lr}
	bl fs_blinkkeep
	ldmfd sp!,{lr}
	ldr pc,=default_scanlinehook
fs_blinkkeep:	@line 0 itself: this frame's OAM is kept, for fs_blink in one of the next two. Uses r0-r2
	ldr_ r0,frame
	ldr r1,=BL_F
	ldr r2,[r1,#BL_TILL]
	sub r2,r2,r0
	cmp r2,#64
	ldrhi r2,[r1,#BL_EACH]
	andhi r2,r2,r0
	cmphi r2,#4
	bxhi lr
	stmfd sp!,{r3-r6}
	and r2,r0,#1
	str r0,[r1,r2,lsl#2]
	rsb r2,r2,r2,lsl#3
	sub r1,r1,#BL_F-BL_OAM
	add r2,r1,r2,lsl#11		@(BL_ODD)
	ldrb_ r0,gboamdirty
	tst r0,#0x80
	ldreq_ r1,gb_oam_buffer_writing
	ldrne_ r1,gb_oam_buffer_screen
	ldr r0,=FS_STATE
	ldr r0,[r0,#FS_SKIP]
	cmp r0,#0			@(not drawn: those are the ones fs_blink takes sprites from)
	beq 2f
	ldr r0,=BL_F
	ldr r3,[r0,#BL_ADD+40]
	cmp r3,#0
	beq 3f
	stmfd sp!,{r0-r2,r12,lr}	@(it adds some: which tiles are new already?)
	ldr r3,=fs_blinkwritten
	mov lr,pc
	bx r3
	ldmfd sp!,{r0-r2,r12,lr}
3:
	ldr r3,[r0,#BL_ADD+12]		@(fsblink.c: misses. If the lists go together, the bits are not needed again)
	cmp r3,#0
	beq 2f
	ldr r3,[r0,#BL_ADD+20]		@(frame. The bits are of the places in the list of the one before that: Choplifter II's OAM of line 7 counts for the
	ldr_ r4,frame			@next frame, whose own list was not here yet, and its title lost all of them)
	eor r3,r3,r4
	tst r3,#1
	beq 2f
	ldr r3,[r0,#BL_ONCE]
	ldr r4,[r0,#BL_ONCE+4]
	ldr r5,[r0,#BL_OK]
	ldr r6,[r0,#BL_OK+4]
	orr r3,r3,r4
	orr r3,r3,r5
	orrs r3,r3,r6
	bne fs_blinkno			@(something blinks)
2:
fs_blinknor:	mov r0,#5
1:	ldmia r1!,{r3-r6}
	stmia r2!,{r3-r6}
	ldmia r1!,{r3-r6}
	stmia r2!,{r3-r6}
	subs r0,r0,#1
	bne 1b
	ldmfd sp!,{r3-r6}
	bx lr
fs_blinkno:	@fs_blinkkeep: r1 = this frame's OAM, r2 = the one of two frames before. BL_NO is of a place in the list. If there is another sprite
	@now (another tile, more than 6 pixels away), it is looked at again at once: the lower half of the figure in the title of Oira
	@Jajamaru! Sekai Daibouken had moved up to the places of something else in the list, and was missing for half a second. r0,r3-r6 = ?
	stmfd sp!,{r1,r2,r12,lr}	@(And so is one that blinks: it is of a place in the list, too)
	mov r0,r1
	mov r1,r2
	ldr r2,=BL_F+BL_NEW
	ldr r3,=fs_blinkold
	mov r6,sp			@(as in fs_blink: the stack in video RAM, no line's sprites known)
	ldr sp,=FS_PTMP
	mov lr,pc
	bx r3
	mov sp,r6
	ldr r3,=fs_dl
	mvn r4,#0
	str r4,[r3,#8]
	ldmfd sp!,{r1,r2,r12,lr}
	b fs_blinknor
fs_blink0:	@fs_oamcheck: only what was seen in the frame before. If that had a DMA during its lines, the OAM of its line 0 counted only
	@up to there: Mr. Do!'s first one is for the status bar, but has an old sprite at line 128 as well, which stood there for nine seconds
	ldr r2,=oband_state
	ldrb r2,[r2,#OB_SFIRST]
	cmp r2,#0
	mvnne r0,#0			@(no such frame: none)
fs_blink:	@fs_oamcheck, r0 = the frame, r1 = its OAM: out r1 = the one to draw, with what blinks (fsblink.c). Uses r0-r6
	stmfd sp!,{r1,r7-r9,r12,lr}
	ldr r12,=BL_F
	ldr r4,=fs_rate			@(automatic only: a fixed rate stays as it is)
	ldrb r4,[r4]
	cmp r4,#0
	bne 9f
	and r3,r0,#1
	eor r2,r3,#1
	ldr r4,[r12,r3,lsl#2]		@(neither is known, or one of them)
	ldr r5,[r12,r2,lsl#2]
	add r4,r4,#2
	add r5,r5,#1
	cmp r4,r0
	cmpeq r5,r0
	bne 9f
	rsb r3,r3,r3,lsl#3
	rsb r2,r2,r2,lsl#3
	sub r4,r12,#BL_F-BL_OAM
	add r3,r4,r3,lsl#11		@two frames before (BL_ODD)
	add r4,r4,r2,lsl#11		@the frame before
	str r0,[r12,#BL_ADD+20]		@(fsblink.c: struct group, frame)
	ldrb_ r2,lcdctrl0frame
	and r2,r2,#4
	ldrb_ r5,gbcmode
	cmp r5,#0
	orrne r2,r2,#8
	str r2,[r12,#BL_ADD+16]		@(mode)
	ldr r5,=FS_STATE
	ldr r5,[r5,#FS_STAMP]
	str r5,[r12,#BL_ADD+36]		@(passes)
	mov r0,r1
	mov r1,r4
	mov r2,r3
	add r3,r12,#BL_NEW
	ldr r5,=fs_blinkfind
	mov r6,sp			@Its stack is in video RAM (up to 300 bytes, IWRAM has not that much to spare: Choplifter II), where the
	ldr sp,=FS_PTMP			@sprites of a line are while it is drawn: FS_SEL, FS_DLS, 424 bytes. (Interrupts put theirs there, too)
	mov lr,pc
	bx r5
	mov sp,r6
	ldr r1,=fs_dl			@(no line's sprites known)
	mvn r2,#0
	str r2,[r1,#8]
	cmp r0,#0
	strne r0,[sp]			@(it is where the one of two frames before was: fs_blinkkeep has this frame's there next)
	movne r2,#FS_SELMAX
	bne 91f
9:	mov r2,#10
91:	ldr r3,=fs_selmax		@so many on a line
	ldr r0,=0xE3540000		@(cmp r4,#)
	orr r0,r0,r2
	str r0,[r3]
	ldmfd sp!,{r1,r7-r9,r12,pc}
	.ltorg

fs_oamcheck:	@the OAM (the one the game sees, as OAM_R_rom) vs FS_OAMC, copied there: r11 = the lines
	@(FS_OAMCHG) with other sprites. Uses r0-r6
	str lr,[sp,#-4]!
	mov r11,#0
	ldr r0,=objl_learning		@what the CPU writes to it before line 1 is seen (line0_work puts back what belongs there)
	ldr r1,=OBJL_LEARN_ON
	ldr r2,=fs_oam_late
	str r1,[r0]
	str r2,[r0,#12]
	ldrb_ r0,gboamdirty
	tst r0,#0x80
	ldreq_ r1,gb_oam_buffer_writing
	ldrne_ r1,gb_oam_buffer_screen
	.if FS_BLINK
	ldr r4,=BL_F
	ldr_ r0,frame
	ldr r5,[r4,#BL_TILL]
	sub r5,r5,r0
	cmp r5,#64
	ldrhi r5,[r4,#BL_EACH]
	andhi r5,r5,r0			@(frames 2 to 5 of every 32, or 16: behind real time only one in four is drawn)
	subhi r5,r5,#2
	cmphi r5,#3
	blls fs_blink0
	.endif
	ldr r2,=FS_OAMC
	adr lr,0f
	ldr pc,=fs_oamcmp
0:	ldr r0,=oaml0_on		@Castlevania II (gamespecific.s hack_oamperm)
	ldrb r0,[r0]
	tst r0,#0x40
	cmpne r11,#0
	blne fs_oamperm
	ldr pc,[sp],#4

fs_bandline:	@OAM written by the CPU from line r1 on: r1 = the line from which the frame's last OAM is shown. A game
	@that moves sprites down two a line (Godzilla - Monster Wars at lines 94-99, the upper half of its legs
	@becomes the lower one) has them all until their line: those not moved yet were missing on lines 94 and
	@95. So where the first one moved begins, at most the line after the last write. r0,r2-r5,r7 = ?
	ldrb_ r0,gboamdirty		@(as OAM_R_rom)
	tst r0,#0x80
	ldreq_ r2,gb_oam_buffer_writing
	ldrne_ r2,gb_oam_buffer_screen
	ldr r3,=FS_OAMC
	ldr r4,=FS_OAMLAST
	ldr r4,[r4]
	add r4,r4,#1
	mov r5,#40
1:	ldr r0,[r2],#4
	ldr r7,[r3],#4
	cmp r0,r7
	beq 2f
	and r0,r0,#0xFF
	sub r0,r0,#1			@(hidden: 0, or 160 and more)
	cmp r0,#159
	bhs 2f
	sub r0,r0,#15
	cmp r0,r4
	movlt r4,r0
2:	subs r5,r5,#1
	bne 1b
	cmp r4,r1
	movgt r1,r4
	bx lr
	.ltorg

@----------------------------------------------------------------------------
fs_line144:	@full_line_hook at line 144, where Satoru has just waited for the GBA's vblank
	@(newframe_vblank) unless the game is behind: draw the frame noted
@----------------------------------------------------------------------------
	ldr r0,=fs_idle_hook		@(nothing more until line 0)
	str_ r0,scanlinehook
	ldr r0,=FF55_W
	ldr r1,=fs_w55to
	str r0,[r1]
	stmfd sp!,{r3-r9,r11,lr}
	ldr r5,=FS_LLINE
	ldr r0,[r5]
	cmp r0,#0
	blne fs_late144
	ldr r12,=FS_STATE		@per-line palettes: the rows from the last change on
	ldr r0,[r12,#FS_RECON]
	ldr r1,[r12,#FS_NREC]
	cmp r0,#0
	cmpne r1,#0
	blne_long fs_palend
	ldr r12,=FS_STATE
	mov r0,#0
	str r0,[r12,#FS_RECON]
	ldr r2,=oband_state		@OAM written by the CPU during the lines (objl_band: NBA Jam 2001
	ldrb r1,[r2,#OB_SFIRST]		@writes its players' sprites at lines 5-15, after the VBlank's
	cmp r1,#0			@DMA): the lines from its band on show the OAM as it is now, as
	ldrneb r1,[r2,#OB_SLAST]	@in the normal screen (ob_frame has just put the frame's band
	cmpne r1,#0			@in OB_SFIRST/OB_SLAST; a DMA band was taken at its line: no change)
	beq 0f
	ldr r12,=FS_STATE
	ldr r0,=game_flags		@(gamespecific.s hack_slugfest: Ken Griffey Jr.'s Slugfest. Drawn at line 144 its menu had, every
	ldrb r0,[r0]			@fifth frame, a picture of the next tiles with the last colours. Drawn as they start, FS_SYNC below,
	tst r0,#4			@the lines are shown together)
	strne r12,[r12,#FS_MIDW]
	ldr r2,=FS_XSTATE
	ldrb r2,[r2,#FS_XS]		@(fs_oam_y has kept others for the lines before)
	cmp r2,r1
	movhi r1,r2
	bhi 1f
	ldr r0,[r12,#FS_DMAL]
	cmp r0,r1
	beq 0f
	ldrb_ r0,hdma_kind		@(gamespecific.s hack_bandline)
	tst r0,#0x20
	blne fs_bandline
1:	mov r0,#144
	bl_long fs_oamband
	ldr r12,=FS_STATE
0:	@tiles (FS_MIDW) or maps (their dirty bits, which fs_dirtyscan
	ldr r0,[r12,#FS_MIDW]		@cleared at line 0) written by the CPU during the lines, or
	ldrb_ r2,dma_blocks_total	@an HBlank DMA still going on? Then the lines of the next 8
	orr r0,r0,r2			@frames are drawn as they start (FS_SYNC). An HBlank DMA
	ldr r1,=dirty_map_words		@that is through by now (Donkey Kong Country: 38 lines of
	.rept 2				@tiles every frame) has left whole tiles: drawn with them,
	ldmia r1!,{r2-r9}		@the lines above it show them a frame early. Not the tiles'
	orr r0,r0,r2			@dirty bits: store_recent_tiles or store_dirty_packets
	orr r3,r3,r4			@(lcd.s) have taken them at line 144, with those of the
	orr r5,r5,r6			@vblank before
	orr r7,r7,r8
	orr r0,r0,r9
	orr r0,r0,r3
	orr r0,r0,r5
	orr r0,r0,r7
	.endr
	ldr r1,[r12,#FS_SYNC]
	bl fs_parity			@(r2: 8 for those written, else one less)
	str r2,[r12,#FS_SYNC]
	ldr r2,[r12,#FS_SNL]		@the OAMs after sprite DMAs are not those of the last frame
	ldr r3,[r12,#FS_SNLP]		@noted, or start at other lines: sprites are drawn again
	str r2,[r12,#FS_SNLP]		@(fs_basecheck compares line 0's)
	eor r2,r2,r3
	ldr r3,=FS_XN
	ldrb r4,[r3]
	ldrb r5,[r3,#FS_XNP]
	strb r4,[r3,#FS_XNP]
	eor r4,r4,r5
	orr r2,r2,r4
	ldr r3,[r12,#FS_SNAPCHG]
	orrs r3,r2,r3
	ldr r2,[r12,#FS_OAMCHG]		@(then on every line; else fs_basecheck's lines)
	mvnne r2,#0
	str r2,[r12,#FS_OAMCHG]
	ldr r3,[r12,#FS_ANY]		@(a line noted was as drawn after all: any other?)
	cmp r3,#2
	bleq_long fs_anylook
	ldr r3,[r12,#FS_NREC]		@no palette written during this frame's lines nor in the VBlank
	cmp r3,#1			@before it (FS_SNAPL still -1, fs_line0), and the picture on
	bhi 2f				@screen has entries for more than 40 lines: the game left one
	ldr r3,[r12,#FS_SNAPL]		@frame's writes out. Alone in the Dark - The New Nightmare fills
	cmn r3,#1			@memory at a change of scene, from line 76 on into the next
	bne 2f				@frame, whose start it misses: no palette writes from line 143
	ldr r3,[r12,#FS_NSHOW]		@of the one to line 146 of the other, and all its lines came in
	cmp r3,#40			@the colours of line 0, for the four or five frames until the (not 17 to 33: a fade that writes
					@all 32 colours in the lines, two or one in each. Each step stayed too long)
	ldrgt r4,=FS_ONCE		@(not if those entries were fs_firstlines' one frame)
	ldrgt r4,[r4]
	cmpgt r4,#0x3E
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
	ldr r3,[r12,#FS_ANY]		@(all its lines if this one had something to draw. Towers fades, writing in every
	orrs r3,r3,r2			@second frame: 144 lines for nothing)
	strne r12,[r12,#FS_VCHG]
	b 9f
2:
	ldrb_ r3,sgb_mask		@frozen since its line 0 (fs_line0): what came after that is not to be seen. Not drawn if the BG
	cmp r3,#1			@went off or on (Madden '95: half a picture for 20 frames), or tiles or maps were written (r0).
	bne 5f				@Else it is: Pac-In-Time shows a frame or two between two freezes for each step of a fade, and
	ldrb_ r3,lcdctrl		@the first one with its new attributes was left out (a yellow shoe for 8 frames)
	ldrb_ r4,lcdctrl0frame
	eor r3,r3,r4
	tst r3,#1
	cmpeq r0,#0
	strne r12,[r12,#FS_VCHG]
	bne 9f
5:
	ldr r3,[r12,#FS_ANY]
	cmp r1,#0
	bne 1f
	cmp r0,#0			@seen first: this frame is not drawn, and the next one
	strne r12,[r12,#FS_VCHG]	@draws all its lines
	bne 9f
	orr r3,r3,r2			@lines noted, sprites to draw again, or new palettes
	ldr r2,[r12,#FS_NREC]
	cmp r2,#1
	blhi fs_firstlines
	ldr r2,[r12,#FS_PALCHG]		@(per-line ones: recorded for this frame, whatever they are)
	orr r3,r3,r2
	ldr r2,[r12,#FS_NREC]
	cmp r2,#1
	orrhi r3,r3,#1
	bl fs_oneset
	cmp r3,#0
	blne_long fs_burst_timed
	b 9f
1:	ldr r2,[r12,#FS_PALCHG]
	orr r3,r3,r2			@drawn as they started: the frame waits for the vblank
	ldr r2,[r12,#FS_NREC]
	cmp r2,#1
	blhi fs_firstlines
	ldr r2,[r12,#FS_NREC]
	cmp r2,#1
	orrhi r3,r3,#1
	bl fs_oneset
	cmp r3,#0
	movne r3,#1
	strne r3,[r12,#FS_READY]
9:	bl fs_latewait
	ldmfd sp!,{r3-r9,r11,lr}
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
	.pushsection .text
fs_rowsnew:	@fs_burst, palettes by the line in the frame noted or on screen: r7 = 64 if a quarter of the colours is new (of
	@line 0's and of the rows for 5 lines), or if only one of the two has them; else 0. r12 = FS_STATE. Uses r2,r4-r7,r9
	mov r7,#64
	cmp r2,#1
	cmphi r4,#1
	bxls lr
	stmfd sp!,{r0,r1,r3,r8,r11,lr}
	ldr r0,[r12,#FS_SHOWB]
	ldr r1,[r12,#FS_RECB]
	ldr r2,[r0,#LP_OFF]		@(the same palettes change?)
	ldr r3,[r1,#LP_OFF]
	cmp r2,r3
	ldr r2,[r0,#LP_SIZE]
	ldreq r3,[r1,#LP_SIZE]
	cmpeq r2,r3
	bne 9f
	mov r8,#0			@words that differ
	mov r9,#0			@of so many
	mov r3,#64
	mov r4,r0
	mov r5,r1
	bl 3f
	mov r11,#16
1:	mov r4,r1
	bl 5f
	mov r5,r4
	mov r4,r0
	bl 5f
	mov r3,r2
	bl 3f
	add r11,r11,#32
	cmp r11,#160
	blo 1b
	cmp r8,r9,lsr#2
	movhs r7,#64
	movlo r7,#0
9:	ldmfd sp!,{r0,r1,r3,r8,r11,pc}
3:	add r9,r9,r3,lsr#2
4:	ldr r6,[r4],#4
	ldr r7,[r5],#4
	cmp r6,r7
	addne r8,r8,#1
	subs r3,r3,#4
	bgt 4b
	bx lr
5:	ldr r6,[r4,#LP_FIRST]		@r4 = buffer -> its palettes that change, on GBA line r11
	subs r6,r11,r6
	ldrmi r6,[r4,#LP_OFF]
	addmi r4,r4,r6
	bxmi lr
	ldr r7,[r4,#LP_N]
	cmp r6,r7
	subhs r6,r7,#1
	mul r7,r6,r2
	add r4,r4,r7
	add r4,r4,#LP_ROWS
	bx lr
fs_burst_timed:	@fs_burst, and how long a page took (FS_PAGET), for the next one. r12 = FS_STATE. r0-r3,r12 = ? after it.
	@Before the first line is drawn every instruction counts: a picture that the display just did not overtake would be
	@torn (Pocket Music scrolls 2 lines ahead of it). So only the time is noted there, and what page it was is seen after it
	stmfd sp!,{lr}
	mov r1,#REG_BASE
	ldrh r0,[r1,#REG_VCOUNT]
	ldr r1,[r12,#FS_VBL]
	orr r0,r0,r1,lsl#8
	bl fs_lenf
	ldr r0,[r12,#FS_READY]
	cmp r0,#5
	blhs fs_waitshown
	mov r1,#REG_BASE
	ldrh r0,[r1,#REG_VCOUNT]
	ldr r1,[r12,#FS_VBL]
	orr r0,r0,r1,lsl#8
	ldr r1,[r12,#FS_OAMCHG]		@(fs_ontjudge)
	stmfd sp!,{r0,r1}
	bl fs_burst
	mov r1,#REG_BASE
	ldrh r0,[r1,#REG_VCOUNT]
	ldr r12,=FS_STATE
	ldr r1,[r12,#FS_VBL]
	orr r0,r0,r1,lsl#8		@done
	ldr r1,=FS_PAGE
	ldr r2,[r1,#FS_PAGEW-FS_PAGE+4]	@what it waited, and from now on the game's spare time until the next frame drawn
	str r2,[r1,#FS_PAGEW-FS_PAGE]
	mov r3,#0
	str r3,[r1,#FS_PAGEW-FS_PAGE+4]
	ldr r2,=idle_lines
	str r3,[r2]
	ldr r2,[sp]			@begun
	ldr r3,[r1,#FS_PAGEAT-FS_PAGE]	@(after the wait)
	cmp r3,#0
	movne r2,r3
	str r2,[sp]
	mov r3,#0
	strne r3,[r1,#FS_PAGEAT-FS_PAGE]
	and r3,r0,#0xFF			@GBA lines from the one to the other
	subs r3,r3,#160
	addmi r3,r3,#228
	mov r0,r0,lsr#8
	sub r0,r0,r2,lsr#8
	add r3,r3,r0,lsl#8		@(vblanks * 228)
	sub r3,r3,r0,lsl#5
	add r3,r3,r0,lsl#2
	and r2,r2,#0xFF
	subs r2,r2,#160
	addmi r2,r2,#228
	sub r3,r3,r2
	ldr r1,[r12,#FS_STAMP]
	mov r1,r1,lsr#12
	orr r1,r3,r1,lsl#12
	ldr r2,=FS_ONTD
	str r1,[r2]
	ldr r1,=FS_ONT			@how much longer than counted (fs_ontime)
	ldr r2,[r1]
	mov r0,#0
	str r0,[r1]
	ldr lr,[r1,#FS_ONTHOLD-FS_ONT]
	str r0,[r1,#FS_ONTHOLD-FS_ONT]
	cmp lr,#2			@(it waited for the display: nothing to learn from that)
	moveq r2,#0
	moveq r3,#0
	streq r3,[sp]			@(fs_ontjudge)
	mov r0,r3,lsl#10
	mov r2,r2,ror#20		@(some lines of it aside, and copied: half a GBA line each)
	and lr,r2,#0xFF
	bic r2,r2,#0xFF
	mov r2,r2,ror#12
	sub r0,r0,lr,lsl#9
	cmp lr,#0			@(that is what it cost, and not what fs_ontime took it for)
	movne lr,lr,lsr#1
	strne lr,[r1,#FS_PAGEW-FS_ONT]
	tst r2,#0x10000			@(all of them: a tenth less if it had not been, or a third with nothing but sprites on most
	bic r2,r2,#0x10000		@lines: their BG is there on the screen)
	beq 6f
	cmp r2,#2464
	subhs r0,r0,r0,lsr#4
	subhs r0,r0,r0,lsr#5
	sublo r0,r0,r0,lsr#2
	sublo r0,r0,r0,lsr#4
6:	bl fs_ontjudge
	add sp,sp,#8
	cmp r2,#480
	blo 7f
	stmfd sp!,{r1,r3}
	mov r1,r2
	swi 0x060000			@(r0 / r1)
	ldmfd sp!,{r1,r3}
	ldr r2,[r1,#4]			@the most: an eighth of the way back to this one
	subs r2,r2,r0
	movle r2,r0
	subgt r2,r2,r2,lsr#3
	addgt r2,r0,r2
	subgt r2,r2,#1
	str r2,[r1,#4]
	ldr r2,[r1,#8]			@and the least
	cmp r2,r0
	movhs r2,r0
	addlo r2,r2,#1
	str r2,[r1,#8]
7:	ldr r1,=FS_PAGE
	ldr r12,=FS_STATE
	cmp r3,#FS_PAGEMIN
	ldmlofd sp!,{pc}
	ldr r1,[r12,#FS_STAMP]		@Every 12th line looked at: 8 of the 12 noted? Then it was a page
	mov r1,r1,lsr#12
	ldr r2,=FS_LNEW + 4 + 6*8
	mov r12,#(12 << 8)
5:	ldr r0,[r2],#12*8
	cmp r1,r0,lsr#12
	addeq r12,r12,#1
	sub r12,r12,#0x100
	cmp r12,#0x100
	bhs 5b
	cmp r12,#8
	ldmlofd sp!,{pc}
	ldr r1,=FS_PAGE
	ldr r0,[r1,#FS_PAGEN-FS_PAGE]	@(the first one: FS_PAGET is a guess)
	str r12,[r1,#FS_PAGEN-FS_PAGE]
	cmp r0,#0
	ldrne r2,[r1,#FS_PAGET-FS_PAGE]	@(a menu takes less than the game behind it: the longest one of the last few)
	subnes r2,r2,r3
	addgt r3,r3,r2
	subgt r3,r3,r2,lsr#3
	str r3,[r1,#FS_PAGET-FS_PAGE]
	ldmfd sp!,{pc}
fs_framewait:	@newframe_vblank at line 144, full screen. r0 = the GBA's vblanks since the last frame's end (vblank_happened; 1
	@in fast mode): one of them was this frame's, or it waits for the next one (reenable_vblank). But a page (most of the
	@lines noted) is drawn first, and the wait comes behind it (fs_latewait): time that would go by unused. Begun in the
	@vblank it takes longer than the display needs to get there, which showed the lines below as they were, for a frame,
	@in every one: B.C. Kid 2 at a fixed rate of 60, Mickey's Speedway USA, 17 of 47 games. Begun behind the display it is
	@done, or far enough ahead, when the next picture starts, and has its palettes then (fs_behind). Uses r0-r7,r12
@----------------------------------------------------------------------------
	ldr r1,=FS_EARLY
	mov r2,#0
	str r2,[r1]
	cmp r0,#0
	bne 9f
	ldrb_ r0,novblankwait_
	cmp r0,#0
	bne 8f
	ldr_ r0,scanlinehook		@(a frame to draw)
	ldr r2,=full_line_hook
	cmp r0,r2
	bne 8f
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_SYNC]
	ldr r2,[r12,#FS_ANY]
	cmp r0,#0
	cmpeq r2,#1
	blo 8f
	tst cycles,#CYC_LCD_ENABLED
	beq 8f
	ldr r0,=REG_BASE+REG_IE		@(the vblank is here, its interrupt waits: disable_gba_vblank)
	ldrh r0,[r0,#2]
	tst r0,#1
	bne 8f
	ldr r0,[r12,#FS_STAMP]		@every 4th line: r4 = 4 of the lines noted, r7 = the last one, r5 = how far the first one,
	mov r0,r0,lsr#12		@or one behind a gap, is ahead of the drawing (1.25 GBA lines each, or more)
	ldr r2,=FS_LNEW+4
	mov r3,#0
	mov r4,#0
	mov r5,#0
	mov r7,#0
1:	ldr r6,[r2],#4*8
	cmp r0,r6,lsr#12
	bne 2f
	mov r7,r3
	add r6,r3,r3,lsr#3		@(GBA line = line * 1.11)
	sub r6,r6,r4
	sub r6,r6,r4,lsr#2
	cmp r6,r5
	movgt r5,r6
	add r4,r4,#4
2:	add r3,r3,#4
	cmp r3,#144
	blo 1b
	cmp r4,#96
	blo 8f
	cmp r5,#50
	bhs 8f
	ldr r0,[r1,#FS_PAGET-FS_EARLY]	@How long the last ones took: in time from the vblank on?
	add r7,r7,r7,lsr#3
	add r7,r7,#45
	cmp r0,r7
	bls 8f
	add r5,r5,#70			@behind the display, which is at GB line n at 68 + 1.11 n. Until then the wait costs nothing
	mov r2,#REG_BASE		@either
4:	ldrh r0,[r2,#REG_VCOUNT]
	subs r0,r0,#160
	addmi r0,r0,#228
	cmp r0,r5
	blo 4b
	ldr r2,[r12,#FS_VBL]
	add r0,r0,r2,lsl#8
	str r0,[r1]
	ldr pc,=after_wait
9:	sub r0,r0,#1			@(one of the vblanks this frame and the ones before took)
	strb_ r0,vblank_happened
	ldr pc,=after_wait
8:	ldr pc,=reenable_vblank
fs_latewait:	@fs_line144 is through: the wait that fs_framewait put off, and how long the page took. r0-r3,r12=?
	ldr r1,=FS_EARLY
	ldr r0,[r1]
	cmp r0,#0
	bxeq lr
	mov r2,#0
	str r2,[r1]
	stmfd sp!,{lr}
	mov r3,#REG_BASE
	ldrh r2,[r3,#REG_VCOUNT]
	subs r2,r2,#160
	addmi r2,r2,#228
	and r3,r0,#0xFF
	sub r2,r2,r3
	ldr r12,=FS_STATE
	ldr r3,[r12,#FS_VBL]
	sub r3,r3,r0,lsr#8
	and r12,r0,#0xFF
	mov r0,#228
	mla r2,r0,r3,r2
	sub r3,r0,r12			@The lines until the vblank, which it was drawn in instead of a wait: time to spare, for the
	cmp r3,r2			@next page to wait in (fs_burst, r11. Hoyle Casino draws three in a row: the third one had
	movgt r3,r2			@none, and was overtaken)
	str r3,[r1,#FS_PAGEW-FS_EARLY]
	cmp r2,#FS_PAGEMIN		@(from there on fs_burst_timed has noted it)
	bhs 1f
	cmp r2,#64			@(nothing was drawn: written during its lines)
	blo 1f
	ldr r3,[r1,#FS_PAGET-FS_EARLY]	@(as there)
	subs r3,r3,r2
	addgt r2,r2,r3
	subgt r2,r2,r3,lsr#3
	str r2,[r1,#FS_PAGET-FS_EARLY]
1:	bl disable_gba_vblank		@as newframe_vblank
	ldrb_ r0,vblank_happened
	subs r0,r0,#1
	bmi 2f
	strb_ r0,vblank_happened
	ldmfd sp!,{lr}
	b reenable_gba_vblank
2:	mov r1,#REG_BASE		@(the BIOS's flag may be of one before)
	ldrb r0,[r1,#-8]
	bic r0,r0,#1
	strb r0,[r1,#-8]
	bl waitframe2
	mov r0,#0
	strb_ r0,vblank_happened
	ldmfd sp!,{pc}
	.ltorg
fs_burst:	@the palettes of the frame noted, then its lines into the bitmap, top first.
	@Uses r0-r9,r11,r12
@----------------------------------------------------------------------------
	stmfd sp!,{lr}
	ldr r12,=FS_STATE		@The screen has been of one colour for a while, and lines to draw: they come first,
	ldr r0,[r12,#FS_ANY]		@unseen, and the palettes at the next vblank. A game that comes out of a black screen
	cmp r0,#0			@has a whole new picture, which the display overtakes: it showed the old one,
	beq 3f				@below, in the new colours for a frame (NASCAR 2000, on to the race; Moorhuhn 3).
	ldr r0,=FS_ONECOL		@Not after a flash (Bad Badtz-Maru Robo Battle: two frames white, two of the picture)
	ldr r0,[r0]
	cmp r0,#3
	bhs 9f
	cmp r0,#1			@but for a page begun in the middle of the display's picture that is overtaken in the next one
	blo 3f				@for sure: The Jungle Book's menu, after two black frames
	mov r1,#REG_BASE
	ldrh r1,[r1,#REG_VCOUNT]
	subs r1,r1,#160
	bhs 3f
	ldr r0,=FS_PAGET
	ldr r0,[r0]
	add r0,r0,r1
	cmp r0,#FS_PAGEOVER
	bls 3f
9:
	ldrb_ r3,gbcmode
	cmp r3,#0
	movne r3,#16
	bne 1f
	ldrb_ r3,sgbmode
	cmp r3,#0
	movne r3,#8
	moveq r3,#2
1:	mov r4,r3
	ldr r2,=FS_PALS
	ldr r0,[r2]
	cmp r0,r0,ror#16
	bne 3f
2:	ldr r1,[r2],#4
	cmp r1,r0
	bne 3f
	subs r3,r3,#1
	bne 2b
	ldr r1,[r12,#FS_NSHOW]		@palettes by the line on screen: all their rows, too
	cmp r1,#1
	bls 5f
	ldr r2,[r12,#FS_SHOWB]
	ldr r3,[r2,#LP_N]
	ldr r1,[r2,#LP_SIZE]
	mul r3,r1,r3
	add r2,r2,#LP_ROWS
4:	ldr r1,[r2],#4
	cmp r1,r0
	bne 3f
	subs r3,r3,#4
	bgt 4b
5:	ldr r1,[r12,#FS_NREC]		@And the new ones: still one colour (a game makes its next picture behind a
	cmp r1,#1			@black screen)? Then nothing can be seen too early: at once
	bhi 7f
	ldr r2,=gbc_palette2
	ldr r0,[r2]
	cmp r0,r0,ror#16
	bne 7f
6:	ldr r1,[r2],#4
	cmp r1,r0
	bne 7f
	subs r4,r4,#1
	bne 6b
	b 3f
fs_noted:	@out: r4 = the lines noted in this frame. Takes about three GBA lines. Uses r0,r1,r3,r5
	ldr r3,=FS_LNEW+4
	ldr r1,[r12,#FS_STAMP]
	mov r1,r1,lsr#12
	mov r5,#144
	mov r4,#0
8:	.rept 2
	ldr r0,[r3],#8
	cmp r1,r0,lsr#12
	addeq r4,r4,#1
	.endr
	subs r5,r5,#2
	bne 8b
	bx lr
7:	bl fs_noted			@Few lines to draw: the picture there was, and right in the new colours
	cmp r4,#48
	blo 3f
	mov r0,#4			@(2 at the end of the burst, which can take longer than to the next vblank)
	str r0,[r12,#FS_READY]
	ldr pc,=fs_burst_go
3:	mov r2,#REG_BASE		@A page (most of the lines) takes 200-330 GBA lines to draw. Begun in the vblank, the
	ldrh r0,[r2,#REG_VCOUNT]	@display can overtake it below: the page before, in the new colours, for a frame. Begun
	ldr r3,=FS_PAGE			@at the top of the display's picture, with the palettes at the next vblank, it stays out
	subs r0,r0,#160			@of its way in this picture and in the next one.
	ldr r1,[r3,#FS_PAGET-FS_PAGE]
	addmi r0,r0,#228		@r0: GBA lines since the vblank began. How long did the last pages take? In the vblank 228
	add r1,r1,r0			@lines to go until the display is through with the next picture. Later: until it is through
	cmp r0,#68			@with the one after that
	addlo r1,r1,#228
	ldr r4,=FS_PAGEOVER+228
	ldr r5,[r12,#FS_NREC]		@(New colours, and often new tiles with them: longer than the last ones. Bubble Bobble's
	cmp r5,#1			@board as it is paused, 332 lines, the pages before it 242. Not with palettes by the
	ldrls r5,[r12,#FS_PALCHG]	@line: films, a page like the one before)
	movhi r5,#0
	cmp r5,#0
	addne r1,r1,#FS_PAGENEW
	cmp r1,r4
	bls 4f				@(not overtaken, or by a dozen lines at the bottom only)
	ldr r1,[r12,#FS_ANY]
	cmp r1,#0
	beq 4f
	ldrb_ r1,gbcmode		@(a DMG game has too few to count)
	ldrb_ r4,sgbmode
	orrs r1,r1,r4
	beq 4f
	ldr r1,[r12,#FS_NREC]
	ldr r4,=gbc_palette2
	cmp r1,#1
	bhi 1f				@(palettes by the line: below)
	ldr r5,[r4]			@All of one colour from now on? Then nothing is seen of the page before, and the next one comes
	cmp r5,r5,ror#16		@out of the black sooner: it is drawn unseen (FS_ONECOL, above. The Jungle Book's menu)
	beq 7f
.Lpage_colours:
	ldr r1,[r12,#FS_NSHOW]		@New colours? The first ones of every 2nd palette tell (of every 4th if line 0 saw none:
	cmp r1,#1			@X-Men changes them later in the frame). A page that moves under the same ones needs no
	bhi 1f				@wait, but every line that it is begun earlier
	ldr r1,[r12,#FS_PALCHG]
	ldr r5,=FS_PALS
	cmp r1,#0
	bne 5f
	ldr r8,[r4]
	ldr r9,[r5]
	cmp r8,r9
	ldreq r8,[r4,#32]
	ldreq r9,[r5,#32]
	cmpeq r8,r9
	ldreq r8,[r4,#64]
	ldreq r9,[r5,#64]
	cmpeq r8,r9
	ldreq r8,[r4,#96]
	ldreq r9,[r5,#96]
	cmpeq r8,r9
	beq 4f
5:	mov r7,#0
	mov r6,#8
5:	ldr r8,[r4],#16
	ldr r9,[r5],#16
	cmp r8,r9
	addne r7,r7,#1
	subs r6,r6,#1
	bne 5b
	cmp r7,#2
	blo 4f
1:	rsbs r4,r0,#68+FS_PAGETOP	@r4 = how long the wait would be. It must cost nothing: has the game had as much time to
	addmi r4,r4,#228		@spare since the last frame drawn (idle_lines, and what that one waited)? Else the fades of
	ldr r2,=idle_lines		@Dave Mirra Freestyle BMX, a page every 2nd frame, had half of their pictures
	ldr r2,[r2]
	ldr r5,[r3,#FS_PAGEW-FS_PAGE]
	add r2,r2,r5
	sub r11,r2,r4			@r11: lines left then
	ldr r1,[r12,#FS_STAMP]
	mov r1,r1,lsr#12		@r1: the frame
	cmp r11,#FS_PAGESPARE
	bge 1f
	ldr r5,[r3,#FS_PAGELEFT-FS_PAGE] @No? Then a line for every 2 frames, up to FS_PAGEMAX/2 for a page now and then
	sub r5,r1,r5
	cmp r5,#FS_PAGEMAX
	movhi r5,#FS_PAGEMAX
	subs r5,r5,r4,lsl#1
	blt 4f				@Not that either
1:	ldr r2,=FS_LNEW + 4 + 6*8
	mov r6,#12			@A page (as in fs_burst_timed)?
	mov r5,#0
5:	ldr r7,[r2],#12*8
	cmp r1,r7,lsr#12
	addeq r5,r5,#1
	subs r6,r6,#1
	bne 5b
	cmp r5,#8
	blo 4f
	ldr r2,[r12,#FS_STALE]		@(the game's LCD was off: white until the page is drawn)
	cmp r2,#0
	bne 4f
	ldr r2,=oaml0_on		@(not Obi-Wan's Adventures, as below)
	ldrb r2,[r2]
	tst r2,#0x10
	bne 4f
	ldr r2,=novblankwait		@(nor in fast mode)
	ldrb r2,[r2]
	cmp r2,#1
	beq 4f
	cmp r11,#FS_PAGESPARE
	bge 1f
	ldr r5,[r3,#FS_PAGELEFT-FS_PAGE] @(looking costs, too)
	sub r2,r1,r5
	cmp r2,#FS_PAGEMAX
	subhi r5,r1,#FS_PAGEMAX & 0xFF00
	subhi r5,r5,#FS_PAGEMAX & 0xFF
	add r5,r5,#FS_PAGELOOK
	str r5,[r3,#FS_PAGELEFT-FS_PAGE]
1:	ldr r2,=FS_LNEW + 6*8		@does it scroll? SCX or SCY of the lines not as drawn
	ldr r4,=FS_LREG + 6*8
	mov r7,#12
	mov r8,#0
5:	ldr r5,[r2],#12*8
	ldr r6,[r4],#12*8
	eor r5,r5,r6
	mov r5,r5,lsl#8
	movs r5,r5,lsr#16
	addeq r8,r8,#1
	subs r7,r7,#1
	bne 5b
	ldr r2,[r12,#FS_NREC]		@8 words of the 32 new at least. With palettes by the line r7 = 64 if there are: a page
	ldr r4,[r12,#FS_NSHOW]		@that moves under the same ones needs no wait (Santa Claus Junior)
	cmp r2,#1
	cmpls r4,#1
	bls 2f
	bl fs_rowsnew
	b 1f
2:	ldr r2,=gbc_palette2
	ldr r4,=FS_PALS
	mov r6,#32
	mov r7,#0
5:	ldr r5,[r2],#4
	ldr r9,[r4],#4
	cmp r5,r9
	addne r7,r7,#1
	subs r6,r6,#1
	bne 5b
1:	cmp r7,#8
	blo 4f				@(else the display only shows the old page below: as before)
	cmp r8,#8
	bhs 5f
					@It scrolls: a page all the time. Only if the colours do not change all the time, too.
					@(Palettes by the line were left out: X-Men - Mutant Academy, all red for a frame
					@at the end of its pause)
	ldr r5,[r3]
	str r1,[r3]
	sub r5,r1,r5
	cmp r5,#FS_PAGEGAP
	blo 4f
5:	rsbs r4,r0,#68+FS_PAGETOP	@(the wait again)
	addmi r4,r4,#228
	cmp r11,#FS_PAGESPARE
	ldrlt r5,[r3,#FS_PAGELEFT-FS_PAGE]
	addlt r5,r5,r4,lsl#1
	strlt r5,[r3,#FS_PAGELEFT-FS_PAGE]
	str r4,[r3,#FS_PAGEW-FS_PAGE+4]
	ldr r1,[r3,#FS_PAGET-FS_PAGE]	@(done before the display is through the next picture: r1 = the last line to begin at.
	rsb r1,r1,#384			@An interrupt can take some)
	cmp r1,#8
	movlt r1,#8
	cmp r1,#FS_PAGELAST-FS_PAGETOP
	movgt r1,#FS_PAGELAST-FS_PAGETOP
	mov r2,#REG_BASE
6:	ldrh r0,[r2,#REG_VCOUNT]
	sub r0,r0,#FS_PAGETOP
	cmp r0,r1
	bhi 6b
	add r0,r0,#FS_PAGETOP
	ldr r1,[r12,#FS_VBL]		@(from here on)
	orr r0,r0,r1,lsl#8
	str r0,[r3,#FS_PAGEAT-FS_PAGE]
	mov r0,#2
	str r0,[r12,#FS_READY]
	ldr pc,=fs_burst_go
7:	ldrb_ r1,gbcmode		@(from above: the 16 words of the BG's colours, or the SGB's 8)
	mov r7,r4
	cmp r1,#0
	movne r6,#15
	moveq r6,#7
6:	ldr r8,[r7,#4]!
	cmp r8,r5
	bne .Lpage_colours
	subs r6,r6,#1
	bne 6b
	b 4f
	.ltorg
4:	bl_long fs_ontime		@Would it be torn? Then all of it is drawn aside, and shown at the next vblank
	bne .Lfs_back
fs_burst_pal:	mov r2,#REG_BASE	@the palettes now, in the GBA's vblank. If the game is
	ldrh r0,[r2,#REG_VCOUNT]	@behind and this is not the vblank: at the next one
	sub r0,r0,#160			@(full_vblank, FS_READY 2), so per-line palettes are not
	cmp r0,#66			@started again in the middle of the picture
	bhs_long fs_behind_disp		@(FS_READY 2, and back at fs_burst_go)
	cmp r0,#FS_LATEROWS-160
	blo 9f
	cmp r0,#FS_LATE-160		@Late in the vblank, with a new page to draw: the display overtakes it and showed
	ldrhs r1,[r12,#FS_PALCHG]	@the old one in the new colours for a frame (Dogz, The Jungle Book). At the next
	cmphs r1,#1			@one, too
	bhs 8f
	ldr r1,[r12,#FS_ANY]		@Sooner with palettes by the line that are not those on screen, if it is overtaken for sure:
	cmp r1,#0			@The Jungle Book's film (Color), a page every 4th frame in other colours for each line
	ldrne r1,[r12,#FS_NREC]
	cmpne r1,#1
	bls 9f
	ldr r1,=FS_PAGET
	ldr r1,[r1]
	add r1,r1,r0
	cmp r1,#FS_PAGEOVER
	bls 9f
	bl fs_noted
	cmp r4,#FS_LATELINES
	blo 9f
	ldr r2,[r12,#FS_NREC]
	ldr r4,[r12,#FS_NSHOW]
	bl fs_rowsnew
	cmp r7,#0
	mov r2,#REG_BASE
	beq 9f
	b_long fs_behind
8:
	ldr r1,=oaml0_on		@(not Obi-Wan's Adventures, hack_obiwan: fs_behind does not wait with it, and its
	ldrb r1,[r1]			@photos fading out had 80 lines in the palettes of the picture before)
	tst r1,#0x10
	bne 9f
	bl fs_noted
	cmp r4,#FS_LATELINES
	bhs_long fs_behind
fs_burst_pal9:
9:	mov r0,#0			@(the vblank and HBlank interrupts use the per-line
	strb r0,[r2,#REG_IME]		@palettes fs_present swaps)
	strh r0,[r2,#REG_DM1CNT_H]	@The rows of the frame before end here (fs_lparm starts the new ones): after fs_noted
	strh r0,[r2,#REG_DM2CNT_H]	@the display can be at line 0, and their DMA put an old row over the new palettes. WCW
	mov r0,#0x08			@Mayhem's fade to its "VS." picture ended one step too bright, until the colours changed
	strh r0,[r2,#REG_DISPSTAT]	@again (and no VCOUNT interrupt for them)
	stmfd sp!,{r4-r11}
	bl_long fs_present
	ldmfd sp!,{r4-r11}
	mov r2,#REG_BASE
	mov r0,#1
	strb r0,[r2,#REG_IME]
	ldr pc,=fs_burst_go		@(from here on in VRAM, the head once a frame drawn)
.Lfs_back:
fs_back:
	ldr r1,=FS_ONT			@(fs_burst_timed)
	ldr r0,[r1]
	orr r0,r0,#0x10000
	str r0,[r1]
	mov r0,#1			@(fs_head: into the back buffer. fs_backline)
	str r0,[r12,#FS_SYNC]
	mov lr,pc
	b 1f
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_SYNC]
	cmp r0,#0
	ldmeqfd sp!,{pc}		@(on the screen by now: fs_backbeam)
	mov r0,#0
	str r0,[r12,#FS_SYNC]
	bl fs_samecol
	moveq r0,#5			@(fs_maywait)
	movne r0,#1
	str r0,[r12,#FS_READY]		@(full_vblank)
	ldmfd sp!,{pc}
1:	stmfd sp!,{lr}
	ldr pc,=fs_burst_go
	.ltorg
	.popsection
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
	ldr pc,fs_beamptr
fs_beamptr:	.word fs_beam		@or fs_hstart, fs_hbeam
fs_burst_l:
	stmfd sp!,{r1,r2}		@(r2: the line at which fs_beam looks again. r12 = FS_STATE here)
	ldr r2,=FS_LNEW
	add r2,r2,r1,lsl#3
	ldmia r2,{r3,r4}
	ldr r0,[r12,#FS_STAMP]
	eor r0,r0,r4
	movs r0,r0,lsr#12
	bne 0f
	str r3,[r12,#FS_RA]		@noted: its BG and its sprites
	str r4,[r12,#FS_RB]
	bl fs_head			@(fs_render, without its stack)
	bl fs_bg
	bl fs_sprsel
	cmp r0,#0
	movne r0,#2			@(sprites on it, and no copy without them)
	bne 3f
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
	eor r0,r0,r5
	movs r5,r0,lsl#16
	bne 4f
	cmp r1,r0,lsr#16
	bhs 4f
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
	b 9f
7:	tst r4,#0x100			@kept: the window's line counter as if drawn
	ldrne r0,[r12,#FS_WINLINE]
	addne r0,r0,#1
	strne r0,[r12,#FS_WINLINE]
9:	ldmfd sp!,{r1,r2}
	add r1,r1,#1
	cmp r1,r2
	blo fs_burst_l
	cmp r1,#144
	ldrne pc,fs_beamptr
fs_burst_e:
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_READY]
	cmp r0,#4
	moveq r0,#2
	streq r0,[r12,#FS_READY]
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
	@Out: r1, r5 = FS_FLAGS, r9 = LCDC, r12 = FS_STATE. Uses r0,r2
	ldr r12,=FS_STATE
	ldrb r9,[r12,#FS_RA]		@LCDC
	ldrb_ r0,gbcmode
	ldrb_ r2,sgbmode
	mov r5,#0
	cmp r0,#0
	movne r5,#1			@CGB
	bne 0f
	cmp r2,#0
	bne fs_sgbhead			@SGB
fs_headed:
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
fs_sgbhead:	@Super Game Boy: the tile row caches have the palettes of some rows of cells that are alike (fs_sgbrun: their first
	@line, how many lines << 8). Another one? r5 = 2, r0,r2 = ?
	ldr r2,fs_sgbrun
	mov r5,#2
	sub r0,r1,r2
	and r0,r0,#0xFF
	cmp r0,r2,lsr#8
	blo fs_headed
	ldr pc,[pc,#-4]
	.word fs_sgbnew
	.global fs_sgbrun
fs_sgbrun:	.word 0
fs_sgbv:	ldr pc,[pc,#-4]			@(fs_call_tiles, fs_sgbon)
	.word fs_sgbrow
fs_sgbca:	.word fs_sgbedge

fs_bg:	@the line's BG and window. in: r1,r5,r9,r12 as fs_head leaves them. Uses r0-r9,r11,r12
@----------------------------------------------------------------------------
	stmfd sp!,{lr}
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
	add r0,r1,#1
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
fs_sgbc:	b 6f				@(SGB, cells side by side with other palettes: ldr pc,fs_sgbca, fs_sgbnew)
5:	ldr r2,[r12,#FS_DST]
	ldr r0,=0x80808080
	mov r3,#40
0:	str r0,[r2],#4
	subs r3,r3,#1
	bne 0b
fs_bg6:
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
fs_sprsel:	@the line's sprites (after fs_head), at most 10, lowest priority last: FS_SEL, FS_SELN, and
	@what fs_sprdraw needs of each (fs_dl). Most lines have the sprites of the line before: then all of it is
	@there. Out: r0 = how many. Uses r0-r9,r11,r12
@----------------------------------------------------------------------------
	stmfd sp!,{lr}
	ldr r12,=FS_STATE
	ldr r9,[r12,#FS_LCDC]
	ldr r11,[r12,#FS_N]
	tst r9,#4
	moveq r7,#8
	movne r7,#16
	ldr r0,[r12,#FS_RB]		@the OAM of this line (0: line 0's, then after the sprite
	and r0,r0,#0xC00		@DMAs: Shantae, Moorhuhn 2)
	orr r0,r7,r0,lsr#2
	ldr r1,[r12,#FS_SMH]		@which of its sprites are on which line (FS_SMASK: 2 words a
	eor r1,r1,r0			@line, bit = OAM entry), so a line only reads its own: at the
	movs r2,r1,lsl#16		@first line drawn, and again when the OAM or the sprite
	bne 1f				@height changes (Dragon Warrior III: 8x8 at line 0, 8x16
	cmp r11,r1,lsr#16		@below its text box)
	blo 0f
1:	ldr r2,=fs_smask+1
	mov lr,pc
	bx r2
0:	tst r9,#2			@sprites off on this line (the mask is built either way:
	moveq r0,#0			@Mortal Kombat 4 turns them on at line 14)
	ldmeqfd sp!,{pc}
	ldr r2,=FS_SMASK		@this line's sprites, at most 10 in OAM order
	add r2,r2,r11,lsl#3
	ldmia r2,{r1,r2}		@OAM 0-31, 32-39
	ldr r3,=fs_dl			@the ones of the last line, with the same size and master priority?
	and r8,r9,#7
	ldmia r3,{r0,r4,r5}
	cmp r0,r1
	cmpeq r4,r2
	cmpeq r5,r8
	ldreq r0,[r12,#FS_SELN]
	ldmeqfd sp!,{pc}
	stmia r3,{r1,r2,r8}
	ldr r6,[r12,#FS_OAMP]
	mov r8,r1
	ldr r3,=FS_SEL
	mov r4,#0
	mov r5,#0
	mov r0,#2
6:	cmp r8,#0
	beq 7f
4:	tst r8,#0xFF			@(eight entries not on the line)
	moveq r8,r8,lsr#8
	addeq r5,r5,#32
	beq 4b
5:	movs r8,r8,lsr#1		@(an entry not on the line: there is one after it)
	addcc r5,r5,#4
	bcc 5b
	str r5,[r3,r4,lsl#2]
	add r5,r5,#4
	add r4,r4,#1
fs_selmax:	cmp r4,#10			@(FS_SELMAX in a frame with sprites from the one before it, fs_blink)
	bne 6b
	b 2f
7:	subs r0,r0,#1
	beq 2f
	mov r8,r2
	mov r5,#128
	b 6b
2:	ldr r7,[r12,#FS_FLAGS]
	tst r7,#1
	bne 3f
	@DMG: the sprite with the smaller X wins, then the lower OAM entry: in order of X << 8 | the entry * 4
	mov r5,r3
	add lr,r3,r4,lsl#2
0:	cmp r5,lr
	beq 3f
	ldr r0,[r5]			@the entry * 4
	ldrh r1,[r6,r0]			@its Y, X
	mov r2,r5
	add r5,r5,#4
	mov r1,r1,lsr#8
	orr r0,r0,r1,lsl#8
1:	cmp r2,r3
	beq 2f
	ldr r8,[r2,#-4]!
	cmp r8,r0
	strhi r8,[r2,#4]
	bhi 1b
	add r2,r2,#4
2:	str r0,[r2]
	b 0b
3:	str r4,[r12,#FS_SELN]
fs_dls:	ldr r1,=opl_state		@(SGB: fs_sgbdls is copied over it, up to fs_dlsend) r7 bit 7: a palette has other colours on some lines. Looked at once, not for each sprite
	ldrb r1,[r1,#OPL_MASK]
	cmp r1,#0
	orrne r7,r7,#0x80
	@fs_dl, the lowest priority first: per sprite the address of its tile's row at line n is n * 2 further on
	@(bit 0: flipped, n * 2 back, and 1); bits 0-7 its first column's word, 8-12 its pixels * 8 to shift, 16-17
	@fs_spr_put's r1, 24-26 its palette, 31 flipped sideways; its colour base (4 bytes); where opl_state says for
	@each line which colours its palette has (0: always its own), and what it said last
	ldr r12,=FS_DLS
1:	subs r4,r4,#1
	bmi 9f
	ldrb r0,[r3,r4,lsl#2]
	ldr r0,[r6,r0]			@Y, X, tile, attributes
	mov r1,r0,lsl#16
	mov r1,r1,lsr#24
	sub r2,r1,#1
	cmp r2,#167			@(X 0 or 168+: not on the screen)
	bhs 1b
	mov r8,r0,lsr#24
	and r2,r1,#3
	bic r1,r1,#3
	orr r1,r1,r2,lsl#11
	tst r8,#0x20
	orrne r1,r1,#0x80000000
	mov r5,#0
	tst r7,#1			@on top: DMG without the attribute's bit 7, CGB with the
	beq 5f				@master priority off (LCDC bit 0)
	and r2,r8,#7			@palette
	tst r9,#1
	beq 4f
	tst r8,#0x80			@CGB: under BG colours 1-3 of tiles with the priority bit,
	orreq r1,r1,#0x20000		@with bit 7 under all BG colours 1-3 (never under a
	orrne r1,r1,#0x10000		@sprite's pixel)
4:	tst r7,#0x80
	beq 6f
	ldr r11,=opl_state		@a palette with other colours on some lines
	ldrb lr,[r11,#OPL_MASK]
	mov lr,lr,lsr r2
	tst lr,#1
	addne lr,r2,r2,lsl#3
	addne r5,r11,lr,lsl#4
	addne r5,r5,#OPL_ROWS
	b 6f
5:	tst r8,#0x80
	orrne r1,r1,#0x10000
	mov r2,r8,lsr#4
	and r2,r2,#1			@OBP0/OBP1
	tst r7,#0x82
	beq 6f
	tst r7,#2
	beq 4b				@(two values on the screen: lcd.s opl_dmg)
	bl_long fs_sgbcell
6:	orr r1,r1,r2,lsl#24
	add r2,r2,#0x30
	mov r2,r2,lsl#2
	orr r2,r2,r2,lsl#8
	orr r2,r2,r2,lsl#16
	mov r11,r0,lsl#8
	mov r11,r11,lsr#24		@tile
	and r0,r0,#0xFF
	sub r0,r0,#16			@its top line
	tst r9,#4
	bicne r11,r11,#1
	mov r11,r11,lsl#4
	tst r8,#0x40
	subeq r0,r11,r0,lsl#1
	addne r0,r11,r0,lsl#1
	beq 7f
	tst r9,#4
	addeq r0,r0,#2*7+1
	addne r0,r0,#2*15+1
7:	tst r7,#1
	tstne r8,#8
	addne r0,r0,#0x2000
	ldr r11,=XGB_VRAM
	add r0,r0,r11
	mvn r8,#0
	stmia r12!,{r0,r1,r2,r5,r8}
	b 1b
9:
fs_dlsend:	str r12,fs_dl+12
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_SELN]
	ldmfd sp!,{pc}
	.ltorg
fs_dl:	.word 0,0,-1,0			@the line's sprites (FS_SMASK's 2 words) and LCDC bits 0-2 it is for, its end,
					@5 words a sprite: FS_DLS. (Word access: VRAM)
fs_dlmask:	.word 0			@OPL_MASK as of the last fs_opl_patch

	.thumb
	.thumb_func
	.global fs_blinkscan
fs_blinkscan:	@fsblink.c, from the list r0 on to r1: the first entry e with no bit of e - r2 in r3. Out: r0 = behind it, or 0. (Here for the speed)
	push {r4-r7}
1:	ldmia r0!,{r4-r7}
	sub r4,r2
	tst r4,r3
	beq 5f
	sub r5,r2
	tst r5,r3
	beq 6f
	sub r6,r2
	tst r6,r3
	beq 7f
	sub r7,r2
	tst r7,r3
	beq 8f
	cmp r0,r1
	blo 1b
	b 9f
5:	sub r0,#4
6:	sub r0,#4
7:	sub r0,#4
8:	cmp r0,r1			@(behind the end)
	bls 2f
9:	mov r0,#0
2:	pop {r4-r7}
	bx lr
	.align 2
	.arm
	.space BL_PAD			@(what comes behind it keeps its place)
	.ltorg

fs_sprdraw:	@fs_sprsel's sprites onto the line, the lowest priority first. Uses r0-r4,r6,r12
	stmfd sp!,{r5,r7-r11,lr}
	ldr r7,=0x01010101
	ldr r10,=FS_DLS
	b 8f
1:	ldmia r10!,{r0,r1,r5,r8,r11}
	ldr r12,=FS_STATE
	ldr r3,[r12,#FS_N]
	cmp r8,#0
	bne 5f
2:	tst r0,#1			@its row on this line
	addeq r0,r0,r3,lsl#1
	subne r0,r0,r3,lsl#1
	ldreqh r2,[r0]
	ldrneh r2,[r0,#-1]
	cmp r2,#0
	beq 8f
	ldr r3,=fs_tab
	cmp r1,#0
	addmi r3,r3,#2048
	mov r4,r2,lsr#8
	and r2,r2,#0xFF
	add r4,r3,r4,lsl#3
	add r2,r3,r2,lsl#3
	ldmia r4,{r4,r9}
	ldmia r2,{r2,r11}
	orr r2,r2,r4,lsl#1		@pixels 0-3
	orr r11,r11,r9,lsl#1		@pixels 4-7
	@onto the line: bitmap column X (the picture is in columns 8-167; a sprite partly off
	@it writes columns that are never shown)
	ldr r6,[r12,#FS_DST]
	and r4,r1,#0xFF
	add r6,r6,r4
	sub r6,r6,#8
	mov r9,#0
	mov r4,r1,lsr#8
	ands r4,r4,#0x1F
	beq 3f
	rsb r3,r4,#32
	mov r9,r11,lsr r3
	mov r11,r11,lsl r4
	orr r11,r11,r2,lsr r3
	mov r2,r2,lsl r4
3:	mov r1,r1,lsr#16
	and r1,r1,#3
	mov lr,pc
	ldr pc,=fs_spr_put
fs_sprdraw_8:
8:	ldr r0,fs_dl+12
	cmp r10,r0
	blo 1b
	ldmfd sp!,{r5,r7-r11,pc}
5:	ldrb r4,[r8,r3]			@its palette's colours on this line: as on the last one?
	cmp r4,r11
	blne_long fs_opl
	b 2b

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
	bl_long fs_oamcheck		@OAM
	mov r7,r11
	str r7,[r12,#FS_OAMCHG]		@sprites to draw again
	mov r11,#0
	ldr r1,=gbc_palette		@palettes (DMG and SGB ones too): only shown (fs_present)
	ldr r2,=FS_PALC
	mov r3,#8
1:	ldmia r1!,{r0,r4-r6}
	ldmia r2,{r8,r9,r12,lr}
	cmp r0,r8
	cmpeq r4,r9
	cmpeq r5,r12
	cmpeq r6,lr
	movne r11,#1
	stmneia r2,{r0,r4-r6}
	add r2,r2,#16
	subs r3,r3,#1
	bne 1b
	ldr r1,=gbc_palette2		@and the copy transfer_palette_ shows (copy_gbc_palette, line
	ldr r2,=FS_PALS			@75) against the one shown last: a frame put on screen in
	ldrb_ r3,sgb_mask		@the vblank (FS_READY) shows a newer copy than line 0 saw.
	cmp r3,#2			@Beetlejuice fades by swapping two BGPs frame by frame, ended
	beq 2f				@on the one line 0 had seen last and kept the other on screen.
	mov r3,#8			@(Masked: black, whatever they are, fs_blanked)
1:	ldmia r1!,{r0,r4-r6}
	ldmia r2!,{r8,r9,r12,lr}
	cmp r0,r8
	cmpeq r4,r9
	cmpeq r5,r12
	cmpeq r6,lr
	movne r11,#1
	subs r3,r3,#1
	bne 1b
2:	ldr r12,=FS_STATE
	str r11,[r12,#FS_PALCHG]
	orr r7,r7,r11
	mov r0,#0
	str r0,[r12,#FS_BASECHG]
	ldr r1,=fs_dmachg		@(tiles changed up to here: their dirty bits, fs_vramcheck)
	str r0,[r1]
	stmfd sp!,{r7}
	bl fs_vramcheck
	stmfd sp!,{r0}
	bl fs_sprmark			@(both keep r12)
	ldmfd sp!,{r0,r7}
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
	ldrneb r4,[r2]
	strneb r3,[r2]
	ldr r2,[r12,#FS_SYNC]
	cmp r2,#0
	beq 0f
	ldr r11,=FS_HALF		@a line is drawn as it starts, but the GB reads its tiles 80
	ldmia r11,{r5-r8}		@cycles later: a game that writes the two bytes of a tile's row
	cmp r0,#0			@around the start of a line had it drawn with one of them
	beq 7f				@(Dragonyhm: black dots). So what this line's row of the tiles
	cmp r7,r1			@written last (r4) holds is kept here and looked at again at
	bne 5f				@the next line, if tiles were written since: fs_half
	bl fs_tilerow
	cmp r2,r6
	cmpeq r3,r5
	blne_long fs_half
5:	ldrb_ r2,scrollY		@(r4 = $FF after a bank switch: the end of the maps, no harm)
	add r2,r2,r1
	and r2,r2,#7
	ldr_ r8,memmap_tbl+32
	add r8,r8,#0x8000
	add r8,r8,r4,lsl#5
	add r8,r8,r2,lsl#1
	bl fs_tilerow
	add r7,r1,#1
	stmia r11,{r2,r3,r7,r8}
7:
	ldr r2,[r12,#FS_EVP]
	cmp r2,#0
	bgt 0f
	cmp r1,#128			@(or too far down to be worth it)
	bhs 0f
	cmp r0,#0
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
0:	mov r2,#0
	str r2,[r12,#FS_TBURST]
	str r12,[r12,#FS_BASECHG]
	ldmfd sp!,{pc}
3:	str r0,[r12,#FS_TBURST]		@written up to the last line
	ldr r0,[r12,#FS_EVN]
	add r0,r0,#1
	str r0,[r12,#FS_EVN]
	bl fs_vramcheck
	cmp r0,#0			@(lines above this one marked: the next frame is one to draw,
	strne r12,[r12,#FS_REGW]	@even if nothing else changes. Dragonyhm: black dots stayed)
	ldr r3,=FS_HALF
	ldr r2,[r3,#16]
	cmp r2,#0
	blne_long fs_halfdraw
	bl fs_sprmark
	ldmfd sp!,{pc}

fs_tilerow:	@fs_tilesnow: r2 = the tile row at r8 and the next tile's, r3 = the same two flipped (row
	@7-n), whose address r8 is then (the next time r2 and r3 come the other way round). Uses r9
	ldrh r2,[r8]
	ldrh r9,[r8,#16]
	orr r2,r2,r9,lsl#16
	eor r8,r8,#14
	ldrh r3,[r8]
	ldrh r9,[r8,#16]
	orr r3,r3,r9,lsl#16
	bx lr
	.pushsection .text
fs_half:	@fs_tilesnow at line r1: the tile rows the line above shows (r2, r3) are not as they were
	@when it was drawn (r6, r5). A row with its second byte changed and not its first was drawn
	@half written. (The first alone: the second comes after the GB has read the row; both: so did
	@they.) fs_halfdraw draws that line again after the writes, if fs_vramcheck then marks it.
	@Keeps r0,r1,r4,r11,r12
	eor r2,r2,r6
	eor r3,r3,r5
	mov r9,r2
	mov r7,#2
1:	tst r2,#0xFF
	bne 2f
	tst r2,#0xFF00
	bne 3f
2:	tst r2,#0xFF0000
	bne 4f
	movs r5,r2,lsr#24
	bne 3f
4:	mov r2,r3
	subs r7,r7,#1
	bne 1b
	bx lr
3:	ldr r2,[r12,#FS_EVP]		@nothing is marked where every line after the writes is drawn
	cmp r2,#0			@(FS_EVP, or from this third place on, or from line 128 on):
	bgt 5f				@now, if the tile is on the line
	ldr r2,[r12,#FS_EVN]
	cmp r2,#2
	cmplo r1,#112			@(the writes may go on to line 128)
	bhs 5f
	ldr r7,[r11,#16]
	cmp r7,#0
	streq r1,[r11,#16]
	ldr r2,=FS_LREG-4
	ldr r3,[r2,r1,lsl#3]
	orr r3,r3,#0x2000		@(bit 13, only until fs_halfdraw)
	str r3,[r2,r1,lsl#3]
	bx lr
5:	mov r7,#4			@not while one of the rows is half written (the line may show
8:	tst r9,#0xFF			@that one, and the other is it only for a flipped tile)
	beq 9f
	tst r9,#0xFF00
	bxeq lr
9:	mov r9,r9,lsr#16
	cmp r7,#3
	moveq r9,r3
	subs r7,r7,#1
	bne 8b
	stmfd sp!,{lr}
	ldr r2,=FS_LNEW-8
	add r2,r2,r1,lsl#3
	ldmia r2,{r2,r3}
	ldr r5,[r12,#FS_STAMP]
	eor r5,r5,r3
	movs r5,r5,lsr#12		@not noted in this frame: it was not drawn
	ldmnefd sp!,{pc}
	tst r3,#0x100			@(the window: not looked at)
	bne 7f
	add r5,r1,r2,lsr#16		@the map row's 32 cells: tile r4 * 2 or the next one?
	sub r5,r5,#1
	and r5,r5,#0xF8
	ldr r6,=XGB_VRAM+0x1800
	tst r2,#0x08
	addne r6,r6,#0x400
	add r6,r6,r5,lsl#2
	mov r5,r4,lsl#25
	orr r5,r5,r5,lsr#8
	orr r5,r5,r5,lsr#16
	ldr r7,=0x01010101
	mov r9,#8
6:	ldr r8,[r6],#4
	eor r8,r8,r5
	bic r8,r8,r7
	sub lr,r8,r7
	bic r8,lr,r8
	tst r8,r7,lsl#7
	bne 7f
	subs r9,r9,#1
	bne 6b
	ldmfd sp!,{pc}
7:	str r2,[r12,#FS_RA]
	str r3,[r12,#FS_RB]
	ldr r5,=FS_LREG-4
	ldr r5,[r5,r1,lsl#3]		@the window's line, as it was drawn
	mov r5,r5,lsr#16
	and r5,r5,#0xFF
	str r5,[r12,#FS_WINLINE]
	stmfd sp!,{r0,r1,r4,r11}
	sub r1,r1,#1
	bl_long fs_render
	ldmfd sp!,{r0,r1,r4,r11}
	ldr r12,=FS_STATE
	ldmfd sp!,{pc}
	.ltorg
fs_halfdraw:	@fs_tilesnow, the tiles written, fs_vramcheck has marked the lines that show them: those
	@fs_half has found (from line r2-1 on) again, r3 = FS_HALF. Keeps r12
	mov r0,#0
	str r0,[r3,#16]
	ldr r3,[sp,#4]			@(this line: r1 of fs_rec_slow)
	stmfd sp!,{r3,lr}
	sub r1,r2,#1
1:	ldr r2,=FS_LREG+4
	ldr r5,[r2,r1,lsl#3]
	bic r0,r5,#0x2000
	cmp r0,r5
	beq 2f
	str r0,[r2,r1,lsl#3]
	tst r5,#0x1000
	beq 2f
	ldr r2,=FS_LNEW
	add r2,r2,r1,lsl#3
	ldmia r2,{r3,r4}
	ldr r0,[r12,#FS_STAMP]
	eor r0,r0,r4
	movs r0,r0,lsr#12		@not noted in this frame: it was not drawn
	bne 2f
	str r3,[r12,#FS_RA]
	str r4,[r12,#FS_RB]
	mov r5,r5,lsr#16		@the window's line, as it was drawn
	and r5,r5,#0xFF
	str r5,[r12,#FS_WINLINE]
	stmfd sp!,{r1}
	bl_long fs_render
	ldmfd sp!,{r1}
	ldr r12,=FS_STATE
2:	add r1,r1,#1
	ldr r0,[sp]
	cmp r1,r0
	blo 1b
	ldmfd sp!,{r3,pc}
	.ltorg
	.popsection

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

	.pushsection .text
fs_oamperm:	@fs_oamcmp, for a game that puts its sprites into the OAM in another order every frame
	@(Castlevania II's castle, stage select): r11 loses the bits (8 lines each) with the same
	@sprites as before, if their order does not matter there: at most ten on a line, and none
	@with the same X as another (GB: else the smaller X wins) or over another (GBC: the first in
	@the OAM wins). The lines were drawn again for the same picture, and showed without sprites
	@when the GBA was just there. Keeps the rest
	stmfd sp!,{r0,r7-r9,r11,r12,lr}
	ldr r12,=FS_BSUM
	add r2,r12,#72
	mov r0,#0
	mov r3,#18
1:	str r0,[r2],#4
	subs r3,r3,#1
	bne 1b
	ldr r1,=FS_OAMC			@the sums now, whatever the order
	ldr r9,=0x9E3779B1
	mov r3,#40
2:	ldr r4,[r1],#4
	and r5,r4,#0xFF
	sub r6,r5,#1
	cmp r6,#159
	bhs 4f				@(hidden)
	mul r7,r4,r9
	eor r7,r7,r7,lsr#15
	mov r6,r6,lsr#3			@as fs_bandtab: the first and the last 8 lines
	cmp r6,#17
	movhi r6,#17
	subs r5,r5,#16
	movmi r5,#0
	mov r5,r5,lsr#3
	add r2,r12,#72
	add r2,r2,r5,lsl#2
	sub r6,r6,r5
3:	ldr r0,[r2]
	add r0,r0,r7
	str r0,[r2],#4
	subs r6,r6,#1
	bpl 3b
4:	subs r3,r3,#1
	bne 2b
	mov r8,#0			@those with the same sprites that were not looked at
	mov r9,#1
	mov r3,#0
5:	tst r11,r9,lsl r3
	beq 6f
	add r2,r12,r3,lsl#2
	ldr r5,[r2,#72]
	bic r5,r5,#3
	ldr r0,[r2]
	eor r0,r0,r5
	cmp r0,#3
	strhi r5,[r2]			@(other sprites)
	bhi 6f
	cmp r0,#1
	orrlo r8,r8,r9,lsl r3
	biceq r11,r11,r9,lsl r3
6:	add r3,r3,#1
	cmp r3,#18
	bne 5b
	str r11,[sp,#16]
	cmp r8,#0
	beq 9f
	ldrb_ r7,gbcmode		@the 8 lines in which the order matters
	cmp r7,#0
	movne r7,#7<<24			@bits 24-26: how far from another's X it does
	ldr r9,=fs_bandtab
	ldrb_ r3,lcdctrl0frame
	tst r3,#4
	moveq r3,#8
	movne r3,#16
	ldr r1,=FS_OAMC
	mov r6,#40
1:	ldr r4,[r1],#4
	and r11,r4,#0xFF
	ldr r0,[r9,r11,lsl#2]
	tst r0,r8
	beq 5f
	ldr r2,=FS_OAMC
	mov r12,#0			@sprites on its first line
	mov lr,#40
2:	ldr r0,[r2],#4
	and r5,r0,#0xFF
	sub r5,r11,r5
	cmp r5,r3
	bhs 3f
	add r12,r12,#1
	eors r5,r0,r4
	beq 3f
	and r0,r0,#0xFF00
	and r5,r4,#0xFF00
	subs r0,r0,r5
	rsbmi r0,r0,#0
	cmp r0,r7,lsr#16
	addls r12,r12,#40		@(or the same X)
3:	subs lr,lr,#1
	bne 2b
	cmp r12,#10
	ldrhi r0,[r9,r11,lsl#2]
	orrhi r7,r7,r0
5:	subs r6,r6,#1
	bne 1b
	ldr r12,=FS_BSUM
	ldr r11,[sp,#16]
	mov r9,#1
	mov r3,#0
6:	tst r8,r9,lsl r3
	beq 8f
	ldr r0,[r12,r3,lsl#2]
	tst r7,r9,lsl r3
	orrne r0,r0,#2
	orreq r0,r0,#1
	biceq r11,r11,r9,lsl r3
	str r0,[r12,r3,lsl#2]
8:	add r3,r3,#1
	cmp r3,#18
	bne 6b
	str r11,[sp,#16]
9:	ldmfd sp!,{r0,r7-r9,r11,r12,pc}
	.ltorg
	.popsection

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
	stmfd sp!,{r2-r4,r7}
	tst r5,#0x10
	movne r2,#0x80
	moveq r2,#0
	ldr r12,=XGB_VRAM
fs_sgba:	add r3,r0,#0x2000		@attributes (SGB: bl fs_sgbv, fs_sgbon)
	ldr r11,=fs_attrbase
	mov r4,#22
	mov r10,r7
	mov r7,#0
1:	ldrb r8,[r0,r1]
	eor r8,r8,r2
	add r8,r8,r2			@8800 addressing: 0-127 are tiles 256-383
	add r8,r12,r8,lsl#4
	mov r9,r6
	tst r5,#3
	beq 0f
fs_sgbb:	ldrb lr,[r3,r1]			@CGB/SGB: attributes (SGB: ldrb lr,[r3,-r4])
	tst lr,#0x08
	addne r8,r8,#0x2000		@VRAM bank 1
	tst lr,#0x20
	orrne r8,r8,#1			@H flip
	tst lr,#0x40
	orrne r8,r8,#2			@V flip
	ldr r9,[r11,lr,lsl#2]		@colour base
	orr r7,r7,lr
0:	stmia r10!,{r8,r9}
	add r1,r1,#1
	and r1,r1,#31
	subs r4,r4,#1
	bne 1b
	tst r7,#0x80			@a tile over sprites: its colours are kept by the line too
	movne r9,#1
	ldrne r8,=fs_prio
	strne r9,[r8]
	ldmfd sp!,{r2-r4,r7}
2:	b_long fs_tiles_line
	.ltorg
fs_prio:	.word 0			@not 0: a BG tile over sprites has been drawn since the mode is on (full_enter copies this
				@code): the per-line palettes go to the colours of those tiles too (DMA 2)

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
	orr r0,r0,r12,lsr#6		@(a sprite's pixel)
	mvnhi r8,r12
	orrhi r0,r0,r8,lsr#5		@(no priority bit)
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
fs_newline:	@FF69_W (lcd.s, ff69_new): the first BG palette write for line r2 (scanline, +1 in HBlank).
	@The lines before it are done with the palettes as they are: their rows. r0 = value, lr: kept
@----------------------------------------------------------------------------
	ldr r1,=cgbp_scan
	strb r2,[r1]
	ldr r12,=FS_STATE
	str r2,[r12,#FS_SNAPL]
	ldr r1,[r12,#FS_RECON]		@(a frame that is not drawn)
	cmp r1,#0
	ldr r1,=FF69_W_write
	bxeq r1
fs_newline2:	@(fs_ff47.) r1 = where to go on
	cmp r2,#0
	bxeq r1
	stmfd sp!,{r0,r1,r3-r9,r11,lr}
	cmp r2,#144
	bhs 5f
	ldr r3,=1135			@the line's first GBA line: (g*1135 + 1013) >> 10
	mul r2,r3,r2
	add r2,r2,#1012
	add r2,r2,#1
	mov r2,r2,lsr#10
	bl fs_palevent
	b 9f
5:	ldr r0,[r12,#FS_NREC]		@past the last line: the frame's end, if there were changes (else one
	cmp r0,#0			@palette set all frame)
	blne fs_palend
	ldr r12,=FS_STATE
	mov r0,#0
	str r0,[r12,#FS_RECON]
9:	ldmfd sp!,{r0,r1,r3-r9,r11,lr}
	bx r1

fs_palevent:	@per-line palettes: other ones from GBA line r2 on, those up to it are the ones there are now.
	@r12 = FS_STATE. Uses r0-r9,r11,r12
	str lr,[sp,#-4]!
	ldr r0,[r12,#FS_NREC]
	cmp r0,#0
	add r0,r0,#1
	str r0,[r12,#FS_NREC]
	bne 1f
	ldr r4,[r12,#FS_RECB]		@the first: these are line 0's. Rows from here on, or from line 1
	cmp r2,#8			@if that is near (no interrupt to start with then)
	movls r1,#1
	movhi r1,r2
	str r1,[r4,#LP_FIRST]
	str r1,[r12,#FS_LPG]
	str r2,[sp,#-4]!
	ldr r5,=gbc_palette
	ldmia r5!,{r1,r2,r6-r9,r11,r12}
	stmia r4!,{r1,r2,r6-r9,r11,r12}
	ldmia r5!,{r1,r2,r6-r9,r11,r12}
	stmia r4!,{r1,r2,r6-r9,r11,r12}
	ldr r2,[sp],#4
	ldr r12,=FS_STATE
1:	ldr r4,[r12,#FS_LPG]		@(a line can come again after the next one: a write in HBlank counts as the
	cmp r2,r4			@next line's, one after the line was split (hblank_split) does not. Its rows are done)
	ldrls pc,[sp],#4
	str r2,[r12,#FS_LPG]
	sub r4,r2,r4
	bl fs_palcheck
fs_palfill:	@r4 rows of the palettes as they are now. (return address on the stack)
	ldr r3,[r12,#FS_RECP]
	ldr r5,=gbc_palette
	ldr r0,[r12,#FS_LPOFF]
	add r5,r5,r0
1:	mov r0,r5
fs_lpi:	ldmia r0!,{r1,r2,r6-r9,r11,r12}	@(fs_lpset: as many as the palettes recorded have)
	stmia r3!,{r1,r2,r6-r9,r11,r12}
	ldmia r0!,{r1,r2,r6-r9,r11,r12}
	stmia r3!,{r1,r2,r6-r9,r11,r12}
	subs r4,r4,#1
	bne 1b
	ldr r12,=FS_STATE
	str r3,[r12,#FS_RECP]
	ldr pc,[sp],#4

fs_palcheck:	@all palettes recorded: which are not as at line 0 (FS_LPCHG)? Else: is any of those recorded
	@(FS_LPCHG not 0), or one of the others (then all are recorded from here on: fs_lpwide)? r4, r12 kept
	ldr r3,[r12,#FS_RECB]
	ldr r5,=gbc_palette
	ldr r0,[r12,#FS_LPWIN]
	cmp r0,#0
	bne 3f
	ldr r0,[r12,#FS_LPCHG]
	mov r11,#1
2:	ldmia r3!,{r6,r7}
	ldmia r5!,{r8,r9}
	cmp r6,r8
	cmpeq r7,r9
	orrne r0,r0,r11
	mov r11,r11,lsl#1
	cmp r11,#256
	bne 2b
	str r0,[r12,#FS_LPCHG]
	bx lr
3:	ldr r11,[r12,#FS_LPOFF]
	ldr r0,[r12,#FS_LPCHG]
	cmp r0,#0
	bne 5f
	ldr r2,[r12,#FS_LPSZ]
	add r0,r3,r11
	add r1,r5,r11
6:	ldmia r0!,{r6,r7}
	ldmia r1!,{r8,r9}
	cmp r6,r8
	cmpeq r7,r9
	strne r12,[r12,#FS_LPCHG]
	bne 5f
	subs r2,r2,#8
	bne 6b
5:	mov r1,#0			@those before, then those behind
4:	cmp r1,r11
	ldreq r2,[r12,#FS_LPSZ]
	addeq r1,r1,r2
	addeq r3,r3,r2
	addeq r5,r5,r2
	cmp r1,#64
	bxhs lr
	ldmia r3!,{r6,r7}
	ldmia r5!,{r8,r9}
	add r1,r1,#8
	cmp r6,r8
	cmpeq r7,r9
	beq 4b
	ldr pc,=fs_lpwide

fs_palend:	@the frame's lines are over: the palettes as they are go from the last change on (one row, and a few
	@more, as the interrupt that stops the DMA may be late). r12 = FS_STATE. Uses r0-r9,r11,r12
	str lr,[sp,#-4]!
	ldr r0,[r12,#FS_NREC]
	add r0,r0,#1
	str r0,[r12,#FS_NREC]
	bl fs_palcheck
	ldr r3,[r12,#FS_RECB]
	ldr r0,[r12,#FS_LPG]
	ldr r1,[r3,#LP_FIRST]
	sub r0,r0,r1
	add r0,r0,#1
	str r0,[r3,#LP_N]
	ldr r0,[r12,#FS_LPOFF]
	str r0,[r3,#LP_OFF]
	ldr r0,[r12,#FS_LPSZ]
	str r0,[r3,#LP_SIZE]
	mov r4,#1+LP_PAD
	mov lr,pc
	b 6f
	ldr r12,=FS_STATE
	ldr lr,[sp],#4
	ldr pc,=fs_lpnext		@(which palettes in the next frame: ROM)
6:	str lr,[sp,#-4]!
	b fs_palfill

	.pushsection .text
fs_lpnext:	@fs_palend: which palettes the next frame records. r12 = FS_STATE. Uses r0-r9
	@FS_LPAGE: bits 0-7: so many frames more, 8-15: so many looks at the frame's end are left out, 16-23: those left, 24-31: the
	@rows were so wide when it was such a look that made this frame record all (else 0)
	ldr r0,[r12,#FS_LPWIN]
	cmp r0,#0
	bne 2f
	ldr r3,[r12,#FS_LPCHG]		@all were recorded: from the first that changed to the last
	cmp r3,#0
	beq fs_lpsame			@none: one set all frame
	mov r0,#0
0:	tst r3,#1
	moveq r3,r3,lsr#1
	addeq r0,r0,#8
	beq 0b
	mov r1,#0
1:	movs r3,r3,lsr#1
	add r1,r1,#8
	bne 1b
	ldr r2,[r12,#FS_LPAGE]
	movs r3,r2,lsr#24
	and r2,r2,#0xFF00
	beq 3f
	cmp r3,r1,lsl#1			@In vain, most of them are needed? The next look after 16 frames, then 32 .. 256
	movhs r2,#0
	bhs 3f
	mov r2,r2,lsl#1
	add r2,r2,#0x100
	cmp r2,#0x2000
	movhs r2,#0x1F00
3:	orr r2,r2,r2,lsl#8
	orr r2,r2,#250
	str r2,[r12,#FS_LPAGE]
	str r2,[r12,#FS_LPWIN]
	b fs_lpset
2:	ldr r0,[r12,#FS_LPCHG]		@written, but as they were: one set all frame (Bionic Commando writes BGP: a frame
	cmp r0,#0			@with nothing new waited for the vblank to be shown, and the next was left out for it)
	streq lr,[sp,#-4]!
	bleq fs_lpsame
	ldreq lr,[sp],#4
	ldr r0,[r12,#FS_LPAGE]
	sub r0,r0,#1
	ands r1,r0,#0xFF
	beq 8f
	eor r1,r1,r1,lsr#3		@(every 9th frame, not 8th: a game that has something else in every second one)
	tst r1,#7
	bne 7f
	ldr r1,[r12,#FS_LPSZ]		@More than two palettes a row: can be those of a fade, and every line on the GBA costs the DMA of all
	cmp r1,#17			@of them (NBA 3 on 3, a status bar with one: 6000 cycles a frame, for 1000 frames of the game). So
	blo 7f				@now and then: how many are not as in line 0 at the frame's end? Half of the rows would do?
	tst r0,#0x00FF0000
	subne r0,r0,#0x00010000
	bne 7f
	ldr r2,[r12,#FS_RECB]
	ldr r3,=gbc_palette
	mov r4,#0
	mov r5,#1
4:	ldmia r2!,{r6,r7}
	ldmia r3!,{r8,r9}
	cmp r6,r8
	cmpeq r7,r9
	orrne r4,r4,r5
	mov r5,r5,lsl#1
	cmp r5,#256
	bne 4b
	mov r5,#0
	cmp r4,#0
	beq 6f
5:	tst r4,#1
	moveq r4,r4,lsr#1
	beq 5b
0:	movs r4,r4,lsr#1
	add r5,r5,#8
	bne 0b
6:	cmp r1,r5,lsl#1
	blo 7f
	and r0,r0,#0xFF00
	orr r0,r0,r1,lsl#24
8:	mov r1,#0			@fs_line0: all of them again
	str r1,[r12,#FS_LPWIN]
7:	str r0,[r12,#FS_LPAGE]
	bx lr

fs_lpsame:	@fs_lpnext: palettes written, but every line began with those of line 0. They are the frame's, not what was there at
	@line 75 (gbc_palette2): Prehistorik Man writes BGP 22 times in each of 40 lines, its intro was black for 4 to 12 frames
	@now and then. (Not for a GBC game: gbc_palette2 can have corrected colours.) r12 = FS_STATE. Uses r0-r3; eq on return
	mov r0,#1
	str r0,[r12,#FS_NREC]
	ldrb_ r1,gbcmode
	cmp r1,#0
	bne 1f
	ldr r1,[r12,#FS_RECB]
	ldr r0,=gbc_palette2
	.rept 8
	ldmia r1!,{r2,r3}
	stmia r0!,{r2,r3}
	.endr
1:	cmp r0,r0
	bx lr

fs_lpwide:	@fs_palcheck: a palette changes that is not among those recorded (a new scene: Lucky Luke's levels). The
	@rows there are get all palettes, line 0's where nothing was recorded, and so do the next ones. In place, or
	@in the buffer fs_rowbuf has for wide rows: from the last row back, a new one never lies on an old one to come.
	@r12 = FS_STATE, r4, r12 kept
	stmfd sp!,{r4,lr}
	ldr r5,[r12,#FS_LPOFF]
	ldr r6,[r12,#FS_LPSZ]
	ldr r7,[r12,#FS_RECB]
	ldr r8,[r12,#FS_RECP]
	mov r0,#1			@those recorded until now count as changed
	mov r1,r6,lsr#3
	mov r0,r0,lsl r1
	sub r0,r0,#1
	mov r1,r5,lsr#3
	mov r0,r0,lsl r1
	str r0,[r12,#FS_LPCHG]
	mov r0,#0
	str r0,[r12,#FS_LPWIN]
	bl fs_rowbuf
	ldr r9,[r12,#FS_RECB]
	ldr r11,[r12,#FS_LPSZ]
	ldr r4,=FS_PTMP			@(free: fs_present does not run while a frame is recorded)
	mov r1,#LP_FIRST
1:	ldr r0,[r7,r1]			@line 0's palettes, the first row's line
	str r0,[r9,r1]
	str r0,[r4,r1]
	subs r1,r1,#4
	bpl 1b
	add r7,r7,#LP_ROWS
	add r2,r9,#LP_ROWS
	sub r0,r8,r7
2:	subs r0,r0,r6			@as many rows
	addpl r2,r2,r11
	bpl 2b
	str r2,[r12,#FS_RECP]
	add r5,r5,r6			@(the end of what was recorded, in FS_PTMP)
	add r5,r5,r4
3:	cmp r8,r7
	bls 9f
	mov r12,r6			@a row: its palettes among line 0's
4:	ldmdb r8!,{r0,r1}
	stmdb r5!,{r0,r1}
	subs r12,r12,#8
	bne 4b
	add r5,r5,r6
	add r12,r4,r11
5:	ldmdb r12!,{r0,r1,r3,r9}
	stmdb r2!,{r0,r1,r3,r9}
	ldmdb r12!,{r0,r1,r3,r9}
	stmdb r2!,{r0,r1,r3,r9}
	cmp r12,r4
	bne 5b
	b 3b
9:	ldr r12,=fs_dl			@(FS_DLS ends in FS_PTMP: no line's sprites known)
	mvn r0,#0
	str r0,[r12,#8]
	ldr r12,=FS_STATE
	ldmfd sp!,{r4,lr}
	ldr pc,=fs_palcheck		@(those changed now)

fs_rowbuf:	@fs_line0: which palettes this frame's rows have (FS_LPWIN 0: all), and where the rows go. r12 = FS_STATE,
	@kept. Uses r0-r2, r3 is the GB's flags
	ldr r0,[r12,#FS_LPWIN]
	cmp r0,#0
	bne 0f
	str lr,[sp,#-4]!
	ldrb_ r1,gbcmode		@(a GB or SGB game has four)
	cmp r1,#0
	moveq r1,#32
	movne r1,#64
	bl fs_lpset
	ldr lr,[sp],#4
0:	ldr r0,[r12,#FS_NSHOW]		@r1 = the buffer on screen (0: none)
	cmp r0,#0
	ldrne r1,[r12,#FS_SHOWB]
	moveq r1,#0
	ldr r0,=FS_ROWSA
	ldr r2,[r12,#FS_LPSZ]
	cmp r2,#FS_ROWHALF
	bhi 1f
	cmp r1,r0
	bne 2f
	ldr r2,[r1,#LP_SIZE]		@(as it is there now: with wide rows it takes the place of both)
	cmp r2,#FS_ROWHALF
	ldrls r0,=FS_ROWSB
	ldrhi r0,=FS_ROWSE
	b 2f
1:	cmp r1,#0
	beq 2f
	ldr r2,=FS_ROWSE
	cmp r1,r2
	movne r0,r2
2:	str r0,[r12,#FS_RECB]
	add r0,r0,#LP_ROWS
	str r0,[r12,#FS_RECP]
	bx lr
fs_lpset:	@those from r0 on, r1 bytes: fs_palfill's instructions. Uses r0-r2,r12 (r3: the GB's flags, when
	@fs_line0 comes here)
	ldr r12,=FS_STATE
	str r0,[r12,#FS_LPOFF]
	str r1,[r12,#FS_LPSZ]
	ldr r2,=fs_lpi
	stmfd sp!,{r3,r4}
	adr r3,fs_lplist
	cmp r1,#32
	movls r0,r1
	movhi r0,#32
	ldr r4,[r3,r0,lsr#1]
	ldr r0,=0xE8B00000		@ldmia r0!,{..}
	orr r0,r0,r4
	str r0,[r2]
	ldr r0,=0xE8A30000		@stmia r3!,{..}
	orr r0,r0,r4
	str r0,[r2,#4]
	subs r1,r1,#32
	ldrls r0,=0xE1A00000		@mov r0,r0
	strls r0,[r2,#8]
	strls r0,[r2,#12]
	bls 1f
	ldr r4,[r3,r1,lsr#1]
	ldr r0,=0xE8B00000
	orr r0,r0,r4
	str r0,[r2,#8]
	ldr r0,=0xE8A30000
	orr r0,r0,r4
	str r0,[r2,#12]
1:	ldmfd sp!,{r3,r4}
	bx lr
fs_lplist:	.word 0,0x0006,0x00C6,0x03C6,0x1BC6	@r1,r2 / +r6,r7 / +r8,r9 / +r11,r12
	.ltorg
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
	ldr r1,[r12,#FS_RECON]
	cmp r1,#0
	streq r2,[r12,#FS_SNAPL]
	ldreq pc,[r12,#FS_IDLEGO]	@(a frame that is not drawn, or past the last line)
	ldr r1,[r12,#FS_SNAPL]
	cmp r1,r2
	str r2,[r12,#FS_SNAPL]
	ldr r1,=FF47_W
	bxeq r1
	b fs_newline2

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
fs_w4a:	fs_regw windowY fs_w4at
fs_w4b:	fs_regw windowX fs_w4bt

	.pushsection .text		@(.vramfs is full; the HBlank's writes leave after 3 instructions)
fs_w40t:	@LCDC changed (fs_w40): the tile data or the BG map (bits 4, 3), before the line's HBlank:
	@this line is drawn with it, as SCY and SCX below. Frommer's Travel Guide switches the
	@tile data at LY 96 by LYC interrupt, every frame: the line was drawn with the tiles of
	@the lines above (a dashed line, or a row of pixels wrong under its text). Cruis'n Exotica
	@switches the sprites (bit 1) with them, under its status bar and over its dashboard, and
	@others the sprites alone, at the first line of a status bar (Army Men - Air Combat, Return of
	@the Ninja: a row of a sprite stood in it). Aladdin switches the BG's priority (bit 0) with them, too: the first row
	@of its bar had the playfield's tiles. So does Driver with the BG map and the sprites' size (bit 2)
	str lr,[sp,#-4]!
	bl fs_wy
	ldr lr,[sp],#4
	ldr r12,=FS_STATE
	ldrb_ r1,lcdctrl		@(FF40W_entry takes the old value in r1)
	eor r2,r1,r0
	bics r2,r2,#0x1F
	bne fs_w40win
	ldr r2,[r12,#FS_SYNC]		@lines drawn as they start are drawn again for it (fs_scroll_now):
	cmp r2,#0			@only for the tile data. Logical (U) switches the BG map on every
	ble 1f				@second line, 60 times a frame, and writes HDMA all the while:
	eor r2,r1,r0			@60 lines drawn twice were 34k cycles a frame (71 -> 66 % of
	tst r2,#0x10			@full speed), with nothing to see for it. (Below 0: this line waits to be drawn, for its SCY
	ldreq pc,=FF40W_entry		@or SCX. Race Days writes LCDC behind them, and it had the new ones on the old map)
fs_w40bg:
1:	eor r2,r1,r0
	tst r2,#0x19
	ldr_ r2,scanline_oam_position
	bne 71f
	ldrb_ r12,hdma_kind		@(the sprites alone: lcd.s FF40_W_rare)
	tst r12,#0x80
	addeq r2,r2,r2,lsr#2
	addne r2,r2,r2
	mov r12,r2
	b 72f
71:	add r12,r2,r2,lsr#1
	sub r12,r12,r2,lsr#4		@(as fs_w42t)
72:	cmp cycles,r2
	ldrmi pc,=FF40W_entry
	cmp cycles,r12
	ldr r12,=FS_STATE
	adr r1,fs_w40old
	mov r2,#0
	bge fs_scroll_now
	b fs_scroll_half
fs_w40old:	ldrb_ r1,lcdctrl
	ldr pc,=FF40W_entry
fs_w40win:	@The window on or off, or its map, too (bits 5, 6): it counts for this line if its first pixel is still to come (dot
	@84 + WX - 7), else from the next one on. Atlantis - The Lost Empire turns its bar on at LY 128, the line of its WY, by
	@LYC interrupt: the whole bar was a line too low. The normal picture has it so (tobuffer). r2 = the bits but 1, 3 and 4
	bics r2,r2,#0x60
	ldreqb_ r2,hdma_kind		@(nor for NBA Jam 2001, hack_nowait: as in fs_lateask)
	tsteq r2,#0x40
	ldrne pc,=FF40W_entry
	ldrb_ r2,windowX
	cmp r2,#0xA7			@(Right of the screen: there is no such pixel. Beatmania turns it off in LY 23's HBlank, WX = $FF
	bhs fs_w40bg			@right before: the line had the next one's map)
	subs r2,r2,#7
	movmi r2,#0
	rsb r2,r2,#456-84
	mov r2,r2,lsl#4			@CYCLE
	ldr_ r12,scanline_oam_position
	tst r12,#0x1000			@(double speed)
	movne r2,r2,lsl#1
	cmp r12,#0			@(a line split for its HBlank interrupt: cycles end there)
	cmpne cycles,r2
	ldr r12,=FS_STATE
	adr r1,fs_w40old
	mov r2,#0x100			@(shifts by 0, too)
	bgt fs_scroll_now
	ldrne_ r1,scanline_oam_position	@too late for the window. But if SCY or SCX, just written, has counted for this line, it counts
	cmpne cycles,r1			@as well: the new scrolling with the old map is on no Game Boy's screen (Darkman writes SCX, SCY and
	adr r1,fs_w40old		@LCDC at LY 112, by LYC interrupt, and has the line black meanwhile: the first row of its bar was
	bpl fs_scroll_half		@a row of the playfield, garbled). Only the lines' first two thirds
	bx r1
fs_rewin:	@fs_scroll_now: is the window on this line, with its LCDC now? As fs_rec2 notes it. r1 = its entry of FS_LNEW, r3 =
	@its registers. r4,r5 = ?
	stmfd sp!,{r0,r2,lr}
	tst r2,#0x18			@LCDC: with WX and WY as they are now. Written on this line, too, they are not noted while the
	ldreqb_ r5,windowX		@window is off: Toy Story 2's bar in the pause (WX, WY, LCDC at LY 64) was a line too low
	biceq r3,r3,#0xFF000000
	orreq r3,r3,r5,lsl#24
	streq r3,[r1]
	ldr r4,[r1,#4]
	ldr r2,[r12,#FS_WMASK]
	and r5,r3,r2
	cmp r5,r2
	bne 1f
	ldrb_ r2,scanline
	ldrb_ r5,windowY
	cmp r2,r5
	beq 0f
	ldr r5,[r12,#FS_WINREC]
	tst r5,#0xFF0000
	ldreqb_ r5,wy_met
	cmpeq r5,#0
	beq 1f
0:	cmp r3,#0xA7000000
	bhs 1f
	tst r4,#0x100			@yes
	orreq r4,r4,#0x100
	moveq r2,#0x10000
	b 2f
1:	eor r2,r4,#0x100		@no
	tst r2,#0x100
	biceq r4,r4,#0x100
	moveq r2,#0x10000
	rsbeq r2,r2,#0
2:	ldreq r5,[r12,#FS_WINREC]
	addeq r5,r5,r2
	streq r5,[r12,#FS_WINREC]
	streq r4,[r1,#4]
	ldmfd sp!,{r0,r2,pc}
fs_w4at:	@WY changed (fs_w4a), WX (fs_w4b)
	str lr,[sp,#-4]!
	bl fs_wy
	ldr lr,[sp],#4
	ldr pc,=FF4A_W_
fs_w4bt:
	str lr,[sp,#-4]!
	bl fs_wy
	ldr lr,[sp],#4
	ldrb_ r1,lcdctrl		@It counts for this line, as LCDC (fs_w40win), if neither the window's first pixel with the old
	tst r1,#0x20			@one nor with the new one has come. PGA Tour '96 hides its bar at the right (WX 168) down to
	ldrneb_ r2,hdma_kind		@LY 104, by LYC interrupt: it was a line too low
	eorne r2,r2,#0x40
	tstne r2,#0x40
	beq fs_w4bold
	ldrb_ r2,windowX
	cmp r2,r0
	movhi r2,r0
	subs r2,r2,#7
	movmi r2,#0
	rsb r2,r2,#456-84
	add r2,r2,#1			@(dot 83, not 84: NBA Live 96 shows its window again at dot 83.8 of LY 81, and has it from line 82 on)
	mov r2,r2,lsl#4			@CYCLE
	ldr_ r12,scanline_oam_position
	tst r12,#0x1000			@(double speed)
	movne r2,r2,lsl#1
	cmp r12,#0
	cmpne cycles,r2
	ble fs_w4bold
	ldr r12,=FS_STATE
	adr r1,fs_w4bold
	mov r2,#0x118			@(WX is the first word's top byte)
	b fs_scroll_now
fs_w4bold:	ldr pc,=FF4B_W_
fs_wy:	@Before LCDC, WX or WY changes: did a line since the last such write meet WY with the window on (wy_met,
	@full_line_hook)? In the normal picture tobuffer sees to it, and fills the lines' registers for the GBA's
	@tiles. Nobody reads those in full screen (full_leave makes them new), they took up to 20,000 cycles a
	@frame, and the palettes by the line can lie there (FS_ROWSE): it is told that they are done. r0 kept
	mov r1,#144
	strb_ r1,buffer_lastscanline
	ldrb_ r2,scanline		@the line that is next, as tobuffer counts it
	ldr r1,=lcdstat
	ldrb r1,[r1]
	tst r1,#1
	movne r2,#0
	bne 1f
	ldr_ r1,scanline_oam_position
	cmp cycles,r1
	addmi r2,r2,#1
	cmpmi r2,#145
	cmppl r2,#144
	movge r2,#0
1:	ldrb_ r1,fs_wyline
	cmp r2,r1
	bxls lr
	strb_ r2,fs_wyline
	ldrb_ r12,windowY
	cmp r1,r12
	bxhs lr
	cmp r2,r12
	bxlo lr
	ldrb_ r1,lcdctrl
	tst r1,#0x20
	bxeq lr
	mov r1,#1
	strb_ r1,wy_met
	bx lr
fs_e42:	strb_ r0,scrollY
	bx lr
fs_e43:	strb_ r0,scrollX
	bx lr
fs_w42t:	@SCY changed (fs_w42). r0 = value, kept; r1,r2 free, r12 = FS_STATE
	ldr_ r1,scanline_oam_position
	cmp cycles,r1
	bmi fs_e42			@in the HBlank: from the next line on
	add r2,r1,r1,lsr#1
	sub r2,r2,r1,lsr#4		@(204 dots are left at r1, 293 at r2)
	cmp cycles,r2
	adr r1,fs_e42
	mov r2,#16
	bge fs_scroll_now
fs_scroll_half:	@as fs_scroll_now, but half of the line has been shown (80 columns), and it can only be drawn as a whole: the
	@value counts from the next line on, unless this one has counted another (The Lion King writes SCY, SCX and LCDC).
	@Kingyo Chuuihou! 2 writes SCY at LY 72, by LYC interrupt, with three quarters of the line shown
	stmfd sp!,{r3,r4}
	ldr r3,[r12,#FS_STAMP]
	ldrb_ r4,scanline
	orr r4,r4,r3
	ldr r3,=FS_LMARK
	ldr r3,[r3]
	cmp r3,r4
	ldmfd sp!,{r3,r4}
	beq fs_scroll_now
	bx r1
fs_w43t:	@SCX changed (fs_w43)
	ldr_ r1,scanline_oam_position
	cmp cycles,r1
	bmi fs_e43
	add r2,r1,r1,lsr#1
	sub r2,r2,r1,lsr#4
	cmp cycles,r2
	adr r1,fs_e43
	mov r2,#8
	blt fs_scroll_half
fs_scroll_now:	@SCY/SCX (or LCDC, fs_w40t) written in lines 0-143 of a frame to draw, before the line's HBlank (as
	@tobuffer counts it): the line is drawn with the new value, as in the normal picture.
	@full_line_hook noted the line's registers as it started (or kept the line as drawn).
	@Super Mario Land writes SCX=0 for its status bar at LY 1 in the frames that write a map
	@column in the VBlank: the bar's second pixel row was drawn with the playfield's SCX.
	@Lines drawn as they start (FS_SYNC): fs_sync_known. r0 = value, kept; r1 = the write's handler,
	@r2 = the register's bit in FS_LNEW's first word, r12 = FS_STATE
	stmfd sp!,{r1,r3-r5}
	ldr_ r3,scanlinehook
	ldr r4,=full_line_hook
	cmp r3,r4
	bne 9f
	tst cycles,#CYC_LCD_ENABLED
	beq 9f
	ldrb_ r3,scanline
	cmp r3,#144
	bhs 9f
	ldr r4,[r12,#FS_SYNC]
	cmp r4,#0
	beq 0f
	stmfd sp!,{r0,r2,lr}
	bl fs_lateask
	ldmfd sp!,{r0,r2,lr}
	bne 9f
0:	ldr r4,[r12,#FS_STAMP]
	ldr r5,=FS_LMARK
	orr r1,r4,r3
	str r1,[r5]
	ldr r1,=FS_LNEW
	add r1,r1,r3,lsl#3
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
	ldr r4,[r12,#FS_SYNC]
	cmp r4,#0
	ldrneb_ r4,lcdctrl		@(fs_w40t leaves a switch of the BG map alone out then: it counts with SCY or SCX,
	eorne r4,r4,r3			@The Lion King writes all three)
	andne r4,r4,#0x1E
	eorne r3,r3,r4
	mov r4,#0xFF
	bic r3,r3,r4,lsl r2
	orr r3,r3,r0,lsl r2
	str r3,[r1]
	tst r2,#0x100
	beq 2f
	str lr,[sp,#-4]!
	bl fs_rewin
	ldr lr,[sp],#4
2:	ldr r4,[r12,#FS_SYNC]
	cmp r4,#0
	beq fs_asdrawn
	stmfd sp!,{r0-r2,r6-r9,r11,r12,lr}	@(Frommer's Travel Guide writes a map row during the
	ldrb_ r1,scanline			@lines of every frame, so its lines are drawn that
	bl fs_lateput				@way, and LCDC)
	ldmfd sp!,{r0-r2,r6-r9,r11,r12,lr}
9:	ldmfd sp!,{r1,r3-r5}
	bx r1
fs_asdrawn:	@A status bar's first line, whose registers the game changes after it has begun: full_line_hook
	@notes it in every frame, as it began. r3 = its registers now, r1 = its entry of FS_LNEW: is it, looked at
	@as full_line_hook does, as it was drawn? Then it is not to draw, and with no other line noted (fs_anylook,
	@line 144) a picture that stands still costs nothing. (Army Men 2, 9 % faster at a fixed rate of 60)
	ldrb_ r4,hdma_kind		@(not Mortal Kombat 3 and Battle Crusher at a fixed rate of 60, hack_noasdrawn: slower, and more
	tst r4,#8			@frames half drawn. At the automatic one they gain by it as the others)
	beq 1f
	ldr r4,=fs_rate
	ldrb r4,[r4]
	cmp r4,#1
	beq 9b
1:
	ldr r4,=FS_LREG-FS_LNEW
	add r4,r4,r1
	ldmia r4,{r4,r5}
	cmp r4,r3
	ldreq r3,[r12,#FS_BASECHG]
	cmpeq r3,#0
	bne 9b
	ldr r4,[r1,#4]
	eor r3,r4,r5
	tst r3,#0x100			@(the window on it or not, as then, and its line of the window)
	bne 9b
	ldr r3,[r12,#FS_WINREC]
	tst r4,#0x100
	subne r3,r3,#0x10000
	and r2,r4,#0xFF
	orr r3,r3,r2
	bic r5,r5,#0xD00
	cmp r3,r5
	subeq r4,r4,#0x1000		@(as of the frame before)
	streq r4,[r1,#4]
	bne 9b
	mov r3,#2
	str r3,[r12,#FS_ANY]
	ldr r3,=FS_LNEW+48*8		@(fs_behind)
	cmp r1,r3
	ldrlo r3,=FS_UNNOTED
	ldrlo r4,[r12,#FS_STAMP]
	strlo r4,[r3]
	b 9b
fs_anylook:	@fs_line144: FS_ANY is 2. No line noted in this frame: 0. Keeps r0-r2,r12
	str lr,[sp,#-4]!
	ldr r3,=FS_LNEW
	ldr r4,[r12,#FS_STAMP]
	mov r4,r4,lsr#12
	mov r5,#144
1:	ldmia r3!,{r6-r9,r11,lr}	@three lines
	cmp r4,r7,lsr#12
	cmpne r4,r9,lsr#12
	cmpne r4,lr,lsr#12
	ldreq pc,[sp],#4
	subs r5,r5,#3
	bne 1b
	str r5,[r12,#FS_ANY]
	ldr pc,[sp],#4
	.ltorg
	.popsection

fs_w46:	@FF46 (sprite DMA): the lines after it get the OAM as it is then (fs_rec_slow)
	ldr r12,=FS_STATE
	str r12,[r12,#FS_DMAW]
	str r12,[r12,#FS_EVT]
	ldr pc,=FF46_W

	.pushsection .text
fs_oamband:	@the OAM as it is now for the lines from r1 on: an OAM of its own, which the lines noted from there up to line
	@r0 - 1 take (they were noted with the one before). r0-r3,r12 = ?
	stmfd sp!,{r4-r6,lr}
	mov r5,r0
	mov r6,r1
	mov r2,r1
	ldr r12,=FS_STATE
	bl_long fs_oamsnap_r2
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_STAMP]
	ldr r2,=FS_LNEW+4
	add r2,r2,r6,lsl#3
	subs r3,r5,r6
	ble 0f
	and r5,r0,#0xC00
1:	ldr r4,[r2]
	eor r1,r4,r0
	movs r1,r1,lsr#12		@noted in this frame
	biceq r4,r4,#0xC00
	orreq r4,r4,r5
	streq r4,[r2]
	add r2,r2,#8
	subs r3,r3,#1
	bne 1b
0:	ldmfd sp!,{r4-r6,pc}

fs_oam_y:	@fs_oam_W: a sprite's Y. A frame drawn at line 144 shows line 0's OAM and from the first of these writes on the last
	@one, so a game that uses its sprites twice in a frame lost the upper ones: NBA Jam 2001 the player at the top and the
	@ball, Ken Griffey Jr.'s Slugfest all of its ball but the end. So if this sprite, where it was or where it goes, is on
	@one of the lines that would show the last one so far (from FS_XS on, else OB_START), those get the OAM as it is before
	@this write: Aladdin takes the sprites of its upper corners away while they are shown. But two lines do not count where it
	@goes, nor where it was if it only moves a little; and if it goes on down from where it is, its old place is shown to its
	@end, the next OAM begins there: Mia Hamm Soccer Shootout's title covers its sides with four black sprites that go down
	@with the beam, four lines at a time.
	@in: r0 = the new Y, r1, r2 as fs_oam_W, r12 = the old one
	stmfd sp!,{r3-r7}
	ldrb_ r3,scanline
	ldr r7,=FS_XSTATE
	ldrb r4,[r7,#FS_XS]
	ldr r5,=oband_state
	ldrb r5,[r5,#OB_START]
	cmp r4,r5
	movlo r4,r5
	add r3,r3,#1			@the next line
	ldrb_ r5,lcdctrl
	and r5,r5,#4
	rsb r5,r5,#4
	mov r5,r5,lsl#1			@16 - its height
	sub r6,r3,#2			@Where it goes
	cmp r4,r6
	bge 1f
	add r6,r6,#16
	cmp r0,r6			@(from its top
	bge 1f
	sub r6,r0,r5
	sub r6,r6,#2
	cmp r6,r4			@to its end)
	bgt 2f
1:	mov r7,#0			@Where it was
	subs r6,r0,r12
	rsbmi r6,r6,#0
	add r6,r6,r5
	cmp r6,#16
	movle r7,#2
	sub r6,r3,r7
	cmp r4,r6
	bge 9f
	add r6,r6,#16
	cmp r12,r6
	bge 9f
	sub r6,r12,r5
	sub r6,r6,r7
	cmp r6,r4
	ble 9f
2:	cmp r0,r12			@down?
	bls 3f
	sub r12,r12,r5
	sub r6,r0,#16
	cmp r6,r12
	bgt 3f
	cmp r12,r3
	movgt r3,r12
3:	ldr r7,=FS_XSTATE
	ldr_ r12,scanlinehook		@a frame that is drawn, and there is room (one for the last OAM)
	ldr r6,=full_line_hook
	cmp r12,r6
	bne 9f
	ldrb r12,[r7]
	cmp r12,#FS_XMAX-1
	bhs 9f
	strb r3,[r7,#FS_XS]
	stmfd sp!,{r0-r2,lr}
	ldrb_ r0,scanline
	add r0,r0,#1
	mov r1,r4
	bl fs_oamband
	ldmfd sp!,{r0-r2,lr}
9:	ldmfd sp!,{r3-r7}
	b 0f

fs_oam_W:	@OAM_W's store (lcd.s objl_learning, objl_learn_lit) for the rest of a frame's lines after
	@its first OAM write during them (objl_band): the next line and those below get the OAM as
	@it is then (fs_rec_slow, fs_oamsnap). Lines drawn as they start (FS_SYNC) showed line 0's
	@OAM all the way down: NBA Jam 2001, which writes its players' sprites at lines 5 to 18
	@and sprite tiles at lines 132 to 143, had no players and no ball.
	@in: r0 = value, r1 = the writing buffer, r2 = OAM offset. r1, r12 = ?
	cmp r2,#0xA0
	bxhs lr
	tst r2,#3
	strneb r0,[r1,r2]
	bxne lr
	ldrb r12,[r1,r2]
	cmp r12,r0
	bne fs_oam_y
0:	strb r0,[r1,r2]
	ldrb_ r12,scanline
	ldr r1,=FS_OAMLAST
	str r12,[r1]
	bx lr
fs_oam_Ws:	@the same for lines drawn as they start
	cmp r2,#0xA0
	bxhs lr
	strb r0,[r1,r2]
	ldr r12,=FS_STATE
	ldr r1,[r12,#FS_DMAW]
	cmp r1,#0
	bxne lr
fs_oam_mark:	@objl_band: the frame's first such write. r1, r12 = ?
	ldrb_ r12,scanline
	ldr r1,=FS_OAMLAST
	str r12,[r1]
	ldr r12,=FS_STATE
	ldr r1,[r12,#FS_SYNC]		@(only for lines drawn as they start. A frame drawn at line 144
	cmp r1,#0			@has the frame's last OAM from the first write's line on,
	bxeq lr				@fs_line144; copies taken in between would have its sprites
	mov r1,#1			@drawn again in every frame)
	str r1,[r12,#FS_DMAW]
	str r12,[r12,#FS_EVT]
	ldr r12,=objl_learning		@(objl_learn_lit)
	ldr r1,=fs_oam_Ws
	str r1,[r12,#12]
	bx lr
fs_oam_late:	@objl_learning's store from line 0's copy of the OAM on (fs_oamcheck, in line 153 or 0) until line0_work, and in line 0
	@after that (objl_learn_W): the copy is made again (fs_line0, FS_DMAW), or the lines from 1 on get another one (fs_oamsnap).
	@Aladdin's VBlank ends there, and the lower half of the face in the upper left corner was missing
	cmp r2,#0xA0
	bxhs lr
	strb r0,[r1,r2]
fs_oam_late0:
	ldr_ r1,scanlinehook		@(a frame that is drawn)
	ldr r12,=full_line_hook
	cmp r1,r12
	bxne lr
	ldr r12,=FS_STATE
	mov r1,#1
	str r1,[r12,#FS_DMAW]
	str r12,[r12,#FS_EVT]
	bx lr
	.ltorg
	.popsection

fs_w55:	@FF55 (HDMA5, CGB): a transfer writes tiles or maps. What it changes is seen at the
	@next line (fs_dmachg, full_line_hook)
	ldr pc,fs_w55to
fs_w55to:	.word FF55_W		@or fs_hsave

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
	beq 0f				@unhooks it: then again. But not while save code has its data in the EWRAM that this clears
	ldr r0,=OBAND_STATE		@(bgp_reset; the words before its blocks are gone then): a packed save had zeros in it. The
	bl fs_palwait			@normal display as long as that takes (r0 = the first word, or 0: the colours are not there yet)
	ldr r1,=OPL_STATE
	ldr r1,[r1]
	cmp r0,r1
	ldreq r1,=OPL_MAGIC
	cmpeq r0,r1
	bne 1f
	bl_long disable_gba_vblank	@This takes most of a frame, on a slow cart it can take more: the next vblank, not seeing the mode set up,
	bl full_enter			@began it again, each one on the stack of the last (SuperChis)
	mov r0,#REG_BASE
	add r0,r0,#REG_IE
	mov r1,#1
	strh r1,[r0,#2]			@(IF: one that came meanwhile is over)
	bl_long reenable_gba_vblank
0:	bl full_vblank
	ldr r0,=fs_vcount		@VCOUNT interrupt: per-line palettes
	ldmfd sp!,{pc}
1:	bl_long display_frame
	ldr r0,=ui_icons		@(the clock menu has the GBA sprites: ui.c)
	ldr r0,[r0]
	cmp r0,#0
	bleq_long display_sprites_lines
	bl_long consume_recent_tiles
	bl_long oaml0_vbl		@(Lucky Luke: the dirty tiles wait for the OAM copied for them)
	bl_long consume_dirty_tiles
	ldrb_ r0,sgbmode
	cmp r0,#0
	blne_long sgb_cells		@(Super Game Boy: sprites on cells with different palettes)
	ldr r0,=vcountfptr		@Is line 7's interrupt set already (bd_frame), and the new picture has begun? Then it was there, or
	ldr r0,[r0]			@comes now, and the lines have their registers and palettes from it: nothing to set any more
	ldr r1,=vbldummy
	cmp r0,r1
	beq 4f
	mov r1,#REG_BASE
	ldrb r1,[r1,#REG_VCOUNT]
	cmp r1,#160
	ldmlofd sp!,{r0}
	addlo pc,r0,#8			@(behind vblankinterrupt's store: exactly two instructions after its bl_long)
4:	bl_long force_ui_at_top
	mov r1,#REG_BASE		@A new page can take longer than the vblank (300 tiles and more): line 7 is over, and the
	ldrb r0,[r1,#REG_VCOUNT]	@whole picture had the registers of its first line (The Powerpuff Girls' menu was full of
	sub r0,r0,#SCREEN_Y_START-1	@wrong tiles from line 45 on). They come in from here on, then
	cmp r0,#130
	bhs 2f
	ldr r2,=bgp_state		@(not with palettes by the line)
	ldr r3,[r2,#BGP_DISPLAY]
	ldr r2,[r2,#BGP_SHOW]
	orr r3,r3,r2
	ldr r2,=cgbp_state
	ldr r0,[r2,#CP_DISPLAY]
	orr r3,r3,r0
	ldr r0,[r2,#CP_SHOW]
	orrs r3,r3,r0
	bne 2f
	ldrb r2,[r1,#REG_VCOUNT]	@(at the start of a line)
3:	ldrb r0,[r1,#REG_VCOUNT]
	cmp r0,r2
	beq 3b
	sub r0,r0,#SCREEN_Y_START-1
	ldr_ r2,bigbufferbase2		@as do_gba_hdma, r0 lines on
	ldr_ r3,dispcntbase2
	stmfd sp!,{r2,r3}
	add r2,r2,r0,lsl#3
	add r2,r2,r0,lsl#4
	add r3,r3,r0,lsl#1
	str_ r2,bigbufferbase2
	str_ r3,dispcntbase2
	bl_long do_gba_hdma
	ldmfd sp!,{r2,r3}
	str_ r2,bigbufferbase2
	str_ r3,dispcntbase2
	ldr r0,=end_gba_hdma
	ldmfd sp!,{pc}
2:	ldr r0,=do_gba_hdma		@the VCOUNT interrupt (vblankinterrupt)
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

fs_sgbon:	@full_enter, a Super Game Boy game: fs_call_tiles gets the palettes from the cells, not from the map. The copy of the cells is
	@made before the first frame is drawn (fs_basecheck1): this is the vblank interrupt, and it takes 0.2 to 0.4 frames
	adr r1,fs_sgbcode
	ldmia r1,{r1,r2}
	ldr r0,=fs_sgba
	str r1,[r0]
	ldr r0,=fs_sgbb
	str r2,[r0]
	ldr r0,=fs_dls			@(its sprites' palettes are kept: fs_sgbdls)
	ldr r1,=fs_sgbdls
	mov r2,#fs_sgbdlse-fs_sgbdls
0:	ldr r12,[r1],#4
	str r12,[r0],#4
	subs r2,r2,#4
	bne 0b
	ldr r0,=sgb_attr_key
	mvn r1,#0
	str r1,[r0]
	bx lr
fs_sgbcode:	.word 0xEB000000 + (((fs_sgbv - fs_sgba - 8) >> 2) & 0xFFFFFF)	@bl fs_sgbv, there
	ldrb lr,[r3,-r4]
	.ltorg
fs_basecheck1:	@fs_line0, a frame to draw: fs_basecheck. In a Super Game Boy game the copy of the cells before it, if it is not the one of now
	@(sgbattr.c CELLS_COPIED): the full screen has just come on
	ldrb_ r0,sgbmode
	cmp r0,#0
	ldrne r0,=sgb_attr_used
	ldrneb r0,[r0]
	cmpne r0,#0
	beq 1f
	ldr r0,=SGB_SPRC		@(no sprite's palette known: fs_sgbcell)
	mov r1,#0
	mov r2,#0
	mov r3,#0
	mov r4,#0
	mov r5,#0
	mov r6,#0
	mov r7,#0
	mov r8,#0
	.rept 5
	stmia r0!,{r1-r8}
	.endr
1:	ldrb_ r0,sgbmode
	cmp r0,#0
	ldrne r0,=sgb_attr_key
	ldrne r0,[r0]
	cmpne r0,#0x80000000
	ldreq pc,=fs_basecheck
	mov r6,sp			@(the stack in video RAM, no line's sprites known: as fs_blink)
	ldr sp,=FS_PTMP
	stmfd sp!,{r6,lr}
	ldr r3,=FS_LNEW
	bl_long sgb_attr_frame
	ldmfd sp!,{r6,lr}
	mov sp,r6
	ldr r1,=fs_dl
	mvn r2,#0
	str r2,[r1,#8]
	ldr pc,=fs_basecheck
	.ltorg
fs_sgbnew:	@fs_sgbhead: line r1 is on other cells than the lines the caches are for: the rows alike it is on (sgbattr.c sgb_linecells), and
	@the caches anew. r0,r2 = ?
	ldr r2,=SGB_RUNS
	mov r0,r1,lsr#3
	mov r0,r0,lsl#1
	ldrh r0,[r2,r0]
	ldr r2,=fs_sgbrun
	str r0,[r2]
	mov r0,#0
	ldr r2,=FS_CBG-8
	str r0,[r2]
	ldr r2,=FS_CWIN-8
	str r0,[r2]
	ldr r2,=SGB_EDGES
	mov r0,r1,lsr#3
	ldr r0,[r2,r0,lsl#2]
	cmp r0,#0
	ldreq r0,=0xEA000000 + (((fs_bg6 - fs_sgbc - 8) >> 2) & 0xFFFFFF)		@b 6f
	ldrne r0,=0xE51FF000 + (fs_sgbc + 8 - fs_sgbca)		@ldr pc,fs_sgbca
	ldr r2,=fs_sgbc
	str r0,[r2]
	ldr pc,=fs_headed
fs_sgbedge:	@fs_bg, the line's BG is drawn, r0-r9,r11,r12,lr = ?
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_FINE]
	cmp r0,#0
	ldreq pc,=fs_bg6
	ldr r1,[r12,#FS_N]
	mov r1,r1,lsr#3
	ldr r3,=SGB_CELLS
	add r2,r3,r1,lsl#2
	ldr r2,[r2,#SGB_EDGES-SGB_CELLS]	@where its cells differ (sgbattr.c edge_list): the cells x - 1 and x, 5 bits for each x
	add r3,r3,r1,lsl#5
	ldr r4,[r12,#FS_DST]
	adr r5,fs_sgbedget
	ldr r5,[r5,r0,lsl#2]
	and r9,r5,r5,lsr#1		@palette 1 in those pixels
	cmp r0,#4			@SCX & 7 = 1-4: the last so many pixels of cell x - 1 have the next one's
	suble r4,r4,#4
	addgt r3,r3,#1			@5-7: the first 8 - so many of cell x have the one's before
	cmp r2,#0
	bmi 2f
1:	and r8,r2,#31
	movs r2,r2,lsr#5
	ldrb r6,[r3,r8]
	ldr r7,[r4,r8,lsl#3]
	mul r6,r9,r6
	bic r7,r7,r5
	orr r7,r7,r6
	str r7,[r4,r8,lsl#3]
	bne 1b
	ldr pc,=fs_bg6
2:	bic r2,r2,#0x80000000		@more than six: bit x - 1 for each
3:	add r3,r3,#1
	add r4,r4,#8
	movs r2,r2,lsr#1
	bcc 4f
	ldrb r6,[r3]
	ldr r7,[r4]
	mul r6,r9,r6
	bic r7,r7,r5
	orr r7,r7,r6
	str r7,[r4]
4:	bne 3b
	ldr pc,=fs_bg6
fs_sgbedget:	.word 0,0x0C000000,0x0C0C0000,0x0C0C0C00,0x0C0C0C0C,0x000C0C0C,0x00000C0C,0x0000000C	@SCX & 7: the palette's bits (in the colour numbers) of the pixels with a wrong one
fs_sgbrow:	@fs_call_tiles (r7 = its cache), instead of r3 = the attributes of the map's row: the palette of the cell under the centre of
	@the first tile on line FS_N, + 22. r4,r8,r9 = ?
	ldr r4,=FS_STATE
	ldr r3,[r4,#FS_N]
	ldr r8,=FS_CWIN
	cmp r7,r8
	ldreq r8,[r4,#FS_WX0]		@the window's first column
	ldrne r8,[r4,#FS_FINE]
	rsbne r8,r8,#0
	add r8,r8,#4
	ldr r9,=SGB_CELLS+1+22
	mov r3,r3,lsr#3
	add r3,r9,r3,lsl#5
	add r3,r3,r8,asr#3
	bx lr
	.ltorg

full_enter:	@renderer to VRAM, bitmap cleared, hook on (vblank)
	stmfd sp!,{r4,lr}
	mov r0,#2
	blx_long layout_mode		@(the tables as linked until the next line 0: layout.c)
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
	ldr r0,=_sgbmode
	ldrb r0,[r0]
	cmp r0,#0
	blne fs_sgbon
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
	.if FS_COLDONE
	ldrne r1,=FF47_W		@(nor is BGP of any use to a GBC game. Sewing Machine Operation Software writes it in every VBlank)
	strne r1,[r0,#0x47*4]
	.endif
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
	bne fs_no55
	ldr r1,=game_flags		@(gamespecific.s hack_slugfest: fs_hnew)
	ldrb r1,[r1]
	tst r1,#4
	ldreq r1,=fs_w55
	ldrne r1,=fs_hmark
	str r1,[r0,#0x55*4]
fs_no55:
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
	ldr r1,=game_flags		@(gamespecific.s hack_rugrats)
	ldrb r2,[r1]
	tst r2,#0x40
	blne fs_enterx
	ldr r1,=FS_STATE
	mov r0,#0
	str r0,[r1,#FS_STALE]
	str r0,[r1,#FS_NSHOW]
	ldr r2,=FS_LLINE		@(fs_sync_known: no line known, none waits)
	mov r12,#FS_LBITS+4*4
0:	str r0,[r2,r12]
	subs r12,r12,#4
	bpl 0b
	mov r12,#255
	str r12,[r2,#FS_LFIRST]
	ldr r2,=fs_latel
	str r12,[r2]
	ldr r2,=fs_sync_line
	ldr r12,=fs_syncvec
	str r2,[r12]
	str r0,[r1,#FS_SYNC]
	str r0,[r1,#FS_SNLP]
	str r0,[r1,#FS_READY]
	str r0,[r1,#FS_WINREC]
	str r0,[r1,#FS_EVT]
	str r0,[r1,#FS_DMAW]
	ldr r2,=BL_F			@fs_blink: nothing known
	mov r12,#BL_SIZE-4
0:	str r0,[r2,r12]
	subs r12,r12,#4
	bpl 0b
	mov r12,#15
	str r12,[r2,#BL_EACH]
	ldr r2,=FS_PAR			@fs_parity: neither kind of frame written during yet
	str r0,[r2,#FS_PPREF]
	str r0,[r2,#FS_PTRY]
	str r0,[r2,#FS_PFLIP]
	ldr r2,=_gbcmode		@(fs_hsave: whatever was there. Not in an SGB game, which has its palettes there: one of
	ldrb r2,[r2]			@them was black from then on, Rock'n Monster!! had no sprites)
	cmp r2,#0
	ldrne r2,=FS_HS
	strne r0,[r2,#8]
	strne r0,[r2,#12]
	ldr r2,=FS_PAR
	mov r0,#16
	str r0,[r2,#FS_PWIN]
	str r0,[r2,#FS_PWIN2]
	mov r0,#0x80000000
	str r0,[r2]
	str r0,[r2,#4]
	ldr r2,=fs_newline
	ldr r0,=ff69_new
	str r2,[r0]
	str r0,[r1,#FS_PALW]
	str r0,[r1,#FS_REGW]
	mov r0,#0
	ldr r2,=FS_ONT			@(fs_ontime: a page in a bit more than a GBA frame)
	str r0,[r1,#FS_LENF-FS_STATE]
	mov r0,#80
	str r0,[r2,#4]
	mov r0,#50
	str r0,[r2,#8]
	mov r0,#0
	str r0,[r2]
	ldr r2,=FS_PAGE			@(fs_burst: no page yet)
	str r0,[r2]
	str r0,[r2,#4]
	str r0,[r2,#12]
	str r0,[r2,#16]
	str r0,[r2,#20]
	str r0,[r2,#24]
	str r0,[r2,#28]
	str r0,[r2,#32]
	str r0,[r2,#36]
	str r0,[r2,#40]
	mov r0,#240
	str r0,[r2,#8]
	mov r0,#0
	str r0,[r1,#FS_IDLEP]
	ldr r2,=FF47_W
	str r2,[r1,#FS_IDLEGO]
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
	ldr r0,=AGB_PALETTE+0x100	@vblanks in a row with one colour on screen (BG palette 0; fs_burst looks at all)
	ldmia r0,{r1,r2}
	ldr r3,=FS_ONECOL
	ldr r0,[r3]
	cmp r1,r2
	cmpeq r1,r1,ror#16
	addeq r0,r0,#1
	movne r0,#0
	str r0,[r3]
	ldr r12,=FS_STATE		@a finished frame in the back buffer (FS_SYNC)? Its palettes
	ldr r0,[r12,#FS_READY]		@and its lines go on screen together (no tearing): the lines
	cmp r0,#0			@noted for it, top first, ahead of the display if it runs
	beq 7f				@past vblank. By the CPU, so sound DMA keeps running
	cmp r0,#5			@(without new colours, fs_burst)
	bhs 8f
	cmp r0,#4			@(4: on a screen of one colour, not done yet: fs_burst. With half of the
	bne 6f				@lines drawn since the last vblank or later, the others are drawn before the
	ldr r1,[r12,#FS_DRAWN]		@display gets there: the palettes now)
	cmp r1,#72
	blo 7f
	mov r0,#2
6:	mov r1,#0			@(FS_READY 2: only the palettes, of a frame fs_burst drew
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
8:	stmfd sp!,{r0}
	cmp r0,#7
	bleq fs_present
	ldr r0,[sp]
	cmp r0,#7
	blne fs_lparm
	ldmfd sp!,{r0}
	bl fs_waitcopy
	b 3f
7:	bl fs_lparm
3:	mov r2,#REG_BASE
	mov r1,#0
	strh r1,[r2,#REG_DM0CNT_H]	@no other per-line DMAs (do_gba_hdma is not armed)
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
	ldrneb_ r0,sgb_mask		@(black while a Super Game Boy game masks its picture so, MASK_EN 2, LCD on or off:
	cmpne r0,#2			@Mole Mania's start was white)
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
	ldrh r0,[r2,#REG_VCOUNT]	@BG2Y, in the vblank only: once the display runs (fs_copyback took longer), the picture
	cmp r0,#160			@would begin again on the line this is written (Thunder Blast Man: all of it 2 lines
	strhs r1,[r2,#0x2C]		@too low for a frame). The 0 of the frame before is still there
	ldrb_ r0,sgb_mask		@MASK_EN 2: black, now. (The palettes only change with the next frame drawn, and a
	cmp r0,#2			@picture that stands still has none: Super Chinese Land 1.2.3 kept its menu)
	moveq r1,#16
	streqh r1,[r2,#REG_BLDY]
	moveq r1,#0xE4			@brightness decrease of BG2 and the backdrop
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
	ldrb_ r0,sgb_mask
	cmp r0,#2
	mov r1,#0xE0			@brightness decrease of the backdrop
	moveq r1,#0xE4			@(and of BG2)
	strh r1,[r2,#REG_BLDMOD]
	mov r1,#16
	strh r1,[r2,#REG_BLDY]
	ldmfd sp!,{pc}

fs_present:	@fs_burst, interrupts off: the palettes of the frame it draws. Uses r0-r9,r11,r12
	stmfd sp!,{lr}
	ldr r0,=gbc_palette2+64		@its OBJ colours all the same?
	ldmia r0,{r1,r2}
	cmp r1,r1,ror#16
	cmpeq r1,r2
	bleq fs_objlate
	ldrb_ r0,update_border_palette
	ldrb_ r1,_gammavalue
	orr r0,r0,r1
	ldrb_ r1,sgbmode
	orr r0,r0,r1
	ldrb_ r1,lcdctrl0frame
	and r1,r1,#0x80
	eor r1,r1,#0x80
	orrs r0,r0,r1
	ldreq r0,=gbc_palette2		@CGB, DMG as they are: straight to their places
	beq 2f
	bl_long transfer_palette_	@gamma, SGB, LCD off ...: as the normal picture has them
	ldr r0,=AGB_PALETTE+0x100	@(8 bytes in 32), then sorted
	ldr r1,=fs_dl			@(FS_DLS ends in there: no line's sprites known)
	mvn r3,#0
	str r3,[r1,#8]
	ldr r1,=FS_PTMP
	mov r3,#16
1:	ldmia r0,{r2,r12}
	stmia r1!,{r2,r12}
	add r0,r0,#32
	subs r3,r3,#1
	bne 1b
	ldr r0,=FS_PTMP
2:	mov r11,r0
	ldr r1,=AGB_PALETTE+0x100
	.rept 2
	ldmia r0!,{r2-r9}
	stmia r1!,{r2-r9}
	.endr
	mov r0,r11			@tiles over sprites: the BG's again
	.rept 4
	ldmia r0!,{r2-r9}
	stmia r1!,{r2-r9}
	.endr
	ldrb_ r2,_ui_border_screen	@(the backdrop, as transfer_palette_)
	tst r2,#2
	ldrneh r3,[r11]
	moveq r3,#0
	mov r1,#AGB_PALETTE
	strh r3,[r1]
	ldr r0,=gbc_palette2		@what it showed, for fs_basecheck
	ldr r1,=FS_PALS
	.rept 4
	ldmia r0!,{r2-r9}
	stmia r1!,{r2-r9}
	.endr
	bl fs_blanked
	ldr r12,=opl_state		@OBJ palettes with other sets on some lines (fs_opl)
	ldrb r3,[r12,#OPL_MASK]
	cmp r3,#0
	beq 2f
	ldr r3,[r12,#OPL_FSUSE]
	ldr r1,[r12,#OPL_FSOLD]
	orr r3,r3,r1
	add r12,r12,#OPL_FGBA
	ldr r0,=AGB_PALETTE+0x1C0
	mov r4,#8
1:	movs r3,r3,lsr#1
	ldmia r12!,{r1,r2}
	stmcsia r0,{r1,r2}
	add r0,r0,#8
	subs r4,r4,#1
	ldreq r0,=AGB_PALETTE
	cmp r3,#0
	bne 1b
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
	ldr r0,[r12,#FS_RECB]		@(the next frame's go to another buffer: fs_rowbuf)
	str r0,[r12,#FS_SHOWB]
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

fs_blanked:	@fs_present: r1 = the end of FS_PALS. A picture that the Super Game Boy masks, or that of an LCD turned off, is all of
	@one colour (transfer_palette_), and not of the game's: FS_PALS gets one that no game has. With the same palettes as before
	@the next frame was taken for one without new colours. If it was drawn aside (fs_samecol) the screen stayed black until
	@something changed: Pac-Attack and Pac-Panic, as a game begins. r2-r9 = ?
	ldrb_ r2,lcdctrl0frame
	ldrb_ r3,sgb_mask
	tst r2,#0x80
	moveq r3,#2
	cmp r3,#2
	bxlo lr
	ldr r2,=FS_PALNONE
	mov r3,r2
	mov r4,r2
	mov r5,r2
	mov r6,r2
	mov r7,r2
	mov r8,r2
	mov r9,r2
	.rept 4
	stmdb r1!,{r2-r9}
	.endr
	bx lr

fs_objlate:	@fs_present: a scene's first frame can be there before the game has loaded its OBJ palettes, in the
	@VBlank after it (MTV Sports - T.J. Lavin's Ultimate BMX: the rider's face black). The frame has waited for the
	@GBA's vblank, they are there by now: taken, if the BG has colours already (else the screen is blank, and stays
	@so) and the sprites have one colour in all palettes. Not if the new ones are all the same too: a step of a fade, which
	@belongs together with the BG's (Mr. Driller, Magical Drop). r0 = gbc_palette2 + 64, r1 = that colour, r3-r9 = ?
	ldr r2,=colorcorrect		@(those need copy_gbc_palette_cc)
	ldrb r2,[r2]
	ldrb_ r3,gbcmode
	cmp r2,#0
	cmpeq r3,#1
	bxne lr
	mov r3,#64
1:	subs r3,r3,#4
	ldrpl r2,[r0,r3]
	cmppl r2,r1
	beq 1b
	cmp r3,#0
	bxpl lr
	ldr r2,[r0,#-64]!		@(the BG's)
	cmp r2,r2,ror#16
	bne 3f
	mov r3,#60
2:	ldr r4,[r0,r3]
	cmp r4,r2
	bne 3f
	subs r3,r3,#4
	bne 2b
	bx lr
3:	ldr r1,=gbc_palette+64
	ldr r2,[r1]
	cmp r2,r2,ror#16
	bne 5f
	mov r3,#60
4:	ldr r4,[r1,r3]
	cmp r4,r2
	bne 5f
	subs r3,r3,#4
	bne 4b
	bx lr
5:	add r0,r0,#64
	.rept 2
	ldmia r1!,{r2-r9}
	stmia r0!,{r2-r9}
	.endr
	bx lr
	.ltorg

fs_lparm:	@vblank, or fs_present anywhere: per-line palettes on screen? Line 0's and, once the display is
	@there, those of its line; the next ones by HBlank DMA (fs_lpdma), started by a VCOUNT interrupt
	@(fs_vcount) unless they begin at line 1. Uses r0-r3,r12
	stmfd sp!,{r4,r5,lr}
	mov r2,#REG_BASE
	mov r0,#0
	strh r0,[r2,#REG_DM1CNT_H]
	strh r0,[r2,#REG_DM2CNT_H]
	ldrb r1,[r2,#REG_IE]
	bic r1,r1,#2
	strb r1,[r2,#REG_IE]
	mov r0,#0x08
	strh r0,[r2,#REG_DISPSTAT]
	mov r0,#4			@(one that waits, with the interrupts off, would be taken for the one that stops the DMA)
	add r1,r2,#0x200
	strh r0,[r1,#2]
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_NSHOW]
	cmp r0,#1
	.if FS_COLDONE
	ldreq pc,=fs_colvbl
	.endif
	ldmlsfd sp!,{r4,r5,pc}
	ldr r4,[r12,#FS_SHOWB]
	ldr r1,[r4,#LP_SIZE]		@(rows that something else has written over are not for a DMA)
	sub r1,r1,#1
	cmp r1,#64
	ldrlo r1,[r4,#LP_N]
	cmplo r1,#161
	ldrlo r1,[r4,#LP_OFF]
	cmplo r1,#64
	movhs r1,#0
	strhs r1,[r12,#FS_NSHOW]
	ldmhsfd sp!,{r4,r5,pc}
	mov r1,r4
	ldr r0,=AGB_PALETTE+0x100
	bl fs_palset
	mov r2,#REG_BASE
	ldrh r5,[r2,#REG_VCOUNT]
	ldr r0,[r4,#LP_FIRST]
	cmp r5,#160
	bhs 1f
	cmp r5,r0
	blo 2f
	sub r5,r5,r0			@in the middle of the lines with rows: this line's
	ldr r1,[r4,#LP_N]
	cmp r5,r1
	subhs r5,r1,#1
	ldr r3,[r4,#LP_SIZE]
	mul r1,r3,r5
	add r1,r1,r4
	add r1,r1,#LP_ROWS
	ldr r0,=AGB_PALETTE+0x100
	ldr r2,[r4,#LP_OFF]
	add r0,r0,r2
	mov r3,r3,lsr#3
	bl fs_palset2
	b 3f
1:	cmp r0,#1
	beq 3f
2:	subs r0,r0,#1			@to come: the interrupt on the line before the first
	cmp r5,r0
	beq 3f				@(that is now)
	mov r1,#0x28
	orr r1,r1,r0,lsl#8
	mov r2,#REG_BASE
	strh r1,[r2,#REG_DISPSTAT]
	ldrh r1,[r2,#REG_VCOUNT]	@Has that line begun since? Its interrupt does not come then
	cmp r1,r0
	ldmnefd sp!,{r4,r5,pc}
	mov r1,#0x08
	strh r1,[r2,#REG_DISPSTAT]
	mov r1,#4			@(or it has: fs_lpdma would be stopped by it)
	add r0,r2,#0x200
	strh r1,[r0,#2]
3:	bl fs_lpdma
	ldmfd sp!,{r4,r5,pc}

fs_vcount:	@VCOUNT interrupt (vbl_display): the line before the first row, or the last one's. r0-r3,r12 free
	mov r2,#REG_BASE
	ldrh r0,[r2,#REG_DM1CNT_H]
	tst r0,#0x8000
	beq fs_lpdma
	mov r0,#0
	strh r0,[r2,#REG_DM1CNT_H]
	strh r0,[r2,#REG_DM2CNT_H]
	mov r0,#0x08
	strh r0,[r2,#REG_DISPSTAT]
	bx lr

fs_lpdma:	@the DMAs from the next line's row on. Uses r0-r3,r12
	ldr r12,=FS_STATE
	ldr r12,[r12,#FS_SHOWB]
	str r4,[sp,#-4]!
	mov r2,#REG_BASE
	ldr r3,[r12,#LP_SIZE]
	ldr r4,[r12,#LP_FIRST]
	ldrh r0,[r2,#REG_VCOUNT]
	cmp r0,#160
	movhs r0,#0
	add r0,r0,#1
	subs r0,r0,r4			@the row
	movmi r0,#0
	ldr r1,[r12,#LP_N]
	cmp r0,r1			@past the last one: nothing to do
	bhs 9f
	mul r1,r3,r0
	add r1,r1,r12
	add r1,r1,#LP_ROWS
	str r1,[r2,#REG_DM1SAD]
	str r1,[r2,#REG_DM2SAD]
	ldr r0,=AGB_PALETTE+0x100
	ldr r1,[r12,#LP_OFF]
	add r0,r0,r1
	str r0,[r2,#REG_DM1SAD+4]
	add r0,r0,#0x40
	str r0,[r2,#REG_DM2SAD+4]
	mov r0,r3,lsr#2
	strh r0,[r2,#REG_DM1CNT_L]
	strh r0,[r2,#REG_DM2CNT_L]
	ldr r0,=0xA660			@HBlank, repeated, words, the destination from the start again
	strh r0,[r2,#REG_DM1CNT_H]
	ldr r1,=fs_prio			@tiles over sprites on screen: their copy too
	ldr r1,[r1]
	cmp r1,#0
	strneh r0,[r2,#REG_DM2CNT_H]
	ldr r1,[r12,#LP_N]		@stopped on the last row's line (loaded in the HBlank before it)
	add r1,r1,r4
	sub r1,r1,#1
	cmp r1,#159
	movhs r0,#0x08
	movlo r0,#0x28
	orrlo r0,r0,r1,lsl#8
	strh r0,[r2,#REG_DISPSTAT]
	ldrh r0,[r2,#REG_VCOUNT]	@(that line has begun: now)
	cmp r0,r1
	bne 9f
	mov r0,#0
	strh r0,[r2,#REG_DM1CNT_H]
	strh r0,[r2,#REG_DM2CNT_H]
9:	ldr r4,[sp],#4
	bx lr

fs_palset:	@8 CGB palettes at r1 to r0 and for tiles over sprites (64 bytes on). out: r1+=64. r2,r3,r12=?
	mov r3,#8
fs_palset2:	@r3 of them
1:	ldmia r1!,{r2,r12}
	str r2,[r0,#64]
	str r12,[r0,#68]
	stmia r0!,{r2,r12}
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
#if CARTSRAM
	ldr r0,=rom_preview		@Behind the ROM menu's list only (never for a game that was started):
	ldrb r0,[r0]			@while they run, at the start of a line. Stopped just as an HBlank
	cmp r0,#0			@starts them, the next frame's DMA0 can begin with the rest of that
	ldrneh r0,[r2,#REG_DM0CNT_H]	@line, and all its registers were a word off: the list was gone
	tstne r0,#0x8000		@from line 8 for a frame
	beq 1f
0:	ldrh r0,[r2,#REG_DISPSTAT]
	tst r0,#2
	beq 0b
0:	ldrh r0,[r2,#REG_DISPSTAT]
	tst r0,#2
	bne 0b
1:
#endif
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
	.if FS_COLDONE
	ldrne r1,=FF47_W		@(nor is BGP of any use to a GBC game. Sewing Machine Operation Software writes it in every VBlank)
	strne r1,[r0,#0x47*4]
	.endif
	ldr r1,=fs_newline
	ldr r0,=ff69_new
	str r1,[r0]
	ldmfd sp!,{r1,pc}

fs_iotbl_off:	@the I/O write handlers as normal. r0-r2=?
	stmfd sp!,{r3,r12,lr}
	mov r0,#1
	blx_long layout_mode
	ldmfd sp!,{r3,r12,lr}
	ldr r1,=cgbp_newline
	ldr r0,=ff69_new
	str r1,[r0]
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
	ldrne r2,=fs_hmark
	cmpne r1,r2
	ldreq r1,=FF55_W
	streq r1,[r0,#0x55*4]
	bx lr

fs_sgbdls:	@fs_dls in a Super Game Boy game (fs_sgbon copies it there): the line's sprites in FS_SEL (r3, r4 of them), the lowest priority first, to FS_DLS: 5 words each, as fs_sprsel
	@has them. For each entry of the OAM (r6) they are kept in SGB_SPRS, behind a word that says for what: the entry, with the sprites' height in bit 24 and bit 25 set (a GB sprite
	@has nothing in bits 0-3 of its attributes). r9 = LCDC. r0-r2,r4,r5,r7,r8,r11,lr = ?, r12 = the end
	ldr r12,3f
	ldr lr,4f
	and r7,r9,#4
	mov r7,r7,lsl#22
	orr r7,r7,#0x02000000
	mvn r8,#0
fs_sgbdl1:	subs r4,r4,#1
	.word 0x4A000000 + (((fs_dlsend - fs_dls - (. - fs_sgbdls) - 8) >> 2) & 0xFFFFFF)	@bmi fs_dlsend, there
	ldrb r11,[r3,r4,lsl#2]		@(its place * 4; X can be above it)
	ldr r0,[r6,r11]			@Y, X, tile, attributes
	add r11,r11,r11,lsl#2
	add r11,r11,lr
	ldr r1,[r11],#4
	bic r5,r0,#0x0F000000
	orr r5,r5,r7
	cmp r1,r5
	ldmeqia r11,{r0,r1,r2,r5}
	stmeqia r12!,{r0,r1,r2,r5,r8}
	beq fs_sgbdl1
	ldr pc,5f
3:	.word FS_DLS
4:	.word SGB_SPRS
5:	.word fs_sgbmiss
fs_sgbdlse:
fs_sgbmiss:	@fs_sgbdls: entry r0 is not there. r5 = its word, r11 = behind where that goes. As fs_sprsel
	mov r1,r0,lsl#16
	mov r1,r1,lsr#24
	sub r2,r1,#1
	cmp r2,#167			@(X 0 or 168+: not on the screen)
	ldrhs pc,=fs_dls+(fs_sgbdl1-fs_sgbdls)
	str r5,[r11,#-4]
	stmfd sp!,{r11,lr}
	mov r8,r0,lsr#24
	and r2,r1,#3
	bic r1,r1,#3
	orr r1,r1,r2,lsl#11
	tst r8,#0x20
	orrne r1,r1,#0x80000000
	tst r8,#0x80
	orrne r1,r1,#0x10000
	mov r2,r8,lsr#4
	and r2,r2,#1			@OBP0/OBP1
	bl fs_sgbcell
	orr r1,r1,r2,lsl#24
	add r2,r2,#0x30
	mov r2,r2,lsl#2
	orr r2,r2,r2,lsl#8
	orr r2,r2,r2,lsl#16
	mov r11,r0,lsl#8
	mov r11,r11,lsr#24		@tile
	and r0,r0,#0xFF
	sub r0,r0,#16			@its top line
	tst r9,#4
	bicne r11,r11,#1
	mov r11,r11,lsl#4
	tst r8,#0x40
	subeq r0,r11,r0,lsl#1
	addne r0,r11,r0,lsl#1
	beq 7f
	tst r9,#4
	addeq r0,r0,#2*7+1
	addne r0,r0,#2*15+1
7:	ldr r11,=XGB_VRAM
	add r0,r0,r11
	ldmfd sp!,{r11,lr}
	mvn r8,#0
	stmia r11,{r0,r1,r2,r5}
	stmia r12!,{r0,r1,r2,r5,r8}
	ldr pc,=fs_dls+(fs_sgbdl1-fs_sgbdls)
	.ltorg
fs_sgbcell:	@fs_sprsel, SGB: r2 = OBP0/OBP1 -> palette 2n/2n+1 of the cells the sprite is on (as lcd.s
	@sgb_attr_sprites), r5 = 0. If they have different ones r2 as it is and r5 = SGB_ATTRIBUTES: fs_sgbdraw.
	@r0 = the OAM entry, r9 = LCDC, r3 = FS_SEL, r4 = its place there. r11 = ?
	mov r5,#0
	ldr r11,=sgb_attr_used
	ldrb r11,[r11]
	cmp r11,#0
	bxeq lr
	ldrb r5,[r3,r4,lsl#2]		@It is asked for a sprite every time that another one begins or ends on a line. What it was the last time:
	ldr r11,=SGB_SPRC		@Y << 16, X << 24, 256 for 16 lines, and a palette, or 128: different ones (0: none in this frame)
	ldr r11,[r11,r5]
	mov r5,r0,lsl#16
	tst r9,#4
	orrne r5,r5,#0x100
	eor r5,r5,r11
	cmp r5,#0x100
	blo 2f
	stmfd sp!,{r0,r2-r4,r6-r8,lr}
	mov r6,r0,lsl#16
	mov r6,r6,lsr#24
	sub r6,r6,#8			@x, y
	and r4,r0,#0xFF
	sub r4,r4,#16
	tst r9,#4
	moveq r7,#7
	movne r7,#15
	ldr r8,=SGB_ATTRIBUTES
	ldr r0,=sc_cells
	mov lr,pc
	bx r0
	sub r0,r5,#1
	tst r0,r5
	mov r5,r4
	movne r5,#128
	ldmfd sp!,{r0,r2-r4,r6-r8}
	ldr r11,=SGB_SPRC
	ldrb lr,[r3,r4,lsl#2]
	add r11,r11,lr
	orr lr,r5,r0,lsl#16
	tst r9,#4
	orrne lr,lr,#0x100
	str lr,[r11]
	ldr lr,[sp],#4
2:	tst r5,#128
	addeq r2,r2,r5,lsl#1
	moveq r5,#0
	ldrne r5,=SGB_ATTRIBUTES
	bx lr
	.ltorg
fs_sgbdraw:	@fs_opl, a sprite on cells with different palettes, on every line (what it is asked for never is as on the last
	@one): its row as fs_sprdraw has it, with the number of the cell's palette in bits 3 and 4 of each pixel, onto the
	@line. The columns of cells start with a word. in: r0,r1,r3,r5 as there, r8 = SGB_ATTRIBUTES, r7, r10 kept
	adr r4,1f+1
	bx r4
	.thumb
	.align 2
1:	mov r9,r5
	lsr r4,r3,#3			@the cell of the first word: row * 20 + column
	lsl r2,r4,#2
	add r4,r2
	lsl r4,r4,#2
	add r4,r8
	lsl r2,r1,#24
	lsr r2,r2,#27
	add r4,r2
	sub r4,#1
	mov r12,r4
	lsl r3,r3,#1			@its row on this line
	lsr r2,r0,#1
	bcs 2f
	ldrh r2,[r0,r3]
	b 3f
2:	sub r0,r0,r3
	sub r0,#1
	ldrh r2,[r0]
3:	cmp r2,#0
	bne 4f
	ldr r0,=fs_sprdraw_8
	bx r0
4:	ldr r3,=fs_tab
	cmp r1,#0
	bpl 5f
	mov r4,#2048>>8
	lsl r4,r4,#8
	add r3,r4
5:	lsr r4,r2,#8
	lsl r4,r4,#3
	add r4,r3
	lsl r2,r2,#24
	lsr r2,r2,#21
	add r2,r3
	ldr r6,[r4,#4]
	ldr r4,[r4]
	ldr r3,[r2,#4]
	ldr r2,[r2]
	lsl r4,r4,#1
	orr r2,r4			@pixels 0-3
	lsl r6,r6,#1
	orr r3,r6			@pixels 4-7
	mov r6,#0
	lsl r4,r1,#19
	lsr r4,r4,#27
	beq 6f
	mov r0,#32
	sub r0,r4
	mov r6,r3
	lsr r6,r0
	lsl r3,r4
	mov r5,r2
	lsr r5,r0
	orr r3,r5
	lsl r2,r4
6:	mov r0,r12
	ldrb r5,[r0,#1]			@the palettes of the first cell and the next
	ldrb r0,[r0]
	lsr r4,r2,#1
	orr r4,r2
	and r4,r7			@1 for each pixel that is not 0
	mul r4,r0
	lsl r4,r4,#3
	orr r2,r4
	lsr r4,r1,#3			@(the first word is the cell's second half: the others are in the next)
	bcc 7f
	mov r0,r5
7:	lsr r4,r3,#1
	orr r4,r3
	and r4,r7
	mul r4,r0
	lsl r4,r4,#3
	orr r3,r4
	mov r11,r3
	lsr r4,r6,#1
	orr r4,r6
	and r4,r7
	mul r4,r5
	lsl r4,r4,#3
	orr r6,r4
	mov r5,r9
	mov r9,r6
	ldr r0,=FS_STATE+FS_DST
	ldr r6,[r0]
	lsl r0,r1,#24
	lsr r0,r0,#24
	add r6,r0
	sub r6,#8
	lsl r1,r1,#14
	lsr r1,r1,#30
	ldr r0,=fs_sprdraw_8
	mov lr,r0
	ldr r0,=fs_spr_put
	bx r0
	.align 2
	.ltorg
	.arm
fs_opl:	@fs_sprdraw, a sprite whose palette has other colours on some lines (r1 = its word 2, r10 = behind its place in
	@fs_dl), on the first line and where they change: r4 = what lcd.s' rows (opl_frame_end) say for this one: 0 its
	@own colours, $C0 + palette * 4 on, or 1 + the entry whose colours it has: those of its set (OPL_SLOT, opl_fsset). Out:
	@r5 = its colour base, kept in fs_dl. Test Drive Le Mans' instruments and car, Wacky Races' driver and numbers had one
	@set a frame here. r4,r11 = ?
	ldr r11,=SGB_ATTRIBUTES		@(Super Game Boy: fs_sgbcell)
	cmp r8,r11
	beq fs_sgbdraw
	str r4,[r10,#-4]
	cmp r4,#0
	bne 1f
	mov r5,r1,lsr#24
	and r5,r5,#7
	add r5,r5,#0x30
	mov r5,r5,lsl#2
	b 2f
1:	ldr r11,=opl_state+OPL_SLOT
	ldrb r5,[r11,r4]
	cmp r5,#0
	beq 3f
2:	orr r5,r5,r5,lsl#8
	orr r5,r5,r5,lsl#16
	str r5,[r10,#-12]
	bx lr
3:	stmfd sp!,{r0-r3,r6,r7,r10,r12,lr}
	ldr r12,=opl_state
	ldr globalptr,=GLOBAL_PTR_BASE	@(opl_conv reads _gammavalue: Chiki Chiki Machine Mou Race's driver, "POS")
	bl_long opl_fsset
	ldmfd sp!,{r0-r3,r6,r7,r10,r12,lr}
	b 2b
	.ltorg
fs_opl_patch:	@opl_frame_end, new rows: fs_sprsel makes its list anew, whose sprites ask them again. out: ne if the full
	@screen is not on. r0-r2 = ?
	str lr,[sp,#-4]!
	bl fs_hooked
	ldrne pc,[sp],#4
	ldr r1,=fs_dl
	mvn r0,#0
	str r0,[r1,#8]
	ldrb r2,[r12,#OPL_MASK]		@A palette has no row any more: what the bitmap has of its sprites in other
	ldr lr,[r1,#fs_dlmask-fs_dl]	@entries is drawn again, or keeps those colours (Dukes of Hazzard's map)
	str r2,[r1,#fs_dlmask-fs_dl]
	bics lr,lr,r2
	ldrne r1,=FS_PKTB
	strne r0,[r1]
	ldr_ r0,scanlinehook		@A frame being drawn by fs_burst, at its line 144: with it, not with the next one (Super
	ldr r1,=full_line_hook		@Battletank after a white picture: the enemies were still white in the first one)
	cmp r0,r1
	bne 1f
	ldr r2,=FS_STATE
	ldr r0,[r2,#FS_SYNC]
	cmp r0,#0
	bne 1f
	ldr r1,=fs_rate			@(automatic only: a fixed rate stays as it is. Moorhuhn 2 at 60 left out 28 of 300)
	ldrb r1,[r1]
	cmp r1,#0
	bne 1f
	ldr r1,=FS_PKTB
	ldr lr,[r1]
	str r0,[r1]
	ldr r0,[r2,#FS_OAMCHG]
	orr r0,r0,lr
	str r0,[r2,#FS_OAMCHG]
1:	cmp r0,r0			@(eq)
	ldr pc,[sp],#4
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
	mov r2,#REG_BASE		@per-line palettes stopped: no DMA, no HBlank or VCOUNT
	ldrb r4,[r2,#REG_IME]
	strb r2,[r2,#REG_IME]
	ldr r1,=WIN_STATE		@(no window seen: a vblank before the maps are converted made cells of the border's map (lcd.s bd_cells) from
	strb r2,[r1]			@the picture that is still in them, and they stayed if the game had no window then: Pop'n Music GB)
	strb r2,[r1,#2]
	strh r2,[r2,#REG_DM1CNT_H]	@interrupt until the normal display sets them up again
	strh r2,[r2,#REG_DM2CNT_H]
	ldrb r1,[r2,#REG_IE]
	bic r1,r1,#2
	strb r1,[r2,#REG_IE]
	mov r1,#0x18
	strh r1,[r2,#REG_DISPSTAT]
	add r0,r2,#0x200		@(nor one that waits already: fs_vcount would start them again)
	mov r1,#6
	strh r1,[r0,#2]
	ldr r0,=hblank_palette		@HBlank interrupt: the normal per-line palettes
	ldr r1,=hblankfptr
	str r0,[r1]
	strb r4,[r2,#REG_IME]
	bl fs_solid			@(over FS_STATE, so after the interrupts that use it)
	bl fs_iotbl_off			@the I/O write handlers as normal (bgp_reset below: FF69)
not_hooked:
	mov r0,#0
	strb_ r0,buffer_lastscanline	@(fs_wy)
	bl_long scrollx_entry		@(fs_e42, fs_e43: xyscroll as SCX and SCY are now)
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
	ldrb_ r0,sgbmode		@(the maps' attributes: sgb_linecells had its cells there)
	cmp r0,#0
	ldrne r0,=SGB_CELLS
	movne r1,#0
	movne r2,#0x800
	blne_long memset32
	bl_long sgb_attr_now
	bl_long render_dirty_tiles	@these destroy r10
	mov r4,#0			@(the rows in dirty_map_words)
	bl_long render_dirty_bg
	ldr r1,=bd_state		@(rows changed that bd_look has not seen)
	mov r0,#0
	str r0,[r1]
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
fs_hmark:	@FF55 written (r0), hack_slugfest only (full_enter): fs_w55, and noted. r1,r2 = ?
	stmfd sp!,{r3,r4,lr}
	bl fs_hnote
	ldmfd sp!,{r3,r4,lr}
	ldr pc,=fs_w55
fs_hnote:	@hack_slugfest: FF55 is written (an HDMA is started or stopped, or an ordinary DMA). During the lines: note the frame
	@(FS_HDF), and how many in a row before it had one (FS_HDR). r1-r4 = ?
	ldrb_ r1,scanline
	cmp r1,#144
	bxhs lr
	ldr r2,=FS_XSTATE
	ldrb_ r1,frame
	ldrb r3,[r2,#FS_HDF]
	ldrb r4,[r2,#FS_HDR]
	subs r3,r1,r3
	bxeq lr
	and r3,r3,#0xFF
	cmp r3,#1
	addeq r4,r4,#1
	movne r4,#0
	cmp r4,#255
	movhi r4,#255
	strb r1,[r2,#FS_HDF]
	strb r4,[r2,#FS_HDR]
	bx lr
fs_hnew:	@fs_oneset, hack_slugfest: automatic rate, about to draw at line 144, FF55 was written during the lines, and not in
	@each of the last frames too. The game is changing a screen over two or three frames, and this one is half done. Behind
	@real time it stayed for the four frames until the next one drawn: the boxes of its menus. So the next frame is drawn
	@in its place, or the one after that. r2 = ?, r4-r9 are fs_line144's
	cmp r1,#0
	ldreq r2,=fs_rate
	ldreqb r2,[r2]
	cmpeq r2,#0
	bne 1f
	ldr r2,=FS_XSTATE
	ldrb r4,[r2,#FS_HDF]
	ldrb r5,[r2,#FS_HDR]
	ldrb_ r6,frame
	cmp r4,r6
	bne 1f
	cmp r5,#2
	bhs 1f
	str r12,[r12,#FS_VCHG]		@(it draws all its lines)
	mov r3,#0x10			@(fs_line0: due)
	str r3,[r12,#FS_SKIPS]
	mov r3,#0
	bx lr
fs_oneset:	@fs_line144: r3 not 0: this frame is to be shown. It has one set of palettes, and the one on screen has them by the line:
	@after a frame put off (FS_NSHOW below 0: Roswell Conspiracies runs colours through its logo, writing in every 4th
	@frame: the old ones stayed for the three in between), or it wrote some, but the same as at line 0, or in the VBlank
	@only: the last step of a fade. Navy Seals fades its text in below its picture: it stayed grey for two seconds.
	@Operation C opens its title from the middle, and lacked its last lines. Not without any write (a game that is late:
	@Alone in the Dark, above). r2 = ?
	ldr r2,=game_flags
	ldrb r2,[r2]
	tst r2,#4			@(gamespecific.s hack_slugfest)
	bne fs_hnew
1:	ldr r2,[r12,#FS_NSHOW]
	cmp r2,#0
	orrlt r3,r3,#1
	bxlt lr
	cmp r2,#1
	bxls lr
	ldr r2,[r12,#FS_NREC]
	cmp r2,#1
	orrls r3,r3,#1
	bx lr
fs_col75:	@copy_gbc_palette_75, line 75 of any frame with no other one waiting: nor any in the lines so far (a sky, a status bar
	@or a gradient has set the first line's again by now)? Uses r0-r2
	.if FS_COLDONE
	ldr r1,=FS_STATE
	ldr r0,[r1,#FS_SNAPL]
	cmp r0,#0x100
	blo copy_gbc_palette_t
	str lr,[sp,#-4]!
	bl copy_gbc_palette_t
	ldr lr,[sp],#4
	ldr r1,=gbc_palette2
	b fs_coldone
	.endif
	b copy_gbc_palette_t
	.if FS_COLDONE
fs_colnote:	@fs_line0: r0 = the note of the frame drawn last: 1/256 of its rows' buffer's address, odd. 0 if its colours are not old ones
	@above and new ones below: if the last are the first line's again (the game puts them back itself, behind a part of the picture
	@with others: those are to stay), or if one has other values between, in four of the rows (a gradient, a picture with colours for
	@every line, whose game can leave a frame out: fs_line144, Alone in the Dark). Nor if the picture above can be one that the new
	@colours are not for: with another map, or another place in it, in the first line than now (Madden NFL 2001 has the last
	@scene's tiles there, in white, until it switches maps and sets the colours at line 70), or all of one colour while the game
	@writes tiles or maps. Uses r1. r2 is kept, r12 = FS_STATE
	stmfd sp!,{r3-r9,r11,lr}
	ldr r3,=FS_LREG			@(as it was drawn: LCDC, SCX, SCY)
	ldr r3,[r3]
	ldrb_ r4,lcdctrl
	eor r4,r4,r3
	tst r4,#0xFF
	bne 8f
	ldrb_ r4,scrollX
	sub r4,r4,r3,lsr#8
	add r4,r4,#8
	and r4,r4,#0xFF
	cmp r4,#16
	bhi 8f
	ldrb_ r4,scrollY
	sub r4,r4,r3,lsr#16
	add r4,r4,#8
	and r4,r4,#0xFF
	cmp r4,#16
	bhi 8f
	ldr r0,[r12,#FS_RECB]
	ldr r3,[r0]
	mov r5,#64
	cmp r3,r3,ror#16
	bne 2f
1:	subs r5,r5,#4
	ldrpl r4,[r0,r5]
	cmppl r4,r3
	beq 1b
	cmp r5,#0
	bge 2f
	ldr r1,=dirty_map_words		@(then DIRTY_TILE_BITS: written since fs_basecheck in line 0 of that frame)
	ldr r4,[r12,#FS_VCHG]
	ldr r3,[r1,#RECENT_TILENUM-dirty_map_words]
	mov r5,#28
1:	orr r4,r4,r3
	ldr r3,[r1],#4
	subs r5,r5,#1
	bpl 1b
	cmp r4,#0
	bne 8f
2:
	ldr r1,=gbc_palette
	mov r5,#64
1:	subs r5,r5,#4
	ldrpl r3,[r0,r5]
	ldrpl r4,[r1,r5]
	cmppl r3,r4
	beq 1b
	cmp r5,#0
	blt 8f
	ldr r3,[r0,#LP_OFF]
	add r1,r1,r3
	add r4,r0,r3
	ldr r5,[r0,#LP_SIZE]
	ldr r6,[r0,#LP_N]
	mov r7,#7			@the rows at 7/8, 5/8, 3/8 and 1/8 of them
4:	mul r8,r6,r7
	mov r8,r8,lsr#3
	mul r9,r8,r5
	add r9,r9,r0
	add r9,r9,#LP_ROWS
	sub r8,r5,#4
3:	ldr r3,[r9,r8]
	ldr r11,[r4,r8]
	ldr lr,[r1,r8]
	eor r11,r11,r3			@(a byte that is as in the first line or as at the end: 0 here or there)
	eor lr,lr,r3
	tst r11,lr
	bne 8f
	subs r8,r8,#4
	bpl 3b
	subs r7,r7,#2
	bpl 4b
	mov r0,r0,lsr#8
	orr r0,r0,#1
	b 9f
8:	mov r0,#0
9:	ldmfd sp!,{r3-r9,r11,pc}
fs_coldone:	@r1 = the 64 BG and 64 OBJ palette bytes of a frame that has none written in its lines, after the one that is noted
	@(FS_COLONCE): if that is on screen by now, all its lines and sprites get them in the next vblank (FS_NSHOW = 1: fs_lparm).
	@FS_PALS has what is on screen then. Uses r0-r2
	ldr r2,=FS_COLONCE
	ldrb r0,[r2]
	cmp r0,#0
	bxeq lr
	stmfd sp!,{r3,lr}
	ldr r3,=FS_STATE
	ldr lr,[r3,#FS_SHOWB]
	mov lr,lr,lsr#8
	orr lr,lr,#1
	and lr,lr,#0xFF
	cmp r0,lr
	ldreq r0,[r3,#FS_NSHOW]		@(0: a buffer that was on screen before, the frame is not there yet. Below 0: fs_line144 has put one off)
	bne 9f
	cmp r0,#2
	blt 9f
	mov r0,#0
	strb r0,[r2]
	ldrb_ r0,_gammavalue		@(not with a gamma, nor the Super Game Boy's)
	ldrb_ r2,sgbmode
	orrs r0,r0,r2
	bne 9f
	ldr r0,=FS_PALS
	mov r2,#128
	bl_long memcpy32
	mov r0,#1
	str r0,[r3,#FS_NSHOW]
	ldr r3,=opl_state		@Has a sprite palette other colours on some lines? Those are in palettes of their own (opl_fsset): they
	ldrb r0,[r3,#OPL_MASK]		@get the new ones of the sprite palette, too, or its sprites would stay a step behind. (Not waiting for
	cmp r0,#0			@the vblank: opl_frame_end makes these tables anew before that)
	ldrneb lr,[r3,#OPL_FSN]
	cmpne lr,#0xFF
	beq 9f
	stmfd sp!,{r4,r5}
1:	subs lr,lr,#1
	bmi 2f
	add r2,r3,lr
	ldrb r0,[r2,#OPL_SF]
	cmp r0,#0
	ldrneb r0,[r2,#OPL_SLOT+1]
	cmpne r0,#0
	beq 1b
	ldrb r1,[r2,#OPL_SP]
	ldr r2,=FS_PALS+64
	add r1,r2,r1,lsl#3
	ldmia r1,{r4,r5}
	mov r1,#AGB_PALETTE
	add r1,r1,r0,lsl#1
	stmia r1,{r4,r5}
	b 1b
2:	ldmfd sp!,{r4,r5}
9:	ldmfd sp!,{r3,pc}
fs_colvbl:	@fs_lparm in the vblank, FS_NSHOW = 1: FS_PALS for all lines, as fs_present puts them. r12 = FS_STATE, its r4, r5 and lr
	@on the stack
	mov r0,#0
	str r0,[r12,#FS_NSHOW]
	ldr r1,=FS_PALS
	ldr r0,=AGB_PALETTE+0x100
	mov r12,#12
1:	ldmia r1!,{r2-r5}
	stmia r0!,{r2-r5}
	subs r12,r12,#1
	cmp r12,#8			@(tiles over sprites: the BG's again)
	subeq r1,r1,#64
	cmp r12,#0
	bne 1b
	ldmfd sp!,{r4,r5,pc}
	.endif
	.ltorg
fs_firstlines:	@fs_line144: this frame has palettes of its own for some lines (FS_NREC), and the one on
	@screen has not, it is of one colour. It may be the one frame a game changed all its colours in, late, with the lines
	@above still in the old ones: behind real time it stayed for up to ten frames, the upper half white
	@(Madden NFL 2002's menu). So the next frame that can be drawn is. r2 = ?
	stmfd sp!,{r0,r1,r3}
	ldr r2,[r12,#FS_NREC]
	cmp r2,#1
	ldrhi r2,=FS_ONCE
	mvnhi r1,#0x80000000
	strhi r1,[r2]
	ldrhi r2,[r12,#FS_NSHOW]
	cmphi r2,#1
	bhi 2f
	ldr r2,[r12,#FS_NREC]
	cmp r2,#1
	bls 2f
	ldr r1,=FS_PALS			@all 32 BG colours on screen the same
	ldr r0,[r1]
	cmp r0,r0,ror#16
	mov r3,#15
1:	ldreq r2,[r1,#4]!
	cmpeq r2,r0
	bne 2f
	subs r3,r3,#1
	bne 0f
	ldr r2,=fs_rate			@(not the very next one, unless all are drawn: the frames drawn stay the even ones, or the odd.
	ldrb r2,[r2]			@Honmei Boy has the bar of its menu in the even ones only)
	cmp r2,#1
	movne r2,#FS_SKIP2+1
	moveq r2,#8
	ldr r1,[r12,#FS_SKIPS]
	cmp r1,#FS_SKIP2		@(this frame was one more: the next two, already)
	strne r2,[r12,#FS_SKIPS]
	mov r2,#0x3E
	ldr r1,=FS_ONCE
	str r2,[r1]
2:	ldmfd sp!,{r0,r1,r3}
	bx lr
0:	cmp r0,r0
	b 1b
	.ltorg
fs_idle69:	@FF69_W (ff69_new) in a frame that is not drawn: the first BG palette write for line r2. r0 = value,
	@lr: kept. The frame's first one keeps the palettes before it (FS_PAL1), at the next ones and at
	@line 144 they are looked at: other ones, and the next frame checked is drawn (FS_REGW)
	ldr r1,=cgbp_scan
	strb r2,[r1]
	ldr r12,=FS_STATE
	str r2,[r12,#FS_SNAPL]
	ldr r1,=FF69_W_write
	b 1f
fs_idle47:	@the same for BGP (fs_ff47). r12 = FS_STATE
	ldr r1,=FF47_W
1:	sub r2,r2,#1			@(line 0's and the VBlank's: fs_basecheck sees them)
	cmp r2,#143
	bxhs r1
	ldr r2,[r12,#FS_REGW]
	cmp r2,#0
	bne 3f
	ldr r2,[r12,#FS_IDLEP]
	cmp r2,#0
	bne 2f
	str r12,[r12,#FS_IDLEP]
	stmfd sp!,{r3-r6}
	ldr r2,=gbc_palette
	add r12,r12,#FS_PAL1
	.rept 4
	ldmia r2!,{r3-r6}
	stmia r12!,{r3-r6}
	.endr
	ldmfd sp!,{r3-r6}
	bx r1
2:	stmfd sp!,{r0,r1,lr}
	mov r1,r12
	bl fs_idlecmp
	ldmfd sp!,{r0,r1,lr}
	bx r1
3:	ldr r2,=FF47_W			@drawn it will be: nothing more to look at in this frame
	str r2,[r12,#FS_IDLEGO]
	ldr r2,=fs_newline
	ldr r12,=ff69_new
	str r2,[r12]
	bx r1

fs_idle144:	@line 144 of a frame that is not drawn (sgb_attr_bufferfinish): it wrote BG palettes during its
	@lines, so the next one checked is drawn (FS_REGW). fs_basecheck sees the palettes of line 0
	@and those of line 75: a sky's per-line palettes that began above that on a picture where
	@nothing else changes stayed out, the sky in one colour (Top Gun - Fire Storm's cockpit).
	@r0,r1 = ?
	ldr r1,=FS_STATE
	ldr r0,[r1,#FS_IDLEP]
	cmp r0,#0
	bxeq lr
	mov r0,#0
	str r0,[r1,#FS_IDLEP]
	ldr r0,[r1,#FS_REGW]
	cmp r0,#0
	bxne lr
fs_idlecmp:	@only if those writes changed a colour (FS_PAL1: before them). Mr. Driller and Sensible Soccer
	@write the same ones in every frame: noted again for nothing. r1 = FS_STATE. Uses r0
	stmfd sp!,{r2-r9}
	add r0,r1,#FS_PAL1
	ldr r2,=gbc_palette
	mov r3,#4
0:	ldmia r0!,{r4,r5}
	ldmia r2!,{r6-r9}
	cmp r4,r6
	cmpeq r5,r7
	ldmeqia r0!,{r4,r5}
	cmpeq r4,r8
	cmpeq r5,r9
	bne 1f
	subs r3,r3,#1
	bne 0b
	ldmfd sp!,{r2-r9}
	bx lr
1:	str r1,[r1,#FS_REGW]
	ldmfd sp!,{r2-r9}
	bx lr
	.ltorg
fs_maywait:	@fs_line0: a frame waits in the back buffer (r2 = FS_READY). Z set: the lines of this one can be noted meanwhile, for the
	@vblank has shown it by line 144. (That needs the back buffer, too. If it is not so, fs_waitshown waits.) r12 = FS_STATE,
	@r3 kept. Uses r0,r2
	cmp r2,#5
	bxne lr
	ldr r0,[r12,#FS_SYNC]
	cmp r0,#0
	bxne lr
	cmp r3,#0			@(or it is not behind real time: line 144 waits for the vblank anyway, newframe_vblank)
	bxeq lr
	mov r0,#REG_BASE
	ldrh r0,[r0,#REG_VCOUNT]
	rsbs r0,r0,#160
	addle r0,r0,#228		@so many lines to go
	ldr r2,=FS_LENF
	ldr r2,[r2]
fs_maywait_l:	cmp r2,r0
	bxlo lr
	cmp r0,r0
	bx lr
fs_samecol:	@a frame was drawn aside: Z set if its colours are those on screen. r12 = FS_STATE, kept. Uses r0-r6
	ldr r0,[r12,#FS_PALCHG]
	cmp r0,#0
	bxne lr
	ldr r0,=FS_ONECOL		@(Never if the BG's first palette is one colour on screen, and several here: whatever FS_PALS says, the
	ldr r0,[r0]			@screen can not stay black)
	cmp r0,#0
	beq 3f
	ldr r0,=gbc_palette2
	ldmia r0,{r1,r2}
	cmp r1,r2
	cmpeq r1,r1,ror#16
	bxne lr
3:
	ldr r0,[r12,#FS_NREC]		@(by the line)
	cmp r0,#1
	ldrls r0,[r12,#FS_NSHOW]
	.if FS_COLDONE
	cmpls r0,#0			@(1: FS_PALS is not there before the next vblank)
	.else
	cmpls r0,#1
	.endif
	bxhi lr
	ldr r0,=opl_state
	ldrb r0,[r0,#OPL_MASK]
	cmp r0,#0
	bxne lr
	ldr r0,=gbc_palette2		@(line 75 can have copied others than line 0 saw)
	ldr r1,[r0,#64]			@(all the same: fs_present, fs_objlate)
	ldr r2,[r0,#68]
	cmp r1,r1,ror#16
	cmpeq r1,r2
	beq 2f
	ldr r1,=FS_PALS
	mov r2,#16
1:	ldmia r0!,{r3,r4}
	ldmia r1!,{r5,r6}
	cmp r3,r5
	cmpeq r4,r6
	bxne lr
	subs r2,r2,#1
	bne 1b
	bx lr
2:	cmp r1,#0
	cmpeq r1,#1
	bx lr
fs_waitlist:	@fs_line0, a frame is noted from here on: the lines of the one that waits (those noted last) to FS_WAITM, and when this one
	@began. r12 = FS_STATE, kept. Uses r0-r6
	mov r0,#REG_BASE
	ldrh r0,[r0,#REG_VCOUNT]
	ldr r1,[r12,#FS_VBL]
	orr r0,r0,r1,lsl#8
	ldr r1,=FS_LEN0
	str r0,[r1]
	ldr r0,[r12,#FS_READY]
	cmp r0,#5
	bxne lr
	ldr r1,[r12,#FS_STAMP]
	ldr r2,=FS_LNEW+4
	ldr r3,=FS_WAITM
	mov r4,#144
1:	mov r5,#0
	mov r6,#1
2:	ldr r0,[r2],#8
	eor r0,r0,r1
	movs r0,r0,lsr#12
	orreq r5,r5,r6
	subs r4,r4,#1
	beq 3f
	movs r6,r6,lsl#1
	bne 2b
3:	str r5,[r3],#4
	cmp r4,#0
	bne 1b
	mov r2,#REG_BASE		@(the vblank can come meanwhile)
	mov r0,#0
	strb r0,[r2,#REG_IME]
	ldr r0,[r12,#FS_READY]
	cmp r0,#5
	moveq r0,#6
	streq r0,[r12,#FS_READY]
	mov r0,#1
	strb r0,[r2,#REG_IME]
	bx lr
fs_lenf:	@fs_burst_timed, r0 = now (as FS_LEN0): FS_LENF. Uses r1-r3
	ldr r2,=FS_LEN0
	ldr r1,[r2]
	and r3,r0,#0xFF
	subs r3,r3,#160
	addmi r3,r3,#228
	and r2,r1,#0xFF
	subs r2,r2,#160
	addmi r2,r2,#228
	sub r3,r3,r2
	mov r2,r0,lsr#8
	sub r2,r2,r1,lsr#8
	mov r1,#228
	mla r3,r2,r1,r3
	ldr r2,=FS_LENF
	ldr r1,[r2]
	cmp r1,r3			@(the fewer of the two: this one, until the next one is known)
	movhi r1,r3
	addls r1,r1,#4
	str r1,[r2]
	bx lr
fs_waitcopy:	@the frame that waits in the back buffer to the screen. r0 = FS_READY: 5: it was noted last, 6: FS_WAITM. Uses r0-r3,r12
	ldr r12,=FS_STATE
	mov r1,#0
	str r1,[r12,#FS_READY]
	str r1,[r12,#FS_STALE]
	cmp r0,#5
	ldreq pc,=fs_copyback
	stmfd sp!,{r4-r11}
	ldr r3,=FS_WAITM
	ldr r0,=FS_BK0+8
	ldr r1,=0x06000008
	mov r2,#0
1:	tst r2,#31
	ldreq r12,[r3],#4
	movs r12,r12,lsr#1
	bcc 2f
	.rept 5
	ldmia r0!,{r4-r11}
	stmia r1!,{r4-r11}
	.endr
	sub r0,r0,#160
	sub r1,r1,#160
2:	add r0,r0,#FS_BKROW
	add r1,r1,#FS_ROW
	add r2,r2,#1
	cmp r2,#FS_SPLIT
	ldreq r0,=FS_BK1+8
	cmp r2,#144
	bne 1b
	ldmfd sp!,{r4-r11}
	bx lr
fs_waitshown:	@fs_burst_timed: the frame before this one still waits in the back buffer. Until it is on screen: by its interrupt, or from
	@here if that is off (newframe_vblank). r12 = FS_STATE, kept. Uses r0-r3
	ldr r0,[r12,#FS_READY]
	cmp r0,#5
	bxlo lr
	mov r1,#REG_BASE
	ldrh r1,[r1,#REG_VCOUNT]
	sub r1,r1,#161
	cmp r1,#16
	bhs fs_waitshown
	stmfd sp!,{lr}
	bl fs_waitcopy
	ldr r12,=FS_STATE
	ldmfd sp!,{pc}
	.ltorg
fs_ontjudge:	@fs_burst_timed: this frame, drawn straight to the screen, would it have been torn? As fs_ontime, but by the time it took. r0: that
	@(1/1024 of a GBA line). [sp]: when it was begun (FS_VBL << 8, VCOUNT), 0: it waited for the display. [sp,#4]: FS_OAMCHG then.
	@Keeps r0, r1 and r3. r2: FS_ONT, or if that is 0 (fs_ontime did not look) what it would have been. Two frames in FS_ONTRISS: FS_ONTR
	@It takes 3,000 cycles, and a game that is just behind time gets further behind with that, until the display overtakes the drawing
	@(Titus the Fox): FS_ONTK
	stmfd sp!,{r0,r1,r3-r11,lr}	@(12)
	ldr r1,=fs_rate			@(automatic only, and not in fast mode: as fs_ontime)
	ldrb r1,[r1]
	cmp r1,#0
	ldmnefd sp!,{r0,r1,r3-r11,pc}
	ldr r1,=novblankwait
	ldrb r1,[r1]
	cmp r1,#1
	ldmeqfd sp!,{r0,r1,r3-r11,pc}
	ldr r11,[sp,#48]
	cmp r11,#0
	beq 1f
	and r11,r11,#0xFF
	subs r11,r11,#160
	addmi r11,r11,#228		@begun so many lines after the vblank,
	mov r10,r0,lsr#10		@and it took so many
	add r8,r11,r10
	cmp r8,#68
	ldmlofd sp!,{r0,r1,r3-r11,pc}	@done before the display was there
	ldr r4,=FS_ONTK
	ldr r3,[r4]
	mov r8,r3,lsl#16
	subs r8,r11,r8,lsr#24
	rsbmi r8,r8,#0
	mov r5,r3,lsl#4
	subs r5,r10,r5,lsr#20
	rsbmi r5,r5,#0
	add r8,r8,r5			@no line of it is further from where it was then, against the display
	and r5,r3,#0xFF
	cmp r8,r5
	bhs 1f
	subs r3,r3,#1<<28
	strhs r3,[r4]
	ldmhsfd sp!,{r0,r1,r3-r11,pc}
1:	ldr r1,=game_flags		@(hack_tornok)
	ldrb r1,[r1]
	tst r1,#0x20
	ldmnefd sp!,{r0,r1,r3-r11,pc}
	ldr r12,=FS_STATE
	ldr r1,[r12,#FS_STAMP]
	mov r1,r1,lsr#12		@this frame
	ldr r7,=FS_ONTR
	ldr r6,[r7]
	sub r5,r1,r6,lsr#12
	mov r5,r5,lsl#12		@r5: since the last one that would have been, << 12
	tst r6,#1			@(looked at, and it was not long ago: later is soon enough)
	beq 1f
	cmp r5,#(FS_ONTRUHE/4)<<12
	ldmlofd sp!,{r0,r1,r3-r11,pc}
1:	ldr r11,[sp,#48]
	cmp r11,#0
	beq 8f				@(it waited, else it would have been)
	mov r10,r0
	ldr r8,[sp,#52]
	sub sp,sp,#72			@the middle of every 8 lines, as fs_ontime counts them, or -1
	mov r9,sp
	str r2,[sp,#-4]!
	ldr r2,=FS_LNEW+4+2*8		@lines 2 and 6 of every 8
	ldr lr,=FS_LREG-FS_LNEW
	mov r4,#0
	mov r12,#18
1:	ldr r0,[r2],#4*8
	ldr r3,[r2],#4*8
	cmp r1,r0,lsr#12
	cmpne r1,r3,lsr#12
	add r3,r2,lr
	beq 3f				@noted
	mov r0,#0
	tst r8,#1
	beq 4f				@nothing drawn
	ldr r0,[r3,#-64]
	ldr r3,[r3,#-32]
	and r0,r0,#0xC00
	and r3,r3,#0xC00
	add r0,r0,r3
	add r3,r0,r0,lsl#2
	add r3,r3,r0,lsl#4
	movs r0,r3,lsr#8
	b 4f
3:	ldr r3,[r3,#-32]
	tst r3,#0xC00
	moveq r0,#180
	movne r0,#244
4:	cmp r0,#0
	mvneq r3,#0
	addne r3,r4,r0,lsr#1
	add r4,r4,r0
	str r3,[r9],#4
	mov r8,r8,lsr#1
	subs r12,r12,#1
	bne 1b
	ldr r2,[sp],#4
	cmp r2,#0
	addeq r2,r4,#304		@(FS_ONT)
	cmp r4,#480			@too little to know, or to see
	blo 7f
	mov r7,#255*1024		@how near one of them is to being seen a picture earlier or later (1/1024 of a GBA line)
	mov r8,r1
	mov r0,r10
	mov r1,r4
	swi 0x060000			@r0: how long 1/16 of a line that was counted took
	mov r1,r8
	and r11,r11,#0xFF
	subs r11,r11,#160
	addmi r11,r11,#228		@begun so many lines after the vblank
	mov r12,#(68+4)*1024		@the display is in the middle of the first 8
	sub r12,r12,r11,lsl#10
	mov r9,sp
	mov r3,#0			@drawn before the display is there
	mov r8,#0			@behind it, seen one picture later
	mov r10,#0			@and two
	mov r11,#18
1:	ldr r4,[r9],#4
	cmn r4,#1
	beq 2f
	mul lr,r4,r0
	subs lr,lr,r12
	addlt r3,r3,#1			@(signed: r12 is below 0 for lines that the display was past already)
	rsblt lr,lr,#0
	blt 5f
	subs r4,lr,#228*1024
	addlo r8,r8,#1
	addhs r10,r10,#1
	rsblo r4,r4,#0
	cmp r4,lr
	movlo lr,r4
5:	cmp lr,r7
	movlo r7,lr
2:	add r12,r12,#9088		@(8.9 GBA lines)
	subs r11,r11,#1
	bne 1b
	mov r0,#0
	cmp r3,#2
	addhs r0,r0,#1
	cmp r8,#2
	addhs r0,r0,#1
	cmp r10,#2
	addhs r0,r0,#1
	cmp r0,#2
	bhs 6f
	add sp,sp,#72
	ldmia sp,{r0}			@in one piece
	ldr r11,[sp,#48]
	and r11,r11,#0xFF
	subs r11,r11,#160
	addmi r11,r11,#228
	mov r7,r7,lsr#10
	subs r7,r7,#2			@(whole lines, all of them)
	movmi r7,#0
	orr r7,r7,r11,lsl#8
	mov r0,r0,lsr#10
	orr r7,r7,r0,lsl#16
	orr r7,r7,#7<<28
	ldr r4,=FS_ONTK
	str r7,[r4]
	ldmfd sp!,{r0,r1,r3-r11,pc}
7:	add sp,sp,#72
	ldmfd sp!,{r0,r1,r3-r11,pc}
6:	add sp,sp,#72
	mov r0,#0
	ldr r4,=FS_ONTK
	str r0,[r4]
	ldr r7,=FS_ONTR
8:	tst r6,#1			@torn: the second one within FS_ONTRISS, or fs_ontime looks already
	moveq r0,#FS_ONTRISS<<12
	movne r0,#FS_ONTRUHE<<12
	cmp r5,r0
	mov r1,r1,lsl#12
	orrlo r1,r1,#1
	str r1,[r7]
	ldmfd sp!,{r0,r1,r3-r11,pc}
	.ltorg
fs_ontime:	@fs_burst, begun now: does every picture of the display show the lines that are drawn as they were, all of them, or all new?
	@Z set: yes (or nobody sees it), from now on: it may have waited. Z clear: drawn aside, then. Every 8 lines count as much
	@as they take at least (304 for what a frame takes besides, 180 for 8 lines of BG, 64 more with sprites, 84 or 168 for 4
	@that only get their sprites again, with a copy of the BG in the back buffer or without: 1/16 of a GBA line each), times
	@FS_ONT + 4 and + 8, the most and the least that it took the last ones (64: as much as that). r5: how much later at the
	@most (1/1024 of a GBA line) a line is done than the display gets to it, begun as the vblank begins, r6: how much later
	@at the least it is begun. r12 = FS_STATE, kept. Uses r0-r8
	ldr r1,=FS_ONTHOLD
	mov r0,#0
	str r0,[r1]
	ldr r1,=FS_ONTR			@Only where frames are torn (fs_ontjudge): it takes them for longer than they are, to be safe, and a game
	ldr r1,[r1]			@that is just in time showed its frames less evenly (a third of the sports games: 2851 Tennis)
	movs r0,r1,lsl#30
	beq fs_ontprism
	bmi fs_ontime3			@(bit 1: fs_w463)
	ldr r0,[r12,#FS_STAMP]
	mov r0,r0,lsr#12
	sub r0,r0,r1,lsr#12
	mov r0,r0,lsl#12
	cmp r0,#FS_ONTRUHE<<12
	bhs fs_ontprism
fs_ontime_on:
	b fs_ontdark			@(ldr r0,[r12,#FS_STALE])
fs_ontime_on2:				@(white: the game's LCD was off)
	cmp r0,#0
	bne 8f
	ldr r0,=novblankwait		@(nor in fast mode)
	ldrb r0,[r0]
	cmp r0,#1
	beq 8f
	ldr r0,=fs_rate			@(automatic only: at a fixed rate every picture is wanted, torn or not)
	ldrb r0,[r0]
	cmp r0,#0
	bne 8f
	stmfd sp!,{r9,r11,lr}
	ldr r2,=FS_ONT
	ldr r9,[r2,#4]
	ldr r11,[r2,#8]
	add r9,r9,r9,lsr#4		@(no two take the same time)
	ldr r2,=FS_LNEW+4+2*8		@lines 2 and 6 of every 8
	ldr r1,[r12,#FS_STAMP]
	mov r1,r1,lsr#12
	ldr r8,[r12,#FS_OAMCHG]
	bic r8,r8,#0xFF000000
	bic r8,r8,#0x00FC0000
	orr r8,r8,#1<<18
	mov r4,#304
	mov r5,#0x80000000
	mvn r6,#0x80000000
	mov r7,#68*1024			@the display is at the first one
	ldr lr,=FS_LREG-FS_LNEW
1:	ldr r0,[r2],#4*8
	ldr r3,[r2],#4*8
	cmp r1,r0,lsr#12
	cmpne r1,r3,lsr#12
	add r3,r2,lr
	beq 3f				@noted
	tst r8,#1
	beq 2f				@nothing to draw
	ldr r0,[r3,#-64]
	ldr r3,[r3,#-32]
	and r0,r0,#0xC00
	and r3,r3,#0xC00
	adds r0,r0,r3
	beq 2f				@(no sprites there up to now)
	add r3,r0,r0,lsl#2
	add r3,r3,r0,lsl#4
	mov r3,r3,lsr#8			@* 84 >> 10
	b 4f
3:	ldr r3,[r3,#-32]
	tst r3,#0xC00
	moveq r3,#180
	movne r3,#244
4:	mul r0,r4,r11
	sub r0,r0,r7
	cmp r0,r6
	movlt r6,r0
	add r4,r4,r3
	mul r0,r4,r9
	sub r0,r0,r7
	cmp r0,r5
	movgt r5,r0
2:	add r7,r7,#9088			@(8.9 GBA lines)
	mov r8,r8,lsr#1
	cmp r8,#1
	bne 1b
	cmp r4,#304
	beq 7f				@(nothing, or too little to know)
	mov r0,#304			@(none of the 304 before the first line)
	mul r3,r0,r11
	sub r6,r6,r3
	sub r5,r5,#7936			@(the last one of the 8)
	add r5,r5,#4096			@(and 4 lines, an interrupt can come)
	ldr r2,=FS_ONT
	str r4,[r2]			@(fs_burst_timed measures it by that)
	cmp r4,#2464			@A page, the first one for a while: a new scene, and often new tiles with it. Longer
	blo 5f
	ldr r2,=FS_PAGESEEN
	ldr r0,[r2]
	str r1,[r2]
	sub r0,r1,r0
	cmp r0,#16
	addhi r5,r5,#60*1024
5:	mov r2,#REG_BASE
	ldrh r0,[r2,#REG_VCOUNT]
	subs r0,r0,#160
	addmi r0,r0,#228		@r0: now
	adds r3,r5,r0,lsl#10
	ble 7f				@all of them done before the display is there
	adds r6,r6,r0,lsl#10
	add lr,r9,r11			@(lr: the lines it takes as it is)
	mul lr,r4,lr
	mov lr,lr,lsr#11
	mov r8,#0
	mov r11,#0
	cmp r6,#0
	bge 1f				@behind it all the way?
	rsb r2,r6,#0			@Else those that it has not shown yet when they are drawn go to the back buffer, and to the screen
	cmp r0,#50			@as soon as it is past them (fs_backbeam): they take a tenth longer, and the copy as long as a
	movlo r2,r2,lsr#1		@fifth of a line. That is about half of what it would take to wait for it
	blo 2f
	mul r7,r4,r9			@Begun behind it, but faster (it takes 160 lines for a picture): then it does wait, fs_hold
	cmp r7,#170*1024
	bhs 10f
	mov r11,#1
	b 2f
10:	rsb r7,r0,#68			@Slower: ahead of it on the first few lines only, and then overtaken. It waits these up to 18 lines (a quarter
	mov r2,#REG_BASE		@of the tears were at the top of the picture: International Superstar Soccer), as in fs_burst: counted as the
11:	ldrh r0,[r2,#REG_VCOUNT]	@game's own time, and what the page takes from here on
	cmp r0,#160
	bhs 11b
	ldr r2,=FS_PAGE
	ldr r6,[r12,#FS_VBL]
	orr r0,r0,r6,lsl#8
	str r0,[r2,#FS_PAGEAT-FS_PAGE]
	ldr r0,[r2,#FS_PAGEW-FS_PAGE+4]
	add r0,r0,r7
	str r0,[r2,#FS_PAGEW-FS_PAGE+4]
	mov r0,#68
	mov r6,#0
	add r3,r5,#68*1024
1:	b fs_ontlast			@(cmp r3,#(228+32)*1024)
fs_ontlast2:
	bls 7f				@and done before it comes again (or some of the last lines too late: that costs the most, and is seen the least)
	mov r2,r6,lsl#1			@No: they are to be seen one picture later. r8: so many vblanks from now
2:	mul r7,r4,r9
	mov r7,r7,lsr#2
	movs r6,r6
	rsbpl r2,r6,#228*1024
	movpl r2,r2,lsr#1
	movpl r8,#1
	cmp r2,r7
	movlo r7,r2			@r7: what it costs. At most a quarter of the time
	cmphs r0,#50			@(and it would wait longer: all of them aside until the next picture)
	movhs r8,#1
	add r3,r3,r7
	cmp r8,#0
	bne 3f
	cmp r3,#228*1024
	bls 4f
	rsb r2,r6,#228*1024		@(the first lines are ahead of it, and the last ones too late for the next picture)
	mov r2,r2,lsr#1
	mul r7,r4,r9
	mov r7,r7,lsr#2
	cmp r2,r7
	movlo r7,r2
	mov r8,#1
3:	cmp r3,#456*1024
	bhi 7f				@(nearly two pictures long: torn)
4:	movs r7,r7,lsr#10		@in lines
	moveq r7,#1
	ldr r2,=idle_lines		@Can it afford that for every 2nd frame? The time since the last one drawn that the game did not need: what
	ldr r2,[r2]			@it waited, and what that one took. Else it falls behind real time, and shows every 4th (Konami
	ldr r3,=FS_ONTD			@Basketball, NBA 3 on 3, and with that there is time for it again): torn, then, but for some lines for
	ldr r3,[r3]			@every frame, up to those of FS_ONTMAX
	mov r0,r3,lsl#20
	add r2,r2,r0,lsr#20
	sub r0,r1,r3,lsr#12
	mov r0,r0,lsl#12
	movs r0,r0,lsr#12		@so many frames ago
	moveq r0,#1
	add r3,lr,r7
	mul r3,r0,r3
	cmp r3,r2,lsl#1
	bls 5f
	cmp r11,#0			@(for a picture that waits for the display only then: it costs much, and a busy game gets more
	bne 7f				@torn ones by it)
6:	ldr r3,[r12,#FS_VBL]		@too slow in any case, as fs_line0 counts that (8 frames behind)? Then one line for every frame. Else 4
	ldr_ r2,frame
	sub r3,r3,r2
	ldr r2,[r12,#FS_BASE]
	sub r3,r3,r2
	ldr r0,=game_flags		@(hack_torn4)
	ldrb r0,[r0]
	tst r0,#8
	moveq r0,r7,lsr#4
	movne r0,r7,lsr#2
	cmp r3,#6
	movgt r3,r7
	movle r3,r0
	ldr r0,=FS_ONTLEFT
	ldr r2,[r0]
	sub r2,r1,r2			@(r1: the frame)
	cmp r2,#FS_ONTMAX
	movhi r2,#FS_ONTMAX
	subs r2,r2,r3
	blo 7f
	sub r2,r1,r2
	str r2,[r0]
5:	ldr r3,=FS_PAGEW+4
	cmp r11,#0
	cmpne r8,#1
	movne r7,#0			@(fs_hold counts it)
	str r7,[r3]
	ldr r2,[r12,#FS_VBL]
	add r2,r2,r8
	ldr r3,=FS_ONTV
	str r2,[r3]
	mov r2,r11
	str r2,[r3,#FS_ONTHOLD-FS_ONTV]
	b 9f
fs_ontime_ja:
7:	ldmfd sp!,{r9,r11,lr}
fs_ontime_ja2:
8:	cmp r0,r0
	bx lr
fs_ontime_nein:
9:	ldmfd sp!,{r9,r11,lr}
	movs r0,#1
	bx lr
	.ltorg
	.pushsection .late,"ax",%progbits
	@Pokemon Prism only
fs_ontlast:	@Not more than 0 lines at the bottom may be late: its picture is overtaken there most often. r2,r7 = ?
	ldr r2,[globalptr,#0xD3*4]
	ldr r7,=_D3_prism
	cmp r2,r7
	moveq r2,#(228+0)*1024
	movne r2,#(228+32)*1024
	cmp r3,r2
	b fs_ontlast2
fs_ontprism:	@None torn lately: it is looked at all the same, its tears are single ones. r0,r1 = ?
	ldr r0,[globalptr,#0xD3*4]
	ldr r1,=_D3_prism
	cmp r0,r1
	beq fs_ontime_on
	b fs_ontime_ja2
fs_ontdark:	@A battle begins: all BG colours are black by now, and this frame's lines are of an empty map. Drawn aside, they came to the
	@screen before the colours: the empty map in its old colours for a frame. r0-r4 = ?
	mov r4,lr
	bl fs_dark
	mov lr,r4
	beq fs_ontime_ja2
	ldr r0,[r12,#FS_STALE]
	b fs_ontime_on2
fs_onedark:	@The same, drawn to the screen at once: the colours now, not at the next vblank. r0,r1,r3 = ?
	bl fs_dark
	ldreq pc,=fs_burst_pal9
	mov r1,#0
	b fs_behind_disp2
fs_dark:	@eq: Prism, lines to draw, and all new BG colours the same (not by the line). r0,r1,r3 = ?
	ldr r0,[globalptr,#0xD3*4]
	ldr r1,=_D3_prism
	cmp r0,r1
	bxne lr
	ldr r1,=FS_STATE
	ldr r0,[r1,#FS_NREC]
	ldr r3,[r1,#FS_ANY]
	cmp r3,#0
	moveq r0,#2			@(nothing to draw, a fade: as always)
	bics r0,r0,#1
	bxne lr
	ldr r1,=gbc_palette2
	ldr r0,[r1]
	cmp r0,r0,ror#16
	bxne lr
1:	ldr r3,[r1,#4]!
	cmp r3,r0
	bxne lr
	ldr r3,=gbc_palette2+60
	cmp r1,r3
	bne 1b
	bx lr
	.ltorg
	.popsection
fs_enter3:	@full_enter, Rugrats - Time Travelers only (gamespecific.s hack_rugrats): its FF46 and FF4B handlers, at the automatic rate. r0 =
	@io_write_tbl, r1,r2 = ?
	mov r2,#0x40
	strb r2,[r1]
	ldr r1,=FS_ONTR
	ldr r2,[r1]
	cmp r2,#2
	moveq r2,#0
	streq r2,[r1]
	ldr r1,=fs_rate
	ldrb r1,[r1]
	cmp r1,#0
	ldreq r1,=fs_w463
	streq r1,[r0,#0x46*4]
	ldreq r1,=fs_w4b3
	streq r1,[r0,#0x4B*4]
	bx lr
	.pushsection .text,1	@(behind all the rest, which stays where it was)
fs_enterx:	@full_enter, the games with bit 6 of game_flags. Rugrats - Time Travelers: above. With bit 7 (gamespecific.s hack_noblink) their
	@FF46 handler. r0 = io_write_tbl, r1 = game_flags, r2 = them: r1,r2 = ?
	tst r2,#0x80
	beq fs_enter3
	ldr_ r1,memmap_tbl+0
	ldrb r2,[r1,#0x134]
	cmp r2,#'Z'
	ldreq r1,=fs_w46z
	ldrne r1,=fs_w46n
	str r1,[r0,#0x46*4]
	bx lr
fs_w46n:	@FF46 written (r0): the search for sprites that blink (fsblink.c) is off. r1,r2,r12 = ?
	ldr r1,=BL_F
	mov r2,#0
	str r2,[r1,#BL_EACH]
	ldr pc,=fs_w46
fs_w46z:	@FF46 written (r0) in Zelda - Oracle of Seasons and Oracle of Ages: fsblink.c fs_blinkcovered, one time in 16. r1,r2,r12 = ?
	ldr_ r2,frame
	and r1,r2,#15
	cmp r1,#8
	ldrne pc,=fs_w46
	stmfd sp!,{r0,r3,lr}
	and r1,r0,#0xF0			@what it copies (as FF46_W)
	adr_ r12,memmap_tbl
	ldr r1,[r12,r1,lsr#2]
	add r0,r1,r0,lsl#8
	ldrb_ r1,gboamdirty		@and what is there (as fs_blinkkeep)
	tst r1,#0x80
	ldreq_ r1,gb_oam_buffer_writing
	ldrne_ r1,gb_oam_buffer_screen
	ldr r3,=BL_F+BL_NEW
	ldr r12,=fs_blinkcovered
	mov lr,pc
	bx r12
	ldmfd sp!,{r0,r3,lr}
	ldr pc,=fs_w46
	.ltorg
	.popsection
fs_ontime3:	@the same: all of it aside, and to the screen at the next vblank (not white, in fast mode, or when it is over and nobody has said so). It
	@has six or seven lines to draw in most frames, that costs little
	ldr r0,[r12,#FS_STALE]
	cmp r0,#0
	bne 1f
	ldr r0,=novblankwait
	ldrb r0,[r0]
	cmp r0,#1
	beq 1f
	ldr r2,=cgbp_state
	ldrh r2,[r2,#CP_THIRD]
	ldr r0,[r12,#FS_STAMP]
	rsb r2,r2,r0,lsr#12
	mov r2,r2,lsl#16
	cmp r2,#12<<16
	bhs 1f
	mov r0,#0
	ldr r2,=FS_PAGEW+4
	str r0,[r2]
	ldr r2,[r12,#FS_VBL]
	add r2,r2,#1
	ldr r3,=FS_ONTV
	str r2,[r3]
	movs r0,#1
	bx lr
1:	cmp r0,r0
	bx lr
fs_w4b3:	@FF4B written (r0) in Rugrats - Time Travelers, instead of fs_w4b, once in every VBlank before the sprite DMA: while only every 3rd
	@frame has a new picture (fs_w463) none is due but by that. r1,r2,r12 = ?
	ldr r1,=FS_ONTR
	ldr r1,[r1]
	cmp r1,#2
	ldrne pc,=fs_w4b
	ldrb_ r1,scanline
	cmp r1,#144
	ldrlo pc,=fs_w4b
	ldr_ r1,frame
	ldr r2,=cgbp_state
	ldrh r2,[r2,#CP_THIRD]
	sub r1,r1,r2
	movs r1,r1,lsl#16
	ldreq pc,=fs_w4b		@(the DMA has been in this VBlank already)
	cmp r1,#5<<16
	bhs 1f
	ldr r12,=FS_STATE
	ldr r1,[r12,#FS_SKIPS]
	cmp r1,#FS_SKIP2		@(the LCD was off: fs_line0)
	cmpne r1,#FS_SKIP2+1
	cmpne r1,#0
	movgt r1,#0
	strgt r1,[r12,#FS_SKIPS]
	ldr pc,=fs_w4b
1:	mov r1,#0			@no DMA for so long: over, as other games
	ldr r2,=FS_ONTR
	str r1,[r2]
	ldr r2,=game_flags
	mov r1,#0x40
	strb r1,[r2]
	ldr pc,=fs_w4b
fs_w463:	@FF46 written (r0) in Rugrats - Time Travelers, instead of fs_w46. In play that is once in 3 frames, in the VBlank before the game's next
	@picture (in a pause in every one), and it writes the tiles of the one after that while the 2nd of them is drawn. Every 4th frame drawn,
	@as other games that are behind, hit that one time in three: thrown away and the next one drawn with all its lines, or its lines
	@drawn as they start for 8 frames drawn, at ten times the time. The frame behind the DMA is whole and new, no other is drawn: 5 %
	@faster, with more of its pictures. Behind real time every 3rd picture is left out. r1,r2,r12 = ?
	ldrb_ r1,scanline
	cmp r1,#144
	ldrlo pc,=fs_w46
	stmfd sp!,{r0,r3}
	ldr_ r2,frame
	ldr r12,=cgbp_state
	ldrh r1,[r12,#CP_THIRD]
	strh r2,[r12,#CP_THIRD]
	sub r1,r2,r1
	movs r1,r1,lsl#16
	beq 9f				@(a second one in this VBlank)
	ldrb r0,[r12,#CP_THIRD-1]	@bits 0-2: so often it was 3 frames, up to 4: known. 7: below
	cmp r1,#3<<16
	bne 3f
	tst r0,#4
	bne 1f
	add r0,r0,#1
	strb r0,[r12,#CP_THIRD-1]
	tst r0,#4
	beq 9f
1:	ldr r1,=novblankwait		@(not in fast mode)
	ldrb r1,[r1]
	cmp r1,#1
	beq 4f
	ldr r1,=FS_ONTR			@always aside (fs_ontime3), which fs_ontjudge need not find out
	mov r3,#2
	str r3,[r1]
	ldr r1,=game_flags
	mov r3,#0x60
	strb r3,[r1]
2:	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_SKIPS]
	cmp r0,#0
	blt 9f
	cmp r0,#FS_SKIP2
	cmpne r0,#FS_SKIP2+1
	beq 9f				@(the LCD was off)
	add r2,r2,#1			@(the frame that begins now)
	ldr r1,[r12,#FS_STAMP]
	sub r1,r2,r1,lsr#12		@so long since the last one drawn
	cmp r1,#2
	blo 9f
	ldr r3,[r12,#FS_VBL]		@does it keep up (as fs_line0)?
	add r3,r3,#1
	sub r3,r3,r2
	ldr r0,[r12,#FS_BASE]
	sub r3,r3,r0
	ldr r2,=cgbp_state
	ldrb r0,[r2,#CP_THIRD-1]
	cmp r1,#5
	orrhs r0,r0,#0x80		@(the picture before was left out: this one and the next are not)
	bhs 7f
	cmp r3,#1
	ble 6f
	tst r0,#0x80
	beq 9f
	bic r0,r0,#0x80
7:	strb r0,[r2,#CP_THIRD-1]
6:	mov r0,#0x10			@due
	str r0,[r12,#FS_SKIPS]
9:	ldmfd sp!,{r0,r3}
	ldr pc,=fs_w46
3:	tst r0,#4			@not 3 frames
	moveq r0,#0
	streqb r0,[r12,#CP_THIRD-1]
	cmp r1,#1<<16			@1: a pause, as other games. 2 or 4: it was late, or caught up
	ldr r1,=FS_ONTR
	beq 4f
	ldr r0,[r1]
	cmp r0,#2
	beq 2b
	b 9b
4:	ldr r1,=FS_ONTR
	ldr r0,[r1]
	cmp r0,#2
	bne 9b
	mov r0,#0
	str r0,[r1]
	ldr r1,=game_flags
	mov r0,#0x40
	strb r0,[r1]
	b 9b
	.ltorg
fs_backbeam:	@fs_beam2, line r1 is to be drawn, up to r5 at the most, and it goes to the back buffer: until the display, in the picture after
	@vblank FS_ONTV, is past it. Then all of those there go to the screen, and the rest is drawn straight into it
	ldr r12,=FS_STATE
	ldr r0,=FS_ONTV
	ldr r0,[r0]
	ldr r2,[r12,#FS_VBL]
	sub r2,r2,r0
	mov r3,#REG_BASE
	ldrh r3,[r3,#REG_VCOUNT]
	subs r3,r3,#160
	addmi r3,r3,#228
	rsb r0,r2,r2,lsl#3		@* 228 = * 7 * 32 + * 4
	add r3,r3,r0,lsl#5
	add r3,r3,r2,lsl#2		@GBA lines since that vblank
	add r0,r1,r1,lsr#3
	add r0,r0,#68+2
	subs r0,r0,r3			@so many to go
	ble 1f
	mov r0,r0,lsr#2			@(a line takes less than 5)
	cmp r0,#2
	movlo r0,#2
	add r0,r0,r1
	cmp r5,r0
	movhi r5,r0
	b fs_backline
fs_backshow:
1:	stmfd sp!,{r1,r5-r11}
	ldr r3,[r12,#FS_STAMP]
	mov r3,r3,lsr#12
	ldr r0,=FS_BK0+8
	ldr r12,=0x06000008
	ldr r2,=FS_LNEW+4
	mov lr,#0
2:	cmp lr,r1
	bhs 4f
	ldr r4,[r2],#8
	cmp r3,r4,lsr#12
	bne 3f
	.rept 5
	ldmia r0!,{r4-r11}
	stmia r12!,{r4-r11}
	.endr
	sub r0,r0,#160
	sub r12,r12,#160
3:	add r0,r0,#FS_BKROW
	add r12,r12,#FS_ROW
	add lr,lr,#1
	cmp lr,#FS_SPLIT
	ldreq r0,=FS_BK1+8
	b 2b
4:	ldr r12,=FS_STATE
	mov r0,#0
	str r0,[r12,#FS_SYNC]
	ldr r2,=FS_ONT			@(fs_burst_timed: how many lines)
	ldr r0,[r2]
	bic r0,r0,#0x10000
	orr r0,r0,r1,lsl#20
	str r0,[r2]
	bl fs_samecol
	movne r0,#2			@its palettes at the next vblank
	strne r0,[r12,#FS_READY]
	ldmfd sp!,{r1,r5-r11}
	b fs_beam2
	.ltorg
fs_backline:	@fs_beam2, all of the frame is drawn aside: line r1, up to r5. Those noted (and those that stay as they are) as ever:
	@fs_head has them in the back buffer. A line that only gets its sprites again is noted now, for fs_copyback, and its BG
	@need not be drawn if there is one without sprites: there already (a copy, state 1), or in the bitmap (state 0)
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_OAMCHG]
	cmp r0,#0
	moveq r2,r5
	beq 9f
1:	add r2,r1,#1
	mov r3,r1,lsr#3
	mov r0,r0,lsr r3
	tst r0,#1
	beq 9f
	ldr r3,=FS_LNEW
	add r3,r3,r1,lsl#3
	ldr r0,[r3,#4]
	ldr r6,[r12,#FS_STAMP]
	eor r0,r0,r6
	movs r0,r0,lsr#12
	beq 9f
	ldr r0,=FS_LREG
	add r0,r0,r1,lsl#3
	ldmia r0,{r4,r8}
	and r7,r8,#0xC00		@r7: its state
	mov r8,r8,lsl#22
	mov r8,r8,lsr#22
	ldr r0,[r12,#FS_SNL]		@(its OAM: as in fs_burst_l)
	and r9,r0,#0xFF
	cmp r1,r9
	addhs r8,r8,#0x400
	mov r9,r0,lsr#8
	and r9,r9,#0xFF
	cmp r1,r9
	addhs r8,r8,#0x400
	cmp r1,r0,lsr#16
	addhs r8,r8,#0x400
	cmp r7,#0			@(no sprites on it, and none now: it stays)
	bne 2f
	tst r4,#4
	moveq r9,#8
	movne r9,#16
	mov r0,r8,lsr#10
	and r0,r0,#3
	orr r9,r9,r0,lsl#8
	ldr r0,[r12,#FS_SMH]
	cmp r0,r9
	bne 2f
	ldr r9,=FS_SMASK
	add r9,r9,r1,lsl#3
	ldmia r9,{r0,r9}
	orrs r0,r0,r9
	bne 2f
9:	ldr pc,=fs_burst_l
2:	str r4,[r12,#FS_RA]
	str r8,[r12,#FS_RB]
	orr r8,r8,r6
	stmia r3,{r4,r8}
	stmfd sp!,{r1,r5,r7}
	bl_long fs_head
	ldr r7,[sp,#8]
	cmp r7,#0x800
	bne 3f
	bl_long fs_bg
	b 5f
3:	ldr r0,[r12,#FS_RB]		@(the window's line counter as if drawn)
	tst r0,#0x100
	ldrne r0,[r12,#FS_WINLINE]
	addne r0,r0,#1
	strne r0,[r12,#FS_WINLINE]
	cmp r7,#0
	bne 5f
	ldr r0,[r12,#FS_DST]		@the BG from the bitmap
	rsb r1,r1,r1,lsl#4
	mov r1,r1,lsl#4
	add r1,r1,#0x06000000
	add r1,r1,#8
	.rept 5
	ldmia r1!,{r2-r9}
	stmia r0!,{r2-r9}
	.endr
5:	bl_long fs_sprsel
	stmfd sp!,{r0}
	cmp r0,#0
	movne r0,#2
	bl_long fs_setst
	ldmfd sp!,{r0}
	cmp r0,#0
	blne_long fs_sprdraw
	ldmfd sp!,{r1,r5,r7}
	add r1,r1,#1
	cmp r1,#144
	ldreq pc,=fs_burst_e
	ldr r0,=fs_beamptr
	ldr pc,[r0]
	.ltorg
fs_beam:	@fs_burst: line r1 is drawn next, into the bitmap on screen. Its BG comes first and its sprites
	@after that: if the display comes by between the two, sprites miss a line for a frame (Alone in
	@the Dark - The New Nightmare, once in 200-400 frames). So if it is about to, the line is drawn
	@aside (FS_ASIDE) and copied at once when done. Else r2 = the line before which it can not be
	@near, on to fs_burst_l. Uses r0,r2-r5,r12 (a line drawn: as fs_burst)
	mov r5,#144
fs_beam2:	@r5 = the line at which it looks again at the latest
	ldr r0,=FS_STATE		@(all of it aside: fs_burst)
	ldr r0,[r0,#FS_SYNC]
	cmp r0,#0
	bne fs_backbeam
	mov r0,#REG_BASE
	ldrh r0,[r0,#REG_VCOUNT]
	add r2,r1,r1,lsr#3		@(GBA line = line * 1.11)
	add r2,r2,#2
	cmp r0,#160
	addhs r2,r2,#228		@(VBlank: before the picture)
	subs r2,r2,r0			@r2: lines the display has to go, + 2
	bmi 2f
	ldr r3,=FS_ONTHOLD
	ldr r3,[r3]
	cmp r3,#0
	bne fs_hold
	subs r2,r2,#FS_BEAM+2
	bls fs_beamline
	mov r2,r2,lsr#2			@ahead of it: a line drawn takes less than 5 GBA lines
	b 3f
2:	add r3,r2,#228-FS_BEAM-2		@behind it: at most 1.11 lines nearer with each,
	rsb r2,r2,#0
	sub r2,r2,r2,lsr#3
	sub r2,r2,#1
	cmp r2,r3,lsr#2			@and in the next picture it comes from above
	movhi r2,r3,lsr#2
3:	add r2,r2,r1
	add r2,r2,#1
	cmp r2,r5
	movhi r2,r5
	ldr pc,=fs_burst_l
	.ltorg
fs_hold:	@fs_beam2: the lines drawn up to now are to be seen in the next picture only (fs_ontime), and this one is ahead of the
	@display, which is r2 lines before it, at r0: wait for it. Frisky Tom has only its sprites drawn, twice as fast as the
	@display gets on. Not for lines that stay as they are, as a status bar below the playfield: on to the next one to be
	@drawn. In the VBlank the picture is over
	cmp r0,#160
	bhs 5f
	stmfd sp!,{r0,r2,r5}
	ldr r12,=FS_STATE
	ldr r3,[r12,#FS_STAMP]
	mov r3,r3,lsr#12
	ldr r5,[r12,#FS_OAMCHG]
	ldr r4,=FS_LNEW+4
	add r4,r4,r1,lsl#3
	mov r2,r1
1:	ldr r0,[r4],#8
	cmp r3,r0,lsr#12		@noted
	beq 2f
	mov r0,r2,lsr#3
	mov r0,r5,lsr r0
	tst r0,#1			@or the sprites there are drawn again
	bne 2f
	add r2,r2,#1
	cmp r2,#144
	blo 1b
2:	mov r3,r2
	cmp r2,r1
	ldmfd sp!,{r0,r2,r5}
	beq 3f
	cmp r3,r5
	movls r2,r3
	movhi r2,r5
	ldr pc,=fs_burst_l
3:	add r2,r2,r0
	mov r4,r0
	ldr r3,=FS_ONTHOLD
	mov r0,#2
	str r0,[r3]
	mov r3,#REG_BASE
4:	ldrh r0,[r3,#REG_VCOUNT]
	cmp r0,#160
	bhs 6f
	cmp r0,r2
	bls 4b
6:	sub r0,r0,r4			@(the time is counted as the game's own, as that of idle_lines)
	ldr r3,=FS_PAGEW+4
	ldr r4,[r3]
	add r0,r0,r4
	str r0,[r3]
	b fs_beam2
5:	ldr r3,=FS_ONTHOLD
	mov r0,#0
	str r0,[r3]
	b fs_beam2
	.ltorg
fs_hsave:	@FF55 written (r0) while the lines of a frame are noted that fs_burst will draw at line 144 (fs_w55to,
	@fs_line0). The DMA is through by then, and the lines above it would show the new tiles too early: Bugs
	@Bunny & Lola Bunny - Carrot Crazy loads its figure's next pose in lines 120-140 of every 2nd frame, with
	@the sprites off by then: the figure was in pieces. So the tiles it overwrites are kept here, for
	@fs_hstart. Not those for the BG only, nor a map: its dirty bits have the next frames drawn line by line.
	@More than 16 DMAs or 1024 bytes in a frame: as before, for the next 32 frames. r1,r2 = ?
	and r1,r0,#0x7C			@(less than 5 tiles: no figure, and some games send many of these)
	cmp r1,#0
	ldreq pc,=FF55_W
	stmfd sp!,{r0,r3-r9,r11,r12,lr}
	ldrb_ r2,scanline
	cmp r2,#143
	bhs 9f
	tst cycles,#CYC_LCD_ENABLED
	beq 9f
	ldrb_ r1,dma_blocks_total	@(one is going on)
	cmp r1,#0
	bne 9f
	ldrb_ r1,dmamode		@(packets, as fs_pkttiles has them)
	cmp r1,#0
	bne 8f
	ldr_ r4,dma_src
	mov r4,r4,lsr#16		@dma_dest
	and r5,r0,#0x7F
	add r5,r5,#1
	tst r0,#0x80			@the line that shows it all first
	addne r6,r2,r5
	addeq r6,r2,#1
	cmp r6,#144			@(not through at line 144: fs_line144 sees that)
	bhs 9f
	mov r5,r5,lsl#4			@bytes
	add r3,r4,r5			@$8000-$8FFF, where sprites have their tiles. The others are the BG's: whole ones,
	cmp r3,#0x9000			@maybe a frame early
	bhi 9f
	subs r4,r4,#0x8000
	bmi 9f
	ldr r7,=FS_HS
	ldmia r7,{r1,r2,r3,lr}
	ldr r9,=FS_STATE
	ldr r9,[r9,#FS_STAMP]
	mov r9,r9,lsr#12
	cmp r9,lr
	blo 8f
	cmp r3,r9			@the first one in this frame
	movne r1,#0
	movne r2,#0
	add r3,r2,r5
	cmp r3,#FS_HSBYTES
	cmpls r1,#FS_HSMAX-1
	bhi 7f
	ldrb_ r8,vrambank
	add r4,r4,r8,lsl#13
	ldr r8,=XGB_VRAM
	add r4,r4,r8
	movs r8,r5,lsr#6		@Rows 2-5 of three tiles in it are as they are there already: the same tiles
	beq 2f				@once more (as this game sends them in every 2nd frame), most likely. Nothing
	mov r8,r8,lsl#4			@to keep
	ldr_ r0,dma_src
	mov r0,r0,lsl#16
	mov r12,r0,lsr#28
	add lr,globalptr,#memmap_tbl
	ldr lr,[lr,r12,lsl#2]
	add lr,lr,r0,lsr#16
	add lr,lr,#4
	add r11,r4,#4
	.rept 3
	ldr r0,[lr,r8]!
	ldr r12,[r11,r8]!
	cmp r0,r12
	ldreq r0,[lr,#4]
	ldreq r12,[r11,#4]
	cmpeq r0,r12
	bne 2f
	.endr
	b 9f
2:
	orr r6,r5,r6,lsl#16
	add r8,r7,r1,lsl#3
	str r4,[r8,#FS_HSE-FS_HS]!
	str r6,[r8,#4]
	add r1,r1,#1
	stmia r7,{r1,r3,r9}
	cmp r1,#1
	ldreq r6,=fs_hstart
	ldreq r8,=fs_beamptr
	streq r6,[r8]
	add r7,r7,r2
	add r7,r7,#FS_HSD-FS_HS
1:	ldmia r4!,{r0-r3,r6,r8,r9,lr}	@(16 bytes more at the end: no matter)
	stmia r7!,{r0-r3,r6,r8,r9,lr}
	subs r5,r5,#32
	bhi 1b
	b 9f
7:	add lr,r9,#32
	mvn r9,#0
	str r9,[r7,#8]			@(no frame: fs_hstart does nothing)
	str lr,[r7,#12]
8:	ldr r1,=FF55_W			@no more in this frame
	ldr r2,=fs_w55to
	str r1,[r2]
9:	ldmfd sp!,{r0,r3-r9,r11,r12,lr}
	ldr pc,=FF55_W
	.ltorg

fs_hstart:	@fs_beam for line r1 = 0 of a frame in which fs_hsave has kept tiles: they and the new ones change
	@places, those of the last DMA first. fs_hbeam has them change back before the line that shows them.
	@Uses r0,r2-r9,r11,r12,lr
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_STAMP]
	ldr r12,=FS_HS
	ldmia r12,{r2,r3,r4}
	cmp r4,r0,lsr#12
	bne 9f
	ldr r0,=fs_dmachg		@(what was there already: nothing to do)
	ldr r0,[r0]
	cmp r0,#0
	beq 9f
	add r4,r12,r3
	add r4,r4,#FS_HSD-FS_HS
	add r5,r12,r2,lsl#3
	add r5,r5,#FS_HSE-FS_HS
1:	ldmdb r5!,{r6,r7}
	mov r7,r7,lsl#16
	mov r7,r7,lsr#16
	sub r4,r4,r7
	bl fs_hswap
	subs r2,r2,#1
	bne 1b
	str r5,[r12,#16]
	str r4,[r12,#20]
	ldr r0,=fs_beamptr
	ldr r2,=fs_hbeam
	str r2,[r0]
fs_hbeam:	@fs_beam while tiles are still to change back
	ldr r12,=FS_HS
	ldr r2,[r12]
	add r3,r12,r2,lsl#3
	add r3,r3,#FS_HSE-FS_HS		@behind the last DMA
	ldr r5,[r12,#16]
	ldr r4,[r12,#20]
2:	cmp r5,r3
	beq 9f
	ldmia r5,{r6,r7}
	mov r0,r7,lsr#16
	cmp r0,r1
	bhi 3f
	mov r7,r7,lsl#16
	mov r7,r7,lsr#16
	bl fs_hswap
	add r4,r4,r7
	add r5,r5,#8
	b 2b
3:	str r5,[r12,#16]
	str r4,[r12,#20]
	mov r5,r0
	ldr r12,=FS_STATE		@(fs_burst_l has it there)
	b fs_beam2
9:	ldr r0,=fs_beamptr
	ldr r2,=fs_beam
	str r2,[r0]
	ldr r12,=FS_STATE
	b fs_beam
	.ltorg
fs_hswap:	@r7 bytes (16 a tile) at r6 and at r4 change places. Keeps r1-r7,r12
	stmfd sp!,{r1-r7,r12,lr}
1:	ldmia r6,{r0-r3}
	ldmia r4,{r8,r9,r11,r12}
	stmia r6!,{r8,r9,r11,r12}
	stmia r4!,{r0-r3}
	subs r7,r7,#16
	bne 1b
	ldmfd sp!,{r1-r7,r12,pc}
fs_beamline:	@the same line as in fs_burst's loop, but drawn aside
	stmfd sp!,{r1}
	ldr r12,=FS_STATE
	ldr r2,=FS_LNEW
	add r2,r2,r1,lsl#3
	ldmia r2,{r3,r4}
	ldr r0,[r12,#FS_STAMP]
	eor r0,r0,r4
	movs r0,r0,lsr#12
	bne 0f
	str r3,[r12,#FS_RA]
	str r4,[r12,#FS_RB]
	bl_long fs_head
	mov r0,#0
	bl fs_aside
	bl_long fs_bg
	bl_long fs_sprsel
	cmp r0,#0
	beq 8f
	mov r0,#2
	bl_long fs_setst
	bl_long fs_sprdraw
	b 8f
0:	mov r8,#1
	ldr r2,=FS_LREG
	add r2,r2,r1,lsl#3
	ldmia r2,{r3,r4}
	ldr r0,[r12,#FS_OAMCHG]
	cmp r0,#0
	beq 7f
	and r7,r4,#0xC00
	mov r4,r4,lsl#22
	mov r4,r4,lsr#22
	ldr r0,[r12,#FS_SNL]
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
	cmp r7,#0x800
	movne r8,#0
	cmp r7,#0
	bne 4f
	tst r3,#4
	moveq r5,#8
	movne r5,#16
	mov r0,r4,lsr#10
	and r0,r0,#3
	orr r5,r5,r0,lsl#8
	ldr r0,[r12,#FS_SMH]
	eor r0,r0,r5
	movs r5,r0,lsl#16
	bne 4f
	cmp r1,r0,lsr#16
	bhs 4f
	ldr r2,=FS_SMASK
	add r2,r2,r1,lsl#3
	ldmia r2,{r0,r2}
	orrs r0,r0,r2
	beq 7f
4:	ldr r0,[r12,#FS_OAMCHG]
	mov r2,r1,lsr#3
	mov r0,r0,lsr r2
	tst r0,#1
	beq 7f
	str r3,[r12,#FS_RA]
	str r4,[r12,#FS_RB]
	bl_long fs_head
	rsb r0,r8,#1
	bl fs_aside
	cmp r8,#0
	beq 5f
	stmfd sp!,{r7,r8}
	bl_long fs_bg
	ldmfd sp!,{r7,r8}
	b 6f
5:	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_RB]
	tst r0,#0x100
	ldrne r0,[r12,#FS_WINLINE]
	addne r0,r0,#1
	strne r0,[r12,#FS_WINLINE]
	cmp r7,#0x400
	moveq r0,#1
	bleq_long fs_bkline
6:	stmfd sp!,{r7,r8}
	bl_long fs_sprsel
	ldmfd sp!,{r7,r8}
	cmp r0,#0
	bleq_long fs_setst
	beq 8f
	ldr r12,=FS_STATE
	cmp r8,#0
	cmpeq r7,#0x400
	moveq r0,#1
	beq 3f
	mov r0,#0
	bl_long fs_bkline
	mov r0,#1
3:	stmfd sp!,{r0}
	bl_long fs_sprdraw
	ldmfd sp!,{r0}
	bl_long fs_setst
8:	bl fs_asideout
	ldr r12,=FS_STATE
	b 9f
7:	tst r4,#0x100
	ldrne r0,[r12,#FS_WINLINE]
	addne r0,r0,#1
	strne r0,[r12,#FS_WINLINE]
9:	ldmfd sp!,{r1}
	add r1,r1,#1
	cmp r1,#144
	ldrne r0,=fs_beamptr
	ldrne pc,[r0]
	ldr pc,=fs_burst_e
fs_aside:	@after fs_head: the line goes to FS_ASIDE. r0 nonzero: with what the bitmap has. Uses r0-r2,r12
	ldr r12,=FS_STATE
	ldr r1,[r12,#FS_DST]
	ldr r2,=FS_ASIDE+8
	str r2,[r12,#FS_DST]
	cmp r0,#0
	ldreq r1,[r12,#FS_N]		@(for fs_bg)
	bxeq lr
	b fs_aside40
fs_asideout:	@the line drawn aside into the bitmap, at once (400 cycles). Uses r0-r2,r12
	ldr r12,=FS_STATE
	ldr r0,[r12,#FS_N]
	rsb r2,r0,r0,lsl#4
	mov r2,r2,lsl#4
	add r2,r2,#0x06000000
	add r2,r2,#8
	ldr r1,=FS_ASIDE+8
fs_aside40:	@40 words from r1 to r2
	stmfd sp!,{r3-r10}
	.rept 5
	ldmia r1!,{r3-r10}
	stmia r2!,{r3-r10}
	.endr
	ldmfd sp!,{r3-r10}
	bx lr
	.ltorg
fs_behind_disp:	@fs_burst, the display is running: fs_behind. The vblank must not come between the look at VCOUNT and
	@FS_READY 2: its interrupt found nothing to do then, and the palettes came at the one after, a picture behind the lines
	@(Catz, whose frames end at line 158 to 160: its menu in the colours of the page before, for a frame). r2 = REG_BASE
	b fs_onedark			@(mov r1,#0)
fs_behind_disp2:
	strb r1,[r2,#REG_IME]
	ldrh r0,[r2,#REG_VCOUNT]
	sub r0,r0,#160
	cmp r0,#66
	ldrhs r12,=FS_STATE
	movhs r0,#2
	strhs r0,[r12,#FS_READY]
	mov r1,#1
	strb r1,[r2,#REG_IME]
	bhs fs_behind_wait
	ldr pc,=fs_burst_pal		@(it is here: now)
fs_behind:	@fs_burst, the game is behind real time and the GBA is in the middle of its picture:
	@the palettes at the next vblank (FS_READY 2). The lines are drawn into the bitmap on
	@screen, and the display passing through them shows the upper ones new and the rest old
	@for a frame. Seen where the first line to draw is far down: Pokemon Prism closes its
	@text box (lines 96-143) a frame behind, and a strip of the box stayed under the map:
	@its lines take about 3,300 cycles each, the display 1,369, so it catches up even from
	@the top of the screen. When the first line noted is in the lower two thirds (48 on),
	@the lines wait until the display is past it, and are done long before it comes again. (They waited for the
	@vblank.) A frame noted from further up (scrolling) waits 16 lines at most, else it is drawn at once as before.
	@r0-r3,r12=?
	ldr r12,=FS_STATE
	mov r0,#2
	str r0,[r12,#FS_READY]
	mov r2,#REG_BASE		@(late in the vblank: the display first, at line 0, else it shows the lines drawn before
0:	ldrh r0,[r2,#REG_VCOUNT]	@that in the old colours)
	cmp r0,#160
	bhs 0b
fs_behind_wait:
	ldr r0,=FS_ONT			@(not where fs_ontime has seen to it: nothing torn to come, or no time for it)
	ldr r0,[r0]
	cmp r0,#0
	bne 9f
	ldr r0,=oaml0_on		@not for Obi-Wan's Adventures (hack_obiwan): 5 % slower for nothing
	ldrb r0,[r0]
	tst r0,#0x10
	bne 9f
	ldr r0,=game_flags		@nor for some others (hack_nobehind), or for them at a fixed rate of 60 only
	ldrb r0,[r0]
	cmp r0,#0
	beq 5f
	ldr r1,=fs_rate
	ldrb r1,[r1]
	cmp r1,#1
	movne r0,r0,lsr#1
	tst r0,#1
	bne 9f
5:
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
1:	add r3,r1,r1,lsr#3		@(GBA line = line * 1.11)
	add r3,r3,#2
	cmp r1,#48
	movlo r1,#16
	movhs r1,#228
	mov r2,#REG_BASE
	ldrh r0,[r2,#REG_VCOUNT]
	cmp r0,#220			@(the end of the vblank: before the picture)
	subhs r0,r0,#228
	subs r0,r3,r0			@r0 lines to go
	ble 9f
	cmp r0,r1
	bgt 9f
	ldr r2,=FS_UNNOTED		@(from line 48 on, and none of those above was left out by fs_asdrawn: always)
	ldr r2,[r2]
	ldr r1,[r12,#FS_STAMP]
	eor r2,r2,r1
	movs r2,r2,lsr#12
	beq 3f
	mov r2,#REG_BASE
	cmp r3,#48+6+2
	bhs 2f
3:	str r3,[sp,#-4]!		@A line for every 2 frames, up to FS_BEHMAX/2 for once: a game that is behind all the
	ldr r2,=FS_BEHLEFT		@time can not wait in every frame. FS_BEHLEFT: the frame from which on they count
	ldr r1,[r12,#FS_STAMP]
	mov r1,r1,lsr#12
	ldr r3,[r2]
	sub r3,r1,r3
	cmp r3,#FS_BEHMAX
	movhi r3,#FS_BEHMAX
	subs r3,r3,r0,lsl#1
	subhs r3,r1,r3
	strhs r3,[r2]
	ldr r3,[sp],#4
	blo 9f
	mov r2,#REG_BASE
2:	ldrh r0,[r2,#REG_VCOUNT]
	cmp r0,#220
	subhs r0,r0,#228
	cmp r0,r3
	blt 2b
9:	ldr pc,=fs_burst_go
	.ltorg
	.popsection

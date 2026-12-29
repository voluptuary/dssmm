/* Modified in this repository; see Git history for details. */
#pragma once
#include "config.h"

//Must update cleanup_ewram if EWRAM equates are changed!


	VERSION_IN_ROM = 1
#ifndef _GBAMP_VERSION
#define _GBAMP_VERSION 0
#endif
	GBAMPVERSION = _GBAMP_VERSION

	#include "macro.h"

		@GBLL DEBUG
		@GBLL SAFETY
		@GBLL PROFILE
		@GBLL SPEEDHACKS_OLD
		@GBLL MOVIEPLAYER
		@GBLL RESIZABLE
		@GBLL RUMBLE
        @GBLL EZFLASH_DE_BUILD
		@GBLL SAVESTATES

		@GBLL SRAM_32

		@GBLL VISOLY

		@GBLL LITTLESOUNDDJ

 SRAM_32		= 0

 DEBUG		= 0
 PROFILE		= 0
@ SPEEDHACKS_OLD		= 0
// LITTLESOUNDDJ   = 0

// .if GBAMPVERSION
// MOVIEPLAYER		= 1
// RESIZABLE		= 1
// RUMBLE	= 0
// VISOLY = 0
// .else
// MOVIEPLAYER		= 0
// RESIZABLE		= 0
// RUMBLE	= 1
// VISOLY = 1
// .endif

 SAVESTATES	= 0


@BUILD		SETS "DEBUG"/"GBA"	(defined at cmdline)
@----------------------------------------------------------------------------

MAX_RECENT_TILES = 96  @if you change this, change RECENT_TILES as well!
RECENT_TILENUM_SIZE = 128

@ BG_CACHE_SIZE = 512


@statck starts at 0x03007700

 BORDER_PALETTE = 0x0600EF80	@formerly 0x06006F80



  

@VRAM areas:
@0x600 bytes at 06006200
@0x80 bytes at 06006f00
@0x400 bytes at 0600cc00
@0x4000 at 06014000
@0x300 at 06007D00-06008000

@SGB border areas coincide with the GBA areas reserved for them
 SNES_VRAM	= 0x0600C220 @one tile ahead, too bad if games don't write low tiles then high tiles, also overlaps with recent_tiles...
 SNES_MAP	= 0x0600E780 @overlaps with recent_tiles, map must be updated in reverse order
 RECENT_TILES	= 0x0600E200 @DIRTY_TILES-(MAX_RECENT_TILES*16)

 AGB_SGB_MAP		= 0x0600E800
 AGB_SGB_VRAM	= 0x0600C200

	@GBLA Next

 MEM_END	= 0x02040000

 Next = MEM_END

	.if MOVIEPLAYER
 FAT_MEM_END = MEM_END
 FAT_MEM_START = FAT_MEM_END-4096
 fatBuffer	= FAT_MEM_END-512
 fatWriteBuffer = fatBuffer
 globalBuffer    = fatBuffer-512
 lfnName			= globalBuffer-256
 SramName		= lfnName-256
 openFiles       = SramName-1200
 stateexist	= openFiles-36
 System	= stateexist-4
 PALMode = System-4
 rom_file = PALMode-4
 nocash	= rom_file-4
 rom_filesize = nocash-4

 Next = FAT_MEM_START
	.endif

	.if RESIZABLE
	.else
 XGB_SRAM	= Next-0x8000
 XGB_VRAM	= XGB_SRAM-0x4000
 GBC_EXRAM	= XGB_VRAM-0x6000
 Next = GBC_EXRAM
	.endif

@ INSTANT_PAGES	= 0x06004c00 @SGB_PACKET-1024		;formerly 0x0600CC00

 SGB_PALETTE	= Next-16*4

 Next = SGB_PALETTE

@ DIRTY_ROWS = Next-48
@ DIRTY_TILES = DIRTY_ROWS-768-4
@ RECENT_TILENUM	= DIRTY_TILES-(MAX_RECENT_TILES+2)*2

@ BG_CACHE	= RECENT_TILENUM-BG_CACHE_SIZE

@ Next	= RECENT_TILENUM

	.if RESIZABLE
	.else
 SGB_PALS	= Next-4096
 SGB_ATFS	= SGB_PALS-4096

 Next	= SGB_ATFS
	.endif

@The full screen, which needs neither of these two, keeps rows of palettes there for a CGB game that
@changes six or more a line, up into SGB_ATFS (fullscreen.s FS_ROWSE)
 BG0CNT_SCROLL_BUFF	= Next-144*24
 BG0CNT_SCROLL_BUFF2	= BG0CNT_SCROLL_BUFF-144*24

 Next	= BG0CNT_SCROLL_BUFF2

	.if RESIZABLE
	.else
 SGB_PACKET	= Next-112
 SGB_ATTRIBUTES = SGB_PACKET-360
 SGB_CELLS	= XGB_VRAM+0x3800	@full screen, a Super Game Boy game: the cells as of the last frame's end, 32 bytes a row (sgbattr.c sgb_linecells)
 SGB_RUNS	= SGB_CELLS+19*32	@and which rows are alike
 SGB_EDGES	= SGB_RUNS+64		@and where cells side by side differ
 SGB_SPRC	= SGB_EDGES+18*4	@and what fs_sgbcell found for each of the 40 sprites
 SGB_SPRS	= SGB_CELLS+0x390	@and fs_sprsel's sprites, 40 of them (there is room for 56) of 5 words (fs_sgbdls; sgb_linecells clears it)

 Next	= SGB_ATTRIBUTES
	.endif

 GBOAMBUFF1	= Next-160
 GBOAMBUFF2	= GBOAMBUFF1-160
 GBOAMBUFF3	= GBOAMBUFF2-160

 WINDOWBUFF	= GBOAMBUFF3-144*2
 DISPCNTBUFF	= WINDOWBUFF-144*2

 WINDOWBUFF2	= DISPCNTBUFF-144*2
 DISPCNTBUFF2	= WINDOWBUFF2-144*2

 Next	= DISPCNTBUFF2

@WXBUFF1	EQU DISPCNTBUFF-144
@YSCROLLBUFF1	EQU WXBUFF1-144
@XSCROLLBUFF1	EQU YSCROLLBUFF1-144
@LCDCBUFF1	EQU XSCROLLBUFF1-144
@WXBUFF2	EQU LCDCBUFF1-144
@YSCROLLBUFF2	EQU WXBUFF2-144
@XSCROLLBUFF2	EQU YSCROLLBUFF2-144
@LCDCBUFF2	EQU XSCROLLBUFF2-144


 @cheats switched on (cheats.c cheat_state_t): a count and 16 codes. Above both canaries: save code
 @that runs past the first one (a big state: cleanup_ewram rebuilds what is between them) leaves it
 CHEAT_STATE = Next - 72
 Next = CHEAT_STATE

 @the sample that pcm.c plays (pcm_state_t). Above both canaries too: its interrupt reads it at any time
 PCM_STATE = Next - 32
 Next = PCM_STATE
 SQ_STATE = Next - 8		@sound.s _FF14W_again: when channels 1 and 2 were started last ((frame << 8 | line) << 2, + how often). Anything may be there
 Next = SQ_STATE
 WIN_STATE = Next - 8		@lcd.s win_look: byte 0: a window from the middle of a line in this frame, byte 1: 1: BG2 is only the window's. Byte 2: 1: the last frame had one,
				@byte 3: the line in which a write met WY, + 1 (newmode_above), word 1: where the window was on the screen (lcd.s bd_look), even: not known
 Next = WIN_STATE
 HBL_STATE = Next - 16		@lcd.s hbl_state: the HBlank handler's pointers. Above both canaries: it writes them while save code packs into the
				@EWRAM below (they were in cgbp_state: autosave_pack's data had them in the middle)
 Next = HBL_STATE

 @what lies in the fast RAM for this game, and where its translated code is (layout.c, which declares these). Above both
 @canaries too: the program counter's banks go by it, also right behind a save
 LAYOUT_STATE = Next - 48
 layout_rec = LAYOUT_STATE
 layout_key = LAYOUT_STATE + 4
 layout_bild = LAYOUT_STATE + 8
 layout_rom = LAYOUT_STATE + 12
 pc_tbl = LAYOUT_STATE + 16
 code_bank0 = LAYOUT_STATE + 32	@4 words, one for every 4 KB
 layout_want = LAYOUT_STATE + 24
 layout_now = LAYOUT_STATE + 25
 layout_voll = LAYOUT_STATE + 26
 wp_show = LAYOUT_STATE + 27	@(lcd.s win_prio: BG2 only shows in the window in the frame on the screen)
 idle_lines = LAYOUT_STATE + 28	@GBA lines spent waiting for the VBlank (waitframe2) since the last page (fullscreen.s FS_PAGE)
 Next = LAYOUT_STATE

 @What the interrupts have of the OBJ palettes that the display changes by itself (lcd.s oph_state). Above both canaries too:
 @they write it at any time, also while a save is packed below, and would write into that
 OPH_HEAD = Next - 128
 Next = OPH_HEAD
 @Its lists, three for the lines 0-74 and three for the others, in the normal picture. A CGB game has no use for the SGB's
 @tables. (The full screen's FS_HS and FS_ROWSE are there too, FS_HS before the second three.) A Game Boy game has them so
 @many bytes behind that, in GBC_EXRAM, which only CGB games have
 OPH_GREY = 0x2000
 OPH_LISTA = SGB_PALS - 3*864
 OPH_LISTB = SGB_PALS + 4096 - 3*800

 @the palettes copied at line 75 while those of the frame before wait for the vblank (lcd.s copy_gbc_palette_75)
 ONT_STATE = Next - 4		@fullscreen.s fs_ontjudge: FS_ONTR
 Next = ONT_STATE
 PAL_NEXT = Next - 128
 Next = PAL_NEXT

 TEXTMEM = Next - 632
 Next = TEXTMEM

 ewram_canary_2 = Next - 4
 Next = ewram_canary_2

 DIRTY_TILE_BITS = Next - 48
 dirty_map_words = DIRTY_TILE_BITS - 64
 dirty_map_pending = dirty_map_words - 64	@the rows of a finished frame, for display_bg (lcd.s dirty_map_latch)
 Next = dirty_map_pending

 RECENT_TILENUM = Next - RECENT_TILENUM_SIZE @32 words
 Next = RECENT_TILENUM

@24 packets at 8 bytes per packet, 20 packets might be okay too...  (modify dma.c as well)
 vram_packets_incoming = Next - 192
 vram_packets_registered_bank0 = vram_packets_incoming - 192
 vram_packets_registered_bank1 = vram_packets_registered_bank0 - 192
 vram_packets_dirty = vram_packets_registered_bank1 - 196

 Next = vram_packets_dirty

 INSTANT_PAGES	= Next-1024
 CODE_PAGES	= INSTANT_PAGES-1024	@the same for code_tbl (map4567_ relies on the distance)
 Next = CODE_PAGES

 ewram_canary_1 = Next - 4
 Next = ewram_canary_1

@per-line palette and sprite state (lcd.s: bgp_state, cgbp_state, objl_state). Below the
@canary, where save code may run over it: only display data, cleared by bgp_reset
@(cleanup_ewram, GFX_reset).
 PERLINE_STATE_SIZE = 0x7C00
 perline_state = Next - PERLINE_STATE_SIZE
 Next = perline_state

@OBJ palettes changed during the lines (lcd.s opl_state). Save code may run over it: only display
@data, cleared by bgp_reset
 OPL_STATE_SIZE = 2468 + 16*19 + 16 + 16 + 768
 OPL_STATE = Next - OPL_STATE_SIZE
 Next = OPL_STATE

OBJL_ONE = 0	@1: a sprite that is moved on every line and has another number in every frame is tracked, too (lcd.s objl_first_W:
				@Spider-Man's thread. No picture of 2639 to 2642 was better for it, with four sets of keys)

@The full screen's OAMs after the 4th sprite DMA during a frame's lines and the ones behind it (fullscreen.s fs_oamx)
 FS_XMAX = 10
 FS_XSTATE = Next - 16 - FS_XMAX*160
 Next = FS_XSTATE

@GBC colour correction (lcd.s copy_gbc_palette): the CGB palettes last converted. Save code may
@run over it: cleanup_ewram marks it stale (colorcorrect = 1)
 COLOR_CACHE = Next - 128
 Next = COLOR_CACHE

@STAT polling loops seen (lcd.s FF41_R_look_at_top_3): 256 x 2 x {PC, handler} by (PC + PC>>8) & 255. Save code
@may run over it: cleanup_ewram and cpu_reset clear it (ff41_cache_clear)
 FF41_CACHE = Next - 4096
 Next = FF41_CACHE

@what quickhackfinder knows of the game's wait loops (speedhack.c quickhack_t). Save code may run
@over it: cleanup_ewram and cpu_reset take the hacks out and clear it (speedhack_reset)
 QUICKHACK_STATE = Next - 56
 Next = QUICKHACK_STATE

	.if SPEEDHACKS_OLD
 SPEEDHACK_FIND_JR_Z_BUF		= Next - 64
 SPEEDHACK_FIND_JR_NZ_BUF	= SPEEDHACK_FIND_JR_Z_BUF-64
 SPEEDHACK_FIND_JR_C_BUF		= SPEEDHACK_FIND_JR_NZ_BUF-64
 SPEEDHACK_FIND_JR_NC_BUF	= SPEEDHACK_FIND_JR_C_BUF-64
 Next	= SPEEDHACK_FIND_JR_NC_BUF
	.endif

@HBlank DMA: memmap_tbl for $4000 and $6000, and VBK, as it started (io.s start_hdma, DoDma_hdma)
 HDMA_ROMMAP = Next - 12
 Next = HDMA_ROMMAP

@what the auto save knows of the cart RAM packed last (sram.c autosave_t). Save code may run over it: cleanup_ewram
@makes it unknown
 AUTOSAVE_STATE = Next - 300
 AUTOSAVE_MENU = AUTOSAVE_STATE + 284	@(its byte menu)
 Next = AUTOSAVE_STATE

@The sprite bands (lcd.s oband_state): up to 80 sprites besides the 40 of the OAM, of the frame being drawn and of the
@one on screen. Save code may run over them: the first word is OPL_MAGIC while they are intact, as OPL_STATE's. Above
@GG_BANK: a state is unpacked from ewram_start + 64 KB on, and cleanup_ewram clears this while it is still there
 OBAND_STATE_SIZE = 4 + 24 + 2*80*4 + 84
 OBAND_STATE = Next - OBAND_STATE_SIZE
 Next = OBAND_STATE

@Game Genie codes in switched ROM banks (cheats.c gg_sync): 3 banks with the codes in them, where
@INSTANT_PAGES points for those banks. Save code may run over them: they are built again before
@the game goes on (cheat_stale, cheat_rebuild). Not more: a fourth would be in the save code's copy of the GBA's SRAM
@(64 KB from ewram_start), which it keeps while the game runs
 GG_BANK = Next - 3*16384
 Next = GG_BANK

@ _FF41_PC_4 = Next - 168
@ Next = _FF41_PC_4


@A packed state lies from ewram_start + 64 KB on until it is on the cart, after cleanup_ewram: what that clears must not
@be in it. No entry is longer than SAVE_START_64K (56 KB). ewram_start is behind .sbss: 0x0200021C, 0x0200022C in the batteryless build
	.if OBAND_STATE < 0x0200022C + 0x10000 + 0xE000
	.error "EWRAM: cleanup_ewram would clear a part of a packed state (savestate2): OBAND_STATE is too low"
	.endif

 END_OF_EXRAM = Next





 AGB_IRQVECT		= 0x3007FFC
 AGB_PALETTE		= 0x5000000
 AGB_VRAM		= 0x6000000
 AGB_OAM			= 0x7000000
 AGB_SRAM		= 0xE000000

 REG_BASE		= 0x4000000
 REG_DISPCNT		= 0x00
 REG_DISPSTAT	= 0x04
 REG_VCOUNT		= 0x06
 REG_BG0CNT		= 0x08
 REG_BG1CNT		= 0x0A
 REG_BG2CNT		= 0x0C
 REG_BG3CNT		= 0x0E
 REG_BG0HOFS		= 0x10
 REG_BG0VOFS		= 0x12
 REG_BG1HOFS		= 0x14
 REG_BG1VOFS		= 0x16
 REG_BG2HOFS		= 0x18
 REG_BG2VOFS		= 0x1A
 REG_BG3HOFS		= 0x1C
 REG_BG3VOFS		= 0x1E
 REG_WIN0H		= 0x40
 REG_WIN1H		= 0x42
 REG_WIN0V		= 0x44
 REG_WIN1V		= 0x46
 REG_WININ		= 0x48
 REG_WINOUT		= 0x4A
 REG_BLDMOD		= 0x50
 REG_BLDALPHA	= 0x52
 REG_BLDY		= 0x54
 REG_SG1CNT_L	= 0x60
 REG_SG1CNT_H	= 0x62
 REG_SG1CNT_X	= 0x64
 REG_SG2CNT_L	= 0x68
 REG_SG2CNT_H	= 0x6C
 REG_SG3CNT_L	= 0x70
 REG_SG3CNT_H	= 0x72
 REG_SG3CNT_X	= 0x74
 REG_SG4CNT_L	= 0x78
 REG_SG4CNT_H	= 0x7c
 REG_SGCNT_L		= 0x80
 REG_SGCNT_H		= 0x82
 REG_SGCNT_X		= 0x84
 REG_SGBIAS		= 0x88
 REG_SGWR0_L		= 0x90
 REG_FIFO_A_L	= 0xA0
 REG_FIFO_A_H	= 0xA2
 REG_FIFO_B_L	= 0xA4
 REG_FIFO_B_H	= 0xA6
 REG_DM0SAD		= 0xB0
 REG_DM0DAD		= 0xB4
 REG_DM0CNT_L	= 0xB8
 REG_DM0CNT_H	= 0xBA
 REG_DM1SAD		= 0xBC
 REG_DM1DAD		= 0xC0
 REG_DM1CNT_L	= 0xC4
 REG_DM1CNT_H	= 0xC6
 REG_DM2SAD		= 0xC8
 REG_DM2DAD		= 0xCC
 REG_DM2CNT_L	= 0xD0
 REG_DM2CNT_H	= 0xD2
 REG_DM3SAD		= 0xD4
 REG_DM3DAD		= 0xD8
 REG_DM3CNT_L	= 0xDC
 REG_DM3CNT_H	= 0xDE
 REG_TM0D		= 0x100
 REG_TM0CNT		= 0x102
 REG_IE			= 0x200
 REG_IME			= 0x208
 REG_IF			= 0x4000202
 REG_P1			= 0x4000130
 REG_P1CNT		= 0x132
 REG_WAITCNT		= 0x4000204

 REG_SIOMULTI0	= 0x20 @+100
 REG_SIOMULTI1	= 0x22 @+100
 REG_SIOMULTI2	= 0x24 @+100
 REG_SIOMULTI3	= 0x26 @+100
 REG_SIOCNT		= 0x28 @+100
 REG_SIOMLT_SEND	= 0x2a @+100
 REG_RCNT		= 0x34 @+100

		@r0,r1,r2=temp regs
 gb_flg		.req r3 @bit 31=N, Z=1 if bits 0-7=0
 gb_a		.req r4 @bits 0-15=0
 gb_bc		.req r5 @bits 0-15=0
 gb_de		.req r6 @bits 0-15=0
 gb_hl		.req r7 @bits 0-15=0
 cycles		.req r8
 gb_pc		.req r9
 globalptr	.req r10 @=wram_globals* ptr
 gb_optbl	.req r10
 gb_sp		.req r11
 addy		.req r12 @keep this at r12 (scratch for APCS)
		@r13=SP
		@r14=LR
		@r15=PC
@----------------------------------------------------------------------------

@everything in wram_globals* areas:

 start_map -19*4-16*4,globalptr	@gbz80.s
 _m_ code_tbl,16*4	@as memmap_tbl, but for the program counter, while translated code is there (gbz80mac.h pcsite, layout.c): a ROM bank can be a copy with marks
 _m_ speedhack_ram_address,4
 _m_ quickhackused,1
 _m_ quickhackcounter,1
 _m_ joy_read_count,1
 _m_ speedhack_mode,1
 _m_ speedhack_pc,4
@readmem_tbl
 _m_ readmem_tbl_begin,0
 _m_ readmem_tbl_end,16*4
 _m_ ,-4
 _m_ readmem_tbl_,0
 _m_ ,4
 _m_ opz,256*4
 _m_ writemem_tbl,16*4
 _m_ memmap_tbl,16*4
 _m_ cpuregs,8*4
 _m_ nr50,1 @NR50 as written (was gb_ime, not used)
 _m_ gb_ie,1
 _m_ gb_if,1
 _m_ oamdma_reg,1   @last value written to $FF46 (slot was gb_interrupt_lines, unused)
 _m_ rambank,1
 _m_ gbcmode,1
 _m_ sgbmode,1
 _m_ autosave_wait,1	@frames until the auto save packs cart RAM (timeout.s frame_work)

 _m_ dividereg,4
 _m_ timercounter,4
 _m_ timermodulo,1
 _m_ timerctrl,1
 _m_ stctrl,1
 _m_ sram_dirty,1	@sram_dirty_flag (sram.c): a 32KB game's cart RAM was written to since it was packed
 _m_ frame,4
 _m_ nexttimeout,4
 _m_ nexttimeout_alt,4
 _m_ scanlinehook,4
 _m_ lastbank,4
 _m_ cyclesperscanline,4
 _m_ timercyclesperscanline,4
 _m_ scanline_oam_position,4
@ .if PROFILE
@ _m_ profiler,4
@ .endif
 _m_ doubletimer_,1
 _m_ gbamode,1
 _m_ request_gb_type_,1
 _m_ novblankwait_,1

 .if RESIZABLE
 _m_ xgb_sram,4
 _m_ xgb_sramsize,4
 _m_ xgb_vram,4
 _m_ xgb_vramsize,4
 _m_ gbc_exram,4
 _m_ gbc_exramsize,4
 _m_ end_of_exram,4
 _m_ xgb_vram_1800,4
 _m_ xgb_vram_1C00,4
 _m_ sgb_pals,4
 _m_ sgb_atfs,4
 _m_ sgb_packet,4
 _m_ sgb_attributes,4
 _m_ ,12 @padding
 .endif
@#6 word (of 8)
			@lcd.s (wram_globals1)
 _m_ fpsvalue,4
 _m_ AGBjoypad,4
 _m_ XGBjoypad,4

 _m_ lcdctrl,1
 _m_ lcdstat_save,1
 _m_ scrollX,1
 _m_ scrollY,1

 _m_ scanline,1
 _m_ lcdyc,1
 _m_ dma_blocks_total,1

 _m_ bgpalette,1

 _m_ ob0palette,1
 _m_ ob1palette,1
 _m_ windowX,1
 _m_ windowY,1

 _m_ BCPS_index,1
 _m_ doublespeed,1
 _m_ OCPS_index,1
 _m_ vrambank,1

 _m_ dma_src,2
 _m_ dma_dest,2
 _m_ dirty_tile_bits,4
 _m_ gb_oam_buffer_alt,4
@ _m_ dirty_tiles,4
@ _m_ dirty_rows,4

	_m_ bigbuffer,4
		_m_ bg01cnt,4
		_m_ bg23cnt,4
	_m_ xyscroll,4
	_m_ xyscroll2,4
	_m_ dispcntdata,4
		_m_ windata,4
	_m_ dispcntaddr,4
	_m_ windowyscroll,4
	_m_ buffer_lastscanline,4
 wy_met = buffer_lastscanline+1	@a line of this frame met WY with the window on (lcd.s entermode1_n)
 fs_wyline = buffer_lastscanline+2	@full screen: the line of the last LCDC, WX or WY write (fullscreen.s fs_wy)

 _m_ lcdctrl0midframe,1
 _m_ lcdctrl0frame,1
 _m_ rendermode,1
 _m_ _ui_border_visible,1

 _m_ _sgb_palette_number,1
 _m_ _gammavalue,1
 _m_ _darkness,1

 _m_ dma_blocks_remaining,1

 _m_ ui_border_cnt_bic,4
 _m_ ui_border_cnt_orr,4
 _m_ ui_border_scroll2,4
 _m_ ui_border_scroll3,4
 _m_ _ui_x,4
 _m_ _ui_y,4
 _m_ _ui_border_request,4
 _m_ _ui_border_screen,4
 _m_ _ui_border_buffer,4

 _m_ dispcntbase,4
 _m_ dispcntbase2,4
 _m_ bigbufferbase,4
 _m_ bigbufferbase2,4

 _m_ gboamdirty,1
 _m_ consume_dirty,1
 _m_ consume_buffer,1
 _m_ vblank_happened,1

 _m_ gb_oam_buffer_screen,4
 _m_ gb_oam_buffer_writing,4

 _m_ _palettebank,4

@ _m_ bg_cache_cursor,4
@ _m_ bg_cache_base,4
@ _m_ bg_cache_limit,4
@ _m_ bg_cache_full,1
@ _m_ bg_cache_updateok,1
@	_m_ lcdhack,1
@	_m_ dmamode,1

 _m_ sound_shadow,9
 _m_ phase_pass1,1	@gamespecific.s phase_apply1, phase_apply2: M-cycles of a pass of the hacks' wait loops (hack_phase),
 _m_ phase_pass2,1	@0: a delay loop
 _m_ hdma_kind,1	@bits 0-1: io.s start_hdma: 2 as dmamode 2, 1 hack_snaphdma, else 0. Bit 2: hack_winlook. Bit 3: hack_noasdrawn. Bit 4: hack_above. Bit 5: hack_bandline. Bit 6: hack_nowait. Bit 7: hack_spriteline
 _m_ map_off,1		@display_bg's map rows: 0 dirty_map_words, 64 dirty_map_pending (lcd.s dirty_map_latch)
 _m_ bg_cache_updateok,1
	_m_ lcdhack,1
	_m_ dmamode,1


@VRAM_name0_ptr # 4

			@cart.s (wram_globals2)
 _m_ bank0,4
 _m_ bank1,4
 _m_ srambank,4
 _m_ mapperdata,32
 _m_ sramwptr,4

 _m_ biosbase,4
 _m_ rombase,4
 _m_ romnumber,4
 _m_ emuflags,4  @NOT ACTUALLY USED!

 _m_ rommask,4
 _m_ rammask,4

 _m_ cartflags,1
 _m_ sramsize,1
 _m_ map_pending,1	@dirty_map_pending may hold rows (lcd.s dirty_map_latch)
 _m_ shown_now,1	@the GBA's picture that begins now is this frame (lcd.s dirty_map_latch, newframe_shown)
			@io.s (wram_globals3)
 _m_ joy0state,1
 _m_ joy1state,1
 _m_ joy2state,1
 _m_ joy3state,1
 _m_ joy0serial,1
 _m_ serialdata,1	@SB ($FF01), zeroed with joy0serial by IO_reset
 _m_ palwait,1	@fs_palwait (late.s): how many vblanks full screen has waited for the colours, zeroed there, too
	_m_ ,1

			@sgb.s (wram_globals4)
 _m_ packetcursor,4
 _m_ packetbitcursor,4
 _m_ packetstate,1
 _m_ player_turn,1
 _m_ player_mask,1
 _m_ sgb_mask,1

 _m_ update_border_palette,1
 _m_ autoborder,1
 _m_ autoborderstate,1
 _m_ borderpartsadded,1
 _m_ sgb_hack_frame,4
 _m_ auto_border_reboot_frame,4
 _m_ lineslow,1
 _m_ hblank_inline,1	@scanline+1 of the last HBlank STAT raised at its HBlank (stat_line_irq)
 _m_ autoborder_wait,1	@auto border dry run of a listed game (loadcart): 0 = 255 frames, n = n*8 frames, 255 = until the border is complete
 _m_ satoru_border,1	@bit 0: menu switch Satoru border, bit 1: it is shown (satoruborder.c), bits 3-6: menu design (ui.c), bits 2, 7: quick save, quick load keys on (ui.h)

			@gbz80.s (wram_globals5)
 _m_ fiveminutes_,4
   _m_ sleeptime_,4
    _m_ dontstop_,1
	 _m_ hackflags,1
	 _m_ hackflags2,1
 _m_ sram_used,1	@sram_used_frame (sram.c): the frame in which the game enabled or disabled its cart RAM last
			@lcd.s (wram_globals6)
 _m_ FF41_R_function,4
 _m_ FF41_R_vblank_function,4
 _m_ vram_packet_dest,4
 _m_ vram_packet_source,4

 _m_ FF41_PC,4
 _m_ FF41_handler,4
 _m_ FF41_PC_2,4
 _m_ FF41_handler_2,4
 _m_ speedhack_pc2,4	@(were FF41_PC_3, FF41_handler_3)
 _m_ irq_pc,4
 _m_ FF41_PC_4,4		@the third LY polling place (lcd.s FF44_analyze_code)
 _m_ FF41_handler_4,4
 _m_ lcd_fresh,4		@$80: the LCD was turned on, the screen white, in the frame being recorded: not shown. The bits above: white_palette
				@(lcd.s FF40_W_onoff, newframe_vblank; was FF41_PC_5)
 _m_ speedhack_uses2,4
 _m_ speedhack_pattern2,4
 _m_ reti_late,4	@gb_pc after a RETI that ran past a line's end, else 0 (gbz80.s _D9, timeout.s line144)
 
 _m_ FF44_PC,4
 _m_ FF44_handler,4
 _m_ FF44_PC_2,4
 _m_ FF44_handler_2,4
 _m_ pr_from,4		@lcd.s _02h: the runs of palette writes met last, four of them: from its first ld a,(hl+)
 _m_ pr_to,4		@to its end (ROM addresses only; 0 = none)
 _m_ pr_more,24		@(the other three)
 _m_ pr_flags,1		@bank 0 has such a run of a line's colours with bit 0: ld (de),a, bit 1: ld (c),a, bit 2: ld (bc),a (gamespecific.s hack_palruns)
 _m_ pr_age,1		@frames (d1h_put's) since _02h did a run at once (0-63), or since its handlers went out (193-255)
 _m_ sram_toggled,1	@sram_toggled_frame (sram.c): the same, only if that changed anything
 _m_ ,1
 _m_ hack_vec1,4	@gamespecific.s delay_apply1 and delay_apply2: where gbz80.s speedhack_check goes for a delay loop
 _m_ hack_vec2,4	@(its speedhack_b1, speedhack_b2 load PC from here then)
 _m_ pr_credit,4	@what _02h's runs done at once have gained over the writes that went there for nothing (lcd.s pr_in).
			@(These 48 bytes from pr_from on keep xgb_ram/xgb_hram's offsets valid immediates)

			@gbz80.s (wram_globals7)
	_m_ xgb_ram,0x2000
 _m_ xgb_hram,0x80

 

@----------------------------------------------------------------------------
@IRQ_VECTOR EQU 0xfffe ; IRQ/BRK interrupt vector address
@RES_VECTOR EQU 0xfffc ; RESET interrupt vector address
@NMI_VECTOR EQU 0xfffa ; NMI interrupt vector address
@-----------------------------------------------------------cartflags
 MBC_RAM		= 0x01 @ram in cart
 MBC_SAV		= 0x02 @battery in cart
 MBC_TIM		= 0x04 @timer in cart
 MBC_RUM		= 0x08 @rumble in cart
 MBC_TIL		= 0x10 @tilt in cart (MBC7: the D-pad tilts, refreshNESjoypads)

@-----------------------------------------------------------hackflags
 USEPPUHACK	= 1	@use $2002 hack
 CPUHACK	= 2	@don't use JMP hack
@?		EQU 16
@FOLLOWMEM       EQU 32  ;0=follow sprite, 1=follow mem

				@bits 8-5=scale type

				@bits 16-31=sprite follow val

@----------------------------------------------------------------------------
 CYC_SHIFT		= 4
 CYCLE			= 1<<CYC_SHIFT @one cycle (455*CYCLE cycles per scanline)

@cycle flags- (stored in cycles reg for speed)

 CYC_IE			= 0x01 @interrupts are enabled
 CYC_LCD_ENABLED = 0x02  @LCD controller is enabled
@ CYC_LYC 		= 0x04  @LY matches LYC
@ BRANCH			= 0x02 @branch instruction encountered
@				EQU 0x04
 CYC_HALTED		= 0x08  @HALT is waiting (set when it starts waiting, so a resumed HALT isn't a new one)
 CYC_MASK		= CYCLE-1	@Mask

 SINGLE_SPEED = 456*CYCLE
 DOUBLE_SPEED = 912*CYCLE
 SINGLE_SPEED_SCANLINE_OAM_POSITION = 204*CYCLE  @should be 204
 DOUBLE_SPEED_SCANLINE_OAM_POSITION = 204*2*CYCLE

@SINGLE_SPEED_HBLANK EQU 204*CYCLE  ;should be 204
@DOUBLE_SPEED_HBLANK EQU 408*CYCLE


 WINDOW_TOP = 8
 WINDOW_LEFT = 40

@----------------------------------------------------------------------------

		@.end

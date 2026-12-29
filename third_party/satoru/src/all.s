@I need to do this to get around limitations of gnu assembler
	#include "config.h"
	#include "equates.h"
	#include "gbz80mac.h"
	
	.global QUICKHACK_STATE
	.global AUTOSAVE_STATE
	.global CHEAT_STATE
	.global PCM_STATE
	.global layout_rec
	.global layout_key
	.global layout_bild
	.global layout_rom
	.global pc_tbl
	.global code_bank0
	.global layout_want
	.global layout_now
	.global layout_voll
	.global XGB_RAM
	.global GG_BANK
	
	#include "gbz80.s"
	#include "timeout.s"
	#include "gamespecific.s"
	#include "memory.s"
	#include "cart.s"
	#include "mappers.s"
	#include "tama5.s"
	#include "lcd.s"
	#include "io.s"
	#include "sound.s"
	#include "sgb.s"
	#include "gbpalettes.s"
	#include "state.s"
	#include "fullscreen.s"
	#include "late.s"
	#include "prism.s"
	#include "prismlz.s"

	.section .rodata		@layout.c: magic, how many layouts, where they are (behind the games): put in by the PC tool
	.align 4
	.global layout_blob
	.global cb_table
layout_blob:	.word 0x59414C53,0,0
	.text

	.end

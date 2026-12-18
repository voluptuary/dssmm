/* Modified in this repository; see Git history for details. */
#include "timer.h"
#include "tia_audio.h"
/*****************************************************************************

   This file is part of Virtual VCS, the Atari 2600 Emulator
   ===================================================

   Copyright 1996 Alex Hornby. For contributions see the file CREDITS.
   Modified 1996 by Daniel Boris

   This software is distributed under the terms of the GNU General Public
   License. This is free software with ABSOLUTELY NO WARRANTY.

   See the file COPYING for Details.

******************************************************************************/

/*
 * Holds the memory access routines to both memory and memory mapped
 * i/o, hence memory.c
 *
*/

#include <stdio.h>
#include "types.h"
#include "address.h"
#include "vmachine.h"
#include "misc.h"
#include "display.h"
#include "raster.h"
#include "collisio.h"
#include "resource.h"
#include "mouse.h"
typedef unsigned long u32;
typedef unsigned short u16;
#include "keypad.h"
#include "extern.h"

extern int beamadj;

/* Joystick/switch/fire-button decodes, inlined at their decRead call
 * sites (formerly ROM-resident calls in keyboard.c, paid on every
 * SWCHA/SWCHB/INPT4/INPT5 poll). Bodies unchanged. */
static __attribute__((always_inline)) inline void keyjoy(void) {
	BYTE v1, v2;
	u32 keys = *KEYS;

	v1 = v2 = 0x0f;
	if(!(keys & KEY_UP)) v1 &= 0x0E;
	if(!(keys & KEY_DOWN)) v1 &= 0x0D;
	if(!(keys & KEY_LEFT)) v1 &= 0x0B;
	if(!(keys & KEY_RIGHT)) v1 &= 0x07;
	if (app_data.swap)
		riotRead[0x280] = (v2 << 4) | v1;
	else
		riotRead[0x280] = (v1 << 4) | v2;
}

static __attribute__((always_inline)) inline void keycons(void) {
	u32 keys = *KEYS;
	riotRead[0x282] |= 0x03;
	if(!(keys & KEY_START)) riotRead[0x282] &= 0xFE;
	if(!(keys & KEY_SELECT)) riotRead[0x282] &= 0xFD;
}

static __attribute__((always_inline)) inline void keytrig(void) {
	int kr;
	int kl;
	/* KEYINPUT is active-low; either A or B alone means fired. */
	int fire = ((*KEYS) & (KEY_A | KEY_B)) != (KEY_A | KEY_B);

	if (app_data.left == PADDLE || app_data.right == PADDLE) {
		/* One GBA pad drives the paddle; both paddle inputs share its
		   button so single-paddle games work in either Player setting. */
		kr = fire;
		kl = fire;
	}
	else if (app_data.swap) {
		kl = fire;
		kr = 0;
	}
	else
	{
		kr = fire;
		kl = 0;
	}

	if (!(tiaWrite[VBLANK] & 0x40)) {
		if (kr)
			tiaRead[INPT4] = 0x00;
		else
			tiaRead[INPT4] = 0x80;
		if (kl)
			tiaRead[INPT5] = 0x00;
		else
			tiaRead[INPT5] = 0x80;
	}
	else
	{
		if (kr)  tiaRead[INPT4] = 0x00;
		if (kl) tiaRead[INPT5] = 0x00;
	}
}


/* UnDecoded Read */
BYTE undecRead (ADDRESS a) {
	if(a & 0x1000)
		return theRom[a & 0xfff];
	else
		return theRam[a & 0x7f];
}

static void switch_bank_hotspot(ADDRESS a);

/* Decoded write */
void __attribute__((section(".iwram"))) decWrite ( ADDRESS a, BYTE b) {

	int i;

	/* RAM, mapped to page 0 and 1 (A12 clear, as in decRead) */
	if (!(a & 0x1000) && (a & 0x280) == 0x80) {
		theRam[a & 0x7f]=b;
		return;
	}

	/* TIA writes decode 6 bits ($00-$2F, mirrored at $40-$7F) and only
	   with A12 clear; $1000+ is cartridge space (bankswitch hotspots). */
	if (!(a & 0x1080)) {
	/* Mask-relevant direct writes bump a26_mask_dirty only when the
	 * stored value actually changes (per-case below), so tv_raster can
	 * skip recomposing lines whose masks are provably identical to the
	 * last composed line. Value-gating also covers RESMP1/HMOVE/HMCLR,
	 * which the old range check missed. Color/audio/queued GRP+PF
	 * writes do not change masks beyond the queues. */
	switch(a & 0x3f){
	/* TIA */
	case VSYNC:
	if(b & 0x02) {
		/* Start vertical sync */
		vbeam_state=VSYNCSTATE;
		update_beam_edge();
	}
	break;
	case VBLANK:
		if(b & 0x02) {
		if (!(tiaWrite[VBLANK] & 0x02)) {
			/* Start vertical blank */
			vbeam_state=VBLANKSTATE;
			update_beam_edge();
			/* Also means we can update screen */
			/* Insert vysnc stuff here */
			tv_display();
		}
	}
		else {
			/* Only on the 1->0 transition: repeated mid-frame writes with
			 * bit 1 clear (input latch/paddle discharge) must not restart
			 * the vertical beam early. */
			if (tiaWrite[VBLANK] & 0x02) {
			/* End vblank, and start first hsync drawing */
			vbeam_state=DRAWSTATE;
			hbeam_state=HSYNCSTATE;
			update_beam_edge();
			/* Set up the screen */
			for( i=0; i<unified_count; i++) use_unified_change(&unified[i]);
				/* Hope for a WSYNC, but just in case */
				set_beam_x(-tv_hsync);
				ebeamy=0;
			}
		}
		/* Logic for dumped input ports */
		if(b & 0x40){
			/*Enable latches*/
			tiaRead[INPT4]=0x80;
			tiaRead[INPT5]=0x80;
		}
		if(b & 0x80) {
			tiaRead[INPT0]=0x00;
			tiaRead[INPT1]=0x00;
			tiaRead[INPT2]=0x00;
			tiaRead[INPT3]=0x00;
			paddle_clock_base=a26_cpu_state.clock;
			if (app_data.left != KEYPAD)
				mouse_paddle_poll();
		}
		tiaWrite[VBLANK]=b;

		break;
	case WSYNC:
	/* SKIP to HSYNC pulse */
	if( vbeam_state==DRAWSTATE && (ebeamx > -tv_hsync)) {
		tv_raster(ebeamy);
		/* Fix the clock value */
		/* Clock advance is shared below for every beam state. */
		ebeamy++;
	}
		if (ebeamx < tv_width) {
			unsigned clocks = tv_width - ebeamx;
			/* A normal line has at most 228 color clocks remaining.
			 * For n < 512, floor(n * 171 / 512) equals floor(n / 3). */
			unsigned skipped = clocks < 512 ? (clocks * 171) >> 9 : clocks / 3;
			a26_cpu_state.clock += skipped;
			/* The legacy paddle counter counts instructions, not WSYNC waits. */
			paddle_clock_base += skipped;
		}
		hbeam_state=HSYNCSTATE;
		update_beam_edge();
		set_beam_x(-tv_hsync);
		sbeamx=0;
		break;
	case RSYNC:
		/* Hardware resets the horizontal beam to the start of the line
		 * (no clock skip, unlike WSYNC). */
		hbeam_state=HSYNCSTATE;
		update_beam_edge();
		set_beam_x(-tv_hsync);
		sbeamx=0;
		break;
	case NUSIZ0:
		if (pl[0].nusize != (b & 0x07) || ml[0].width != ((b & 0x30) >> 4)) a26_mask_dirty++;
		pl[0].nusize= b & 0x07;
		ml[0].width= (b & 0x30) >> 4;
		break;
	case NUSIZ1:
		if (pl[1].nusize != (b & 0x07) || ml[1].width != ((b & 0x30) >> 4)) a26_mask_dirty++;
		pl[1].nusize= b & 0x07;
		ml[1].width= (b & 0x30) >> 4;
		break;
	case COLUP0:
		if (tiaRasterLast[0] != b) { tiaRasterLast[0] = b; do_unified_change( 0, b); }
		break;
	case COLUP1:
		if (tiaRasterLast[1] != b) { tiaRasterLast[1] = b; do_unified_change( 1, b); }
		break;
	case COLUPF:
		if (tiaRasterLast[2] != b) { tiaRasterLast[2] = b; do_unified_change( 2, b); }
		break;
	case COLUBK:
		if (tiaRasterLast[3] != b) { tiaRasterLast[3] = b; do_unified_change( 3, b); }
		break;
	case CTRLPF:
	{
		BYTE old=tiaWrite[CTRLPF];
		tiaWrite[CTRLPF]=b & 0x37; /* Bitmask 00110111 */
		if (tiaRasterLast[7] != (b & 0x01)) { tiaRasterLast[7] = b & 0x01; do_pfraster_change(0,3,b & 0x01); } /* Reflection */
		/* Score/priority bits take effect from this x position, not for
		   the whole line: queue them for draw_vector1's color timeline. */
		if ((old ^ b) & 0x06) do_unified_change(4, b & 0x37);
	}
		break;
	case REFP0:
		if (pl[0].reflect != ((b &  0x08) >>3)) a26_mask_dirty++;
		pl[0].reflect=(b &  0x08) >>3;
		break;
	case REFP1:
		if (pl[1].reflect != ((b &  0x08) >>3)) a26_mask_dirty++;
		pl[1].reflect=(b &  0x08) >>3;
		break;
	case PF0:
		if (tiaRasterLast[4] != (b & 0xf0)) { tiaRasterLast[4] = b & 0xf0; do_pfraster_change(0,0,b & 0xf0); }
		break;
	case PF1:
		if (tiaRasterLast[5] != b) { tiaRasterLast[5] = b; do_pfraster_change(0,1,b); }
		break;
	case PF2:
		if (tiaRasterLast[6] != b) { tiaRasterLast[6] = b; do_pfraster_change(0,2,b); }
		break;
	case AUDC0:
	case AUDC1:
	case AUDF0:
	case AUDF1:
	case AUDV0:
	case AUDV1:
		/* Writing the same byte leaves the tone and divider untouched. */
		{
			unsigned index = (a & 0x3f) - AUDC0;
			if (tiaAudioLast[index] == b)
				break;
			tiaAudioLast[index] = b;
			tia_audio_write(index, b);
		}
		break;
	case RESP0:
		/* Ghost in pacman! */
		{ int nx=ebeamx + beamadj; if (nx > 160) nx=160;
		  if (pl[0].x != nx) a26_mask_dirty++;
		  pl[0].x=nx; }
		break;
	case RESP1:
		{ int nx=ebeamx + beamadj; if (nx > 160) nx=160;
		  if (pl[1].x != nx) a26_mask_dirty++;
		  pl[1].x=nx; }
		break;
	case RESM0:
		{ int nx=ebeamx + beamadj; if (nx > 160) nx=160;
		  if (ml[0].x != nx) a26_mask_dirty++;
		  ml[0].x=nx; }
		break;
	case RESM1:
		{ int nx=ebeamx + beamadj; if (nx > 160) nx=160;
		  if (ml[1].x != nx) a26_mask_dirty++;
		  ml[1].x=nx; }
		break;
	case RESBL:
		{ int nx=ebeamx + beamadj; if (nx > 160) nx=160;
		  if (ml[2].x != nx) a26_mask_dirty++;
		  ml[2].x=nx; }
		break;
	case GRP0:
		if (tiaRasterLast[8] != b || tiaRasterLast[9] != tiaRasterLast[10]) {
			tiaRasterLast[8] = b; tiaRasterLast[10] = tiaRasterLast[9];
			do_plraster_change( 0, 0, b);
			do_plraster_change( 1, 1, b);
		}
		break;
	case GRP1:
		if (tiaRasterLast[9] != b || tiaRasterLast[8] != tiaRasterLast[11]) {
			tiaRasterLast[9] = b; tiaRasterLast[11] = tiaRasterLast[8];
			do_plraster_change( 1, 0, b);
			do_plraster_change( 0, 1, b);
		}
		ml[2].vdel = ml[2].enabled;
		break;
	case ENAM0:
		tiaWrite[ENAM0]=b;	/* latch: enable = ENAM AND NOT RESMP */
		{ BYTE en= b & 0x02; if (tiaWrite[RESMP0]) en=0;
		  if (ml[0].enabled != en) a26_mask_dirty++;
		  ml[0].enabled=en; }
		break;
	case ENAM1:
		tiaWrite[ENAM1]=b;
		{ BYTE en= b & 0x02; if (tiaWrite[RESMP1]) en=0;
		  if (ml[1].enabled != en) a26_mask_dirty++;
		  ml[1].enabled=en; }
		break;
	case ENABL:
		if (ml[2].enabled != (b & 0x02)) a26_mask_dirty++;
		ml[2].enabled= b & 0x02;
		break;
	case HMP0:
		if (pl[0].hmm != (b >> 4)) a26_mask_dirty++;
		pl[0].hmm=(b >> 4);
		break;
	case HMP1:
		if (pl[1].hmm != (b >> 4)) a26_mask_dirty++;
		pl[1].hmm=(b >> 4);
		break;
	case HMM0:
		if (ml[0].hmm != (b >> 4)) a26_mask_dirty++;
		ml[0].hmm=(b >> 4);
		break;
	case HMM1:
		if (ml[1].hmm != (b >> 4)) a26_mask_dirty++;
		ml[1].hmm=(b >> 4);
		break;
	case HMBL:
		if (ml[2].hmm != (b >> 4)) a26_mask_dirty++;
		ml[2].hmm=(b >> 4);
		break;
	case VDELP0:
		if (pl[0].vdel_flag != (b & 0x01)) a26_mask_dirty++;
		pl[0].vdel_flag=b & 0x01;
		break;
	case VDELP1:
		if (pl[1].vdel_flag != (b & 0x01)) a26_mask_dirty++;
		pl[1].vdel_flag=b & 0x01;
		break;
	case VDELBL:
		if (ml[2].vdel_flag != (b & 0x01)) a26_mask_dirty++;
		ml[2].vdel_flag=b & 0x01;
		break;
	case RESMP0:
		tiaWrite[RESMP0]=b & 0x02;
		if (b & 0x02) {
			int nx=pl[0].x+4; if (nx > 160) nx=160;
			if (ml[0].x != nx || ml[0].enabled) a26_mask_dirty++;
			ml[0].x=nx;
			ml[0].enabled=0;
		} else {
			BYTE en=tiaWrite[ENAM0] & 0x02;
			if (ml[0].enabled != en) a26_mask_dirty++;
			ml[0].enabled=en;
		}
		break;
	case RESMP1:
		tiaWrite[RESMP1]=b & 0x02;
		if (b & 0x02) {
			int nx=pl[1].x+4; if (nx > 160) nx=160;
			if (ml[1].x != nx || ml[1].enabled) a26_mask_dirty++;
			ml[1].x=nx;
			ml[1].enabled=0;
		} else {
			BYTE en=tiaWrite[ENAM1] & 0x02;
			if (ml[1].enabled != en) a26_mask_dirty++;
			ml[1].enabled=en;
		}
		break;
	case HMOVE:
		{ int ox0=pl[0].x, ox1=pl[1].x, om0=ml[0].x, om1=ml[1].x, om2=ml[2].x;
		if(pl[0].hmm & 0x08)
			pl[0].x+= ((pl[0].hmm ^ 0x0f) +1);
		else
			pl[0].x-=pl[0].hmm;
		/* Wrap around the 228-pixel line, keeping the overshoot. */
		if (pl[0].x > 160) pl[0].x-=228;
		if (pl[0].x < -68) pl[0].x+=228;

		if(pl[1].hmm & 0x08)
			pl[1].x+= ((pl[1].hmm ^ 0x0f) +1);
		else
			pl[1].x-=pl[1].hmm;
		if (pl[1].x > 160) pl[1].x-=228;
		if (pl[1].x < -68) pl[1].x+=228;

		for(i=0; i<3; i++){
			if(ml[i].hmm & 0x08)
				ml[i].x+= ((ml[i].hmm ^ 0x0f)+1);
			else
				ml[i].x-=ml[i].hmm;
			if (ml[i].x > 160) ml[i].x-=228;
			if (ml[i].x < -68) ml[i].x+=228;
		}
		if (pl[0].x!=ox0 || pl[1].x!=ox1 || ml[0].x!=om0 || ml[1].x!=om1 || ml[2].x!=om2) a26_mask_dirty++;
		}
		break;
	case HMCLR:
		if (pl[0].hmm || pl[1].hmm || ml[0].hmm || ml[1].hmm || ml[2].hmm) a26_mask_dirty++;
		pl[0].hmm=0;
		pl[1].hmm=0;
		for(i=0;i<3;i++)
			ml[i].hmm=0;
		break;
	case CXCLR:
		reset_collisions();
		break;
   }
   }
   else if (a & 0x1000) {
		a=a & 0xfff;
		/* SuperChip RAM (FA carts and the F8SC/F6SC variants): 128 bytes,
		   write port $F000-$F07F, read port $F080-$F0FF (Stella layout). */
		if (app_data.bank == 3 || app_data.sc) {
			if (a < 0x80) cartram[a] = b;
		}
		switch_bank_hotspot(a);
		return;
   }
   else
   {
   switch(a & 0x2ff) {
		/* RIOT I/O ports */
		case SWCHA:
			riotWrite[SWCHA]=b;
			break;
		case SWACNT:
			riotWrite[SWACNT]=b;
			break;
		case SWBCNT:
			break;

		/* Timer ports */
		case TIM1T:
			set_timer( 0, b, a26_cpu_state.instruction_clocks);
			break;
		case TIM8T:
			set_timer( 3, b, a26_cpu_state.instruction_clocks);
			break;
		case TIM64T:
			set_timer( 6, b, a26_cpu_state.instruction_clocks);
			break;
		case T1024T:
			set_timer( 10, b, a26_cpu_state.instruction_clocks);
			break;
		}
	}
}


/* Fetch at a possible bankswitch hotspot: switch first, then the byte
 * comes from the newly selected bank (see fast_exec_read in macro.h). */
BYTE __attribute__((noinline)) hotspot_fetch(ADDRESS a)
{
	if (app_data.bank != 0)
		switch_bank_hotspot(a);
	return theRom[a];
}

/* Keep uncommon ROM bank-copy operations out of IWRAM. */
static void __attribute__((noinline)) switch_bank_hotspot(ADDRESS a)
{
	ADDRESS a1;
	switch (app_data.bank) {
		case 1:
			if (a == 0xff6) memcpy(&theRom[0],&cart[0],4096);
			if (a == 0xff7) memcpy(&theRom[0],&cart[4096],4096);
			if (a == 0xff8) memcpy(&theRom[0],&cart[8192],4096);
			if (a == 0xff9) memcpy(&theRom[0],&cart[12288],4096);
			break;
		case 2:
			if (a == 0xff8) memcpy(&theRom[0],&cart[0],4096);
			if (a == 0xff9) memcpy(&theRom[0],&cart[4096],4096);
			break;
		case 3:
			if (a == 0xff8) memcpy(&theRom[0],&cart[0],4096);
			if (a == 0xff9) memcpy(&theRom[0],&cart[4096],4096);
			if (a == 0xffa) memcpy(&theRom[0],&cart[8192],4096);
			break;
		case 5:	/* F4: 32K, eight 4K banks at $FF4-$FFB (Stella CartridgeF4) */
			if (a >= 0xff4 && a <= 0xffb) {
				memcpy(&theRom[0],&cart[(a - 0xff4) << 12],4096);
			}
			break;
		case 4:
			if (a > 0xfdf && a < 0xfe8) {
				a1=(a&0x07)<<10;
				memcpy(&theRom[0],&cart[a1],0x400);
			}
			if (a > 0xfe7 && a < 0xff0) {
				a1=(a&0x07)<<10;
				memcpy(&theRom[0x400],&cart[a1],0x400);
			}
			if (a > 0xfef && a < 0xff8) {
				a1=(a&0x07)<<10;
				memcpy(&theRom[0x800],&cart[a1],0x400);
			}
			break;
	}
}

/* When multiple rows are selected, the highest selected row wins. */
static void __attribute__((noinline)) read_keypad(int reg, int offset, int column)
{
	int row;
	keyboard_keypad();
	for (row = offset + 3; row >= offset; --row) {
		if (!(riotWrite[SWCHA] & (1u << row))) {
			tiaRead[reg] = ((keypad[row] >> column) & 1u) << 7;
			return;
		}
	}
	tiaRead[reg] = 0x80;
}

/* Decoded Read */
BYTE __attribute__((section(".iwram"))) decRead (ADDRESS a)
{
	BYTE res;
	int x;

	if (a & 0x1000) {
		a=a & 0xfff;
		res=theRom[a];
		if (app_data.bank == 0 && !app_data.sc) return res;
		if (app_data.sc || app_data.bank == 3) {
			/* SuperChip read port $F080-$F0FF (see decWrite). */
			if (a > 0x7f && a < 0x100) {
				res=cartram[a & 0x7f];
				return res;
			}
		}
		/* Fast path: bank-switch triggers are rare (>= 0xFE0/0xFF6/0xFF8). */
		if (app_data.bank == 0) return res;
		if (app_data.bank == 1 && a < 0xFF6) return res;
		if (app_data.bank == 2 && a < 0xFF8) return res;
		if (app_data.bank == 3 && a < 0xFF8) return res;
		if (app_data.bank == 4 && a < 0xFE0) return res;
		if (app_data.bank == 5 && a < 0xFF4) return res;
		switch_bank_hotspot(a);
		/* The read that triggers the switch returns the byte from the
		 * newly selected bank (Stella peek semantics), not the stale one. */
		return theRom[a];
	}

	if ((a & 0x280) == 0x80) {
		res = theRam[a & 0x7f];
		return res;
	}

	if (!(a & 0x80)) {
		int tia_reg = a & 0x0f;
		if (tia_reg < 8) { res = tiaRead[tia_reg]; return res; }
		if (tia_reg == 0x0f) { res = 0x0f; return res; }
		switch(tia_reg){
		/* TIA */
		case CXM0P:
			res=tiaRead[CXM0P];
			break;
		case CXM1P:
			res=tiaRead[CXM1P];
			break;
		case CXP0FB:
			res=tiaRead[CXP0FB];
			break;
		case CXP1FB:
			res=tiaRead[CXP1FB];
			break;
		case CXM0FB:
			res=tiaRead[CXM0FB];
			break;
		case CXM1FB:
			res=tiaRead[CXM1FB];
			break;
		case CXBLPF:
			res=tiaRead[CXBLPF];
			break;
		case CXPPMM:
			res=tiaRead[CXPPMM];
			break;
		case INPT0:
			if (app_data.left == KEYPAD) {
				read_keypad(INPT0, 4, 0);
			}
			else if ((tiaWrite[VBLANK] & 0x80) == 0) {
				/* The GBA d-pad drives the paddle in both input
				   modes, so paddle games are playable without
				   switching modes and INPT0 is never left stuck
				   at its discharged (far-left) value. */
				x=640-mouse_position();
				x=x*20;
				if ((long)(a26_cpu_state.clock - paddle_clock_base) > x) {
					tiaRead[INPT0]=0x80;
				}
			}
			res=tiaRead[INPT0];
			break;
		case INPT1:
			if (app_data.left == KEYPAD) {
				read_keypad(INPT1, 4, 1);
			}
			else if ((tiaWrite[VBLANK] & 0x80) == 0) {
				/* Paddle 2 discharge timing, as INPT0 above. */
				x=640-mouse_position();
				x=x*20;
				if ((long)(a26_cpu_state.clock - paddle_clock_base) > x) {
					tiaRead[INPT1]=0x80;
				}
			}
			res=tiaRead[INPT1];
			break;
		case INPT2:
			if (app_data.right == KEYPAD) {
				read_keypad(INPT2, 0, 0);
			}
			else if ((tiaWrite[VBLANK] & 0x80) == 0) {
				x=640-mouse_position();
				x=x*20;
				if ((long)(a26_cpu_state.clock - paddle_clock_base) > x) {
					tiaRead[INPT2]=0x80;
				}
			}

			res=tiaRead[INPT2];
			break;
		case INPT3:
			if (app_data.right == KEYPAD) {
				read_keypad(INPT3, 0, 1);
			}
			else if ((tiaWrite[VBLANK] & 0x80) == 0) {
				x=640-mouse_position();
				x=x*20;
				if ((long)(a26_cpu_state.clock - paddle_clock_base) > x) {
					tiaRead[INPT3]=0x80;
				}
			}

			res=tiaRead[INPT3];
			break;
		case INPT4:
			if (app_data.left == KEYPAD) {
				read_keypad(INPT4, 4, 2);
			}
			else
			{
				keytrig();
			}
			res=tiaRead[INPT4];
			break;
		case INPT5:
			if (app_data.right == KEYPAD) {
				read_keypad(INPT5, 0, 2);
			}
			else
			{
				keytrig();
			}

			res=tiaRead[INPT5];
			break;
		case 0x0e:
			/* No readable register at $xE; return the same open-bus
			   value as reg 15 instead of uninitialized res. */
			res=0x0f;
			break;
		case 0x0f:
			res=0x0f;
			break;
		}
	 }
	 else
	 {
		switch(a & 0x2ff) {
			/* Timer output */
			case INTIM:
				res=do_timer(a26_cpu_state.instruction_clocks);
				break;
			case 0x285:
			case 0x29D:
				res=do_timer_irq(a26_cpu_state.instruction_clocks);
				break;
			case SWCHA:
				if (app_data.left == PADDLE || app_data.right == PADDLE) {
					/* Breakout reads paddle buttons from SWCHA, active-low
					   D7/D6/D3/D2, not INPT4/INPT5. One GBA button drives
					   all four so either player's mask sees the press. */
					riotRead[SWCHA]=0xFF;
					if (mouse_button())
						riotRead[SWCHA]&=0x33;
				}
				else
				{
					keyjoy();
				}
				res=riotRead[SWCHA];
				break;

			/* Switch B is hardwired to input */
			case SWCHB:
				keycons();
				res=riotRead[SWCHB];
				break;
			case TIM1T:
			case TIM8T:
			case TIM64T:
			case T1024T:
				res=do_timer(a26_cpu_state.instruction_clocks);
				break;
			default:
				res=65;
				break;
		}
	}
	return res;
}



/* Debug Read */
BYTE dbgRead (ADDRESS a){
	BYTE res;

	/* RAM, mapped to page 0 and 1*/

	if ((a>0x7f && a<0x100) || (a>0x17f && a<0x200)) {
		res=theRam[a & 0x7f];
		return res;
	}
	/* ROM Cartridge */
	if (a>0xFFF) {
		res=theRom[a & 0x0fff];
		return res;
	}

	switch(a){
		/* TIA */
		case COLUP0:
			res=pl[0].col;
			break;
		case COLUP1:
			res=pl[1].col;
			break;
		case COLUPF:
			res=pf[0].col;
			break;
		case COLUBK:
			res=tiaWrite[COLUBK];
			break;
		case CTRLPF:
			res=tiaWrite[CTRLPF]; /* Bitmask 00110111 */
			break;
		case REFP0:
			res=tiaWrite[REFP0];
			break;
		case REFP1:
			res=tiaWrite[REFP1];
			break;
		case PF0:
			res=pf[0].pf0;
			break;
		case PF1:
			res=pf[0].pf1;
			break;
		case PF2:
			res=pf[0].pf2;
			break;

		/* Timer output */
		case INTIM:
			res=riotRead[INTIM];
			break;
		case SWCHA:
			res=riotRead[SWCHA];
			break;
		/* Switch B is hardwired to input */
		case SWCHB:
			res=riotRead[SWCHB];
			break;

	default:
	res=0;
	break;
	}
	return res;
}


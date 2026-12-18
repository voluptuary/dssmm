/* Original project: 2600 GBA / x2600 Virtual VCS; GPL-3.0, see COPYING. DSSMM modification: align raster buffers and invalidate the compose-skip stamp after queued updates. Date: 2026-12-18. */
/*****************************************************************************

   This file is part of Virtual VCS, the Atari 2600 Emulator
   ===================================================

   Copyright 1996 Alex Hornby. For contributions see the file CREDITS.
   Modified 1996 by Daniel Boris

   This software is distributed under the terms of the GNU General Public
   License. This is free software with ABSOLUTELY NO WARRANTY.

   See the file COPYING for Details.

******************************************************************************/

/* Raster graphics procedures */

#include <stdio.h>
#include "types.h"
#include "address.h"
#include "vmachine.h"
#include "display.h"
#include "resource.h"
#include "debug.h"
#include "config.h"
#include "collisio.h"
typedef unsigned short u16;
extern u16 *screen;
/* Playfield screen position */
BYTE *pf_pos;
unsigned int line_ptr;
BYTE bkc;
//BYTE vline=0;
/* Precomputed k=5->4 output pointer for each Atari line. Entry = 40+240*row
 * where row = line+2-line/5; 0xFFFF means no output row (every 5th line and
 * source line 193, whose row 157 was the hardware trailing junk line). */
static const u16 a26_line_ptr[195] = {
	520, 760, 1000, 1240, 65535, 1480, 1720, 1960, 2200, 65535,
	2440, 2680, 2920, 3160, 65535, 3400, 3640, 3880, 4120, 65535,
	4360, 4600, 4840, 5080, 65535, 5320, 5560, 5800, 6040, 65535,
	6280, 6520, 6760, 7000, 65535, 7240, 7480, 7720, 7960, 65535,
	8200, 8440, 8680, 8920, 65535, 9160, 9400, 9640, 9880, 65535,
	10120, 10360, 10600, 10840, 65535, 11080, 11320, 11560, 11800, 65535,
	12040, 12280, 12520, 12760, 65535, 13000, 13240, 13480, 13720, 65535,
	13960, 14200, 14440, 14680, 65535, 14920, 15160, 15400, 15640, 65535,
	15880, 16120, 16360, 16600, 65535, 16840, 17080, 17320, 17560, 65535,
	17800, 18040, 18280, 18520, 65535, 18760, 19000, 19240, 19480, 65535,
	19720, 19960, 20200, 20440, 65535, 20680, 20920, 21160, 21400, 65535,
	21640, 21880, 22120, 22360, 65535, 22600, 22840, 23080, 23320, 65535,
	23560, 23800, 24040, 24280, 65535, 24520, 24760, 25000, 25240, 65535,
	25480, 25720, 25960, 26200, 65535, 26440, 26680, 26920, 27160, 65535,
	27400, 27640, 27880, 28120, 65535, 28360, 28600, 28840, 29080, 65535,
	29320, 29560, 29800, 30040, 65535, 30280, 30520, 30760, 31000, 65535,
	31240, 31480, 31720, 31960, 65535, 32200, 32440, 32680, 32920, 65535,
	33160, 33400, 33640, 33880, 65535, 34120, 34360, 34600, 34840, 65535,
	35080, 35320, 35560, 35800, 65535, 36040, 36280, 36520, 36760, 65535,
	37000, 37240, 37480, 65535, 65535,
};
/* TEST PAL fit: tv_height=222 -> 160 GBA rows, linear, no centering/junk. */
static const u16 a26_line_ptr_pal[212] = {
	40,40,280,520,760,760,1000,1240,1480,1480,1720,1960,2200,2200,2440,2680,2920,2920,3160,3400,3640,3640,3880,4120,4360,4360,4600,4840,5080,5080,5320,5560,5800,5800,6040,6280,6520,6520,6760,7000,7240,7240,7480,7720,7960,7960,8200,8440,8680,8680,8920,9160,9400,9640,9640,9880,10120,10360,10360,10600,10840,11080,11080,11320,11560,11800,11800,12040,12280,12520,12520,12760,13000,13240,13240,13480,13720,13960,13960,14200,14440,14680,14680,14920,15160,15400,15400,15640,15880,16120,16120,16360,16600,16840,16840,17080,17320,17560,17560,17800,18040,18280,18280,18520,18760,19000,19240,19240,19480,19720,19960,19960,20200,20440,20680,20680,20920,21160,21400,21400,21640,21880,22120,22120,22360,22600,22840,22840,23080,23320,23560,23560,23800,24040,24280,24280,24520,24760,25000,25000,25240,25480,25720,25720,25960,26200,26440,26440,26680,26920,27160,27160,27400,27640,27880,27880,28120,28360,28600,28840,28840,29080,29320,29560,29560,29800,30040,30280,30280,30520,30760,31000,31000,31240,31480,31720,31720,31960,32200,32440,32440,32680,32920,33160,33160,33400,33640,33880,33880,34120,34360,34600,34600,34840,35080,35320,35320,35560,35800,36040,36040,36280,36520,36760,36760,37000,37240,37480,37480,37720,37960,38200,
};


BYTE bscreen[62000] __attribute__((section(".sbss"), aligned(4)));
/* The raster reads four entries at line start and after every color change. */
static u16 out_color[256];
extern uint16_t color[256];

/* Invalidate the pixel cache so a mode change repaints every pixel. */
static u16 a26_output_color(BYTE pad);
void tv_clear_pixel_cache(void) {
	unsigned int i;
	for(i=0;i<sizeof(bscreen);++i)bscreen[i]=0xff;
	for(i=0;i<256;++i)out_color[i]=a26_output_color((BYTE)i);
}
void dodebug() {
		//Set_Old_Int9();
		//setmode(TEXT_MODE);
		app_data.debug=1; 
}

/* Draw playfield register PF0 */
void draw_pf0(struct PlayField *pf, int dir) {
	int pfm; /* playfield mask */
	BYTE value=pf->pf0;
	BYTE *pos=pf_pos;
			 /* 1=forward */

	if(dir) {
		for(pfm=0x10;pfm<0x100;pfm<<=1){
			if (value & pfm) {
				*(unsigned int *)pos |= 0x20202020u;
				pos+=4;
			}
			else {
				pos+=4;
			}
		}
	}
	else
	{
		for(pfm=0x80;pfm >0x08; pfm>>=1){
			if(value & pfm) {
				*(unsigned int *)pos |= 0x20202020u;
				pos+=4;
			}
			else {
				pos+=4;
			}
		}
	}
	pf_pos=pos;
}

/* Draw playfield register PF1 */
void draw_pf1(struct PlayField *pf, int dir) {
	int pfm; /* playfield mask */
	BYTE value=pf->pf1;
	BYTE *pos=pf_pos;
			 /* 1=forward */

	if(dir) {
		/* do PF1 */
		for(pfm=0x80; pfm>0; pfm>>=1){
			if(value & pfm) {
				*(unsigned int *)pos |= 0x20202020u;
				pos+=4;
			}
			else {
				pos+=4;
			}
		}
		} else {
		/* do PF1 */
		for(pfm=0x01;pfm < 0x100;pfm<<=1){
			if(value & pfm) {
				*(unsigned int *)pos |= 0x20202020u;
				pos+=4;
			}
			else {
				pos+=4;
			}
		}
	}
	pf_pos=pos;
}

/* Draw playfield register PF2 */
void draw_pf2(struct PlayField *pf, int dir) {
	int pfm; /* playfield mask */
	BYTE value=pf->pf2;
	BYTE *pos=pf_pos;
			 /* 1=forward */

	if(dir) {
		/* do PF2 */
		for(pfm=0x01;pfm<0x100; pfm<<=1){
			if (value & pfm) {
				*(unsigned int *)pos |= 0x20202020u;
				pos+=4;
			}
			else {
				pos+=4;
			}
		}
	}
	else {
		for(pfm=0x80;pfm>0; pfm>>=1){
			if (value & pfm) {
				*(unsigned int *)pos |= 0x20202020u;
				pos+=4;
			}
			else {
				pos+=4;
			}
		}
	}
	pf_pos=pos;
}

/* Normal priority draws into reset_vector()'s cleared colvect; reversed priority must OR. */
static void draw_pf0_clear(struct PlayField *pf, int dir) {
	int pfm;
	BYTE value=pf->pf0;
	BYTE *pos=pf_pos;

	if(dir) {
		for(pfm=0x10;pfm<0x100;pfm<<=1){
			if(value & pfm) *(unsigned int *)pos = 0x20202020u;
			pos+=4;
		}
	} else {
		for(pfm=0x80;pfm>0x08;pfm>>=1){
			if(value & pfm) *(unsigned int *)pos = 0x20202020u;
			pos+=4;
		}
	}
	pf_pos=pos;
}

static void draw_pf1_clear(struct PlayField *pf, int dir) {
	int pfm;
	BYTE value=pf->pf1;
	BYTE *pos=pf_pos;

	if(dir) {
		for(pfm=0x80;pfm>0;pfm>>=1){
			if(value & pfm) *(unsigned int *)pos = 0x20202020u;
			pos+=4;
		}
	} else {
		for(pfm=0x01;pfm<0x100;pfm<<=1){
			if(value & pfm) *(unsigned int *)pos = 0x20202020u;
			pos+=4;
		}
	}
	pf_pos=pos;
}

static void draw_pf2_clear(struct PlayField *pf, int dir) {
	int pfm;
	BYTE value=pf->pf2;
	BYTE *pos=pf_pos;

	if(dir) {
		for(pfm=0x01;pfm<0x100;pfm<<=1){
			if(value & pfm) *(unsigned int *)pos = 0x20202020u;
			pos+=4;
		}
	} else {
		for(pfm=0x80;pfm>0;pfm>>=1){
			if(value & pfm) *(unsigned int *)pos = 0x20202020u;
			pos+=4;
		}
	}
	pf_pos=pos;
}

/* Update from the playfield display list */
void pf_update( int num, int nextx, int *pfc, int pf_max)
{
	for( ;(*pfc < pf_max) && (nextx+3 > pf_change[num][*pfc].x ); (*pfc)++) {
	use_pfraster_change( &pf[num], &pf_change[num][*pfc]);
	}
}

/* Draw the playfield */
void draw_playfield(void)
{
	const int num=0; /* Stick to one playfield */
	int pfc=0;
	int pf_max;

	pf_max=pf_change_count[num];
	pf_pos=colvect;
	/* First half of playfield */

	pf_update(num, 0, &pfc , pf_max);
	draw_pf0(&pf[0], 1);
	pf_update(num, 16, &pfc , pf_max);
	draw_pf1(&pf[0], 1);
	pf_update(num, 48, &pfc , pf_max);
	draw_pf2(&pf[0], 1);

	pf_update(num, 80, &pfc , pf_max);
	/* Second half of playfield */
	if(pf[0].ref) {
	draw_pf2(&pf[0], 0);
	pf_update(num, 112, &pfc , pf_max);
	draw_pf1(&pf[0], 0);
	pf_update(num, 144, &pfc , pf_max);
	draw_pf0(&pf[0], 0);
	} else {
	draw_pf0(&pf[0], 1);
	pf_update(num, 96, &pfc , pf_max);
	draw_pf1(&pf[0], 1);
	pf_update(num, 128, &pfc , pf_max);
	draw_pf2(&pf[0], 1);
	}
	/* Use last changes */
	for( ; pfc < pf_max; pfc++)
	use_pfraster_change( &pf[num], &pf_change[num][pfc]);

	pf_change_count[num]=0;
}

/* The normal-priority path runs on every rendered scanline. */
static void __attribute__((noinline, section(".iwram"))) draw_playfield_clear(void)
{
	const int num=0;
	int pfc=0;
	int pf_max;

	pf_max=pf_change_count[num];
	if (pf_max==0 && pf[0].pf0==0 && pf[0].pf1==0 && pf[0].pf2==0) {
		pf_change_count[num]=0;
		return;
	}
	pf_pos=colvect;
	pf_update(num, 0, &pfc , pf_max);
	draw_pf0_clear(&pf[0], 1);
	pf_update(num, 16, &pfc , pf_max);
	draw_pf1_clear(&pf[0], 1);
	pf_update(num, 48, &pfc , pf_max);
	draw_pf2_clear(&pf[0], 1);

	pf_update(num, 80, &pfc , pf_max);
	if(pf[0].ref) {
		draw_pf2_clear(&pf[0], 0);
		pf_update(num, 112, &pfc , pf_max);
		draw_pf1_clear(&pf[0], 0);
		pf_update(num, 144, &pfc , pf_max);
		draw_pf0_clear(&pf[0], 0);
	} else {
		draw_pf0_clear(&pf[0], 1);
		pf_update(num, 96, &pfc , pf_max);
		draw_pf1_clear(&pf[0], 1);
		pf_update(num, 128, &pfc , pf_max);
		draw_pf2_clear(&pf[0], 1);
	}

	for( ; pfc < pf_max; pfc++)
		use_pfraster_change( &pf[num], &pf_change[num][pfc]);

	pf_change_count[num]=0;
}

/* Draws a normal (8 clocks) sized player */
void __attribute__((noinline, section(".iwram"))) pl_normal( struct Player *p, int x)
{
	/* Set pointer to start of player graphic */
	BYTE *ptr;
	BYTE mask;
	BYTE gr;
	BYTE pm;

	if (p->vdel_flag)
		gr = p->vdel;
	else
		gr = p->grp;
	if (!gr) return;

	pm = p->mask;

	ptr=colvect+x;
	if(p->reflect) {
		/* Reflected: start with D0 of GRP on left */
		for(mask=0x01;mask>0;mask<<=1) {
			if(gr & mask) {
				if (ptr>=colvect) *ptr|=pm;	/* left-edge clip (L7) */
				ptr++;
			} else
				ptr++;
		}
	}
	else {
		/* Unreflected: start with D7 of GRP on left */
		for(mask=0x80;mask>0;mask>>=1){
			if(gr & mask){
				if (ptr>=colvect) *ptr|=pm;	/* left-edge clip (L7) */
				ptr++;
			} else
				ptr++;
		}
	}
}

/* Draws a double width ( 16 clocks ) player */
void pl_double(struct Player *p, int x)	/* ROM-resident: IWRAM is full (L7 clip guards) */
{
	/* Set pointer to start of player graphic */
	BYTE *ptr;
	BYTE mask;
	BYTE gr;
	BYTE pm;

	if (p->vdel_flag)
		gr = p->vdel;
	else
		gr = p->grp;
	if (!gr) return;

	pm = p->mask;


	ptr=colvect+(x);
	if(p->reflect) {
	for(mask=0x01;mask>0;mask<<=1){
		if(gr & mask){
		if (ptr>=colvect) *ptr|=pm;	  ptr++;	/* left-edge clip (L7) */
		if (ptr>=colvect) *ptr|=pm;	  ptr++;
		} else
		ptr+=2;
	}
	}
	else {
	for(mask=0x80;mask>0;mask>>=1){
		if(gr & mask){
		if (ptr>=colvect) *ptr|=pm;	  ptr++;	/* left-edge clip (L7) */
		if (ptr>=colvect) *ptr|=pm;	  ptr++;
		} else
		ptr+=2;
	}
	}
}

/* Draws a quad sized ( 32 clocks) player */
void pl_quad(struct Player *p, int x)	/* ROM-resident: IWRAM is full (L7 clip guards) */
{
	/* Set pointer to start of player graphic */
	BYTE *ptr;
	BYTE mask;
	BYTE gr;
	BYTE pm;

	if (p->vdel_flag)
		gr = p->vdel;
	else
		gr = p->grp;
	if (!gr) return;

	pm = p->mask;

	ptr=colvect+x;
	if(p->reflect) {
	for(mask=0x01;mask>0;mask<<=1){
		if(gr & mask){
		if (ptr>=colvect) *ptr|=pm;	  ptr++;	/* left-edge clip (L7) */
		if (ptr>=colvect) *ptr|=pm;	  ptr++;
		if (ptr>=colvect) *ptr|=pm;	  ptr++;
		if (ptr>=colvect) *ptr|=pm;	  ptr++;
		} else
		ptr+=4;
	}
	}
	else {
	for(mask=0x80;mask>0;mask>>=1){
		if(gr & mask){
		if (ptr>=colvect) *ptr|=pm;	  ptr++;	/* left-edge clip (L7) */
		if (ptr>=colvect) *ptr|=pm;	  ptr++;
		if (ptr>=colvect) *ptr|=pm;	  ptr++;
		if (ptr>=colvect) *ptr|=pm;	  ptr++;
		} else
		ptr+=4;
	}
	}
}



/* Consume the player display list */
void __attribute__((section(".iwram"))) pl_update( int num, int nextx, int *plc, int pl_max)
{
	for( ;(*plc < pl_max) && (nextx > pl_change[num][*plc].x); (*plc)++) {
	use_plraster_change( &pl[num], &pl_change[num][*plc]);
	}
}

/* Draw a player */
void __attribute__((section(".iwram"))) pl_draw1(int line,int num)
{
	int plc=0;
	int pl_max=pl_change_count[num];
	int nextx;

		pl_update(num, pl[num].x, &plc , pl_max);
	/* Negative x is clipped inside the pl_* primitives (L7). */

	/*if(pl_max > plc)
		use_plraster_change( &pl[num], &pl_change[num][plc++]);*/
	switch(pl[num].nusize){
	case 0:
		/* One copy */
		pl_normal(&pl[num], pl[num].x);
		break;
	case 1:
		/* Two copies close */
		pl_normal(&pl[num], pl[num].x);
		nextx=pl[num].x + 8 +8;
		pl_update(num, nextx, &plc , pl_max);
		pl_normal(&pl[num], nextx);
		break;
	case 2:
		/* Two copies medium */
		pl_normal(&pl[num], pl[num].x);
		nextx=pl[num].x + 8 +24;
		pl_update(num, nextx, &plc , pl_max);
		pl_normal(&pl[num], nextx);
		break;
	case 3:
		/* Three copies close */
		/* Pacman score line */
		pl_normal(&pl[num], pl[num].x);

		nextx=pl[num].x + 16;
		pl_update(num, nextx, &plc , pl_max);
		pl_normal(&pl[num], nextx);

		nextx=pl[num].x + 32;
		pl_update(num, nextx, &plc , pl_max);

		pl_normal(&pl[num], nextx);
		break;
	case 4:
		/* Two copies wide */
		pl_normal(&pl[num], pl[num].x);
		nextx=pl[num].x + 8 +56;
		pl_update(num, nextx, &plc , pl_max);
		pl_normal(&pl[num], nextx);
		break;
	case 5:
		/* Double sized player */
		pl_double(&pl[num], pl[num].x);
		break;
	case 6:
		/* Three copies medium */
		pl_normal(&pl[num], pl[num].x);
		nextx=pl[num].x + 8 +24;
		pl_update(num, nextx, &plc , pl_max);
		pl_normal(&pl[num], nextx);
		nextx=pl[num].x + 8 +56;
		pl_update(num, nextx, &plc , pl_max);
		pl_normal(&pl[num], nextx);
		break;
	case 7:
		/* Quad sized player */
		pl_quad(&pl[num], pl[num].x);
		break;
	}

	/* Use last changes */
	for( ; plc < pl_max; plc++)
	use_plraster_change( &pl[num], &pl_change[num][plc]);
	pl_change_count[num]=0;
}


/* Ball and missile widths encode runs of 1, 2, 4, or 8 color clocks. */
static void __attribute__((noinline, section(".iwram"))) draw_mask_run(BYTE *pixels, unsigned width, BYTE mask)
{
	unsigned count;
	if (width >= 4)
		return;
	count = 1u << width;
	if (pixels < colvect) {	/* partially off the left edge (L7) */
		unsigned skip = (unsigned)(colvect - pixels);
		if (skip >= count)
			return;
		pixels += skip;
		count -= skip;
	}
	do {
		*pixels++ |= mask;
	} while (--count);
}

/* Draw the ball */
static void __attribute__((section(".iwram"))) draw_ball(int line)
{
	BYTE enabled = ml[2].vdel_flag ? ml[2].vdel : ml[2].enabled;
	if (enabled)
		draw_mask_run(colvect + ml[2].x, tiaWrite[CTRLPF] >> 4, BL_MASK);
}

void __attribute__((section(".iwram"))) do_missile(int num, BYTE *misptr)
{
	draw_mask_run(misptr, ml[num].width, ml[num].mask);
}

/* Draw the missile */
static void __attribute__((section(".iwram"))) draw_missile(int line, int num){
	int i;
	BYTE *misptr;

	if(ml[num].enabled){
		switch(pl[num].nusize){
		case 0:
			misptr=colvect+(ml[num].x);
			do_missile(num,misptr);
			break;
		case 1:
			misptr=colvect+(ml[num].x);
			do_missile(num,misptr);
			misptr=misptr+16;
			do_missile(num,misptr);
			break;
		case 2:
			misptr=colvect+(ml[num].x);
			do_missile(num,misptr);
			misptr=misptr+32;
			do_missile(num,misptr);
			break;
		case 3:
			misptr=colvect+(ml[num].x);
			do_missile(num,misptr);
			misptr=misptr+16;
			do_missile(num,misptr);
			misptr=misptr+16;
			do_missile(num,misptr);
			break;
		case 4:
			misptr=colvect+(ml[num].x);
			do_missile(num,misptr);
			misptr=misptr+64;
			do_missile(num,misptr);
			break;
		case 5:
			misptr=colvect+(ml[num].x);
			do_missile(num,misptr);
			break;
		case 6:
			misptr=colvect+(ml[num].x);
			do_missile(num,misptr);
			misptr=misptr+32;
			do_missile(num,misptr);
			misptr=misptr+32;
			do_missile(num,misptr);
			break;
		case 7:
			misptr=colvect+(ml[num].x);
			do_missile(num,misptr);
			break;

		}

	} /* If */
}


static inline void draw_player(int line, int num)
{
	struct Player *p = &pl[num];
	/* A queued graphics change can make a transparent player visible mid-line. */
	if (pl_change_count[num] || (p->vdel_flag ? p->vdel : p->grp))
		pl_draw1(line, num);
}

/* Draw one tv raster line */
void __attribute__((section(".iwram"))) tv_raster1( int line )
{
	if (!app_data.scaling && line>=16 && line<176) {
		/* Native 1:1 pixels, centered horizontally, with a 16-line crop.
		   Derive absolutely from the line number: an incremental counter
		   goes stale when scaling is toggled mid-frame (or a savestate
		   load starts mid-frame) and can overrun bscreen. */
		line_ptr=40u + (unsigned int)(line-16)*240u;
	}
	bkc=tiaWrite[COLUBK];

	if(tiaWrite[CTRLPF] & 0x02) {
	/* Alterate priority */
	draw_missile(line,1);
	draw_player(line,1);

	/* Do the missiles */
	draw_missile(line,0);
	draw_player(line,0);

	/* Do the ball */
	draw_ball(line);

	/* Do the playfield */
	draw_playfield();
	} else {
	/* Normal Priority */
	draw_playfield_clear();

	/* Do the ball */
	 draw_ball(line);

	/* Do the player 1 graphics */
	draw_missile(line,1);
	draw_player(line,1);

	/* Do the player 0 graphics */
	draw_missile(line,0);
	draw_player(line,0);
}
}

/* Clear the first 160 bytes of colvect using only call-clobbered registers. */
void __attribute__((target("arm"),section(".iwram"))) reset_vector(void)
{
    asm volatile(
        "mov r0, #0\n"
        "mov r1, #0\n"
        "mov r2, #0\n"
        "mov ip, #0\n"
        "ldr r3, =colvect\n"
        ".rept 10\n"
        "stmia r3!, {r0,r1,r2,ip}\n"
        ".endr\n"
        : : : "r0", "r1", "r2", "r3", "ip", "memory");
}

/* draw the collision vector */

/* Console B/W (SWCHB bit3 clear): render grayscale luma. */
static u16 a26_output_color(BYTE pad)
{
    u16 c=color[pad];
    if (!(riotRead[0x282]&8u)) {
        unsigned r=c&31u,g=(c>>5)&31u,b=(c>>10)&31u;
        unsigned y=(r*299u+g*587u+b*114u)/1000u;
        if (y>31u) y=31u;
        return (u16)(y|(y<<5)|(y<<10));
    }
    return c;
}

/* Collision bits for mask 0..63, packed into the eight contiguous tiaRead
 * collision bytes as two little-endian words. The old set_collisions() call
 * performed these byte ORs on every mask transition; the raster line is
 * composed before the 6507 resumes, so they can be accumulated locally and
 * written once at the end of draw_vector1(). */
static const unsigned int a26_coll_lo[64] = {
	0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000040, 0x00000080, 0x000000C0,
	0x00000000, 0x00008000, 0x00004000, 0x0000C000, 0x00000000, 0x00008040, 0x00004080, 0x0000C0C0,
	0x00000000, 0x00400000, 0x40000000, 0x40400000, 0x00000000, 0x00400040, 0x40000080, 0x404000C0,
	0x00000000, 0x00408000, 0x40004000, 0x4040C000, 0x00000000, 0x00408040, 0x40004080, 0x4040C0C0,
	0x00000000, 0x00800000, 0x80000000, 0x80800000, 0x00000000, 0x00800040, 0x80000080, 0x808000C0,
	0x00000000, 0x00808000, 0x80004000, 0x8080C000, 0x00000000, 0x00808040, 0x80004080, 0x8080C0C0,
	0x00000000, 0x00C00000, 0xC0000000, 0xC0C00000, 0x00000000, 0x00C00040, 0xC0000080, 0xC0C000C0,
	0x00000000, 0x00C08000, 0xC0004000, 0xC0C0C000, 0x00000000, 0x00C08040, 0xC0004080, 0xC0C0C0C0,
};
static const unsigned int a26_coll_hi[64] = {
	0x00000000, 0x00000000, 0x00000000, 0x80000000, 0x00000000, 0x00000000, 0x00000000, 0x80000000,
	0x00000000, 0x00000000, 0x00000000, 0x80000000, 0x40000000, 0x40000000, 0x40000000, 0xC0000000,
	0x00000000, 0x00000000, 0x00000000, 0x80000000, 0x00000040, 0x00000040, 0x00000040, 0x80000040,
	0x00004000, 0x00004000, 0x00004000, 0x80004000, 0x40004040, 0x40004040, 0x40004040, 0xC0004040,
	0x00000000, 0x00000000, 0x00000000, 0x80000000, 0x00000080, 0x00000080, 0x00000080, 0x80000080,
	0x00008000, 0x00008000, 0x00008000, 0x80008000, 0x40008080, 0x40008080, 0x40008080, 0xC0008080,
	0x00800000, 0x00800000, 0x00800000, 0x80800000, 0x008000C0, 0x008000C0, 0x008000C0, 0x808000C0,
	0x0080C000, 0x0080C000, 0x0080C000, 0x8080C000, 0x4080C0C0, 0x4080C0C0, 0x4080C0C0, 0xC080C0C0,
};

/* Pad selector per (ctrlpf&6)>>1 row, mask: 0=BG 1=PF 2=PL0 3=PL1 4=score-half. */
static const unsigned char a26_pad_sel[4][64] = {
	{0,2,3,2,2,2,2,2,3,2,3,2,2,2,2,2,1,2,3,2,2,2,2,2,3,2,3,2,2,2,2,2,1,2,3,2,2,2,2,2,3,2,3,2,2,2,2,2,1,2,3,2,2,2,2,2,3,2,3,2,2,2,2,2},
	{0,2,3,2,2,2,2,2,3,2,3,2,2,2,2,2,4,2,3,2,2,2,2,2,3,2,3,2,2,2,2,2,4,2,3,2,2,2,2,2,3,2,3,2,2,2,2,2,4,2,3,2,2,2,2,2,3,2,3,2,2,2,2,2},
	{0,2,3,2,2,2,2,2,3,2,3,2,2,2,2,2,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
	{0,2,3,2,2,2,2,2,3,2,3,2,2,2,2,2,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4},
};

void __attribute__((target("arm"),section(".iwram"),optimize("no-schedule-insns2"))) draw_vector1(unsigned int start_ptr)
{
	int i;
	int uct=0;
	int pending_unified_count=unified_count;
	BYTE pad=0;
	BYTE mask;
	BYTE last_mask=0xFF;
	int split80=0;
	unsigned int mask4,pad4,rep4,c32,bg_word,bg_pair;
	unsigned int coll_lo=0,coll_hi=0;
	/* c16 is always set before use: the first pixel always has mask !=
	 * last_mask (0xFF vs colvect masks <= 0x3F), and on later pixels an
	 * unchanged mask keeps the previously resolved value. The initializer
	 * silences a compiler false-positive that cannot see this invariant. */
	u16 c16 = 0, bg16, pl0c16, pl1c16, pf0c16;
	int k,whole;
	BYTE ctrlpf=ctrlpf_line_start;
	BYTE pl0col,pl1col,pf0col,colubk;
	u16 *dst=screen;
	unsigned int tv_ptr=start_ptr;
#ifdef A26_MODE4_RENDER
	BYTE dirty_pairs[81];
	unsigned int mode4_line_base;
	unsigned int pair_index;
	unsigned int dirty_pair_count=0;
	unsigned int last_dirty_pair=81;
#endif

#ifdef A26_MODE4_RENDER
	mode4_line_base=tv_ptr-35;
#endif
	
	/* Use starting changes */
	while(uct < pending_unified_count && unified[uct].x<0) {
		if (unified[uct].type == 4) ctrlpf=(BYTE)unified[uct].val;
		use_unified_change(&unified[uct++]);
	}
	pl0col=pl[0].col; pl1col=pl[1].col; pf0col=pf[0].col; colubk=tiaWrite[COLUBK];
	bg16=out_color[colubk]; pl0c16=out_color[pl0col]; pl1c16=out_color[pl1col]; pf0c16=out_color[pf0col];
	bg_word=(unsigned int)colubk|((unsigned int)colubk<<8)|((unsigned int)colubk<<16)|((unsigned int)colubk<<24);
	bg_pair=(unsigned int)bg16|((unsigned int)bg16<<16);

	i=0;
	while (i < tv_width) {
	/* Match the original one-event-per-pixel rule. */
	if (uct < pending_unified_count && unified[uct].x == i) {
		if (unified[uct].type == 4) ctrlpf=(BYTE)unified[uct].val;
		use_unified_change(&unified[uct++]);
		pl0col=pl[0].col; pl1col=pl[1].col; pf0col=pf[0].col; colubk=tiaWrite[COLUBK];
		bg16=out_color[colubk]; pl0c16=out_color[pl0col]; pl1c16=out_color[pl1col]; pf0c16=out_color[pf0col];
		bg_word=(unsigned int)colubk|((unsigned int)colubk<<8)|((unsigned int)colubk<<16)|((unsigned int)colubk<<24);
		bg_pair=(unsigned int)bg16|((unsigned int)bg16<<16);
		/* Colors/score mode changed: the cached resolved pixel is stale. */
		last_mask=0xFF;
	}
	{
		int next_x = tv_width;
		if (uct < pending_unified_count) {
			int ux = unified[uct].x;
			if (ux < i) ux = i;
			if (ux < next_x) next_x = ux;
		}
		if (next_x <= i) next_x = i + 1;
		/* Score mode changes the playfield color at pixel 80 even when the
		 * collision mask does not. End the segment there and invalidate. */
		if ((ctrlpf & 0x02) && i < 80 && next_x > 80) {
			next_x=80;
			split80=1;
		}
		while (i < next_x) {
		int run=0;
		/* Four consecutive empty mask bytes all resolve to the background
		 * color. Both buffers are 32-bit aligned in this case, so compare
		 * and update a whole word instead of four byte loads/stores. */
		if ((((unsigned)i) & 3)==0 && i+4 <= next_x) {
			mask4=*(unsigned int *)(colvect+i);
			if (mask4==0) {
				pad4=bg_word;
				if (*(unsigned int *)(bscreen+tv_ptr) != pad4) {
					*(unsigned int *)(bscreen+tv_ptr)=pad4;
#ifndef A26_MODE4_RENDER
					c32=bg_pair;
					*(unsigned int *)(dst+tv_ptr)=c32;
					*(unsigned int *)(dst+tv_ptr+2)=c32;
#else
					bscreen[tv_ptr]=colubk; bscreen[tv_ptr+1]=colubk;
					bscreen[tv_ptr+2]=colubk; bscreen[tv_ptr+3]=colubk;
					for(k=0;k<4;++k) {
						pair_index=(i+k)>>1;
						if(pair_index!=last_dirty_pair) {
							dirty_pairs[dirty_pair_count++]=(BYTE)pair_index;
							last_dirty_pair=pair_index;
						}
					}
#endif
				}
				i+=4;
				tv_ptr+=4;
				continue;
			} else {
				BYTE m=(BYTE)mask4;
				mask=m;
				/* The low 24 bits are adjacent-byte differences. */
				rep4=mask4^(mask4>>8);
				run=((rep4<<8)==0) ? 4 : 1;
			}
		}
	if (!run) { mask=colvect[i]; run=1; }
	/* One guard drives both collision accumulation and color resolution.
	 * Color events set last_mask to an impossible value so the first pixel
	 * after them re-resolves; repeating a collision OR is harmless. */
	if (mask != last_mask) {
		last_mask=mask;
		/* colvect contains only the six object bits defined in collisio.h. */
		coll_lo |= a26_coll_lo[mask];
		coll_hi |= a26_coll_hi[mask];
	{
		int sel = a26_pad_sel[(ctrlpf>>1)&3][mask];
		if (sel == 4) {
			if (i > 79) { pad=pl1col; c16=pl1c16; }
			else { pad=pl0col; c16=pl0c16; }
		} else if (sel == 1) {
			pad=pf0col; c16=pf0c16;
		} else if (sel == 2) {
			pad=pl0col; c16=pl0c16;
		} else if (sel == 3) {
			pad=pl1col; c16=pl1c16;
		} else {
			pad=colubk; c16=bg16;
		}
	}
	}

	if (run==4) {
		pad4=(unsigned int)pad|((unsigned int)pad<<8)|
		     ((unsigned int)pad<<16)|((unsigned int)pad<<24);
		*(unsigned int *)(bscreen+tv_ptr)=pad4;
#ifndef A26_MODE4_RENDER
		c32=(unsigned int)c16|((unsigned int)c16<<16);
		*(unsigned int *)(dst+tv_ptr)=c32;
		*(unsigned int *)(dst+tv_ptr+2)=c32;
#else
		for(k=0;k<4;++k) {
			pair_index=(i+k)>>1;
			if(pair_index!=last_dirty_pair) {
				dirty_pairs[dirty_pair_count++]=(BYTE)pair_index;
				last_dirty_pair=pair_index;
			}
		}
#endif
		tv_ptr+=4;
		i+=4;
	} else {
		bscreen[tv_ptr]=pad;
#ifdef A26_MODE4_RENDER
		pair_index=i>>1;
		if(pair_index!=last_dirty_pair) {
			dirty_pairs[dirty_pair_count++]=(BYTE)pair_index;
			last_dirty_pair=pair_index;
		}
#else
		dst[tv_ptr]=c16;
#endif
		tv_ptr++;
		i++;
	}
		}
	if (split80) {
		last_mask=0xFF;
		split80=0;
	}
	}
	}
#ifdef A26_MODE4_RENDER
	for(pair_index=0;pair_index<dirty_pair_count;pair_index++) {
		unsigned int pixel=mode4_line_base+35+((unsigned int)dirty_pairs[pair_index]<<1);
		((volatile u16 *)0x06000000)[pixel>>1]=
			(u16)bscreen[pixel] | ((u16)bscreen[pixel+1]<<8);
	}
#endif
	/* Publish the accumulated collision bits before the 6507 resumes. */
	*(unsigned int *)tiaRead |= coll_lo;
	*(unsigned int *)(tiaRead+4) |= coll_hi;
	while(uct < pending_unified_count)
	use_unified_change(&unified[uct++]);
	unified_count=0;
}

/* Used for when running in frame skipping mode */
extern unsigned int a26_mask_dirty; /* defined below (compose-skip stamp) */

static void __attribute__((always_inline)) update_registers(void)
{
	int i,num;
	int changed=0;

	/* Playfield */
		if(pf_change_count[0]) {
			for(i=0 ; i < pf_change_count[0]; i++)
			use_pfraster_change( &pf[0], &pf_change[0][i]);
			pf_change_count[0]=0;
			changed=1;
		}

	/* Player graphics */
	for(num=0; num < 2; num ++) {
		if(pl_change_count[num]) {
			for(i=0 ; i < pl_change_count[num]; i++)
			use_plraster_change( &pl[num], &pl_change[num][i]);
			pl_change_count[num]=0;
			changed=1;
		}
	}

	/* Unified */
	if(unified_count) {
		for(i=0; i< unified_count; i++)
		use_unified_change(&unified[i]);
		unified_count=0;
		changed=1;
	}
	/* Modified in this repository: drained changes alter the masks, so
	 * the next compose must not be skipped as "nothing changed". */
	if(changed) a26_mask_dirty++;
}



/* Collision-only pass for lines that are composed but not rendered
 * (scaled-out rows, frame-skip frames, overscan): OR the same mask
 * tables draw_vector1 uses, over every pixel (idempotent, so the
 * per-run change guard there is not needed) and publish identically.
 * colvect must already be composed by tv_raster1(). */
static void __attribute__((target("arm"))) collide_only(void)
{
	unsigned int lo=0, hi=0;
	int i;
	BYTE last=0xFF;
	const unsigned int *cw=(const unsigned int *)colvect;
	for (i=0; i<(tv_width>>2); i++) {
		unsigned int w = cw[i];
		if (w==0) {
			last = 0;
			continue;
		}
		if (w==0x20202020u) {	/* PF_MASK in every byte */
			if (last != PF_MASK) {
				last = PF_MASK;
				lo |= a26_coll_lo[PF_MASK];
				hi |= a26_coll_hi[PF_MASK];
			}
			continue;
		}
		{
			int k;
			for (k=0; k<4; k++) {
				BYTE mask = (BYTE)(w >> (k*8));
				if (mask != last) {
					last = mask;
					lo |= a26_coll_lo[mask];
					hi |= a26_coll_hi[mask];
				}
			}
		}
	}
	for (i=(tv_width&~3); i<tv_width; i++) {
		BYTE mask = colvect[i];
		if (mask != last) {
			last = mask;
			lo |= a26_coll_lo[mask];
			hi |= a26_coll_hi[mask];
		}
	}
	*(unsigned int *)tiaRead |= lo;
	*(unsigned int *)(tiaRead+4) |= hi;
}

/* The PF bits in colvect are current when no PF register change has
 * been queued since the last compose (rendered or not). Cleared by
 * init_tia (vmachine.c) on hardware/ROM reset. */
int pf_mask_valid;
unsigned int a26_mask_dirty;
static unsigned int mask_composed_seq;

/* Compose + collide a line without rendering it (ROM-resident: the
 * IWRAM tv_raster path stays small). If nothing mask-relevant changed
 * since the last compose (no queued PF/PL changes and no direct
 * mask-register writes), the collisions from that line already
 * latched identically, so the compose is skipped entirely. */
static void __attribute__((target("arm"))) compose_collide_line(int line)
{
	if (pf_mask_valid && pf_change_count[0]==0 && pl_change_count[0]==0 &&
	    pl_change_count[1]==0 && a26_mask_dirty==mask_composed_seq) {
		/* Nothing mask-relevant changed since the last compose (color
		 * unified changes do not affect masks): the collisions from
		 * that line already latched identically. Still drain queues
		 * for the next rendered line. */
		update_registers();
		mask_composed_seq=a26_mask_dirty;
		return;
	}
	reset_vector();
	tv_raster1(line);
	collide_only();
	update_registers();
	pf_mask_valid=1;
	mask_composed_seq=a26_mask_dirty;
}

/* Main raster function, will have switches for different magsteps */
/* ARM: the hot caller is do_screen() (ARM); avoids an ARM->Thumb veneer per
 * raster line. Called rarely from the Thumb decWrite() on WSYNC only. */
void __attribute__((target("arm"),section(".iwram"))) tv_raster( int line ){
	if(!atari_render_frame) {
		/* Frame-skip renderer: no pixels, but collisions still latch. */
		compose_collide_line(line);
		ctrlpf_line_start=tiaWrite[CTRLPF];
		return;
	}

	/* One-pass squash path (e25691a renderer), or native centered 1:1 path. */
	if (app_data.scaling) {
		u16 scaled_ptr;
		int line_max;
		const u16 *line_table;
		if (app_data.scaling == 2) {
			/* PAL-fit: full tv_height minus bottom 10 -> 160 rows. */
			line_table = a26_line_ptr_pal; line_max = 222 - 10;
		} else {
			/* Original 0.2.14 k=5->4 NTSC scaling. */
			line_table = a26_line_ptr; line_max = 195;
		}
		if (line < 0 || line >= line_max) {
			compose_collide_line(line);
			ctrlpf_line_start=tiaWrite[CTRLPF];
			return;
		}
		scaled_ptr=line_table[line];
		/* A skipped row has no VRAM output, but compose it anyway so
		   collisions latch and register state stays correct. Row 157
		   (source line 193) is encoded as skipped. */
		if (scaled_ptr == 0xFFFFu) {
			compose_collide_line(line);
		} else {
			reset_vector();
			tv_raster1(line);
			pf_mask_valid=1;
			mask_composed_seq=a26_mask_dirty;
			draw_vector1(scaled_ptr);
		}
	} else if (line>=16 && line<176) {
		reset_vector();
		tv_raster1(line);
		pf_mask_valid=1;
		mask_composed_seq=a26_mask_dirty;
		draw_vector1(line_ptr);
	} else {
		/* Overscan/non-visible lines still compose and collide. */
		compose_collide_line(line);
	}
	ctrlpf_line_start=tiaWrite[CTRLPF];
}




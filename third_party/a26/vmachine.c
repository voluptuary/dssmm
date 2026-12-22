/* Original project: 2600 GBA / x2600 Virtual VCS; GPL-3.0, see COPYING. DSSMM modification: align TIA byte arrays consumed through word accesses. Date: 2026-12-18. */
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
   The virtual machine. Contains the RIOT timer code, and hardware
   initialisation.
*/

#include <stdio.h>
#include "types.h"
#include "address.h"
#include "resource.h"
#include "display.h"
#include "raster.h"
#include "cpu.h"
#include "misc.h"
#include "collisio.h"
#include "mouse.h"

/* The Rom define might need altering for paged carts */
BYTE cartram[256] __attribute__((section(".sbss")));
BYTE cart[32768] __attribute__((section(".sbss")));
BYTE theRom[4096];
BYTE theRam[128];
BYTE tiaRead[0x0e] __attribute__((aligned(4)));
BYTE tiaWrite[0x2d] __attribute__((aligned(4)));
BYTE tiaAudioLast[6];
BYTE tiaRasterLast[12];
BYTE ctrlpf_line_start;

/* These don't strictly need so much space */
BYTE riotRead[0x298] __attribute__((section(".sbss")));
BYTE riotWrite[0x298] __attribute__((section(".sbss")));

/* 
Hardware addresses not programmer accessible 
*/

/* Set if processor is reset */
int reset_flag=0;

/* The timer resolution, can be 1,8,64,1024 */
int timer_res=32;
int timer_count=0;
int timer_clks=0;
extern int beamadj;

/* Electron beam position */
int beam_origin, beam_offset, ebeamy, sbeamx;
#define ebeamx (beam_origin + beam_offset)

/* The state of the electron beam */
#define VSYNCSTATE 1
#define VBLANKSTATE 2
#define HSYNCSTATE 4
#define DRAWSTATE 8
#define OVERSTATE 16
int vbeam_state; /* 1 2 8 or 16 */
int hbeam_state; /* 4 8 or 16 */

/* The tv size, varies with PAL/NTSC */
int tv_width, tv_height, tv_vsync, tv_vblank,
    tv_overscan, tv_frame, tv_hertz, tv_hsync;

/* A running beam uses the next edge as its origin. A stopped beam uses
 * an origin before horizontal blanking (-68), keeping its offset positive. */
void __attribute__((section(".iwram"))) update_beam_edge(void)
{
	int origin;
	if (vbeam_state == OVERSTATE || hbeam_state == OVERSTATE)
		origin = -512;
	else
		origin = hbeam_state == HSYNCSTATE ? 0 : tv_width;
	beam_offset += beam_origin - origin;
	beam_origin = origin;
}

/* The PlayField structure */
struct PlayField {
	BYTE pf0,pf1,pf2,ref,col;
} pf[2];  

BYTE keypad[8];

CLOCK paddle_clock_base;

/* The player variables */
struct Player {
    int x;
    BYTE grp;
	BYTE hmm;
	BYTE vdel;
	BYTE vdel_flag;
	BYTE col;
	BYTE nusize;
	BYTE reflect;
	BYTE mask;
} pl[2];

/* The element used in display lists */
struct RasterChange {
    short x;     /* Position at which change happened */
    unsigned char type;  /* Type of change */
	unsigned char val;   /* Value of change */
};

/* The various display lists */
struct RasterChange pl_change[2][80] __attribute__((section(".sbss")));
struct RasterChange pf_change[1][80] __attribute__((section(".sbss")));
struct RasterChange unified[80] __attribute__((section(".sbss")));

/* The display list counters */
int pl_change_count[2], pf_change_count[1], unified_count;

/* The missile an ball positions */
struct Missile {
    int x;
	BYTE hmm;
    BYTE enabled;
    BYTE width;
	BYTE vdel;
	BYTE vdel_flag;
    BYTE col;
	BYTE mask;
} ml[3];

/* Device independent screen initialisations */
void init_screen(void)
{
	/* Set the electron beam to the top left */
	beam_offset=-tv_hsync-beam_origin; ebeamy=0;
	vbeam_state=VSYNCSTATE;
	hbeam_state=OVERSTATE;

	tv_vsync=3;
	tv_hsync=68;

	tv_width=160; tv_overscan=30; tv_vblank=40;
	/* tv_height is only the beam's overscan safety bound: a frame ends on
	 * the game's VSYNC. tv_frame/tv_hertz are legacy hints and are never
	 * read by the beam logic. */
	tv_height=222;
	tv_frame=312; tv_hertz=60;
	update_beam_edge();

}

/* Initialise the RIOT */
void init_riot(void)
{
	int i;
	/* Wipe the RAM */
	for(i=0;i<0x80;i++) theRam[i]=0;

	/* Set the timer to zero */
	riotRead[INTIM]=0;

	/* Set the joysticks and switches to input */
	riotWrite[SWACNT]=0;
	riotWrite[SWBCNT]=0;

	/* Centre the joysticks */
	riotRead[SWCHA]=0xff;
	riotRead[SWCHB]=0x0b;

	/* Set the counter resolution */
	atari_timer_reset();
}

/* Initialise the television interface adaptor (TIA) */
void init_tia(void)
{
	int i;
	tia_audio_init();
	tiaWrite[CTRLPF]=0x00;
	ctrlpf_line_start=0;
	for(i = 0; i < 6; i++)
		tiaAudioLast[i]=0;
	/* Shadow only value setters; GRP writes also latch delayed graphics
	 * from current state, so identical GRP writes must still enqueue. */
	tiaRasterLast[0]=0xf2; tiaRasterLast[1]=0xf4;
	tiaRasterLast[2]=pf[0].col; tiaRasterLast[3]=0x12;
	tiaRasterLast[4]=pf[0].pf0; tiaRasterLast[5]=pf[0].pf1;
	tiaRasterLast[6]=pf[0].pf2; tiaRasterLast[7]=pf[0].ref;
	for(i = 0; i < 2; i++){
		pl[i].col = 0xf2;
		pl[i].hmm = 0x0;
		pl[i].x = 0x0;
		pl[i].nusize=0;
		pl[i].grp=0;
		pl[i].vdel=0;
		pl[i].vdel_flag=0;
		pl_change_count[i]=0;
	}
	pl[0].mask=PL0_MASK;
	pl[1].mask=PL1_MASK;
	ml[0].mask=ML0_MASK;
	ml[1].mask=ML1_MASK;
	reset_collisions();

	pf_change_count[0]=0;
	pf_mask_valid=0;	/* colvect PF bits are stale after a TIA reset */
	unified_count=0;
	for(i=0;i<3;i++){
	ml[i].enabled=0;
	}

	pl[1].col=0xf4;
	/* GRP shadows: last written bytes and the values the delayed-graphics
	 * latches most recently captured. A repeated GRP write may be skipped
	 * only when its latch would recapture the already-latched value. */
	tiaRasterLast[8]=pl[0].grp; tiaRasterLast[9]=pl[1].grp;
	tiaRasterLast[10]=pl[1].vdel; tiaRasterLast[11]=pl[0].vdel;
	tiaWrite[COLUPF]=0xf6;
	tiaWrite[COLUBK]=0x12;
	tiaWrite[VBLANK]=0;
	tiaRead[INPT4]=0x80;
	tiaRead[INPT5]=0x80;
}


/* Main hardware startup */
void init_hardware(void)
{
	int i;

	init_screen();
	init_riot();
	init_tia();
	for(i=0; i<8; i++) keypad[i]=0;
	if (app_data.left == PADDLE) {
		init_mouse();
		mouse_sensitivity(app_data.pad_sens*10);
	}

	init_cpu(0xfffc);
}


/* Do a raster change */
void do_raster_change(int i, int type, int val, struct RasterChange *rc)
{
	rc->x=ebeamx+beamadj;
	rc->type=type;
	rc->val=val;
}

/* Do a raster change on the unified list */
void __attribute__((section(".iwram"))) do_unified_change(int type, int val)
{
	if ((unsigned)unified_count >= 80) return;
	unified[unified_count].x=ebeamx+beamadj;
	unified[unified_count].type=type;
	unified[unified_count].val=val;
	unified_count++;
}

/* Do a player raster change */
void __attribute__((section(".iwram"))) do_plraster_change(int i, int type, int val)
{
	int plc;
	if ((unsigned)i >= 2) return;
	plc=pl_change_count[i];

	if ((unsigned)plc < 80) {
		do_raster_change(i, type, val, &pl_change[i][plc]);
		if (type == 1) pl_change[i][plc].x-=3;
		pl_change_count[i]++;
	}
}

/* Do a playfield raster change */
void __attribute__((section(".iwram"))) do_pfraster_change(int i, int type, int val)
{
	int pfc;
	if (i != 0) return;
	pfc=pf_change_count[i];
	/*
	if(ebeamy>=100) {
	printf("Raster change i=%d, x=%d, type=%d, val=%d\n",
	i, ebeamx+beamadj, type, val);
	show();
	}
	*/
	if ((unsigned)pfc < 80) {
		do_raster_change(i, type, val, &pf_change[i][pfc]);
		pf_change_count[i]++;
	}
}


/* Use a unified change */
void __attribute__((section(".iwram"))) use_unified_change( struct RasterChange *rc)
{
	switch(rc->type) {
	case 0:
		/* PL0 colour */
		pl[0].col=rc->val;
		break;
	case 1:
		/* PL1 colour */
		pl[1].col=rc->val;
		break;
	case 2:
		/* PF colour */
		pf[0].col=rc->val;
		break;
	case 3:
		/* BK colour */
		tiaWrite[COLUBK]=rc->val;
		break;
	case 4:
		/* CTRLPF score/priority: draw_vector1 keeps its own per-x
		   timeline; tiaWrite already holds the CPU's latest value. */
		break;
	}
}

/* Use a playfield change */
void __attribute__((section(".iwram"))) use_pfraster_change( struct PlayField *pl, struct RasterChange *rc)
{
	switch(rc->type) {
	case 0:
		/* PF0 */
		pl->pf0=rc->val;
		break;
	case 1:
		/* PF1 */
		pl->pf1=rc->val;
		break;
	case 2:
		/* PF2 */
		pl->pf2=rc->val;
		break;
	case 3:
		/* Reflection */
		pl->ref=rc->val;
		break;
	}
}

/* Use a player change */
void __attribute__((section(".iwram"))) use_plraster_change( struct Player *pl, struct RasterChange *rc)
{
	switch(rc->type) {
	case 0:
		/* GRP */
		pl->grp=rc->val;
		break;
	case 1:
		pl->vdel=pl->grp;
		break;
	}
}

/*
   Called when the timer is set .
   Note that res is the bit shift, not absolute value.
   Assumes that any timer interval set will last longer than the instruction
   setting it.
*/
/* Main screen logic */
void __attribute__((target("arm"),section(".iwram"))) do_screen(int clks)
{
	int in_draw = (vbeam_state == DRAWSTATE);
	if (vbeam_state == OVERSTATE || hbeam_state == OVERSTATE) return;
	beam_offset += clks * 3;
	if (hbeam_state == HSYNCSTATE) {
		if (beam_offset >= 0) {
			hbeam_state = DRAWSTATE;
			beam_origin = tv_width;
			beam_offset -= tv_width;
			if (in_draw) {
				/* Copy across left playfield mask to right playfield */
				pf[1].pf0=pf[0].pf0;
				pf[1].pf1=pf[0].pf1;
				pf[1].pf2=pf[0].pf2;
				pf[1].col=pf[0].col;
			}
		}
		return;
	}
	if (beam_offset >= 0) {
		/* Insert hsync stuff here */
		sbeamx=ebeamx;
		beam_offset-=(tv_hsync+tv_width);
		tv_raster(ebeamy);
		if (in_draw) {
			ebeamy++;
			if (ebeamy >= tv_height + tv_overscan) {
				vbeam_state=OVERSTATE;
				ebeamy=0;
			}
		}
		hbeam_state=HSYNCSTATE;
		update_beam_edge();
	}
}


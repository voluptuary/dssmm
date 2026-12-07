/*****************************************************************************

   This file is part of Virtual VCS, the Atari 2600 Emulator
   ===================================================

   Copyright 1996 Alex Hornby. For contributions see the file CREDITS.
   Modified 1996 by Daniel Boris

   This software is distributed under the terms of the GNU General Public
   License. This is free software with ABSOLUTELY NO WARRANTY.

   See the file COPYING for Details.

   $Id: display.c,v 1.23 1996/03/21 15:52:38 alex Exp $
******************************************************************************/

/*
   Display handling code.
*/

#include <stdio.h>
#include <stdlib.h>

#include "types.h"
#include "config.h"
#include "vmachine.h"
#include "tia_audio.h"
#include "address.h"
#include "files.h"
#include "colours.h"
#include "keyboard.h"
#include "resource.h"
#include "misc.h"
//#include "dos.h"

#define VGA256		0x13
#define TEXT_MODE	0x03
#define PALETTE_MASK      0x3c6
#define PALETTE_REGISTER  0x3c8
#define PALETTE_DATA	  0x3c9
typedef unsigned short u16;
//unsigned char *screen=(char *)0xA0000000L;
u16* screen 		=(u16*)0x6000000;
int screen_num;
unsigned long white,black;
#define RGB(r,g,b) ((r >> 3) << 10) | ((g >> 3) << 5) | ((b >> 3));
/* The pointer to the graphics buffer */
/* vscreen is unused; put_image() is a no-op. */

extern uint16_t color[256];

/* The width and height of the buffer */
int vwidth,vheight;


/* The refresh skipping counter */
int tv_counter=0;
int redraw_flag=1;
static unsigned pace_frame=1;
static unsigned pace_budget=0;
int atari_render_frame;

static int should_render_frame(void) {
	if (app_data.renderer == 1)
		return (tv_counter % 3) != 0;
	if (app_data.renderer == 2)
		return (tv_counter % 3) == 2;
	if (app_data.renderer == 3)
		return (tv_counter % 5) == 4;
	return 1;
}

void atari_update_render(void) {
	atari_render_frame = should_render_frame();
}

void set_palette(int index,BYTE red,BYTE green,BYTE blue)
{
//color[index]=colortable[index];
color[index]=RGB(red, green, blue);
#ifdef A26_MODE4_RENDER
	((volatile u16 *)0x05000000)[index]=(u16)color[index];
#endif
//color[index]=red<<10 | blue<<5 | green;
/*	outportb(0x3c6,0xff);
	outportb(0x3c8,index);
	outportb(0x3c9,red);
	outportb(0x3c9,green);
	outportb(0x3c9,blue); */
}

void setmode(int vmode)
{
/*	union REGS regs;

	regs.h.ah = 0;
	regs.h.al = vmode;
	int86(0x10, &regs, &regs); */
}


/** PUTIMAGE: macro copying image buffer into a window ********/
void put_image(void)
{
//		memcpy(&screen[0],&vscreen[0],64000);
}

/* Set up the colormap */
void create_cmap(void)
{
	int i;
	BYTE red,green,blue;

	/* Initialise parts of the colors array */
	for(i=0; i< 256; i++)
	{
		blue  = (BYTE)((colortable[i] & 0xff0000)>> 16);
		green = (BYTE)((colortable[i] & 0x00ff00)>> 8);
		red = (BYTE)(colortable[i] & 0x0000ff);
		/*red=red;
		green=green;
		blue=blue; */
		set_palette(i,red,green,blue);
	}
}

/* Create the main application shell */
static void create_window()
{
	int i;
		create_cmap();
		/*
	vwidth=tv_width;
	vheight=tv_height+tv_overscan;
	if (!app_data.debug) {
		init_keyboard();
		create_cmap();
	}
*/
	vwidth=240;
	vheight=160;
}

void tv_off(void)
{
	/* #ifdef VERBOSE
	  printf("Switching off...\n");
	#endif
	if (!app_data.debug) {
//		Set_Old_Int9();
	}
	free(vscreen);
	setmode(TEXT_MODE); */
}

/* The main initialiser for the X stuff */
int tv_on()
{
	atari_update_render();
	/* long i;

   // Get the basic colors 
	white=0;
	black=15;
	if (!app_data.debug) {
		setmode(VGA256);
	} */
	create_window();
	tv_clear_pixel_cache();
	/* #ifdef VERBOSE
	   printf("OK\n  Allocating screen buffer...");
	#endif
	vscreen=(BYTE *)malloc(64000);
	//memset(vscreen,0,64000);
	if(!vscreen) {
		#ifdef VERBOSE
			printf("FAILED\n");
		#endif
	return(0);
	} */
	return(1); 
}

/* The graceful shut down for the X stuff */


/* Translates a 2600 color into is X pixel value */
/* BYTE tv_color(BYTE b)
{
	if(app_data.private)
	return (b >> 1);
	else
	return colors[(b >> 1)].pixel;
}  */

/* Displays the 2600 screen display */
void tv_display(void)
{
	if(app_data.audio==A26_AUDIO_PCM)
		tia_audio_refill();
	{
		volatile uint16_t *tm1d=(volatile uint16_t *)0x04000104;
		volatile uint16_t *tm1cnt=(volatile uint16_t *)0x04000106;
		static unsigned started;
		static uint16_t last;
		uint16_t now=*tm1d;
		if(!started) {
			volatile uint16_t *tm0d=(volatile uint16_t *)0x04000100;
			volatile uint16_t *tm0cnt=(volatile uint16_t *)0x04000102;
			*tm0d=0;
			*tm0cnt=0;
			*tm0d=(uint16_t)(0xffffu-1023u);
			*tm0cnt=0x0080;
			*tm1cnt=0;
			*tm1cnt=0x0086;
			last=now=*tm1d;
			started=1;
		}
		uint16_t elapsed=(uint16_t)(now-last);
		last=now;
		if(elapsed>=516) {
			pace_budget=0;
			pace_frame=1;
		} else {
			pace_budget++;
			pace_frame=0;
		}
	}
	if (!app_data.debug) {
		put_image();
	}
	tv_counter++;
	atari_update_render();
}


/* Put one pixel to the image buffer. Used mainly for debugging */
void tv_putpixel(int x, int y,BYTE value)
{
	//BYTE *p;

	//x=x<<1;
//	screen[x+y*240]=color[value];
	//*(p)=512;
	//*(p+1)=value;
}








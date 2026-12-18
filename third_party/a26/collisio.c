/* Original project: 2600 GBA / x2600 Virtual VCS; GPL-3.0, see COPYING. DSSMM modification: align collision storage for raster word accesses. Date: 2026-12-18. */
/*****************************************************************************

   This file is part of x2600, the Atari 2600 Emulator
   ===================================================
   
   Copyright 1996 Alex Hornby. For contributions see the file CREDITS.

   This software is distributed under the terms of the GNU General Public
   License. This is free software with ABSOLUTELY NO WARRANTY.
   
   See the file COPYING for Details.
   
   $Id: collision.c,v 1.2 1996/03/21 16:36:01 alex Exp $
******************************************************************************/

/* The 2600 collision detection code */

#include "types.h"
#include "address.h"
#include "vmachine.h"

/*
  There are 6 different objects on the screen. Each takes one bit of the 
  collision vector.
  Bit 0: Player 0
  Bit 1: Player 1
  Bit 2: Missile 0
  Bit 3: Missile 1
  Bit 4: Ball
  Bit 5: Playfield
*/

#define PL0_MASK 0x01
#define PL1_MASK 0x02
#define ML0_MASK 0x04
#define ML1_MASK 0x08
#define BL_MASK 0x10
#define PF_MASK 0x20

BYTE colvect[256] __attribute__((aligned(4)));


/* Resets the collision registers of the tia */
void reset_collisions(void)
{
	int i;
	for(i=CXM0P; i<INPT0; i++)
	tiaRead[i]=0;
}

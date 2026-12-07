// COMPILED

//#include <dos.h>
//#include <bios.h>
#include <stdio.h>
#include <math.h>


static int paddle_pos=320;
static int paddle_frame=-1;
extern int tv_counter;

int init_mouse() {
/*	union REGS inregs,outregs;

	inregs.x.ax = 0x00; // subfunction 0: reset
	int86(0x33, &inregs, &outregs);
	return(outregs.x.ax);    // return overall success/failure */
	paddle_pos=320;
	paddle_frame=-1;
	return 1;
}

/* Games read INPT0 many times per frame while timing the capacitor
   discharge. Update the digital paddle only once per dumped frame, or
   those reads race the position to an edge before the timing loop ends. */
void mouse_paddle_poll() {
	unsigned keys=*(volatile unsigned short*)0x04000130;
	if (tv_counter == paddle_frame)
		return;
	paddle_frame = tv_counter;
	if(!(keys & 32u)) paddle_pos-=6;   /* KEY_LEFT  */
	if(!(keys & 16u)) paddle_pos+=6;   /* KEY_RIGHT */
	if(paddle_pos < 0) paddle_pos=0;
	if(paddle_pos > 639) paddle_pos=639;
}

int	mouse_position() {
	return paddle_pos;
}

int mouse_button() {
	/* A or B is the paddle button (KEY_A=1, KEY_B=2). KEYINPUT is
	   active-low, so a pressed bit reads 0; either bit alone must count. */
	unsigned keys=*(volatile unsigned short*)0x04000130;
	return (keys & 3u) != 3u;
}

void mouse_sensitivity(int sens) {
	/* union REGS inregs,outregs;

	inregs.x.bx = sens;
	inregs.x.cx = sens;
	inregs.x.dx = 1;
	inregs.x.ax = 0x1A;
	int86(0x33, &inregs, &outregs); */
}


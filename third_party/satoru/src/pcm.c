#include "includes.h"

//A sample of the game played from the ROM through Direct Sound A, for a game whose own way does not sound right
//here (gamespecific.s hack_pcm: 3D Pocket Pool). Timer 0 takes a sample out of the FIFO, timer 1 counts 16 of
//them and asks for the next 16 (8 bytes of the ROM). The FIFO always has 12 samples (1.5 ms) in hand, so nothing is
//heard of an interrupt that comes late, and it all takes no DMA channel (the display has them)

typedef struct
{
	const u8 *src;		//the next byte: two samples, the high one first
	const u8 *vol;		//the driver's volume table: 256 bytes, through which the bytes go
	s16 left;		//bytes to go; below 0: silence, to empty the FIFO
	u16 ptr;		//+10: gamespecific.s _D3_pcm: the driver's own source pointer
	u8 on;			//+12: the game's sample was taken over (it may have ended here already)
	u8 pad2;
	u16 wait;		//+14: gamespecific.s _D3_pcm
	s8 level[16];		//what goes to the FIFO for a sample of 4 bits
} pcm_state_t;
extern pcm_state_t PCM_STATE;	//equates.h

#define SGCNT_H (*(vu16*)0x4000082)
#define SGCNT_L (*(vu16*)0x4000080)
#define FIFO_A (*(vu32*)0x40000A0)
#define TM0 (*(vu32*)0x4000100)
#define TM1 (*(vu32*)0x4000104)

static void pcm_stop(void)
{
	TM1 = 0;
	TM0 = 0;
	SGCNT_H = 0x0802;	//FIFO A emptied and off, the GB channels at 100 %
}

__attribute__((optimize("O2"))) static void pcm_fill(pcm_state_t *p)
{
	const u8 *src = p->src, *vol = p->vol;
	const u8 *level = (const u8*)p->level;
	int i, left = p->left;
	for (i = 4; i; i--)
	{
		u32 b, w = 0;
		if (left > 0)
		{
			b = vol[*src++];
			w = level[b >> 4] | level[b & 15] << 8;
			b = vol[*src++];
			w |= level[b >> 4] << 16 | level[b & 15] << 24;
		}
		FIFO_A = w;
		left -= 2;
	}
	p->src = src;
	p->left = left;
}

//pcm_irq, 16 samples later: the same again, or pcm_stop, in gamespecific.s: there it takes nothing of the stack

//left: the driver's count, bytes less 8; reload: what it gives TIMA, which counts at 32768 Hz up to 256. 8 bytes are
//played in these ticks and the 2048 cycles until its interrupt starts the timer again
void pcm_start(const u8 *src, const u8 *vol, int left, int reload)
{
	pcm_state_t *p = &PCM_STATE;
	int i, v = SGCNT_L;
	pcm_stop();
	p->src = src;
	p->vol = vol;
	p->left = (left + 8) & ~1;
	v = ((v & 7) > (v >> 4 & 7) ? v & 7 : v >> 4 & 7) + 1;
	for (i = 0; i < 16; i++)	//as loud as channel 3: 8 of the mixer's 1024 levels from one value to the next; here 1 is 2
		p->level[i] = (2 * i - 15) * v >> 1;
	p->on = 1;
	SGCNT_H = 0x0B02;		//FIFO A: emptied, both sides, 50 %, timer 0
	for (i = 0; i < 3; i++) FIFO_A = 0;
	pcm_fill(p);
	TM1 = 0x00C40000 | (0x10000 - 16);
	TM0 = 0x00800000 | (0x10000 - (256 - reload + 4) * 32);
}

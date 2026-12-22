#include "includes.h"

//MBC7 (Kirby Tilt 'n' Tumble, Command Master): the registers at $A000-$AFFF once $0A is written
//to $0000 and $40 to $4000 (mappers.s MBC7_R/MBC7_W; bits 4-7 of the address select one):
//  $Ax0x write $55 erases the accelerometer latch ($8000), then $Ax1x write $AA latches it
//  $Ax2x/$Ax3x X low/high, $Ax4x/$Ax5x Y low/high: $81D0 level, about $70 for 1 g
//  $Ax8x the EEPROM's pins: bit 7 CS, bit 6 CLK, bit 1 DI, bit 0 DO (read)
//The EEPROM is a 93LC56 (128 16-bit words) or, in Command Master, a 93LC66 (256 words), driven
//like mGBA's model: on a rising CLK edge with CS high, a 1 starts a command, then 2 opcode bits and
//8 address bits; READ shifts 16 bits out on DO (after a 0), WRITE/WRAL take 16 bits in, ERASE and
//ERAL fill with $FF, and EWEN/EWDS allow/forbid writes. Words are big-endian in the save, as in
//dumps of the cart and in mGBA. The save is XGB_SRAM (sramsize 5, 512 bytes, as MBC2's RAM).
//
//Tilt: the GBA has no accelerometer. The D-pad tilts the cart and is hidden from the game, unless
//R is held, which gives the game the D-pad (Kirby looks around the stage with it, and picks a
//file). Command Master is a D-pad game: there the D-pad goes to the game, and R + D-pad tilts.
//The tilt ramps towards the D-pad's direction (TILT_STEP per frame) so that it acts like an analog
//sensor; it is sampled whenever the game latches it. While the D-pad tilts, B also flicks the cart
//(a short jolt towards the player, FLICK_FRAMES latches): that makes Kirby jump. B still goes to the
//game too (it does nothing in Kirby's stages; A would spoil the "hold flat, press A" calibration).
//
//EverDrive GBA Pro (make VARIANT=everdrive_tilt) with its tilt sensor switched on for the ROM: the cart
//answers like the GBA tilt carts (Koro Koro Puzzle, Yoshi Topsy-Turvy): $55 to $0E008000 and $AA
//to $0E008100 latch, bit 7 of $0E008300 is "ready", X and Y are 12 bits at $8200/$8300 and
//$8400/$8500. Reads from $0E008000 up are the sensor's, writes go to the 32KB of SRAM below it:
//the latch writes land on SRAM $0000 and $0100, which are put back. Measured on a GBA (edtilt,
//Invert Tilt off): level about $3C0, right side down X falls, top away Y rises, both like the
//MBC7's; 45 degrees about $80 (MBC7: $50 by TILT_MAX, about $70 for 1 g), so the sensor's
//distance from level is halved. Then the sensor tilts, the D-pad goes to the game, and B still
//flicks.

#define CS 0x80
#define CLK 0x40
#define DI 0x02
#define DO 0x01

enum
{
	IDLE = 0, COMMAND = 1, DATA_OUT = 2,
	EWDS = 0x10, WRAL = 0x11, ERAL = 0x12, EWEN = 0x13,
	WRITE = 0x14, READ = 0x18, ERASE = 0x1C
};

#define LEVEL 0x81D0
#define TILT_MAX 0x50			//about 45 degrees
#define TILT_STEP 6			//frames to full tilt: TILT_MAX / TILT_STEP
#define FLICK 0x70			//B: Y jolt (1 g)
#define FLICK_FRAMES 3

#define FLAG_CMASTER 1			//93LC66 EEPROM, D-pad to the game (mbc7_joypad in mappers.s)
#define FLAG_SENSOR 2			//a real tilt sensor (EverDrive GBA Pro): the D-pad is the game's

#define SENSOR_LEVEL 0x3C0
#define SENSOR_SHIFT 1			//sensor distance from level >> 1 = MBC7 distance

typedef struct
{
	u8 bank;		//0 (MBC7map)
	u8 access;		//1 bit 0: $0A at $0000, bit 1: $40 at $4000 (MBC7ramen, MBC7ramb)
	u8 pins;		//2 the EEPROM pins as last written, DO as driven (MBC7_R)
	u8 state;		//3
	u8 address;		//4
	u8 bits;		//5 bits shifted in or still to shift out
	u16 sr;			//6
	u8 writable;	//8
	u8 erased;		//9 $55 seen: the next $AA latches
	u8 flags;		//10 FLAG_CMASTER (mbc7_joypad)
	u8 flick;		//11 latches since B went down
	s16 tilt_x;		//12 current tilt, ramped towards the D-pad
	s16 tilt_y;		//14
	u32 frame;		//16 GB frame of the last latch
	u8 latched[4];	//20 X low, X high, Y low, Y high (MBC7_R)
	u32 spare[2];	//24
} mbc7_state;

#define st ((mbc7_state*)mapperstate)

//EverDrive GBA Pro tilt sensor at $0E008000 (see above)? Reads there are the sensor's, writes go to
//the SRAM below: a byte written at $8300 does not read back there but at $0300. Both are checked,
//so a save chip that ignores the write (flash) is not taken for the sensor. SRAM is left as it was.
int ed_tilt_present(void)
{
#if EVERDRIVE_TILT
	vu8 *sram = MEM_SRAM;
	u8 lo = sram[0x0300], hi = sram[0x8300], back, below;
	if ((hi & 0xF0) != 0x80)
	{
		return 0;		//the sensor's high X byte: $80 | 4 bits
	}
	sram[0x8300] = hi ^ 0x7F;
	back = sram[0x8300];
	below = sram[0x0300];
	sram[0x0300] = lo;		//where the write went with the sensor (or a 32KB mirror)
	if (back == hi && below == (u8)(hi ^ 0x7F))
	{
		return 1;
	}
	sram[0x8300] = hi;		//64KB of SRAM
	sram[0x0300] = lo;
#endif
	return 0;
}

#if EVERDRIVE_TILT
static void sensor_read(int *x, int *y)
{
	vu8 *sram = MEM_SRAM;
	u8 b0 = sram[0x0000], b1 = sram[0x0100];
	int n = 256;
	sram[0x8000] = 0x55;	//(also SRAM $0000)
	sram[0x8100] = 0xAA;	//(also SRAM $0100)
	while (!(sram[0x8300] & 0x80) && --n);
	*x = sram[0x8200] | (sram[0x8300] & 0x0F) << 8;
	*y = sram[0x8400] | (sram[0x8500] & 0x0F) << 8;
	sram[0x0000] = b0;
	sram[0x0100] = b1;
}
#endif

//after a state is loaded (MBC7restore): the sensor is this cart's, not the state's
void mbc7_restore(void)
{
	st->flags = (st->flags & ~FLAG_SENSOR) | (ed_tilt_present() ? FLAG_SENSOR : 0);
}

void mbc7_reset(const u8 *header)
{
	//(mapperstate is cleared by loadcart)
	if (memcmp(header + 0x134, "CMASTER", 8) == 0)
	{
		st->flags = FLAG_CMASTER;
	}
	if (ed_tilt_present())
	{
		st->flags |= FLAG_SENSOR;
	}
	st->latched[0] = st->latched[2] = 0x00;
	st->latched[1] = st->latched[3] = 0x80;
}

static int ramp(int value, int target, int step)
{
	if (value < target)
	{
		value += step;
		return value > target ? target : value;
	}
	value -= step;
	return value < target ? target : value;
}

static void latch(u32 keys, u32 frame)
{
	u32 frames = frame - st->frame;
	st->frame = frame;
	if (frames > 8)
	{
		frames = 8;		//first latch, a loaded state, or a game that latches rarely
	}
	int step = TILT_STEP * frames;
	int tx = 0, ty = 0, jolt = 0;
	int other = (keys & R_BTN) != 0;	//R: the D-pad goes to the game (no screen mode keys with a tilt cart)
	if ((st->flags & FLAG_SENSOR) || other == (st->flags & FLAG_CMASTER))
	{
		if (!(st->flags & FLAG_SENSOR))
		{
			tx = (keys & RIGHT) ? TILT_MAX : (keys & LEFT) ? -TILT_MAX : 0;
			ty = (keys & DOWN) ? TILT_MAX : (keys & UP) ? -TILT_MAX : 0;
		}
		if (keys & B_BTN)
		{
			if (st->flick < FLICK_FRAMES)
			{
				st->flick++;
				jolt = FLICK;
			}
		}
		else
		{
			st->flick = 0;
		}
	}
	st->tilt_x = ramp(st->tilt_x, tx, step);
	st->tilt_y = ramp(st->tilt_y, ty, step);
	u32 x = LEVEL - st->tilt_x;			//right side down: X falls
	u32 y = LEVEL - st->tilt_y - jolt;	//top away from the player (D-pad up): Y rises
#if EVERDRIVE_TILT
	if (st->flags & FLAG_SENSOR)
	{
		int sx, sy;
		sensor_read(&sx, &sy);
		x = LEVEL + ((sx - SENSOR_LEVEL) >> SENSOR_SHIFT);
		y = LEVEL + ((sy - SENSOR_LEVEL) >> SENSOR_SHIFT) - jolt;
	}
#endif
	st->latched[0] = x;
	st->latched[1] = x >> 8;
	st->latched[2] = y;
	st->latched[3] = y >> 8;
}

//returns -1, or the EEPROM bytes changed: count << 16 | first (mappers.s copies them through sramwptr)
static int eeprom(u32 value, u8 *rom)
{
	u32 old = st->pins;
	int words = (st->flags & FLAG_CMASTER) ? 256 : 128;
	int changed = -1;
	int i;
	value |= DO;		//released: pulled high
	if (!(old & CS) && (value & CS))
	{
		st->state = IDLE;
	}
	if (!(old & CLK) && (value & CLK))
	{
		if (st->state == COMMAND || st->state == WRITE || st->state == WRAL)
		{
			st->sr = st->sr << 1 | ((value & DI) >> 1);
			st->bits++;
		}
		switch (st->state)
		{
		case IDLE:
			if (value & DI)
			{
				st->state = COMMAND;
				st->bits = 0;
				st->sr = 0;
			}
			break;
		case COMMAND:
			if (st->bits == 10)
			{
				//2 opcode bits, 8 address bits (00: the top 2 address bits extend the opcode)
				int op = 0x10 | ((st->sr >> 6) & 0xF);
				if (op & 0xC)
				{
					op &= ~3;
				}
				st->state = op;
				st->bits = 0;
				st->address = st->sr & (words - 1);
			}
			break;
		case DATA_OUT:
			if (!(st->sr & 0x8000))
			{
				value &= ~DO;
			}
			st->sr <<= 1;
			if (--st->bits == 0)
			{
				st->state = IDLE;
			}
			break;
		}
		switch (st->state)
		{
		case EWEN:
			st->writable = 1;
			st->state = IDLE;
			break;
		case EWDS:
			st->writable = 0;
			st->state = IDLE;
			break;
		case WRITE:
			if (st->bits == 16)
			{
				if (st->writable)
				{
					rom[st->address * 2] = st->sr >> 8;
					rom[st->address * 2 + 1] = st->sr;
					changed = 2 << 16 | st->address * 2;
				}
				st->state = IDLE;
			}
			break;
		case ERASE:
			if (st->writable)
			{
				rom[st->address * 2] = 0xFF;
				rom[st->address * 2 + 1] = 0xFF;
				changed = 2 << 16 | st->address * 2;
			}
			st->state = IDLE;
			break;
		case READ:
			st->bits = 16;
			st->sr = rom[st->address * 2] << 8 | rom[st->address * 2 + 1];
			st->state = DATA_OUT;
			value &= ~DO;		//the dummy 0 before the data
			break;
		case WRAL:
			if (st->bits == 16)
			{
				if (st->writable)
				{
					for (i = 0; i < words; i++)
					{
						rom[i * 2] = st->sr >> 8;
						rom[i * 2 + 1] = st->sr;
					}
					changed = words * 2 << 16;
				}
				st->state = IDLE;
			}
			break;
		case ERAL:
			if (st->writable)
			{
				memset(rom, 0xFF, words * 2);
				changed = words * 2 << 16;
			}
			st->state = IDLE;
			break;
		}
	}
	else if ((value & CS) && (old & CLK) && !(value & CLK))
	{
		value = (value & ~DO) | (old & DO);	//DO holds while the clock falls
	}
	st->pins = value;
	return changed;
}

//$Ax0x, $Ax1x and $Ax8x writes (mappers.s MBC7_W). keys: the GBA's (XGBjoypad), frame: the GB frame
int mbc7_write(u32 value, u32 reg, u32 keys, u32 frame, u8 *save)
{
	switch (reg)
	{
	case 0x00:
		st->erased = (value == 0x55);
		if (st->erased)
		{
			st->latched[0] = st->latched[2] = 0x00;
			st->latched[1] = st->latched[3] = 0x80;
		}
		return -1;
	case 0x10:
		if (value == 0xAA && st->erased)
		{
			latch(keys, frame);
		}
		st->erased = 0;
		return -1;
	default:
		return eeprom(value, save);
	}
}

//Originally from MiGoomba by Michele Primavera (https://github.com/michyprima/migoomba).
#include "includes.h"
#include "rtcmenu.h"

//HuC-3 (Robopon, Pocket Family GB 2, ...): besides ROM/RAM banking, writing $0B/$0C/$0D to
//$0000-$1FFF makes $A000 a port to a 4-bit controller with a clock (mGBA's model):
//  mode $0B: a write sets the command (high nibble) and its argument (low nibble)
//  mode $0C: a read returns $80 | the command, with a read's result in the low nibble
//  mode $0D: a write runs the command; a read returns $FF (ready)
//Commands work on 256 nibbles: 1x reads the nibble at the index (then index+1), 3x writes x there
//(then index+1), 4x/5x set the index's low/high nibble, 60 copies the clock (minutes 10-12, days
//13-15) to 00-05, 61 copies 00-05 to the clock. The clock counts emulated frames. What the game
//sets it to is kept in the save like MBC3's (rtc.c rtc_slot_store: minutes, days); the first use
//after start takes it back, plus the time the GBA cart's clock has run since (without one, the
//running clock is kept once a minute, so it doesn't go back at the next start).

#define HUC3_MODE_IN 0x0B
#define HUC3_MODE_OUT 0x0C
#define HUC3_MODE_COMMIT 0x0D
#define FRAMES_PER_MINUTE 3584		//59.73 Hz

EWRAM_BSS u8 huc3_regs[256];
EWRAM_BSS u8 huc3_index;
EWRAM_BSS u8 huc3_value;
EWRAM_BSS u32 huc3_frame;			//frametotal when the clock was last brought up to date
EWRAM_BSS u8 huc3_started;			//huc3_frame is set (frametotal is reset after the mapper), and
					//the setting kept in the save taken back

void huc3_reset(void)
{
	memset(huc3_regs, 0, sizeof(huc3_regs));
	huc3_index = 0;
	huc3_value = 0;
	huc3_started = 0;
}

const u8 *rtc_slot_this(void);			//rtc.c
void rtc_slot_store(const u8 *gba_time, const u8 *regs);
const u8 *rtc_gba_now(u8 *t);
u32 rtc_gba_seconds(const u8 *gba_time);

static u32 clock_minutes(void) { return huc3_regs[0x10] | huc3_regs[0x11] << 4 | huc3_regs[0x12] << 8; }
static u32 clock_days(void) { return huc3_regs[0x13] | huc3_regs[0x14] << 4 | huc3_regs[0x15] << 8; }
static void clock_put(u32 m, u32 d)
{
	d += m / 1440;
	m %= 1440;
	huc3_regs[0x10] = m & 0xF;
	huc3_regs[0x11] = (m >> 4) & 0xF;
	huc3_regs[0x12] = (m >> 8) & 0xF;
	huc3_regs[0x13] = d & 0xF;
	huc3_regs[0x14] = (d >> 4) & 0xF;
	huc3_regs[0x15] = (d >> 8) & 0xF;
}

static void huc3_persist(void)		//the clock into the save
{
	u8 t[8], r[5];
	u32 m = clock_minutes(), d = clock_days();
	r[0] = m; r[1] = m >> 8; r[2] = d; r[3] = d >> 8; r[4] = 0;
	rtc_slot_store(rtc_gba_now(t), r);
}

static void huc3_restore(void)		//first use since start: the setting kept in the save
{
	const u8 *slot = rtc_slot_this();
	if (slot)
	{
		u8 t[8];
		u32 then = slot[4] | slot[5] << 8 | slot[6] << 16 | (u32)slot[7] << 24, now = 0;
		u32 m = slot[8] | slot[9] << 8, d = slot[10] | slot[11] << 8;
		if (rtc_gba_now(t))
		{
			now = rtc_gba_seconds(t);
		}
		if (then && now > then)
		{
			m += (now - then) / 60;		//while it was off
		}
		clock_put(m % 1440, d + m / 1440);
	}
}

static void huc3_update_clock(void)
{
	s32 frames = (s32)(frametotal - huc3_frame);
	if (!huc3_started)
	{
		huc3_restore();
	}
	if (!huc3_started || frames < 0)	//first use, or a loaded state put the frame count back
	{
		huc3_started = 1;
		huc3_frame = frametotal;
		return;
	}
	u32 minutes = frames / FRAMES_PER_MINUTE;
	if (minutes == 0)
	{
		return;
	}
	huc3_frame += minutes * FRAMES_PER_MINUTE;
	clock_put(clock_minutes() + minutes, clock_days());
	if (!rtc_present())		//no GBA clock to count the time while off: keep the running clock
	{
		const u8 *slot = rtc_slot_this();
		if (slot)
		{
			huc3_persist();
		}
	}
}

static void huc3_commit(void)
{
	int i;
	switch (huc3_value & 0x70)
	{
	case 0x10:	//read
		if ((huc3_index & 0xF8) == 0x10)
		{
			huc3_update_clock();
		}
		huc3_value = (huc3_value & 0xF0) | (huc3_regs[huc3_index] & 0xF);
		huc3_index++;
		break;
	case 0x30:	//write
		huc3_regs[huc3_index] = huc3_value & 0xF;
		huc3_index++;
		break;
	case 0x40:
		huc3_index = (huc3_index & 0xF0) | (huc3_value & 0xF);
		break;
	case 0x50:
		huc3_index = (huc3_index & 0x0F) | (huc3_value & 0xF) << 4;
		break;
	case 0x60:
		if ((huc3_value & 0xF) == 0)		//latch the clock
		{
			huc3_update_clock();
			for (i = 0; i < 6; i++)
			{
				huc3_regs[i] = huc3_regs[0x10 + i];
			}
		}
		else if ((huc3_value & 0xF) == 1)	//set the clock
		{
			for (i = 0; i < 6; i++)
			{
				huc3_regs[0x10 + i] = huc3_regs[i];
			}
			huc3_frame = frametotal;
			huc3_started = 1;
			huc3_persist();
		}
		huc3_value = 0xE1;
		break;
	}
}

void huc3_write(int value, int mode)
{
	if (mode == HUC3_MODE_IN)
	{
		huc3_value = 0x80 | value;
	}
	else if (mode == HUC3_MODE_COMMIT)
	{
		huc3_commit();
	}
}

int huc3_read(int mode)
{
	if (mode == HUC3_MODE_IN || mode == HUC3_MODE_OUT)
	{
		return 0x80 | huc3_value;
	}
	return 0xFF;
}

//clock menu (ui.c)
void huc3_menu_get(gclock_t *c)
{
	u32 m;
	huc3_update_clock();
	m = clock_minutes();
	c->h = m / 60 % 24;
	c->m = m % 60;
	c->s = 0;
	c->days = clock_days();
}

void huc3_menu_set(const gclock_t *c, const u8 *gba_time)
{
	u8 r[5];
	u32 m = (c->h % 24) * 60 + c->m % 60, d = c->days & 4095;
	huc3_update_clock();
	clock_put(m, d);
	huc3_frame = frametotal;
	huc3_started = 1;
	r[0] = m; r[1] = m >> 8; r[2] = d; r[3] = d >> 8; r[4] = 0;
	rtc_slot_store(gba_time, r);
}

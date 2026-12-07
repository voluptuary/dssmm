#include "includes.h"
#include "rtcmenu.h"

//Bandai TAMA5 (Game de Hakken!! Tamagotchi 3, header type $FD): the cart is driven through $A000
//(data, low nibble) and $A001 (register select). tama5.s (tama5init, tama5_W, tama5_R) handles
//register select, the ROM bank (registers 0-1) and the "ready" register $A; this file the rest:
//  registers 4/5: data to write (low/high nibble), 6/7: address high/low; writing 7 runs it:
//    address high 0-1: write the data to RAM[address & $1F], 2-3: RAM read (registers $C/$D
//    then read RAM[address] low/high nibble), 4-5: clock commands, 8-9: clock register access
//    (data low = register 0-$C, data high = value; address low 0/2/4/6 = page 0-3 write,
//    1/3/5/7 = read through register $C)
//The clock is a TAMA6 (RP5C01-like: page 0 = time and date, 1 = alarm, 24-hour and leap year,
//2-3 free; register $D = mode). Behaviour as in mGBA's GB core, except: a register read returns
//the selected page (mGBA: always page 0), the weekday advances by the days passed and 12-hour
//mode's PM bit counts 12 hours (mGBA: 24).
//
//All state lives where save states and battery saves keep it, nothing in .sbss:
//  mapperdata+0-7: registers 0-7, +8: register select, +9: clock stopped, +10: started,
//  +12: emulated time now (Unix seconds), +16: frametotal of +12, +20: GB dots into the second.
//  cart RAM (2KB, sramsize 1, so the normal 8KB save code keeps it; cart.s): $00-$1F the 32 bytes
//  of RAM, $20-$3F the 4 clock pages (16 nibbles each, two per byte), $40-$47 the time of the last
//  clock update (Unix seconds, 64-bit LE): the layout of mGBA's .sav for TAMA5.
//The clock runs on emulated time; at power-on it catches up with the time the GBA cart's clock
//(when there is one) has run since the last update. Without one, no time passes while off.

#define DOTS_PER_SECOND 4194304
#define DOTS_PER_FRAME 70224
#define UNIX_2000 946684800u

#define R_WLO 4
#define R_WHI 5
#define R_AHI 6
#define R_ALO 7
#define R_SEL 8
#define R_STOPPED 9
#define R_STARTED 10
#define R_NOW 12
#define R_FRAME 16
#define R_DOTS 20

#define IMG_PAGE 0x20
#define IMG_LATCH 0x40
#define IMG_END 0x48

//clock registers
enum { SEC1, SEC10, MIN1, MIN10, HOUR1, HOUR10, WEEK, DAY1, DAY10, MON1, MON10, YEAR1, YEAR10, PAGEREG };
#define H24 0xA		//page 1
#define LEAP 0xB	//page 1

static const u8 tama5_mask[32] = {	//what page 0 and page 1 registers keep
	0xF, 0x7, 0xF, 0x7, 0xF, 0x3, 0x7, 0xF, 0x3, 0xF, 0x1, 0xF, 0xF, 0x0, 0x0, 0x0,
	0x0, 0x0, 0xF, 0x7, 0xF, 0x3, 0x7, 0xF, 0x3, 0x0, 0x1, 0x3, 0x0, 0x0, 0x0, 0x0,
};
static const u16 days_to_month[14] = { 0, 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365 };

typedef struct
{
	u8 *img;	//cart RAM
	u8 *regs;	//mapperdata
	u32 dirty;	//changed cart RAM: first | (last + 1) << 8
} T5;

static u32 get32(const u8 *p)
{
	return p[0] | p[1] << 8 | p[2] << 16 | p[3] << 24;
}

static void put32(u8 *p, u32 v)
{
	p[0] = v;
	p[1] = v >> 8;
	p[2] = v >> 16;
	p[3] = v >> 24;
}

static void put(T5 *c, int off, int v)
{
	if (c->img[off] == (u8)v)
	{
		return;
	}
	c->img[off] = v;
	if (!c->dirty)
	{
		c->dirty = off | (off + 1) << 8;
	}
	else
	{
		if (off < (int)(c->dirty & 0xFF))
		{
			c->dirty = (c->dirty & ~0xFF) | off;
		}
		if (off + 1 > (int)(c->dirty >> 8))
		{
			c->dirty = (c->dirty & 0xFF) | (off + 1) << 8;
		}
	}
}

static int nib(T5 *c, int page, int reg)
{
	u8 b = c->img[IMG_PAGE + page * 8 + (reg >> 1)];
	return reg & 1 ? b >> 4 : b & 0xF;
}

static void setnib(T5 *c, int page, int reg, int v)
{
	int off = IMG_PAGE + page * 8 + (reg >> 1);
	u8 b = c->img[off];
	if (reg & 1)
	{
		b = (b & 0x0F) | (v & 0xF) << 4;
	}
	else
	{
		b = (b & 0xF0) | (v & 0xF);
	}
	put(c, off, b);
}

static void mode_and(T5 *c, int m)		//register $D (mode) of all 4 pages
{
	int p;
	for (p = 0; p < 4; p++)
	{
		setnib(c, p, PAGEREG, nib(c, p, PAGEREG) & m);
	}
}

static void mode_or(T5 *c, int m)
{
	int p;
	for (p = 0; p < 4; p++)
	{
		setnib(c, p, PAGEREG, nib(c, p, PAGEREG) | m);
	}
}

static u32 latch_time(T5 *c)
{
	return c->img[IMG_LATCH] | c->img[IMG_LATCH + 1] << 8 | c->img[IMG_LATCH + 2] << 16 | c->img[IMG_LATCH + 3] << 24;
}

static void set_latch_time(T5 *c, u32 t)
{
	int i;
	for (i = 0; i < 4; i++)
	{
		put(c, IMG_LATCH + i, (t >> (i * 8)) & 0xFF);
	}
	for (; i < 8; i++)
	{
		put(c, IMG_LATCH + i, 0);
	}
}

static int is_leap(int leap)
{
	return (leap & 3) == 0;
}

//emulated seconds since the last call, by frametotal (save states restore it with mapperdata)
static u32 tama5_now(u8 *regs)
{
	u32 now = get32(regs + R_NOW);
	s32 frames = (s32)(frametotal - get32(regs + R_FRAME));
	if (frames > 0)
	{
		u32 dots = get32(regs + R_DOTS);
		u32 secs = 0;
		while (frames > 0)	//in steps that fit 32 bits
		{
			s32 n = frames > 30000 ? 30000 : frames;
			dots += (u32)n * DOTS_PER_FRAME;
			secs += dots / DOTS_PER_SECOND;
			dots %= DOTS_PER_SECOND;
			frames -= n;
		}
		now += secs;
		put32(regs + R_NOW, now);
		put32(regs + R_DOTS, dots);
	}
	put32(regs + R_FRAME, frametotal);
	return now;
}

//first access since power-on or a reset (the save is loaded by then)
static void tama5_start(T5 *c)
{
	u8 *regs = c->regs;
	regs[R_STARTED] = 1;
	put32(regs + R_FRAME, frametotal);
	put32(regs + R_DOTS, 0);
	if (nib(c, 1, PAGEREG) == 0)	//new save: as a new cart
	{
		setnib(c, 1, PAGEREG, 1);
		setnib(c, 2, PAGEREG, 2);
		setnib(c, 3, PAGEREG, 3);
		regs[R_STOPPED] = 0;
		if (get32(regs + R_NOW) == 0)
		{
			put32(regs + R_NOW, UNIX_2000);
		}
		set_latch_time(c, get32(regs + R_NOW));
		return;
	}
	regs[R_STOPPED] = !(nib(c, 0, PAGEREG) & 8);
	setnib(c, 0, PAGEREG, nib(c, 0, PAGEREG) & 0xC);
	setnib(c, 1, PAGEREG, (nib(c, 1, PAGEREG) & 0xC) | 1);
	setnib(c, 2, PAGEREG, (nib(c, 2, PAGEREG) & 0xC) | 2);
	setnib(c, 3, PAGEREG, (nib(c, 3, PAGEREG) & 0xC) | 3);
	if (get32(regs + R_NOW) == 0)	//no GBA cart clock: go on from the last update
	{
		put32(regs + R_NOW, latch_time(c));
	}
}

static int day_of_year(int day, int month, int leap)
{
	if (month < 1 || month > 12)
	{
		return -1;
	}
	day += days_to_month[month];
	if (month > 2 && is_leap(leap))
	{
		day++;
	}
	return day;
}

//bring page 0 up to date (mGBA's _latchTAMA6Rtc, with the weekday counted from the days passed)
static void tama5_latch(T5 *c)
{
	u8 *regs = c->regs;
	u32 now = tama5_now(regs);
	u32 then = latch_time(c);
	s32 t, days, diff, day, month, year, leap, h24, hour10;
	if (now == then)
	{
		return;
	}
	set_latch_time(c, now);
	if (now < then || regs[R_STOPPED])	//time went back (an older save state), or stopped
	{
		return;
	}
	t = now - then;
	if (t > 0x7FFFFFFF / 2)
	{
		t = 0x7FFFFFFF / 2;
	}
	diff = nib(c, 0, SEC1) + nib(c, 0, SEC10) * 10 + t % 60;
	setnib(c, 0, SEC1, diff % 10);
	setnib(c, 0, SEC10, (diff % 60) / 10);
	t = t / 60 + diff / 60;

	diff = nib(c, 0, MIN1) + nib(c, 0, MIN10) * 10 + t % 60;
	setnib(c, 0, MIN1, diff % 10);
	setnib(c, 0, MIN10, (diff % 60) / 10);
	t = t / 60 + diff / 60;

	h24 = nib(c, 1, H24);
	hour10 = nib(c, 0, HOUR10);
	diff = nib(c, 0, HOUR1);
	if (h24)
	{
		diff += hour10 * 10;
	}
	else
	{
		diff += (hour10 & 1) * 10 + (hour10 & 2) * 6;	//bit 1: PM
	}
	diff += t % 24;
	if (h24)
	{
		setnib(c, 0, HOUR1, (diff % 24) % 10);
		setnib(c, 0, HOUR10, (diff % 24) / 10);
	}
	else
	{
		setnib(c, 0, HOUR1, (diff % 12) % 10);
		setnib(c, 0, HOUR10, (diff % 12) / 10 + ((diff / 12) & 1) * 2);
	}
	days = t / 24 + diff / 24;
	if (days == 0)
	{
		return;
	}

	day = nib(c, 0, DAY1) + nib(c, 0, DAY10) * 10;
	month = nib(c, 0, MON1) + nib(c, 0, MON10) * 10;
	year = nib(c, 0, YEAR1) + nib(c, 0, YEAR10) * 10;
	leap = nib(c, 1, LEAP);
	setnib(c, 0, WEEK, (nib(c, 0, WEEK) + days) % 7);
	diff = day_of_year(day, month, leap) + days;
	while (diff <= 0)	//(an invalid date)
	{
		diff += is_leap(leap) ? 366 : 365;
		year--;
		leap--;
	}
	while (diff > (is_leap(leap) ? 366 : 365))
	{
		diff -= is_leap(leap) ? 366 : 365;
		year++;
		leap++;
	}
	year = ((year % 100) + 100) % 100;
	leap &= 3;
	for (month = 1; month <= 12; month++)
	{
		int len = days_to_month[month + 1] - days_to_month[month] + (month == 2 && is_leap(leap));
		if (diff <= len)
		{
			break;
		}
		diff -= len;
	}
	setnib(c, 1, LEAP, leap);
	setnib(c, 0, DAY1, diff % 10);
	setnib(c, 0, DAY10, diff / 10);
	setnib(c, 0, MON1, month % 10);
	setnib(c, 0, MON10, month / 10);
	setnib(c, 0, YEAR1, year % 10);
	setnib(c, 0, YEAR10, year / 10);
}

//tama5.s tama5init: gba_time = the GBA cart clock (mapperdata+24, BCD: year, month, day,
//weekday, hours, minutes, seconds), or 0 without one
void tama5_init(const u8 *gba_time, u8 *regs)
{
	if (gba_time)
	{
		static const u16 month_days[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
		#define BCD(v) (((v) >> 4) * 10 + ((v) & 15))
		int y = BCD(gba_time[0]), m = BCD(gba_time[1] & 0x1F), d = BCD(gba_time[2] & 0x3F);
		u32 days;
		if (m < 1 || m > 12) m = 1;
		if (d < 1) d = 1;
		days = y * 365 + (y + 3) / 4 + month_days[m - 1] + d - 1;
		if (m > 2 && (y & 3) == 0) days++;
		put32(regs + R_NOW, UNIX_2000 + days * 86400 + BCD(gba_time[4] & 0x3F) * 3600
			+ BCD(gba_time[5] & 0x7F) * 60 + BCD(gba_time[6] & 0x7F));
	}
}

//$A000 write to register 7 (tama5.s stored it): runs the command. Returns the cart RAM bytes to
//write through to the save: (first | (last + 1) << 8) << 8, 0: none
u32 tama5_run(u8 *regs, u8 *cartram)
{
	T5 t5 = { cartram, regs, 0 }, *c = &t5;
	int addr, out;
	if (!regs[R_STARTED])
	{
		tama5_start(c);
	}
	addr = (regs[R_AHI] << 4 & 0x10) | regs[R_ALO];
	out = regs[R_WHI] << 4 | regs[R_WLO];
	switch (regs[R_AHI] >> 1)
	{
	case 0:		//RAM write
		put(c, addr, out);
		break;
	case 2:		//clock commands
		switch (addr)
		{
		case 0x00:	//stop
			regs[R_STOPPED] = 1;
			mode_and(c, 0x7);
			break;
		case 0x01:	//start
			tama5_latch(c);	//(the time up to now counts as stopped or running as it was)
			regs[R_STOPPED] = 0;
			setnib(c, 0, SEC1, 0);
			setnib(c, 0, SEC10, 0);
			mode_or(c, 0x8);
			break;
		case 0x04:	//minutes (BCD)
			setnib(c, 0, MIN1, out);
			setnib(c, 0, MIN10, out >> 4);
			break;
		case 0x05:	//hours (BCD)
			setnib(c, 0, HOUR1, out);
			setnib(c, 0, HOUR10, out >> 4);
			break;
		case 0x10:	//alarm off
			mode_and(c, 0xB);
			break;
		case 0x11:	//alarm on
			mode_or(c, 0x4);
			break;
		}
		break;
	case 4:		//clock register write
	{
		int r = regs[R_WLO];
		int v = regs[R_WHI];
		if (r >= PAGEREG)
		{
			break;
		}
		switch (regs[R_ALO])
		{
		case 0:
			tama5_latch(c);
			setnib(c, 0, r, v & tama5_mask[r]);
			break;
		case 2:
			setnib(c, 1, r, v & tama5_mask[r | 0x10]);
			break;
		case 4:
			setnib(c, 2, r, v);
			break;
		case 6:
			setnib(c, 3, r, v);
			break;
		}
		break;
	}
	}
	return c->dirty << 8;
}

//$A000 read, register $C or $D selected. Returns the value | the cart RAM to write through << 8
u32 tama5_read(u8 *regs, u8 *cartram)
{
	T5 t5 = { cartram, regs, 0 }, *c = &t5;
	int addr = (regs[R_AHI] << 4 & 0x10) | regs[R_ALO];
	int value = 0;
	int hi = regs[R_SEL] & 1;
	if (!regs[R_STARTED])
	{
		tama5_start(c);
	}
	switch (regs[R_AHI] >> 1)
	{
	case 1:		//RAM
		value = c->img[addr];
		break;
	case 2:		//clock commands: minutes, hours (BCD)
		tama5_latch(c);
		if (addr == 0x06)
		{
			value = nib(c, 0, MIN10) << 4 | nib(c, 0, MIN1);
		}
		else if (addr == 0x07)
		{
			value = nib(c, 0, HOUR10) << 4 | nib(c, 0, HOUR1);
		}
		else
		{
			value = addr;
		}
		break;
	case 4:		//clock register (low nibble only)
	{
		int r = regs[R_WLO];
		if (hi)
		{
			value = 0xF0;
			break;
		}
		tama5_latch(c);
		if (r > PAGEREG || !(regs[R_ALO] & 1))
		{
			value = r > PAGEREG ? 0 : 0xF0;
			break;
		}
		value = nib(c, regs[R_ALO] >> 1, r);
		break;
	}
	}
	if (hi)
	{
		value >>= 4;
	}
	return ((value | 0xF0) & 0xFF) | c->dirty << 8;
}

//clock menu (ui.c): page 0 as of now, in 24 hours; set writes it into the save. The menu took the
//cart RAM's live copy in GBA SRAM away from the game (backup_gb_sram, sram_owner 0) when it opened
//and puts the packed one back when it closes: then the packed save is changed (repack_this_sram),
//else (no flash cart save, or still the owner) the changed bytes are written through as the game's
//are (tama5.s tama5_menu_sync)
void tama5_menu_sync(u32 dirty);
static void tama5_menu_store(u32 dirty, int set)
{
	if (sram_owner != 0 && sram_owner == checksum_this())
	{
		tama5_menu_sync(dirty);
	}
	else if (set)
	{
		repack_this_sram();
	}
}
static u8 *tama5_cartram(void)
{
	return g_memmap_tbl[10] + 0xA000;
}

void tama5_menu_get(gclock_t *c)
{
	T5 t5 = { tama5_cartram(), mapperstate, 0 }, *t = &t5;
	int hour10;
	if (!mapperstate[R_STARTED])
	{
		tama5_start(t);
	}
	tama5_latch(t);
	tama5_menu_store(t->dirty << 8, 0);
	c->s = nib(t, 0, SEC1) + nib(t, 0, SEC10) * 10;
	c->m = nib(t, 0, MIN1) + nib(t, 0, MIN10) * 10;
	hour10 = nib(t, 0, HOUR10);
	if (nib(t, 1, H24))
	{
		c->h = nib(t, 0, HOUR1) + hour10 * 10;
	}
	else
	{
		c->h = nib(t, 0, HOUR1) + (hour10 & 1) * 10 + (hour10 & 2) * 6;
	}
	c->day = nib(t, 0, DAY1) + nib(t, 0, DAY10) * 10;
	c->month = nib(t, 0, MON1) + nib(t, 0, MON10) * 10;
	c->year = nib(t, 0, YEAR1) + nib(t, 0, YEAR10) * 10;
	c->wday = nib(t, 0, WEEK);
	c->stopped = mapperstate[R_STOPPED];
	if (c->s > 59) c->s = 0;
	if (c->m > 59) c->m = 0;
	if (c->h > 23) c->h = 0;
	if (c->day < 1 || c->day > 31) c->day = 1;
	if (c->month < 1 || c->month > 12) c->month = 1;
	if (c->year > 99) c->year = 0;
	if (c->wday > 6) c->wday = 0;
}

void tama5_menu_set(const gclock_t *c)
{
	T5 t5 = { tama5_cartram(), mapperstate, 0 }, *t = &t5;
	int h = c->h % 24;
	if (!mapperstate[R_STARTED])
	{
		tama5_start(t);
	}
	tama5_latch(t);		//(the latch time is now: the clock counts on from the new setting)
	setnib(t, 0, SEC1, c->s % 10);
	setnib(t, 0, SEC10, c->s / 10);
	setnib(t, 0, MIN1, c->m % 10);
	setnib(t, 0, MIN10, c->m / 10);
	if (nib(t, 1, H24))
	{
		setnib(t, 0, HOUR1, h % 10);
		setnib(t, 0, HOUR10, h / 10);
	}
	else
	{
		setnib(t, 0, HOUR1, (h % 12) % 10);
		setnib(t, 0, HOUR10, (h % 12) / 10 + (h >= 12) * 2);
	}
	setnib(t, 0, WEEK, c->wday % 7);
	setnib(t, 0, DAY1, c->day % 10);
	setnib(t, 0, DAY10, c->day / 10);
	setnib(t, 0, MON1, c->month % 10);
	setnib(t, 0, MON10, c->month / 10);
	setnib(t, 0, YEAR1, c->year % 10);
	setnib(t, 0, YEAR10, c->year / 10 % 10);
	setnib(t, 1, LEAP, c->year & 3);	//(years since a leap year)
	mapperstate[R_STOPPED] = c->stopped != 0;
	if (c->stopped)
	{
		mode_and(t, 0x7);
	}
	else
	{
		mode_or(t, 0x8);
	}
	tama5_menu_store(t->dirty << 8, 1);
}

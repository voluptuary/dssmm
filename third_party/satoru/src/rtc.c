#include "includes.h"

//MBC3 real-time clock (mappers.s: mbc3init, mbc3latchtime, mbc3rtc_W, mbc3rtc_R).
//
//The clock runs on emulated time, so the game measures it with its own timer as on hardware:
//one second is 4194304 GB dots (59.73 frames). It keeps the registers (seconds, minutes, hours,
//day 0-511, halt and day carry), the latched copy the game reads, and the time into the current
//second. It is brought up to date only when the game latches or writes it, one tick at a time
//while a register is out of range, otherwise all at once.
//
//At start it takes the time from the GBA cart's clock (when there is one): hours, minutes and
//seconds, and as day counter the days since 2000-01-01, so it keeps counting across power-offs.
//What the game sets the clock to is kept in the save (rtc_persist).

typedef unsigned long long u64;

#define DOTS_PER_SECOND 4194304
#define DOTS_PER_FRAME 70224

enum { RTC_S, RTC_M, RTC_H, RTC_DL, RTC_DH };

EWRAM_BSS u8 rtc_regs[5];	//S M H DL DH
EWRAM_BSS u8 rtc_latched[5];	//what $A000 reads (mappers.s)
EWRAM_BSS u32 rtc_sub;		//dots into the current second, as of rtc_t0
EWRAM_BSS u64 rtc_t0;		//emulated time (dots) the registers were last brought up to date

static const u8 rtc_mask[5] = { 0x3F, 0x3F, 0x1F, 0xFF, 0xC1 };

//emulated time: frame (counts at line 0), scanline, and the cycles left in the line (cycles
//register, CYCLE units) of cpl cycles a line (456, or 912 in double speed)
static u64 rtc_now(u32 frame, u32 line_cpl, s32 cycles)
{
	u32 scan = line_cpl & 0xFF;
	u32 cpl = line_cpl >> 8;
	s32 left = cycles >> 4;
	if (left < 0) left = 0;
	if ((u32)left > cpl) left = cpl;
	return (u64)frame * DOTS_PER_FRAME + scan * 456 + (cpl - left) * 456 / cpl;
}

static void rtc_tick(void)
{
	u8 *r = rtc_regs;
	if (++r[RTC_S] == 60)
	{
		r[RTC_S] = 0;
		if (++r[RTC_M] == 60)
		{
			r[RTC_M] = 0;
			if (++r[RTC_H] == 24)
			{
				r[RTC_H] = 0;
				if (++r[RTC_DL] == 0)
				{
					if (r[RTC_DH] & 1)
					{
						r[RTC_DH] = (r[RTC_DH] & ~1) | 0x80;	//day 511 -> 0: carry
					}
					else
					{
						r[RTC_DH] |= 1;
					}
				}
			}
			else if (r[RTC_H] == 32)
			{
				r[RTC_H] = 0;	//past the 5 bits: no day
			}
		}
		else if (r[RTC_M] == 64)
		{
			r[RTC_M] = 0;
		}
	}
	else if (r[RTC_S] == 64)
	{
		r[RTC_S] = 0;
	}
}

static void rtc_add_seconds(u32 n)
{
	u8 *r = rtc_regs;
	u32 day, total, days;
	//out of range values tick one by one until they are back in range (at most 64+64+32 ticks)
	while (n > 0 && (r[RTC_S] >= 60 || r[RTC_M] >= 60 || r[RTC_H] >= 24))
	{
		rtc_tick();
		n--;
	}
	if (n == 0)
	{
		return;
	}
	day = r[RTC_DL] | (r[RTC_DH] & 1) << 8;
	total = r[RTC_S] + 60 * r[RTC_M] + 3600 * r[RTC_H] + n % 86400;
	days = day + n / 86400 + total / 86400;
	total %= 86400;
	r[RTC_S] = total % 60;
	r[RTC_M] = total / 60 % 60;
	r[RTC_H] = total / 3600;
	if (days >= 512)
	{
		r[RTC_DH] |= 0x80;
		days &= 511;
	}
	r[RTC_DL] = days & 0xFF;
	r[RTC_DH] = (r[RTC_DH] & ~1) | (days >> 8);
}

static void rtc_update(u64 now)
{
	u64 elapsed;
	if (now < rtc_t0 || (rtc_regs[RTC_DH] & 0x40))	//time went back (reset), or halted
	{
		rtc_t0 = now;
		return;
	}
	elapsed = now - rtc_t0 + rtc_sub;
	rtc_t0 = now;
	rtc_sub = (u32)(elapsed % DOTS_PER_SECOND);
	elapsed /= DOTS_PER_SECOND;
	while (elapsed > 0)
	{
		u32 n = elapsed > 0x40000000 ? 0x40000000 : (u32)elapsed;
		rtc_add_seconds(n);
		elapsed -= n;
	}
}

//A game's clock setting is kept in the save: the config's spare bytes (rtc_slots, sram.c) hold, for
//the last two games that set their clock, the ROM checksum, the GBA cart's clock at that moment
//(seconds since 2000, 0 without a clock) and the registers. The first latch or write after start
//takes them back, plus the time the GBA's clock has run since.
#define RTC_SLOT 13
void rtc_persist(const u8 *gba_time);
EWRAM_BSS u8 rtc_slots[2 * RTC_SLOT];	//checksum, GBA seconds (both LE), S M H DL DH; [0] newest
EWRAM_BSS u32 rtc_boot_seconds;	//the GBA cart's clock at start (0: none)
EWRAM_BSS u8 rtc_restored;	//the saved setting has been looked for since start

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

static void rtc_restore(void)	//first access since start
{
	u32 sum = checksum_this();
	int i;
	rtc_restored = 1;
	for (i = 0; i < 2; i++)
	{
		const u8 *slot = rtc_slots + i * RTC_SLOT;
		if (get32(slot) == sum && sum != 0)
		{
			u32 then = get32(slot + 4);
			memcpy(rtc_regs, slot + 8, 5);
			if (!(rtc_regs[RTC_DH] & 0x40) && then && rtc_boot_seconds > then)
			{
				rtc_add_seconds(rtc_boot_seconds - then);	//while it was off
			}
			return;
		}
	}
}

//reg_value: -1 to latch, else register (8-12) << 8 | value
void rtc_access(u32 frame, u32 line_cpl, s32 cycles, s32 reg_value)
{
	if (!rtc_restored)
	{
		rtc_restore();
	}
	rtc_update(rtc_now(frame, line_cpl, cycles));
	if (reg_value < 0)
	{
		memcpy(rtc_latched, rtc_regs, 5);
		//no GBA clock to count the time while switched off: a game whose setting is kept gets its
		//running clock kept too, once a minute, so it doesn't go back at the next start
		if (!rtc_boot_seconds && rtc_regs[RTC_M] != rtc_slots[8 + RTC_M] && get32(rtc_slots) != 0
			&& get32(rtc_slots) == checksum_this())
		{
			rtc_persist(0);
		}
		return;
	}
	{
		int reg = (reg_value >> 8) - 8;
		if (reg < 0 || reg > 4)
		{
			return;
		}
		rtc_regs[reg] = reg_value & rtc_mask[reg];
		if (reg == RTC_S)
		{
			rtc_sub = 0;	//writing the seconds restarts the second
		}
	}
}

int rtc_present(void)	//mbc3init: does the GBA cart have a clock to start from?
{
#if RTCSUPPORT
	return rtc;
#else
	return 0;
#endif
}

static int bcd(int v)
{
	return (v >> 4) * 10 + (v & 15);
}

//the GBA cart clock as gettime leaves it in mapperdata+24 (year, month, day, weekday, hours,
//minutes, seconds; BCD): days since 2000-01-01, and the time of day in seconds
static u32 gba_days(const u8 *t)
{
	static const u16 month_days[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
	int y = bcd(t[0]), m = bcd(t[1] & 0x1F), d = bcd(t[2] & 0x3F);
	u32 days;
	if (m < 1 || m > 12) m = 1;
	if (d < 1) d = 1;
	days = y * 365 + (y + 3) / 4 + month_days[m - 1] + d - 1;
	if (m > 2 && (y & 3) == 0) days++;
	return days;
}

static u32 gba_seconds(const u8 *t)	//since 2000-01-01, +1 so that 0 means no clock
{
	return gba_days(t) * 86400 + bcd(t[4] & 0x3F) * 3600 + bcd(t[5] & 0x7F) * 60 + bcd(t[6] & 0x7F) + 1;
}

//mbc3init: gba_time = the GBA cart clock (mapperdata+24), or 0 without a clock
void rtc_init(const u8 *gba_time, u32 frame)
{
	memset(rtc_regs, 0, 5);
	rtc_sub = 0;
	rtc_t0 = (u64)frame * DOTS_PER_FRAME;
	rtc_restored = 0;
	rtc_boot_seconds = 0;
	if (gba_time)
	{
		u32 days = gba_days(gba_time);
		rtc_regs[RTC_S] = bcd(gba_time[6] & 0x7F) & 0x3F;
		rtc_regs[RTC_M] = bcd(gba_time[5] & 0x7F) & 0x3F;
		rtc_regs[RTC_H] = bcd(gba_time[4] & 0x3F) & 0x1F;
		rtc_regs[RTC_DL] = days & 0xFF;
		rtc_regs[RTC_DH] = (days >> 8) & 1;
		rtc_boot_seconds = gba_seconds(gba_time);
	}
	memcpy(rtc_latched, rtc_regs, 5);
}

//after the game wrote a clock register (mappers.s): keep the setting in the save. gba_time: the
//GBA cart clock now, or 0 without a clock
void rtc_persist(const u8 *gba_time)
{
	u32 sum = checksum_this();
	u8 *slot = rtc_slots;
	if (get32(rtc_slots + RTC_SLOT) == sum)
	{
		u8 t[RTC_SLOT];	//the other slot is this game's: make it the newest
		memcpy(t, rtc_slots + RTC_SLOT, RTC_SLOT);
		memcpy(rtc_slots + RTC_SLOT, rtc_slots, RTC_SLOT);
		memcpy(rtc_slots, t, RTC_SLOT);
	}
	else if (get32(rtc_slots) != sum)
	{
		memcpy(rtc_slots + RTC_SLOT, rtc_slots, RTC_SLOT);	//the newest becomes the older
	}
	put32(slot, sum);
	put32(slot + 4, gba_time ? gba_seconds(gba_time) : 0);
	memcpy(slot + 8, rtc_regs, 5);
	rtc_restored = 1;
	rtc_store_config();
}

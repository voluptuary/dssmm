#include "includes.h"
#include "rtcmenu.h"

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

//(inlined, as when rtc_access was its only caller: it runs at every clock latch and write)
static inline __attribute__((always_inline)) void rtc_update(u64 now)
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
//takes them back, plus the time the GBA's clock has run since. Each game's packed cart RAM keeps its
//setting too (sram.c rtc_rec), which comes back when the slots hold two other games (rtc_from_save).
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

//Games that fold the clock into their own start values (Pokemon Prism at every save and continue,
//Crystal Clear and Polished Crystal with the Crystal clock): started from the GBA cart's date
//(days since 2000) and time of day without a saved setting, their date jumps ahead by that much and
//Prism keeps the jump at once. Without a setting they start as on a new battery, at 0:00:00 day 0,
//and that setting is kept at once, so the time while switched off is counted from then on.
static const u32 rtc_fresh_games[] = {	//checksum_this_old (sram.c)
	0xAC53E286,	//Pokemon Prism
	0x8F201C43,	//Pokemon Crystal Clear
	0x63333CA7,	//Polished Crystal 3.2.3
};
static void rtc_fresh_battery(u32 sum);

//a slot of the running game: keyed by its key, or by an older version's (checksum_this_old, sram.c)
//if no other game's entry has that key (old_key_is_this), which slot_store then replaces
int old_key_is_this(void);	//sram.c
static __attribute__((noinline)) int key_is_this(u32 k)
{
	return k != 0 && (k == checksum_this() || (k == checksum_this_old() && old_key_is_this()));
}

static inline __attribute__((always_inline)) void rtc_restore(void)	//first access since start
{
	int i;
	rtc_restored = 1;
	for (i = 0; i < 2; i++)
	{
		const u8 *slot = rtc_slots + i * RTC_SLOT;
		if (key_is_this(get32(slot)))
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
	if (rtc_boot_seconds)
	{
		rtc_fresh_battery(checksum_this_old());	//rtc_fresh_games: keys of the 16KB part alone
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
		if (!rtc_boot_seconds && rtc_regs[RTC_M] != rtc_slots[8 + RTC_M] && key_is_this(get32(rtc_slots)))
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
	return rtc == 1;	//bit 1: switched off in the clock menu (a cart whose clock is wrong)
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

//a game's clock setting in the slots (GBA seconds then, 5 registers: sram.c packs it with the game's
//cart RAM), or 0
const u8 *rtc_setting_of(u32 sum)
{
	int i;
	for (i = 0; i < 2 && sum != 0; i++)
	{
		if (get32(rtc_slots + i * RTC_SLOT) == sum)
		{
			return rtc_slots + i * RTC_SLOT + 4;
		}
	}
	return 0;
}

//the slot holding this game's clock setting, or 0
const u8 *rtc_slot_this(void)
{
	int i;
	for (i = 0; i < 2; i++)
	{
		if (key_is_this(get32(rtc_slots + i * RTC_SLOT)))
		{
			return rtc_slots + i * RTC_SLOT;
		}
	}
	return 0;
}

u32 rtc_gba_seconds(const u8 *gba_time)	//huc3.c: the GBA cart clock in seconds since 2000, +1
{
	return gba_seconds(gba_time);
}

//keep a clock setting (5 bytes: MBC3 S M H DL DH, HuC-3 minutes and days) in the save (inlined:
//rtc_persist runs at every clock register write). Not during the Auto SGB border's dry run: it runs
//without the packed cart RAM (cart.s), so without its clock record. A slot written there would stand
//for the game at the restart in GBC mode and keep rtc_from_save from taking the record (Pokemon
//Gold/Silver lost their clock when a third clock game had pushed their slot out)
static inline __attribute__((always_inline)) void slot_store(u32 gba_seconds_then, const u8 *regs)
{
	u32 sum = checksum_this();
	u8 *slot = rtc_slots;
	if (_autoborderstate == 1)
	{
		return;
	}
	if (key_is_this(get32(rtc_slots + RTC_SLOT)))
	{
		u8 t[RTC_SLOT];	//the other slot is this game's: make it the newest
		memcpy(t, rtc_slots + RTC_SLOT, RTC_SLOT);
		memcpy(rtc_slots + RTC_SLOT, rtc_slots, RTC_SLOT);
		memcpy(rtc_slots, t, RTC_SLOT);
	}
	else if (!key_is_this(get32(rtc_slots)))
	{
		memcpy(rtc_slots + RTC_SLOT, rtc_slots, RTC_SLOT);	//the newest becomes the older
	}
	put32(slot, sum);
	put32(slot + 4, gba_seconds_then);
	memcpy(slot + 8, regs, 5);
	rtc_store_config();
}

//after the game wrote a clock register (mappers.s): keep the setting in the save. gba_time: the
//GBA cart clock now, or 0 without a clock
void rtc_persist(const u8 *gba_time)
{
	slot_store(gba_time ? gba_seconds(gba_time) : 0, rtc_regs);
	rtc_restored = 1;
}

static void rtc_fresh_battery(u32 sum)	//rtc_restore: no setting kept for this game
{
	int i;
	for (i = 0; i < (int)(sizeof(rtc_fresh_games) / sizeof(rtc_fresh_games[0])); i++)
	{
		if (rtc_fresh_games[i] == sum)
		{
			memset(rtc_regs, 0, 5);		//as at rtc_init's frame: rtc_update counts from there
			rtc_sub = 0;
			slot_store(rtc_boot_seconds, rtc_regs);
			return;
		}
	}
}

//get_saved_sram: the setting kept with this game's packed cart RAM (GBA seconds then, 5 registers)
//goes back into the slots, as the newest, unless they hold one for this game
void rtc_from_save(const u8 *rec)
{
	if (!rtc_slot_this())
	{
		slot_store(get32(rec), rec + 4);
	}
}

void rtc_slot_store(const u8 *gba_time, const u8 *regs)	//huc3.c
{
	slot_store(gba_time ? gba_seconds(gba_time) : 0, regs);
}

//Clock menu (ui.c rtc_menu): the game is paused at a frame's end, so "now" is the frame count
//(never before the time the clock was last brought up to date, which may be in this frame).
static u64 menu_now(void)
{
	u64 now = (u64)frametotal * DOTS_PER_FRAME;
	return now > rtc_t0 ? now : rtc_t0;
}

void rtc_menu_get(gclock_t *c)
{
	if (!rtc_restored)
	{
		rtc_restore();
	}
	rtc_update(menu_now());
	c->s = rtc_regs[RTC_S];
	c->m = rtc_regs[RTC_M];
	c->h = rtc_regs[RTC_H];
	c->days = rtc_regs[RTC_DL] | (rtc_regs[RTC_DH] & 1) << 8;
	c->stopped = (rtc_regs[RTC_DH] >> 6) & 1;
	c->carry = rtc_regs[RTC_DH] >> 7;
}

void rtc_menu_set(const gclock_t *c, const u8 *gba_time)
{
	if (!rtc_restored)
	{
		rtc_restore();
	}
	rtc_update(menu_now());		//(from now on it counts from the new setting)
	rtc_regs[RTC_S] = c->s % 60;
	rtc_regs[RTC_M] = c->m % 60;
	rtc_regs[RTC_H] = c->h % 24;
	rtc_regs[RTC_DL] = c->days & 0xFF;
	rtc_regs[RTC_DH] = (c->days >> 8 & 1) | (c->stopped ? 0x40 : 0) | (c->carry ? 0x80 : 0);
	rtc_sub = 0;
	memcpy(rtc_latched, rtc_regs, 5);
	rtc_persist(gba_time);
}

int clock_kind(void)
{
	switch (INSTANT_PAGES[0][0x147])
	{
	case 0x0F: case 0x10: return CLK_MBC3;
	case 0xFE: return CLK_HUC3;
	case 0xFD: return CLK_TAMA5;
	}
	return CLK_NONE;
}

//the GBA cart clock into t (gettime: year, month, day, weekday, hours, minutes, seconds; BCD), or 0
//without one. gettime leaves it in mapperdata+24, which is put back (HuC-3 keeps nothing there,
//but this is called from the menu too)
static const u8 *gba_now(u8 *t)
{
	u8 keep[8];
	if (!rtc_present())
	{
		return 0;
	}
	memcpy(keep, mapperstate + 24, 8);
	gettime();
	memcpy(t, mapperstate + 24, 8);
	memcpy(mapperstate + 24, keep, 8);
	return t;
}

const u8 *rtc_gba_now(u8 *t)	//huc3.c
{
	return gba_now(t);
}

void clock_get(gclock_t *c)
{
	memset(c, 0, sizeof(*c));
	c->kind = clock_kind();
	switch (c->kind)
	{
	case CLK_MBC3: rtc_menu_get(c); break;
	case CLK_HUC3: huc3_menu_get(c); break;
	case CLK_TAMA5: tama5_menu_get(c); break;
	}
}

void clock_set(const gclock_t *c)
{
	u8 t[8];
	switch (c->kind)
	{
	case CLK_MBC3: rtc_menu_set(c, gba_now(t)); break;
	case CLK_HUC3: huc3_menu_set(c, gba_now(t)); break;
	case CLK_TAMA5: tama5_menu_set(c); break;
	}
}

int clock_from_gba(gclock_t *c)
{
	u8 t[8];
	u32 days;
	if (!gba_now(t))
	{
		return 0;
	}
	days = gba_days(t);
	c->h = bcd(t[4] & 0x3F) % 24;
	c->m = bcd(t[5] & 0x7F) % 60;
	c->s = bcd(t[6] & 0x7F) % 60;
	c->stopped = 0;
	c->carry = 0;
	if (c->kind == CLK_MBC3)
	{
		c->days = days & 511;
	}
	else if (c->kind == CLK_HUC3)
	{
		c->days = days & 4095;
		c->s = 0;
	}
	else
	{
		c->year = bcd(t[0]) % 100;
		c->month = bcd(t[1] & 0x1F);
		c->day = bcd(t[2] & 0x3F);
		c->wday = t[3] & 7;
		if (c->month < 1 || c->month > 12) c->month = 1;
		if (c->day < 1 || c->day > 31) c->day = 1;
		if (c->wday > 6) c->wday = 0;
	}
	return 1;
}

static int month_len(int month, int year)
{
	static const u8 len[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	return len[(month - 1) % 12] + (month == 2 && (year & 3) == 0);
}

//seconds < 0: back in time. The day counter wraps (MBC3 at 512 without touching the carry, which
//only the counter running over sets), the TAMA5 date goes back day by day (year 00 to 99).
void clock_add(gclock_t *c, s32 seconds)
{
	s32 t = c->h * 3600 + c->m * 60 + c->s + seconds % 86400;
	s32 days = seconds / 86400;
	if (t < 0)
	{
		t += 86400;
		days--;
	}
	days += t / 86400;
	t %= 86400;
	c->h = t / 3600;
	c->m = t / 60 % 60;
	c->s = c->kind == CLK_HUC3 ? 0 : t % 60;
	if (c->kind == CLK_TAMA5)
	{
		for (; days > 0; days--)
		{
			c->wday = (c->wday + 1) % 7;
			if (++c->day > month_len(c->month, c->year))
			{
				c->day = 1;
				if (++c->month > 12)
				{
					c->month = 1;
					c->year = (c->year + 1) % 100;
				}
			}
		}
		for (; days < 0; days++)
		{
			c->wday = (c->wday + 6) % 7;
			if (--c->day < 1)
			{
				if (--c->month < 1)
				{
					c->month = 12;
					c->year = (c->year + 99) % 100;
				}
				c->day = month_len(c->month, c->year);
			}
		}
		return;
	}
	days += c->days;
	if (c->kind == CLK_MBC3)
	{
		if (days >= 512)
		{
			c->carry = 1;
		}
		c->days = days & 511;
	}
	else
	{
		c->days = days & 4095;
	}
}

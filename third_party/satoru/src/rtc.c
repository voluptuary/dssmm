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
	return (rtc & 3) == 1;	//bit 1: switched off in the clock menu (a cart whose clock is wrong)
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
static u32 days_ymd(int y, int m, int d)	//year 0-99 (2000-2099), month 1-12, day 1-31
{
	static const u16 month_days[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
	u32 days;
	if (m < 1 || m > 12) m = 1;
	if (d < 1) d = 1;
	days = y * 365 + (y + 3) / 4 + month_days[m - 1] + d - 1;
	if (m > 2 && (y & 3) == 0) days++;
	return days;
}
static u32 gba_days(const u8 *t)
{
	return days_ymd(bcd(t[0]), bcd(t[1] & 0x1F), bcd(t[2] & 0x3F));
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

static int known_start_set(u32 y, u32 m, u32 day, s32 secs);
void clock_set(const gclock_t *c)
{
	u8 t[8];
	switch (c->kind)
	{
	case CLK_MBC3:
		if (c->wday & 0x80)		//clock_from_gba: the game's own start time becomes this time,
		{				//the clock counts from 0 (plus the days added in the menu)
			gclock_t z = *c;
			if (known_start_set(c->year, c->month, c->day, c->h * 3600 + c->m * 60 + c->s))
			{
				z.h = z.m = 0;
				z.s = c->s & 1;
				rtc_menu_set(&z, gba_now(t));
				break;
			}
		}
		rtc_menu_set(c, gba_now(t));
		break;
	case CLK_HUC3: huc3_menu_set(c, gba_now(t)); break;
	case CLK_TAMA5: tama5_menu_set(c); break;
	}
}

//Pokemon Gold, Silver, Crystal and the hacks built on them (Crystal Clear, Polished Crystal, Prism)
//don't show the cart's clock: they add a start time kept in the save (wStartDay, wStartHour,
//wStartMinute, wStartSecond) to it, so the GBA's time in the clock came out as another time in the
//game. FixTime in ROM bank 0 does the sum; its hour step
//	ld c,a / ld a,(wStartHour) / adc c / sub 24 / jr nc,+2 / add 24 / ldh (hHours),a
//is the same in all of them and gives wStartHour's address, with the minute and second steps before
//it (wStartHour+1, +2). Returns the start time (day, hours, minutes, seconds) as the game has it in
//WRAM bank 1 now, or 0 for another game; *week: 1: the day step adds wStartDay to the day counter
//for the weekday; 2: Prism, which counts a date from the day the game was started on (wStartDay: its
//day of the month 0-30, then the year less 2000 and the month 0-11 at wStartDay+4 and +5).
static const u8 *poke_start(int *week)
{
	static const u8 sig[8] = { 0x89, 0xD6, 0x18, 0x30, 0x02, 0xC6, 0x18, 0xE0 };
	const u8 *rom = INSTANT_PAGES[0];
	int i, k, a, found;
	for (i = 0x150 + 32; i < 0x4000 - 24; i++)
	{
		if (rom[i] != 0x4F || rom[i + 1] != 0xFA || memcmp(rom + i + 4, sig, 8))
		{
			continue;
		}
		a = rom[i + 2] | rom[i + 3] << 8;
		if (a < 0xC001 || a > 0xDFFD)
		{
			continue;
		}
		found = 0;
		for (k = i - 32; k < i; k++)		//ld a,(wStartMinute) / adc c, ld a,(wStartSecond) / add c
		{
			if (rom[k] == 0xFA && (rom[k + 1] | rom[k + 2] << 8) == a + 1 && rom[k + 3] == 0x89) found |= 1;
			if (rom[k] == 0xFA && (rom[k + 1] | rom[k + 2] << 8) == a + 2 && rom[k + 3] == 0x81) found |= 2;
		}
		if (found != 3)
		{
			continue;
		}
		*week = 0;
		for (k = i + 12; k < i + 20; k++)	//ld a,(wStartDay) / adc c / ld (wCurDay),a
		{
			if (rom[k] == 0xFA && (rom[k + 1] | rom[k + 2] << 8) == a - 1 && rom[k + 3] == 0x89 && rom[k + 4] == 0xEA) *week = 1;
		}
		for (k = i + 12; k < i + 36; k++)	//ld a,(wStartDay+4) / ld d,a / ld a,(wStartDay+5) / ld e,a
		{
			if (rom[k] == 0xFA && (rom[k + 1] | rom[k + 2] << 8) == a + 3 && rom[k + 3] == 0x57
				&& rom[k + 4] == 0xFA && (rom[k + 5] | rom[k + 6] << 8) == a + 4 && rom[k + 7] == 0x5F) *week = 2;
		}
		return XGB_RAM + (a - 1 - 0xC000);
	}
	return 0;
}

//Games that keep a date and time of their own in the save and use the cart's clock only as a counter
//of the time gone by since (they clear it when the time is set in the game): the game's time is that
//start time plus the clock. "Take the GBA clock" sets the clock to the GBA's time less the start
//time; where the clock cannot hold that (the game's date is after the GBA's, or more than 511 days
//before it), a game whose start time can be written gets the GBA's time there and the clock at 0.
//known_start: 1 and the start time (days since 2000-01-01, seconds of the day) of the game loaded,
//-1 if it has none yet (time not set in the game, no save), 0 for a game that is not in the list.
//known_start_set writes it (returns 0 where that is not done).
//- Mary-Kate & Ashley Pocket Planner (title MKAPP): cart RAM $C8 = the date ((year - 1900) << 9 |
//  month 0-11 << 5 | day), $CA = the seconds of the day / 2, both little endian. Every 2 seconds
//  the game adds the clock to them and clears the clock; no checksum.
//- Harvest Moon GB (U, E, G) and Bokujou Monogatari GB (J, Rev 1) show no time of day: when a save
//  is loaded they take the minutes the clock has counted since the save (cart RAM $B886-$B889,
//  at most 15 or 30 days) as time gone by in the game and clear the clock. With the GBA's time in
//  the clock the game jumped that far. Nothing is taken for them (known_game 2: clock_from_gba -2).
//- E.T. - Digital Companion (title ETDIGICOMP) has its own date and time, set in the game: it
//  clears the clock at its first start, reads it when the time is set, and from then on shows
//  the time set plus what the clock has counted since. Where it keeps the time set was not found
//  (not in cart RAM before the profile is entered). With the GBA's time in the clock the time
//  in the game jumps by the difference. Nothing is taken (known_game 3: clock_from_gba -3).
static int known_game(void)
{
	const u8 *h = INSTANT_PAGES[0] + 0x134;
	if (h[0x13] != 0x10) return 0;
	if (memcmp(h, "MKAPP", 6) == 0) return 1;
	if (memcmp(h, "HARVEST-MOON GB", 15) == 0 || memcmp(h, "BOKUJOU GB", 11) == 0) return 2;
	if (memcmp(h, "ETDIGICOMP", 10) == 0) return 3;
	return 0;
}
static int known_start(u32 *days, s32 *secs)
{
	const u8 *ram = (const u8*)XGB_SRAM;
	switch (known_game())
	{
	case 1:
		{
			u32 d = ram[0xC8] | ram[0xC9] << 8, t = ram[0xCA] | ram[0xCB] << 8;
			u32 y = d >> 9, m = (d >> 5) & 15, day = d & 31;
			if (y < 100 || m > 11 || day < 1 || t >= 43200) return -1;
			*days = days_ymd(y - 100, m + 1, day);
			*secs = t * 2;
			return 1;
		}
	}
	return 0;
}
static int known_start_set(u32 y, u32 m, u32 day, s32 secs)	//year 0-99, month 1-12, day 1-31
{
	u8 *ram = (u8*)XGB_SRAM;
	switch (known_game())
	{
	case 1:
		if (y > 27) return 0;		//(7 bits of years from 1900)
		{
			u32 d = (y + 100) << 9 | (m - 1) << 5 | day, t = secs / 2;
			ram[0xC8] = d; ram[0xC9] = d >> 8;
			ram[0xCA] = t; ram[0xCB] = t >> 8;
			cartram_menu_store(0xC8, 4);	//(the menu's exit loads the saved cart RAM)
			return 1;
		}
	}
	return 0;
}

//c from the GBA cart's clock. 0: there is none, 1: done, 2 + hours << 8 + minutes << 16: done so
//that the game shows the GBA's time, which is that (poke_start), -1: such a game with no start time
//yet (no save loaded, or the time not set in the game): nothing done. -2, -3: not for this game
//(known_game 2; TAMA5): nothing done.
int clock_from_gba(gclock_t *c)
{
	u8 t[8];
	u32 days;
	if (!gba_now(t))
	{
		return 0;
	}
	days = gba_days(t);
	if (c->kind == CLK_TAMA5)	//Tamagotchi 3, the only TAMA5 game: it starts at 1997-01-01 or the date set
	{				//in it, and takes a jump in its clock as time gone by. With the GBA's
		return -3;		//date the pet had died of some 30 years (and any time of day would age
	}				//it by up to a day): nothing is taken
	if (c->kind == CLK_MBC3)
	{
		int week;
		const u8 *st = poke_start(&week);
		if (st)
		{
			s32 start, real, old, now, day;
			if ((st[0] | st[1] | st[2] | st[3] | (week == 2 ? st[4] | st[5] : 0)) == 0
				|| st[1] > 23 || st[2] > 59 || st[3] > 59 || (week == 1 && st[0] > 6))
			{
				return -1;
			}
			start = st[1] * 3600 + st[2] * 60 + st[3];
			real = (bcd(t[4] & 0x3F) % 24) * 3600 + (bcd(t[5] & 0x7F) % 60) * 60 + bcd(t[6] & 0x7F) % 60;
			old = c->h * 3600 + c->m * 60 + c->s;
			now = real - start;		//the clock: the GBA's time less the start time
			if (now < 0)
			{
				now += 86400;		//(the game's sum then carries into its day)
			}
			day = c->days;
			if (week == 1)			//the game's day (day counter + wStartDay + carry) mod 7:
			{				//0 is Sunday; 2000-01-01 was a Saturday. Up to 6 days on.
				s32 want = (days + 6) % 7 - st[0] - (now + start >= 86400);
				day += ((want - day) % 7 + 7) % 7;
				if (day > 511)
				{
					day -= 7;
				}
			}
			else				//a date: the days from the game's start date to the GBA's, if
			{				//the counter can hold them (0-511); else the day it shows stays
				s32 n = -1;
				if (week == 2 && st[4] < 100 && st[5] < 12 && st[0] <= 30)
				{
					n = (s32)days - (s32)days_ymd(st[4], st[5] + 1, st[0] + 1) - (now + start >= 86400);
				}
				if (n >= 0 && n <= 511)
				{
					day = n;
				}
				else
				{
					day += (old + start >= 86400) - (now + start >= 86400);
					if (day < 0) day = 0;
					if (day > 511) day = 511;
				}
			}
			c->h = now / 3600;
			c->m = now / 60 % 60;
			c->s = now % 60;
			c->days = day;
			c->stopped = 0;
			c->carry = 0;
			return 2 | real / 3600 << 8 | real / 60 % 60 << 16;
		}
		else if (known_game() >= 2)
		{
			return -known_game();
		}
		else
		{
			u32 sd;
			s32 ss, real, dd, r = known_start(&sd, &ss);
			if (r < 0)
			{
				return -1;
			}
			if (r > 0)
			{
				real = (bcd(t[4] & 0x3F) % 24) * 3600 + (bcd(t[5] & 0x7F) % 60) * 60 + bcd(t[6] & 0x7F) % 60;
				dd = (s32)days - (s32)sd;
				ss = real - ss;
				if (ss < 0)
				{
					ss += 86400;
					dd--;
				}
				if (dd < 0 || dd > 511)		//the clock cannot hold it: Save writes the start time
				{				//(clock_set; year, month, day and bit 7 of wday are
					c->year = bcd(t[0]) % 100;	//free in an MBC3 clock) and the clock shows the
					c->month = bcd(t[1] & 0x1F);	//time of day meanwhile
					c->day = bcd(t[2] & 0x3F);
					c->wday = 0x80;
					dd = 0;
					ss = real;
				}
				c->h = ss / 3600;
				c->m = ss / 60 % 60;
				c->s = ss % 60;
				c->days = dd;
				c->stopped = 0;
				c->carry = 0;
				return 2 | real / 3600 << 8 | real / 60 % 60 << 16;
			}
		}
	}
	c->h = bcd(t[4] & 0x3F) % 24;
	c->m = bcd(t[5] & 0x7F) % 60;
	c->s = bcd(t[6] & 0x7F) % 60;
	c->stopped = 0;
	c->carry = 0;
	if (c->kind == CLK_MBC3)
	{
		//the day counter stays: no game found takes it for a date, and games that show it as their
		//day (Cardcaptor Sakura - Itsumo Sakura-chan to Issho: "day N" = the counter + 1) or count
		//days with it jumped by the days since 2000
	}
	else	//HuC-3: its day counter stays too. Pocket Family GB2 shows it as a date from 1999-08-06
	{	//on: with the days since 2000 that jumped to 2004 (the clock counts minutes: no seconds)
		c->s = 0;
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

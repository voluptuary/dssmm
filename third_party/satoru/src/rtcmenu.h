#ifndef __RTCMENU_H__
#define __RTCMENU_H__
//The game's clock as the clock menu (ui.c rtc_menu) reads and sets it: MBC3 (rtc.c), HuC-3
//(huc3.c) and TAMA5 (tama5.c). Fields a clock does not have stay 0.
enum { CLK_NONE, CLK_MBC3, CLK_HUC3, CLK_TAMA5 };
typedef struct
{
	u8 kind;	//CLK_*
	u8 h, m, s;	//time of day (HuC-3: no seconds)
	u16 days;	//day counter: MBC3 0-511, HuC-3 0-4095
	u8 year, month, day, wday;	//TAMA5: date (year: its last two digits, month 1-12, weekday 0-6)
	u8 stopped;	//MBC3 halt, TAMA5 stopped
	u8 carry;	//MBC3 day counter carry
} gclock_t;

int rtc_present(void);			//rtc.c: the GBA cart has a clock
int clock_kind(void);			//rtc.c: the running game's clock (CLK_*)
void clock_get(gclock_t *c);		//rtc.c: the clock as of now
void clock_set(const gclock_t *c);	//rtc.c: set it, and keep it in the save
int clock_from_gba(gclock_t *c);	//rtc.c: c from the GBA cart's clock (0: there is none, 2 + hours << 8 +
					//minutes << 16: the game then shows that time; -1: no start time in it yet;
					//-2: the game shows no time of day, nothing done)
void clock_frames(u32 frames);		//rtc.c: a state is loaded, and frametotal becomes frames
void clock_add(gclock_t *c, s32 seconds);	//rtc.c: c moved on (or back) by seconds, as the clock counts

//per clock (called through clock_get/clock_set)
void rtc_menu_get(gclock_t *c);
void rtc_menu_set(const gclock_t *c, const u8 *gba_time);
void huc3_menu_get(gclock_t *c);
void huc3_menu_set(const gclock_t *c, const u8 *gba_time);
void huc3_frames(u32 more);		//(clock_frames)
void tama5_menu_get(gclock_t *c);
void tama5_menu_set(const gclock_t *c);
#endif

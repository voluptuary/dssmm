#include <assert.h>
#include <stdio.h>

typedef unsigned char u8;
typedef unsigned short u16;

static u16 air_theme;
static u16 air_dark;
static unsigned rtc_enabled;
static unsigned rtc_disabled;
static unsigned rtc_reads;
static u8 rtc_hour;

void rtc_enable(void)
{
	rtc_enabled++;
}

void rtc_disenable(void)
{
	rtc_disabled++;
}

int rtc_gettime(u8 *time)
{
	rtc_reads++;
	time[0] = rtc_hour;
	return 0;
}

#define UNBCD(value) ((((value) >> 4) * 10) + ((value) & 0x0f))
#include THEME_IMPL

static void expect_auto(u8 bcd_hour, u16 expected_dark)
{
	air_theme = 3;
	air_dark = 1;
	rtc_hour = bcd_hour;
	Apply_theme_mode();
	assert(air_dark == expected_dark);
	assert(rtc_enabled == rtc_reads && rtc_disabled == rtc_reads);
}

int main(void)
{
	air_theme = 1;
	air_dark = 1;
	Apply_theme_mode();
	assert(!air_dark && !rtc_enabled && !rtc_reads && !rtc_disabled);

	air_theme = 2;
	air_dark = 0;
	Apply_theme_mode();
	assert(air_dark && !rtc_enabled && !rtc_reads && !rtc_disabled);

	expect_auto(0x00, 1);
	expect_auto(0x07, 1);
	expect_auto(0x08, 0);
	expect_auto(0x19, 0);
	expect_auto(0x20, 1);
	expect_auto(0x23, 1);
	expect_auto(0x24, 0);
	expect_auto(0x2a, 0);

	puts("AIR Auto theme clock boundaries and invalid BCD values passed.");
	return 0;
}

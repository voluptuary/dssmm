#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef int FRESULT;
typedef struct { unsigned unused; } FIL;
typedef int PAGE_NUM;

#define FR_OK 0
#define FR_NO_FILE 4
#define AIR_THEME_COUNT 3
#define AIR_ACCENT_COUNT 16
#define BOX_WIDTH 80
#define TITLE_WIDTH 120
#define RGB(r, g, b) ((u16)(((r) & 31) | (((g) & 31) << 5) | (((b) & 31) << 10)))

enum {
	ThumbnailOff = 0,
	ThumbnailShared = 1,
	ThumbnailTitle = 2,
	ThumbnailBox = 3,
	ThumbnailCarouselTitle = 4,
	ThumbnailCarouselBox = 5,
	ThumbnailVerticalTitle = 6,
	ThumbnailVerticalBox = 7
};

enum { START_PAGE = 0, SD_list, NOR_list, RECENT, FAVOURITES };
static const PAGE_NUM air_boot_pages[] = {
	START_PAGE, SD_list, NOR_list, RECENT, FAVOURITES, SD_list
};
#define AIR_BOOT_COUNT (sizeof(air_boot_pages) / sizeof(air_boot_pages[0]))

static const char *const air_theme_names[AIR_THEME_COUNT] = {"Light", "Dark", "Auto"};
static const char *const air_accent_names[AIR_ACCENT_COUNT] = {
	"Pale Blue", "Light Blue", "Blue", "Dark Blue", "Green", "Pale Green",
	"Bright Green", "Lime", "Yellow", "Red", "Orange", "Brown", "Pink",
	"Pale Pink", "Magenta", "Purple"
};
static const char *const air_boot_names[] = {
	"Start", "SD", "NOR", "Recents", "Favorites", "Last game"
};
static const char *const air_wrap_names[] = {"Off", "On", "On, Not SYSTEM"};
static const char *const air_boot_mode_names[] = {"Menu", "Clean", "Addon"};
static const char *const air_quickstart_names[] = {"START", "SELECT", "L", "A", "B"};
static const char *const air_art_border_names[] = {"Off", "Accent", "Black", "Grey", "White"};
static const char *const air_rounded_names[] = {"Off", "Full", "No Start"};

static u16 air_theme, air_accent, shared_thumbnail_width;
static u16 air_wrap, air_clock_24_hour, air_list_folders, air_hide_system_files;
static u16 air_list_art_position, air_clean_list, air_animations, air_sounds;
static u16 air_side_equal, air_boot_mode, air_quickstart_key, air_last_launch_addon;
static u16 air_start_enabled, start_panel_favourites, gl_ingame_RTC_open_status;
static u16 air_art_border, air_rounded_corners, air_boot, gl_show_Thumbnail;
static int shared_view_explicit;
static u16 gImage_SD[21 * 240];
static u32 address_air_appearance = 7;
static u16 stored_appearance;
static FRESULT settings_open_result;
static const char *settings_text;
static size_t settings_cursor;
static FIL gfile;

FRESULT AirSettings_Open(FIL *file)
{
	(void)file;
	settings_cursor = 0;
	return settings_open_result;
}

char *f_gets(char *line, int capacity, FIL *file)
{
	(void)file;
	if(!settings_text || !settings_text[settings_cursor])
		return NULL;
	int used = 0;
	while(used < capacity - 1 && settings_text[settings_cursor])
	{
		line[used] = settings_text[settings_cursor++];
		if(line[used++] == '\n')
			break;
	}
	line[used] = 0;
	return line;
}

int f_eof(FIL *file)
{
	(void)file;
	return !settings_text || !settings_text[settings_cursor];
}

FRESULT f_close(FIL *file)
{
	(void)file;
	return FR_OK;
}

u16 Read_SET_info(u32 offset)
{
	assert(offset == address_air_appearance);
	return stored_appearance;
}

#include "settings-readers.impl.h"

static void reset_settings(void)
{
	air_theme = air_accent = 0;
	shared_thumbnail_width = TITLE_WIDTH;
	air_wrap = 1;
	air_clock_24_hour = 1;
	air_list_folders = 0;
	air_hide_system_files = 1;
	air_list_art_position = 2;
	air_clean_list = 0;
	air_animations = air_sounds = 1;
	air_side_equal = 0;
	air_boot_mode = air_quickstart_key = air_last_launch_addon = 0;
	air_start_enabled = 1;
	start_panel_favourites = 0;
	gl_ingame_RTC_open_status = 0;
	air_art_border = air_rounded_corners = air_boot = 0;
	gl_show_Thumbnail = ThumbnailTitle;
	shared_view_explicit = 0;
	settings_open_result = FR_OK;
	stored_appearance = 0;
}

int main(void)
{
	static const char full_settings[] =
		"Theme = Auto\n"
		"Colour = Pale Blue\n"
		"Thumbnails = Box\n"
		"View mode = Vertical\n"
		"Wrap list = On, Not SYSTEM\n"
		"Clock format = 12H\n"
		"List folders = On\n"
		"Hide system files = Off\n"
		"List art = Center\n"
		"Clean list = On\n"
		"Animations = Off\n"
		"Sounds = Off\n"
		"Side size = Equal\n"
		"Boot mode = Addon\n"
		"Quick start hotkey = B\n"
		"Last launch mode = Addon\n"
		"Start screen = Off\n"
		"Start source = Favorites\n"
		"In-game RTC = On\n"
		"Art border = White\n"
		"Rounded corners = No Start\n"
		"Boot to = Last game\n";

	reset_settings();
	settings_text = full_settings;
	Read_launcher_preferences();
	assert(air_theme == 3 && air_accent == 1);
	assert(shared_thumbnail_width == BOX_WIDTH && shared_view_explicit);
	assert(gl_show_Thumbnail == ThumbnailVerticalBox && air_wrap == 2);
	assert(!air_clock_24_hour && air_list_folders && !air_hide_system_files);
	assert(air_list_art_position == 0 && air_clean_list);
	assert(!air_animations && !air_sounds && air_side_equal);
	assert(air_boot_mode == 2 && air_quickstart_key == 4 && air_last_launch_addon);
	assert(!air_start_enabled && start_panel_favourites && gl_ingame_RTC_open_status);
	assert(air_art_border == 4 && air_rounded_corners == 2 && air_boot == 5);

	reset_settings();
	settings_text = "Theme = invalid\nColour = invalid\nView mode = List\nWrap around = Invalid\n";
	stored_appearance = 0xa600 | (2u << 5) | 3u;
	Read_launcher_preferences();
	assert(air_theme == 2 && air_accent == 3);
	assert(gl_show_Thumbnail == ThumbnailOff && shared_view_explicit);
	assert(air_wrap == 1);

	reset_settings();
	settings_text = NULL;
	settings_open_result = FR_NO_FILE;
	Read_launcher_preferences();
	assert(air_theme == 1 && !shared_view_explicit);

	puts("AIR launcher enum and on/off settings readers passed.");
	return 0;
}

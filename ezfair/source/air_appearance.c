#include <gba_base.h>
#include "ez_define.h"
#include "air_appearance.h"

u16 air_theme, air_accent, air_dark;
const char *const air_theme_names[AIR_THEME_COUNT] = {"Light", "Dark", "Auto"};

/* Names and selection RGB values from DSSMM's OMEGA DE theme table. */
const char *const air_accent_names[AIR_ACCENT_COUNT] = {
	"Pale Blue",
	"Light Blue",
	"Blue",
	"Dark Blue",
	"Green",
	"Pale Green",
	"Bright Green",
	"Lime",
	"Yellow",
	"Red",
	"Orange",
	"Brown",
	"Pink",
	"Pale Pink",
	"Magenta",
	"Purple",
};
static const u16 accent_colors[AIR_ACCENT_COUNT] = {
	RGB(10, 14, 17), /* Pale Blue */
	RGB(5, 19, 25), /* Light Blue */
	RGB(0, 11, 30), /* Blue */
	RGB(0, 0, 18), /* Dark Blue */
	RGB(0, 20, 7), /* Green */
	RGB(9, 24, 15), /* Pale Green */
	RGB(0, 24, 0), /* Bright Green */
	RGB(18, 26, 0), /* Lime */
	RGB(26, 24, 0), /* Yellow */
	RGB(31, 0, 2), /* Red */
	RGB(31, 18, 0), /* Orange */
	RGB(23, 9, 0), /* Brown */
	RGB(31, 3, 20), /* Pink */
	RGB(26, 14, 26), /* Pale Pink */
	RGB(26, 0, 29), /* Magenta */
	RGB(17, 0, 26), /* Purple */
};

u16 AirAppearance_Selection(u16 base)
{
	return air_accent ? accent_colors[air_accent - 1] : base;
}

u16 AirAppearance_Text(u16 base)
{
	return air_theme == 1 || (air_theme == 3 && !air_dark) ? 0 : base;
}

int AirAppearance_Identity(void)
{
	return !air_theme && !air_accent && !air_dark;
}

int AirAppearance_DmaOk(void)
{
	const u16 *skin = gImage_SD;
	if(air_dark)
		return AirAppearance_Identity();
	/* Same skin magic as Read_launcher_preferences: the DSSMM
	   themed art contains none of the remapped flat colors, so
	   in Light/Auto-light the remap is the identity on this art. */
	if(skin[18 * 240] == RGB(0, 0, 0) && skin[20 * 240] == RGB(28, 28, 28))
		return 1;
	return AirAppearance_Identity();
}

int AirAppearance_Bitmap(const void *source)
{
	if(!air_theme && !air_accent)
		return 0;
	/* Only recolor the known DSSMM flat bitmap palette. */
	return source == gImage_SD || source == gImage_NOR || source == gImage_SET ||
		source == gImage_HELP || source == gImage_RECENTLY || source == gImage_MENU;
}

/* DE dark-set grey remap (majority light->dark shade pairs sampled from
   the blank/dark image pairs), applied to themed bitmap greys and to
   procedural panel greys when the Dark theme is active. -1 = identity. */
static const signed char air_dark_shades[32] = {
	0, -1, -1, -1, -1, -1, -1, -1,
	-1, 12, -1, -1, -1, -1, -1, 16,
	-1, -1, -1, -1, 11, 10, -1, -1,
	3, -1, 4, -1, 3, 5, 4, 0
};

unsigned short AirAppearance_DarkShade(unsigned short shade)
{
	signed char mapped = shade < 32 ? air_dark_shades[shade] : -1;
	return mapped >= 0 ? (unsigned short)mapped : shade;
}

u16 AirAppearance_Pixel(u16 color, int header)
{
	if(air_dark && !header)
	{
		unsigned r = color & 31, g = (color >> 5) & 31, b = (color >> 10) & 31;
		if(r == g && g == b)
		{
			unsigned mapped = AirAppearance_DarkShade(r);
			if(mapped != r)
				return RGB(mapped, mapped, mapped);
		}
	}
	switch(color)
	{
	case RGB(14, 27, 31):
		return AirAppearance_Selection(color);
	case RGB(2, 4, 6):
		return header ? AirAppearance_Selection(color) :
			!air_theme ? color : air_dark ? RGB(2, 2, 2) : RGB(29, 29, 29);
	case RGB(3, 6, 9):
		return !air_theme ? color : air_dark ? RGB(4, 4, 4) : RGB(31, 31, 31);
	case RGB(4, 7, 10):
		return !air_theme ? color : air_dark ? RGB(2, 2, 2) : RGB(28, 28, 28);
	case RGB(7, 11, 14):
		return !air_theme ? color : air_dark ? RGB(8, 8, 8) : RGB(22, 22, 22);
	default:
		return color;
	}
}

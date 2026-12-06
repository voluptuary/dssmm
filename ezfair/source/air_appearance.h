#ifndef AIR_APPEARANCE_H
#define AIR_APPEARANCE_H

#define AIR_THEME_COUNT 3
#define AIR_ACCENT_COUNT 16

extern unsigned short air_theme, air_accent, air_dark;
extern const char *const air_theme_names[AIR_THEME_COUNT];
extern const char *const air_accent_names[AIR_ACCENT_COUNT];

unsigned short AirAppearance_Selection(unsigned short base);
unsigned short AirAppearance_Text(unsigned short base);
int AirAppearance_Bitmap(const void *source);
unsigned short AirAppearance_Pixel(unsigned short color, int header);
unsigned short AirAppearance_DarkShade(unsigned short shade);

#endif

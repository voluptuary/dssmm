#ifndef AIR_SETTINGS_H
#define AIR_SETTINGS_H

#include "ff.h"

typedef enum {
	AIR_SETTING_THEME,
	AIR_SETTING_COLOUR,
	AIR_SETTING_THUMBNAILS,
	AIR_SETTING_VIEW,
	AIR_SETTING_BOOT,
	AIR_SETTING_WRAP,
	AIR_SETTING_COUNT
} AirSetting;

FRESULT AirSettings_Open(FIL *file);
int AirSettings_Write(const char *const values[AIR_SETTING_COUNT]);

#endif

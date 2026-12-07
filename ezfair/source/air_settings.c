#include <string.h>
#include <strings.h>
#include "air_settings.h"

#define SETTINGS_FILE "/SYSTEM/SETTINGS.TXT"
#define SETTINGS_TEMP "/SYSTEM/SETTINGS.TMP"
#define SETTINGS_BACKUP "/SYSTEM/SETTINGS.BAK"

static const char *const keys[AIR_SETTING_COUNT] = {
	"Theme", "Colour", "Thumbnails", "View mode", "Boot to", "Wrap list",
	"Clean list", "Animations", "Clock format", "List folders", "Hide system files", "List art",
	"Start source", "Art border", "Rounded corners", "In-game RTC", "Start screen", "Sounds", "Side size", "Boot mode", "Quick start hotkey", "Last launch mode"
};

static int missing(FRESULT result)
{
	return result == FR_NO_FILE || result == FR_NO_PATH;
}

FRESULT AirSettings_Open(FIL *file)
{
	FRESULT result = f_open(file, SETTINGS_FILE, FA_READ);
	return missing(result) ? f_open(file, SETTINGS_BACKUP, FA_READ) : result;
}

static int replacing(const char *line, const char *const values[AIR_SETTING_COUNT])
{
	line += strspn(line, " \t");
	const char *end = line + strcspn(line, "=#;\r\n");
	if(*end != '=')
		return 0;
	while(end > line && (end[-1] == ' ' || end[-1] == '\t'))
		end--;
	if(values[AIR_SETTING_COLOUR] && end - line == 5 && !strncasecmp(line, "Color", 5))
		return 1;
	if(values[AIR_SETTING_WRAP] && end - line == 11 && !strncasecmp(line, "Wrap around", 11))
		return 1;
	for(unsigned int i = 0; i < AIR_SETTING_COUNT; i++)
		if(values[i] && (size_t)(end - line) == strlen(keys[i]) &&
		   !strncasecmp(line, keys[i], end - line))
			return 1;
	return 0;
}

static int write_exact(FIL *file, const char *text, UINT length)
{
	UINT written;
	return f_write(file, text, length, &written) == FR_OK && written == length;
}

static int write_replacement(FIL *previous, FIL *replacement,
	const char *const values[AIR_SETTING_COUNT])
{
	for(unsigned int i = 0; i < AIR_SETTING_COUNT; i++)
	{
		if(values[i] && (!write_exact(replacement, keys[i], strlen(keys[i])) ||
		   !write_exact(replacement, " = ", 3) ||
		   !write_exact(replacement, values[i], strlen(values[i])) ||
		   !write_exact(replacement, "\n", 1)))
			return 0;
	}
	if(!previous)
		return 1;

	char line[160];
	int line_start = 1;
	int discard = 0;
	for(;;)
	{
		FSIZE_t offset = f_tell(previous);
		if(!f_gets(line, sizeof(line), previous))
			return f_eof(previous) && !f_error(previous) && f_tell(previous) == offset;
		UINT length = strlen(line);
		if(f_tell(previous) - offset != length)
			return 0;
		if(line_start)
			discard = replacing(line, values);
		if(!discard && !write_exact(replacement, line, length))
			return 0;
		line_start = length && line[length - 1] == '\n';
	}
}

int AirSettings_Write(const char *const values[AIR_SETTING_COUNT])
{
	FRESULT result = f_mkdir("/SYSTEM");
	if(result != FR_OK && result != FR_EXIST)
		return 0;

	FIL previous, replacement;
	result = AirSettings_Open(&previous);
	int readable = result == FR_OK;
	if(!readable && !missing(result))
		return 0;
	if(f_open(&replacement, SETTINGS_TEMP, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
	{
		if(readable)
			f_close(&previous);
		return 0;
	}
	int complete = write_replacement(readable ? &previous : NULL, &replacement, values);
	if(readable && f_close(&previous) != FR_OK)
		complete = 0;
	if(f_close(&replacement) != FR_OK || !complete)
		return 0;

	result = f_stat(SETTINGS_FILE, NULL);
	int existed = result == FR_OK;
	if(!existed && !missing(result))
		return 0;
	if(existed)
	{
		result = f_unlink(SETTINGS_BACKUP);
		if(result != FR_OK && !missing(result))
			return 0;
		if(f_rename(SETTINGS_FILE, SETTINGS_BACKUP) != FR_OK)
			return 0;
	}
	if(f_rename(SETTINGS_TEMP, SETTINGS_FILE) != FR_OK)
	{
		if(existed)
			f_rename(SETTINGS_BACKUP, SETTINGS_FILE);
		return 0;
	}
	f_unlink(SETTINGS_BACKUP);
	return 1;
}

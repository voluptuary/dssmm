#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef int s32;
typedef char TCHAR;

#define MAX_path_len 256
#define LAUNCHER_FAVOURITE_PATH_LEN 256
#define LAUNCHER_MAX_FAVOURITES 10
#define LAUNCHER_THUMB_BMP_HEADER 54

typedef struct
{
	u32 entry_offset;
	const TCHAR *expected_sfn;
	u32 expected_size;
	u8 index_mirrored_art;
} LauncherRomDirentHint;

static char favourites[LAUNCHER_MAX_FAVOURITES][LAUNCHER_FAVOURITE_PATH_LEN];
static u32 launcher_favourite_count;
static u32 launcher_favourites_cache_valid = 1;
static u32 resolve_calls;
static u32 mirrored_calls;
static u32 custom_calls;
static u32 extension_calls;
static u32 mirrored_result;
static char launcher_custom_thumb_name[104];

static char (*Launcher_FavouritesBuffer(void))[LAUNCHER_FAVOURITE_PATH_LEN]
{
	return favourites;
}

static void Launcher_LoadFavourites(void)
{
}

static u32 LauncherPathMayBeLegacyTruncated(const char *path, u32 capacity)
{
	(void)path;
	(void)capacity;
	return 0;
}

static u32 Launcher_ResolveFullPath(const TCHAR *full_path, u32 stored_path_capacity,
	TCHAR *out_path, u32 out_path_size, TCHAR *out_name, u32 out_name_size,
	TCHAR *out_alias, u32 out_alias_size, u32 *out_size)
{
	(void)stored_path_capacity;
	(void)out_size;
	resolve_calls++;
	if(strcmp(full_path, "/SYSTEM/SETT~1.TXT") == 0)
	{
		if(out_path_size < sizeof("/SYSTEM") || out_name_size < sizeof("SETTINGS.TXT") ||
			out_alias_size < sizeof("SETT~1.TXT"))
			return 0;
		strcpy(out_path, "/SYSTEM");
		strcpy(out_name, "SETTINGS.TXT");
		strcpy(out_alias, "SETT~1.TXT");
		return 1;
	}
	if(strcmp(full_path, "/GAMES/NEW~1.GBA") == 0)
	{
		if(out_path_size < sizeof("/GAMES") || out_name_size < sizeof("NEW GAME.GBA") ||
			out_alias_size < sizeof("NEW~1.GBA"))
			return 0;
		strcpy(out_path, "/GAMES");
		strcpy(out_name, "NEW GAME.GBA");
		strcpy(out_alias, "NEW~1.GBA");
		return 1;
	}
	return 0;
}

static u32 Launcher_BuildFullPath(const TCHAR *path, const TCHAR *name,
	char *out, u32 out_size)
{
	int written = snprintf(out, out_size, "%s/%s", path, name);
	return written > 0 && (u32)written < out_size;
}

static const TCHAR *Launcher_PathIdentity(const TCHAR *name, const TCHAR *alias)
{
	return name[0] ? name : alias;
}

static u32 Launcher_LoadMirroredThumbnailWithIndex(const char *rom_dir,
	const char *filename, u8 *dst, u32 indexed)
{
	(void)rom_dir;
	(void)filename;
	(void)dst;
	(void)indexed;
	mirrored_calls++;
	return mirrored_result;
}

static void Launcher_CustomThumbFileName(const char *filename, char *name,
	u32 name_size)
{
	const char *base = strrchr(filename, '/');
	const char *dot;
	base = base ? base + 1 : filename;
	snprintf(name, name_size, "%s", base);
	dot = strrchr(name, '.');
	if(dot)
		*(char*)dot = '\0';
}

static u32 Launcher_LoadCustomThumbnailByName(const char *name, u8 *dst)
{
	(void)name;
	(void)dst;
	custom_calls++;
	return 0;
}

static u32 Launcher_IsGbaFilename(const TCHAR *filename)
{
	size_t length = strlen(filename);
	return length >= 3 && !strcasecmp(filename + length - 3, "gba");
}

static u32 Launcher_IsValidGameCodeBytes(const u8 gamecode[4])
{
	(void)gamecode;
	return 0;
}

static u32 Launcher_LoadThumbnailByGameCode(const u8 gamecode[4], u8 *dst)
{
	(void)gamecode;
	(void)dst;
	return 0;
}

static u32 Launcher_LoadThumbnailFromRomHeaderIndexedPath(const char *rom_dir,
	const char *filename, u8 *dst, const LauncherRomDirentHint *dirent_hint)
{
	(void)rom_dir;
	(void)filename;
	(void)dst;
	(void)dirent_hint;
	return 0;
}

static u32 Launcher_LoadExtensionDefaultThumbnail(const char *filename, u8 *dst)
{
	(void)filename;
	(void)dst;
	extension_calls++;
	return 0;
}

static u32 Launcher_UsesSystemIconFilename(const char *filename)
{
	size_t length = strlen(filename);
	return length >= 3 && !strcasecmp(filename + length - 3, "txt");
}

static u32 Launcher_IsLaunchableFilename(const TCHAR *filename)
{
	(void)filename;
	return 0;
}

static u32 Launcher_ThumbnailSourceWidth(void)
{
	return 120;
}

static u32 Launcher_ThumbnailSourceHeight(void)
{
	return 80;
}

static const u16 *Launcher_NotFoundImage(void)
{
	static const u16 image[120 * 80];
	return image;
}

#include FUNCTION_FILE

static void check(int condition, const char *message)
{
	if(!condition)
	{
		fprintf(stderr, "FAIL: %s\n", message);
		exit(1);
	}
}

static void set_favourite(const char *path)
{
	check(launcher_favourite_count < LAUNCHER_MAX_FAVOURITES,
		"favorite fixture fits its fixed capacity");
	snprintf(favourites[launcher_favourite_count++],
		LAUNCHER_FAVOURITE_PATH_LEN, "%s", path);
}

int main(void)
{
	u8 thumbnail[120 * 80 * 2 + LAUNCHER_THUMB_BMP_HEADER];
	u32 custom_thumbnail = 1;

	check(Launcher_IsSystemPath("/SYSTEM"), "recognize the System root");
	check(Launcher_IsSystemPath("/system/IMGS"), "recognize nested paths case-insensitively");
	check(!Launcher_IsSystemPath("/SYSTEMATIC"), "do not match a similarly prefixed directory");
	check(!Launcher_IsSystemPath("SYSTEM/FILE.TXT"), "require an absolute System path");

	set_favourite("/GAMES/ONE.GBA");
	set_favourite("/ROMS/TWO.NES");
	check(Launcher_FindFavouriteFullPath("/SYSTEM/SETTINGS.TXT") == -1,
		"an ordinary System file is not a favorite");
	check(resolve_calls == 0,
		"System row lookup skips unrelated favorite path resolutions");

	launcher_favourite_count = 0;
	set_favourite("/SYSTEM/SETT~1.TXT");
	check(Launcher_FindFavouriteFullPath("/SYSTEM/SETTINGS.TXT") == 0,
		"same-System-directory alias recovery remains supported");
	check(resolve_calls == 1, "same-System alias fallback resolves once");

	launcher_favourite_count = 0;
	resolve_calls = 0;
	set_favourite("/GAMES/NEW~1.GBA");
	check(Launcher_FindFavouriteFullPath("/GAMES/NEW GAME.GBA") == 0,
		"non-System alias recovery remains supported");
	check(resolve_calls == 1, "non-System fallback still resolves the favourite");

	mirrored_calls = custom_calls = extension_calls = 0;
	custom_thumbnail = 1;
	check(!Launcher_LoadThumbnailForPath("SETTINGS.TXT", "/SYSTEM",
		thumbnail, 0, &custom_thumbnail, 0),
		"System text files do not receive game artwork");
	check(custom_thumbnail == 0 && mirrored_calls == 0 &&
		custom_calls == 0 && extension_calls == 0,
		"System art exclusion happens before any artwork search");

	check(!Launcher_LoadThumbnailForPath("README.TXT", "/SYSTEM/PLUG",
		thumbnail, 0, 0, 0),
		"nested System files do not receive game artwork");
	check(mirrored_calls == 0 && custom_calls == 0 && extension_calls == 0,
		"nested System paths also bypass artwork lookup");

	mirrored_result = 1;
	check(Launcher_LoadThumbnailForPath("GAME.GBA", "/GAMES",
		thumbnail, 0, 0, 0),
		"ordinary game directories retain mirrored artwork matching");
	check(mirrored_calls == 1 && custom_calls == 0 && extension_calls == 0,
		"ordinary paths still enter the artwork pipeline");

	puts("System path art exclusion and favourite lookup scope passed.");
	return 0;
}

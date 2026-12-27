#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned char u8;
typedef unsigned int u32;
typedef int s32;
typedef char TCHAR;

#define LAUNCHER_FAVOURITE_PATH_LEN 256
#define LAUNCHER_MAX_FAVOURITES 10

static char favourites[LAUNCHER_MAX_FAVOURITES][LAUNCHER_FAVOURITE_PATH_LEN];
static u32 launcher_favourite_count;
static u32 launcher_favourites_cache_valid = 1;

static char (*Launcher_FavouritesBuffer(void))[LAUNCHER_FAVOURITE_PATH_LEN]
{
	return favourites;
}

static void Launcher_LoadFavourites(void)
{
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
	check(Launcher_IsSystemPath("/SYSTEM"), "recognize the System root");
	check(Launcher_IsSystemPath("/system/IMGS"), "recognize nested paths case-insensitively");
	check(!Launcher_IsSystemPath("/SYSTEMATIC"), "do not match a similarly prefixed directory");
	check(!Launcher_IsSystemPath("SYSTEM/FILE.TXT"), "require an absolute System path");

	set_favourite("/GAMES/ONE.GBA");
	set_favourite("/ROMS/TWO.NES");
	check(Launcher_FindFavouriteFullPath("/SYSTEM/SETTINGS.TXT") == -1,
		"System path is not matched against unrelated favorites");
	check(Launcher_FindFavouriteFullPath("/GAMES/ONE.GBA") == 0,
		"exact favorite path is found");
	check(Launcher_FindFavouriteFullPath("/ROMS/TWO.NES") == 1,
		"second exact favorite path is found");
	check(Launcher_FindFavouriteFullPath("/GAMES/NOPE.GBA") == -1,
		"missing favorite returns -1");

	puts("System path and favourite lookup scope passed.");
	return 0;
}

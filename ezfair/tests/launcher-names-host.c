/* Host test for the AIR launcher's long-name record policy. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "launcher_names.h"

static void test_short_name(void)
{
	char display[100];
	char alias[16] = "STALE";
	assert(LauncherStoreName(display, sizeof(display), alias, sizeof(alias),
		"game.gba", "GAME~1.GBA"));
	assert(strcmp(display, "game.gba") == 0);
	assert(alias[0] == 0);
	assert(strcmp(LauncherIoName(display, alias), "game.gba") == 0);
}

static void test_boundary_names(void)
{
	char display[100];
	char alias[16];
	char name[256];

	memset(name, 'a', 99);
	name[99] = 0;
	assert(LauncherStoreName(display, sizeof(display), alias, sizeof(alias),
		name, "LONG~1.GBA"));
	assert(strlen(display) == 99);
	assert(alias[0] == 0);

	strcpy(name + 99, "b");
	assert(LauncherStoreName(display, sizeof(display), alias, sizeof(alias),
		name, "LONG~2.GBA"));
	assert(strlen(display) == 99);
	assert(strcmp(alias, "LONG~2.GBA") == 0);
	assert(strcmp(LauncherIoName(display, alias), "LONG~2.GBA") == 0);

	memset(name, 'x', 255);
	name[255] = 0;
	assert(LauncherStoreName(display, sizeof(display), alias, sizeof(alias),
		name, "LONG~3.GBA"));
	assert(strlen(display) == 99);
	assert(strcmp(alias, "LONG~3.GBA") == 0);
}

static void test_missing_alias_is_rejected(void)
{
	char display[100];
	char alias[16];
	char name[128];
	memset(name, 'q', 120);
	name[120] = 0;
	assert(!LauncherStoreName(display, sizeof(display), alias, sizeof(alias),
		name, ""));
	assert(!LauncherStoreName(display, sizeof(display), alias, sizeof(alias),
		name, NULL));
}

static void test_alias_is_bounded(void)
{
	char display[16];
	char alias[5];
	assert(LauncherStoreName(display, sizeof(display), alias, sizeof(alias),
		"this-name-is-longer-than-display", "VERY-LONG-ALIAS"));
	assert(strlen(display) == sizeof(display) - 1);
	assert(strcmp(alias, "VERY") == 0);
}

int main(void)
{
	test_short_name();
	test_boundary_names();
	test_missing_alias_is_rejected();
	test_alias_is_bounded();
	puts("AIR launcher long-name policy passed.");
	return 0;
}

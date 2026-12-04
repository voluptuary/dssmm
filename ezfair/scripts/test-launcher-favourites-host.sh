#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
cat >"$work/test.c" <<'EOF'
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "launcher_favourites.h"

int main(void)
{
	char paths[AIR_MAX_FAVOURITES][AIR_FAVOURITE_PATH_MAX] = {{0}};
	unsigned long count = 0;
	char too_long[AIR_FAVOURITE_PATH_MAX + 1];
	char max_path[AIR_FAVOURITE_PATH_MAX];

	assert(AirFavouriteToggle(paths, &count, "/Games/one.gba") == AIR_FAVOURITE_ADDED);
	assert(count == 1 && !strcmp(paths[0], "/Games/one.gba"));
	assert(AirFavouriteToggle(paths, &count, "/games/ONE.GBA") == AIR_FAVOURITE_REMOVED);
	assert(count == 0 && paths[0][0] == 0);
	assert(AirFavouriteToggle(paths, &count, "Games/one.gba") == AIR_FAVOURITE_INVALID);
	assert(AirFavouriteToggle(paths, &count, "/Games/\nrom.gba") == AIR_FAVOURITE_INVALID);

	for(unsigned int i = 0; i < AIR_MAX_FAVOURITES; i++)
	{
		char path[AIR_FAVOURITE_PATH_MAX];
		snprintf(path, sizeof(path), "/Games/%u.gba", i);
		assert(AirFavouriteToggle(paths, &count, path) == AIR_FAVOURITE_ADDED);
	}
	assert(count == AIR_MAX_FAVOURITES);
	assert(AirFavouriteToggle(paths, &count, "/Games/full.gba") == AIR_FAVOURITE_FULL);
	assert(AirFavouriteToggle(paths, &count, "/Games/0.gba") == AIR_FAVOURITE_REMOVED);
	assert(count == AIR_MAX_FAVOURITES - 1);
	assert(!strcmp(paths[0], "/Games/1.gba"));

	memset(max_path, 'x', sizeof(max_path));
	max_path[0] = '/';
	max_path[sizeof(max_path) - 1] = 0;
	assert(strlen(max_path) == AIR_FAVOURITE_PATH_MAX - 1);
	assert(AirFavouriteToggle(paths, &count, max_path) == AIR_FAVOURITE_ADDED);
	assert(!strcmp(paths[count - 1], max_path));
	assert(AirFavouriteToggle(paths, &count, max_path) == AIR_FAVOURITE_REMOVED);

	memset(too_long, 'x', sizeof(too_long));
	too_long[0] = '/';
	too_long[AIR_FAVOURITE_PATH_MAX] = 0;
	assert(AirFavouriteToggle(paths, &count, too_long) == AIR_FAVOURITE_INVALID);
	assert(AirFavouriteToggle(paths, &count, "/") == AIR_FAVOURITE_INVALID);
	return 0;
}
EOF
gcc -std=c99 -O2 -Wall -Wextra -Werror -I"$root/source" "$work/test.c" -o "$work/test"
"$work/test"
echo "AIR Favorites list bounds, duplicate handling and removal passed."

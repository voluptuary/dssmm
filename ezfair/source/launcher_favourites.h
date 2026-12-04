/* Origin: OMEGA DE launcher, Apache-2.0. DSSMM AIR favorites helper,
   adapted for a bounded persisted list, 2026-12-04. */
#ifndef LAUNCHER_FAVOURITES_H
#define LAUNCHER_FAVOURITES_H

#include <stddef.h>
#include <string.h>
#include <strings.h>

#define AIR_MAX_FAVOURITES 10U
#define AIR_FAVOURITE_PATH_MAX 128U

enum AirFavouriteResult
{
	AIR_FAVOURITE_INVALID = -1,
	AIR_FAVOURITE_FULL = 0,
	AIR_FAVOURITE_ADDED = 1,
	AIR_FAVOURITE_REMOVED = 2
};

static inline int AirFavouriteToggle(char paths[AIR_MAX_FAVOURITES][AIR_FAVOURITE_PATH_MAX],
	unsigned long *count, const char *path)
{
	unsigned long i;
	size_t length;

	if(!paths || !count || !path || path[0] != '/')
		return AIR_FAVOURITE_INVALID;
	if(*count > AIR_MAX_FAVOURITES)
		return AIR_FAVOURITE_INVALID;
	length = strlen(path);
	if(length < 2 || length >= AIR_FAVOURITE_PATH_MAX ||
		strchr(path, '\r') || strchr(path, '\n'))
		return AIR_FAVOURITE_INVALID;

	for(i = 0; i < *count; i++)
	{
		if(!strcasecmp(paths[i], path))
		{
			for(; i + 1 < *count; i++)
				memcpy(paths[i], paths[i + 1], AIR_FAVOURITE_PATH_MAX);
			memset(paths[--*count], 0, AIR_FAVOURITE_PATH_MAX);
			return AIR_FAVOURITE_REMOVED;
		}
	}

	if(*count >= AIR_MAX_FAVOURITES)
		return AIR_FAVOURITE_FULL;
	memcpy(paths[*count], path, length + 1);
	(*count)++;
	return AIR_FAVOURITE_ADDED;
}

#endif

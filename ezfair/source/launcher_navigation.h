/* DSSMM launcher navigation, from the OMEGA DE lane (Apache-2.0);
   adapted for the AIR ten-row browser, 2026-12-03. */
#ifndef LAUNCHER_NAVIGATION_H
#define LAUNCHER_NAVIGATION_H

#include <strings.h>

#define LAUNCHER_BROWSER_ROWS 10U

/* DE wraps carousel neighbours at the list ends when Wrap list allows it.
   "On, Not SYSTEM" keeps the EZ-FLASH system folder non-wrapping. */
static inline unsigned int LauncherNavigationWrapAllowed(unsigned int wrap,
	const char *path)
{
	if(wrap == 1)
		return 1;
	if(wrap != 2)
		return 0;
	if(!path || strncasecmp(path, "/SYSTEM", 7))
		return 1;
	return path[7] != '\0' && path[7] != '/';
}



static inline unsigned int LauncherNavigationStepIndex(unsigned int current,
	unsigned int total, int direction, unsigned int wrap)
{
	if(!total || current >= total || direction == 0)
		return current;

	if(direction > 0)
	{
		if(current < total - 1)
			return current + 1;
		return wrap ? 0 : current;
	}

	if(current > 0)
		return current - 1;
	return wrap ? total - 1 : current;
}

/* Neighbour index for a carousel side slot, or total for no neighbour. */
static inline unsigned int LauncherNavigationNeighbour(unsigned int selected,
	unsigned int total, int direction, unsigned int wrap)
{
	if(total < 2)
		return total;
	if(wrap)
		return LauncherNavigationStepIndex(selected, total, direction, 1);
	if(direction < 0)
		return selected ? selected - 1 : total;
	return selected + 1 < total ? selected + 1 : total;
}

/* Keep a valid selection visible after movement or a directory rescan. */
static inline unsigned int LauncherNavigationShowIndex(unsigned int index,
	unsigned int total, unsigned int *offset)
{
	unsigned int max_offset = total > LAUNCHER_BROWSER_ROWS ?
		total - LAUNCHER_BROWSER_ROWS : 0;

	if(!total)
	{
		*offset = 0;
		return 0;
	}
	if(index >= total)
		index = total - 1;
	if(*offset > max_offset)
		*offset = max_offset;
	if(index < *offset)
		*offset = index;
	else if(index - *offset >= LAUNCHER_BROWSER_ROWS)
		*offset = index - (LAUNCHER_BROWSER_ROWS - 1);
	return index - *offset;
}

/* Map a browser selection to a file entry, excluding folders and empty rows. */
static inline int LauncherNavigationFileIndex(unsigned int index,
	unsigned int folders, unsigned int files)
{
	if(index < folders || index - folders >= files)
		return -1;
	return (int)(index - folders);
}

#endif

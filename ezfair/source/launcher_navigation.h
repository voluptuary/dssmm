/* DSSMM launcher navigation, from the OMEGA DE lane (Apache-2.0);
   adapted for the AIR ten-row browser, 2026-12-03. */
#ifndef LAUNCHER_NAVIGATION_H
#define LAUNCHER_NAVIGATION_H

#define LAUNCHER_BROWSER_ROWS 10U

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

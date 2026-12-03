/* DSSMM long-name record policy, adapted from the OMEGA DE lane
   (Apache-2.0); 2026-12-03. */
#ifndef LAUNCHER_NAMES_H
#define LAUNCHER_NAMES_H

#include <stddef.h>
#include <string.h>

/* Keep the display prefix and FatFs's unique 8.3 alias. A long entry without
   an alias is rejected rather than addressed through a truncated prefix. */
static inline int LauncherStoreName(char *display, size_t display_size,
	char *alias, size_t alias_size, const char *name, const char *shortname)
{
	size_t length = strlen(name);
	if(!display_size || !alias_size)
		return 0;
	if(length < display_size)
	{
		memcpy(display, name, length + 1);
		alias[0] = 0;
	}
	else
	{
		if(!shortname || !shortname[0])
			return 0;
		memcpy(display, name, display_size - 1);
		display[display_size - 1] = 0;
		strncpy(alias, shortname, alias_size - 1);
		alias[alias_size - 1] = 0;
	}
	return 1;
}

static inline const char *LauncherIoName(const char *display, const char *alias)
{
	return alias[0] ? alias : display;
}

#endif

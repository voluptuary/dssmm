/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef __FAVOURITE__H__
#define __FAVOURITE__H__

#include <stdbool.h>

#define FAVOURITE_MAX_ENTRIES 10
#define FAVOURITE_PATH_MAX    256
#define FAVOURITES_FILEPATH   "/SYSTEM/FAVOURITES.TXT"

/* Path list shared with the DE lane (one full path per line). */
typedef struct {
  unsigned count;
  /* An overlong row was seen; saving would drop it, so refuse to write. */
  bool blocked;
  char path[FAVOURITE_MAX_ENTRIES][FAVOURITE_PATH_MAX];
} t_favourites;

bool favourite_load(t_favourites *favourites);
bool favourite_save(const t_favourites *favourites);
int favourite_find(const t_favourites *favourites, const char *path);
bool favourite_toggle(t_favourites *favourites, const char *path);

#endif

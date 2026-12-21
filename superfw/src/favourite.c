/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <string.h>

#include "favourite.h"

#include "common.h"
#include "util.h"
#include "fatfs/ff.h"

#pragma GCC optimize ("Os")

/* A failed read must not turn a partial list into a successful replacement. */
static bool favourites_read_ok = true;

static unsigned append_favourite_line(t_favourites *favourites, char *line, unsigned length) {
  if (length && line[length - 1] == '\r') --length;
  line[length] = 0;
  if (!length || line[0] != '/') return favourites->count;
  if (length >= FAVOURITE_PATH_MAX) {
    /* Do not later rewrite away a row the cache could not preserve. */
    favourites->blocked = true;
    return favourites->count;
  }
  if (favourites->count >= FAVOURITE_MAX_ENTRIES) {
    /* A row past the cache would be dropped by the next save. */
    favourites->blocked = true;
    return favourites->count;
  }
  memcpy(favourites->path[favourites->count], line, length + 1);
  return favourites->count + 1;
}

bool favourite_load(t_favourites *favourites) {
  if (!favourites) return false;
  favourites_read_ok = true;
  favourites->count = 0;
  favourites->blocked = false;
  char backup[64];
  if (strlen(FAVOURITES_FILEPATH) + 5 <= sizeof(backup)) {
    strcpy(backup, FAVOURITES_FILEPATH);
    strcat(backup, ".bak");
    if (f_stat(FAVOURITES_FILEPATH, 0) == FR_NO_FILE && f_stat(backup, 0) == FR_OK &&
        f_rename(backup, FAVOURITES_FILEPATH) != FR_OK) {
      favourites_read_ok = false;
      return false;
    }
  }
  FIL file;
  FRESULT result = f_open(&file, FAVOURITES_FILEPATH, FA_READ);
  if (result != FR_OK) {
    favourites_read_ok = result == FR_NO_FILE || result == FR_NO_PATH;
    return favourites_read_ok;
  }
  char block[512], line[FAVOURITE_PATH_MAX] __attribute__((aligned(4)));
  unsigned used = 0;
  bool discard = false, overflow = false;
  while (!favourites->blocked) {
    UINT got;
    if (f_read(&file, block, sizeof(block), &got) != FR_OK) {
      favourites_read_ok = false;
      break;
    }
    if (!got) {
      if (used && !discard) favourites->count = append_favourite_line(favourites, line, used);
      else if (used && overflow) favourites->blocked = true;
      break;
    }
    for (unsigned i = 0; i < got && !favourites->blocked; ++i) {
      if (block[i] == '\n') {
        if (!discard) favourites->count = append_favourite_line(favourites, line, used);
        else if (overflow) favourites->blocked = true;
        used = 0;
        discard = false;
        overflow = false;
      } else if (!discard) {
        if (!block[i]) discard = true;
        else if (used == sizeof(line) - 1) { discard = true; overflow = true; }
        else line[used++] = block[i];
      }
    }
  }
  if (f_close(&file) != FR_OK) favourites_read_ok = false;
  return favourites_read_ok;
}

static bool favourite_flush_file(const t_favourites *favourites) {
  char temporary[64], backup[64];
  if (strlen(FAVOURITES_FILEPATH) + 5 > sizeof(temporary)) return false;
  strcpy(temporary, FAVOURITES_FILEPATH);
  strcat(temporary, ".tmp");
  strcpy(backup, FAVOURITES_FILEPATH);
  strcat(backup, ".bak");
  if (f_stat(FAVOURITES_FILEPATH, 0) == FR_NO_FILE && f_stat(backup, 0) == FR_OK)
    if (f_rename(backup, FAVOURITES_FILEPATH) != FR_OK) return false;
  FIL file;
  if (f_open(&file, temporary, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return false;
  for (unsigned i = 0; i < favourites->count; ++i) {
    UINT written;
    unsigned length = strlen(favourites->path[i]);
    if (f_write(&file, favourites->path[i], length, &written) != FR_OK ||
        written != length ||
        f_write(&file, "\n", 1, &written) != FR_OK || written != 1) {
      f_close(&file);
      return false;
    }
  }
  if (f_close(&file) != FR_OK) return false;
  bool existed = f_stat(FAVOURITES_FILEPATH, 0) == FR_OK;
  if (f_stat(backup, 0) == FR_OK && f_unlink(backup) != FR_OK) return false;
  if (existed && f_rename(FAVOURITES_FILEPATH, backup) != FR_OK) return false;
  if (f_rename(temporary, FAVOURITES_FILEPATH) != FR_OK) {
    if (existed) f_rename(backup, FAVOURITES_FILEPATH);
    return false;
  }
  if (existed) f_unlink(backup);
  return true;
}

bool favourite_save(const t_favourites *favourites) {
  if (!favourites || favourites->blocked || !favourites_read_ok) return false;
  FRESULT result = f_mkdir(SYSTEM_DIR);
  if (result != FR_OK && result != FR_EXIST) return false;
  return favourite_flush_file(favourites);
}

int favourite_find(const t_favourites *favourites, const char *path) {
  if (!favourites || !path) return -1;
  for (unsigned i = 0; i < favourites->count; ++i)
    if (!strcmp(favourites->path[i], path)) return (int)i;
  return -1;
}

bool favourite_toggle(t_favourites *favourites, const char *path) {
  if (!favourites || !path || path[0] != '/' ||
      strlen(path) >= FAVOURITE_PATH_MAX) return false;
  int index = favourite_find(favourites, path);
  if (index >= 0) {
    if ((unsigned)index + 1 < favourites->count)
      memmove(favourites->path[index], favourites->path[index + 1],
              (favourites->count - index - 1) * FAVOURITE_PATH_MAX);
    favourites->count--;
    return true;
  }
  if (favourites->count >= FAVOURITE_MAX_ENTRIES) return false;
  strcpy(favourites->path[favourites->count++], path);
  return true;
}

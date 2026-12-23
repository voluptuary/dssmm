/*
 * Copyright (C) 2024 David Guillen Fandos <david@davidgf.net>
 *
 * This program is free software: you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation, either version 3 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.	 See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see
 * <http://www.gnu.org/licenses/>.
 */

#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "util.h"
#include "config.h"
#include "utf_util.h"
#include "nanoprintf.h"

void strbcpy(char *dst, const char *src, unsigned size) {
  for (unsigned i = 0; i < size - 1 && src[i]; ++i)
    *dst++ = src[i];
  *dst = 0;
}

const char *file_basename(const char *fullpath) {
  const char * ret = strrchr(fullpath, '/');
  if (!ret)
    return fullpath;
  return &ret[1];
}

void file_dirname(const char *fullpath, char *dirname) {
  size_t len = strlen(fullpath);
  if(len >= MAX_FN_LEN) len = MAX_FN_LEN - 1;
  memcpy(dirname, fullpath, len);
  dirname[len] = 0;
  char *p = strrchr(dirname, '/');
  if (p)
    *p = 0;
}

// Returns a pointer to the first extension char for a file name extension.
const char *find_extension(const char *s) {
  const char *p = &s[strlen(s)];
  while (p != s) {
    if (*p == '/')
      return NULL;   // Has no extension!
    else if (*p == '.')
      return p + 1;
    p--;
  }
  return NULL;     // Has no extension, nor a path
}

void replace_extension(char *fn, const char *newext) {
  // Change or append the extension (if it has none). Callers pass
  // MAX_FN_LEN buffers; never write past that bound.
  const char *p = find_extension(fn);
  size_t len, elen, room;
  if (p)
    fn[p - fn - 1] = 0;   // Truncate file at extension

  len = strlen(fn);
  if(len >= MAX_FN_LEN) len = MAX_FN_LEN - 1;
  fn[len] = 0;
  elen = strlen(newext);
  room = (MAX_FN_LEN - 1) - len;
  if(elen > room) elen = room;
  memcpy(fn + len, newext, elen);
  fn[len + elen] = 0;
}

unsigned parseuint(const char *s) {
  unsigned ret = 0;
  while (*s)
    ret = ret * 10 + (*s++ - '0');

  return ret;
}

void human_size(char *s, unsigned ml, uint32_t sz) {
  if (sz < 1024)
    memcpy(s, "1K", 3);
  else if (sz < 1024*1024)
    npf_snprintf(s, ml, "%uK", (unsigned int)(sz >> 10));
  else
    npf_snprintf(s, ml, "%uM", (unsigned int)(sz >> 20));
}

void human_size_kb(char *s, unsigned ml, uint32_t sz) {
  if (sz < 1024)
    memcpy(s, "<1MiB", 6);
  else if (sz < 1024*1024)
    npf_snprintf(s, ml, "%u.%uMiB", (unsigned int)(sz >> 10), (unsigned int)((sz & 0x3ff) * 10) >> 10);
  else
    npf_snprintf(s, ml, "%u.%uGiB", (unsigned int)(sz >> 20), (unsigned int)((sz & 0xfffff) * 10) >> 20);
}

static const uint8_t daycnt[2][12] = {
  { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 },
  { 31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 },
};

static inline bool isleap(uint8_t year) {
  return (year & 3) == 0;
}

// Converts date/time to timestamp (2000...2099)
uint32_t date2timestamp(const t_dec_date *d) {
  unsigned ndays = d->day - 1;
  unsigned y = 0;
  while (y + 4 <= d->year) {
    ndays += 366 + 3 * 365;
    y += 4;
  }
  while (y < d->year) {
    ndays += isleap(y) ? 366 : 365;
    y++;
  }
  for (unsigned m = 0; m < d->month - 1; m++)
    ndays += daycnt[isleap(d->year) ? 1 : 0][m];
  return d->sec + 60 * d->min + 3600 * d->hour + 24*3600 * ndays;
}

// Converts timestamp to date/time
void timestamp2date(uint32_t ts, t_dec_date *out) {
  out->sec = ts % 60;
  ts /= 60;
  out->min = ts % 60;
  ts /= 60;
  out->hour = ts % 24;
  ts /= 24;

  /* year is int8_t and the documented range is 2000-2099; clamp instead of
     wrapping for an out-of-range persisted timestamp. */
  out->year = 0;
  while(out->year < 99) {
    unsigned dcnt = isleap((uint8_t)out->year) ? 366 : 365;
    if (ts < dcnt)
      break;
    out->year++;
    ts -= dcnt;
  }

  out->month = 1;
  while(out->month < 12) {
    unsigned mcnt = daycnt[isleap((uint8_t)out->year) ? 1 : 0][out->month - 1];
    if (ts < mcnt)
      break;
    ts -= mcnt;
    out->month++;
  }

  out->day = ts + 1;
  { unsigned maxday = daycnt[isleap((uint8_t)out->year) ? 1 : 0][out->month - 1];
    if (out->day > (int)maxday) out->day = maxday; }
}

void fixdate(t_dec_date *d) {
  if (d->year > 99)     d->year = 0;
  else if (d->year < 0) d->year = 99;

  if (d->hour > 23)     d->hour = 0;
  else if (d->hour < 0) d->hour = 23;

  if (d->min > 59)     d->min = 0;
  else if (d->min < 0) d->min = 59;

  if (d->sec > 59)     d->sec = 0;
  else if (d->sec < 0) d->sec = 59;

  if (d->month <= 0)      d->month = 12;
  else if (d->month > 12) d->month = 1;

  const uint8_t totd = daycnt[isleap(d->year) ? 1 : 0][d->month - 1];

  if (d->day > totd)    d->day = 1;
  else if (d->day <= 0) d->day = totd;
}

void memcpy32(void *restrict dst, const void *restrict src, unsigned count) {
  uint32_t *dst32 = (uint32_t*)dst;
  uint32_t *src32 = (uint32_t*)src;
  for (unsigned i = 0; i < count; i+=4)
    *dst32++ = *src32++;
}

void memset32(void * dst, uint32_t value, unsigned count) {
  uint32_t *dst32 = (uint32_t*)dst;
  for (unsigned i = 0; i < count; i+=4)
    *dst32++ = value;
}

void memmove32(void *dst, void *src, unsigned count) {
  // Move forward/backwards depending on the pointer overlap.
  if (dst == src || !count)
    return;

  // Word copies for the bulk, exact byte copies for the tail (callers pass
  // arbitrary lengths such as font size plus cheat file size).
  uint8_t *dst8 = (uint8_t*)dst;
  uint8_t *src8 = (uint8_t*)src;
  unsigned words = count & ~3U;

  /* ARM word accesses require alignment; fall back to bytes otherwise. */
  if (((uintptr_t)dst | (uintptr_t)src) & 3U) {
    if ((uintptr_t)dst < (uintptr_t)src)
      for (unsigned i = 0; i < count; i++) dst8[i] = src8[i];
    else
      for (unsigned i = count; i-- > 0;) dst8[i] = src8[i];
    return;
  }

  if ((uintptr_t)dst < (uintptr_t)src) {
    // Copy regularly, the dest buffer is *before* the src one.
    uint32_t *dst32 = (uint32_t*)dst;
    uint32_t *src32 = (uint32_t*)src;
    for (unsigned i = 0; i < words; i+=4)
      *dst32++ = *src32++;
    for (unsigned i = words; i < count; i++)
      dst8[i] = src8[i];
  } else {
    // Copy backwards, otherwise we destroy the src buffer: tail first, then
    // whole words from the end.
    for (unsigned i = count; i-- > words;)
      dst8[i] = src8[i];
    uint32_t *dst32 = (uint32_t*)(dst8 + words);
    uint32_t *src32 = (uint32_t*)(src8 + words);
    for (unsigned i = 0; i < words; i+=4)
      *(--dst32) = *(--src32);
  }
}



/* Presentation only: callers retain the untouched filename for IO/artwork. */
void clean_display_name(char *out,unsigned capacity,const char *name) {
  if(!capacity)return;
  const char *base=file_basename(name),*end=base+strlen(base),*dot=strrchr(base,'.');
  if(dot && dot>base)end=dot;
  unsigned used=0;bool space=false;
  for(const char *p=base;p<end;) {
    if(*p=='(' || *p=='[') {
      char close=*p=='('?')':']';const char *q=p+1;unsigned depth=1;
      while(q<end && depth){if(*q==*p)++depth;else if(*q==close)--depth;++q;}
      if(!depth){p=q;space=used!=0;continue;}
    }
    if(*p==' ' || *p=='\t'){space=used!=0;++p;continue;}
    if(space && used+1<capacity)out[used++]=' ';
    space=false;if(used+1>=capacity)break;
    out[used++]=*p++;
  }
  out[used]=0;
  /* A file made entirely of tags still needs an identifiable label. */
  if(!used)strbcpy(out,base,capacity);
}

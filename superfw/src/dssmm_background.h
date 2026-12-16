/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef DSSMM_BACKGROUND_H
#define DSSMM_BACKGROUND_H
#include <stdint.h>
#include <stdbool.h>
/* Palette0..15 reserved for background; logo screen supplies its own palette. */
/* Exact native startup tiles in the read-only font/resource partition. */
const uint8_t *dssmm_icon_pixels(unsigned expected_size);
void dssmm_background_palette(volatile uint16_t *palette,bool dark);
enum {DSSMM_BG_LIST,DSSMM_BG_START,DSSMM_BG_SETTINGS,DSSMM_BG_HORIZONTAL,
      DSSMM_BG_VERTICAL,DSSMM_BG_GRID};
void dssmm_background_draw(volatile uint8_t *frame,bool dark,unsigned kind);
void dssmm_background_clear(volatile uint8_t *frame,bool dark,unsigned x,unsigned y,unsigned width,unsigned height);
/* Solid single-colour fill (the clear() scanline colour `a` on every
   row): backs list artwork so the selection bar stays behind it. */
void dssmm_background_solid(volatile uint8_t *frame,bool dark,unsigned x,unsigned y,unsigned width,unsigned height);
#endif

/* Indexed Mode 4 artwork effects shared by the list and carousel renderers. */
#ifndef DSSMM_THUMB_EFFECTS_H
#define DSSMM_THUMB_EFFECTS_H

#include <stdbool.h>
#include <stdint.h>

static inline int thumb_inset(int row, int height)
{
  static const uint8_t inset[] = {5, 3, 2, 1, 1};
  int edge = row < height / 2 ? row : height - 1 - row;
  return edge < 5 ? inset[edge] : 0;
}

static inline void thumb_write_pixel(volatile uint8_t *row, int x, uint8_t color)
{
  /* A byte store to GBA bitmap VRAM writes both pixels in the halfword. */
  volatile uint16_t *pair = (volatile uint16_t *)row + x / 2;
  if (x & 1) *pair = (*pair & 0x00ff) | (color << 8);
  else *pair = (*pair & 0xff00) | color;
}

static inline void thumb_effect_span(volatile uint8_t *row, int first, int end, uint8_t color)
{
  if (first < 0) first = 0;
  if (end > 240) end = 240;
  if (first >= end) return;
  if (first & 1) thumb_write_pixel(row, first++, color);
  uint16_t pair = color | (color << 8);
  for (; first + 1 < end; first += 2)
    ((volatile uint16_t *)row)[first / 2] = pair;
  if (first < end) thumb_write_pixel(row, first, color);
}

__attribute__((optimize("Os"), unused))
static void thumb_corner_transfer(volatile uint8_t *frame, int x, int y, int w, int h,
                                  uint8_t *saved, bool restore)
{
  unsigned n = 0;
  for (int dy = 0; dy < h; ++dy) {
    int sy = y + dy;
    if ((unsigned)sy >= 160 || (dy >= 5 && dy < h - 5)) continue;
    int inset = thumb_inset(dy, h);
    volatile uint8_t *row = frame + sy * 240;
    for (int corner = 0; corner < 2; ++corner) {
      int first = corner ? x + w - inset : x;
      int end = corner ? x + w : x + inset;
      if (corner && first < x + inset) first = x + inset;
      if (first < 0) first = 0;
      if (end > x + w) end = x + w;
      if (end > 240) end = 240;
      for (int px = first; px < end; ++px) {
        if (restore) thumb_write_pixel(row, px, saved[n++]);
        else saved[n++] = row[px];
      }
    }
  }
}

/* Four-connected outline of the visible silhouette. Intervals are centered
   on the same x coordinate, so the adjacent rows can only widen the ring. */
__attribute__((optimize("Os"), unused))
static void thumb_draw_border(volatile uint8_t *frame, int x, int y, int w, int h,
                              uint8_t color, bool rounded)
{
  for (int dy = -1; dy <= h; ++dy) {
    int sy = y + dy;
    if ((unsigned)sy >= 160) continue;
    int own = (unsigned)dy < (unsigned)h ? (rounded ? thumb_inset(dy, h) : 0) : w;
    int above = dy > 0 ? (rounded ? thumb_inset(dy - 1, h) : 0) : w;
    int below = dy + 1 < h ? (rounded ? thumb_inset(dy + 1, h) : 0) : w;
    int outer = above < below ? above : below;
    volatile uint8_t *row = frame + sy * 240;
    if (2 * own < w) {
      if (own - 1 < outer) outer = own - 1;
      thumb_effect_span(row, x + outer, x + own, color);
      thumb_effect_span(row, x + w - own, x + w - outer, color);
    } else if (2 * outer < w) {
      thumb_effect_span(row, x + outer, x + w - outer, color);
    }
  }
}

#endif

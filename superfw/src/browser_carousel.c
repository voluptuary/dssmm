#include <stddef.h>
#include "browser_carousel.h"
#include "browser_motion.h"

static int scale_nearest(int value, int scale) {
  int scaled = value * scale;
  if (scaled < 0)
    return -((-scaled + BROWSER_MOTION_UNIT / 2) / BROWSER_MOTION_UNIT);
  return (scaled + BROWSER_MOTION_UNIT / 2) / BROWSER_MOTION_UNIT;
}

unsigned browser_carousel_layout(bool vertical, int selected, int count, int offset, bool wrap,
                                 bool equal_sides, int vertical_align, int horizontal_align,
                                 browser_carousel_item items[3]) {
  if (!items || count <= 0 || selected < 0 || selected >= count) return 0;
  unsigned total = 0;
  int focused_slot = 0, focused_distance = 0x7fffffff;
  for (int slot = -1; slot <= 1; ++slot) {
    if(count==1 && slot)continue;
    int index=browser_carousel_index(selected+slot,count,wrap);
    if(index<0)continue;
    int position = slot * BROWSER_MOTION_UNIT + offset;
    int distance = position < 0 ? -position : position;
    if (distance < focused_distance) {
      focused_slot = slot;
      focused_distance = distance;
    }
  }
  for (int slot = -1; slot <= 1; ++slot) {
    if(count==1 && slot)continue;
    int index=browser_carousel_index(selected+slot,count,wrap);
    if(index<0)continue;
    int position = slot * BROWSER_MOTION_UNIT + offset;
    int distance = position < 0 ? -position : position;
    int w = vertical ? 84 : 120;
    int h = vertical ? 56 : 80;
    int side_w = equal_sides ? w : vertical ? 48 : 60;
    int side_h = equal_sides ? h : vertical ? 32 : 40;
    int d = distance > BROWSER_MOTION_UNIT ? BROWSER_MOTION_UNIT : distance;
    /* Round the interpolated shrink to nearest. Truncation leaves a
       one-pixel oversize at distance UNIT-1, then visibly settles on the
       following frame when motion reaches zero. */
    w -= ((w - side_w) * d + BROWSER_MOTION_UNIT / 2) / BROWSER_MOTION_UNIT;
    h -= ((h - side_h) * d + BROWSER_MOTION_UNIT / 2) / BROWSER_MOTION_UNIT;
    int x, y;
    if (vertical) {
      x = 7 + scale_nearest(distance > BROWSER_MOTION_UNIT ? BROWSER_MOTION_UNIT : distance, 18);
      y = 62 + scale_nearest(position, position < 0 ? 38 : 62);
    } else {
      x = 120 + scale_nearest(position, 95) - w/2;
      y = 27 + scale_nearest(d, 20);
    }
    items[total++] = (browser_carousel_item){
      index, x, y, w, h, distance, slot == focused_slot
    };
  }
  {
    browser_carousel_item *focus = NULL;
    for (unsigned i = 0; i < total; ++i) if (items[i].focused) focus = &items[i];
    if (focus) {
      for (unsigned i = 0; i < total; ++i) {
        if (items[i].focused) continue;
        if (vertical) {
          if (vertical_align == BROWSER_SIDE_ALIGN_LEFT) items[i].x = focus->x;
          else if (vertical_align == BROWSER_SIDE_ALIGN_RIGHT) items[i].x = focus->x + focus->w - items[i].w;
        } else {
          if (horizontal_align == BROWSER_SIDE_ALIGN_TOP) items[i].y = focus->y;
          else if (horizontal_align == BROWSER_SIDE_ALIGN_BOTTOM) items[i].y = focus->y + focus->h - items[i].h;
        }
      }
    }
  }
  /* Neighbor rectangles can overlap the focused card, especially vertically. */
  for (unsigned i = 0; i + 1 < total; ++i) {
    if (!items[i].focused) continue;
    browser_carousel_item focus = items[i];
    for (unsigned j = i; j + 1 < total; ++j) items[j] = items[j + 1];
    items[total - 1] = focus;
    break;
  }
  return total;
}

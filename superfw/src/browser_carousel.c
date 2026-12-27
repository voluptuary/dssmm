#include <stddef.h>
#include "browser_carousel.h"
#include "browser_motion.h"

typedef struct { int x, y, w, h; } carousel_geometry;

static carousel_geometry slot_rect(bool vertical, int slot, bool equal,
                                   int vertical_align, int horizontal_align) {
  const int w = vertical ? 84 : 120, h = vertical ? 56 : 80;
  carousel_geometry rect = {vertical ? 7 : 60, vertical ? 62 : 27, w, h};
  if (!slot) return rect;
  if (!equal) {
    rect.w = vertical ? 48 : 60;
    rect.h = vertical ? 32 : 40;
  }
  if (vertical) {
    if (vertical_align == BROWSER_SIDE_ALIGN_RIGHT) rect.x += w - rect.w;
    else if (vertical_align != BROWSER_SIDE_ALIGN_LEFT) rect.x += (w - rect.w) / 2;
    rect.y = slot < 0 ? (equal ? 0 : 24) : 124;
    rect.y += (slot < 0 ? slot + 1 : slot - 1) * (rect.h + 6);
  } else {
    if (horizontal_align == BROWSER_SIDE_ALIGN_BOTTOM) rect.y += h - rect.h;
    else if (horizontal_align != BROWSER_SIDE_ALIGN_TOP) rect.y += (h - rect.h) / 2;
    rect.x = slot < 0 ? (equal ? -65 : -5) : 185;
    rect.x += (slot < 0 ? slot + 1 : slot - 1) * (rect.w + 5);
  }
  return rect;
}

static int slide(int from, int to, int progress) {
  return (from * (BROWSER_MOTION_UNIT - progress) + to * progress +
          BROWSER_MOTION_UNIT / 2) >> 8;
}

unsigned browser_carousel_layout(bool vertical, int selected, int count, int offset, bool wrap,
                                 bool equal_sides, int vertical_align, int horizontal_align,
                                 browser_carousel_item items[BROWSER_CAROUSEL_MAX_ITEMS]) {
  if (!items || count <= 0 || selected < 0 || selected >= count) return 0;
  unsigned total = 0, focus = 0;
  int closest = 0x7fffffff;
  int first = offset > 0 ? -2 : -1, last = offset < 0 ? 2 : 1;
  for (int slot = first; slot <= last; ++slot) {
    if (count == 1 && slot) continue;
    int index = browser_carousel_index(selected + slot, count, wrap);
    if (index < 0) continue;
    int position = slot * BROWSER_MOTION_UNIT + (count == 1 ? 0 : offset);
    int distance = position < 0 ? -position : position;
    int from = position >> 8;
    int progress = position - from * BROWSER_MOTION_UNIT;
    carousel_geometry item = slot_rect(vertical, from, equal_sides, vertical_align, horizontal_align);
    if (progress) {
      carousel_geometry next = slot_rect(vertical, from + 1, equal_sides, vertical_align, horizontal_align);
      item.x = slide(item.x, next.x, progress);
      item.y = slide(item.y, next.y, progress);
      item.w = slide(item.w, next.w, progress);
      item.h = slide(item.h, next.h, progress);
    }
    if (distance < closest || (distance == closest && slot == 0)) {
      focus = total;
      closest = distance;
    }
    items[total++] = (browser_carousel_item){index, item.x, item.y, item.w, item.h, false};
  }
  /* Neighbor rectangles can overlap the focused card, especially vertically. */
  browser_carousel_item selected_item = items[focus];
  selected_item.focused = true;
  for (unsigned i = focus; i + 1 < total; ++i) items[i] = items[i + 1];
  items[total - 1] = selected_item;
  return total;
}

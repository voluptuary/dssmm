#include <assert.h>
#include <stdint.h>
#include <string.h>

#include "artwork.h"
#include "browser_carousel.h"
#include "browser_motion.h"
#include "thumb_effects.h"

static uint16_t frame[240 * 160 / 2];
static uint8_t expected[240 * 160];
static uint16_t pixels[120 * 80 / 2];

/* Pixel oracle independent of the production row spans and VRAM stores. */
static bool visible(int x, int y, int w, int h, bool rounded)
{
  static const int corners[] = {5, 3, 2, 1, 1};
  if (x < 0 || x >= w || y < 0 || y >= h) return false;
  int edge = y < h - 1 - y ? y : h - 1 - y;
  int inset = rounded && edge < 5 ? corners[edge] : 0;
  return x >= inset && x < w - inset;
}

static void paint_card(const browser_carousel_item *item, bool box, bool rounded, bool border)
{
  artwork_info info = {.width = box ? 80 : 120, .height = 80, .transparent = true};
  uint8_t *source = (uint8_t *)pixels;
  for (unsigned i = 0; i < info.width * info.height; ++i)
    source[i] = i % 7 == 0 ? 0 : 32 + (i + 17 * item->index) % 160;
  int w = box ? item->h : item->w;
  int x = (item->x + (item->w - w) / 2) & ~1;
  int h = item->h, y = item->y;
  w &= ~1;
  if (x + w <= 0 || x >= 240 || y + h <= 16 || y >= 160) return;
  uint8_t color = item->focused ? 241 : 242;
  uint8_t saved[48];
  uint8_t *fb = (uint8_t *)frame;
  if (rounded) thumb_corner_transfer(fb, x, y, w, h, saved, false);
  assert(artwork_blit_scaled_cropped(frame, pixels, &info, x, y, w, h));
  if (rounded) thumb_corner_transfer(fb, x, y, w, h, saved, true);
  if (border) thumb_draw_border(fb, x, y, w, h, color, rounded);

  for (int row = -1; row <= h; ++row)
    for (int col = -1; col <= w; ++col) {
      int sx = x + col, sy = y + row;
      if ((unsigned)sx >= 240 || (unsigned)sy >= 160) continue;
      if (visible(col, row, w, h, rounded)) {
        if (sy < 16) continue;
        uint8_t pixel = source[row * 80 / h * info.width + col * info.width / w];
        if (pixel) expected[240 * sy + sx] = pixel;
      } else if (border && (visible(col-1, row, w, h, rounded) ||
                 visible(col+1, row, w, h, rounded) ||
                 visible(col, row-1, w, h, rounded) ||
                 visible(col, row+1, w, h, rounded))) {
        expected[240 * sy + sx] = color;
      }
    }
}

int main(void)
{
  for (unsigned flags = 0; flags < 32; ++flags)
    for (int direction = -1; direction <= 1; direction += 2) {
      browser_motion_state motion = {0};
      int offset = browser_motion_retarget(&motion, 0, direction);
      for (unsigned step = 0; step < 5; ++step) {
        browser_carousel_item items[BROWSER_CAROUSEL_MAX_ITEMS];
        offset = browser_motion_advance(&motion, offset, 1);
        unsigned count = browser_carousel_layout(flags & 1, 2, 5, offset, true,
            flags & 2, BROWSER_SIDE_ALIGN_RIGHT, BROWSER_SIDE_ALIGN_BOTTOM, items);
        /* Nonuniform underlay catches lost transparency or adjacent pixels. */
        for (unsigned i = 0; i < sizeof(expected); ++i) expected[i] = 1 + i % 23;
        memcpy(frame, expected, sizeof(frame));
        for (unsigned i = 0; i < count; ++i)
          if (items[i].x + items[i].w > 0 && items[i].x < 240 &&
              items[i].y + items[i].h > 16 && items[i].y < 160)
            paint_card(&items[i], flags & 4, flags & 8, flags & 16);
        assert(!memcmp(frame, expected, sizeof(frame)));
      }
    }
  return 0;
}

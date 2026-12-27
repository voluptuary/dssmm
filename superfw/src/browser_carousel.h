#ifndef DSSMM_BROWSER_CAROUSEL_H
#define DSSMM_BROWSER_CAROUSEL_H
#include <stdbool.h>

typedef struct {
  int index;
  int x, y, w, h;
  bool focused;
} browser_carousel_item;

static inline int browser_carousel_index(int index,int count,bool wrap) {
  if(count<=0)return -1;
  if(!wrap)return index<0 || index>=count?-1:index;
  index%=count;return index<0?index+count:index;
}
static inline int browser_carousel_step(int selected,int count,int direction,bool wrap) {
  int index=browser_carousel_index(selected+direction,count,wrap);
  return index<0?selected:index;
}
/* Side-alignment values shared by the Vertical/Horizontal side settings. */
#define BROWSER_SIDE_ALIGN_LEFT 0
#define BROWSER_SIDE_ALIGN_RIGHT 1
#define BROWSER_SIDE_ALIGN_CENTER 2
#define BROWSER_SIDE_ALIGN_CUSTOM 3
#define BROWSER_SIDE_ALIGN_TOP 0
#define BROWSER_SIDE_ALIGN_BOTTOM 1
#define BROWSER_CAROUSEL_MAX_ITEMS 4

/* Produces the visible neighbors in back-to-front order. */
unsigned browser_carousel_layout(bool vertical, int selected, int count, int offset, bool wrap,
                                 bool equal_sides, int vertical_align, int horizontal_align,
                                 browser_carousel_item items[BROWSER_CAROUSEL_MAX_ITEMS]);

#endif

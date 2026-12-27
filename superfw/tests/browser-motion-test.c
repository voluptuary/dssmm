#include <assert.h>
#include "browser_carousel.h"
#include "browser_motion.h"

static void index_order(browser_carousel_item items[BROWSER_CAROUSEL_MAX_ITEMS]) {
  assert(items[2].focused); /* Production painter order must put focus last. */
  for (unsigned i=0;i<3;++i) for(unsigned j=i+1;j<3;++j)
    if(items[j].index<items[i].index) {
      browser_carousel_item tmp=items[i];items[i]=items[j];items[j]=tmp;
    }
}

static const browser_carousel_item *find_item(const browser_carousel_item *items,
                                             unsigned count, int index) {
  for (unsigned i = 0; i < count; ++i)
    if (items[i].index == index) return &items[i];
  assert(0);
  return 0;
}
int main(void) {
  browser_step_input keys = {0};
  assert(browser_step_keys(&keys, 1, 1, 100, 0) == 1);
  assert(browser_step_keys(&keys, 1, 0, 109, 0) == 0);
  assert(browser_step_keys(&keys, 1, 0, 110, 1) == 0);
  assert(browser_step_keys(&keys, 1, 0, 112, 0) == 1);
  assert(browser_step_keys(&keys, 1, 0, 116, 0) == 0);
  assert(browser_step_keys(&keys, 1, 0, 117, 0) == 1);
  assert(browser_step_keys(&keys, 2, 2, 118, 1) == 0);
  assert(browser_step_keys(&keys, 0, 0, 119, 1) == 0);
  assert(browser_step_keys(&keys, 0, 0, 122, 0) == 2);
  assert(browser_step_keys(&keys, 0, 0, 123, 0) == 0);
  browser_motion_state motion = {0};
  int offset = browser_motion_retarget(&motion, 0, 1);
  assert(offset == 256);
  /* Fixed EZ-FLASH trajectory {85, 158, 211, 243, 256}; the remaining
   * distance after each frame is 171, 98, 45, 13, 0. */
  offset = browser_motion_advance(&motion, offset, 1); assert(offset == 171);
  offset = browser_motion_advance(&motion, offset, 1); assert(offset == 98);
  /* A second input mid-flight keeps the EZ lerp: from 98 the next
   * trajectory starts at 354 and its first frame lands on 237. */
  offset = browser_motion_retarget(&motion, offset, 1);
  assert(offset == 354);
  offset = browser_motion_advance(&motion, offset, 1); assert(offset == 237);
  offset = browser_motion_retarget(&motion, offset, -1);
  assert(offset == -19);
  offset = browser_motion_advance(&motion, offset, 1); assert(offset == -13);
  assert(browser_motion_advance(&motion, 0, 1) == 0);
  assert(browser_motion_retarget(&motion, 0, 9) == BROWSER_MOTION_LIMIT);
  assert(browser_motion_retarget(&motion, 0, -9) == -BROWSER_MOTION_LIMIT);
  /* Negative offset uses the same fixed trajectory magnitude. */
  motion.start = -256; motion.frame = 0;
  assert(browser_motion_advance(&motion, -256, 1) == -171);
  assert(browser_motion_advance(&motion, 256, 0) == 256);

  browser_carousel_item items[BROWSER_CAROUSEL_MAX_ITEMS];
  assert(browser_carousel_layout(false, 2, 5, 0, false, false, BROWSER_SIDE_ALIGN_CENTER, BROWSER_SIDE_ALIGN_CENTER, items) == 3);
  index_order(items);
  assert(items[0].index == 1 && items[1].index == 2 && items[2].index == 3);
  assert(items[1].focused && items[1].x == 60 && items[1].y == 27 &&
         items[1].w == 120 && items[1].h == 80);
  assert(items[0].x == -5 && items[0].y == 47 && items[0].w == 60 && items[0].h == 40);
  assert(items[2].x == 185 && items[2].y == 47 && items[2].w == 60 && items[2].h == 40);
  for (unsigned i = 0; i < 3; ++i)
    assert(items[i].w > 0 && items[i].h > 0);
  assert(browser_carousel_layout(false, 2, 5, 0, false, true, BROWSER_SIDE_ALIGN_CENTER, BROWSER_SIDE_ALIGN_CENTER, items) == 3);
  index_order(items);
  assert(items[0].w == 120 && items[0].h == 80 && items[2].w == 120 && items[2].h == 80);
  assert(browser_carousel_layout(false, 2, 5, 171, false, false, BROWSER_SIDE_ALIGN_CENTER, BROWSER_SIDE_ALIGN_CENTER, items) == 4);
  assert(items[3].focused && items[3].index == 1);
  assert(find_item(items, 4, 0)->x == -27); /* old outer card slides out */
  assert(find_item(items, 4, 3)->x == 228); /* new outer card slides in */
  assert(browser_carousel_layout(true, 2, 5, -171, false, false, BROWSER_SIDE_ALIGN_CENTER, BROWSER_SIDE_ALIGN_CENTER, items) == 4);
  assert(items[3].focused && items[3].index == 3);
  assert(find_item(items, 4, 1)->y == -1); /* new outer card enters at the top */
  assert(find_item(items, 4, 4)->y == 137); /* old outer card exits at the bottom */
  /* The outgoing side card must already be settled at offset 1, not
     shrink by a stray pixel when motion reaches zero on the next frame. */
  assert(browser_carousel_layout(false, 2, 5, 1, false, false, BROWSER_SIDE_ALIGN_CENTER, BROWSER_SIDE_ALIGN_CENTER, items) == 4);
  assert(find_item(items, 4, 1)->x == -5 && find_item(items, 4, 1)->w == 60);
  assert(browser_carousel_layout(false, 2, 5, -1, false, false, BROWSER_SIDE_ALIGN_CENTER, BROWSER_SIDE_ALIGN_CENTER, items) == 4);
  assert(find_item(items, 4, 3)->x == 185 && find_item(items, 4, 3)->w == 60);
  assert(browser_carousel_layout(true, 2, 5, 0, false, false, BROWSER_SIDE_ALIGN_CENTER, BROWSER_SIDE_ALIGN_CENTER, items) == 3);
  index_order(items);
  assert(items[1].focused && items[1].x == 7 && items[1].y == 62 &&
         items[1].w == 84 && items[1].h == 56);
  assert(items[0].x == 25 && items[0].y == 24 && items[0].w == 48 && items[0].h == 32);
  assert(items[2].x == 25 && items[2].y == 124 && items[2].w == 48 && items[2].h == 32);
  assert(browser_carousel_layout(true, 2, 5, 1, false, false, BROWSER_SIDE_ALIGN_CENTER, BROWSER_SIDE_ALIGN_CENTER, items) == 4);
  assert(find_item(items, 4, 1)->y == 24 && find_item(items, 4, 1)->h == 32);
  assert(browser_carousel_layout(true, 2, 5, -1, false, false, BROWSER_SIDE_ALIGN_CENTER, BROWSER_SIDE_ALIGN_CENTER, items) == 4);
  assert(find_item(items, 4, 3)->y == 124 && find_item(items, 4, 3)->h == 32);
  assert(browser_carousel_layout(true, 2, 5, 0, false, false, BROWSER_SIDE_ALIGN_LEFT, BROWSER_SIDE_ALIGN_CENTER, items) == 3);
  index_order(items);
  assert(items[0].x == 7 && items[2].x == 7);
  assert(browser_carousel_layout(true, 2, 5, 0, false, false, BROWSER_SIDE_ALIGN_RIGHT, BROWSER_SIDE_ALIGN_CENTER, items) == 3);
  index_order(items);
  assert(items[0].x == 43 && items[2].x == 43);
  assert(browser_carousel_layout(false, 2, 5, 0, false, false, BROWSER_SIDE_ALIGN_CENTER, BROWSER_SIDE_ALIGN_TOP, items) == 3);
  index_order(items);
  assert(items[0].y == 27 && items[2].y == 27);
  assert(browser_carousel_layout(false, 2, 5, 0, false, false, BROWSER_SIDE_ALIGN_CENTER, BROWSER_SIDE_ALIGN_BOTTOM, items) == 3);
  index_order(items);
  assert(items[0].y == 67 && items[2].y == 67);
  assert(browser_carousel_layout(false, 0, 1, 0, false, false, BROWSER_SIDE_ALIGN_CENTER, BROWSER_SIDE_ALIGN_CENTER, items) == 1 && items[0].index == 0);
  assert(browser_carousel_layout(true, 4, 5, 0, false, false, BROWSER_SIDE_ALIGN_CENTER, BROWSER_SIDE_ALIGN_CENTER, items) == 2);
  for (int vertical=0;vertical<2;++vertical)
    for (int count=1;count<=5;++count)
      for (int selected=0;selected<count;++selected)
        for (int offset=-BROWSER_MOTION_LIMIT;offset<=BROWSER_MOTION_LIMIT;offset+=16) {
          unsigned n=browser_carousel_layout(vertical,selected,count,offset,false,false,BROWSER_SIDE_ALIGN_CENTER,BROWSER_SIDE_ALIGN_CENTER,items);
          assert(n>=1 && n<=BROWSER_CAROUSEL_MAX_ITEMS && items[n-1].focused);
          unsigned focuses=0;
          for(unsigned i=0;i<n;++i) {
            focuses+=items[i].focused;
            assert(items[i].index>=0 && items[i].index<count);
            assert(items[i].x>=-500 && items[i].y>=-500);
            assert(items[i].w>=32 && items[i].w<=120 && items[i].h>=32 && items[i].h<=80);
            assert(items[i].x<=500 && items[i].y<=500);
          }
          assert(focuses==1);
        }
  for(int count=1;count<=20;++count)for(int selected=0;selected<count;++selected)
    for(int offset=-768;offset<=768;offset+=64) {
      unsigned n=browser_carousel_layout(false,selected,count,offset,true,false,BROWSER_SIDE_ALIGN_CENTER,BROWSER_SIDE_ALIGN_CENTER,items),focus=0;
      assert(n==(count==1?1u:(offset?4u:3u)));
      for(unsigned j=0;j<n;++j){assert(items[j].index>=0 && items[j].index<count);focus+=items[j].focused;}
      assert(focus==1);
    }
  assert(browser_carousel_step(0,16,-1,true)==15);
  assert(browser_carousel_step(15,16,1,true)==0);
  assert(browser_carousel_step(0,16,-1,false)==0);

}

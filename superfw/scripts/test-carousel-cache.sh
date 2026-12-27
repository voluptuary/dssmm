#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
python3 - "$root/src/menu.c" "${CAROUSEL_TEST_SOURCE:-$tmp/test.c}" <<'PY'
from pathlib import Path
import sys
import os
source=Path(os.environ.get("MENU_SOURCE",sys.argv[1])).read_text()
def function(name):
 signature='static void '+name+'('
 start=source.index(signature)
 while ';' in source[start:source.index('{',start)]:
  start=source.index(signature,start+len(signature))
 end=source.index('\n}',start)+2
 return source[start:end]
preamble=r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "artwork.h"
#include "browser_carousel.h"
#include "recent.h"
#include "util.h"
#define MAX_FN_LEN 256
#define MENUTAB_RECENT 0
#define MENUTAB_ROMBROWSE 1
#define MAX(a,b) ((a)>(b)?(a):(b))
#define MIN(a,b) ((a)<(b)?(a):(b))
#define AM_DIR 16
#define BG_COLOR 17
#define FG_COLOR 16
#define FT_COLOR 18
#define HI_COLOR 19
#define SCREEN_WIDTH 240
#define font_width(text) (strlen(text)*6)
#define THEME_DSSMM_LIGHT 6
#define THEME_DSSMM_DARK 7
static unsigned menu_theme,clean_list;
static unsigned browser_view=1,side_size;
static unsigned art_border_mode,art_rounded_corners;
static void thumb_corner_transfer(volatile uint8_t *f,int x,int y,int w,int h,uint8_t *s,bool r){(void)f;(void)x;(void)y;(void)w;(void)h;(void)s;(void)r;}
static uint8_t art_border_color(bool s){(void)s;return 0;}
static void thumb_draw_border(volatile uint8_t *f,int x,int y,int w,int h,uint8_t c,bool r){(void)f;(void)x;(void)y;(void)w;(void)h;(void)c;(void)r;}
static bool thumb_rounded_for(const artwork_info *info){(void)info;return art_rounded_corners!=0;}
static unsigned wrap_list_mode=1;
static bool wrap_enabled_for(const char*p){(void)p;return wrap_list_mode!=0;}
static unsigned vertical_side_align=2,horizontal_side_align=2;
static unsigned carousel_wrap;
#define dssmm_background_clear(...) ((void)0)
#define SCREEN_HEIGHT 160
#define MSG_BROW_EMPTY 0
#define dma_memset16(...) ((void)0)
#define dup8(x) (x)
#define draw_central_text(...) ((void)0)
#define draw_central_text_ovf(...) ((void)0)
#define draw_text_leftovf(...) ((void)0)
#define draw_text_ovf_rotate(...) ((void)0)
#define draw_rightj_text(...) ((void)0)
#define npf_snprintf snprintf
#define strbcpy(d,s,n) snprintf(d,n,"%s",s)
typedef struct { unsigned attr; char fname[32]; } t_centry;
static struct { unsigned menu_tab;struct { int selector,dispentries; char cpath[64]; } browser;struct { unsigned maxentries;int selector; } recent; } smenu={.menu_tab=MENUTAB_ROMBROWSE};
static struct state {
 CAROUSEL_STORAGE
 t_rentry rentries[10];
 uint8_t artwork_bmp_buffer[ARTWORK_BMP_MAX_SIZE];
 t_centry *filefilter[24];
}
#ifdef TEST_CART_BUS
*sdr_state=(void *)0x08000000;
#define state (*sdr_state)
#else
state, *sdr_state=&state;
#endif
CAROUSEL_METADATA
static uint16_t carousel_hot_pixels[ARTWORK_MAX_PIXELS/2];
static unsigned carousel_hot_generation,workspace_generation;
#define DSSMM_BG_HORIZONTAL 3
#define DSSMM_BG_VERTICAL 4
#define CAROUSEL_BG_CACHE_ADDR 0x08E10000u
static int carousel_bg_cache_kind=-1;
static bool carousel_bg_cache_dark;
typedef struct { int16_t x, y, w, h; } carousel_dirty_rect;
static carousel_dirty_rect carousel_prev_items[2][BROWSER_CAROUSEL_MAX_ITEMS];
static unsigned carousel_prev_count[2];
static int carousel_prev_kind[2];
static void carousel_background_restore_rects(volatile uint8_t *f,const carousel_dirty_rect *i,unsigned c){(void)f;(void)i;(void)c;}
static void carousel_background_restore_rect(volatile uint8_t *f,int x0,int y0,int x1,int y1){(void)f;(void)x0;(void)y0;(void)x1;(void)y1;}
static bool workspace_busy;
static uint16_t *menu_workspace_artwork(unsigned *generation) {
 *generation=workspace_generation;return workspace_busy?NULL:carousel_hot_pixels;
}
static bool carousel_hot_valid;
static int carousel_hot_index;
static unsigned hot_copies;
#define dma_memcpy16(d,s,n) (memcpy((d),(s),(n)*2),++hot_copies)
static bool artwork_cached;
static bool browser_fast_reuse, browser_fast_valid[2];
static unsigned artwork_mode=1;
static unsigned carousel_animation=1;
static int browser_motion_offset;
static unsigned loads, blits, icons, scales, directory_loads;
static unsigned browser_entry_icon(const t_centry *entry) { (void)entry; return 0; }
static unsigned guessicon(const char *name) { (void)name; return 0; }
static bool recent_artwork_load_to(const t_rentry *entry,uint8_t *pixels,
 artwork_info *info) { (void)entry;(void)pixels;(void)info;return false; }
static void render_icon(int x,int y,unsigned icon) { (void)x;(void)y;(void)icon;++icons; }
static bool artwork_load(const char *rom,unsigned mode,uint8_t *pixels,size_t capacity,
 uint8_t *bmp,size_t size,artwork_info *info) {
 (void)mode;(void)pixels;(void)capacity;(void)bmp;(void)size;
 ++loads; *info=(artwork_info){.width=mode ? 80 : 120,.height=80}; return !strstr(rom,"missing");
}
static bool artwork_load_directory(const char *rom,unsigned mode,uint8_t *pixels,size_t capacity,
 uint8_t *bmp,size_t size,artwork_info *info) {
 ++directory_loads;return artwork_load(rom,mode,pixels,capacity,bmp,size,info);
}
bool artwork_blit_frame(volatile uint16_t *frame,const uint16_t *pixels,
 const artwork_info *info,unsigned x,unsigned y) {
 (void)frame;(void)pixels;
 assert(!(x&1) && x+info->width<=240 && y+info->height<=160);
 ++blits;return true;
}
bool artwork_blit_cropped(volatile uint16_t *frame,const uint16_t *pixels,
 const artwork_info *info,int x,int y) {
 (void)frame;(void)pixels;(void)info;(void)x;(void)y;++blits;return true;
}
bool artwork_blit_scaled(volatile uint16_t *frame,const uint16_t *pixels,
 const artwork_info *info,unsigned x,unsigned y,unsigned w,unsigned h) {
 (void)frame;(void)pixels;(void)info;assert(x+w<=240 && y+h<=160);++scales;++blits;return true;
}
bool artwork_blit_scaled_cropped(volatile uint16_t *frame,const uint16_t *pixels,
 const artwork_info *info,int x,int y,unsigned w,unsigned h) {
 (void)frame;(void)pixels;(void)info;(void)x;(void)y;(void)w;(void)h;++scales;++blits;return true;
}

'''
tests=r'''
int main(void) {
 static uint8_t frame[240*160];
 t_centry entries[24]={{0,"one.gba"},{0,"two.gba"},{0,"missing.gba"},{0,"four.gba"},{0,"five.gba"}};
 for(unsigned i=0;i<24;++i){state.filefilter[i]=&entries[i];if(i>=5)snprintf(entries[i].fname,sizeof(entries[i].fname),"Game%u.gba",i);}
 strcpy(smenu.browser.cpath,"/"); smenu.browser.selector=1;smenu.browser.dispentries=3;
 render_browser_carousel(frame,false);assert(loads==1);
 render_browser_carousel(frame,false);assert(loads==2);
 render_browser_carousel(frame,false);assert(loads==3);
 render_browser_carousel(frame,false);assert(loads==3); /* negative cache too */
 unsigned stable_copies=hot_copies;
 render_browser_carousel(frame,false);
 assert(hot_copies==stable_copies); /* Stable selected pixels stay in GBA RAM. */
 unsigned prior_blits=blits;
 browser_motion_offset=171;smenu.browser.selector=2;
 render_browser_carousel(frame,true);assert(loads==3 && blits>prior_blits);
 assert(carousel_hot_valid && carousel_hot_index==1); /* Visual focus during motion, not the new logical selection. */
 artwork_mode=2;render_browser_carousel(frame,false);assert(loads==3);
 browser_motion_offset=0;render_browser_carousel(frame,false);assert(loads==4);
 state.carousel_art[0].pixels[0]=0x1234;
 browser_fast_valid[0]=browser_fast_valid[1]=true;
 browser_invalidate_artwork();
 assert(!browser_fast_valid[0] && !browser_fast_valid[1]);
 assert(!carousel_hot_valid);
 for(unsigned i=0;i<ARTWORK_CACHE_SLOTS;++i) assert(!CACHE_META[i].cached && !CACHE_META[i].valid);
 assert(state.carousel_art[0].pixels[0]==0x1234);
 render_browser_carousel(frame,false);assert(loads==5);
 browser_motion_offset=0;
 render_browser_carousel(frame,true);render_browser_carousel(frame,true);
 unsigned reuse_blits=blits;browser_fast_reuse=true;
 render_browser_carousel(frame,true);assert(blits==reuse_blits);
 browser_fast_reuse=false;
 /* A directory change must never display cache entries from the old path. */
 unsigned before_loads=loads, before_blits=blits, before_icons=icons;
 strcpy(smenu.browser.cpath,"/another/"); browser_motion_offset=128;
 render_browser_carousel(frame,false);
 assert(loads==before_loads && blits==before_blits && icons>before_icons);
 browser_motion_offset=0;render_browser_carousel(frame,false);
 assert(loads==before_loads+1);
 /* Five-slot lookahead survives a forward step with all near art ready. */
 browser_motion_offset=0;smenu.browser.dispentries=5;smenu.browser.selector=2;
 browser_invalidate_artwork();unsigned five_loads=loads;
 for(unsigned i=0;i<5;++i)render_browser_carousel(frame,false);
 assert(loads==five_loads+5);
 smenu.browser.selector=3;render_browser_carousel(frame,false);
 assert(loads==five_loads+5);
 /* Directories use the dedicated CUSTOM loader, with normal caching/fallback. */
 browser_invalidate_artwork();
 for(unsigned i=0;i<5;++i) entries[i].attr=AM_DIR;
 before_loads=loads;before_blits=blits;before_icons=icons;
 render_browser_carousel(frame,false);
 assert(loads==before_loads+1 && directory_loads>0);
 for(unsigned i=0;i<5;++i)entries[i].attr=0;
 smenu.browser.selector=1;browser_invalidate_artwork();
 for(unsigned i=0;i<3;++i)render_browser_carousel(frame,false);
 browser_fast_valid[0]=browser_fast_valid[1]=true;browser_fast_reuse=true;
 unsigned far_blits=blits,far_copies=hot_copies,far_loads=loads;
 render_browser_carousel(frame,false);
 assert(loads==far_loads+1 && blits==far_blits && hot_copies==far_copies);
 assert(browser_fast_valid[0] && browser_fast_valid[1] && browser_fast_reuse);
 browser_invalidate_artwork();carousel_wrap=1;browser_fast_reuse=false;
 smenu.browser.dispentries=16;smenu.browser.selector=0;browser_motion_offset=0;
 for(unsigned i=0;i<5;++i)render_browser_carousel(frame,false);
 const int wrapped[]={0,15,1,14,2};
 for(unsigned i=0;i<5;++i){unsigned slot=carousel_find_slot(wrapped[i]);assert(slot<5);for(unsigned j=0;j<i;++j)assert(slot!=carousel_find_slot(wrapped[j]));}
 unsigned cached_loads=loads;
 for(unsigned i=0;i<8;++i)render_browser_carousel(frame,false);
 assert(loads==cached_loads);
 smenu.browser.selector=15;browser_motion_offset=-256;
 render_browser_carousel(frame,false);assert(loads==cached_loads);
 browser_motion_offset=0;render_browser_carousel(frame,false);
 for(int i=14;i<=16;++i)assert(carousel_find_slot(i%16)<5);

 /* A pending save owns the hot workspace; render from authoritative cart art. */
 workspace_busy=true;memset(carousel_hot_pixels,0x5a,sizeof(carousel_hot_pixels));
 unsigned borrowed_copies=hot_copies;
 render_browser_carousel(frame,false);
 assert(hot_copies==borrowed_copies);
 for(unsigned i=0;i<sizeof(carousel_hot_pixels)/2;++i)assert(carousel_hot_pixels[i]==0x5a5a);
 workspace_busy=false;++workspace_generation;
 render_browser_carousel(frame,false);assert(hot_copies==borrowed_copies+1);
 render_browser_carousel(frame,false);assert(hot_copies==borrowed_copies+1);

 return 0;
}
'''
# Use the actual storage and metadata declarations, so a regression putting
# byte fields back on the cartridge bus is exercised by the ARM bus test too.
a=source.index('  struct {',source.index('  t_reg_entry_max nordata;'))
b=source.index('];',source.index('  } carousel_art',a))+2
preamble=preamble.replace('CAROUSEL_STORAGE',source[a:b])
if '} carousel_meta[' in source:
 b=source.index('];',source.index('} carousel_meta['))+2
 a=source.rfind('static struct {',0,b)
 preamble=preamble.replace('CAROUSEL_METADATA',source[a:b])
 tests=tests.replace('CACHE_META','carousel_meta')
else:
 preamble=preamble.replace('CAROUSEL_METADATA','')
 tests=tests.replace('CACHE_META','state.carousel_art')
if 'static void render_artwork_placeholder(' in source:
 preamble+='\n#define render_artwork_placeholder(...) ((void)0)\n'
a=source.index('static unsigned carousel_find_slot(');b=source.index('\n}',a)+2
preamble+=source[a:b]+'\n'
if 'static bool carousel_source_nor(' in source:
 a=source.index('static bool carousel_source_nor(');b=source.index('#pragma GCC pop_options',a)
 preamble+=source[a:b]+'\n'
 tests=tests.replace('int main(void) {','int main(void) {\n assert(carousel_source_active() && carousel_source_key()==browser_view);')
if 'typedef struct { int16_t x, y, w, h; } carousel_dirty_rect;' not in source:
 preamble=preamble.replace('typedef struct { int16_t x, y, w, h; } carousel_dirty_rect;',
                           'typedef browser_carousel_item carousel_dirty_rect;')
Path(sys.argv[2]).write_text(preamble+function('browser_cache_prepare')+'\n'+function('browser_invalidate_artwork')+'\n'+function('render_browser_carousel')+'\n'+tests)
PY
if [[ -n "${CAROUSEL_TEST_SOURCE:-}" ]]; then exit 0; fi
gcc -O2 -Wall -Wextra -Wno-unused-variable -I "$root/src" "$tmp/test.c" "$root/src/browser_carousel.c" -o "$tmp/test"
"$tmp/test"
printf 'Production carousel cache loading, misses, motion and invalidation passed.\n'

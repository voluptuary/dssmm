#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
python3 - "$root/src/menu.c" "$tmp/test.c" <<'PY'
from pathlib import Path
import sys
s=Path(sys.argv[1]).read_text()
a=s.index('enum {\n  MENUTAB_RECENT');b=s.index('\n};',a)+3
out='''#include <assert.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#define THEME_DSSMM_LIGHT 6
#define FONT_STYLE_DSSMM 1
#define KEY_BUTTA 1
#define KEY_BUTTB 2
#define KEY_BUTTSTA 8
#define KEY_BUTTL 512
#define KEY_BUTTR 256
#define KEY_BUTTRIGHT 16
#define KEY_BUTTLEFT 32
#define KEY_BUTTUP 64
#define KEY_BUTTDOWN 128
#define MIN(a,b) ((a)<(b)?(a):(b))
#define LAUNCHER_CATEGORY_COUNT 6
#define DSSMM_HELP_CATEGORY
static unsigned help_moves;
static void launcher_help_move(unsigned keys){(void)keys;++help_moves;}
static unsigned menu_theme=6,launcher_page=1,launcher_selected=1,launcher_category,launcher_settings_group,launcher_browser_panel=1;
static unsigned start_screen_enabled=1;
static unsigned frame_count;
typedef struct { int16_t x,y,w,h; } t_start_rect;
static struct { t_start_rect from,to; unsigned start; bool active; } launcher_motion;
static struct { int16_t from_y,to_y; unsigned start; bool active; } settings_motion,set_motion;
static struct {unsigned menu_tab;struct {int selector,seloff,maxentries;} recent;struct {unsigned selector;} set;struct {int selector,seloff;} uiset;struct {char cpath[256];} browser;} smenu;
static unsigned ui_return_selector;
static unsigned ui_option_position(unsigned option){return option;}
static unsigned recent_actions,invalidations,clock_opens,saves;
static void settings_save_request(void){++saves;}
static void open_menu_clock(void){++clock_opens;}
static void browser_invalidate_artwork(void){++invalidations;}
static void launcher_invalidate(void){}
static void keypress_menu_recent(unsigned keys){assert(keys==KEY_BUTTA);++recent_actions;}
enum {MAX_BACKUP_CNT=5, hotkey_listcnt=3, PatchTotalCNT=3, RTC_SPEED_CNT=4};
static unsigned fast_ewram, use_fastew, use_slowld;
#ifdef SUPPORT_NORGAMES
static unsigned use_verify_nor;
#endif
static unsigned hotkey_combo, backup_sram_default, patcher_default, rtcspeed_default;
static unsigned boot_bios_splash, enable_cheats, ingamemenu_default, rtcpatch_default;
static unsigned autoload_default, autosave_default, autosave_prefer_ds, rtcvalue_default;
static struct {struct {unsigned val;bool menu_clock;void (*callback)(void);} rtcpop;} spop;
static unsigned date2timestamp(unsigned *val){return *val;}
static void timestamp2date(unsigned val,unsigned *out){*out=val;}
'''+s[a:b]+'\nstatic void press(unsigned newkeys) {\n'
a=s.index('enum {\n  SettTitle1');b=s.index('\n};',a)+3
nav=s[s.index('static void launcher_move('):s.index('\n}',s.index('static void launcher_move('))+2]
settings_nav=s[s.index('static void launcher_settings_move('):s.index('\n}',s.index('static void launcher_settings_move('))+2]
motion=s[s.index('static t_start_rect launcher_selection_rect('):s.index('static void launcher_draw_selection(')]
settings_press=s[s.index('static void keypress_menu_settings('):s.index('/* Keep saved palette IDs')]
out=out.replace('static void press(unsigned newkeys) {\n',s[a:b]+'\n'+s[s.index('static unsigned settings_visible_rows('):s.index('static int set_sel_y(')]+'\n'+motion+'\n'+nav+'\n'+settings_nav+'\nstatic int set_motion_y(void){return 24;}\n#define fastew fast_ewram\n'+settings_press+'\nstatic void press(unsigned newkeys) {\n')
a=s.index('    /* Queue a snapshot on exit',s.index('void menu_keypress('));b=s.index('    // Menu change via trigger buttons',a)
out+=s[a:b]+'''}
int main(void) {
 press(KEY_BUTTRIGHT);assert(launcher_selected==2);
 for(unsigned step=1;step<=8;++step) {
  frame_count=step;
  assert(launcher_motion_rect().x==24+(96*(int)step)/8);
  assert(launcher_motion_rect().y==91 && launcher_motion_rect().w==96);
 }
 press(KEY_BUTTA);assert(launcher_page==0);
#ifdef SUPPORT_NORGAMES
 assert(smenu.menu_tab==MENUTAB_NORBROWSE);
#else
 assert(smenu.menu_tab==MENUTAB_RECENT);
#endif
 press(KEY_BUTTSTA);assert(launcher_page==1);
 press(KEY_BUTTUP);assert(launcher_selected==0);
 press(KEY_BUTTA);assert(!recent_actions && launcher_page==1);
 smenu.recent.maxentries=1;smenu.recent.selector=9;smenu.recent.seloff=4;
 press(KEY_BUTTSTA);assert(recent_actions==1 && launcher_page==1);
 assert(!smenu.recent.selector && !smenu.recent.seloff);
 press(KEY_BUTTDOWN);assert(launcher_selected==2);
 press(KEY_BUTTDOWN);assert(launcher_selected==3);
 press(KEY_BUTTA);assert(launcher_page==2);
 frame_count=0;press(KEY_BUTTDOWN);assert(launcher_category==1);
 assert(settings_motion.from_y==24 && settings_motion.to_y==38);
 frame_count=4;press(KEY_BUTTDOWN);assert(launcher_category==2);
 assert(settings_motion.from_y==31 && settings_motion.to_y==52);
 for(unsigned i=0;i<9;++i)press(KEY_BUTTDOWN);
 assert(launcher_category==5);press(KEY_BUTTA);
 assert(launcher_page==3);
 press(KEY_BUTTB);assert(launcher_page==2);
 for(unsigned i=0;i<9;++i)press(KEY_BUTTUP);
 assert(!launcher_category);press(KEY_BUTTA);
 assert(!launcher_page && smenu.menu_tab==MENUTAB_UILANG);
 press(KEY_BUTTB);assert(launcher_page==2);
 launcher_category=1;press(KEY_BUTTA);
 assert(!launcher_page && smenu.menu_tab==MENUTAB_SETTINGS && smenu.set.selector==SettHotkey);
 press(KEY_BUTTB);launcher_category=2;press(KEY_BUTTA);
 assert(smenu.set.selector==SettBootType);
 press(KEY_BUTTB);press(KEY_BUTTB);assert(launcher_page==1);
 press(KEY_BUTTB);assert(launcher_page==1);
 launcher_settings_group=1;
 assert(ui_visible_rows()==9);
 assert(settings_option_at(0)==SettHotkey);
 assert(settings_position(SettFastSD)==settings_group_total());
 assert(settings_row_visible(SettHotkey,0) && !settings_row_visible(SettFastSD,0));
 assert(settings_option_at(settings_group_total()-1)==DefsPrefDS);
 smenu.set.selector=SettHotkey;settings_move(KEY_BUTTDOWN);assert(smenu.set.selector==SettSaveBkp);
 backup_sram_default=MAX_BACKUP_CNT;
 keypress_menu_settings(KEY_BUTTA);assert(!backup_sram_default);
 keypress_menu_settings(KEY_BUTTLEFT);assert(backup_sram_default==MAX_BACKUP_CNT);
 keypress_menu_settings(KEY_BUTTA|KEY_BUTTLEFT);assert(!backup_sram_default);
 smenu.set.selector=DefsGamMenu;keypress_menu_settings(KEY_BUTTA);assert(ingamemenu_default==1);
 smenu.set.selector=DefsRTCVal;keypress_menu_settings(KEY_BUTTA);assert(spop.rtcpop.callback);
 for(unsigned i=0;i<30;++i)settings_move(KEY_BUTTDOWN);
 assert(smenu.set.selector==DefsPrefDS);settings_move(KEY_BUTTDOWN);assert(smenu.set.selector==DefsPrefDS);
 for(unsigned i=0;i<30;++i)settings_move(KEY_BUTTUP);
 assert(smenu.set.selector==SettHotkey);
 launcher_settings_group=2;
 assert(settings_option_at(0)==SettBootType);
 smenu.set.selector=SettBootType;keypress_menu_settings(KEY_BUTTA);assert(boot_bios_splash==1);
 assert(settings_position(SettCheatEn)==settings_group_total());
 assert(!settings_row_visible(DefsPatchEng,0));
 for(unsigned i=0;i<settings_group_total();++i)assert(settings_position(settings_option_at(i))==i);
 launcher_page=1;launcher_selected=0;launcher_browser_panel=1;
 const unsigned down[]={1,3,4,0};for(unsigned i=0;i<4;++i){press(KEY_BUTTDOWN);assert(launcher_selected==down[i]);}
 const unsigned up[]={4,3,1,0};for(unsigned i=0;i<4;++i){press(KEY_BUTTUP);assert(launcher_selected==up[i]);}
 launcher_selected=2;press(KEY_BUTTDOWN);assert(launcher_selected==3);press(KEY_BUTTUP);assert(launcher_selected==2);
 launcher_selected=4;press(KEY_BUTTA);assert(clock_opens==1);
#ifdef SUPPORT_NORGAMES
 launcher_page=0;smenu.menu_tab=MENUTAB_NORBROWSE;press(KEY_BUTTB);assert(launcher_page==1 && launcher_selected==2);
#endif
 launcher_page=0;smenu.menu_tab=MENUTAB_ROMBROWSE;strcpy(smenu.browser.cpath,"/Games/");press(KEY_BUTTB);assert(!launcher_page);
 strcpy(smenu.browser.cpath,"/");press(KEY_BUTTB);assert(launcher_page==1 && launcher_selected==1);
 for(unsigned theme=THEME_DSSMM_LIGHT;theme<=THEME_DSSMM_LIGHT+1;++theme) {
   menu_theme=theme;launcher_page=1;launcher_selected=1;
   press(KEY_BUTTB);assert(launcher_page==1 && launcher_selected==1);
   launcher_page=0;smenu.menu_tab=MENUTAB_RECENT;launcher_selected=2;
   press(KEY_BUTTB);assert(launcher_page==1 && launcher_selected==0);
   press(KEY_BUTTB);assert(launcher_page==1 && launcher_selected==0);
 }
 launcher_page=0;
 menu_theme=0;smenu.menu_tab=MENUTAB_RECENT;press(KEY_BUTTB);
 assert(!launcher_page && smenu.menu_tab==MENUTAB_RECENT);
 assert(settings_group_total()==SettMAX);
 press(KEY_BUTTSTA);assert(!launcher_page);
 assert(invalidations && saves);
 menu_theme=6;launcher_page=0;smenu.menu_tab=MENUTAB_SETTINGS;
 unsigned before=saves;press(KEY_BUTTB);
 assert(launcher_page==2 && saves==before+1);

}
'''
Path(sys.argv[2]).write_text(out)
PY
for board in sd lite chis; do
 flags=();if [ "$board" = chis ];then flags=(-DSUPPORT_NORGAMES);fi
 gcc -O2 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-pie -no-pie "${flags[@]}" "$tmp/test.c" -o "$tmp/test"
 "$tmp/test"
done
printf 'Production Start/settings routing, bounds, Last Played, board actions and native-theme isolation passed.\n'

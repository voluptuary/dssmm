/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "posix-fatfs-fixture.h"
volatile unsigned frame_count;
#include "../src/settings.c"
unsigned lang_lookup(uint16_t code){(void)code;return 0;}
uint16_t lang_getcode(void){return 0x6e65;}
static unsigned count_text(const char *text,const char *needle){unsigned n=0;while((text=strstr(text,needle))){n++;text+=strlen(needle);}return n;}
int main(void) {
 char tmp[]="/tmp/dssmm-settings-roundtrip-XXXXXX";assert(mkdtemp(tmp));strcpy(root,tmp);assert(f_mkdir("/SYSTEM")==FR_OK);
 write_file(SETTINGS_FILEPATH,"\xef\xbb\xbfTheme = Light\r\nColour = Pale Blue\r\nView mode = Horizontal\r\nThumbnails = Title\r\nUnknown DE = retain\r\nSuperFW.font=1\r\n");
 write_file(UISETTINGS_FILEPATH,"ui_version=8\ntheme=5\naccent=4\nartwork=2\nbrowser_view=2\nfont=0\n");
 write_file("/SYSTEM/US-SETTINGS.TXT","theme=5\nfont=0\n");
 load_settings();assert(menu_theme==6 && !menu_accent && browser_view==1 && artwork_mode==1 && menu_font==1);
 char text[8192];
 /* The shared EZ-FLASH keys and the menu state are one source of truth:
    a value loaded from SETTINGS.TXT must be what the UI shows and what a
    later save writes back (Hide system files regressed this way once). */
 write_file(SETTINGS_FILEPATH,"Hide system files = On\r\nBoot mode = Addon\r\nView mode = Vertical\r\n");
 load_settings();assert(hide_hidden==1 && menu_boot_mode==2 && browser_view==2);
 hide_hidden=0;assert(save_settings());
 read_file(SETTINGS_FILEPATH,text,sizeof(text));assert(strstr(text,"Hide system files = Off"));
 load_settings();assert(!hide_hidden);
 for(unsigned theme=0;theme<8;theme++)for(unsigned accent=0;accent<ACCENT_COUNT;accent++)
 for(unsigned view=0;view<3;view++)for(unsigned art=0;art<3;art++) {
  menu_theme=theme;menu_accent=accent;browser_view=view;artwork_mode=art;
  assert(save_settings());
  read_file(SETTINGS_FILEPATH,text,sizeof(text));
  char accent_key[40];npf_snprintf(accent_key,sizeof(accent_key),"SuperFW.accent=%u\n",accent);
  assert(strstr(text,accent_key));
  menu_theme=0;menu_accent=0;browser_view=0;artwork_mode=0;load_settings();
  if(menu_theme!=theme || menu_accent!=accent || browser_view!=view || artwork_mode!=art)fprintf(stderr,"requested %u %u %u %u restored %u %u %u %u\n",theme,accent,view,art,menu_theme,menu_accent,browser_view,artwork_mode);
  assert(menu_theme==theme && menu_accent==accent && browser_view==view && artwork_mode==art);
 }
 write_file(SETTINGS_FILEPATH,"Colour = Pale Blue\r\nSuperFW.accent=6\r\nUnknown DE = retain\r\n");
 load_settings();assert(menu_accent==6);
 menu_accent=1;settings_save_request();assert(settings_save_poll() && settings_save_pending());
 menu_accent=2;settings_save_request();
 unsigned ticks=0;while(settings_save_pending()){assert(settings_save_poll());assert(++ticks<256);}
 menu_accent=0;load_settings();assert(menu_accent==2);
 menu_topbar=4;short_write=1;settings_save_request();
 bool ok=true;while(ok && settings_save_pending())ok=settings_save_poll();
 assert(!ok);short_write=0;
 settings_save_request();assert(settings_save_flush());
 menu_topbar=0;load_settings();assert(menu_topbar==4);
 read_file(SETTINGS_FILEPATH,text,sizeof(text));assert(strstr(text,"Unknown DE = retain"));assert(f_stat(UISETTINGS_FILEPATH,0)==FR_OK);
 read_error=1;load_settings();assert(!settings_loaded_ok());assert(!save_settings());read_error=0;
 load_settings();assert(settings_loaded_ok());
 /* Cross-lane compatibility: a SETTINGS.TXT as a DSSMM EZ-FLASH lane writes
    it (BOM, CRLF, comments, padded separators, duplicate keys) must drive the
    menu state, and a save must keep every shared key exactly once, preserve
    unknown DE keys and reload to the same state. */
 write_file(SETTINGS_FILEPATH,
   "\xef\xbb\xbf# SETTINGS.TXT written by a DSSMM EZ-FLASH lane\r\n"
   "Theme = Dark\r\n"
   "  Colour   =   Purple  \r\n"
   "Hide system files = On\r\n"
   "Clean list = Off\r\n"
   "View mode = Vertical\r\n"
   "Thumbnails = Box\r\n"
   "Language = English (US)\r\n"
   "Clock format = 12 hour\r\n"
   "Art position = Top\r\n"
   "List folders = Off\r\n"
   "Side size = Equal\r\n"
   "Art border = Gray\r\n"
   "Rounded corners = Full\r\n"
   "Boot to = Favorites\r\n"
   "Wrap list = On, Not SYSTEM\r\n"
   "Animations = Off\r\n"
   "Start screen = Off\r\n"
   "In-game RTC = Off\r\n"
   "Vertical side = Center\r\n"
   "Horizontal side = Custom\r\n"
   "Sounds = Off\r\n"
   "Sounds = On\r\n"
   "Boot mode = Addon\r\n"
   "Quick start hotkey = B\r\n"
   "Last launch mode = Addon\r\n"
   "Unknown DE key = keep me\r\n"
   "SuperFW.accent=4\r\n");
 load_settings();
 assert(menu_theme==THEME_DSSMM_DARK && menu_accent==4 && hide_hidden && !clean_list);
 assert(browser_view==2 && thumbnail_preference==2 && artwork_mode==2 && !menu_clock_24);
 assert(art_position==0 && !list_folders && side_size==1 && art_border_mode==3 && art_rounded_corners==1);
 assert(menu_boot_to==5 && wrap_list_mode==2 && carousel_wrap==1);
 assert(!menu_animations && !start_screen_enabled && !rtcpatch_default);
 assert(vertical_side_align==2 && horizontal_side_align==3 && menu_sounds && menu_boot_mode==2);
 assert(quick_start_hotkey==2 && last_launch_mode==1);
 menu_topbar=3;assert(save_settings());
 read_file(SETTINGS_FILEPATH,text,sizeof(text));
 static const char *const shared[]={"Theme","Colour","Hide system files","Clean list","View mode","Thumbnails",
   "Language","Clock format","Art position","List folders","Side size","Art border","Rounded corners",
   "Boot to","Wrap list","Animations","Start screen","In-game RTC","Vertical side","Horizontal side",
   "Sounds","Boot mode","Quick start hotkey","Last launch mode"};
 for(unsigned i=0;i<sizeof(shared)/sizeof(*shared);++i) {
  char key[64];npf_snprintf(key,sizeof(key),"%s = ",shared[i]);
  if(count_text(text,key)!=1)fprintf(stderr,"shared key %s written %u times\n",shared[i],count_text(text,key));
  assert(count_text(text,key)==1);
 }
 assert(strstr(text,"Theme = Dark") && strstr(text,"Colour = Purple"));
 assert(strstr(text,"Wrap list = On, Not SYSTEM") && strstr(text,"Sounds = On"));
 assert(strstr(text,"Unknown DE key = keep me") && strstr(text,"SuperFW.accent=4"));
 menu_accent=0;load_settings();
 assert(menu_accent==4 && menu_topbar==3 && menu_theme==THEME_DSSMM_DARK && menu_sounds);
 /* Every persisted value must enter the save signature: changing only one
    of the shared keys must still write the file. */
 art_position=0;assert(save_settings());
 art_position=2;assert(save_settings());
 read_file(SETTINGS_FILEPATH,text,sizeof(text));
 assert(strstr(text,"Art position = Bottom"));
 art_position=0;load_settings();assert(art_position==2);
 assert(f_unlink("/SYSTEM/US-SETTINGS.TXT")==FR_OK);assert(f_unlink(UISETTINGS_FILEPATH)==FR_OK);assert(f_unlink(SETTINGS_FILEPATH)==FR_OK);char q[1024];path(q,"/SYSTEM");assert(!rmdir(q));assert(!rmdir(root));
 puts("Unified settings: all themes, all seven accents, views and artwork modes survive real saves and reloads; EZ-style cross-lane file round-trips; legacy sidecar ignored.");
}

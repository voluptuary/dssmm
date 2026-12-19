/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "posix-fatfs-fixture.h"
volatile unsigned frame_count;
#include "../src/settings.c"
unsigned lang_lookup(uint16_t code){(void)code;return 0;}
uint16_t lang_getcode(void){return 0x6e65;}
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
 assert(f_unlink("/SYSTEM/US-SETTINGS.TXT")==FR_OK);assert(f_unlink(UISETTINGS_FILEPATH)==FR_OK);assert(f_unlink(SETTINGS_FILEPATH)==FR_OK);char q[1024];path(q,"/SYSTEM");assert(!rmdir(q));assert(!rmdir(root));
 puts("Unified settings: all themes, all seven accents, views and artwork modes survive real saves and reloads; legacy sidecar ignored.");
}

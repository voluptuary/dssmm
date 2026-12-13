/* Original project: Satoru GB/GBC emulator (upstream Satoru v1.01 subtree,
 * via pogo.gba; see ../UPSTREAM.md). License: GNU GPL v2 (see LICENSE in
 * the satoru directory). DSSMM modification: pogo.gba/DSSMM conversion in
 * this repository (see Git history). Date: 2026-11-30. */
#ifndef __UI_H__
#define __UI_H__

extern u8 autoA,autoB;				//0=off, 1=on, 2=R
extern u8 stime;
extern u8 autostate;
extern int selected;//selected menuitem.  used by all menus.
extern u32 oldkey;//init this before using getmenuinput

extern char str[32];


u32 getmenuinput(int menuitems);
void ui(void);
void subui(int menunr);
void ui2(void);
void ui3(void);
void ui4(void);
int text(int row,char *str);
int text2(int row,char *str);
void strmerge(char *dst,char *src1,char *src2);
void drawui1(void);
void draw_menu_header(void);
void drawui2(void);
void drawui3(void);
void drawui4(void);
void drawui5(void);
void ui5(void);
void drawclock(void);
void autoAset(void);
void autoBset(void);
void langset(void);
void controller(void);
void sleepset(void);
void sleepapply(void);
void vblset(void);
void fpsset(void);
void brightset(void);
void restart(void);
void exit_(void);
void credits(void);
void sleep_(void);
void fadetowhite(void);
void swapAB(void);
void autostateset(void);
void chpalette(void);
void gbtype(void);
void gbatype(void);
void colorset(void);
void screenset(void);
void fsrateset(void);
void fslinepalset(void);
void designset(void);
#define DESIGN_COUNT 10
#define DESIGN_NOW ((g_satoru_border >> 3) & 15)	//the menu's design: bits 3-6 of satoru_border (equates.h)
#define DESIGN_SET(d) (g_satoru_border = (g_satoru_border & 7) | (d) << 3)
const u8 *design_colours(void);
extern const char *const design_names[DESIGN_COUNT];
extern u8 stretchmode;
extern u8 fs_rate;
extern u8 fs_linepal_off;
void sgbpalnum(void);
extern u8 colorcorrect;
void timermode(void);
void changeautoborder(void);
void satoruborderset(void);
void changelcdhack(void);
void ewramset(void);
void romspeedset(void);
int rom_fast(void);		//main.c
void rom_speed(int fast);
extern u8 fast_ewram;
void changedmamode(void);

#if SPEEDHACKS_OLD
void find_best_speedhack(void);
void autodetect_speedhack(void);
#endif

#endif

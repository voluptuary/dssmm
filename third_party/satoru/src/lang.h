#ifndef __LANG_H__
#define __LANG_H__
//menu texts in five languages (lang.c)
#define LANG_COUNT 5
typedef struct {
	const char *bauto, *aauto, *lang, *langname, *display, *other, *speed, *link, *sleep, *save, *load, *sram, *multiboot, *restart, *exit, *on, *by, *vsync, *fps, *autosleep, *swapab, *autoload, *gameboy, *sgbborder, *identgba, *palette, *gamma, *gbccolors, *screen, *sgbpalnum, *dblspeed, *lcdhack, *ewram, *statesave, *stateload, *erase, *selectdel, *new, *writeerr, *deletesaves, *saving, *freeup, *bytes, *enough, *romnotfound;
	const char *onoff[3];
	const char *vsyncv[3];
	const char *sleepv[4];
	const char *gbv[4];
	const char *clockv[2];
	const char *lcdv[4];
	const char *ewramv[2];
	const char *colorv[2];
	const char *screenv[4];
	const char *fsrate;	//full screen frame rate (ui.c fsrateset)
	const char *credits;	//main menu: who Satoru builds on (ui.c credits)
	const char *fslinepal;	//full screen per-line palettes (ui.c fslinepalset)
	const char *custompal;		//own palettes in the palette list: "<custompal> 1-3" (ui.c)
	const char *palgroup[3];	//palette editor rows: background, sprites 1, sprites 2
	const char *paledit[4];		//palette editor help lines
	const char *tile[15];		//icon menu: a tile's name (ui.c tile ids). At most 7 characters, and 26
					//for 4 tiles that can share a row (ui.c tiles_cart, tiles_multi)
	const char *buttons;		//title of the buttons menu (autofire, swap A-B)
} lang_t;
extern const lang_t langs[LANG_COUNT];
extern u8 language;
#define LANG (&langs[language < LANG_COUNT ? language : 0])
#endif

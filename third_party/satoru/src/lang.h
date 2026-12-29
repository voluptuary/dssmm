#ifndef __LANG_H__
#define __LANG_H__
//menu texts in five languages (lang.c)
#define LANG_COUNT 5
//clock menu texts (lang_t clock)
enum { CT_TITLE, CT_DAYS, CT_HOUR, CT_MIN, CT_SEC, CT_HALT, CT_CARRY, CT_YEAR, CT_MONTH, CT_DAY,
	CT_WDAY, CT_GBA, CT_ADD_H, CT_ADD_D, CT_ADD_W, CT_RESET, CT_SAVE, CT_SAVED, CT_DISCARD, CT_NOGBA,
	CT_HELP, CT_USEGBA, CT_EDIT, CT_CARDDAY, CT_HELP2, CT_GAMETIME, CT_LOADSAVE, CT_NOTIME, CT_NOTFOR, CT_COUNT };
typedef struct {
	const char *bauto, *aauto, *lang, *langname, *display, *other, *speed, *sleep, *save, *load, *sram, *restart, *exit, *on, *by, *vsync, *fps, *autosleep, *swapab, *autoload, *askload, *gameboy, *sgbborder, *satoruborder, *gbmode, *gbmodeline, *gborder, *loading, *selectrom, *identgba, *palette, *gamma, *gbccolors, *screen, *sgbpalnum, *autosave, *dblspeed, *lcdhack, *ewram, *romspeed, *statesave, *stateload, *erase, *selectdel, *new, *writeerr, *deletesaves, *saving, *freeup, *bytes, *enough, *romnotfound;
	const char *notsaved[3];	//no room, and the delete menu was left: what that means, back, go on (sram.c not_saved)
	const char *notloaded[3];	//the same for the cart RAM of a state to be loaded
	const char *nostates[2];	//a game whose save takes all of GBA SRAM has no saved states (sram.c no_states)
	const char *sure[5];	//before an entry is deleted, or a state replaced: that twice, no, and yes twice (sram.c ask_entry)
	const char *othersave[6];	//the state to be loaded at the start would replace another save: that, keep it, load (sram.c ask_load)
	const char *half[5];		//a game that needs more cart RAM than there is, at its start, and go on (sram.c half_save)
	const char *noload, *nostate[2];	//no room to load a state; or to save one, for it is kept for the games' cart RAM
	const char *autosaveoff[4];	//other settings, with the auto save off: some games are only saved when the menu opens
	const char *greeting[3];	//the Christmas design's picture (ui.c greeting_run), and how to go on
	const char *onoff[3];
	const char *yesno[2];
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
	const char *design;	//the menu's colours (ui.c designset), up to the colon also the list's title
	const char *custompal;		//own palettes in the palette list: "<custompal> 1-3" (ui.c)
	const char *palgroup[3];	//palette editor rows: background, sprites 1, sprites 2
	const char *paledit[4];		//palette editor help lines
	const char *tile[18];		//icon menu: a tile's name (ui.c tile ids). At most 7 characters, and 26
					//for 4 tiles that can share a row (ui.c tiles_cart, tiles_multi)
	const char *buttons;		//title of the buttons menu (autofire, swap A-B)
	const char *menukey;		//buttons menu: the keys that open the menu (ui.c menukeyset)
	const char *quickkey[2];	//Save and Load menus: the line that switches R+Select / R+Start on or off (sram.c)
	const char *clock[CT_COUNT];	//clock menu (ui.c rtc_menu)
	const char *cheats[6];		//cheats menu (ui.c cheats_menu): title, (not used), no room, help line, help line for a value
} lang_t;
extern const lang_t langs[LANG_COUNT];
extern u8 language;
#define LANG (&langs[language < LANG_COUNT ? language : 0])
#endif

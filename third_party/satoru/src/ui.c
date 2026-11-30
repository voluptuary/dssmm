#include "includes.h"

EWRAM_BSS u8 autoA,autoB;				//0=off, 1=on, 2=R
EWRAM_BSS u8 stime=0;
EWRAM_BSS u8 autostate=0;
EWRAM_BSS int main_ui_selection;
//EWRAM_BSS int selected;//selected menuitem.  used by all menus.
//EWRAM_BSS u32 oldkey;//init this before using getmenuinput

#ifndef ARRSIZE
#define ARRSIZE(xxxx) (sizeof((xxxx))/sizeof((xxxx)[0]))
#endif

int savestate(void* dest){return 0;}
void loadstate(int foo, void* dest){}

#if !CARTSRAM
//void savestatemenu(){} void loadstatemenu(){} void managesram(){}
void quicksave(){} void quickload(){}
#endif
#if !MULTIBOOT
//void multiboot(){}
#endif

EWRAM_BSS char str[32]; //ZOMG global variable!
int print_2_func(int row, const char *src1, const char *src2);
const char *palette_name(int index, char *buf);
int palette_builtin_count(void);
int print_1_func(int row, const char *src1, const char *src2);
int strmerge_str(int unused, const char *src1, const char *src2);
int text2_str(int row);
int text1_str(int row);
//#if CHEATFINDER
//int print_cheatfinder_line_func(int row, const char *oper, int value);
//#endif

int print_1_func(int row,const char *src1,const char *src2)
{
	row=strmerge_str(row,src1,src2);
	return text1_str(row);
}

int print_2_func(int row,const char *src1,const char  *src2)
{
	row=strmerge_str(row,src1,src2);
	return text2_str(row);
}
int strmerge_str(int unused, const char  *src1,const char  *src2) {
	char *dst=str;
	if(dst!=src1)
		strcpy(dst,src1);
	strcat(dst,src2);
	return unused;
}

int text1_str(int row)
{
	drawtext(row+7,str,selected==row);
	return row+1;
}
int text2_str(int row)
{
	drawtext(35+row+2,str,selected==row);
	return row+1;
}

#define print_1(xxxx,yyyy) row=print_1_func(row,(xxxx),(yyyy))
#define print_2(xxxx,yyyy) row=print_2_func(row,(xxxx),(yyyy))
#define print_1_1(xxxx) row=text(row,(xxxx));
#define print_2_1(xxxx) row=text2(row,(xxxx));
#define L LANG

//submenu title: its menu tile and name, in the accent colour
static void title2(const char *tile, const char *name)
{
	strcpy(str, tile);
	strcat(str, name);
	drawtext(33, str, -2);
}

void langset()
{
	language = language + 1 < LANG_COUNT ? language + 1 : 0;
}

//#define MENU2ITEMS 8+SPEEDHACKS_OLD			//othermenu items
//#define MENU3ITEMS 3			//displaymenu items
//
////mainmenuitems when running from cart (not multiboot)
//#define CARTMENUITEMS 7+MULTIBOOT+GOMULTIBOOT+(CARTSRAM*3)
//#define MULTIBOOTMENUITEMS 7+MULTIBOOT	//"" when running from multiboot
//
//const char MENUXITEMS[]={CARTMENUITEMS,MULTIBOOTMENUITEMS,MENU2ITEMS,MENU3ITEMS};

const fptr multifnlist[]={autoBset,autoAset,langset,ui3,ui2,ui4,
#if MULTIBOOT
multiboot,
#endif
sleep_,restart,exit_,credits};

const fptr fnlist1[]={autoBset,autoAset,langset,ui3,ui2,ui4,
#if MULTIBOOT
multiboot,
#endif
#if CARTSRAM
savestatemenu,loadstatemenu,managesram,
#endif
sleep_,
#if GOMULTIBOOT
go_multiboot,
#endif
restart,exit_,credits};

const fptr fnlist2[]={vblset,fpsset,sleepset,swapAB,autostateset,
#if SPEEDHACKS_OLD
autodetect_speedhack,
#endif
gbtype,changeautoborder,gbatype};
const fptr fnlist3[]={chpalette,brightset,colorset,screenset,fsrateset,fslinepalset,sgbpalnum};

const fptr fnlist4[]={
#if SPEEDHACKS_OLD
autodetect_speedhack,
#endif
timermode,changelcdhack,ewramset}; //,changedmamode};

const fptr fnlist5[]={autoBset,autoAset,swapAB};	//buttons (a tile of the icon menu)

const fptr *const fnlistX[]={fnlist1,multifnlist,fnlist2,fnlist3,fnlist4,fnlist5};

//How many values each entry above steps through (0: not a value, e.g. a submenu): Right or A takes
//the next value, Left the previous one (the function called count-1 times).
static const u8 vals_multi[]={3,3,LANG_COUNT,0,0,0,
#if MULTIBOOT
0,
#endif
0,0,0,0};
static const u8 vals1[]={3,3,LANG_COUNT,0,0,0,
#if MULTIBOOT
0,
#endif
#if CARTSRAM
0,0,0,
#endif
0,
#if GOMULTIBOOT
0,
#endif
0,0,0};
static const u8 vals2[]={3,2,4,2,2,
#if SPEEDHACKS_OLD
0,
#endif
4,2,2};
static const u8 vals3[]={0,5,2,4,5,2,4};
static const u8 vals4[]={
#if SPEEDHACKS_OLD
0,
#endif
2,4,2};
static const u8 vals5[]={3,3,2};
static const u8 *const valsX[]={vals1,vals_multi,vals2,vals3,vals4,vals5};

//Left/Right on a value entry: the previous/next value. Returns 1 when something changed.
static int menu_step(int menunr, int sel, int key)
{
	int n = valsX[menunr][sel];
	if (!n)
	{
		return 0;
	}
	for (n = key & LEFT ? n - 1 : 1; n > 0; n--)
	{
		fnlistX[menunr][sel]();
	}
	return 1;
}
const fptr drawuiX[]={drawui1,drawui1,drawui2,drawui3,drawui4,drawui5};
const char MENUXITEMS[]=
{
	ARRSIZE(fnlist1),ARRSIZE(multifnlist),ARRSIZE(fnlist2),ARRSIZE(fnlist3),ARRSIZE(fnlist4),ARRSIZE(fnlist5)
};
typedef char vals_match_fnlists[(ARRSIZE(vals1)==ARRSIZE(fnlist1) && ARRSIZE(vals_multi)==ARRSIZE(multifnlist)
	&& ARRSIZE(vals2)==ARRSIZE(fnlist2) && ARRSIZE(vals3)==ARRSIZE(fnlist3) && ARRSIZE(vals4)==ARRSIZE(fnlist4)
	&& ARRSIZE(vals5)==ARRSIZE(fnlist5)) ? 1 : -1];

/*
u32 getmenuinput(int menuitems)
{
	u32 keyhit;
	u32 tmp;
	int sel=selected;

	waitframe();		//(polling REG_P1 too fast seems to cause problems)
	tmp=~REG_P1;
	keyhit=(oldkey^tmp)&tmp;
	oldkey=tmp;
	if(keyhit&UP)
		sel=(sel+menuitems-1)%menuitems;
	if(keyhit&DOWN)
		sel=(sel+1)%menuitems;
	if(keyhit&RIGHT) {
		sel+=10;
		if(sel>menuitems-1) sel=menuitems-1;
	}
	if(keyhit&LEFT) {
		sel-=10;
		if(sel<0) sel=0;
	}
	if((oldkey&(L_BTN+R_BTN))!=L_BTN+R_BTN)
		keyhit&=~(L_BTN+R_BTN);
	selected=sel;
	return keyhit;
}
*/

//Icon menu: the main menu is pages of 4x2 tiles, each a 48x48 picture with its name below
//(tools/menuicons/make_icons.py draws them). The pictures are GBA sprites, 4 a tile (32x32,
//16x32, 32x16, 16x16), with sprite palettes 14 (not selected) and 15 (selected), which no game
//mode uses. Their cells go where the game's sprite tiles are (0x06014000, cell 512 on; the
//other half of the sprite cells is the ROM cache, cache.c): those are a copy of the BG tiles
//at 0x06000000 (lcd.s writes every tile to both), so icons_hide copies them back from there.
//While the tiles show, ui_icons keeps vbl_display (fullscreen.s) from writing the game's sprites; the
//tiles are semi-transparent sprites with BLDALPHA 16:0, which the menu's darkening leaves
//alone (lcd.s _add_ui_border_2). The names are text (L->tile). A tile runs a function of the
//menus below or opens one of them.
extern const u8 menuicons_bin[], menuiconspal_bin[];
extern u32 ui_icons;
enum { T_SAVE, T_LOAD, T_DISPLAY, T_PALETTE, T_BUTTONS, T_OPTIONS, T_SPEED, T_LANG,
	T_SRAM, T_SLEEP, T_RESTART, T_EXIT, T_CREDITS, T_LINK, T_MBOOT };	//(make_icons.py's order)
typedef struct { u8 id; fptr fn; } tile_t;
static void tile_palette(void);
static const tile_t tiles_cart[] = {
#if CARTSRAM
	{T_SAVE,savestatemenu}, {T_LOAD,loadstatemenu},
#endif
	{T_DISPLAY,ui3}, {T_PALETTE,tile_palette}, {T_BUTTONS,ui5}, {T_OPTIONS,ui2}, {T_SPEED,ui4},
	{T_LANG,langset},
#if CARTSRAM
	{T_SRAM,managesram},
#endif
	{T_SLEEP,sleep_},
#if MULTIBOOT
	{T_LINK,multiboot},
#endif
#if GOMULTIBOOT
	{T_MBOOT,go_multiboot},
#endif
	{T_RESTART,restart}, {T_EXIT,exit_}, {T_CREDITS,credits}};
static const tile_t tiles_multi[] = {
	{T_DISPLAY,ui3}, {T_PALETTE,tile_palette}, {T_BUTTONS,ui5}, {T_OPTIONS,ui2}, {T_SPEED,ui4},
	{T_LANG,langset},
#if MULTIBOOT
	{T_LINK,multiboot},
#endif
	{T_SLEEP,sleep_}, {T_RESTART,restart}, {T_EXIT,exit_}, {T_CREDITS,credits}};
#define UI_MB ((u32)textstart<0x8000000)		//running from RAM (multiboot): no cart SRAM
#define grid (UI_MB ? tiles_multi : tiles_cart)
#define grid_n ((int)(UI_MB ? ARRSIZE(tiles_multi) : ARRSIZE(tiles_cart)))
#define TILES_PAGE 8
#define ICON_BYTES 1152		//36 cells
#define ICON_VRAM ((u8*)0x06014000)
#define ICON_CELL 512
#define AGB_OAM16 ((u16*)0x07000000)
//The game's DISPCNT for each line (lcd.s, both buffers) has sprites off where the game has
//them off: for some lines (Hugo: its status bar) or all of them (its LCD off). While the tiles
//show, every line has them on; what the buffers held is kept behind the tiles' cells, which
//icons_hide restores with them.
extern u16 DISPCNTBUFF[], DISPCNTBUFF2[];
#define ICON_KEEP ((u16*)(ICON_VRAM + TILES_PAGE * ICON_BYTES))
#define ICON_KEEP_BYTES (2 * 144 * 2)

static void icons_blank(void)		//no sprite on screen, the game's stay away (ui_icons: 1, or 2
{					//with the tiles' pictures loaded)
	int i;
	if (!ui_icons)
	{
		ui_icons = 1;
	}
	for (i = 0; i < 128; i++)
	{
		AGB_OAM16[i * 4] = 0x02A0;
	}
}
static void icons_hide(void)		//the sprites back to the game (vbl_display writes its 40)
{
	int loaded = ui_icons == 2;
	icons_blank();
	if (loaded)
	{
		memcpy32(DISPCNTBUFF, ICON_KEEP, 288);
		memcpy32(DISPCNTBUFF2, ICON_KEEP + 144, 288);
		memcpy32(ICON_VRAM, (u8*)0x06000000, TILES_PAGE * ICON_BYTES + ICON_KEEP_BYTES);	//the game's sprite tiles
	}
	ui_icons = 0;
}
static void icons_load(int page)	//the pictures of a page's tiles
{
	int k;
	icons_blank();
	if (ui_icons != 2)
	{
		memcpy32(ICON_KEEP, DISPCNTBUFF, 288);
		memcpy32(ICON_KEEP + 144, DISPCNTBUFF2, 288);
		for (k = 0; k < 144; k++)
		{
			DISPCNTBUFF[k] |= 0x1000;
			DISPCNTBUFF2[k] |= 0x1000;
		}
	}
	ui_icons = 2;
	for (k = 0; k < TILES_PAGE && page * TILES_PAGE + k < grid_n; k++)
	{
		memcpy32(ICON_VRAM + k * ICON_BYTES, menuicons_bin + grid[page * TILES_PAGE + k].id * ICON_BYTES, ICON_BYTES);
	}
	memcpy32((u16*)0x05000200 + 14 * 16, menuiconspal_bin, 64);
}
static void icons_draw(int sel)		//the page of tile sel, that one in the bright palette
{
	int page = sel / TILES_PAGE, k;
	icons_blank();
	for (k = 0; k < TILES_PAGE && page * TILES_PAGE + k < grid_n; k++)
	{
		int x = 6 + 60 * (k & 3), y = 10 + 74 * (k >> 2), c = ICON_CELL + k * 36;
		int pal = (page * TILES_PAGE + k == sel ? 15 : 14) << 12;
		u16 *o = AGB_OAM16 + (96 + k * 4) * 4;
		o[1] = x | 0x8000;            o[2] = c | pal;          o[0] = y | 0x0400;			//32x32
		o[5] = (x + 32) | 0x8000;     o[6] = (c + 16) | pal;   o[4] = y | 0x8400;			//16x32
		o[9] = x | 0x8000;            o[10] = (c + 24) | pal;  o[8] = (y + 32) | 0x4400;	//32x16
		o[13] = (x + 32) | 0x4000;    o[14] = (c + 32) | pal;  o[12] = (y + 32) | 0x0400;	//16x16
	}
}
static void tile_palette(void)		//the palette list of Display, straight from its tile
{
	cls(2);
	scrolll(0);
	chpalette();
	setdarkness(16);
	drawui1();
	scrollr(0);
}
void ui5()
{
	subui(5);
}

void ui()
{
	int key,soundvol,tm0cnt;
	int mb=(u32)textstart<0x8000000;
	int savesuccess=1;
	int usefade=1;

	main_ui_selection = 0;
	ui_border_visible |= 1;			//(the full screen is not set up again meanwhile)
	full_leave();				//full screen: the menu shows on the GBA tiles (fullscreen.s)
	make_ui_visible();

	autoA=joycfg&A_BTN?0:1;
	autoA|=joycfg&(A_BTN<<16)?0:2;
	autoB=joycfg&B_BTN?0:1;
	autoB|=joycfg&(B_BTN<<16)?0:2;

	FPSValue=0;					//Stop FPS meter

	soundvol=REG_SGCNT0_L;
	REG_SGCNT0_L=0;				//stop sound (GB)
	tm0cnt=REG_TM0CNT;
	REG_TM0CNT=0;				//stop sound (directsound)

#if MOVIEPLAYER
	if (usinggbamp)
	{
		if(g_cartflags&2 && g_rammask!=0)
		{
			ui_x=0;
			move_ui();
			cls(3);
			drawtext(9,"         Saving...",0);
			usefade=0;
			setdarkness(7);
			save_sram_CF(SramName);	
		}
	}
#endif
	selected=0;
	main_ui_selection = selected;
	drawui1();
	if (usefade)
	{
		scrollr(1);
		drawui1();			//(the selected name's highlight: only on the page on screen)
		/*
		for(i=0;i<8;i++)
		{
			setdarkness(i);		//Darken game screen
			ui_x=224-i*32;
			move_ui_wait();
		}
		*/
	}
#if CARTSRAM
	savesuccess=backup_gb_sram(1);
#endif
	if (!savesuccess)
	{
		drawui1();
		ui_x=0;
		move_ui();
	}
#if FLASHCART
	if (batteryless_save(1, 9))		//asks before writing the flash copy
		drawui1();
#endif
	

	oldkey=~REG_P1;			//reset key input
	icons_load(selected / TILES_PAGE);
	icons_draw(selected);
	do {
		int sel=selected;
		drawclock();
		key=getmenuinput(0);
		if(key&RIGHT) sel=(sel+1)%grid_n;		//on to the next page after a row's last tile
		if(key&LEFT) sel=(sel+grid_n-1)%grid_n;
		if(key&(UP+DOWN)) {				//the tile above or below, if there is one
			int t=sel%TILES_PAGE<4 ? sel+4 : sel-4;
			if(t<grid_n) sel=t;
		}
		if(sel!=selected) {
			if(sel/TILES_PAGE!=selected/TILES_PAGE) icons_load(sel/TILES_PAGE);
			selected=sel;
			main_ui_selection=sel;
			drawui1();
			icons_draw(sel);
		}
		if(key&(A_BTN)) {
			fptr fn=grid[selected].fn;
			if(fn==langset) {			//(stays on the page: its names change)
				fn();
				drawui1();
			} else {
				icons_hide();
				fn();
				selected=main_ui_selection;
				if (mb != ((u32)textstart<0x8000000))
				{
					mb=1;
					selected=0;
					main_ui_selection=selected;
				}
				drawui1();
				icons_load(selected/TILES_PAGE);
				icons_draw(selected);
			}
		}
	} while(!(key&(B_BTN+R_BTN+L_BTN)));
	icons_hide();
#if CARTSRAM
	if (get_sram_owner()==0)
	{
		get_saved_sram();
	}
#if !defined(EZFLASH_OMEGA_BUILD) || EZFLASH_DE_BUILD
	writeconfig();			//save any changes
#endif
#endif
#if FLASHCART
	batteryless_save(1, 9);
#endif
	scrolll(2);
	/*
	for(i=1;i<9;i++)
	{
		setdarkness(8-i);	//Lighten screen
		ui_x=i*32;
		move_ui_wait();
	}
	*/
	while(key&(B_BTN)) {
		waitframe();		//(polling REG_P1 too fast seems to cause problems)
		key=~REG_P1;
	}
	REG_SGCNT0_L=soundvol;	//resume sound (GB)
	REG_TM0CNT=tm0cnt;		//resume sound (directsound)
	cls(3);
	make_ui_invisible();
	main_ui_selection = -1;
}

//Display settings: the menu background is black; after a change (palette, gamma, colours, ...)
//the game fades in for 2 seconds to show the result, then fades back to black. Called once per
//frame (getmenuinput waits a frame); *show counts the frames left.
#define PREVIEW_FRAMES 120
static void display_preview(int *show)
{
	int d = darkness & 0x7F;
	if (*show > 0)
	{
		(*show)--;
		d -= 2;
		if (d < 0) d = 0;
	}
	else
	{
		d += 2;
		if (d > 16) d = 16;
	}
	setdarkness(d);
}

void subui(int menunr)
{
	int key, oldsel, show = 0;

	selected=0;
	drawuiX[menunr]();
	scrolll(0);
	oldkey=~REG_P1;			//reset key input
	do {
		oldsel=selected;
		key=getmenuinput(MENUXITEMS[menunr]);
		if(key&(LEFT+RIGHT)) {
			selected=oldsel;
			if(menu_step(menunr,oldsel,key))
				show=PREVIEW_FRAMES;
		}
		if(key&(A_BTN)) {
			oldsel=selected;
			fnlistX[menunr][selected]();
			selected=oldsel;
			show=PREVIEW_FRAMES;
		}
		if(menunr==3) display_preview(&show);
		if(key&(A_BTN+UP+DOWN+LEFT+RIGHT+L_BTN+R_BTN)) {
			drawuiX[menunr]();
		}
	} while(!(key&(B_BTN+R_BTN+L_BTN)));
	drawui1();
	scrollr(0);
	while(key&(B_BTN+L_BTN+R_BTN)) {
		waitframe();		//(polling REG_P1 too fast seems to cause problems)
		key=~REG_P1;
	}
}

void ui2()
{
	subui(2);
}
void ui3()
{
	subui(3);			//the game shows for a while after each change (display_preview)
	setdarkness(16);
}
void ui4()
{
	subui(4);
}


int text(int row,char *str) {
	drawtext(row+7,str,selected==row);
	return row+1;
}
int text2(int row,char *str) {
	drawtext(35+row+2,str,selected==row);
	return row+1;
}


//trying to avoid using sprintf...  (takes up almost 3k!)
void strmerge(char *dst,char *src1,char *src2)
{
	if(dst!=src1)
		strcpy(dst,src1);
	strcat(dst,src2);
}

char *const brightxt[]={"I","II","III","IIII","IIIII"};
char *const hostname[]={"?","Prot","GBA","GBP","NDS"};
char *const ctrltxt[]={"1P","2P","Link2P","Link3P","Link4P"};
char *const bordtxt[]={"Black","Grey","Blue","None"};
char *const paltxt[]=
{
"Pea Soup",
"Grayscale",
"Multi 1",
"Multi 2",
"Zelda.",
"Metroid",
"Adventure Island",
"Adventure Island 2",
"Balloon Kid",
"Batman",
"Batman Joker",
"Bionic Commando",
"Castlevania Adv.",
"Dr. Mario",
"Kirby",
"Donkey Kong Land",
"Yellow",
"SGB 1A",
"SGB 1B",
"SGB 1C",
"SGB 1D",
"SGB 1E",
"SGB 1F",
"SGB 1G",
"SGB 1H",
"SGB 2A",
"SGB 2B",
"SGB 2C",
"SGB 2D",
"SGB 2E",
"SGB 2F",
"SGB 2G",
"SGB 2H",
"SGB 3A",
"SGB 3B",
"SGB 3C",
"SGB 3D",
"SGB 3E",
"SGB 3F",
"SGB 3G",
"SGB 3H",
"SGB 4A",
"SGB 4B",
"SGB 4C",
"SGB 4D",
"SGB 4E",
"SGB 4F",
"SGB 4G",
"SGB 4H",
"Balloon Kid GBC",
"Tetris",
"Alleyway",
"Mario's Picross",
"Space Invaders",
"X",
"Pocket Camera",
"Radar Mission",
"Pokemon Blue",
"Kaeru no Tame ni",
"Pokemon Red",
"Pokemon Green",
"Dr. Mario GBC",
"Pinocchio",
"Mole Mania",
"G. and W. Gallery",
"Yoshi",
"Donkey Kong",
"Kirby's Pinball",
"Super Mario Land",
"Pocket Bomberman",
"Kid Icarus",
"Golf",
"Dynablaster",
"Battletoads",
"Wario Blast",
"Tetris Attack",
"Yoshi's Cookie",
"Qix",
"Wario Land",
"DK Land GBC",
"Soccer",
"Baseball",
"Kirby's Dream Land",
"Super Mario Land 2",
"Wave Race",
"Donkey Kong Land 2",
"Killer Instinct",
"Mystic Quest",
"Mega Man",
"Link's Awakening",
"Star Wars",
"Metroid II",
"Wario Land II",
"Pac-in-Time"
};
//char *const dmamodetxt[]={"Buffered", "Direct to VRAM", "WayForward"};

#define EMUNAME "Satoru"
char *const palnumtxt[]={"0","1","2","3"};
EWRAM_BSS u8 fs_rate;	//full screen: 0 auto (every 2nd frame, every 4th while behind), else every fs_rate-th frame (fullscreen.s)
EWRAM_BSS u8 fs_linepal_off;	//full screen: 1 = no per-line palettes (fullscreen.s fs_palrec)
const char *const fsratetxt[] = {"Auto", "60", "30", "20", "15"};
EWRAM_BSS u8 stretchmode;	//screen: 0 normal, 1 full screen, 2 full screen 4:3, 3 full screen 10:9 (fullscreen.s)
EWRAM_BSS u8 colorcorrect;	//GBC colours as the GBC's LCD shows them: 0 off, 1 on (redo all), 2 on

#if SPEEDHACKS_OLD
char *const hacknames[]={"jr nz","jr z", "jr nc", "jr c"};
#endif

//The text columns of the names of the 4 tiles from tile first on: each centred under its
//picture (60 pixels apart, 7.5 characters), then moved apart so that a space stays between two
//and the last ends in column 28 (drawtext shows 29).
static void tile_cols(int first, int *col)
{
	int k, len[4], end;
	for (k = 0; k < 4; k++)
	{
		len[k] = first + k < grid_n ? strlen(L->tile[grid[first + k].id]) : 0;
		col[k] = (60 * k + 30 - 4 * len[k]) / 8;
		if (k && col[k] < col[k - 1] + len[k - 1] + 1)
		{
			col[k] = col[k - 1] + len[k - 1] + 1;
		}
	}
	for (k = 3, end = 29; k >= 0; k--)
	{
		if (col[k] + len[k] > end)
		{
			col[k] = end - len[k];
		}
		end = col[k] - 1;
	}
	for (k = 0, end = 0; k < 4; k++)	//(names too long for that: without the spaces)
	{
		if (col[k] < end)
		{
			col[k] = end;
		}
		end = col[k] + len[k];
	}
}

void drawui1()	//the icon menu's text: the header, the names of the page's tiles, the page
{
	int i, page;
	cls(1);
	if (main_ui_selection == -1)
	{
		return;
	}
	page = main_ui_selection / TILES_PAGE;
	strcpy(str, EMUNAME " " VERSION);
	strcat(str, L->on);
	strcat(str, hostname[(u32)gbaversion]);
	drawtext(0, str, -1);
	for (i = 0; i < TILES_PAGE; i += 4)		//a row of names as one line of text (it reaches
	{						//the screen also while the page scrolls in)
		int k, col[4];
		tile_cols(page * TILES_PAGE + i, col);
		memset(str, ' ', 29);
		str[29] = 0;
		for (k = 0; k < 4 && page * TILES_PAGE + i + k < grid_n; k++)
		{
			const char *s = L->tile[grid[page * TILES_PAGE + i + k].id];
			memcpy(str + col[k], s, strlen(s));
		}
		drawtext(8 + 9 * (i >> 2), str, -1);
		if (main_ui_selection >= page * TILES_PAGE + i && main_ui_selection < page * TILES_PAGE + i + 4)
		{					//the selected tile's name in the highlight colour
			const char *s = L->tile[grid[main_ui_selection].id];
			for (k = 0; s[k]; k++)
			{
				drawtile(8 + 9 * (i >> 2), col[main_ui_selection & 3] + k, s[k], 1);
			}
		}
	}
	if (grid_n > TILES_PAGE)
	{
		drawtile(19, 13, '<', 0);
		drawtile(19, 14, '1' + page, 1);
		drawtile(19, 15, '/', 0);
		drawtile(19, 16, '0' + (grid_n + TILES_PAGE - 1) / TILES_PAGE, 0);
		drawtile(19, 17, '>', 0);
	}
}

void drawui5()
{
	int row=0;
	cls(2);
	title2(" [ ",L->buttons);
	print_2(L->bauto,L->onoff[autoB]);
	print_2(L->aauto,L->onoff[autoA]);
	print_2(L->swapab,L->onoff[(joycfg>>10)&1]);
}

void drawui2()
{
	int row=0;
	cls(2);
	title2(" $ ",L->other);
	print_2(L->vsync,L->vsyncv[novblankwait]);
	print_2(L->fps,L->onoff[fpsenabled]);
	print_2(L->autosleep,L->sleepv[stime]);
	print_2(L->swapab,L->onoff[(joycfg>>10)&1]);
	print_2(L->autoload,L->onoff[autostate&1]);
	print_2(L->gameboy,L->gbv[request_gb_type]);
	print_2(L->sgbborder,L->onoff[auto_border]);
	print_2(L->identgba,L->onoff[request_gba_mode]);
}

void drawui3()
{
	int row=0;
	cls(2);
	title2(" # ",L->display);
	{
		char name[24];
		print_2(L->palette,palette_name(palettebank,name));
	}
	print_2(L->gamma,brightxt[gammavalue]);
	print_2(L->gbccolors,L->colorv[colorcorrect!=0]);
	print_2(L->screen,L->screenv[stretchmode]);
	print_2(L->fsrate,fsratetxt[fs_rate]);
	print_2(L->fslinepal,L->onoff[!fs_linepal_off]);
	print_2(L->sgbpalnum,palnumtxt[sgb_palette_number]);
}

void drawui4()
{
	int row=0;
	cls(2);
	/////////////0123456789ABCDEF0123456789ABCD
	title2(" ] ",L->speed);
#if SPEEDHACKS_OLD
	if (g_hackflags==0)
	{
		print_2_1("Autodetect Speed Hack");
	}
	else
	{
		print_2("Speed Hack: ",hacknames[(g_hackflags-2)&3]);
	}
#endif
	print_2(L->dblspeed,L->clockv[doubletimer==1]);
	print_2(L->lcdhack,L->lcdv[g_lcdhack]);
	print_2(L->ewram,L->ewramv[fast_ewram]);
    // Maybe we should add an option here for our HDMA experiment
//	print_2("DMA Mode: ", dmamodetxt[_dmamode]);
}


void drawclock()
{
#if RTCSUPPORT
    char *s=str+20;
    int timer,mod;

	if(rtc)
    {
	strcpy(str,"                    00:00:00");
	timer=gettime();
	mod=(timer>>4)&3;				//Hours.
	*(s++)=(mod+'0');
	mod=(timer&15);
	*(s++)=(mod+'0');
	s++;
	mod=(timer>>12)&15;				//Minutes.
	*(s++)=(mod+'0');
	mod=(timer>>8)&15;
	*(s++)=(mod+'0');
	s++;
	mod=(timer>>20)&15;				//Seconds.
	*(s++)=(mod+'0');
	mod=(timer>>16)&15;
	*(s++)=(mod+'0');

	drawtext(0,str,0);
    }
#endif
}

void autoAset()
{
	autoA++;
	joycfg|=A_BTN+(A_BTN<<16);
	if(autoA==1)
		joycfg&=~A_BTN;
	else if(autoA==2)
		joycfg&=~(A_BTN<<16);
	else
		autoA=0;
}

void autoBset()
{
	autoB++;
	joycfg|=B_BTN+(B_BTN<<16);
	if(autoB==1)
		joycfg&=~B_BTN;
	else if(autoB==2)
		joycfg&=~(B_BTN<<16);
	else
		autoB=0;
}

void sleepapply()		//sleeptime from stime (menu, and the setting read at power-on)
{
	if(stime==1)
		sleeptime=60*60*10;			// 10min
	else if(stime==2)
		sleeptime=60*60*30;			// 30min
	else if(stime==3)
		sleeptime=0x7F000000;		// off (360 days)
	else
		sleeptime=60*60*5;			// 5min
}

void sleepset()
{
	stime=(stime+1)&3;
	sleepapply();
}

void vblset()
{
	novblankwait++;
	if(novblankwait>=3)
		novblankwait=0;
}

void fpsset()
{
	fpsenabled = (fpsenabled^1)&1;
}

void brightset()
{
	gammavalue++;
	if (gammavalue>4) gammavalue=0;
	g_update_border_palette=1;
	transfer_palette();				//make new palette visible
}

#if MULTIBOOT
void multiboot()
{
	int i;
	cls(1);
	drawtext(9,"          Sending...",0);
	i=SendMBImageToClient();
	if(i) {
		if(i<3)
			drawtext(9,"         Link error.",0);
		else
			drawtext(9,"  Game is too big to send.",0);
		if(i==2) drawtext(10,"       (Check cable?)",0);
		for(i=0;i<90;i++)			//wait a while
			waitframe();
	}
}
#endif

//Credits (main menu): the people and projects Satoru builds on, as in the README's list
//(Satoru's own author is in the menu header).
//Pages of up to 16 lines, separated by 0; names and project names are not translated. No #, $, %,
//[, ], _ or &: menu tiles in this font (pocketnes_text.c)
static const char *const credits_text[] = {
	"FluBBa - Goomba",
	"Dwedit - Goomba Color",
	"EvilJagaGenius (Jaga) -",
	"   Jagoomba Color",
	"Minucce, Sterophonick,",
	"EZ-Flash, Nuvie, Radimerry,",
	"Therealteamplayer -",
	"   Jagoomba Color",
	"Michele Primavera",
	"   (michyprima) - MiGoomba,",
	"   Maelle",
	"Endrift - mGBA",
	"Lior Halphon (LIJI32) -",
	"   SameBoy",
	0,
	"Sindre Aamas, libretro -",
	"   Gambatte",
	"Nintendo Power 62-83 -",
	"   Super Game Boy palettes",
	"gbdev - Pan Docs",
	"Markus F.X.J. Oberhumer -",
	"   miniLZO",
	"c-sp - game-boy-test-roms",
	"aaaaaa123456789 - rtc3test",
	"pret - pokecrystal",
	0,
};

void credits()
{
	const char *const *line = credits_text;
	const char *const *end = credits_text + ARRSIZE(credits_text);
	int page = 1, pages = 0, key, row;
	for (line = credits_text; line < end; line++)
	{
		pages += !*line;
	}
	line = credits_text;
	while (line < end)
	{
		cls(2);
		strcpy(str, " # ");
		strcat(str, L->credits);
		row = strlen(str);			//" 1/2"
		str[row] = ' ';
		str[row + 1] = '0' + page++;
		str[row + 2] = '/';
		str[row + 3] = '0' + pages;
		str[row + 4] = 0;
		drawtext(33, str, -2);
		for (row = 35; *line; line++, row++)
		{
			drawtext(row, (char *)*line, 0);
		}
		line++;
		if (page == 2)
		{
			scrolll(0);
		}
		waitkey();
	}
	drawui1();
	scrollr(0);
	do {				//until the key is let go (as subui)
		waitframe();
		key = ~REG_P1;
	} while (key & (A_BTN + B_BTN + START));
}

void restart()
{
#if MOVIEPLAYER
	restart_rommenu();
	return;
#endif

#if CARTSRAM
	writeconfig();					//save any changes
#endif
#if FLASHCART
	batteryless_save(0, 9);
#endif
	scrolll(1);
	jump_to_rommenu();
}

void exit_()
{
#if CARTSRAM
#if !defined(EZFLASH_OMEGA_BUILD) || EZFLASH_DE_BUILD
	writeconfig();					//save any changes
#endif
#endif
#if FLASHCART
	batteryless_save(0, 9);
#endif
	fadetowhite();
	REG_DISPCNT=FORCE_BLANK;		//screen OFF
	REG_BG0HOFS=0;
	REG_BG0VOFS=0;
	REG_BLDMOD=0;					//no blending
	doReset();
}

void sleep_()
{
#if FLASHCART
	if (batteryless_save(0, 9))
		drawui1();
#endif
	fadetowhite();
	suspend();
	setdarkness(16);			//restore screen (black behind the menu)
	while((~REG_P1)&0x3ff) {
		waitframe();				//(polling REG_P1 too fast seems to cause problems)
	}
}
void fadetowhite()
{
	int i;
	for(i=16;i>=0;i-=2) {
		setdarkness(i);			//go from dark to normal
		waitframe();
	}
	for(i=0;i<17;i++) {				//fade to white
		setbrightnessall(i);		//go from normal to white
		waitframe();
	}
}

/*
void scrolll(int f)
{
	int i;
	for(i=0;i<9;i++)
	{
		if(f) setdarkness(8+i);	//Darken screen
		ui_x=i*32;
		move_ui_wait();
	}
}
void scrollr()
{
	int i;
	for(i=8;i>=0;i--)
	{
		ui_x=i*32;
		move_ui_wait();
	}
	cls(2);							//Clear BG2
}
*/

void swapAB()
{
	joycfg^=0x400;
}

void autostateset()
{
	autostate = (autostate^1)&1;
}

int palette_builtin_count(void)	//the palettes in GBPalettes (gbpalettes.s); own ones follow
{
	return ARRSIZE(paltxt);
}
int palette_count(void)	//sram.c: palettes kept per game must be one of these
{
	return ARRSIZE(paltxt) + CUSTOM_PALS;
}
const char *palette_name(int index, char *buf)	//buf: at least 24 bytes, for an own palette's name
{
	if (index < ARRSIZE(paltxt))
	{
		return paltxt[index];
	}
	strcpy(buf, L->custompal);
	strcat(buf, " ");
	buf[strlen(buf) + 1] = 0;
	buf[strlen(buf)] = '1' + index - ARRSIZE(paltxt);
	return buf;
}
#define PALS_PER_PAGE 15
void draw_palette_list()
{
	//pages of PALS_PER_PAGE palettes: Up/Down select (into the next page at the ends),
	//Left/Right turn the page; the header shows "Palette: < page/pages >"
	int row,item,num_pals,page,pages,first;
	char head[40];
	char *d;
	
	palettebank=selected;
	paletteinit();
	PaletteTxAll();
	transfer_palette();
	
	cls(2);
	
	num_pals=palette_count();
	pages=(num_pals+PALS_PER_PAGE-1)/PALS_PER_PAGE;
	page=selected/PALS_PER_PAGE;
	first=page*PALS_PER_PAGE;
	
	strcpy(head,L->palette);
	d=head+strlen(head);
	*d++='<'; *d++=' ';
	if (page+1>=10) *d++='0'+(page+1)/10;
	*d++='0'+(page+1)%10;
	*d++='/';
	if (pages>=10) *d++='0'+pages/10;
	*d++='0'+pages%10;
	*d++=' '; *d++='>'; *d=0;
	drawtext(32,head,-1);
	
	for (row=0; row<PALS_PER_PAGE; row++)
	{
		item=first+row;
		if (item>=num_pals) break;
		drawtext(34+row,palette_name(item,head),selected==item);
	}
}


//Palette editor for the own palettes (sram.c custom_pal): three groups (background, sprites 1,
//sprites 2) of four colours, drawn as swatches in the menu tile colours (pocketnes_text.c
//drawswatch) beside the game's picture, which stays on screen and shows each change at once;
//every change is saved.
//The pad picks a colour; A edits it: Left/Right pick R, G or B, Up/Down change it (0-31, repeats
//when held), A or B end editing. B (or L+R) goes back.
extern const u8 GBPalettes[];
static void palette_colours(int index, u16 *cols)	//a palette's 12 colours: background, sprites 1, 2
{
	static const u8 groups[3] = { 0, 2, 3 };	//GBPalettes' groups the DMG display uses for them
	int g, i;
	if (index >= palette_builtin_count())
	{
		if (!get_custom_palette(index - palette_builtin_count(), cols))
		{
			index = 1;	//never saved: greyscale
		}
		else
		{
			return;
		}
	}
	for (g = 0; g < 3; g++)
	{
		for (i = 0; i < 4; i++)
		{
			const u8 *q = GBPalettes + index * 48 + groups[g] * 12 + i * 3;
			cols[g * 4 + i] = (q[0] >> 3) | (q[1] >> 3) << 5 | (q[2] >> 3) << 10;
		}
	}
}
static void draw_palette_editor(int n, const u16 *cols, int cur, int ch)
{
	//Laid out around the game's picture (160x144 in the middle of the screen), which stays on
	//screen while a palette is edited: the name above it, the 12 swatches in the 5 columns left
	//of it, R G B in the 5 columns right of it, one line of help below it.
	static const char chname[3] = { 'R', 'G', 'B' };
	static const char *const group[3] = { "BG", "OBJ0", "OBJ1" };	//(L->palgroup has no room here)
	int g, i;
	char *d;
	cls(2);
	str[0] = ' ';
	strcpy(str + 1, L->custompal);
	d = str + strlen(str);
	*d++ = ' ';
	*d++ = '1' + n;
	*d = 0;
	drawtext(32, str, -2);
	for (g = 0; g < 3; g++)
	{
		int row = 33 + g * 6;
		for (i = 0; group[g][i]; i++)
		{
			drawtile(row, i, group[g][i], cur / 4 == g);
		}
		for (i = 0; i < 4; i++)
		{
			drawtile(row + 1 + i, 0, cur == g * 4 + i ? '>' : ' ', ch >= 0);
			drawswatch(row + 1 + i, 1, g * 4 + i);
		}
	}
	for (i = 0; i < 3; i++)
	{
		int v = (cols[cur] >> (i * 5)) & 31, row = 34 + i * 2, pal = ch >= 0;
		drawtile(row, 25, ch == i ? '>' : ' ', pal);
		drawtile(row, 26, chname[i], pal);
		drawtile(row, 27, '0' + v / 10, pal);
		drawtile(row, 28, '0' + v % 10, pal);
	}
	drawtext(51, L->paledit[ch >= 0 ? 2 : 0], -1);
}
static void edit_custom_palette(int n, int from)
{
	u16 cols[12];
	int key, cur = 0, ch = -1, i, rep = 0, show = 0;
	if (!get_custom_palette(n, cols))
	{
		palette_colours(from, cols);	//a new one starts as a copy of the palette shown before
		save_custom_palette(n, cols);
	}
	palettebank = palette_builtin_count() + n;
	paletteinit();
	PaletteTxAll();
	transfer_palette();
	for (i = 0; i < 12; i++)
	{
		set_swatch(i, cols[i]);
	}
	draw_palette_editor(n, cols, cur, ch);
	oldkey = ~REG_P1;
	for (;;)
	{
		key = getmenuinput(0);
		if (ch >= 0 && (oldkey & (UP + DOWN)))	//held Up/Down repeat after a third of a second
		{
			if (++rep > 20 && (rep & 3) == 0)
			{
				key |= oldkey & (UP + DOWN);
			}
		}
		else
		{
			rep = 0;
		}
		if ((oldkey & (L_BTN + R_BTN)) == L_BTN + R_BTN)
		{
			break;
		}
		if (ch < 0)
		{
			if (key & B_BTN)
			{
				break;
			}
			if (key & A_BTN) ch = 0;
			if (key & UP) cur = (cur + 8) % 12;
			if (key & DOWN) cur = (cur + 4) % 12;
			if (key & LEFT) cur = (cur & ~3) | ((cur + 3) & 3);
			if (key & RIGHT) cur = (cur & ~3) | ((cur + 1) & 3);
		}
		else
		{
			if (key & (A_BTN + B_BTN)) ch = -1;
			if (key & LEFT) ch = (ch + 2) % 3;
			if (key & RIGHT) ch = (ch + 1) % 3;
			if (key & (UP + DOWN))
			{
				int v = ((cols[cur] >> (ch * 5)) & 31) + (key & UP ? 1 : -1);
				if (v >= 0 && v <= 31)
				{
					cols[cur] = (cols[cur] & ~(31 << (ch * 5))) | v << (ch * 5);
					set_swatch(cur, cols[cur]);
					save_custom_palette(n, cols);
					paletteinit();
					PaletteTxAll();
					transfer_palette();
				}
			}
		}
		show = 2;			//the game stays on screen behind the editor
		display_preview(&show);
		if (key & (A_BTN + B_BTN + UP + DOWN + LEFT + RIGHT))
		{
			draw_palette_editor(n, cols, cur, ch);
		}
	}
	while (~REG_P1 & (B_BTN + L_BTN + R_BTN))
	{
		waitframe();
	}
	loadfontpal();		//the menu tile colours back
}

void chpalette()
{
	int key,num_pals=palette_count(),show=0,from=palettebank;
	int pages=(num_pals+PALS_PER_PAGE-1)/PALS_PER_PAGE;

	selected=palettebank;
	draw_palette_list();
	oldkey=~REG_P1;			//reset key input
	do {
		key=getmenuinput(0);
		if(key&(UP+DOWN+LEFT+RIGHT)) {
			int page=selected/PALS_PER_PAGE, row=selected%PALS_PER_PAGE;
			if(key&UP) selected=(selected+num_pals-1)%num_pals;
			if(key&DOWN) selected=(selected+1)%num_pals;
			if(key&(LEFT+RIGHT)) {
				page=(page+(key&RIGHT ? 1 : pages-1))%pages;
				selected=page*PALS_PER_PAGE+row;
				if(selected>=num_pals) selected=num_pals-1;
			}
			draw_palette_list();
			show=PREVIEW_FRAMES;
		}
		display_preview(&show);
	} while(!(key&(A_BTN+B_BTN+R_BTN+L_BTN)));
	if ((key&A_BTN) && selected>=palette_builtin_count()) {
		edit_custom_palette(selected-palette_builtin_count(),from);	//A on an own palette: edit it
		return;
	}
	if (!(key&A_BTN)) {		//B (or L+R): back to the palette from before the list
		palettebank=from;
		paletteinit();
		PaletteTxAll();
		transfer_palette();
	}
	while(key&(B_BTN+L_BTN+R_BTN)) {
		waitframe();		//(polling REG_P1 too fast seems to cause problems)
		key=~REG_P1;
	}
}

/*void border() {
	bcolor++;
	if(bcolor>=4)
		bcolor=0;
	makeborder();
}
*/

//void detect(void) {
//	gbadetect^=1;
//}
void gbtype()
{
	request_gb_type=(request_gb_type+1) % 4;
}
void gbatype()
{
	request_gba_mode=!request_gba_mode;
}
void colorset()
{
	colorcorrect = colorcorrect ? 0 : 1;
	color_correct_refresh();
	transfer_palette();				//make new palette visible
}
void display_hotkey()	//L+Left in a game (timeout.s): the next screen mode, at once. Between full
{				//screen modes only the scaling changes (full_vblank sets it every frame)
	stretchmode = (stretchmode + 1) % 4;
	if (stretchmode == 0)
		full_leave();		//back to the tile display
}
void screenset()
{
	stretchmode = (stretchmode + 1) % 4;	//normal, full screen, 4:3, 10:9 (fullscreen.s)
}
void fsrateset()
{
	fs_rate = (fs_rate + 1) % 5;
}
void fslinepalset()
{
	fs_linepal_off ^= 1;
}
void sgbpalnum()
{
	sgb_palette_number=(sgb_palette_number+1)&3;
}
void timermode()
{
	doubletimer=(doubletimer+1) % 3;
	if (doubletimer==0) doubletimer=1;
	update_doublespeed_ui();
}
void changeautoborder()
{
	auto_border=!auto_border;
}
//EWRAM with 1 wait state instead of 2: a few % faster (Satoru keeps its per-line buffers there),
//but the GBA Micro and the DS crash with it. Not saved, so a power cycle always undoes it.
u8 fast_ewram=0;
void ewramset()
{
	fast_ewram=!fast_ewram;
	REG_WRWAITCTL=fast_ewram?0x0E000020:0x0D000020;
}
void changelcdhack()
{
	g_lcdhack++;
	if (g_lcdhack>=4) g_lcdhack=0;
	update_lcdhack();
}
#if 0
void changedmamode()
{
	if (_dmamode < 2)
	{
		_dmamode ^= 1;
	}
}
#endif

#if GOMULTIBOOT
void go_multiboot()
{
#if ROMVERSION
	u8* rom_addr;
	u32 max_mb_size=128*1024;
	u32 romsize;
	u8 *emu_src=(u8*)satoru_mb_gba;
	u8 *emu_dest=(u8*)0x02000000;
	u32 emu_size=SATORU_MB_GBA_SIZE;
	int i;
	int key;
	
	rom_addr=(u8*)findrom(selectedrom);
	romsize = gb_rom_size(rom_addr);
	if (romsize>max_mb_size)
	{
		cls(1);
		drawtext(8, "Game is too big to multiboot",0);
		for(i=0;i<90;i++)			//wait a while
		{
			waitframe();
		}
		return;
	}
	else
	{
		cls(1);
		drawtext(8, "This will reset the emulator!",0);
		drawtext(9, "       Are you sure?",0);
		drawtext(10,"        A=YES, B=NO",0);
		oldkey=~REG_P1;			//reset key input
		do {
			key=getmenuinput(10);
			if(key&(B_BTN + R_BTN + L_BTN ))
				return;
		} while(!(key&(A_BTN)));
		oldkey=~REG_P1;			//reset key input
	}
	REG_IME=0;
	REG_DM0CNT_H=0;
	REG_DM1CNT_H=0;
	REG_DM2CNT_H=0;
	REG_DM3CNT_H=0;
	memcpy(emu_dest,emu_src,emu_size);
	memcpy(emu_dest+emu_size,rom_addr,romsize);
	jump_r0(0x02000000);
#else
	u8 *src, *dest;
	int size;
	int key;
	int romsize;
	int i;

	src=(u8*)findrom(selectedrom);
	dest=ewram_start;
	romsize = gb_rom_size(src);
	
	size=max_multiboot_size;
	if (romsize>size)
	{
		cls(1);
		drawtext(8, "Game is too big to multiboot",0);
		for(i=0;i<90;i++)			//wait a while
		{
			waitframe();
		}
		return;
	}
	else
	{
		cls(1);
		drawtext(8, "This will reset the emulator!",0);
		drawtext(9, "       Are you sure?",0);
		drawtext(10,"        A=YES, B=NO",0);
		oldkey=~REG_P1;			//reset key input
		do {
			key=getmenuinput(10);
			if(key&(B_BTN + R_BTN + L_BTN ))
				return;
		} while(!(key&(A_BTN)));
		oldkey=~REG_P1;			//reset key input
	}

	memcpy (dest,src,size);
	textstart=dest;	
	selectedrom=0;
	loadcart(selectedrom,g_emuflags&0x300);
	roms=1;
#endif
}
#endif


#if SPEEDHACKS_OLD
u32*const speedhack_buffers[]=
{
	SPEEDHACK_FIND_JR_NZ_BUF,
	SPEEDHACK_FIND_JR_Z_BUF,
	SPEEDHACK_FIND_JR_NC_BUF,
	SPEEDHACK_FIND_JR_C_BUF
};
const int num_speedhack_buffers=4;
const int MAX_SPEEDHACK_LENGTH=16;

__inline void clear_speedhack_find_buffers(void)
{
	int i;
	for (i=0;i<num_speedhack_buffers;i++)
	{
		memset (speedhack_buffers[i],0,64);
	}
}
void autodetect_speedhack(void)
{
	int oldvblank;
	if (g_hackflags==0)
	{
		clear_speedhack_find_buffers();
		g_hackflags=1;
		cpuhack_reset();
		oldvblank=novblankwait;  //preserve vblank
		
#if CARTSRAM
		//Ensure that game has SRAM before running
		if (get_sram_owner()==0)
		{
			get_saved_sram();
		}
		writeconfig();			//save any changes
#endif
		
		run(0);
		
#if CARTSRAM
		{
			//If game changed sram, save it now.
			int savesuccess=backup_gb_sram(1);
			if (!savesuccess)
			{
				drawui1();
				REG_BG2HOFS=0;
			}
		}
#endif		
		
		
		
		novblankwait=oldvblank;
		dontstop=1;
		find_best_speedhack();
	}
	else // if (g_hackflags!=1)  //no more deleayed searches
	{
		g_hackflags=0;
		cpuhack_reset();
	}
}


void find_best_speedhack(void)
{
	unsigned int max=0,val,branchlength;
	int hacktype=-1;
	int h;
	u32 *arr;
	int i,maxindex=-1;
	for (h=0;h<num_speedhack_buffers;h++)
	{
		arr=speedhack_buffers[h];
		for (i=0;i<MAX_SPEEDHACK_LENGTH;i++)
		{
			val=arr[i];
			if (val>max)
			{
				maxindex=i;
					hacktype=h;
				max=val;
			}
		}
	}
	
	if (hacktype>=0)
	{
		branchlength=maxindex+2;
//		hacktype=hacktypes[hacktype];
//		if (hacktype==0x4C)
//		{
//			branchlength-=2;
//		}
		g_hackflags=hacktype+2;
		g_hackflags2=branchlength;
		cpuhack_reset();
	}
	else
	{
		g_hackflags=0;
		cpuhack_reset();
	}
}
#endif

#include <stdio.h>
#include <string.h>

#include "gba.h"

//header files?  who needs 'em :P

void cls(int);		//from main.c
void initpalette(void);
void rommenu(void);
void drawtext(int,char*,int);
void setdarknessgs(int dark);
void setbrightnessall(int light);
extern char *textstart;

u32 max_multiboot_size;	//boot.s imports this (init'd there); multiboot transfer removed
romheader mb_header;		//main.c pogoshell name storage (was mbclient.c, now removed)

//----asm calls------
void resetSIO(u32);			//io.s
void doReset(void);			//io.s
void suspend(void);			//io.s
void waitframe(void);		//io.s
int gettime(void);			//io.s
void spriteinit(char);		//io.s
void debug_(int,int);		//vdc.s
void paletteinit(void);		//vdc.s
void PaletteTxAll(void);	//vdc.s
void endframe(void);		//vdc.s
void Sound_reset_(void);	//sound.s
//-------------------

extern u32 joycfg;			//from io.s
extern u32 timermask;		//from io.s
extern char g_emuflags;		//from cart.s
extern char g_scaling;		//from cart.s
extern char g_scalingx;		//from cart.s
extern char novblankwait;	//from h6280.s
extern u32 sleeptime;		//from h6280.s
extern u32 FPSValue;		//from vdc.s
extern u32 oambufferready;	//from vdc.s
extern char fpsenabled;		//from vdc.s
extern char gammavalue;		//from vdc.s
extern char twitch;			//from vdc.s
extern char flicker;		//from vdc.s
extern u32 soundmode;		//from sound.s	0=off, 1=on(GB), 2=on(DS)

extern char rtc;
extern char pogoshell;
extern char gameboyplayer;
extern char gbaversion;

u8 autoA,autoB;				//0=off, 1=on, 2=R
u8 stime=0;
u8 ewram=0;

void autoAset(void);
void autoBset(void);
void swapAB(void);
void controller(void);
void vblset(void);
void restart(void);
void aboutmenu(void);
void controlsmenu(void);
void exit(void);
void scrolll(int f);
void scrollr(void);
void drawui1(void);
void drawui0(void);
void drawui2(void);
void drawui3(void);
void subui(int menunr);
void ui2(void);
void ui3(void);
void drawclock(void);
void sleep(void);
void sleepset(void);
void fpsset(void);
void brightset(void);
void fadetowhite(void);
void ewramset(void);
void display(void);
void flickset(void);
void soundset(void);
void centerset(void);
void timerset(void);

void writeconfig(void);	//sram.c
void strmerge(char *dst, char *src1, char *src2);	//defined below

/* ---- PocketNES-style MODE3 bitmap menu (gbavid/image style) ----
 * Ported from gbavid/plugin/main.c (menu_frame/menu_footer/draw_str/
 * fill_rect/shade15, this repository): full-screen Mode3 bitmap,
 * big plugin title + page title header, selection bar with ">"
 * cursor, footer hints, About page with VERSION/BUILD/credits.
 * Menu items, settings actions and input handling are unchanged
 * from upstream PCEAdvance; only rendering moved from the BG2
 * tilemap (drawtext/cls) to direct bitmap drawing. */
#ifndef PCE_RGB15
#define PCE_RGB15(r, g, b) ((u16)((r) | ((g) << 5) | ((b) << 10)))
#endif
#define PCE_TEXT_NORMAL PCE_RGB15(31, 31, 31)
#define PCE_TEXT_HILITE PCE_RGB15(23, 31, 31)
#define PCE_MENU_BG PCE_RGB15(1, 2, 6)
#define PCE_MENU_BAR PCE_RGB15(10, 16, 28)
#define PCE_VRAM_FB ((volatile u16 *)0x06000000)
#ifndef PCEADVANCE_BUILD_NUMBER
#define PCEADVANCE_BUILD_NUMBER 0
#endif

#include "font8x8n.h"

static void pce_fill_rect(int x, int y, int w, int h, u16 color)
{
    int rx, ry;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > 240) w = 240 - x;
    if (y + h > 160) h = 160 - y;
    if (w <= 0 || h <= 0) return;
    for (ry = y; ry < y + h; ry++) {
        volatile u16 *row = &PCE_VRAM_FB[ry * 240 + x];
        for (rx = 0; rx < w; rx++) row[rx] = color;
    }
}

/* Luminance ramp of PocketNES palette 4 (see gbavid/plugin/main.c). */
static u16 pce_shade15(u16 c, unsigned n)
{
    static const u8 ramp[16] = {
        0, 0, 15, 18, 22, 25, 28, 30, 31, 31, 31, 31, 31, 31, 31, 31
    };
    unsigned k = ramp[n & 15];
    return PCE_RGB15(((c & 31) * k) / 31, (((c >> 5) & 31) * k) / 31,
                     (((c >> 10) & 31) * k) / 31);
}

/* Full Goomba/PocketNES font tile lookup (standardized):
 * distinct lowercase glyphs, same mapping as a26's
 * goomba_lookup. Tiles are the decompressed font2 set. */
static int pce_font_tile(unsigned char c)
{
    if (c < 32) return 0;
    if (c < 43) {
        static const char map[] = {'*','|',';','@','\\','~','^','`','{','}','\x7f'};
        c = (unsigned char)map[c - 32];
    }
    {
        int t = (int)c - 42;
        if (t > 85 || t < 0) t = 0;
        return t;
    }
}

static void pce_draw_char(int x, int y, char c, u16 fg, int scale)
{
    const u8 *glyph;
    int row, col;
    glyph = font8x8n[pce_font_tile((unsigned char)c)];
    for (row = 0; row < 8; row++) {
        for (col = 0; col < 8; col++) {
            unsigned nib = (glyph[row * 4 + (col >> 1)] >> (4 * (col & 1))) & 0xFu;
            if (nib)
                pce_fill_rect(x + col * scale, y + row * scale, scale, scale, pce_shade15(fg, nib));
        }
    }
}

static void pce_draw_str(int x, int y, const char *s, u16 fg, int scale)
{
    while (*s) {
        pce_draw_char(x, y, *s++, fg, scale);
        x += 8 * scale;
    }
}

static int pce_menu_draw_u32(int x, int y, u32 v, u16 fg)
{
    char tmp[11];
    char rev[11];
    int n = 0, i;
    if (v == 0) rev[n++] = '0';
    while (v) { rev[n++] = (char)('0' + v % 10); v /= 10; }
    for (i = 0; i < n; i++) tmp[i] = rev[n - 1 - i];
    tmp[n] = 0;
    pce_draw_str(x, y, tmp, fg, 1);
    return x + n * 8;
}

/* PocketNES-style bottom line (standardized across this
 * repository's plugins): name, version and build. */
static void pce_menu_bottom(void)
{
    /* Standardized bottom line: plugin name and release
     * version, centered (no git build number). */
    const char *s = "PCEAdvance v7.7.4";
    int len = 0;
    while (s[len]) len++;
    pce_draw_str((240 - len * 8) / 2, 152, s, PCE_TEXT_NORMAL, 1);
}

extern int selected;

/* Incremental redraw (modified in this repository): cache each
 * line's text/selection per page so navigation and value changes
 * repaint only the lines that changed. The previous full-screen
 * fill + redraw on every keypress flashed and was slow. Header
 * and footer are drawn once per page entry. */
static int pce_page_id = -1;
static char pce_linecache[9][32];
static unsigned char pce_linecache_sel[9];
static unsigned char pce_linecache_ok[9];
static char pce_lastclock[9];

static int pce_streq(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static void pce_menu_begin(int pageid, const char *title)
{
    int i;
    if (pageid == pce_page_id) return;
    for (i = 0; i < 9; i++) pce_linecache_ok[i] = 0;
    pce_lastclock[0] = 0;
    if (pce_page_id < 0) {
        /* first entry from the game: full clear (modified in
         * this repository; page transitions below are
         * incremental so entering/leaving submenus does not
         * flash a full-screen repaint) */
        pce_fill_rect(0, 0, 240, 160, PCE_MENU_BG);
    } else {
        /* erase only the title, body and footer bands */
        pce_fill_rect(0, 6, 240, 8, PCE_MENU_BG);
        pce_fill_rect(0, 32, 240, 112, PCE_MENU_BG);
        pce_fill_rect(0, 150, 240, 10, PCE_MENU_BG);
    }
    pce_page_id = pageid;
    if (title) pce_draw_str(8, 6, title, PCE_TEXT_NORMAL, 1);
    pce_menu_bottom();
}

static void pce_menu_line(int i, int y, const char *s)
{
    unsigned char sel = (i == selected) ? 1 : 0;
    int li;
    if (pce_linecache_ok[i] && pce_linecache_sel[i] == sel &&
        pce_streq(pce_linecache[i], s))
        return;
    /* PocketNES-style line (standardized): erase the line band,
     * '*' indicator at x=0 when selected, text at x=8. */
    pce_fill_rect(0, y - 2, 240, 11, PCE_MENU_BG);
    if (sel)
        pce_draw_str(0, y, "*", PCE_TEXT_HILITE, 1);
    pce_draw_str(8, y, s, sel ? PCE_TEXT_HILITE : PCE_TEXT_NORMAL, 1);
    for (li = 0; li < 31 && s[li]; li++) pce_linecache[i][li] = s[li];
    pce_linecache[i][li] = 0;
    pce_linecache_sel[i] = sel;
    pce_linecache_ok[i] = 1;
}

/* Two-tone variant of pce_menu_line (label at x=8, highlighted
 * value at the x=72 column) sharing the same per-line cache and
 * band erase, so info pages draw exactly like selectable pages.
 * Modified in this repository: About page formatting fix. */
static void pce_menu_line2(int i, int y, const char *label, const char *value)
{
    unsigned char sel = (i == selected) ? 1 : 0;
    char key[32];
    int li, n = 0;
    const char *a;
    if (pce_linecache_ok[i] && pce_linecache_sel[i] == sel) {
        int same = 1;
        for (a = label; *a; a++) if (pce_linecache[i][n++] != *a) same = 0;
        if (pce_linecache[i][n++] != 1) same = 0;
        for (a = value; *a; a++) if (pce_linecache[i][n++] != *a) same = 0;
        if (same && pce_linecache[i][n] == 0) return;
    }
    pce_fill_rect(0, y - 2, 240, 11, PCE_MENU_BG);
    if (sel)
        pce_draw_str(0, y, "*", PCE_TEXT_HILITE, 1);
    pce_draw_str(8, y, label, sel ? PCE_TEXT_HILITE : PCE_TEXT_NORMAL, 1);
    if (value[0])
        pce_draw_str(8 + 8 * 8, y, value, PCE_TEXT_HILITE, 1);
    n = 0;
    for (a = label; *a && n < 30; a++) key[n++] = *a;
    if (n < 31) key[n++] = 1;
    for (a = value; *a && n < 31; a++) key[n++] = *a;
    key[n] = 0;
    for (li = 0; li < 31 && key[li]; li++) pce_linecache[i][li] = key[li];
    pce_linecache[i][li] = 0;
    pce_linecache_sel[i] = sel;
    pce_linecache_ok[i] = 1;
}

extern char *const hostname[];

void aboutmenu(void)
{
    u32 key, prevkey;
    char str[30];
    /* Repository-standard About page (same format as the other
     * plugins): small title, plain mixed-case lines from y=40 at
     * 8px steps, no selection marker or highlighted value column.
     * Modified in this repository. */
    pce_menu_begin(5,"About");
    pce_draw_str(8, 64, "PC Engine emulator for DSSMM", PCE_TEXT_NORMAL, 1);
    pce_draw_str(8, 72, "Base: FluBBa PCEAdvance", PCE_TEXT_NORMAL, 1);
    pce_draw_str(8, 80, "Plugin port: Merkin", PCE_TEXT_NORMAL, 1);
    strmerge(str, "Host: ", hostname[gbaversion]);
    pce_draw_str(8, 88, str, PCE_TEXT_NORMAL, 1);
    prevkey = ~REG_P1;
    for (;;) {
        u32 pressed;
        waitframe();
        key = ~REG_P1;
        if (((key & (L_BTN + R_BTN)) == (L_BTN + R_BTN)) &&
            ((prevkey & (L_BTN + R_BTN)) != (L_BTN + R_BTN))) return;
        pressed = key & ~prevkey;
        prevkey = key;
        if (pressed & B_BTN) return;
    }
}


#define MENU0ITEMS 4			//controlsmenu items
#define MENU2ITEMS 5			//othermenu items
#define MENU3ITEMS 4			//displaymenu items
#define CARTMENUITEMS 8		//mainmenuitems when running from cart (not multiboot)
#define MULTIBOOTMENUITEMS 7	//"" when running from multiboot
const fptr fnlist1[]={controlsmenu,ui3,ui2,soundset,sleep,restart,aboutmenu,exit};
const fptr fnlist0[]={autoBset,autoAset,controller,swapAB};
const fptr fnlist2[]={vblset,fpsset,sleepset,ewramset,timerset};
const fptr fnlist3[]={display,flickset,brightset,centerset};

int selected;//selected menuitem.  used by all menus.
int mainmenuitems;//? or CARTMENUITEMS, depending on whether saving is allowed

u32 oldkey;//init this before using getmenuinput
u32 getmenuinput(int menuitems) {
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

extern unsigned int pcevdcbuffer;
extern unsigned int tmpvdcbuffer;
extern unsigned int dmavdcbuffer;
extern unsigned char g_chrmemreload;
extern unsigned char g_sprmemreload;
extern void pce_chrfinish_force(void);
extern u32 font;
void LZ77UnCompVram(u32 *source,u16 *destination);

/* Restore guest display state overwritten by the MODE3 menu:
 * DISPCNT VDC buffers (saved at ui entry), tile cache (forced
 * chrfinish re-render), BG2 tile0 and LZ77 font tiles (both were
 * framebuffer pixels). Used by normal menu exit and by restart()
 * (which otherwise leaves patched MODE3 DISPCNT entries and a
 * corrupted font/tile0 behind for rommenu -> garbled screen). */
static void pce_menu_restore(void)
{
	unsigned int *bufs[3];
	volatile unsigned short *savebuf=(volatile unsigned short*)0x02029488;
	int bi, li, ti;
	volatile unsigned int *t0=(volatile unsigned int*)0x06000000;
	bufs[0]=(unsigned int*)pcevdcbuffer;
	bufs[1]=(unsigned int*)tmpvdcbuffer;
	bufs[2]=(unsigned int*)dmavdcbuffer;
	for(bi=0;bi<3;bi++)
		for(li=0;li<240;li++)
			((volatile unsigned short*)bufs[bi])[li]=savebuf[bi*240+li];
	g_chrmemreload=0;			//force chrfinish tile re-render (framebuffer overwrote tile cache)
	g_sprmemreload=1;			//force sprite tile re-decode (framebuffer overwrote OBJ tiles)
	pce_chrfinish_force();
	for(ti=0;ti<8;ti++) t0[ti]=0;	//BG2 tile0 (blank after cls(3)) was framebuffer pixels
	LZ77UnCompVram(&font,(u16*)0x6002400);	//font tiles were framebuffer pixels too
}

void ui() {
	int key,soundvol,oldsel,tm0cnt,i;
	ewram=((REG_WRWAITCTL & 0x0F000000) == 0x0E000000)?1:0;

	autoA=joycfg&A_BTN?0:1;
	autoA|=joycfg&(A_BTN<<16)?0:2;
	autoB=joycfg&B_BTN?0:1;
	autoB|=joycfg&(B_BTN<<16)?0:2;

	mainmenuitems=((u32)textstart>0x8000000?CARTMENUITEMS:MULTIBOOTMENUITEMS);//running from rom or multiboot?
	FPSValue=0;					//Stop FPS meter

	soundvol=REG_SGCNT0_L;
	REG_SGCNT0_L=0;				//stop sound (GB)
	tm0cnt=REG_TM0CNT;
	REG_TM0CNT=0;				//stop sound (directsound)

	selected=0;
	/* Modified in this repository: MODE3 bitmap menu (gbavid/image
	 * style) replaces the BG2 tilemap menu + slide animation. */
	REG_DISPCNT=BG2_EN|MODE3;
	/* Modified in this repository: the VBLANK/HBLANK DMA in
	 * vblankinterrupt reloads DISPCNT per scanline from the VDC
	 * buffers (pcevdcbuffer/tmpvdcbuffer/dmavdcbuffer) every frame,
	 * including while this menu loops. Point all three buffers at
	 * MODE3|BG2 so the bitmap menu stays on screen; endframe()
	 * refills them from guest CR writes after menu exit. */
	{
		/* Save the guest DISPCNT buffers (EWRAM gap END_OF_EXRAM..
		 * PCMWAV, equates.h) and restore them at exit; the MODE3
		 * framebuffer has overwritten the VRAM tile cache, so also
		 * force a full chrfinish re-render via chrmemreload. */
		unsigned int *bufs[3];
		volatile unsigned short *savebuf=(volatile unsigned short*)0x02029488;
		int bi, li;
		bufs[0]=(unsigned int*)pcevdcbuffer;
		bufs[1]=(unsigned int*)tmpvdcbuffer;
		bufs[2]=(unsigned int*)dmavdcbuffer;
		for(bi=0;bi<3;bi++)
			for(li=0;li<240;li++) {
				savebuf[bi*240+li]=((volatile unsigned short*)bufs[bi])[li];
				((volatile unsigned short*)bufs[bi])[li]=(unsigned short)(BG2_EN|MODE3);
			}
	}
	pce_page_id=-1;			//force full first draw (screen held game tiles)
	drawui1();
	initpalette();

	oldkey=~REG_P1;			//reset key input
	do {
		drawclock();
		key=getmenuinput(mainmenuitems);
		if(key&(A_BTN)) {
			oldsel=selected;
			fnlist1[selected]();
			selected=oldsel;
		}
		if(key&(A_BTN+UP+DOWN+LEFT+RIGHT))
			drawui1();
	} while(!(key&(B_BTN+R_BTN+L_BTN)));
	writeconfig();			//save any changes
	PaletteTxAll();			//restore PCE palette
	pce_menu_restore();
	oambufferready=1;
	while(key&(B_BTN)) {
		waitframe();		//(polling REG_P1 too fast seems to cause problems)
		key=~REG_P1;
	}
	REG_SGCNT0_L=soundvol;	//resume sound (GB)
	REG_TM0CNT=tm0cnt;		//resume sound (directsound)
	cls(3);
}

void subui(int menunr) {
	int key,oldsel;

	selected=0;
	if(menunr==2)drawui2();
	if(menunr==3)drawui3();
	if(menunr==4)drawui0();
	oldkey=~REG_P1;			//reset key input
	do {
		if(menunr==2)key=getmenuinput(MENU2ITEMS);
		if(menunr==3)key=getmenuinput(MENU3ITEMS);
		if(menunr==4)key=getmenuinput(MENU0ITEMS);
		if(key&(A_BTN)) {
			oldsel=selected;
			if(menunr==2)fnlist2[selected]();
			if(menunr==3)fnlist3[selected]();
			if(menunr==4)fnlist0[selected]();
			selected=oldsel;
		}
		if(key&(A_BTN+UP+DOWN+LEFT+RIGHT)) {
			if(menunr==2)drawui2();
			if(menunr==3)drawui3();
			if(menunr==4)drawui0();
		}
	} while(!(key&(B_BTN+R_BTN+L_BTN)));
	while(key&(B_BTN)) {
		waitframe();		//(polling REG_P1 too fast seems to cause problems)
		key=~REG_P1;
	}
}

void ui2() {
	subui(2);
}
void ui3() {
	subui(3);
}
void controlsmenu() {
	subui(4);
}


//trying to avoid using sprintf...  (takes up almost 3k!)
void strmerge(char *dst,char *src1,char *src2) {
	if(dst!=src1)
		strcpy(dst,src1);
	strcat(dst,src2);
}

char *const autotxt[]={"OFF","ON","with R"};
char *const vsynctxt[]={"ON","OFF","SLOWMO"};
char *const sleeptxt[]={"5min","10min","30min","OFF"};
char *const brightxt[]={"I","II","III","IIII","IIIII"};
char *const memtxt[]={"Normal","Turbo"};
char *const hostname[]={"Crap","Prot","GBA","GBP","NDS"};
char *const ctrltxt[]={"1P","2P","Link2P","Link3P","Link4P"};
char *const disptxt[]={"UNSCALED","UNSCALED AUTO","SCALED","SCALED+SPR"};
char *const flicktxt[]={"No Flicker","Flicker"};
char *const soundtxt[]={"OFF","ON","ON(Mixer)"};
char *const centxt[]={"Centered","Manual","Auto"};
char *const cntrtxt[]={"Pc-Engine (J)","TG-16 (U)"};
char *const enabtxt[]={"Disabled","Enabled"};
char *const emuname[]={"      PCEAdvance ","      PCEAdvance "};
void drawui1() {
	char str[30];

	/* Modified in this repository: MODE3 bitmap menu in gbavid/image
	 * style (see helpers above). Items/actions unchanged; the old
	 * XGFLASH2 header line is gone and control-related settings
	 * moved into the Controls submenu. */
	pce_menu_begin(2,0);
	pce_menu_line(0,36,"Controls->");
	pce_menu_line(1,46,"Display->");
	pce_menu_line(2,56,"Other Settings->");
	strmerge(str,"Sound: ",soundtxt[soundmode]);
	pce_menu_line(3,66,str);
	pce_menu_line(4,76,"Sleep");
	pce_menu_line(5,86,"Restart");
	pce_menu_line(6,96,"About->");
	if(mainmenuitems!=MULTIBOOTMENUITEMS) {
		pce_menu_line(7,106,"Exit");
	}
}

void drawui0() {
	char str[30];

	pce_menu_begin(1,"Controls");
	strmerge(str,"B autofire: ",autotxt[autoB]);
	pce_menu_line(0,61,str);
	strmerge(str,"A autofire: ",autotxt[autoA]);
	pce_menu_line(1,71,str);
	strmerge(str,"Controller: ",ctrltxt[(joycfg>>29)-2]);
	pce_menu_line(2,81,str);
	strmerge(str,"Swap A-B: ",autotxt[(joycfg>>10)&1]);
	pce_menu_line(3,91,str);
}

void drawui2() {
	char str[30];

	pce_menu_begin(3,"Other Settings");
	strmerge(str,"VSync: ",vsynctxt[novblankwait]);
	pce_menu_line(0,56,str);
	strmerge(str,"FPS-Meter: ",autotxt[fpsenabled]);
	pce_menu_line(1,66,str);
	strmerge(str,"Autosleep: ",sleeptxt[stime]);
	pce_menu_line(2,76,str);
	strmerge(str,"EWRAM speed: ",memtxt[ewram]);
	pce_menu_line(3,86,str);
	strmerge(str,"TimerIRQ: ",enabtxt[timermask]);
	pce_menu_line(4,96,str);
	strmerge(str,"Machine: ",cntrtxt[(g_emuflags & 4)>>2]);		//USCOUNTRY=4
	pce_menu_line(5,112,str);
}

void drawui3() {
	char str[30];

	pce_menu_begin(4,"Display Settings");
	strmerge(str,"Display: ",disptxt[g_scaling&3]);
	pce_menu_line(0,61,str);
	strmerge(str,"Scaling: ",flicktxt[flicker]);
	pce_menu_line(1,71,str);
	strmerge(str,"Gamma: ",brightxt[gammavalue]);
	pce_menu_line(2,81,str);
	strmerge(str,"HScroll: ",centxt[g_scalingx&1]);
	pce_menu_line(3,91,str);
}

void drawclock() {

    char str[9];
    int timer,mod;

    if(rtc)
    {
	/* Modified in this repository: MODE3 clock (gbavid header style,
	 * top-right next to the page title). Digit extraction unchanged. */
	str[0]='0'; str[1]='0'; str[2]=':'; str[3]='0';
	str[4]='0'; str[5]=':'; str[6]='0'; str[7]='0'; str[8]=0;
	timer=gettime();
	mod=(timer>>4)&3;				//Hours.
	str[0]=(mod+'0');
	mod=(timer&15);
	str[1]=(mod+'0');
	mod=(timer>>12)&15;			//Minutes.
	str[3]=(mod+'0');
	mod=(timer>>8)&15;
	str[4]=(mod+'0');
	mod=(timer>>20)&15;			//Seconds.
	str[6]=(mod+'0');
	mod=(timer>>16)&15;
	str[7]=(mod+'0');

	if (!pce_streq(str, pce_lastclock)) {
	int ci; for (ci = 0; ci < 8; ci++) pce_lastclock[ci] = str[ci]; pce_lastclock[8] = 0;
	pce_fill_rect(168,6,64,8,PCE_MENU_BG);

	pce_draw_str(168,6,str,PCE_TEXT_NORMAL,1);

	}
    }
}

void autoAset() {
	autoA++;
	joycfg|=A_BTN+(A_BTN<<16);
	if(autoA==1)
		joycfg&=~A_BTN;
	else if(autoA==2)
		joycfg&=~(A_BTN<<16);
	else
		autoA=0;
}

void autoBset() {
	autoB++;
	joycfg|=B_BTN+(B_BTN<<16);
	if(autoB==1)
		joycfg&=~B_BTN;
	else if(autoB==2)
		joycfg&=~(B_BTN<<16);
	else
		autoB=0;
}

void controller() {					//see io.s: refreshPCEjoypads
	u32 i=joycfg+0x20000000;
	if(i>=0xe0000000)
		i-=0xa0000000;
	resetSIO(i);					//reset link state
}

void sleepset() {
	stime++;
	if(stime==1)
		sleeptime=60*60*10;			// 10min
	else if(stime==2)
		sleeptime=60*60*30;			// 30min
	else if(stime==3)
		sleeptime=0x7F000000;		// 360days...
	else if(stime>=4){
		sleeptime=60*60*5;			// 5min
		stime=0;
	}
}

void vblset() {
	novblankwait++;
	if(novblankwait>=3)
		novblankwait=0;
}

void fpsset() {
	fpsenabled = (fpsenabled^1)&1;
}

void brightset() {
	gammavalue++;
	if (gammavalue>4) gammavalue=0;
	paletteinit();
	PaletteTxAll();					//make new palette visible
	initpalette();
}

void restart() {
	writeconfig();					//save any changes
	/* Modified in this repository: restore guest display state
	 * (DISPCNT buffers/font/tile0 overwritten by the MODE3 menu)
	 * and go back to tilemap mode for rommenu (the MODE3 menu
	 * replaced the old slide animation). Without the restore,
	 * rommenu/game ran with patched MODE3 DISPCNT entries and
	 * framebuffer-corrupted font tiles -> garbled screen. */
	pce_menu_restore();
	REG_DISPCNT=BG2_EN|MODE0;
	__asm {mov r0,#0x3007f00}		//stack reset
	__asm {mov sp,r0}
	rommenu();
}
void exit() {
	writeconfig();					//save any changes
	fadetowhite();
	REG_DISPCNT=FORCE_BLANK;		//screen OFF
	REG_BG0HOFS=0;
	REG_BG0VOFS=0;
	REG_BLDCNT=0;					//no blending
	doReset();
}

void sleep() {
	fadetowhite();
	suspend();
	setdarknessgs(7);				//restore screen
	while((~REG_P1)&0x3ff) {
		waitframe();				//(polling REG_P1 too fast seems to cause problems)
	}
}
void fadetowhite() {
	int i;
	for(i=7;i>=0;i--) {
		setdarknessgs(i);			//go from dark to normal
		waitframe();
	}
	for(i=0;i<17;i++) {				//fade to white
		setbrightnessall(i);		//go from normal to white
		waitframe();
	}
}

void scrolll(int f) {
	int i;
	for(i=0;i<9;i++)
	{
		if(f) setdarknessgs(8+i);	//Darken screen
		REG_BG2HOFS=i*32;			//Move screen left
		waitframe();
	}
}
void scrollr() {
	int i;
	for(i=8;i>=0;i--)
	{
		waitframe();
		REG_BG2HOFS=i*32;			//Move screen right
	}
	cls(2);							//Clear BG2
}

void ewramset() {
	ewram^=1;
	if(ewram==1){
		REG_WRWAITCTL = (REG_WRWAITCTL & ~0x0F000000) | 0x0E000000;		//1 waitstate, overclocked
	}else{
		REG_WRWAITCTL = (REG_WRWAITCTL & ~0x0F000000) | 0x0D000000;		//2 waitstates, normal
	}
}

void swapAB() {
	joycfg^=0x400;
}

void display() {
	char sc;
	g_scaling=sc=(g_scaling+1)&3;
	spriteinit(sc);
	endframe();
	initpalette();
}

void flickset() {
	flicker++;
	if(flicker > 1){
		flicker=0;
		twitch=0;
	}
}

//void setcountry() {
//	g_emuflags ^= 4;				// USCOUNTRY
//	if(g_emuflags & 4)				// USCOUNTRY
//		joyptr=&JOYP_Ru;
//	else
//		joyptr=&JOYP_Rj;
//}

void soundset() {
	soundmode++;
	if(soundmode>2)
		soundmode=0;
	Sound_reset_();
}
void centerset() {
	g_scalingx^=1;
}
void timerset() {
	timermask^=1;
}

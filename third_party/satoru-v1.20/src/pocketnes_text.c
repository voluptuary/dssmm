//#if 0

#include "includes.h"

//extern const u8 font[];
//extern const u8 fontpal[];

EWRAM_BSS u32 oldkey;
EWRAM_BSS int selected;
extern u8 TEXTMEM[21][30];

extern int ui_x;
extern int ui_y_real;
EWRAM_BSS int old_ui_x;
EWRAM_BSS int ui_y;

#ifndef _const
#define _const __attribute__((const))
#endif

#if REDUCED_FONT

static const char char_lookup_1 [] = { '*', '|', ';', '@', '\\', '~', '^', '`', '{', '}', 127 };

_const int lookup_character(int character)
{
	if (character < '+')
	{
		if (character < 32)
		{
			character = 32;
		}
		character = char_lookup_1[character - 32];
		return character - 32 + FONT_FIRSTCHAR;
	}
	else
	{
		return character - 32 + FONT_FIRSTCHAR;
	}
}

static __inline int lookup_character_inverse(int character)
{
	character = (character + 32 - FONT_FIRSTCHAR) & 0x7F;
	if (character == '*')
	{
		character = ' ';
	}
	return character;
}

#else

#define lookup_character(xxxx) ((xxxx) - 32 + FONT_FIRSTCHAR)
#define lookup_character_inverse(xxxx) (((xxxx) + 32 - FONT_FIRSTCHAR)&0x7F)

#endif

void swap_column(int col)
{
	int row;
	if (col>=30) return;
	
	for (row=0;row<21;row++)
	{
		u16 from_vram=(SCREENBASE)[row*32+col];
		u8 from_textmem=TEXTMEM[row][col];
		u16 to_vram=(lookup_character(from_textmem & 0x7F) + FONT_PALETTE_NUMBER * 0x1000 + (from_textmem >> 7) * 0x1000);
		u8 to_textmem=( lookup_character_inverse(from_vram) + ((from_vram - FONT_PALETTE_NUMBER * 0x1000) & 0x1000) / 32);
		TEXTMEM[row][col]=to_textmem;
		(SCREENBASE)[row*32+col]=to_vram;
	}
}

void move_ui_expose()
{
	//get exposed area
	{
		u32 current_col=(old_ui_x/8)&0x3F;
		u32 new_col=(ui_x/8)&0x3F;
		u32 col;
		
		if (current_col!=new_col)
		{
			int delta=(new_col-current_col)&0x3F;
			if (delta>32)
			{
				current_col=(current_col-1)&0x3F;
				new_col=(new_col-1)&0x3F;
				for (col=current_col;col!=new_col;col=(col-1)&0x3F)
				{
					swap_column(col&0x1F);
				}
			}
			else
			{
				for (col=current_col;col!=new_col;col=(col+1)&0x3F)
				{
					swap_column(col&0x1F);
				}
			}
		}
	}
	old_ui_x = ui_x;
}

void move_ui_scroll()
{
	ui_y_real = ui_y + UI_Y_BASE;
	move_ui_asm();
}

void move_ui_wait()
{
	move_ui_scroll();
	waitframe();
	move_ui_expose();
}

void move_ui()
{
	move_ui_scroll();
	move_ui_expose();
}

void loadfont()
{
	//memcpy32(FONT_MEM,(const u32*)&font, font_size);
	LZ77UnCompVram((const u32*)&font_lz77,FONT_MEM);
	//Every glyph but the empty space tile gets a black background (colour 1 is black in both font
	//palettes): in Display settings the game shows behind the menu, and the text stays readable
	//there while empty cells keep showing the game.
	{
		u32 *t = (u32*)FONT_MEM;
		//whole glyphs only: the font is 0xAC4 bytes, and the UI map's first row (SCREENBASE) starts
		//at FONT_MEM+0xAC0; a last partial glyph turned its first 16 spaces into marks (DSSMM plugin,
		//SGB auto border dry run: autoborder_end calls this after cls)
		int words = ((*(const u32*)&font_lz77 >> 8) / 4) & ~7;
		int i, j;
		for (i = 0; i < words; i += 8)
		{
			u32 any = 0;
			for (j = 0; j < 8; j++) any |= t[i + j];
			if (!any) continue;
			for (j = 0; j < 8; j++)
			{
				u32 x = t[i + j], z = x | (x >> 1);
				z |= z >> 2;
				t[i + j] = x | (~z & 0x11111111u);
			}
		}
	}
}
void loadfontpal()
{
	memcpy32(FONT_PAL,design_colours()+64,64);	//the menu design's (ui.c)
}
void get_ready_to_display_text()
{
	//this function is used exclusively to display error messages
	setdarkness(0);
	REG_DISPCNT&=~(7 | FORCE_BLANK); //force mode 0, and turn off force blank
	REG_DISPCNT|=BG2_EN; //text on BG2
	REG_BG2CNT= 0 | (FONT_CHAR_PAGE << 2) | (UI_TILEMAP_NUMBER << 8) | (0<<14);
	REG_BG2VOFS = UI_Y_BASE;
	REG_BG2HOFS = 0;
	loadfont();
	loadfontpal();
}

void clearoldkey()
{
	oldkey=~REG_P1;
}

u32 getmenuinput(int menuitems)
{
	u32 keyhit;
	u32 tmp;
	int sel=selected;

	waitframe();		//(polling REG_P1 too fast seems to cause problems)
	tmp=~REG_P1;
	keyhit=(oldkey^tmp)&tmp;
	oldkey=tmp;
	if (menuitems==0) return keyhit;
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

void cls(int chrmap)
{
	//chrmap is a bitfield
	//1 = left, 2 = right, 4 = whichever is off the screen, 8 = whichever is on the screen
	int i=0,len=0x200;
	u32 *scr=(u32*)SCREENBASE;
	
	const u32 FILL_PATTERN = (FONT_MEM_FIRSTCHAR + FONT_PALETTE_NUMBER*0x1000)*0x10001;
	
	if ( (chrmap & 8) || ((chrmap & 1) && !(ui_x & 256)) || ((chrmap & 2) && (ui_x & 256)) )
	{
		len=0x540/4;
		for(;i<len;i++)				//512x256
		{
			scr[i]=FILL_PATTERN;
		}
	}
	if ( (chrmap & 4) || ((chrmap & 1) && (ui_x & 256)) || ((chrmap & 2) && !(ui_x & 256)) )
	{
		u32 spaces = ' ' | (' ' << 8) | (' ' << 16) | (' ' << 24);
		memset32(TEXTMEM,spaces,sizeof(TEXTMEM));
	}
	ui_y=0;
	move_ui();
}

#if 0
void cls_primary()
{
	cls(8);
}

void cls_secondary()
{
	cls(4);
}
#endif

void drawtext_primary(int row, const char *str, int hilite)
{
	if (ui_x & 0x100)
	{
		row &= 0x1F;
		row |= 0x20;
	}
	else
	{
		row &= 0x1F;
	}
	drawtext(row, str, hilite);
}

void drawtext_secondary(int row, const char *str, int hilite)
{
	if (ui_x & 0x100)
	{
		row &= 0x1F;
	}
	else
	{
		row &= 0x1F;
		row |= 0x20;
	}
	drawtext(row, str, hilite);
}

//In-game menu (ui.c) tiles: VRAM has no free tiles, so while that menu is open the glyphs of six
//characters its texts never use are solid squares in palette colours 10-15 (the design's
//font palette in designs.bin, via loadfontpal()), with a
//1-pixel gap right and below. The S logo and the menu icons are made of them. loadfont() brings the
//glyphs back, and the ROM menu (main_ui_selection -1) never gets them. A seventh, '&', becomes a
//black space: drawtextl() uses it for spaces inside a text, so the text has one black background.
const char menu_tile_chars[7] = { '#', '$', '%', '[', ']', '_', '&' };
#define BLACK_SPACE_CHAR '&'

void make_ui_visible()
{
	extern int main_ui_selection;
	ui_border_visible|=1;

	loadfont();
	if (main_ui_selection >= 0)
	{
		int i, y;
		for (i = 0; i < 6; i++)
		{
			u32 *t = (u32*)((u8*)MEM_VRAM + FONT_CHAR_PAGE*16384) + lookup_character(menu_tile_chars[i]) * 8;
			u32 row = (((10 + i) * 0x11111111u) & 0x0FFFFFFF) | 0x10000000;	//gap black, as the glyphs
			for (y = 0; y < 7; y++)
			{
				t[y] = row;
			}
			t[7] = 0x11111111;
		}
		{
			u32 *t = (u32*)((u8*)MEM_VRAM + FONT_CHAR_PAGE*16384) + lookup_character(BLACK_SPACE_CHAR) * 8;
			for (y = 0; y < 8; y++)
			{
				t[y] = 0x11111111;	//colour 1: black
			}
		}
	}
	//cls(3);
	move_ui();
}

void make_ui_invisible()
{
	ui_border_visible&=~1;
	move_ui();
}

void scrolll(int doFade)
{
	make_ui_visible();
	int initial_ui_x = ui_x;
	int i;
	for(i = 0; i < 9; i++)
	{
		if (doFade == 1)
		{
			setdarkness(i * 2);	//Darken screen, to black
		}
		else if (doFade == 2)
		{
			setdarkness(16 - i * 2);
		}
		ui_x=initial_ui_x + i * 32;
		move_ui_wait();
	}
}

void scrollr(int doFade)
{
	make_ui_visible();
	int i;
	int initial_ui_x = ui_x;
	for(i = 0; i < 9; i++)
	{
		if (doFade == 1)
		{
			setdarkness(i * 2);	//Darken screen, to black
		}
		else if (doFade == 2)
		{
			setdarkness(16 - i * 2);
		}
		ui_x = initial_ui_x - i * 32;
		move_ui_wait();
	}
	cls_secondary();
}



//The palette editor (ui.c): one character at a column of a row, in font palette pal (0 normal,
//1 highlighted). The menu tile characters (menu_tile_chars) then show colours 10-15 of that palette:
//swatch n (0-11) is tile n%6 in palette n/6, and set_swatch sets its colour (loadfontpal restores).
void drawtile(int row, int col, int c, int pal)
{
	if ((row >= 32 && (ui_x & 256)) || (row <32 && !(ui_x&256)))
	{
		u16 *here=SCREENBASE+(row&0x1F)*32;
		here[col] = lookup_character(c) + 0x1000 * (FONT_PALETTE_NUMBER + pal);
	}
}
//A piece of text at a column of a row, in font palette hi (0 normal, 1 highlighted); the rest of the
//row stays. On the page on screen or, as drawtextl, in the text buffer of the one that is not.
void drawtextat(int row, int col, const char *s, int hi)
{
	extern int main_ui_selection;
	if ((row >= 32 && (ui_x & 256)) || (row <32 && !(ui_x&256)))
	{
		u16 *here=SCREENBASE+(row&0x1F)*32+col;
		for (; *s >= ' '; s++)
		{
			*here++ = (*s == ' ' && main_ui_selection >= 0) ? lookup_character(BLACK_SPACE_CHAR) + 0x1000 * FONT_PALETTE_NUMBER
				: lookup_character(*s) + 0x1000 * (FONT_PALETTE_NUMBER + hi);
		}
	}
	else
	{
		u8 *dest=&TEXTMEM[row&0x1F][col];
		for (; *s >= ' '; s++)
		{
			*dest++ = (*s == ' ' && main_ui_selection >= 0) ? BLACK_SPACE_CHAR : *s + (hi ? 0x80 : 0);
		}
	}
}
//A line of a list menu: the same '*' marker as the other plugin menus (drawtext), no chip.
//(The clock menu's chips are sprites drawn by ck_load/ck_sprites, not this glyph.)
void chipline(int row, const char *s, int sel)
{
	drawtext(row, s, sel);
}
void drawswatch(int row, int col, int n)
{
	drawtile(row, col, menu_tile_chars[n % 6], n / 6);
	drawtile(row, col + 1, menu_tile_chars[n % 6], n / 6);
}
void set_swatch(int n, u16 colour)
{
	((u16*)0x05000000)[(FONT_PALETTE_NUMBER + n / 6) * 16 + 10 + n % 6] = colour;	//(FONT_PAL)
}

void drawtext(int row,const char *str,int hilite)
{
	drawtextl(row,str,hilite,29);
}

void drawtextl(int row,const char *str,int hilite, int len)
{
	if ((row >= 32 && (ui_x & 256)) || (row <32 && !(ui_x&256)))
	{
		u16 *here=SCREENBASE+(row&0x1F)*32;
		int i=0;
		u16 asterisk;
		u16 space, inner_space;
		int map_add;
		extern int main_ui_selection;
		int marker = hilite >= 0;	//hilite < 0: no marker column, -1 normal, -2 highlighted
		if (!marker)
		{
			hilite=-hilite-1;
		}
		map_add = 0x1000 * FONT_PALETTE_NUMBER + hilite * 0x1000;
		space = lookup_character(' ');
		inner_space = main_ui_selection >= 0 ? lookup_character(BLACK_SPACE_CHAR) + 0x1000 * FONT_PALETTE_NUMBER : space;
		asterisk = lookup_character('*') + map_add;
		
		if (marker)
		{
			//leading marker
			*here = hilite ? asterisk : space;
			here++;
		}
		
		while(str[i]>=' ' && i<29 && i <len)
		{
			here[i]=(u16)(str[i] == ' ' ? inner_space : lookup_character(str[i])+map_add);
			i++;
		}
		for(;i<29;i++)
		{
			here[i] = space;
		}
	}
	else
	{
		u8 *dest=&TEXTMEM[row&0x1F][0];
		int hi = 0, n = 29, i = 0;
		if (hilite >= 0)
		{
			hi = hilite ? 0x80 : 0;
			*dest++ = hilite ? '*'+0x80 : ' ';
		}
		else
		{
			hi = hilite == -2 ? 0x80 : 0;	//no marker column, as above
		}
		while (str[i]>=' ' && i<n)
		{
			extern int main_ui_selection;
			char c = str[i++];
			*dest++ = (c == ' ' && main_ui_selection >= 0) ? BLACK_SPACE_CHAR : c+hi;
		}
		for (;i<n;i++)
		{
			*dest++=' ';
		}
	}
}

void setdarkness(int dark) {
	darkness=dark;
	//REG_BLDCNT=0x01f1;				//darken game screen
	//REG_BLDY=dark;					//Darken screen
	//REG_BLDALPHA=(0x10-dark)<<8;	//set blending for OBJ affected BG0
}

void setbrightnessall(int light) {
	darkness=light|0x80;
	//REG_BLDCNT=0x00bf;				//brightness increase all
	//REG_BLDY=light;
}

void waitkey()
{
	u32 key;
	clearoldkey();
	do
	{
		key=getmenuinput(1);
		waitframe();
	} while (!(key & (A_BTN | B_BTN | START)));
}

//#endif

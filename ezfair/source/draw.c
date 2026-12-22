/* Origin: EZ-FLASH AIR (Apache-2.0). DSSMM runtime bitmap palettes, 2026-12-05, extended Latin glyphs, 2026-12-06.
 * Audit fix 2026-12-10: themed bitmap copies no longer run per-pixel
 * straight to VRAM (multi-frame tearing on hardware); identity/DSSMM-skin
 * cases DMA directly and remaining themed draws stage one row in EWRAM
 * then DMA it. */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <gba_base.h>
#include <gba_dma.h>
#include <string.h>

#include "ez_define.h"
#include "hzk12.h"
#include "asc126.h"
#include "ezkernel.h"
#include "draw.h"
#include "launcher_font_extended.h"

int current_y = 1;
extern u8 pReadCache [MAX_pReadCache_size]EWRAM_BSS;
/* DMA row-staging scratch. The top of pReadCache is unused: thumbnails,
   carousel images and the motion snapshots occupy 0x00000-0x19B00, so
   staging at offset 0 would corrupt the previous-image snapshot while a
   carousel animation draws its frames. */
#define STAGE_ROW ((u16 *)(pReadCache + 0x1F000))
//******************************************************************************
void IWRAM_CODE Clear(u16 x, u16 y, u16 w, u16 h, u16 c, u8 isDrawDirect)
{
	u16 *p;
	u16 yi,ww,hh;
	if(x>=240 || y>=160) return;
    
	if(isDrawDirect)
		p = VideoBuffer;
	else
		p = Vcache;

    hh = (y+h>160)?160:(y+h);
    ww  = (x+w>240)?(240-x):w;

	for(u32 i=0;i<240;i++)
		STAGE_ROW[i] = c;

	for(yi=y; yi < hh; yi++)
		dmaCopy(STAGE_ROW,p+yi*240+x,ww*2);
}
static void Copy_theme_rows(const u16 *source, u16 *target, u16 width, u16 rows,
	u16 source_stride, int page_y)
{
	for(u16 row = 0; row < rows; row++)
	{
		for(u16 column = 0; column < width; column++)
			target[column] = AirAppearance_Pixel(source[column], page_y >= 0 && page_y + row < 18);
		source += source_stride;
		target += 240;
	}
}
//******************************************************************************
void IWRAM_CODE ClearWithBG(u16* pbg,u16 x, u16 y, u16 w, u16 h, u8 isDrawDirect)
{
	if(x >= 240 || y >= 160 || !w || !h)
		return;
	u16 *p;
	u16 yi,ww,hh;
    
	if(isDrawDirect)
		p = VideoBuffer;
	else
		p = Vcache;

    hh = (y+h>160)?160:(y+h);
    ww  = (x+w>240)?(240-x):w;

	if(AirAppearance_Bitmap(pbg) && !AirAppearance_DmaOk())
	{
		int page_y = pbg == gImage_MENU ? -1 : y;
		if(isDrawDirect)
		{
			/* Remap one row into the EWRAM row buffer, then DMA
			   it to VRAM. The previous per-pixel loop straight to
			   VRAM ran for many frames outside VBlank and tore on
			   real hardware (invisible to the mGBA fixture).
			   Row-at-a-time staging avoids aliasing pReadCache
			   regions that hold thumbnails (+0x10000). */
			for(yi = y; yi < hh; yi++)
			{
				Copy_theme_rows(pbg + yi * 240 + x, STAGE_ROW, ww, 1, 240,
					page_y < 0 ? -1 : page_y + (yi - y));
				dmaCopy(STAGE_ROW, p + yi * 240 + x, ww * 2);
			}
		}
		else
			Copy_theme_rows(pbg + y * 240 + x, p + y * 240 + x, ww, hh - y, 240, page_y);
		return;
	}
	for(yi=y; yi < hh; yi++)
		dmaCopy(pbg+yi*240+x,p+yi*240+x,ww*2);       
}
//******************************************************************************
void IWRAM_CODE DrawPic(u16 *GFX, u16 x, u16 y, u16 w, u16 h, u8 isTrans, u16 tcolor, u8 isDrawDirect)
{
	if(x >= 240 || y >= 160 || !w || !h)
		return;
	u16 *p,c;
	u16 xi,yi,ww,hh;

	if(isDrawDirect)
		p = VideoBuffer;
	else
		p = Vcache;
		
  hh = (y+h>160)?160:(y+h);
  ww  = (x+w>240)?(240-x):w;	
	
	if(!isTrans && AirAppearance_Bitmap(GFX) && !AirAppearance_DmaOk())
	{
		int page_y = GFX == gImage_MENU ? -1 : 0;
		if(isDrawDirect)
		{
			/* Row-at-a-time EWRAM staging, then DMA (see ClearWithBG). */
			for(yi = y; yi < hh; yi++)
			{
				Copy_theme_rows(GFX + (yi - y) * w, STAGE_ROW, ww, 1, w,
					page_y < 0 ? -1 : page_y + (yi - y));
				dmaCopy(STAGE_ROW, p + yi * 240 + x, ww * 2);
			}
		}
		else
			Copy_theme_rows(GFX, p + y * 240 + x, ww, hh - y, w, page_y);
		return;
	}
	if(isTrans)
	{
		for(yi=y; yi < hh; yi++)
			for(xi=x;xi<x+ww;xi++)
			{
				c = GFX[(yi-y)*w+(xi-x)];
				if(c!=tcolor && c!=0x8000)
					p[yi*240+xi] = c;
			}
	}
	else
	{
		for(yi=y; yi < hh; yi++)
			dmaCopy(GFX+(yi-y)*w,p+yi*240+x,ww*2); 
	}
}
//---------------------------------------------------------------------------------
/* Extended Latin glyphs ported from OMEGA DE draw.c (2026-12-06):
   UTF-8 and CP936 Latin-1 accented letters draw with the DE glyph
   table instead of falling into the GBK double-byte path. */
static void Air_DrawCustomGlyph12(u16 *v, u16 x, u16 y, u16 c, const u8 *rows)
{
	u32 i;
	u8 cc;
	u16 yy = 240 * y;

	for(i = 0; i < 12; i++)
	{
		cc = rows[i];
		if(cc & 0x80)
			v[x + yy] = c;
		if(cc & 0x40)
			v[x + 1 + yy] = c;
		if(cc & 0x20)
			v[x + 2 + yy] = c;
		if(cc & 0x10)
			v[x + 3 + yy] = c;
		if(cc & 0x08)
			v[x + 4 + yy] = c;
		if(cc & 0x04)
			v[x + 5 + yy] = c;
		yy += 240;
	}
}

static u32 Air_DecodeUtf8Text12(char *str, u32 l, u32 *hi, u8 c1, u32 *codepoint)
{
	u8 c2;
	u8 c3;

	if((c1 >= 0xC2) && (c1 <= 0xDF) && (*hi < l))
	{
		c2 = str[*hi];
		if((c2 & 0xC0) == 0x80)
		{
			(*hi)++;
			*codepoint = ((u32)(c1 & 0x1F) << 6) | (u32)(c2 & 0x3F);
			return 1;
		}
	}
	else if((c1 >= 0xE0) && (c1 <= 0xEF) && ((*hi + 1) < l))
	{
		c2 = str[*hi];
		c3 = str[*hi + 1];
		if(((c2 & 0xC0) == 0x80) && ((c3 & 0xC0) == 0x80))
		{
			*hi += 2;
			*codepoint = ((u32)(c1 & 0x0F) << 12) | ((u32)(c2 & 0x3F) << 6) | (u32)(c3 & 0x3F);
			return 1;
		}
	}

	return 0;
}

static u32 Air_DecodeCp936LatinText12(char *str, u32 l, u32 *hi, u8 c1, u32 *codepoint)
{
	u8 c2;

	/* DSSMM (2026-12-14): private GBK pairs 0xF8A1+ carry the Latin-1
	 * Supplement characters GBK cannot map (see ffunicode.c). The table
	 * lists, in pair order, each assigned codepoint minus 0xA0. */
	static const unsigned char latin1_priv_cp[76] = {0,1,2,3,5,6,9,10,11,12,13,14,15,18,19,20,21,22,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,56,57,58,59,60,61,62,63,66,67,68,69,70,71,75,78,79,80,81,84,85,86,88,91,93,94,95};
	if((c1 == 0xF8) && (*hi < l))
	{
		u8 pc2 = (u8)str[*hi];
		if((pc2 >= 0xA1) && ((pc2 - 0xA1) < sizeof(latin1_priv_cp)))
		{
			*codepoint = 0xA0 + latin1_priv_cp[pc2 - 0xA1];
			(*hi)++;
			return 1;
		}
		return 0;
	}
	if((c1 != 0xA8) || (*hi >= l))
		return 0;

	c2 = str[*hi];
	switch(c2)
	{
		case 0xA2: *codepoint = 0x00E1; break; /* a acute */
		case 0xA4: *codepoint = 0x00E0; break; /* a grave */
		case 0xA6: *codepoint = 0x00E9; break; /* e acute */
		case 0xA8: *codepoint = 0x00E8; break; /* e grave */
		case 0xAA: *codepoint = 0x00ED; break; /* i acute */
		case 0xAC: *codepoint = 0x00EC; break; /* i grave */
		case 0xAE: *codepoint = 0x00F3; break; /* o acute */
		case 0xB0: *codepoint = 0x00F2; break; /* o grave */
		case 0xB2: *codepoint = 0x00FA; break; /* u acute */
		case 0xB4: *codepoint = 0x00F9; break; /* u grave */
		case 0xB9: *codepoint = 0x00FC; break; /* u diaeresis */
		case 0xBA: *codepoint = 0x00EA; break; /* e circumflex */
		default: return 0;
	}

	(*hi)++;
	return 1;
}

static int Air_MapLatinGlyph12(u32 cp)
{
	switch(cp)
	{
		case 0x00C0: return 0;
		case 0x00C1: return 1;
		case 0x00C2: return 2;
		case 0x00C3: return 3;
		case 0x00C4: return 4;
		case 0x00C5: return 5;
		case 0x00C7: return 6;
		case 0x00C8: return 7;
		case 0x00C9: return 8;
		case 0x00CA: return 9;
		case 0x00CB: return 10;
		case 0x00CC: return 11;
		case 0x00CD: return 12;
		case 0x00CE: return 13;
		case 0x00CF: return 14;
		case 0x00D1: return 15;
		case 0x00D2: return 16;
		case 0x00D3: return 17;
		case 0x00D4: return 18;
		case 0x00D5: return 19;
		case 0x00D6: return 20;
		case 0x00D9: return 21;
		case 0x00DA: return 22;
		case 0x00DB: return 23;
		case 0x00DC: return 24;
		case 0x00DD: return 25;
		case 0x00DF: return 26;
		case 0x00E0: return 27;
		case 0x00E1: return 28;
		case 0x00E2: return 29;
		case 0x00E3: return 30;
		case 0x00E4: return 31;
		case 0x00E5: return 32;
		case 0x00E7: return 33;
		case 0x00E8: return 34;
		case 0x00E9: return 35;
		case 0x00EA: return 36;
		case 0x00EB: return 37;
		case 0x00EC: return 38;
		case 0x00ED: return 39;
		case 0x00EE: return 40;
		case 0x00EF: return 41;
		case 0x00F1: return 42;
		case 0x00F2: return 43;
		case 0x00F3: return 44;
		case 0x00F4: return 45;
		case 0x00F5: return 46;
		case 0x00F6: return 47;
		case 0x00F9: return 48;
		case 0x00FA: return 49;
		case 0x00FB: return 50;
		case 0x00FC: return 51;
		case 0x00FD: return 52;
		case 0x00FF: return 53;
		case 0x011E: return 54;
		case 0x011F: return 55;
		case 0x0130: return 56;
		case 0x0131: return 57;
		case 0x015E: return 58;
		case 0x015F: return 59;
		case 0x00C6: return 60;
		case 0x00D0: return 61;
		case 0x00D8: return 62;
		case 0x00DE: return 63;
		case 0x00E6: return 64;
		case 0x00F0: return 65;
		case 0x00F8: return 66;
		case 0x00FE: return 67;
		default: break;
	}

	return -1;
}

void DrawHZText12(const char *str, u16 len, u16 x, u16 y, u16 c, u8 isDrawDirect)
{
  u32 i,l,hi=0;
  u32 location;
	u8 cc,c1,c2;
	u16 *v;
	u16 *p1 = Vcache;
	u16 *p2 = VideoBuffer;
	u16 yy;
	

	if(isDrawDirect)
		v = p2;
	else
		v = p1;

	if(air_dark && c == gl_color_text && x < 240 && y >= 20 && y < 160)
	{
		u16 background = v[y * 240 + x];
		int br = background & 31, bg = (background >> 5) & 31, bb = (background >> 10) & 31;
		if(br == bg && bg == bb && br <= 16)
			c = RGB(27, 27, 27);
	}
	if(air_theme && c == gl_color_text && x < 240 && y >= 20 && y < 160)
	{
		u16 background = v[y * 240 + x];
		if(background == RGB(31, 31, 31) || background == RGB(28, 28, 28) ||
		   background == RGB(29, 29, 29))
			c = AirAppearance_Text(c);
	}
	if(len==0)
		l=strlen(str);
	else
		if(len>strlen(str))
			l=strlen(str);
		else
			l=len;

	if(x>=240 || y>=160)
		return;
	if(l > (240-x)/6)
		l = (240-x)/6;
    while(hi<l)
    {
		c1 = str[hi];
    	hi++;
    	if(c1<0x80)  //ASCII
    	{
			if(x>232) break;
			yy = 240*y;
    		location = c1*12;
    		for(i=0;i<12;i++)
			{
				cc = ASC_DATA[location+i];
				if(cc & 0x01)
					v[x+7+yy]=c;
				if(cc & 0x02)
					v[x+6+yy]=c;
				if(cc & 0x04)
					v[x+5+yy]=c;
				if(cc & 0x08)
					v[x+4+yy]=c;
				if(cc & 0x10)
					v[x+3+yy]=c;
				if(cc & 0x20)
					v[x+2+yy]=c;
				if(cc & 0x40)
					v[x+1+yy]=c;
				if(cc & 0x80)
					v[x+yy]=c;
				yy+=240;
			}		
    		x+=6;
    		continue;
    	}
		else	//Double-byte
		{	
			{
				u32 hi_save = hi;
				u32 codepoint = 0;
				int latin_index = -1;
				if(Air_DecodeUtf8Text12(str, l, &hi, c1, &codepoint) ||
				   Air_DecodeCp936LatinText12(str, l, &hi, c1, &codepoint))
					latin_index = Air_MapLatinGlyph12(codepoint);
				if(latin_index >= 0)
				{
					if(x>232) break;
					Air_DrawCustomGlyph12(v, x, y, c, LAUNCHER_EXTENDED_LATIN[latin_index]);
					x += 6;
					continue;
				}
				hi = hi_save;
			}
    		c2 = str[hi];
    		hi++;
    		if(c1<0xA1 || c2<0xA1 || c2>0xFE){ x+=6; continue; }
    		if(x>224) break;
    		if(c1<0xb0){   		
    			location = ((c1-0xa1)*94+(c2-0xa1))*24;
    		}
    		else{
    			location = (9*94+(c1-0xb0)*94+(c2-0xa1))*24;
    		}
    		if(location + 24 > sizeof(acHZK12)){ x+=12; continue; }

			yy = 240*y;
			for(i=0;i<12;i++)
			{				
				cc = acHZK12[location+i*2];
				if(cc & 0x01)
					v[x+7+yy]=c;
				if(cc & 0x02)
					v[x+6+yy]=c;
				if(cc & 0x04)
					v[x+5+yy]=c;
				if(cc & 0x08)
					v[x+4+yy]=c;
				if(cc & 0x10)
					v[x+3+yy]=c;
				if(cc & 0x20)
					v[x+2+yy]=c;
				if(cc & 0x40)
					v[x+1+yy]=c;
				if(cc & 0x80)
					v[x+yy]=c;
								
				cc = acHZK12[location+i*2+1];
				if(cc & 0x01)
					v[x+15+yy]=c;
				if(cc & 0x02)
					v[x+14+yy]=c;
				if(cc & 0x04)
					v[x+13+yy]=c;
				if(cc & 0x08)
					v[x+12+yy]=c;
				if(cc & 0x10)
					v[x+11+yy]=c;
				if(cc & 0x20)
					v[x+10+yy]=c;
				if(cc & 0x40)
					v[x+9+yy]=c;
				if(cc & 0x80)
					v[x+8+yy]=c;
				yy+=240;
			}
			x+=12;
		}
	}
}
//---------------------------------------------------------------------------------
//---------------------------------------------------------------------------------
void ShowbootProgress(char *str)
{
	u8 str_len = strlen(str); 	
	Clear(60,160-15,120,15,gl_color_cheat_black,1);	
	DrawHZText12(str,0,(240-str_len*6)/2,160-15,gl_color_text,1);	
}
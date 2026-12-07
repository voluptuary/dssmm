#include "includes.h"

//SGB colour attributes. The SGB colours each 8x8 cell of the GB screen (20x18 cells) with one of
//its 4 palettes. ATTR_BLK, ATTR_LIN, ATTR_DIV, ATTR_CHR (sgb_attr_cmd) and ATTR_SET (sgb.s) fill
//SGB_ATTRIBUTES, one byte per cell; here they reach the display:
// - BG and window: sgb_attr_frame (GB line 144) puts each cell's palette into the CGB attribute
//   byte (VRAM bank 1, unused in DMG/SGB mode) of the map entry under the cell's centre, which the
//   map conversion already turns into the GBA palette. It only runs when the attributes, the
//   scroll position in cells, the window or the maps in use change.
// - Sprites: sgb_attr_sprites (lcd.s, GBA vblank) takes each sprite's palette from the cell under
//   its centre: SGB palette n with OBP0/OBP1 is GBA OBJ palette 2n/2n+1 (update_sgb_obj*_palette).
//The BG uses each cell row's own scroll and map, as the lines drew them (lines, from the line buffer:
//Jurassic Park - Lost World scrolls the field and switches to its status bar at line 120). Mid-frame
//window changes, per-line sprites (objl) and the full screen (lines 0) use the end-of-frame view.

EWRAM_BSS u32 sgb_attr_key;	//view the maps were last set for; ~0: the attributes changed
EWRAM_BSS u8 sgb_attr_used;	//some cell uses a palette other than 0 (read by sgb_attr_sprites)
EWRAM_BSS u8 sgb_attr_applied;	//the maps may hold palettes other than 0

#define CELL(x, y) attr[(y) * 20 + (x)]

void sgb_attr_cmd(const u8 *p, u8 *attr)	//from sgb.s; p: the packet, from its command byte
{
	int x, y, n;
	switch (p[0] >> 3)
	{
	case 0x04:	//ATTR_BLK: up to 18 rectangles, each with inside, border and outside palettes
	{
		const u8 *d = p + 2;
		n = p[1] > 18 ? 18 : p[1];
		for (; n > 0; n--, d += 6)
		{
			int ctrl = d[0] & 7;
			int pin = d[1] & 3, pline = (d[1] >> 2) & 3, pout = (d[1] >> 4) & 3;
			int x1 = d[2] & 31, y1 = d[3] & 31, x2 = d[4] & 31, y2 = d[5] & 31;
			if (ctrl == 1)	//only the inside: its border line goes with it
			{
				ctrl = 3;
				pline = pin;
			}
			else if (ctrl == 4)	//only the outside: likewise
			{
				ctrl = 6;
				pline = pout;
			}
			for (y = 0; y < 18; y++)
			{
				for (x = 0; x < 20; x++)
				{
					if (x < x1 || x > x2 || y < y1 || y > y2)
					{
						if (ctrl & 4) CELL(x, y) = pout;
					}
					else if (x > x1 && x < x2 && y > y1 && y < y2)
					{
						if (ctrl & 1) CELL(x, y) = pin;
					}
					else if (ctrl & 2)
					{
						CELL(x, y) = pline;
					}
				}
			}
		}
		break;
	}
	case 0x05:	//ATTR_LIN: up to 110 whole rows or columns
	{
		const u8 *d = p + 2;
		n = p[1] > 110 ? 110 : p[1];
		for (; n > 0; n--, d++)
		{
			int line = *d & 31, pal = (*d >> 5) & 3;
			if (*d & 0x80)
			{
				if (line < 18) for (x = 0; x < 20; x++) CELL(x, line) = pal;
			}
			else
			{
				if (line < 20) for (y = 0; y < 18; y++) CELL(line, y) = pal;
			}
		}
		break;
	}
	case 0x06:	//ATTR_DIV: split the screen at a row or column
	{
		int pafter = p[1] & 3, pbefore = (p[1] >> 2) & 3, pline = (p[1] >> 4) & 3;
		int at = p[2] & 31;
		for (y = 0; y < 18; y++)
		{
			for (x = 0; x < 20; x++)
			{
				int c = (p[1] & 0x40) ? y : x;
				CELL(x, y) = c < at ? pbefore : c == at ? pline : pafter;
			}
		}
		break;
	}
	case 0x07:	//ATTR_CHR: cell by cell, 2 bits each, from a start cell
	{
		int count = p[3] | (p[4] << 8);
		int vertical = p[5] & 1;
		int i;
		x = p[1];
		y = p[2];
		if (count > 360) count = 360;
		for (i = 0; i < count; i++)
		{
			if (x < 20 && y < 18) CELL(x, y) = (p[6 + (i >> 2)] >> (6 - 2 * (i & 3))) & 3;
			if (vertical)
			{
				if (++y >= 18)
				{
					y = 0;
					if (++x >= 20) x = 0;
				}
			}
			else
			{
				if (++x >= 20)
				{
					x = 0;
					if (++y >= 18) y = 0;
				}
			}
		}
		break;
	}
	}
	sgb_attr_key = ~0u;
}

//cells to map entries a[0..n-1] (n > 0): palette bits replaced; nonzero if one changed (lcd.s)
u32 sgb_put_cells(u8 *a, const u8 *attr, int n);

//one map row (row: offset from $9800): n cells of an attribute row, from map column mx on
//(wrapping). A row of one palette (most) is set a word at a time, the whole map row. The row is
//marked for redrawing if an entry changed.
static void put_row(u8 *maps, int row, int mx, const u8 *attr, int n)
{
	u8 *m = maps + row;
	u32 changed = 0;
	u32 pal = attr[0] * 0x01010101;
	const u32 *aw = (const u32*)attr;
	if (n == 20 && aw[0] == pal && aw[1] == pal && aw[2] == pal && aw[3] == pal && aw[4] == pal)
	{
		u32 *w = (u32*)m;
		int k;
		for (k = 0; k < 8; k++)
		{
			u32 v = w[k], nv = (v & ~0x07070707) | pal;
			changed |= v ^ nv;
			w[k] = nv;
		}
	}
	else
	{
		int first;
		mx &= 31;
		first = 32 - mx < n ? 32 - mx : n;
		changed = sgb_put_cells(m + mx, attr, first);
		if (n > first)
		{
			changed |= sgb_put_cells(m, attr + first, n - first);
		}
	}
	if (changed)
	{
		dirty_map_words[row >> 5] = 0xFF;	//one byte covers a map row
	}
}

//GB line 144, SGB mode. scroll: SCX | SCY << 8 | LCDC << 16; win: WX | WY << 8
#define LINE_WORDS 6		//lcd.s tobuffer: BG0/1 CNT, BG2/3 CNT, BG0-3 offsets (VOFS << 16 | HOFS)
#define LINE_SX 40		//SCREEN_X_START, SCREEN_Y_START (lcd.s): the offsets are scroll - these
#define LINE_SY 8
#define LINE_MAP2 13		//TILEMAP2: BG0's screen base for the map at 9C00

void sgb_attr_frame(u32 scroll, u32 win, const u8 *attr, const u32 *lines)
{
	int scx = scroll & 0xFF, scy = (scroll >> 8) & 0xFF, lcdc = (scroll >> 16) & 0xFF;
	int wx = win & 0xFF, wy = (win >> 8) & 0xFF;
	int window = (lcdc & 0x20) && wy < 144 && wx < 167;
	u8 *maps = XGB_VRAM + 0x2000 + 0x1800;	//attribute bytes of the two maps
	int x, y;
	u8 rmx[18], rmy[18];
	u16 rmap[18];
	u32 key = (((scx + 4) >> 3) & 31) | ((((scy + 4) >> 3) & 31) << 5) | ((lcdc & 0x48) << 7);
	for (y = 0; y < 18; y++)	//each cell row: the map cell under its first cell's centre
	{
		int sx = scx, sy = scy, m = (lcdc & 0x08) ? 0x400 : 0;
		if (lines)
		{
			const u32 *e = lines + (y * 8 + 4) * LINE_WORDS;
			sx = ((e[2] & 0xFFFF) + LINE_SX) & 0xFF;
			sy = ((e[2] >> 16) + LINE_SY) & 0xFF;
			m = ((e[0] >> 8) & 31) == LINE_MAP2 ? 0x400 : 0;
		}
		rmx[y] = ((sx + 4) >> 3) & 31;
		rmy[y] = ((sy + 4) >> 3) & 31;
		rmap[y] = m;
		if (lines)
		{
			key = key * 33 + (rmx[y] | (rmy[y] - y) << 5 | m);	//rows that scroll together: same key
		}
	}
	key &= 0x7FFFFFFF;
	if (window)
	{
		key = (key ^ (1 << 14 | wx << 15 | wy << 23)) & 0x7FFFFFFF;	//bit 31 stays clear: never ~0
	}
	if (key == sgb_attr_key)
	{
		return;
	}
	if (sgb_attr_key == ~0u)	//the attributes changed
	{
		const u32 *w = (const u32*)attr;	//360 bytes, word aligned
		u32 any = 0;
		for (x = 0; x < 90; x++)
		{
			any |= w[x];
		}
		sgb_attr_used = any != 0;
		if (!sgb_attr_used && sgb_attr_applied)	//back to palette 0 everywhere: both maps redrawn
		{
			u32 *w = (u32*)maps;
			for (x = 0; x < 0x800 / 4; x++)
			{
				w[x] &= ~0x07070707;
			}
			memset(dirty_map_words, 0xFF, 64);
			sgb_attr_applied = 0;
		}
	}
	sgb_attr_key = key;
	if (!sgb_attr_used)
	{
		return;
	}
	sgb_attr_applied = 1;

	//BG: the map entry under each cell's centre, with the scroll and map of the cell row's lines
	for (y = 0; y < 18; y++)
	{
		put_row(maps, rmap[y] + ((rmy[y] + y) & 31) * 32, rmx[y], &CELL(0, y), 20);
	}
	//window, over the BG where it shows
	if (window)
	{
		int map = (lcdc & 0x40) ? 0x400 : 0;
		int left = wx - 7;
		int x0 = 0;
		while (x0 < 20 && x0 * 8 + 4 < left) x0++;	//first cell whose centre is in the window
		for (y = 0; y < 18; y++)
		{
			int py = y * 8 + 4 - wy;
			if (py < 0 || x0 >= 20) continue;
			put_row(maps, map + ((py >> 3) & 31) * 32, (x0 * 8 + 4 - left) >> 3, &CELL(x0, y), 20 - x0);
		}
	}
}

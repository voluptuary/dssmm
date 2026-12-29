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
//BG and window use what each cell row's own lines showed (lines): Jurassic Park - Lost World scrolls the field
//and switches to its status bar at line 120, The King of Fighters has the top of its window over the fight and
//the rest below it: the window goes on there with its next line. Per-line sprites (objl) use the end-of-frame view.

EWRAM_BSS u32 sgb_attr_key;	//view the maps were last set for; ~0: the attributes changed
EWRAM_BSS u8 sgb_attr_used;	//some cell uses a palette other than 0 (read by sgb_attr_sprites)
EWRAM_BSS u8 sgb_attr_applied;	//bit 0: the maps may hold palettes other than 0. Bits 6, 7: the cells' colour 0 in the border's map (lcd.s sb_cells)
EWRAM_BSS u8 stime;			//ui.c: the autosleep time. Here, where a byte is free: .sbss must not grow
EWRAM_BSS u8 game_flags;	//gamespecific.s: bits 0, 1: fullscreen.s fs_behind does not wait, at a fixed rate of 60, else; 2: hack_slugfest; 3: fs_ontime (hack_torn4); 5: fs_ontjudge (hack_tornok); 6: fs_enterx: fs_w463 (hack_rugrats), with 7 fs_w46n or fs_w46z (hack_noblink). (As stime)

#define CELL(x, y) attr[(y) * 20 + (x)]
#define ATTR_MAPS (XGB_VRAM + 0x2000 + 0x1800)	//attribute bytes of the two maps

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

//GB line 144, SGB mode. scroll: SCX | SCY << 8 | LCDC << 16; win: WX | WY << 8. lines: what the frame's lines were shown
//with: in the normal picture their registers (lcd.s tobuffer), in full screen their records (fullscreen.s full_line_hook).
//0: there are none (a state was loaded, or the frame is not drawn), scroll and win count for all of it
#define LINE_WORDS 6		//lcd.s tobuffer: BG0/1 CNT, BG2/3 CNT, BG0-3 offsets (VOFS << 16 | HOFS)
#define LINE_SX 40		//SCREEN_X_START, SCREEN_Y_START (lcd.s): the offsets are scroll - these
#define LINE_SY 8
#define LINE_MAP2 13		//TILEMAP2: BG0's screen base for the map at 9C00
#define FULL(lines) ((u32)(lines) >> 24 == 6)	//(VRAM)

extern const u32 fs_lnew[], fs_lreg[];	//LCDC | SCX << 8 | SCY << 16 | WX << 24, WY | FS_WIN | frame << 12
extern u32 fs_stamp;			//the frame noted last << 12
extern u32 fs_winrec;			//how many of its lines had the window on them << 16
extern u32 fs_gen;			//counts: what is kept of the maps' rows is old
#define FS_WIN 0x100			//the window is on the line

static const u32 *fs_line(int l)	//(not noted: as it was drawn before)
{
	const u32 *r = fs_lnew + l * 2;
	return (r[1] ^ fs_stamp) >> 12 ? fs_lreg + l * 2 : r;
}

extern u32 fs_pktb;	//the full screen: lines whose sprites are drawn again with the next frame, a bit for 8

//the window's line on the centre line of cell row y, | FS_WIN if it is on there. w: that of the row above
static __attribute__((noinline)) int fs_wline(int y, int w)
{
	int l = y * 8 + 4, k = y ? 8 : 4, f = fs_line(l)[1] & FS_WIN;
	if (y && f == (w & FS_WIN))
	{
		return f ? w + 8 : w;
	}
	for (; k; k--)	//it went on or off in between
	{
		w += fs_line(l - k)[1] >> 8 & 1;
	}
	return (w & 0xFF) | f;
}

//the map cell under the centre of a cell row's first cell, of the BG or of a window as wide as the screen: column | row << 5
//| map << 10, and if the scroll is not in step with the cells: ABOVE, the cell row shows some lines of the map row above, too,
//or BELOW. wline: the window's line there (full screen)
#define ABOVE (1 << 11)
#define BELOW (2 << 11)
#define MAP_ROW(c, y) ((((c) >> 5) + (y)) & 31)
static u32 row_cell(int y, u32 scroll, const u32 *lines, int wline)
{
	int sx, sy, m;
	if (!lines || FULL(lines))
	{
		u32 r = 0x08000000;
		if (lines)
		{
			const u32 *f = fs_line(y * 8 + 4);
			if (f[1] & FS_WIN) r = f[0];
			scroll = (f[0] >> 8 & 0xFFFF) | f[0] << 16;
		}
		sx = scroll & 0xFF;
		sy = (scroll >> 8) & 0xFF;
		m = scroll >> 19 & 1;
		if (r < 0x08000000)	//WX <= 7
		{
			sx = 7 - (r >> 24);
			sy = (wline - (y * 8 + 4)) & 0xFF;	//(& FS_WIN: gone)
			m = r >> 6 & 1;
		}
	}
	else
	{
		const u32 *e = lines + (y * 8 + 4) * LINE_WORDS;
		sx = ((e[2] & 0xFFFF) + LINE_SX) & 0xFF;
		sy = ((e[2] >> 16) + LINE_SY) & 0xFF;
		m = ((e[0] >> 8) & 31) == LINE_MAP2;
	}
	sy += 4;	//(& 7: 0-3 above, 5-7 below)
	return (((sx + 4) >> 3) & 31) | ((sy >> 3) & 31) << 5 | m << 10 | ((0xA855 >> ((sy & 7) * 2)) & 3) << 11;
}

static inline __attribute__((always_inline)) int window_shows(u32 scroll, u32 win)
{
	return (scroll >> 16 & 0x20) && (win >> 8 & 0xFF) < 144 && (win & 0xFF) < 167;
}

//the window on a cell row's centre line if it begins within it: WX + 1 | map row << 8 | map << 13, 0: none. (No lines: every
//window)
static __attribute__((noinline)) u32 split_cell(int y, u32 scroll, u32 win, const u32 *lines, int wline)
{
	int l = y * 8 + 4, wx, m;
	if (!lines)
	{
		wx = win & 0xFF;
		wline = l - (int)(win >> 8 & 0xFF);
		m = scroll >> 22 & 1;
		if (!window_shows(scroll, win) || wline < 0) return 0;
	}
	else if (FULL(lines))
	{
		const u32 *r = fs_line(l);
		wx = r[0] >> 24;
		m = r[0] >> 6 & 1;
		if (!(r[1] & FS_WIN) || wx < 8) return 0;
	}
	else
	{
		const u32 *e = lines + l * LINE_WORDS;	//BG2 and BG3 are the window's
		wx = (7 - LINE_SX - (int)e[4]) & 0xFF;
		wline = (e[4] >> 16) + LINE_SY + l;
		m = ((e[1] >> 8) & 31) == LINE_MAP2;
		if (e[4] == e[2]) return 0;
	}
	return (wx + 1) | (wline >> 3 & 31) << 8 | m << 13;
}

//Full screen: the lines take the palettes from the row of cells they are on when they are drawn (fullscreen.s fs_sgbrow), not from
//the maps. The cells as they are now (at line 144: a packet does not change them in the middle of a frame), one row in 32 bytes, its
//first cell and its last one more often; and for each row the first line of all the rows next to it that are alike, and how many
//lines << 8. The lines on cells that changed are to be drawn again: the map rows there count as written. lines 0: they all are
extern u32 fs_sgbrun;
//A row's edges for fs_sgbedge. Up to six (nearly always): x + 1 for each, 5 bits. More: bit 31 and the bits as they are
static u32 edge_list(u32 edge)
{
	u32 list = 0, rest = edge;
	int x, n = 0;
	for (x = 1; rest; x++, rest >>= 1)
	{
		if (rest & 1)
		{
			list = list << 5 | x;
			n++;
		}
	}
	return n > 6 ? edge | 0x80000000u : list;
}
void sgb_linecells(const u8 *attr, const u32 *lines)
{
	u8 *const cells = (u8*)ATTR_MAPS;
	u16 *const runs = (u16*)(cells + 19 * 32);
	u32 *const edges = (u32*)(runs + 32);	//where cells side by side have different palettes: edge_list
	u32 *const sprites = (u32*)(cells + 0x390);	//what fs_sprsel has found for them (fullscreen.s fs_sgbdls)
	int x, y, from = 0;
	for (x = 0; x < 40; x++) sprites[x * 5] = 0;
	for (y = 0; y < 18; y++)
	{
		u8 *to = cells + y * 32;
		u32 changed = 0, other = 0, edge = 0;
		for (x = 0; x < 32; x++)
		{
			const u32 v = attr[x < 1 ? 0 : x > 20 ? 19 : x - 1] & 3;
			changed |= to[x] ^ v;
			other |= y ? to[x - 32] ^ v : 1;
			to[x] = v;
			if (x > 1 && x < 21 && to[x - 1] != v) edge |= 1u << (x - 2);	//bit x: cells x and x + 1
		}
		edges[y] = edge_list(edge);
		attr += 20;
		if (other) from = y;
		for (x = from; x <= y; x++) runs[x] = from * 8 | (y + 1 - from) << 11;
		if (changed && lines)
		{
			for (x = 0; x < 8; x += 7)
			{
				const u32 *f = fs_line(y * 8 + x);
				dirty_map_words[(f[0] >> 3 & 1) * 32 + (((f[0] >> 16) + y * 8 + x) >> 3 & 31)] = 0xFF;
				if (f[1] & FS_WIN) memset(dirty_map_words + (f[0] >> 6 & 1) * 32, 0xFF, 32);
			}
		}
	}
	fs_sgbrun = 0;
}

//(Three functions, called one after the other (lcd.s sgb_attr_frame): little stack, the GBA's VBlank interrupt may come on
//top. With a table of the rows' cells there were 16 bytes left.) First: is there something to do?
//Full screen: the key while the copy of the cells is right. The normal display never writes this one. Its rows are written where the
//copy is, and the full screen may be switched on (in the vblank interrupt) in the middle of that: Momotarou Collection 2's title
#define CELLS_COPIED 0x80000000u
int sgb_attr_changed(u32 scroll, u32 win, const u8 *attr, const u32 *lines)
{
	int x, y;
	u32 key = 1;
	if (lines && FULL(lines))
	{
		fs_sgbrun = 0;	//(the caches are for one frame: the window can have moved)
		if (sgb_attr_key != CELLS_COPIED)
		{
			sgb_attr_key = CELLS_COPIED;
			sgb_attr_used = 0;
			for (x = 0; x < 360; x++) sgb_attr_used |= attr[x];
			fs_pktb = ~0u;	//the bitmap's sprites have the cells' palettes: they stayed as they were where the BG did not change
			sgb_linecells(attr, lines);	//(NBA Live 96's logo was grey)
		}
		return 0;
	}
	if (!sgb_attr_used && sgb_attr_key != ~0u)	//palette 0 everywhere, and in the maps
	{
		return 0;
	}
	if (0)
	{
		const u32 *r = fs_lnew + 4 * 2;
		u32 last = 0, now = fs_stamp;
		key = fs_winrec >> 16;
		do
		{
			const u32 *f = r;
			u32 v = r[1];
			if ((v ^ now) >> 12)	//(as fs_line, 18 times a frame)
			{
				f = r + (fs_lreg - fs_lnew);
				v = f[1];
			}
			v = (v & FS_WIN) >> 1 ^ f[0];	//LCDC bit 7 is set, but for a line with the window on
			if (v != last)	//(most rows scroll with the one before)
			{
				last = v;
				y = (r - fs_lnew) >> 4;
				key = key * 33 + (row_cell(y, scroll, lines, 0) | y << 13);
				if (!(v & 0x80) && v >= 0x08000000) key = key * 33 + split_cell(y, scroll, win, lines, 0);
			}
			r += 8 * 2;
		} while (r < fs_lnew + 144 * 2);
	}
	else if (lines)
	{
		const u32 *e = lines + 4 * LINE_WORDS;
		u32 offs = ~e[2], cnt = 0, woffs = 0;
		key = 0;
		for (y = 0; y < 18; y++, e += 8 * LINE_WORDS)
		{
			if (e[2] != offs || e[0] != cnt || e[4] != woffs)
			{
				offs = e[2];
				cnt = e[0];
				woffs = e[4];
				key = key * 33 + (row_cell(y, scroll, lines, 0) | y << 13);
				if (woffs != offs) key = key * 33 + split_cell(y, scroll, win, lines, 0);
			}
		}
	}
	key &= 0x7FFFFFFF;	//never ~0
	if (key == sgb_attr_key)
	{
		return 0;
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
		sgb_attr_applied &= ~0x40;	//the border's cells with their colour 0 are to be made anew
		if (lines && FULL(lines)) fs_pktb = ~0u;	//the bitmap's sprites have the cells' palettes: they stayed as they were
								//where the BG did not change (NBA Live 96's logo was grey)
		if (!sgb_attr_used && (sgb_attr_applied & 1))	//back to palette 0 everywhere: both maps redrawn
		{
			u32 *w = (u32*)ATTR_MAPS;
			for (x = 0; x < 0x800 / 4; x++)
			{
				w[x] &= ~0x07070707;
			}
			memset(dirty_map_words, 0xFF, 64);
			sgb_attr_applied &= ~1;
		}
	}
	sgb_attr_key = key;
	sgb_attr_applied |= sgb_attr_used;	//(it is 0 when the palettes are)
	return sgb_attr_used;
}

static __attribute__((noinline)) int edge_row(const u32 *done, u32 c, int y)	//its offset, or -1: it has a cell's centre
{
	int row = MAP_ROW(c, y);
	return (done[c >> 10 & 1] >> row) & 1 ? -1 : (int)(c & 0x400) + row * 32;
}

//is line l shown with the scroll and the map of line k, without the window?
static __attribute__((noinline)) int goes_on(const u32 *lines, int l, int k)
{
	const u32 *a = lines + l * LINE_WORDS, *b = lines + k * LINE_WORDS;
	if (FULL(lines))
	{
		a = fs_line(l);
		b = fs_line(k);
		return !((a[0] ^ b[0]) & 0x00FFFF08) && !((a[1] | b[1]) & FS_WIN);
	}
	return a[2] == b[2] && a[0] == b[0];
}

//Does the part of the screen on line k go on beyond the edge of its cell row, at line l (step 1: down from there, -1: up), with more
//lines of its next map row than are on this side? (As many: yes)
static __attribute__((noinline)) int more_beyond(const u32 *lines, int l, int k, int step)
{
	int n = 0, sy = FULL(lines) ? fs_line(k)[0] >> 16 : (lines[k * LINE_WORDS + 2] >> 16) + LINE_SY;
	sy &= 7;		//(the line in its map row that a cell row's first one is)
	if (step < 0) sy = 8 - sy;
	if (sy > 4 || (step > 0 && sy > 3)) sy = 0;	//(that is the map row under the cell's centre)
	while (n < 4 && goes_on(lines, l + n * step, k)) n++;
	return n && n >= sy;
}

//Full screen: a line drawn as it starts (FS_SYNC) has the colours of the frame drawn before, and the BG can have moved by
//then: the next two map rows above and below each part of the screen, which are not on it, have the colours of the cell row
//next to them (Kirby's Dream Land 2). done: the rows that are, bits as in sgb_attr_rows. Not marked as written: that would
//count as the game's doing during the lines, and the frame was not drawn (fullscreen.s fs_line144; Gameboy Gallery 2)
static __attribute__((noinline)) void unseen_row(u32 *done, u32 c, int y, const u8 *from)
{
	int row = MAP_ROW(c, y), map = c >> 10 & 1;
	u8 *dirty = dirty_map_words + map * 32 + row, was = *dirty;
	if ((done[map] | done[map + 2]) >> row & 1)
	{
		return;
	}
	*dirty = 0;
	put_row(ATTR_MAPS, (map * 32 + row) * 32, c & 31, from, 20);
	fs_gen += *dirty & 1;
	*dirty = was;
}

static __attribute__((noinline)) void unseen_rows(u32 *done, u32 scroll, const u8 *attr, const u32 *lines)
{
	int y, wline = 0, from = 0;	//(the part's first cell row. A part of one row only is a line effect: none next to it)
	u32 last = 0;
	for (y = 0; y <= 18; y++)
	{
		u32 c = ~last;
		if (y < 18)
		{
			wline = fs_wline(y, wline);
			c = row_cell(y, scroll, lines, wline);
		}
		if (!y || (c ^ last) & 0x7E0)
		{
			if (y - from > 1)
			{
				unseen_row(done, last, y, &CELL(0, y - 1));
				unseen_row(done, last, y + 1, &CELL(0, y - 1));
			}
			from = y;
		}
		else if (y - from == 1)
		{
			unseen_row(done, c, from - 1, &CELL(0, from));
			unseen_row(done, c, from - 2, &CELL(0, from));
		}
		last = c;
	}
}

const u32 *sgb_attr_rows(u32 scroll, u32 win, const u8 *attr, const u32 *lines)	//then the maps. Returns lines
{
	int y, row, wline = 0;
	u32 last = 0, done[4] = { 0, 0, 0, 0 };	//map rows with a cell's centre on them, and those that show at an edge
	//BG: the map entry under each cell's centre, with the scroll and map of the cell row's lines. And the map rows that show
	//only at the edge of a cell row, with no cell's centre on them: at the top and the bottom of the screen, and where a
	//status bar begins (Kirby's Dream Land 2)
	for (y = 0; y <= 18; y++)
	{
		u32 c = ~last;
		if (y < 18)
		{
			if (FULL(lines)) wline = fs_wline(y, wline);
			c = row_cell(y, scroll, lines, wline);
		}
		if (!y || (c ^ last) & 0x7E0)
		{
			//(Or a part goes on for some lines into the next cell row, or begins that early: then its map row there has the
			//colours of that one. SD Hiryuu no Ken Gaiden changes to the next part in lines 32 and 128)
			//(Captain Tsubasa's field begins in line 31, and its first map row ends in line 35: those of the row with more lines)
			int on = y && y < 18 && lines && more_beyond(lines, y * 8, y * 8 - 4, 1), early = y && y < 18 && lines && more_beyond(lines, y * 8 - 1, y * 8 + 4, -1);
			if (y && (on || (last & BELOW)) && (row = edge_row(done, last, y)) >= 0)
			{
				put_row(ATTR_MAPS, row, last & 31, &CELL(0, y - !on), 20);
				done[2 + (row >> 10)] |= 1u << (row >> 5 & 31);
			}
			if (y < 18 && (early || (c & ABOVE)) && (row = edge_row(done, c, y - 1)) >= 0)
			{
				put_row(ATTR_MAPS, row, c & 31, &CELL(0, y - early), 20);
				done[2 + (row >> 10)] |= 1u << (row >> 5 & 31);
			}
		}
		if (y < 18)
		{
			row = MAP_ROW(c, y);
			if (FULL(lines) && (done[c >> 10 & 1] >> row & 1))
			{
				//on the screen further up, too: it has the colours there. Asteroids & Missile Command rolls its title up and
				//down, SCY by the line: with those of the last place the title had them for a frame when it was there again
			}
			else if (!lines && y && (c & BELOW) && window_shows(scroll, win) && (win & 0xFF) < 8 && y == (int)((win >> 8 & 0xFF) + 3) >> 3)
			{
				put_row(ATTR_MAPS, (c & 0x400) + row * 32, c & 31, &CELL(0, y - 1), 20);	//first cell row under a window as wide as the screen
			}
			else
			{
				put_row(ATTR_MAPS, (c & 0x400) + row * 32, c & 31, &CELL(0, y), 20);
			}
			done[c >> 10 & 1] |= 1u << row;
			if (FULL(lines))
			{
				u32 w = split_cell(y, scroll, win, lines, wline);	//(the window's: sgb_attr_window)
				if (w) done[2 + (w >> 13)] |= 1u << (w >> 8 & 31);
			}
		}
		last = c;
	}
	if (FULL(lines))
	{
		unseen_rows(done, scroll, attr, lines);
	}
	return lines;
}

void sgb_attr_window(u32 scroll, u32 win, const u8 *attr, const u32 *lines)	//the window, over the BG where it shows
{
	int y, wline = 0;
	for (y = 0; y < 18; y++)
	{
		u32 w;
		int left, x0;
		if (FULL(lines)) wline = fs_wline(y, wline);
		w = split_cell(y, scroll, win, lines, wline);
		left = (int)(w & 0xFF) - 8;
		x0 = left > 4 ? (left + 3) >> 3 : 0;	//first cell whose centre is in the window
		if (w && x0 < 20)
		{
			put_row(ATTR_MAPS, (w >> 13) * 0x400 + (w >> 8 & 31) * 32, (x0 * 8 + 4 - left) >> 3, &CELL(x0, y), 20 - x0);
		}
	}
}

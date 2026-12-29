//Satoru border (menu: Satoru border): shown around the Game Boy picture when the game has no
//SGB border of its own. Three for each menu design, in borders.bin:
//the GBA shows columns 1-30, rows 4-23 of the 32x28 map, 240 cells without the 20x18 of the game's
//picture, each a tile of its own in one of 4 palettes of 15 colours. No pixel has colour 0: the
//backdrop would show through.
#include "includes.h"

#define AGB_SGB_VRAM 0x0600C200	//equates.h
#define AGB_SGB_MAP 0x0600E800
#define BORDER_PALETTE 0x0600EF80
#define CELLS 240
#define BASE_TILE (0x10 + CELLS)	//all colour 1 of the first palette, the border's darkest one. (The 15 tiles behind it: lcd.s bd_tile)
#define BASE_CELL (0x1000 | BASE_TILE)
#define INNER(x, y) ((x) >= 6 && (x) < 26 && (y) >= 5 && (y) < 23)	//the game's picture: empty, but for bd_look's cells

//borders.bin: 36 offsets (design * 3 + border), then for each: its colours (4 x 15), 2 bits a cell
//for the cell's palette, the tiles (LZ77)
extern const u8 borders_bin[];

extern u8 sgb_attr_applied;	//sgbattr.c: the cells are gone with the border's map
extern u32 bd_state;	//lcd.s bd_look: 0: the colours of a window that were in the map are gone

//into the SGB border's own tiles, map and palette (VRAM: 16/32-bit writes only)
void satoru_border_load(void)
{
	int d = DESIGN_NOW < DESIGN_COUNT ? DESIGN_NOW : 0;
	const u8 *b = borders_bin + ((const u32 *)borders_bin)[d * 3 + BORDER_NOW];
	const u16 *c = (const u16 *)b;
	const u8 *pal = b + 120;
	volatile u32 *t = (u32 *)(AGB_SGB_VRAM + CELLS * 32);
	volatile u16 *m = (u16 *)AGB_SGB_MAP;
	volatile u16 *p = (u16 *)BORDER_PALETTE;
	int i, n = 0, x, y;
	LZ77UnCompVram(b + 180, (u16 *)AGB_SGB_VRAM);
	for (i = 0; i < 8; i++) t[i] = 0x11111111;
	for (y = 0; y < 28; y++)
	{
		for (x = 0; x < 32; x++)
		{
			u32 v = BASE_CELL;
			if (INNER(x, y))
			{
				v = 0;		//the game's picture
			}
			else if (x >= 1 && x < 31 && y >= 4 && y < 24)
			{
				v = (0x10 + n) | ((pal[n >> 2] >> (n & 3) * 2 & 3) + 1) << 12;
				n++;
			}
			*m++ = v;
		}
	}
	bd_state = 0;
	sgb_attr_applied &= 1;
	for (i = 0; i < 64; i++) p[i] = i & 15 ? *c++ : 0;
	g_update_border_palette = 1;
	ui_border_visible |= 2;
	g_satoru_border |= 2;	//shown: the menu switch may take it away again
}

//the menu switch off: the base tile wherever the border has a tile, its colour made black, so the
//picture looks as without a border. The layer stays on until the next reset:
//switching it off while the menu shows left the menu text cut off where the game's picture is
//(ui_border_visible 3 -> 1 while the menu is open)
void satoru_border_clear(void)
{
	int i;
	volatile u16 *m = (u16 *)AGB_SGB_MAP;
	for (i = 0; i < 32 * 28; i++) m[i] = INNER(i & 31, i >> 5) ? 0 : BASE_CELL;
	bd_state = 0;
	sgb_attr_applied &= 1;
	((volatile u16 *)BORDER_PALETTE)[1] = 0;
	g_update_border_palette = 1;
}

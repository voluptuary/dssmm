#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned short u16;
typedef unsigned int u32;
typedef volatile u16 vu16;

#define LAUNCHER_SELECTED_TEXT 0x7FFF
#define RGB(r, g, b) ((r) | ((g) << 5) | ((b) << 10))

static u16 gImage_MENU[168 * 110];
static u16 fake_vram[240 * 160];
#define VideoBuffer fake_vram
static unsigned short launcher_custom_theme_mode = 0;
static char *gl_menu_btn;
static u16 gl_color_selectBG_sd = 0x1234;
static u16 gl_color_body_fill = 0x2222;
static u16 gl_color_body_stripe = 0x3333;

struct clear_call
{
	u32 x;
	u32 y;
	u32 w;
	u32 h;
	u16 color;
	u32 transparent;
};

static struct clear_call clear_calls[4];
static u32 clear_count;
static u32 draw_pic_count;
static char drawn_text[64];
static u32 drawn_x;
static u32 drawn_y;
static u16 drawn_color;
static u32 drawn_count;

static void Clear(u32 x, u32 y, u32 w, u32 h, u16 color, u32 transparent)
{
	if(clear_count < 4)
	{
		clear_calls[clear_count].x = x;
		clear_calls[clear_count].y = y;
		clear_calls[clear_count].w = w;
		clear_calls[clear_count].h = h;
		clear_calls[clear_count].color = color;
		clear_calls[clear_count].transparent = transparent;
	}
	clear_count++;
}

static void DrawPic(u16 *image, u32 x, u32 y, u32 w, u32 h,
	u32 custom, u32 mode, u32 copy)
{
	(void)image;
	(void)custom;
	(void)mode;
	(void)copy;
	if(x == 36 && y == 25 && w == 168 && h == 110)
		draw_pic_count++;
}

static void Launcher_DrawPicClipStride(const u16 *image, int stride,
	int x, int y, int w, int h)
{
	(void)image;
	(void)stride;
	(void)x;
	(void)y;
	(void)w;
	(void)h;
}

static void DrawHZText12(char *text, u32 max_chars, u32 x, u32 y,
	u16 color, u32 opaque)
{
	(void)max_chars;
	(void)opaque;
	snprintf(drawn_text, sizeof(drawn_text), "%s", text);
	drawn_x = x;
	drawn_y = y;
	drawn_color = color;
	drawn_count++;
}

#include "../source/popup_chrome.h"

static void check(int condition, const char *message)
{
	if(!condition)
	{
		fprintf(stderr, "FAIL: %s\n", message);
		exit(1);
	}
}

int main(void)
{
	char hints[] = " (B) No     (A) OK";
	u32 i;
	for(i = 0; i < 168 * 110; i++) gImage_MENU[i] = (u16)(0x1000 + i);
	for(i = 0; i < 240 * 160; i++) fake_vram[i] = 0xDEAD;
	gl_menu_btn = hints;
	Launcher_DrawPopupPanel(36, 25);
	Launcher_DrawNorPopupPanel(36, 25);
	Launcher_DrawPopupButtonHints();
	check(drawn_y == 118, "keep the standard popup footer position");
	Launcher_DrawNorPopupButtonHints();

	/* NOR chrome matches the title boxes: two close one-pixel strokes and
	   alternating one-pixel body lines. */
	check(fake_vram[25 * 240 + 36 + 50] == RGB(0, 0, 0),
		"draw the outer NOR frame");
	check(fake_vram[(25 + 2) * 240 + 36 + 50] == RGB(15, 15, 15),
		"draw the close inner NOR frame");
	check(fake_vram[(25 + 1) * 240 + 36 + 50] == gl_color_body_fill &&
		fake_vram[(25 + 3) * 240 + 36 + 50] == gl_color_body_fill,
		"leave a one-pixel gap around the inner frame");
	check(fake_vram[(25 + 1) * 240 + 36 + 2] == gl_color_body_fill &&
		fake_vram[(25 + 2) * 240 + 36 + 1] == gl_color_body_fill,
		"keep the light gap open at the inner corners");
	check(fake_vram[(25 + 2) * 240 + 36 + 2] == RGB(15, 15, 15) &&
		fake_vram[(25 + 2) * 240 + 36 + 3] == RGB(15, 15, 15) &&
		fake_vram[(25 + 3) * 240 + 36 + 2] == RGB(15, 15, 15) &&
		fake_vram[(25 + 3) * 240 + 36 + 3] != RGB(15, 15, 15),
		"draw one-pixel concentric rectangles without filled corners");
	check(fake_vram[(25 + 51) * 240 + 36] == RGB(0, 0, 0) &&
		fake_vram[(25 + 51) * 240 + 36 + 1] == gl_color_body_fill &&
		fake_vram[(25 + 51) * 240 + 36 + 2] == RGB(15, 15, 15),
		"keep the side strokes thin and closely spaced");
	check(fake_vram[(25 + 4) * 240 + 36 + 50] == gl_color_body_stripe &&
		fake_vram[(25 + 5) * 240 + 36 + 50] == gl_color_body_fill &&
		fake_vram[(25 + 6) * 240 + 36 + 50] == gl_color_body_stripe,
		"draw faint horizontal background rules one pixel thick");

	/* Repainting a former selection restores the fine stripe pattern without
	   touching the frame or its one-pixel gap. */
	for(i = 0; i < 13; i++)
		for(u32 x = 42; x < 198; x++)
			fake_vram[(44 + i) * 240 + x] = gl_color_selectBG_sd;
	Launcher_RestorePopupMenuRow(44, 13);
	for(i = 0; i < 13; i++)
	{
		u16 expected = ((19 + i) & 1) ?
			gl_color_body_fill : gl_color_body_stripe;
		check(fake_vram[(44 + i) * 240 + 42] == expected &&
			fake_vram[(44 + i) * 240 + 197] == expected,
			"restore both ends of a moved NOR menu selection as fine stripes");
	}
	check(fake_vram[44 * 240 + 38] == RGB(15, 15, 15) &&
		fake_vram[44 * 240 + 37] == gl_color_body_fill &&
		fake_vram[44 * 240 + 201] == RGB(15, 15, 15) &&
		fake_vram[44 * 240 + 202] == gl_color_body_fill,
		"menu-row restoration leaves the concentric frame and gap intact");

	/* Format progress restores only the inner panel band before drawing the
	   bar; all four vertical strokes/gaps remain continuous at that height. */
	for(i = 0; i < 8; i++)
		for(u32 x = 39; x <= 200; x++)
			fake_vram[(118 + i) * 240 + x] = 0x7FFF;
	Launcher_RestoreNorPopupPanelRows(93, 8);
	for(i = 0; i < 8; i++)
	{
		check(fake_vram[(118 + i) * 240 + 36] == RGB(0, 0, 0) &&
			fake_vram[(118 + i) * 240 + 38] == RGB(15, 15, 15) &&
			fake_vram[(118 + i) * 240 + 201] == RGB(15, 15, 15) &&
			fake_vram[(118 + i) * 240 + 203] == RGB(0, 0, 0),
			"format progress restoration preserves both frame strokes");
		check(fake_vram[(118 + i) * 240 + 37] == gl_color_body_fill &&
			fake_vram[(118 + i) * 240 + 202] == gl_color_body_fill,
			"format progress restoration preserves frame gaps");
	}

	/* Standard popups keep their existing MENU frame repair. */
	for(i = 0; i < 168; i++) {
		check(fake_vram[25 * 240 + 36 + i] == 0,
			"paint the NOR top border as one black stroke");
		check(fake_vram[(25 + 109) * 240 + 36 + i] == 0,
			"paint the NOR bottom border as one black stroke");
	}
	for(i = 0; i < 110; i++) {
		check(fake_vram[(25 + i) * 240 + 36] == 0,
			"paint the NOR left border as one black stroke");
		check(fake_vram[(25 + i) * 240 + 36 + 167] == 0,
			"paint the NOR right border as one black stroke");
	}
	check(fake_vram[25 * 240 + 36 + 8] == 0,
		"top frame remains continuous through the corner");

	check(draw_pic_count == 1, "standard popup uses the MENU image once");
	check(clear_count == 4, "restore both button-hint backgrounds twice");
	check(clear_calls[0].x == 60 && clear_calls[0].y == 117 &&
		clear_calls[0].w == 55 && clear_calls[0].h == 14,
		"restore the first button background at the popup footer");
	check(clear_calls[1].x == 125 && clear_calls[1].y == 117 &&
		clear_calls[1].w == 55 && clear_calls[1].h == 14,
		"restore the second button background at the popup footer");
	check(clear_calls[0].color == gl_color_selectBG_sd &&
		clear_calls[1].color == gl_color_selectBG_sd &&
		clear_calls[2].color == gl_color_selectBG_sd &&
		clear_calls[3].color == gl_color_selectBG_sd,
		"use the current popup button color");
	check(drawn_count == 2 && strcmp(drawn_text, hints) == 0,
		"draw the selected language's A/B button labels");
	check(drawn_x == 60 && drawn_y == 115 && drawn_color == LAUNCHER_SELECTED_TEXT,
		"draw the NOR button labels above the bottom frame");
	check(clear_calls[2].y == 114 && clear_calls[3].y == 114 &&
		drawn_y == 115,
		"give NOR button labels padding from the popup's bottom frame");

	puts("Popup button hint scenarios passed.");
	return 0;
}

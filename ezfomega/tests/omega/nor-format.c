#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t u8;
#define MAX_NOR 64
#define KEY_A 1
#define KEY_B 2
#define NOR_list 7

typedef struct {
	u8 marker[8];
} FM_NOR_FS;

static FM_NOR_FS pNorFS[MAX_NOR];
static const char gl_formatnor_info1[] = "Format all NOR games?";
static const char gl_formatnor_info2[] = "Formatting...";
static const u16 gl_color_text = 1;
static u16 script[4];
static unsigned script_count;
static unsigned script_index;
static unsigned erases;
static unsigned waits;
static unsigned panels;
static unsigned progress;
static unsigned delays;
static unsigned rendered;

static void delay(u32 ticks) { if(ticks != 500) abort(); delays++; }
static void scanKeys(void) {}
static u16 keysDown(void)
{
	return script_index < script_count ? script[script_index++] : 0;
}
static u16 DrawText12VisibleLength(const char *text) { return (u16)strlen(text); }
static void DrawHZText12(const char *text, u16 count, u16 x, u16 y, u16 color, u16 mode)
{
	(void)x; (void)y; (void)color; (void)mode;
	if(count > strlen(text)) abort();
	rendered++;
}
static void Launcher_PrepareNorWaitPanel(void) { panels++; }
static void NOR_DrawProgress(u32 count) { if(count != 0) abort(); progress++; }
static void VBlankIntrWait(void) { waits++; }
static void Chip_Erase(void) { erases++; }

#include "omega-format.impl.h"

static void check(int condition, const char *message)
{
	if(!condition)
	{
		fprintf(stderr, "FAIL: %s\n", message);
		exit(1);
	}
}

static void seed_catalog(void)
{
	memset(pNorFS, 0x5A, sizeof(pNorFS));
	script_index = 0;
	erases = waits = panels = progress = delays = rendered = 0;
}

int main(void)
{
	seed_catalog();
	script[0] = KEY_B;
	script_count = 1;
	FormatNor();
	check(erases == 0 && panels == 0 && progress == 0,
		"B cancellation does not erase or draw the destructive wait panel");
	check(pNorFS[0].marker[0] == 0x5A && pNorFS[MAX_NOR - 1].marker[7] == 0x5A,
		"B cancellation preserves the NOR catalog");
	check(delays == 1 && rendered == 1,
		"confirmation screen is drawn before reading the cancel key");

	seed_catalog();
	script[0] = KEY_A;
	script_count = 1;
	FormatNor();
	check(erases == 1 && panels == 1 && progress == 1,
		"A confirmation enters the production erase/wait sequence once");
	check(waits == 2 && delays == 1 && rendered == 2,
		"format sequence renders its working message and waits around erase");
	for(unsigned i = 0; i < MAX_NOR; i++)
		for(unsigned j = 0; j < sizeof(pNorFS[i].marker); j++)
			check(pNorFS[i].marker[j] == 0,
				"confirmed format clears every published NOR catalog entry");

	puts("Omega NOR format: cancel is non-destructive; confirmed format waits, "
		"erases and clears the full catalog.");
	return 0;
}

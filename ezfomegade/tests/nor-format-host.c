#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nor_art_path.h"

typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t u8;

typedef struct {
	char marker[4];
} FM_NOR_FS;

typedef struct {
	u32 art_path_slot;
	const char *art_path;
	u8 clear_art_paths;
} NOR_CatalogPersistContext;

#define MAX_NOR 8
#define MAX_path_len 256
#define KEY_A 1
#define KEY_B 2

static FM_NOR_FS pNorFS[MAX_NOR];
static char gl_formatnor_info1[] = "Format all NOR games?";
static char gl_formatnor_info2[] =
	"Formatting, this may take some time. Please wait...";
static const u16 gl_color_text = 1;

static u16 script[4];
static unsigned script_length;
static unsigned script_index;
static unsigned delays, scans, panels, progress_calls, vblanks;
static unsigned chip_erases, persist_calls, persist_callbacks;
static int chip_erase_ok, persist_ok;

static const char *rendered_text[8];
static u16 rendered_length[8], rendered_x[8], rendered_y[8];
static unsigned rendered_calls;

static void reset_case(void)
{
	unsigned i = 0;
	memset(pNorFS, 0x5A, sizeof(pNorFS));
	script_index = 0;
	script_length = 0;
	delays = scans = panels = progress_calls = vblanks = 0;
	chip_erases = persist_calls = persist_callbacks = 0;
	chip_erase_ok = persist_ok = 1;
	rendered_calls = 0;
	for(i = 0; i < 8; i++)
	{
		rendered_text[i] = NULL;
		rendered_length[i] = rendered_x[i] = rendered_y[i] = 0;
	}
}

static void check(int condition, const char *message)
{
	if(!condition)
	{
		fprintf(stderr, "FAIL: %s\n", message);
		exit(1);
	}
}

static void delay(u32 ticks)
{
	if(ticks != 500 || ++delays > 4)
		abort();
}

static void scanKeys(void)
{
	if(++scans > 12)
		abort();
}

static u16 keysDown(void)
{
	return script_index < script_length ? script[script_index++] : 0;
}

static u16 keysHeld(void) { return 0; }
static u16 keysUp(void) { return 0; }
static u16 keysDownRepeat(void) { return 0; }

static u16 DrawText12VisibleLength(const char *text)
{
	return (u16)strlen(text);
}

static void DrawHZText12(const char *text, u16 length, u16 x, u16 y,
	u16 color, u16 direct)
{
	(void)color;
	(void)direct;
	if(rendered_calls >= 8 || length > strlen(text))
		abort();
	rendered_text[rendered_calls] = text;
	rendered_length[rendered_calls] = length;
	rendered_x[rendered_calls] = x;
	rendered_y[rendered_calls] = y;
	rendered_calls++;
}

static void Launcher_PrepareNorWaitPanel(void) { panels++; }

static void NOR_DrawProgress(u32 count)
{
	if(count != 0)
		abort();
	progress_calls++;
}

static void VBlankIntrWait(void) { vblanks++; }

static u8 Chip_Erase(void)
{
	chip_erases++;
	return (u8)chip_erase_ok;
}

static int NOR_PersistCatalog(void *context)
{
	if(!context)
		abort();
	persist_callbacks++;
	return 1;
}

static int NOR_ClearCatalogAndPersist(void *catalog, size_t catalog_size,
	int (*persist)(void *), void *context)
{
	persist_calls++;
	if(!persist_ok)
		return 0;
	memset(catalog, 0, catalog_size);
	return persist(context);
}

#include "nor-format.impl.h"

static void test_progress_helpers(void)
{
	check(NOR_ProgressStepCount(0) == 0,
		"format progress bar starts empty");
	check(NOR_ProgressStepCount(32) == 8,
		"format progress bar fills proportionally");
	check(NOR_ProgressStepCount(64) == 16,
		"format progress bar reaches full width");
	check(NOR_ProgressStepCount(65) == 16,
		"format progress bar caps at full width");
	check(NOR_ShouldReportEraseProgress(0x000FFFFE),
		"report first erase verification progress boundary");
	check(NOR_ShouldReportEraseProgress(0x001FFFFE),
		"report later erase verification progress boundaries");
	check(!NOR_ShouldReportEraseProgress(0x000FFFFC),
		"do not redraw for every verified word");
}

static void test_art_path_records(void)
{
	char art_path[MAX_path_len];
	char deep_path[MAX_path_len];
	char legacy_path[MAX_path_len];
	u32 i;

	for(i = 0; i < sizeof(deep_path) - 2; i++)
		deep_path[i] = (i % 8 == 0) ? '/' : 'D';
	deep_path[sizeof(deep_path) - 2] = '\0';
	NOR_StoreArtPathRecord(art_path, sizeof(art_path), deep_path);
	check(strcmp(NOR_ValidArtPathRecord(art_path, sizeof(art_path)),
		deep_path) == 0, "retain a deeply nested source path");
	memset(legacy_path, 0xFF, sizeof(legacy_path));
	check(strcmp(NOR_ValidArtPathRecord(legacy_path, sizeof(legacy_path)),
		"") == 0, "treat erased metadata as no saved artwork path");
	memset(legacy_path, 'X', sizeof(legacy_path));
	check(strcmp(NOR_ValidArtPathRecord(legacy_path, sizeof(legacy_path)),
		"") == 0, "reject a corrupt path record without a terminator");
}

static void test_cancel(void)
{
	unsigned i;

	reset_case();
	script[0] = KEY_B;
	script_length = 1;
	check(FormatNor() == 0, "B cancels format and returns to the menu");
	check(delays == 1 && scans >= 1 && rendered_calls == 1,
		"confirmation is drawn before reading the cancel key");
	check(rendered_y[0] == 74,
		"confirmation text is vertically centered in the popup");
	check(rendered_x[0] == (240 - strlen(gl_formatnor_info1) * 6) / 2,
		"confirmation text is horizontally centered in the popup");
	check(chip_erases == 0 && panels == 0 && progress_calls == 0 &&
		persist_calls == 0,
		"cancel does not erase, draw the wait panel, or clear the catalog");
	for(i = 0; i < sizeof(pNorFS) / sizeof(pNorFS[0]); i++)
		check(pNorFS[i].marker[0] == 0x5A,
			"cancel preserves the published NOR catalog");
}

static void test_confirm_english_split(void)
{
	unsigned i;

	reset_case();
	script[0] = KEY_A;
	script_length = 1;
	check(FormatNor() == 1, "A confirms format and returns success");
	check(delays == 1 && panels == 1 && progress_calls == 1 && vblanks == 1,
		"confirm prepares the wait panel, draws progress and waits a VBlank");
	check(rendered_calls == 4,
		"English status text is rendered as three centered lines");
	check(strcmp(rendered_text[1], "Formatting, this may") == 0 &&
		rendered_x[1] == 57 && rendered_y[1] == 46,
		"first status line is centered inside the panel");
	check(strcmp(rendered_text[2], "take some time.") == 0 &&
		rendered_x[2] == 75 && rendered_y[2] == 60,
		"second status line is centered inside the panel");
	check(strcmp(rendered_text[3], "Please wait...") == 0 &&
		rendered_x[3] == 78 && rendered_y[3] == 74,
		"third status line is centered inside the panel");
	check(chip_erases == 1 && persist_calls == 1 && persist_callbacks == 1,
		"confirmed format erases once and persists the cleared catalog");
	for(i = 0; i < sizeof(pNorFS) / sizeof(pNorFS[0]); i++)
		check(pNorFS[i].marker[0] == 0,
			"confirmed format clears every catalog entry");
}

static void test_confirm_generic_message(void)
{
	size_t length;

	reset_case();
	strcpy(gl_formatnor_info2, "Formatting...");
	script[0] = KEY_A;
	script_length = 1;
	check(FormatNor() == 1, "generic localized format message succeeds");
	length = strlen(gl_formatnor_info2);
	check(rendered_calls == 2,
		"generic status message is rendered without splitting");
	check(rendered_length[1] == length &&
		rendered_x[1] == (240 - length * 6) / 2 && rendered_y[1] == 82,
		"generic status message stays centered on its line");
}

static void test_failures(void)
{
	reset_case();
	script[0] = KEY_A;
	script_length = 1;
	chip_erase_ok = 0;
	check(FormatNor() == 2, "chip erase failure is reported");
	check(chip_erases == 1 && persist_calls == 0,
		"chip erase failure does not clear or persist the catalog");

	reset_case();
	script[0] = KEY_A;
	script_length = 1;
	persist_ok = 0;
	check(FormatNor() == 3, "catalog persistence failure is reported");
	check(chip_erases == 1 && persist_calls == 1 && persist_callbacks == 0,
		"persistence failure stops before committing the catalog");
}

int main(void)
{
	test_progress_helpers();
	test_art_path_records();
	test_cancel();
	test_confirm_english_split();
	test_confirm_generic_message();
	test_failures();
	puts("NOR format progress, confirmation, failure returns, cancellation and "
		"catalog clearing scenarios passed.");
	return 0;
}

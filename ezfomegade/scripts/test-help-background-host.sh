#!/usr/bin/env bash
set -euo pipefail
repo_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
kernel="$repo_root/source/ezkernelnew.c"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
awk '/^static (int Launcher_HelpLineShouldCenter|const char \*Launcher_LayoutHelpLine|void Launcher_DrawHelpTextPage|const char \*const launcher_info_lines)/ { copy = 1 }
     copy { print }
     copy && /^}/ { copy = 0 }' "$kernel" > "$tmp/help-under-test.h"
"${HOST_CC:-cc}" -std=c11 -Wall -Wextra -Werror -I "$tmp" -x c -o "$tmp/test" - <<'C'
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define HELP 1
#define DSSMM_BUILD_TEXT "42"
#define RGB(r,g,b) ((r)|((g)<<5)|((b)<<10))
typedef unsigned long u32;
typedef uint16_t u16;
typedef char TCHAR;
static const u16 fixture_bg[2];
#define gImage_SD_LIST fixture_bg
static int launcher_dark_mode;

static unsigned frames, links, prompt, build;
static const unsigned gl_color_text = 123;

static void Launcher_DrawThemeBGFull(const u16 *bg) { assert(bg == fixture_bg); }
static void Launcher_ClearListBodyBackground(void) {}
static void Launcher_DrawTopbarName(u32 page) { assert(page == HELP); }
static void Launcher_DrawTopbarTitle(u32 page, const char *title) { assert(page == HELP && *title); }
static void Launcher_DrawHelpPageNumber(u32 page, u32 total) { assert(page < total); }
static const char *Launcher_MotionText(int item) { (void)item; return "Motion"; }
static int DrawText12VisibleLength(char *text) { return strlen(text); }
static void Launcher_DrawPopupRect(unsigned x, unsigned y, unsigned w, unsigned h, u16 ink)
{
    assert(y == x + 15 && w + 2 * x == 240 && y + h <= 155 && ink == 0);
    ++frames;
}
static void DrawHZText12(char *text, unsigned count, unsigned x, unsigned y,
                         unsigned color, int direct)
{
    assert(count == 0 && color == gl_color_text && direct == 1);
    if(!strcmp(text, "For more info visit:"))
    {
        assert(y == 122 && 2 * x + 6 * strlen(text) == 240);
        ++prompt;
    }
    if(!strcmp(text, "github.com/voluptuary/dssmm"))
    {
        assert(y == 136 && 2 * x + 6 * strlen(text) == 240);
        ++links;
    }
    if(!strcmp(text, "DSSMM Build 42"))
        ++build;
}

#include "help-under-test.h"

int main(void)
{
    Launcher_DrawHelpTextPage("Info", launcher_info_lines, 9, 0);
    assert(frames == 2 && links == 1 && prompt == 1 && build == 1);
    const char *wide[] = {"0123456789012345678901234567890123456789"};
    Launcher_DrawHelpTextPage("Help", wide, 1, 0);
    assert(frames == 2);
    puts("Info link and build number are centered; Help frames require padding.");
    return 0;
}
C
"$tmp/test"

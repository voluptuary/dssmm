#!/usr/bin/env bash
set -euo pipefail
repo_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
kernel="$repo_root/source/ezkernelnew.c"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
awk '/^static (int Launcher_HelpLineShouldCenter|const char \*Launcher_LayoutHelpLine|void Launcher_DrawHelpTextPage|void Launcher_DrawInfo)/ { copy = 1 }
     copy { print }
     copy && /^}/ { copy = 0 }' "$kernel" > "$tmp/help-under-test.h"
"${HOST_CC:-cc}" -std=c11 -Wall -Wextra -Werror -I "$tmp" -I "$repo_root/source" -x c -o "$tmp/test" - <<'C'
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "info_logo.h"
#include "launcher_version.h"

#define HELP 1
#define DSSMM_BUILD_TEXT "42"
#define RGB(r,g,b) ((r)|((g)<<5)|((b)<<10))
typedef unsigned long u32;
typedef uint16_t u16;
typedef uint8_t u8;
typedef char TCHAR;
static u16 VideoBuffer[240 * 160];
static const u16 fixture_bg[2];
#define gImage_SD_LIST fixture_bg
static int launcher_dark_mode;

static unsigned frames, row;
static int check_info;
static const unsigned gl_color_text = 123;

static void Launcher_DrawThemeBGFull(const u16 *bg) { assert(bg == fixture_bg); }
static void Launcher_ClearListBodyBackground(void) { memset(VideoBuffer, 0x55, sizeof(VideoBuffer)); }
static void Launcher_DrawTopbarName(u32 page) { assert(page == HELP); }
static void Launcher_DrawTopbarTitle(u32 page, const char *title) { assert(page == HELP && *title); }
static void Launcher_DrawHelpPageNumber(u32 page, u32 total) { assert(page < total); }
static const char *Launcher_MotionText(int item) { (void)item; return "Motion"; }
static int DrawText12VisibleLength(char *text) { return strlen(text); }
static void Launcher_DrawPopupRect(unsigned x, unsigned y, unsigned w, unsigned h, u16 ink)
{
    assert(y == x + 15 && w + 2 * x == 240 && y + h <= 155);
    assert(ink == (launcher_dark_mode ? RGB(15, 15, 15) : 0));
    ++frames;
}
static void DrawHZText12(char *text, unsigned count, unsigned x, unsigned y,
                         unsigned color, int direct)
{
    assert(count == 0 && color == gl_color_text && direct == 1);
    if(!check_info)
        return;
    static const char *const expected[] = {
        "DSSMM " LAUNCHER_VERSION_TEXT " Build 42", "OMEGA DE Rev. A/B",
        "For more info visit:", "github.com/voluptuary/dssmm",
    };
    static const unsigned positions[] = {70, 96, 122, 136};
    assert(row < 4 && !strcmp(text, expected[row]));
    assert(y == positions[row++] && 2 * x + 6 * strlen(text) == 240);
}

#include "help-under-test.h"

int main(void)
{
    check_info = 1;
    for(launcher_dark_mode = 0; launcher_dark_mode < 2; ++launcher_dark_mode)
    {
        frames = row = 0;
        Launcher_DrawInfo();
        assert(frames == 2 && row == 4);
        const u16 outline = launcher_dark_mode ? 0x7fff : 0x0000;
        const u16 logo = launcher_dark_mode ? 0x0000 : 0x7fff;
        assert(VideoBuffer[34 * 240 + 56] == logo);
        assert(VideoBuffer[57 * 240 + 183] == logo);
        assert(VideoBuffer[33 * 240 + 55] == outline);
        assert(VideoBuffer[33 * 240 + 184] == outline);
        assert(VideoBuffer[58 * 240 + 55] == outline);
        assert(VideoBuffer[58 * 240 + 184] == outline);
        assert(VideoBuffer[34 * 240 + 55] == outline);
        assert(VideoBuffer[57 * 240 + 184] == outline);
        assert(VideoBuffer[34 * 240 + 54] == 0x5555);
        assert(VideoBuffer[33 * 240 + 54] == 0x5555);
        assert(VideoBuffer[33 * 240 + 185] == 0x5555);
        assert(VideoBuffer[59 * 240 + 184] == 0x5555);
    }
    check_info = 0;
    launcher_dark_mode = 0;
    const char *wide[] = {"0123456789012345678901234567890123456789"};
    Launcher_DrawHelpTextPage("Help", wide, 1, 0);
    assert(frames == 2);
    puts("Info logo, version, board and link align in both themes; Help frames require padding.");
    return 0;
}
C
"$tmp/test"

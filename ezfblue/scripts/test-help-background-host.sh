#!/usr/bin/env bash
set -euo pipefail
repo_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
kernel="$repo_root/targets/blue/source/ezbluekernel.c"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
awk '/^static void Launcher_DrawInfo\(void\)/ { copy = 1 }
     copy { print }
     copy && /^}/ { exit }' "$kernel" > "$tmp/info-page.h"
"${HOST_CC:-cc}" -std=c11 -Wall -Wextra -Werror -I "$tmp" -I "$repo_root/targets/blue/source" -x c -o "$tmp/test" - <<'C'
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "info_logo.h"
#include "launcher_version.h"

#define HELP 1
#define RGB(r,g,b) ((r)|((g)<<5)|((b)<<10))
typedef uint8_t u8;
typedef uint16_t u16;

static unsigned row;
static int launcher_dark_mode;
static const unsigned gl_color_text = 123;
static const u16 gImage_SD_LIST[1];
static u16 VideoBuffer[240 * 160];

static void Launcher_DrawThemeBGFull(const u16 *bg) { assert(bg == gImage_SD_LIST); }
static void Launcher_ClearListBodyBackground(void) { memset(VideoBuffer, 0x55, sizeof(VideoBuffer)); }
static void Launcher_DrawTopbarName(unsigned page) { assert(page == HELP); }
static void Launcher_DrawTopbarTitle(unsigned page, const char *title)
{
    assert(page == HELP && strcmp(title, "Info") == 0);
}
static void Launcher_DrawHelpClock(unsigned force) { assert(force == 1); }
static void Launcher_DrawPopupRect(unsigned x, unsigned y, unsigned w, unsigned h, u16 ink)
{
    assert(y == x + 15 && w + 2 * x == 240 && y + h <= 155);
    assert(ink == (launcher_dark_mode ? RGB(15, 15, 15) : 0));
}
static void DrawHZText12(char *text, unsigned count, unsigned x, unsigned y,
                         unsigned color, int direct)
{
    assert(count == 0 && color == gl_color_text && direct == 1);
    static const char *const expected[] = {
        "DSSMM " LAUNCHER_VERSION_TEXT, "OMEGA DE BLUE",
        "For more info visit:", "github.com/voluptuary/dssmm",
    };
    static const unsigned positions[] = {70, 96, 122, 136};
    assert(row < 4 && !strcmp(text, expected[row]));
    assert(y == positions[row++] && 2 * x + 6 * strlen(text) == 240);
}

#include "info-page.h"

int main(void)
{
    for(launcher_dark_mode = 0; launcher_dark_mode < 2; ++launcher_dark_mode)
    {
        row = 0;
        Launcher_DrawInfo();
        assert(row == 4);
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
    puts("Info logo, version, board and link align in both themes.");
    return 0;
}
C
"$tmp/test"

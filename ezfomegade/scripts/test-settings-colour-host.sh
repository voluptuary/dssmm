#!/usr/bin/env bash
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
awk '/^static (void Launcher_CycleTheme\(int|u32 Launcher_SettingsRefreshColour\()/ { copy = 1 }
     copy { print }
     copy && /^}/ { copy = 0 }' "$root/source/ezkernelnew.c" |
    sed 's/(volatile u16\*)0x06000000/fixture_screen/' > "$tmp/colour.h"
"${HOST_CC:-cc}" -std=c11 -Wall -Wextra -Werror -I "$root/source" -I "$tmp" \
    -x c -o "$tmp/test" - <<'C'
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

typedef uint16_t u16;
typedef uint32_t u32;
#define LAUNCHER_THEME_COUNT 16
#define LAUNCHER_TOP_BAR_HEIGHT 19
static u16 launcher_theme_index, launcher_custom_theme_mode;
static u16 gl_color_text, gl_color_topbar_text;
static int launcher_current_topbar;
static u16 fixture_screen[240 * 160];
static void Launcher_SetThemeIndex(u16 index) { launcher_theme_index = index; }
#include "launcher_topbar_strips.h"
#include "colour.h"

int main(void)
{
    gl_color_topbar_text = 0x7fff;
    for(unsigned i = 0; i < LAUNCHER_THEME_COUNT; ++i)
    {
        for(unsigned y = 0; y < 19; ++y)
            for(unsigned x = 0; x < 240; ++x)
                fixture_screen[y * 240 + x] = x == 120 && y < 18 ?
                    gl_color_topbar_text : launcher_topbar_rows[i][y][x & 1];

        Launcher_CycleTheme(1);
        unsigned next = (i + 1) % LAUNCHER_THEME_COUNT;
        assert(launcher_theme_index == next);
        assert(!Launcher_SettingsRefreshColour(i, gl_color_text, gl_color_topbar_text));
        assert(launcher_current_topbar == (int)next);
        for(unsigned y = 0; y < 19; ++y)
            for(unsigned x = 0; x < 240; ++x)
                assert(fixture_screen[y * 240 + x] == (x == 120 && y < 18 ?
                    gl_color_topbar_text : launcher_topbar_rows[next][y][x & 1]));
    }
    Launcher_CycleTheme(-1);
    assert(launcher_theme_index == LAUNCHER_THEME_COUNT - 1);
    assert(Launcher_SettingsRefreshColour(-1, gl_color_text, gl_color_topbar_text));
    puts("Color changes preserve glyphs and wrap in both directions.");
    return 0;
}
C
"$tmp/test"

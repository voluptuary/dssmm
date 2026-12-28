#!/usr/bin/env bash
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
awk '/^static (void Launcher_CycleColour\(|void Launcher_LoadTheme\(|u16 Launcher_FindThemeByName\(|u32 Launcher_SettingsRefreshColour\()/ { copy = 1 }
     copy { print }
     copy && /^}/ { copy = 0 }' "$root/source/ezkernelnew.c" |
    sed 's/(volatile u16\*)0x06000000/fixture_screen/' > "$tmp/colour.h"
"${HOST_CC:-cc}" -std=c11 -Wall -Wextra -Werror -I "$root/source" -I "$tmp" \
    -x c -o "$tmp/test" - <<'C'
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

typedef uint16_t u16;
typedef uint32_t u32;
#define LAUNCHER_THEME_COUNT 16
#define LAUNCHER_COLOUR_DARK 16
#define LAUNCHER_COLOUR_LIGHT 17
#define LAUNCHER_COLOUR_COUNT 18
#define LAUNCHER_TOP_BAR_HEIGHT 19
static u16 launcher_theme_index, launcher_topbar_colour, launcher_custom_theme_mode;
static unsigned launcher_auto_theme, launcher_dark_mode, launcher_settings_migration_pending;
static u16 gl_color_text, gl_color_topbar_text;
static int launcher_current_topbar;
static u16 fixture_screen[240 * 160];
static void Launcher_ApplyThemeColours(void)
{
    gl_color_topbar_text = launcher_topbar_colour == LAUNCHER_COLOUR_LIGHT ? 0 : 0x7fff;
}
static const struct { const char *name; } launcher_themes[LAUNCHER_THEME_COUNT] = {
    {"Pale Blue"}, {"Light Blue"}, {"Blue"}, {"Dark Blue"}, {"Green"}, {"Pale Green"},
    {"Bright Green"}, {"Lime"}, {"Yellow"}, {"Red"}, {"Orange"}, {"Brown"},
    {"Pink"}, {"Pale Pink"}, {"Magenta"}, {"Purple"},
};
static const char *legacy, *topbar, *accent;
static unsigned Launcher_SettingsReadValue(const char *key, char *out, unsigned size)
{
    const char *value = NULL;
    if(!strcmp(key, "Colour")) value = legacy;
    if(!strcmp(key, "Top bar color")) value = topbar;
    if(!strcmp(key, "Accent color")) value = accent;
    if(!value) return 0;
    snprintf(out, size, "%s", value);
    return 1;
}
static int Launcher_IsThemeModeName(const char *name) { return !strcmp(name, "Dark"); }
static void Launcher_SetThemeModeName(const char *name) { launcher_dark_mode = !strcmp(name, "Dark"); }
typedef int FIL;
#define THEME_FILE "theme.txt"
#define FR_OK 0
#define FA_READ 1
static int f_open(FIL *f, const char *path, int flags) { (void)f; (void)path; (void)flags; return 1; }
static char *f_gets(char *out, int size, FIL *f) { (void)out; (void)size; (void)f; return NULL; }
static void f_close(FIL *f) { (void)f; }
static void Trim(char *text) { (void)text; }
#include "launcher_topbar_strips.h"
#include "colour.h"

int main(void)
{
    gl_color_topbar_text = 0x7fff;
    for(unsigned i = 0; i < LAUNCHER_COLOUR_COUNT; ++i)
    {
        for(unsigned y = 0; y < 19; ++y)
            for(unsigned x = 0; x < 240; ++x)
                fixture_screen[y * 240 + x] = x == 120 && y < 18 ?
                    gl_color_topbar_text : launcher_topbar_rows[i][y][x & 1];

        u16 old_text = gl_color_topbar_text;
        Launcher_CycleColour(&launcher_topbar_colour, 1);
        unsigned next = (i + 1) % LAUNCHER_COLOUR_COUNT;
        assert(launcher_topbar_colour == next && launcher_theme_index == 0);
        assert(!Launcher_SettingsRefreshColour(i, gl_color_text, old_text));
        assert(launcher_current_topbar == (int)next);
        for(unsigned y = 0; y < 19; ++y)
            for(unsigned x = 0; x < 240; ++x)
                assert(fixture_screen[y * 240 + x] == (x == 120 && y < 18 ?
                    gl_color_topbar_text : launcher_topbar_rows[next][y][x & 1]));
    }
    Launcher_CycleColour(&launcher_theme_index, -1);
    assert(launcher_theme_index == LAUNCHER_COLOUR_LIGHT && launcher_topbar_colour == 0);
    Launcher_CycleColour(&launcher_theme_index, 1);
    assert(launcher_theme_index == 0);
    assert(Launcher_SettingsRefreshColour(-1, gl_color_text, gl_color_topbar_text));

    legacy = "Purple";
    Launcher_LoadTheme();
    assert(launcher_theme_index == 15 && launcher_topbar_colour == 15);
    topbar = "Light";
    Launcher_LoadTheme();
    assert(launcher_theme_index == 15 && launcher_topbar_colour == LAUNCHER_COLOUR_LIGHT);
    accent = "Dark";
    Launcher_LoadTheme();
    assert(launcher_theme_index == LAUNCHER_COLOUR_DARK &&
           launcher_topbar_colour == LAUNCHER_COLOUR_LIGHT);
    puts("Color preferences migrate independently; top bar preserves glyphs and wraps.");
    return 0;
}
C
"$tmp/test"

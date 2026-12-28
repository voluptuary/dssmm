#!/usr/bin/env bash
set -euo pipefail
repo_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
kernel="$repo_root/source/ezkernelnew.c"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
awk '/^static void Launcher_DrawHelpOnline\(void\)/ { copy = 1 }
     copy { print }
     copy && /^}/ { exit }' "$kernel" > "$tmp/online-help.h"
"${HOST_CC:-cc}" -std=c11 -Wall -Wextra -Werror -I "$tmp" -x c -o "$tmp/test" - <<'C'
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define HELP 1
#define DSTEXT_HELP_TITLE "Help"

static unsigned step;
static const unsigned gl_color_text = 123;

static void Launcher_DrawNorGridBackground(void) { assert(step++ == 0); }
static void Launcher_DrawTopbarName(unsigned page) { assert(step++ == 1 && page == HELP); }
static void Launcher_DrawTopbarTitle(unsigned page, const char *title)
{
    assert(step++ == 2 && page == HELP && strcmp(title, "Help") == 0);
}
static void Launcher_DrawHelpClock(unsigned force) { assert(step++ == 3 && force == 1); }
static void Launcher_DrawPopupPanel(unsigned x, unsigned y)
{
    assert(step++ == 4 && x == 36 && y == 25);
}
static void DrawHZText12(char *text, unsigned count, unsigned x, unsigned y,
                         unsigned color, int direct)
{
    assert(count == 0 && color == gl_color_text && direct == 1);
    unsigned width = 6 * strlen(text);
    assert(x >= 39 && x + width <= 201 && 2 * x + width == 240);
    if(step++ == 5)
        assert(strcmp(text, "For help visit:") == 0 && y == 62);
    else
        assert(strcmp(text, "github.com/voluptuary/dssmm") == 0 && y == 82);
}

#include "online-help.h"

int main(void)
{
    Launcher_DrawHelpOnline();
    assert(step == 7);
    puts("Online Help: NOR grid and popup with centered repository address.");
    return 0;
}
C
"$tmp/test"

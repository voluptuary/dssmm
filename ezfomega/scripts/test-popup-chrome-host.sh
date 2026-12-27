#!/usr/bin/env bash
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
source_dir="$root/source"
if [[ ! -f "$source_dir/popup_chrome.h" ]]; then
    source_dir="$root/targets/blue/source"
fi
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
"${HOST_CC:-cc}" -std=c11 -Wall -Wextra -Werror -I "$source_dir" -x c -o "$tmp/test" - <<'C'
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

typedef uint32_t u32;
typedef uint16_t u16;
typedef volatile uint16_t vu16;
#define RGB(r, g, b) ((r) | ((g) << 5) | ((b) << 10))
#define LAUNCHER_CUSTOM_THEME_ENABLED 0

static u16 VideoBuffer[240 * 160];
static u16 gl_color_body_fill, gl_color_body_stripe;
static u16 gl_color_selectBG_sd, LAUNCHER_SELECTED_TEXT;
static char gl_menu_btn[] = "A/B";

static void Clear(u32 x, u32 y, u32 w, u32 h, u16 value, int page)
{
    assert(page == 1);
    for(u32 row = y; row < y + h; ++row)
        for(u32 col = x; col < x + w; ++col)
            VideoBuffer[row * 240 + col] = value;
}

static void DrawHZText12(char *text, u32 count, u32 x, u32 y, u16 color, int page)
{
    (void)text; (void)count; (void)x; (void)y; (void)color; (void)page;
}

#include "popup_chrome.h"

static void check_panel(void)
{
    for(u32 y = 0; y < 160; ++y)
        for(u32 x = 0; x < 240; ++x)
        {
            int margin_x = x < 120 ? (int)x - 36 : 203 - (int)x;
            int margin_y = y < 80 ? (int)y - 25 : 134 - (int)y;
            int edge = margin_x < margin_y ? margin_x : margin_y;
            u16 expected = 0x1234;
            if(edge >= 0)
                expected = edge == 0 || edge == 2 ? 0 :
                    edge == 1 || ((y - 25) & 1) ? gl_color_body_fill : gl_color_body_stripe;
            assert(VideoBuffer[y * 240 + x] == expected);
        }
}

int main(void)
{
    for(int dark = 0; dark <= 1; ++dark)
    {
        gl_color_body_fill = dark ? RGB(4, 4, 4) : RGB(31, 31, 31);
        gl_color_body_stripe = dark ? RGB(2, 2, 2) : RGB(28, 28, 28);
        Clear(0, 0, 240, 160, 0x1234, 1);
        Launcher_DrawPopupPanel(36, 25);
        check_panel();

        Clear(42, 30, 156, 13, 0x1234, 1);
        Launcher_RestorePopupMenuRow(30, 13);
        Clear(39, 80, 162, 13, 0x1234, 1);
        Launcher_RestoreNorPopupPanelRows(55, 13);
        Clear(48, 52, 144, 12, 0x1234, 1);
        Launcher_DrawPopupContentBand(36, 25, 27, 12, 144, 12);
        check_panel();
    }
    Launcher_DrawPopupButtonHints();
    Launcher_DrawNorPopupButtonHints();
    puts("Popup chrome: two thin black frames, one-pixel stripes, and matching row restores.");
    return 0;
}
C
"$tmp/test"

#!/usr/bin/env bash
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
"${HOST_CC:-cc}" -std=gnu11 -Wall -Wextra -Werror -I "$root/source" -I "$root/images" \
    -x c -o "$tmp/test" - <<'C'
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
typedef uint16_t u16;
typedef uint8_t u8;
#define RGB(r, g, b) ((r) | ((g) << 5) | ((b) << 10))
#include "list_background.h"
#include "blank/SD_LIST.h"
#include "dark/SD_LIST.h"

int main(void)
{
    for(unsigned dark = 0; dark <= 1; ++dark)
    {
        const u16 *base = dark ? launcher_list_dark[0] : launcher_list_light[0];
        const unsigned char *old = dark ? gImage_SD_LIST_DARK : gImage_SD_LIST_BLANK;
        assert(Launcher_IsStripedListBG(base));
        for(unsigned y = 0; y < 160; ++y)
        {
            const u16 *row = Launcher_BackgroundRow(base, y);
            for(unsigned x = 0; x < 240; ++x)
            {
                const unsigned char *pixel = old + (y * 240 + x) * 2;
                assert(row[x] == (pixel[0] | (pixel[1] << 8)));
            }
        }
    }
    puts("List Light/Dark stripes match the original background at every pixel.");
    return 0;
}
C
"$tmp/test"

#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
python3 - "$root/source/ezkernelnew.c" "$work/clean.h" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text(encoding="latin1")
parts = []
for signature in ("static void AirCleanDisplayName(", "static const char *Air_DisplayName("):
    start = source.index(signature)
    end = source.index("\n}\n", start) + 3
    parts.append(source[start:end])
Path(sys.argv[2]).write_text("\n".join(parts), encoding="ascii")
PY
cat > "$work/test.c" <<'EOF'
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int air_clean_list;

#include "clean.h"

static void expect(const char *src, const char *want)
{
    char dst[128];
    AirCleanDisplayName(src, dst, sizeof(dst));
    if(strcmp(dst, want) != 0)
    {
        fprintf(stderr, "clean(%s) = '%s', want '%s'\n", src, dst, want);
        assert(0);
    }
}

int main(void)
{
    char small[8];
    expect("Moonlit Trail (USA).gba", "Moonlit Trail");
    expect("Game [EUR] (En).gba", "Game");
    expect("NoExtension", "NoExtension");
    expect("(Only).gba", "(Only)");
    expect("A  B (x) [y].nes", "A  B");
    expect("Z Mirrored Game Artwork.gba", "Z Mirrored Game Artwork");
    AirCleanDisplayName("LongGameName (USA).gba", small, sizeof(small));
    assert(strcmp(small, "LongGam") == 0);
    AirCleanDisplayName(NULL, small, sizeof(small));
    assert(small[0] == '\0');
    {
        char display[128];
        const char *name = "Game (USA).gba";
        const char *folder = "Folder (USA)";
        air_clean_list = 0;
        assert(Air_DisplayName(name, display, sizeof(display), 0) == name);
        air_clean_list = 1;
        assert(Air_DisplayName(name, display, sizeof(display), 0) == display);
        assert(strcmp(display, "Game") == 0);
        assert(Air_DisplayName(folder, display, sizeof(display), 1) == folder);
    }
    return 0;
}
EOF
gcc -Wall -Wextra -Werror -I "$work" "$work/test.c" -o "$work/test"
"$work/test"
printf 'Launcher clean-name expectations passed.\n'

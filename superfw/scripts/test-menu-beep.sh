#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
python3 - "$root/src/menu.c" "$tmp/test.c" <<'PY'
from pathlib import Path
import sys
source = Path(sys.argv[1]).read_text()
a = source.index('static void menu_beep(')
b = source.index('\n}', a) + 2
body = source[a:b]
for off, idx in (('04000060','0x30'), ('04000062','0x31'), ('04000064','0x32'),
                 ('04000080','0x40'), ('04000084','0x42'), ('04000088','0x44')):
    body = body.replace('0x' + off, '(uintptr_t)(io16+' + idx + ')')
Path(sys.argv[2]).write_text('''#include <stdint.h>
#include <assert.h>
#include <string.h>
static uint16_t io16[128];
''' + body + '''
int main(void) {
 for(unsigned i=0;i<128;++i)io16[i]=0xBEEF;
 menu_beep(1849,54); /* move blip */
 assert(io16[0x30]==0);              /* sweep off */
 assert(io16[0x31]==(0xF000|54|0x80)); /* full constant envelope, 50% duty, length 54 */
 assert(io16[0x32]==(0x8000|1849));  /* trigger + frequency */
 assert(io16[0x40]==0x1177);         /* PSG 7/7, ch1 to both outputs */
 assert(io16[0x42]==0x0080);         /* master sound on */
 assert(io16[0x44]==0x0200);         /* sound bias */
 assert(io16[0x33]==0xBEEF && io16[0x41]==0xBEEF); /* neighbours untouched */
 menu_beep(1916,46); /* accept blip */
 assert(io16[0x31]==(0xF000|46|0x80) && io16[0x32]==(0x8000|1916));
 puts("stub");
 return 0;
}
'''.replace('puts("stub");',''))
PY
gcc -O2 -D__GBA__ -Wall -Wextra -Werror -fsanitize=address,undefined -fno-pie -no-pie "$tmp/test.c" -o "$tmp/test"
"$tmp/test"
printf 'Menu beep writes GBATEK PSG1/master/bias registers with a full constant envelope.\n'

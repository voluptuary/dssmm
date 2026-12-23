#!/usr/bin/env bash
# Mock a complete NOR write for several ROM sizes and check the popup
# contract: bounded bar, no percentage text, no panel-row restores, and the
# game art is loaded with the ROM handle closed and drawn before progress.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
python3 - "$root/source/NORflash_OP.c" "$tmp/test.c" <<'PY'
from pathlib import Path
import re, sys
source = Path(sys.argv[1]).read_text()
def function(signature):
    start = source.index(signature)
    end = source.index('\n}', start) + 2
    return source[start:end]
defines = '\n'.join(line for line in source.splitlines()
                    if re.match(r'#define NOR_PROGRESS_[XYWH]\b', line))
Path(sys.argv[2]).write_text(defines + '\n' + r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "nor_write_result.h"
#include "nor_catalog_transaction.h"

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
typedef char TCHAR;
typedef unsigned UINT;
#define FA_READ 1
#define FR_OK 0
#define MAX_NOR 0x40
#define MAX_path_len 256
#define NOR_BLOCK_SIZE 0x20000u
#define NOR_CAPACITY_BYTES 0x4000000u

typedef struct { u32 pos; } FIL;
typedef struct {
  char filename[256];
  u32 filesize;
  u16 have_patch, have_RTS, is_64MBrom;
  u8 savemode;
  u32 rompage;
  char gamename[32];
} FM_NOR_FS;
typedef struct { u32 art_path_slot; const char *art_path; u8 clear_art_paths; } NOR_CatalogPersistContext;

static FIL gfile;
static u8 pReadCache[NOR_BLOCK_SIZE];
static FM_NOR_FS pNorFS[MAX_NOR];
static u32 gl_norOffset, game_total_NOR, iTrimSize;
static char *gl_writing = "Writing...";
static u32 gl_reset_on, gl_rts_on, gl_sleep_on, gl_cheat_on;
static u32 gl_color_selectBG_sd = 1, gl_color_text = 2;

enum { EV_CACHE = 1, EV_OPEN, EV_PANEL, EV_ART, EV_INVALIDATE, EV_PROGRESS, EV_CLOSE, EV_END };
static int event_pos[EV_END];
static unsigned event_seq;
static void event(unsigned id) { if (event_pos[id] < 0) event_pos[id] = (int)++event_seq; }

static unsigned progress_clears, last_fill, max_fill;
static unsigned erases, writes, drawn_text;
static u32 mock_size;
static const char *mock_path = "/GAMES/GAME.GBA";

static void Clear(u32 x, u32 y, u32 w, u32 h, u16 color, int direct) {
  (void)direct;
  assert(x == NOR_PROGRESS_X && y == NOR_PROGRESS_Y &&
         h == NOR_PROGRESS_H && w <= NOR_PROGRESS_W);
  event(EV_PROGRESS);
  ++progress_clears;
  if (color == gl_color_text) {
    assert(w >= last_fill);
    last_fill = w;
    if (w > max_fill) max_fill = w;
  }
}
static void Launcher_UpdateNORWriteClock(u32 force) { (void)force; }
static void Launcher_DrawNORWriteBackground(void) {}
static void Launcher_DrawPopupPanelAt(unsigned x, unsigned y) {
  assert(x == 36 && y == 25);
  event(EV_PANEL);
}
static void Launcher_CacheNorWriteArt(const char *filename, const char *rom_dir) {
  assert(filename && rom_dir);
  event(EV_CACHE);
}
static void Launcher_DrawNorWriteArt(void) { event(EV_ART); }
static void Launcher_InvalidateMenuImage(void) { event(EV_INVALIDATE); }
static u32 DrawText12VisibleLength(char *text) { return (u32)strlen(text); }
static void DrawHZText12(char *text, u32 len, u32 x, u32 y, u16 color, u32 direct) {
  (void)len; (void)x; (void)y; (void)color; (void)direct;
  assert(!strchr(text, '%'));
  ++drawn_text;
}

static int f_open(FIL *file, const char *path, int flags) {
  (void)flags;
  assert(file && !strcmp(path, mock_path));
  file->pos = 0;
  event(EV_OPEN);
  return 0;
}
static u32 f_size(FIL *file) { (void)file; return mock_size; }
static int f_lseek(FIL *file, u32 offset) {
  if (offset > mock_size) return 1;
  file->pos = offset;
  return 0;
}
static int f_read(FIL *file, void *buffer, UINT count, UINT *read) {
  u32 available = mock_size - file->pos;
  UINT n = count < available ? count : available;
  for (UINT i = 0; i < n; ++i) ((u8*)buffer)[i] = (u8)((file->pos + i) * 7u + 3u);
  file->pos += n;
  *read = n;
  return 0;
}
static int f_close(FIL *file) { (void)file; event(EV_CLOSE); return 0; }

static u16 Read_S98NOR_ID(void) { return 0x223D; }
static int NOR_EraseAllPPB(void) { return 1; }
static int Block_Erase(u32 address) { (void)address; ++erases; return 1; }
static int WriteFlash_with32word(u32 address, u8 *buffer, u32 size) {
  (void)address; (void)buffer; (void)size; ++writes; return 1;
}
static void PatchInternal(u32 *data, u32 size, u32 offset) { (void)data; (void)size; (void)offset; }
static void GBApatch_NOR(u32 *data, u32 size, u32 offset) { (void)data; (void)size; (void)offset; }
static void GBApatch_Cleanrom_NOR(u32 *data, u32 offset) { (void)data; (void)offset; }
static int NOR_PersistCatalog(void *context) { (void)context; return 1; }
''' + function('static void NOR_DrawWriteProgress(') + '\n' + function('u32 Loadfile2NOR(') + r'''

static void reset_case(u32 size) {
  mock_size = size;
  memset(pNorFS, 0, sizeof(pNorFS));
  gl_norOffset = 0;
  game_total_NOR = 0;
  for (unsigned i = 0; i < EV_END; ++i) event_pos[i] = -1;
  event_seq = progress_clears = last_fill = max_fill = erases = writes = drawn_text = 0;
}

static void run_case(u32 size) {
  reset_case(size);
  u32 result = Loadfile2NOR("/GAMES/GAME.GBA", "/GAMES", 0, 0, 1);
  assert(result == NOR_WRITE_RESULT_OK);
  assert(event_pos[EV_OPEN] > 0 && event_pos[EV_PANEL] > event_pos[EV_OPEN]);
  assert(event_pos[EV_CLOSE] > event_pos[EV_PANEL]);
  assert(event_pos[EV_CACHE] > event_pos[EV_CLOSE]);
  assert(event_pos[EV_ART] > event_pos[EV_CACHE]);
  assert(event_pos[EV_INVALIDATE] > event_pos[EV_ART]);
  assert(event_pos[EV_PROGRESS] > event_pos[EV_INVALIDATE]);
  assert(progress_clears > 0);
  assert(max_fill == NOR_PROGRESS_W);
  assert(erases == writes);
  assert(erases == (size + NOR_BLOCK_SIZE - 1) / NOR_BLOCK_SIZE);
}

int main(void) {
  run_case(33554432u);  /* 32 MiB owner test */
  run_case(1326620u);   /* 1,326,620-byte owner test */
  run_case(0x1000u);    /* smaller than one block */
  run_case(NOR_BLOCK_SIZE);
  run_case(NOR_BLOCK_SIZE + 1);  /* partial last block */
  run_case(6 * NOR_BLOCK_SIZE);
  return 0;
}
''')
PY
gcc -std=c99 -O2 -Wall -Wextra -Werror -Wno-unused-parameter \
  -I "$root/source" "$tmp/test.c" -o "$tmp/test"
"$tmp/test"
printf 'Mock NOR writes: bar bounded for 32MiB/1.3MiB/small/partial sizes; no percentage text or panel-row restores; art loaded with the ROM handle closed and drawn before progress.\n'

# GBAtxt — lightweight text/.md viewer & editor for DSSMM kernels

GBAtxt is a deliberately tiny PogoShell plugin (stage name `txt.gba`) for
viewing and editing `.txt` and `.md` files on the SD card. It opens the
kernel-selected file directly (SuperCard path string, or the EZ-Flash
staged copy at the ABI address — the same direct-open pattern as GBAvid),
with a minimal file browser only as fallback when launched without a
file. Target: small binary, fast load, instant key response.

## Controls

| Input | Editor | Browser / menus |
|---|---|---|
| D-pad | Move cursor (visual rows; soft-wrapped) | Select entry |
| A + Up/Down (hold A) | Cycle character (space → a–z → A–Z → 0–9 → punctuation; never splits a line) | — |
| A + Right (hold A) | Insert line break at cursor | — |
| B (tap) | Insert space at cursor (fires on quick solo release) | Back / exit menu |
| B (hold) | Delete character at cursor, repeating (at end of line: join next line) | — |
| L / R (tap) | Page up / page down | Page up/down |
| SELECT | Undo last edit | — |
| START | Save menu (Save / Save and exit / Resume) | — |
| L+R | Main menu (Resume / Save / Controls / About / Exit) | Main menu |

Menus follow the repository's PocketNES style shared with GBAvid/GBAmp3
(`*` marker, gray/light-blue text, `Controls`/`About` submenus, centered
`GBAtxt v<version>` footer, mixed-case two-column Controls pages). The
main menu also has an `Options` submenu: font color (Default, Green,
Blue, Purple, Red, Yellow) and black/white background — text always
contrasts with the background unless a font color is chosen. Settings
apply immediately and are saved in the SRAM save file.

## Behavior & limitations

- Files up to 128 KiB; larger files load truncated (status shown).
- CRLF/CR normalize to LF on load; tabs expand to the next multiple of
  4 columns. Saving writes the normalized text.
- Non-ASCII bytes are preserved on save but displayed as `?`
  (the character cycle set is printable ASCII; cycling never splits a line).
- Display soft-wraps lines at 40 columns (break at last space, else hard).
- Undo is a 128-operation stack (insert/delete/replace/join/split).
- Save overwrites the opened file in place; there is no Save-As in v1.

## Build

```sh
source work/offline/devkitpro/devkitarm.sh
make -C gbatxt -j4        # -> gbatxt/txt.gba
```

Stage as `SYSTEM\PLUG\txt.gba` (and a copy named `md.gba` for `.md`
association). SD/FatFs layer is the shared gbaSD tree from
`../gbavid/gbaSD` (GPL-3.0-or-later); `ffconf.h` locally enables writes
(`FF_FS_READONLY 0`, minimize level 1) and `sc_disk.c` locally adds a
runtime-port `disk_write`. The EverDrive driver is stubbed out
(`edgba_stub.c`): DSSMM kernels are EZ-Flash/SuperCard only.

## Font

The editor text uses the DSSMM kernel ASCII font glyphs baked in
(`font_dssmm.h`: 95 printable glyphs, 12 rows, 6 px advance, tilde
7 px), taken from the DSSMM DE bitmap (`asc126_new.h`, Apache-2.0; see
`LICENSE-dssmm-font-apache-2.0.txt`) — 40 columns, 12 px lines. Menus,
the file browser, and message screens keep the PocketNES 8x8 font
(`font8x8n.h`) and layout shared with GBAvid/GBAmp3.

Input parsing follows Satoru's solo-tap/chord method: a key pressed
alone commits on release only if nothing overlapped its hold, while
combos (L+R menu, A+Up/Down cycle) fire immediately. The editor
repaints only changed rows (incremental redraw).

## DSSMM vendoring

DSSMM copies this directory over `third_party/gbatxt`; keep it drop-in: self-contained build inputs, LF line endings, and no DSSMM-only edits inside the tree. The contract and the full switch list are in the pogo.gba repository's [`docs/provenance/dssmm-vendoring.md`](https://github.com/voluptuary/pogo.gba/blob/main/docs/provenance/dssmm-vendoring.md).

Build entry: `make -C gbatxt`.

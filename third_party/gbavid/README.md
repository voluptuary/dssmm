# gbavid — AGV video player plugin for DSSMM (PogoShell)

Plays `.agv` videos (the single-file stream format from the
[EZ-FLASH .AGV Studio](https://gbavideo.github.io/gbc/ezflash-agv-encoder.html))
directly in DSSMM kernels, alongside the other plugins in this repository:
select a `.agv` file in the kernel menu and `SYSTEM/PLUG/agv.gba` launches
with the file appended (small files), or the plugin's own SD browser streams
large files (up to 2 GiB) from the card.

## Layout

- `plugin/` — the PogoShell plugin (this repository's code): DSSMM entry
  preserving the kernel argument block, appended-file autoplay, SD file
  browser + streaming playback, AGV decode core adapted from the upstream
  player (see below).
- `gbaSD/` — SD card access for SuperCard SD, EZ-Flash Omega/DE and
  EverDrive GBA (history-preserving subtree import, upstream commits are
  ancestors of `main`). Provides the unified `cart_io` API used by the
  plugin's FatFs diskio layer on every DSSMM kernel family.
- `upstream-player/` — pristine copies of the upstream EZ-FLASH SD player
  sources (`player_sd.c`, `diskio.c`) and encoder scripts from the
  gbavideo.github.io site repo at the pinned commit below. Reference and
  provenance only; the plugin does not build these files directly.
- `encoder/` — `make_sample_agv.py`, a format-compatible AGV encoder used
  to generate the test sample (moving-box synthetic clip + tone) without a
  browser/ffmpeg dependency.
- `converter/` — the upstream offline converter bundle (batch encoder
  `agv_batch_encode.py` v4.9f, `.bat` launcher, and the `@ffmpeg/core`
  0.12.6 WASM build used by the web encoder) for encoding videos locally;
  see the license notes in `THIRD_PARTY_NOTICES.md`. The batch encoder
  needs a host `ffmpeg` binary (or `imageio-ffmpeg`); the WASM core is
  for browser-style use.

## Playback behavior

- Selecting a `.agv` in the kernel menu launches the plugin with the file
  appended in the ROM window (DSSMM ABI at `0x0203FBF8`); valid AGV files
  autoplay from there. This covers small files on every kernel.
- Files too large to append play through the plugin's own SD
  streaming: selecting the file in the kernel menu (with the
  plugin-only launch fallback above) passes the selected path in the
  DSSMM ABI. The plugin opens that exact path directly. DSSMM 8.5.0
  bounds the ABI strings to a 96-byte block, so a long path or basename
  can be truncated; in that case the plugin validates line 0 of
  `/SYSTEM/RECENT.TXT` against the ABI strings and opens the exact
  selected path. If it cannot establish the exact file, it shows the
  browser without auto-playing a same-prefix sibling. Launching the
  plugin itself opens the recursive browser (depth 3); with exactly one
  `.agv` on the card it autoplays. On SuperFW, selecting an oversize `.agv` directly
  in the kernel menu now launches the plugin alone (kernel passes the
  file name with game size 0 — DSSMM PR voluptuary/dssmm#33) and the
  plugin streams the selected SD file; older SuperFW firmware instead
  rejects it with "Invalid plugin/game size." (the 14 MiB appended
  SDRAM payload bound) — use the browser path until the firmware is
  updated. Files stream sector-by-sector through FatFs — no preload —
  so the practical limit is the filesystem (FAT32/exFAT; the cart
  sector ABI is 32-bit, so volumes must stay under 2 TiB; verified
  with an 82 MiB test file).
- SuperCard data-path selection is runtime-probed (`plugin/sc_disk.c`):
  gbaSD compiles one data port per build, but SD vs Lite/Chis boards use
  different ports (0x09110000 vs 0x09200000), so the plugin probes
  sector 0 through the standard port, validates the FAT/exFAT boot
  signature, and falls back to the Lite/Chis port. EZ-Flash paths use
  gbaSD's Omega driver unchanged.
- Controls while playing: START/A pause, SELECT HUD, D-pad ←/→ seek
  ∓15 s, L/R seek ∓30 s, and L+R opens a PocketNES-style text
  menu (Resume / Controls / About / Exit; Controls is a 3-page list of
  the playback, browser and menu keys). B no longer exits during
  playback. Exit returns to the kernel: SuperCard via the DSSMM
  firmware return stub, falling back to remapping the firmware NOR
  (`sc_return_via_firmware_map`) when the stub checks fail;
  EZ-Flash via an IWRAM trampoline that pages the kernel back in
  (`ez_return_to_kernel`); the kernel's save prompt may follow on EZ.
  Menu text uses the PocketNES font (extracted from
  `pocketnes/src/font2.lz77`) with the PocketNES palette-4/5 colours,
  matching `a26.gba` and PocketNES. Physical behavior
  remains `UNVERIFIED`.

## Session resume

- Leaving playback through the L+R menu's Exit writes a 72-byte session
  record to cart SRAM at `0x0E000000` (byte-wise access only; the DSSMM
  kernel flushes the SRAM window to the plugin's `.sav` on return):
  `"AGVS"` magic, version, saved frame, 64-bit stream size, the raw
  40-byte AGV header, a content hash sampled from the stream's frame
  index, frame data, audio and end windows, and a CRC-32. The magic
  byte is invalidated before the body is written and committed last so
  an interrupted write never leaves a valid-looking record.
- When the same video starts at frame 0 (appended or SD-streamed), the
  plugin validates the record's CRC, size, AGV header, sampled-content
  hash and frame range. A match draws a PocketNES-style prompt
  (`Resume last session?`, `Saved position: m:ss`, `*Resume last session`,
  `Start over`, centered `GBAvid v1.0.6` footer). Up and Down move the `*`/highlight and
  wrap at either end; A activates the highlighted choice. Resume seeks to
  the saved frame via its preceding keyframe and resumes audio, while
  Start over zeroes the record and begins at frame 0.
- Records belonging to a different or modified video, or with damaged
  header/CRC/frame data, are ignored without writing SRAM. Playback read
  failures, browser/kernel autoplay returns and other non-Exit paths do
  not save, so an interrupted load does not overwrite the last position.
  Physical cart SRAM persistence and kernel `.sav` flushing on hardware
  remain `UNVERIFIED`.

## Upstream sources and licenses

See `THIRD_PARTY_NOTICES.md` (repo root) for the authoritative record:
gbaSD (GPL-3.0-or-later; SuperCard driver from SuperFW by David Guillen
Fandos, EZ-Flash Omega driver by Halim Jarrar, EverDrive driver ported from
krikzz's edio-gba under MIT, FatFs R0.15 by ChaN) and the argie EZ-FLASH
.AGV player/encoder sources (no license stated upstream; handled as
GPL-2.0 per repository policy).

## AGV format (as implemented by the upstream player)

- 40-byte header (`AgvHeaderFixed`): magic `AGV1`, total frames, vblanks
  per frame, audio rate, audio bytes per vblank, audio offset, keyframe
  interval, 15s/30s seek frame counts, timer-0 reload.
- Per-frame u32 index table (bit 31 set = keyframe; offsets relative to
  file start for standalone `.agv`).
- Frames: 600-byte mode map (2400 4×4 cells, 2 bits each) + u16 payload
  stream. Modes: 0 = copy previous (keyframe: last color), 1 = solid color,
  2 = two colors + 16-bit mask, 3 = four colors + two masks. Decoded into
  VRAM mode 3 (240×160 BGR555).
- Audio: 8-bit signed PCM region at `audio_offset`, played via DirectSound
  FIFO A (DMA1) clocked by Timer 0, Timer 1 cascade counting samples for
  pacing/seek.

Large files stream sector-by-sector through FatFs (FAT32 and exFAT,
MBR or GPT; volumes under 2 TiB) — no whole-file preload — so files up
to 2 GiB play on every kernel.

## Build and test

```sh
source work/offline/devkitpro/devkitarm.sh
python3 gbavid/encoder/make_sample_agv.py work/gbavid/sample.agv
make -C gbavid/plugin
# DSSMM appended-file launch (Chis), then all six kernel profiles:
PLUGIN_NAME=agv PLUGIN_GBA=gbavid/plugin/agv.gba \
PLUGIN_ROM=work/gbavid/sample.agv \
TEST_FRAMES=3200 bash scripts/test-plugin.sh
PLUGIN_NAME=agv PLUGIN_GBA=gbavid/plugin/agv.gba \
PLUGIN_ROM=work/gbavid/sample.agv SIX_PROFILE_INCLUDE_CONTROL=0 \
  bash scripts/verify-six-profile-image.sh
```

Verified in the mGBA harness (2026-12-08):

- Shipped plugin SHA-256 `292732a2…` (35216 bytes, build 1388; the
  build number is the repo commit count at build time, so the SHA
  changes per commit). Appended autoplay of
  the synthetic sample plays on SuperFW SD/Lite/Chis (six-profile exFAT
  captures show video) and on EZ-FLASH DE/Omega/Blue (fat32 images;
  judgment by capture content, not colour counts alone).
- SD streaming (test-only `AUTOPLAY_SD=1` variant `agv_sdtest.gba`,
  plays the largest `.agv` on the card) verified on Chis: small sample
  and an 82 MiB streamed file (`load_failures=0`). The shipped plugin's
  SD browser + single-entry autoplay share the same code path
  (`play_sd_entry`); shipped browser playback was verified on Chis by
  launching a non-AGV dummy so the plugin fell through to its browser.
- A file encoded with upstream's own `agv_batch_encode.py` (144 frames,
  24 fps, 21024 Hz audio) plays both appended and SD-streamed on Chis,
  confirming format compatibility beyond the synthetic encoder.
- Menu text fixed (2026-12-07): the 5×7 font table had been
  mistranscribed from upstream from glyph 14 onward, so the L+R menu
  rendered wrong glyphs ("KFB^SH" for GBAVID); the table now matches
  upstream `player_sd.c` verbatim, and the About page lines no longer
  reach the footer. Verified by harness captures of the MENU,
  CONTROLS and ABOUT pages (L+R tap during appended playback).
- Font/exit/large-file polish (2026-12-08): menu text now uses the
  PocketNES 8x8 font; B no longer exits during playback/pause;
  SuperCard exit falls back to firmware-NOR remapping when the
  return-stub checks fail. A 15 MiB `.agv` present only under
  `/VIDEOS/` streams immediately after kernel-menu selection with
  the patched firmware (`load_failures=0`, harness verified).
- Menu colour fix (2026-12-08): the glyph shading scaled the text
  colour across the full 4-bit nibble range, but the PocketNES tiles
  only use levels 1–8, so text rendered at about half brightness and
  the menu's bluish-grey colours looked dark grey-green. Shading now
  follows the PocketNES palette-4 luminance ramp, and the menu uses
  the same palette-4 normal and palette-5 highlight colours as
  `a26.gba` and PocketNES. The glyph bytes were verified identical to
  the decompressed `pocketnes/src/font2.lz77` for all 64 ASCII
  glyphs, and a harness capture shows normal text in the exact
  palette-4 neutral greys (123/148/181/206/231/247/255) with palette-5
  selection highlight (`load_failures=0`).
- Menu text tidy (2026-12-08): Controls page 1 no longer lists the
  confusing "MENU EXIT VIA MENU" line, page 2 no longer lists the
  autoplay/streaming notes, and each Controls page is now headed
  in the order WHILE PLAYING / MENU-PAUSED / FILE BROWSER (the
  file-browser controls are on page 3) so browser keys read
  as file-browser controls. About reads "PLAYER BASE: ARGIE
  GBAVIDEO" (one line replacing the old player-base and AGV-sources
  lines) and "PLUGIN PORT: MERKIN", and its VERSION line now shows
  1.0.2 matching the release tag (was the stale 1.0 fallback).
  Verified by harness captures of all three Controls pages and the
  About page (`load_failures=0`).
- Oversize direct launch (2026-12-07): with source-built patched
  Chis firmware (pogo_layout plugin-only fallback above), a 15 MiB
  `.agv` selected in the kernel menu launches the plugin and streams
  from SD (`load_failures=0`); small appended playback unchanged on
  the same firmware. Physical SuperChis behavior UNVERIFIED.
- EZ exFAT launch abort fixed in the kernel source: the bundled
  v8.4.3 EZ kernels abort launches on exFAT in `Process_savefile`
  because FatFs `f_getcwd` returns `/` on exFAT and the save-file
  transaction target then fails its allow-list (all plugins affected;
  root cause and patch in `docs/provenance/ez-exfat-filetxn.md`).
  With source-built patched kernels selected, all six profiles play
  video on the exFAT image. Physical behavior remains `UNVERIFIED`.

- Session resume (2026-12-27): clean rebuild `f640814b…` (marker build;
  `make clean all` reproduced); the `AUTOPLAY_SD=1` test variant
  `agv_sdtest.gba` is `9d182492…`. `scripts/test-plugin.sh` PASS
  (`game screen reached`, 4,200 frames)
  and `scripts/verify-harness.sh` PASS (plugin on SD `f640814b…`).
  Exiting through the playback menu saved frame 146 (appended, CRC
  `0x5c9c700d`) and frame 208 (SD stream, CRC `0x7ec52bbe`,
  `load_failures=0`); both modes produced stream size `353790` and
  content hash `0x599f2dbc`. Cross-mode prompts were verified both
  ways (appended-saved record opened by the SD variant at `0:07`,
  SD-saved record opened appended at `0:10`, SRAM preserved). End-to-end
  kernel-menu runs saved at frame 213 (SD stream) and 220 (appended)
  through `/SYSTEM/SAVER/sample.sav`, then re-launched to `0:10`/`0:11`
  prompts with SRAM preserved; A resumed playback and kept the record.
  The updated prompt was separately checked: Down then A on `Start over`
  zeroed the 72-byte record and started from frame 0.
  A same-size/header stream with one content byte changed and a
  damaged-magic record were rejected without a prompt or SRAM write,
  and an invalid frame-index read failure left SRAM intact. Captures
  and logs are under ignored `work/gbavid/session-final/`; physical
  hardware/SRAM behavior remains `UNVERIFIED`.

Physical card behavior remains `UNVERIFIED`; verification is the mGBA
DSSMM harness (see `harnesses/README.md`).

## DSSMM vendoring

DSSMM copies this directory over `third_party/gbavid`; keep it drop-in: self-contained build inputs, LF line endings, and no DSSMM-only edits inside the tree. The contract and the full switch list are in the pogo.gba repository's [`docs/provenance/dssmm-vendoring.md`](https://github.com/voluptuary/pogo.gba/blob/main/docs/provenance/dssmm-vendoring.md).

Build entry: `make -C gbavid/plugin`.

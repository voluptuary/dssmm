# ezfomegade cold-start handoff

Purpose: current state for the OMEGA Definitive Edition Rev. A/B lane. Read root
`AGENTS.md` and [`docs/AGENT-QUICKSTART.md`](../docs/AGENT-QUICKSTART.md) first;
this file replaces the pre-compaction chronological handoff.

## Current state

- The default linked NOR replay covers SD-browser and Start → Last Played
  writes. Last Played uses the resolved game's artwork and the replay requires
  exact flash and catalog save counts. Full lane verifier passed in 192s.
  See `PROGRESS.md` for the reproduction and evidence. Software only.

- DE now dispatches the canonical ordered 33-test EZ core before lane-owned
  checks. On the dirty integrated worktree based on `90afc3f22e66`, all 47 host
  scripts passed in 108s and `make verify-ezfomegade` passed in 136s. The
  2026-12-26 production boot/NOR replay was 28s; the delete replay remains
  optional, with erase/progress behavior covered by a focused host test.
  Added `test-nor-format-host.sh` for production-backed format cancellation,
  confirmation, progress, erase/persistence failure paths and catalog clearing.
  Modified `source/draw.c` carries a file-start DSSMM attribution header.
  Software evidence only.

- NOR write/delete art staging now resets the idle VRAM scratch to the
  transparent sentinel before staging and `Launcher_DrawNorWriteArt` skips
  sentinel pixels, so marked (transparent) artwork no longer leaks stale
  scratch pixels into the write/delete panel. Added the focused host test
  `scripts/test-nor-write-art-host.sh`. Redundant GUI-only host tests
  (launcher art-border/art-style-policy, popup-button-hints, NOR format-progress,
  NOR write-progress and NOR write-popup) were removed; functional
  launch/menu/settings/save/plugin, carousel and marked-artwork tests
  remain.

- Unpublished plugin-refresh candidate (2026-12-17, commit `1560f2a1`):
  updated vendored source pins/builds for Satoru v1.13, GBAmp3 v1.0.8,
  GBAvid, NGPGBA, GBAtxt and Atari 2600. `agent-flow verify ezfomegade`
  passes (180s; `build/verify-ezfomegade.log`). The existing public asset
  remains the 2026-12-17 published build until the authorized replacement
  completes. Software evidence only.

- Published checkpoint (2026-12-17): the v8.5.0 asset was replaced in place from source `4ed4d8e5`; full local and hosted lane checks passed and the downloaded asset matched. Carousel artwork repeat delay is one-fifth of its prior duration; plain-list timing is unchanged. Plugin roll: GBAtxt v1.0.1 and Atari 2600 v0.3.18. Software evidence only. See `docs/releases/v8.5.0-publication.json`.

- Development checkpoint (2026-12-16, commit `2feb90b0`): thumbnail
  carousel key-repeat delay is divided by five; the existing 1–3 frame waits
  become zero at GBA frame granularity. Plain-list navigation is unchanged.
  Focused delay test and full `make verify-ezfomegade` pass (90s). Software
  only; no hardware claim.
- Plugin roll (2026-12-11): PCEAdvance v7.7.3 (fixes the 8.5.0
  Bloody Wolf/Bomberman '93 black video: VDC DMA burst offset +
  chrsettle frame-skip in the first built-in pogo payload),
  Image v1.0.3, Satoru v1.02, plus new built-in GBAmp3 v1.0.0
  (type 15, `.mp3`). Kernel 2,050,104 bytes (47,048 below the
  2 MiB limit); `make verify-ezfomegade` PASS. Owner hardware
  retest requested (built-in PCE video + GBAmp3 playback/exit).
  See `PROGRESS.md` and `docs/plugins/GBAMP3.md`.
- 8.5.0 in-place correction (2026-12-10): built-in PCEAdvance updated
  v7.5 -> v7.7.2 (pogo.gba release; v7.5 menu-exit crashed and could
  corrupt kernel state, after which GBA launches failed). PocketNES
  bootmode restored to 5 (preserve EWRAM on exit; regressed to 3 in
  the built-ins commit). Send_FATbuffer/Save_info hardware polls
  restored to unbounded waits (bounded bail could leave the FPGA
  FAT window unset / abort flash writes on slow cards). Version
  stays 8.5.0; release assets replaced in place. Hardware
  confirmation pending owner retest.
- Boot error band (2026-12-09): SD-init failure text now draws on a cleared
  band (`Clear(0, 16, 240, 34, 0x7FFF, 1)`) instead of over the packed splash
  health-warning text in the same y=20/33 band, which rendered overlapping
  and unreadable. Verified with the boot harness under startup SD faults
  (`--sd-fault-mode 2`): error lines legible. Mirrors the ezfair fix.
  See `PROGRESS.md`.
- Built-in S8GBA + NGPGBA (2026-12-09): SEGA 8-bit (type 13,
  `.sms/.gg/.sg/.sc/.col`) and NeoGeo Pocket (type 14, `.ngp/.ngc`)
  players embedded from `third_party/s8gba` (new) and
  `third_party/ngpgba`, joining Satoru/PocketNES/Image/GBAviad/A26/PCE.
  Satoru pin refreshed to pogo.gba `main` `4e24e7f`. Existing per-extension
  system icons reused. Kernel 1,983,088 bytes. Native-launch mGBA cases
  `s8gba-plugin`/`ngpgba-plugin` + payload tests + verifier PASS.
  See `docs/plugins/S8GBA.md` and `docs/plugins/NGPGBA.md`.
- Adversarial audit fixes (2026-12-09): cheat value-buffer NUL termination
  in showcht.c (+ dead Get_KEY_val guard), Shell sort for folders
  (mirroring Sort_file), compile-time saveMODE table bound, vsnprintf in
  DEBUG_printf. Boot capture + verifier PASS; see `PROGRESS.md`.
- Built-in PCEAdvance (2026-12-09): `.pce` files launch the embedded
  FluBBa PCEAdvance ROM (pce.gba, 47,836 bytes, vendored in
  `third_party/pceadvance`, sha256-pinned by
  `scripts/build-pceadvance.sh`) as plugin type 12 with bootmode 3
  ROM entry (boot.s self-copies RO/RW to RAM). The upstream
  `pce.mb` RAM image was tried first and white-screened/hung on
  hardware (segmented cart-running image; wrap-load executes data
  instead of its entry). Kernel 1,857,800 bytes (239,352 below
  the 2 MiB limit). `make verify-ezfomegade` passes incl.
  `tests/test-pceadvance-payload.py` and the native-launch
  `pce-plugin` case. Also fixed start-screen bottom corruption
  (owner-reported): the start thumbnail/thumb-cache loads at
  `pReadCache + 0x10000` clobbered the materialized START
  background tail without bumping its generation; the three
  callers now invalidate after consuming the thumb (host test
  `test-interaction-background-host.sh`). DE hardware-test
  build 1518 at `hardware-test/ezfomegade/build1518/` (1517's
  start-screen fix owner-confirmed).
  See `docs/plugins/PCEADVANCE.md`.
- Built-in image viewer (2026-12-08): pogo.gba JPG/BMP/GIF/PNG plugin
  (`third_party/image`, pinned `c257938`) embedded like Satoru/PocketNES;
  `.jpg/.jpeg/.png/.gif/.bmp` are plugin type 9 with the `icon_IMG` system
  icon (png/gif added).
  `make verify-ezfomegade` passes incl. `tests/test-image-payload.py` and the
  native-launch `image-plugin` mGBA case; software only, no hardware claim.
  See `docs/plugins/IMAGE.md`.
- .mb wrap-load restored (2026-12-09): FluBBa MB plugins over
  261,624 bytes (e.g. PCEAdvance `pce.mb`, 310,044 B) failed with
  "File error" since the Nov-11 hardening gate; mode-2 cap is now
  0x80000 (wrap-load by design) in `kernel_boot_policy.h` and
  `DE_BootHandoff`. Verified by linked-handoff Unicorn wrap case +
  `pce-mb-plugin` fixture + full verifier. See `docs/plugins/MB-PLUGINS.md`.
- Built-in Atari 2600 (2026-12-08): `.a26` files launch the embedded
  pogo.gba A26 v0.3.14 player as plugin type 11 (`a26_lz`), like
  SuperFW's bundled `A260`. Kernel 1,828,752 bytes (268,400 below the
  2 MiB limit). `make verify-ezfomegade` passes incl.
  `tests/test-a26-payload.py` and native-launch `a26-plugin`; software
  only. See `docs/plugins/A26.md`.
- Built-in GBAvid + ROM reclaim (2026-12-08): `.agv` playback is now
  built in like SuperFW-Chis — plugin type 10 (`gbavid_lz`, oversize
  files stream plugin-only by full path), film-strip `icon_video`
  unchanged. Space came from LZ77-compressing the interaction-only
  MENU/SET/START backgrounds (boot SD backgrounds stay raw; see
  `scripts/generate-interaction-backgrounds.py`). Kernel 1,789,840
  bytes (307,312 below the 2 MiB limit). `make verify-ezfomegade`
  passes incl. payload/native-launch gbavid cases; software only.
  See `docs/plugins/GBAVID.md`.
- Release: **8.4.2, stable/latest** (`v8.4.2`, source `0667532b`); the tagged image passed local and hosted software gates.
- All downloaded release assets matched staged bytes; publication evidence: `docs/releases/v8.4.2-publication.json`.
- Hardware: Affected-card Recent-artwork and SD-launch confirmation is pending.
- GB/GBC core: Merkin's Mix Satoru v0.99-rc1 (pogo.gba `ezflash` build)
  replaces the previous ezode build from the older Excalica base; see
  `docs/plugins/SATORU.md`.
- Save table: AMRE (Mario Kart: Super Circuit) corrected to SRAM 32K
  (0x11); it was mislabelled as Motocross Maniacs Advance EEPROM 8K,
  which truncated MKSC saves (found via a stock-AIR forum fix list).

## Next actions

1. Take physical confirmation of the SD-launch fix when the owner can test.
2. Keep DE buildable and reproducible; no new release without owner request.
3. Fix regressions with focused host/native fixtures, not broad refactors.

## Build and verify

```sh
make ezfomegade
make verify-ezfomegade
```

Output is log-first: the full transcript is in repository-root
`build/verify-ezfomegade.log`; `DSSMM_VERBOSE=1` streams it.

## Evidence

- 2026-12-08 Built-ins refreshed from pogo.gba `main` (`3afa421`):
  Satoru `ezflash` (167,988 bytes; third-audit sram fix `5ac91cb` on
  rc3) and PocketNES (179,824 bytes; third-audit SRAM chain bounds
  `4717f1e`). `make_pogoshell_arguments` also appends the selected
  file's full path as a bounded third ABI string (DE port of SuperFW
  PR #34) so the refreshed GBAvid plays oversize files directly by
  path; older plugins stop at the second string. `make
  verify-ezfomegade` passes.
- 2026-12-07 `pocketnes-plugin` case added to `test-native-launch-mgba.sh`:
  stages a `.nes` file with PLUG `f_stat`/`f_open` seams and drives the real
  menu -> `Check_file_type` -> `LoadEMU2PSRAM` -> `make_pogoshell_arguments`
  -> bootmode-3 handoff in stock mGBA (see `docs/plugins/POCKETNES.md`).
  All six launch cases pass; no kernel code changed.
- 2026-12-07 PocketNES is now built into the kernel (LZ77 payload from
  `third_party/pocketnes` via `scripts/build-pocketnes.sh`; `.nes` files
  type as built-in plugin 8 in `Check_file_type()`, no `/SYSTEM/PLUG`
  lookup). Space was reclaimed by LZ77-compressing the interaction-only
  Help backgrounds (153,600 -> 18,524 bytes,
  [historical generator](https://github.com/voluptuary/dssmm/blob/7fb2d0fd787f66bd37e6ad5dc24ffd4d8646a92c/ezfomegade/scripts/generate-help-backgrounds.py), materialized into the file-cache
  buffer on Help entry; pixels identical). Kernel 2,042,224 bytes,
  54,928 below the 2 MiB limit. `pocketnes-plugin` launch-fixture case
  passes with `f_stat` always missing (see `docs/plugins/POCKETNES.md`).
- 2026-12-07 Native menu preview fixture now seeds the Start screen's
  last-played favourite (Moonlit Trail + scaled demo artwork via the
  start-preview cache) so showcase captures show a populated Start panel;
  capture name is `User` and the mock clock reads 10:47:23. Builder gained
  `--theme`/`--dark` preview variants for theme/accent showcase clips.
  Recaptured `docs/media/ezflash-carousels.gif` and `ezflash-menus.gif`
  (see `docs/plugins/POCKETNES.md` for the built-in PocketNES fixture).
- 2026-12-07 Built-in payloads refreshed from pogo.gba `main`
  (`d0bbdaf`): Satoru v0.99-rc3 `ezflash` (167,972 bytes, SHA-256
  `7cfdefce…`) and PocketNES (179,752 bytes). Our RTCSUPPORT=0 guards were
  reapplied to the new Satoru tree (still required upstream). DE verify
  passes (payload test now also covers loader case 8), and both Acid2
  ROMs pass appended-mode palette checks on the rc3 payload.
- `docs/sd-launch-validation.json` — SD-launch and native cases.
- `docs/native-menu-preview-validation.json` — menu preview captures.
- Root `docs/current-builds.md` — validated checkpoints.
- Pre-compaction journals:
  `docs/history/journal-pre-compaction-2026-11-26/`.

## 2026-12-09 — game-sheet demo-art

Root `docs/media/game-art/` now holds 36 Box/Title pairs cut from the
owner `media/game-sheet-*.jpeg` composites (80x80 DST1 boxes, 240x160
titles; no content keying). `scripts/build-native-menu-preview.py`
loads tiny-digger/dino-splash/solar-knight/cyber-fox/space-marauder
and downscales 240x160 titles to 120x80 for the preview. Verified:
preview builds (title + box, scene 7) PASS in the container. Kernel
inputs unchanged, so no kernel verifier rerun.

## 2026-12-10 — GBAvid large-file streaming fix; 8.5.0 corrected in place

Large .agv files (over 32 MiB) failed with "The file is too big"
before launch. The kernel now launches GBAvid plugin-only for
oversize files (SD streaming by full-path ABI, as on SuperFW/DE).
Verified on the pogo.gba card runner with an 82 MiB sample
(boot/menu/exit) plus the full per-plugin launch/menu/exit matrix
with real ROMs. Corrected binaries republished in place under the
8.5.0 tags (assets rebuilt from e41a4d2, downloads verified);
see docs/releases/v8.5.0*-publication.json.

## 2026-12-12 — Built-in music/video default art unreachable on DE (fixed)

Owner hardware report: .mp3 files showed NOTFOUND instead of the
embedded default music art (video likewise). Cause:
Launcher_LoadThumbnailForPath returned the NOTFOUND placeholder as a
successful load for launchable files, so the media fallback in
Launcher_LoadThumbDataForIndex (which ran only when nothing loaded)
was unreachable. Fix: call Launcher_LoadDefaultMediaArt inside
Launcher_LoadThumbnailForPath after the CUSTOM/<ext>.bmp check and
before the NOTFOUND fallback (OMEGA/AIR already ordered this way).
make verify-ezfomegade PASS (72s; native mGBA launch fixtures incl.
gbamp3/gbavid). Gap: the menu-preview fixture bypasses the real
loader and the launch fixture auto-launches before capture, so no
pixel screenshot of the default art through the production loader
exists yet; owner hardware test is the pending check.

## 2026-12-12 — Uploaded media masters, DST1 header, popup-restore fix, audit

- Owner-uploaded music/video masters regenerated into the embedded blobs
  (sentinel-encoded transparency); the embedded loader now marks video art
  DST1 so carousel motion treats sentinel sprocket holes as transparent
  (verified in the mGBA light-theme preview through the real embedded
  loader; blob words verified byte-exact against the masters).
- Fixed the launch-error panel artifact: SD/NOR launch-failure returns now
  set `launcher_restore_popup_region` so the panel region is restored on
  redraw instead of leaving its top bar/margins while scrolling in
  horizontal/vertical carousel. Full `make verify-ezfomegade` PASS;
  hardware retest pending.
- Adversarial audit baseline: shared pointer/isolation/merge checks pass;
  see root HANDOFF §7.

## 2026-12-13 — Live menu-flow capture fixture + replacement ezflash-menus.gif

New live fixture (tests/native-menu-live.c + scripts/build-native-menu-live.py):
the real kernel main() runs under mGBA with a virtual SD behind the FatFs
seams (folders/games/movies, /SYSTEM/SETTINGS.TXT US+Horizontal+Wrap,
NAME.TXT, FAVOURITES/RECENT.TXT, BMP art synthesized from the preview art
sets, CUSTOM manifest directory listing). Navigation is entirely through
Launcher_StartWindow/SettingsWindow/SD_list_MENU with real button input.
Fixture-only kernel-copy patches (build-preview/live-kernel.c): the
PSRAM file-record list is backed by an EWRAM buffer (mGBA maps PSRAM to
ROM here) with byte-copy staging; NOR-info save seam stubbed (its flash
poll never settles in emulation). ezfomegade/scripts/record-menu-live.py captures
one continuous 30 fps session (Start -> Settings browse -> back out ->
SD carousel -> console folders -> Videos movie art -> back) with
transitional-frame filtering; docs/media/ezflash-menus.gif replaced with
that live take (83 frames, 29.4 s, sha256 42dd4651...). Emulator/visual
evidence only; no hardware qualification implied.

## 2026-12-13 — Walkthrough GIF replacement (native-menu-walkthrough fixture)

Supersedes the live-capture take above. New fixture
(tests/native-menu-walkthrough.c + scripts/build-native-menu-walkthrough.py,
no kernel source changes): production Launcher_StartWindow /
Launcher_SettingsWindow / SettingsCategoryWindow drive one natural session;
SD/Videos browsing uses the production ShiftThumbCache +
DrawModernLauncher_SD path (Launcher_AnimateCarouselMove presents the motion
steps, DrawMotionRest avoids the preview fixture's full-redraw head).
Records/artwork use the established preview seams (pre-written FM_FILE_FS
packs at the PSRAM tail window --mode G/M/R boot byte, BMP f_open seam,
CUSTOM manifest listing, seeded Start preview from Title art). Because the
mGBA PSRAM window is read-only, one ROM holds one record set, so the GIF is
three sessions (G full flow, M boot-into-Videos, R boot-at-Videos->Start)
recorded with scripts/record-menu-walkthrough.py (tight distinct-frame
window grabs, redraw-head drop, shared palette, holds capped 1000 ms) and
spliced at the Videos entry/exit. docs/media/ezflash-menus.gif replaced
(134 frames, 45.1 s): Start (Tiny Digger Title thumb) -> Settings
(Games Auto-save toggle; Interface clock 12h / English (US) / Color; View
options Box/Bottom/Animations On/Small) -> back to Start -> SD horizontal
carousel (folder-art console folders, Videos=V thumb) -> movie-art
carousel -> back out to Start. Visual evidence only; no hardware
qualification implied. The earlier live scripts remain in tree unused.

## 2026-12-13 — Walkthrough GIF colour fix (per-frame palettes, Pale Blue throughout)

The shared-palette take shifted Videos poster colours green (poster
reds/blacks quantized to the nearest settings entries; measured: 300
poster region mean (78,89,72) vs unquantized reference (104,78,63)) and
the mid-gif Color cycle (Pale Blue -> Light Blue in session G only) made
the spliced Videos segment jump accent. Fixed in the recorder only:
per-frame adaptive palettes (as in ezfair record-scene-walk.py) and the
Color cycle removed -- Pale Blue (theme index 0) throughout, topbar
accent pixel identical across G/M/R sessions. Poster mean now matches
the F12 reference exactly. Final take: docs/media/ezflash-menus.gif
(134 frames, 44.5 s). Full final method + G/M/R scene progression for
future recaptures: docs/media/README.md, "Final working method"
paragraph; scripts/record-menu-walkthrough.py docstring.

## 2026-12-13 — Walkthrough GIF Game Gear art corruption fixed (DST1 normalization)

The Game Gear folder wordmark rendered with transparent holes: the
fixture seam marks every served BMP DST1, and the loader tags all
0x0000 pixels transparent in DST1 files, but the builder arrays kept
opaque black as 0x0000 (non-DST1 sources such as Game Gear.bmp).
Removing DST1 instead broke sentinel transparency (V-folder padding
rendered black). Final normalization (builder + seam): intended
transparency stored as 0x0000 (loader tags it), opaque black stored as
0x0001 (survives tagging), DST1 sources keep 0x0000 transparency,
non-DST1 sources map 0x0000 -> 0x0001. Verified on the re-recorded
take: Game Gear wordmark solid, V padding transparent, 300 poster mean
still exact vs F12 reference. docs/media/ezflash-menus.gif replaced
(128 frames, 44.5 s); pitfall also documented in docs/media/README.md.

## 2026-12-13 — ezflash-carousels rebuilt with walkthrough framework; .agv fix

Movie entries corrected .agy -> .agv (kernel GBAvid extension check);
menus GIF re-recorded (121 frames, 44.4 s, .agv captions). Carousels GIF
rebuilt with record-menu-walkthrough.py --carousels: walkthrough fixture
gained tour boot modes H/T/V/F/L/S (horizontal Box/Title, vertical Box,
folders-only, list-art with seeded scaled slot, list) browsed through the
same production draw + ShiftThumbCache motion path; seven sessions
(H/T/V/F/M/L/S) spliced in order (147 frames, 37.4 s). Head-drop pass now
iterates until stable with an ink-collapse condition (multi-frame caption
redraws survived the single-pass subset test as partial/blank caption
flashes). Verified: per-segment contact sheets, GG wordmark solid, V/M
letter folders transparent, poster mean exact vs F12 reference, no
low-caption frames, sidecar SHAs match. Method: docs/media/README.md
walkthrough + carousels paragraphs. Visual evidence only.

## 2026-12-13 — Carousels S-mode draw-function bug found/fixed; L verified unaffected

Owner spotted the final (S) segment's abnormal layout: vertical-like
stack with no art/panel and the filename at horizontal-caption
coordinates. Cause was fixture-side, not kernel: tour mode S preset
LAUNCHER_VIEW_LIST but walk_draw_center_ex fell through to
Draw_ModernLauncher_SD (the horizontal draw only; no view branching
inside it), with the LIST thumbnail workspace active so horizontal
scaled buffers were invalid. Production draws LIST via
Launcher_DrawListBodyFromCache(show_offset, file_select, 0) text rows
(main loop), so View mode = List on hardware shows rows -- not
reproducible as a kernel bug. Fixed S to DrawListBodyFromCache(...,0)
and re-recorded carousels (149 frames, 37.4 s). L (list-art) verified
unaffected: it already used DrawListBodyFromCache(...,1) (production
LIST_ART path) and its settled preview bbox x176..231 y92..151 matches
Launcher_GetListArtRect (172,92,60x60 Box/Bottom). The old shipped
carousels never included a plain-list clip (sources end at listart-B).
View->draw mapping + pitfall documented in docs/media/README.md and at
the LIST branch in native-menu-walkthrough.c. Do not call
Draw_ModernLauncher_SD with a list view active in any fixture.

## 2026-12-13 — List-art preview black canvas fixed (sentinel seed variants); EWRAM scratch crash

Owner spotted black side bars on the Space Marauder list-art preview
(the only demo game whose box PNG has transparent padding, 1440 px).
Cause: walk_seed_list_art_slot scales builder arrays directly,
bypassing loader DST1 tagging, while ScaleThumbToBox keys transparency
on the 0x8000 sentinel and the loader-path arrays store transparency
as 0x0000. First fix attempt (19.2 KiB EWRAM scratch copy converting
0 -> sentinel) crashed the title-mode ROM at boot ("Jumped to invalid
address" in mGBA): EWRAM BSS is full, and the added scratch overflowed
into the stack/heap area. Final fix: builder emits ROM-resident
*_sentinel variants (transparency 0x8000, black 0x0000) used by both
direct-seed paths (list-art slot, Start thumb); loader arrays
unchanged. Verified: Space Marauder preview margins now show theme
background, GG wordmark still solid, posters exact, both GIFs
re-recorded from rebuilt ROMs (menus 112f/44.3s, carousels 128f/37.3s).
Lesson recorded in docs/media/README.md (DST1 normalization bullet):
no RAM scratch copies of artwork in this fixture; scaler seeding uses
sentinel variants, loader paths use 0x0000-transparency variants.

## 2026-12-13 — Audit #2 cleanup (dead renderers, dedups, test hygiene)

Removed dead `Refresh_filename` (984 B IWRAM), legacy renderers, the
stale `Draw_ModernLauncher_SD_State` fork, helpwindow/setwindow2;
slimmed setwindow, removed the live-capture fixture trio, deduped
poll/progress/thumb-offset helpers, added `plugin-cache-lib.sh` for
7 build scripts, snprintf/help/spelling fixes. `make verify-ezfomegade`
PASS. Commit `c5c3183`.

## 2026-12-14 — Plugin roll correction (GBAmp3 v1.0.1, NGPGBA v0.6.4) republished

Reintegrated the new pogo.gba releases into the vendored trees
(`third_party/gbamp3` at `gbamp3-v1.0.1` `c08b1af` with the DSSMM
modifications reapplied; `third_party/ngpgba` at `ngpgba-v0.6.4`
`a8f7bf8`), plus the GBAvid/Image build-number pins and GBAvid
title casing (`d862e2e`). Lane build-script revisions bumped.
8.5.0 kernel assets replaced in place on the unchanged tags
(release notes: version digits adjusted, NGPGBA/GBAmp3 fix bullets
appended, asset-correction paragraph added) from source `f88307e`;
downloaded assets sha256-verified. Local verifier PASS for every
lane (Omega rerun after a parallel-make race in the NGPGBA plugin
build; standalone uncached build passes). Roll commit `f88307e`.

## 2026-12-14 — Latin-1 filenames, plugin ABI/PLUG fixes, test standardization, GBAmp3 v1.0.2 correction

- Latin-1 Supplement filenames (ñ, ë, Æ…) now round-trip through
  CP936 FatFs via private GBK pairs (0xF8A1+) and render with
  extended Latin glyphs in all language modes
  (`test-latin1-lfn` FatFs round-trip test).
- Plugin ABI strings are converted GBK→UTF-8 (deep/accented MP3
  paths reach GBAmp3 staging; `test-gbk-utf8-abi`), and a staged
  `/SYSTEM/PLUG` plugin now wins over built-ins per extension
  (`test-plugin-priority`).
- Verifier structure standardized across EZ lanes (parallel host
  suite, poll-based fixture waits, backgrounded full cppcheck);
  documented exclusions where features are absent (Omega NOR
  write-result family, BLUE NOR-catalog headers, DE-only
  launch-io/kernel-boot with lane equivalents). Times now:
  DE ~67s, Omega ~117s, BLUE ~107s, AIR ~151s.
- Rolled GBAmp3 v1.0.2 (`9889c1c`: depth-first staging search
  fixes subfolder albums missed on full cards — the
  /Music/Tool/Ænima failure, pogo.gba issue #2 — plus key latching
  and analyzer vblank updates). 8.5.0 assets replaced in place
  from `f030d80`; downloaded assets sha256-verified. Commits
  `6aa72184`, `4bee5f8a`, `5c600ca4`, `fb05e3ac`, `ee759e04`,
  `f030d807`.

## 2026-12-15 — LFN-first launch identity + untruncated ABI filenames; GBAmp3 v1.0.3/GBAvid v1.0.4 correction

- Launch/navigation paths now use LFN-first identity (alias only
  for truncated catalog names): SD plugins cannot open SFN-alias
  directory components (FR_NO_PATH), which broke staging for
  files under aliased folders. ABI filename is passed
  untruncated (≤47 chars) so preselection matches long names
  instead of the plugin's fallback landing on another album
  (hardware-confirmed on DE: /Music/A Perfect Circle/aMOTION).
  Ported from DE to Omega/BLUE; AIR already used LFN/slot
  identity for fitting names. Note: the previous correction's
  Omega asset was a stale pre-roll copy (project.py builds
  omega-port.gba, not ezfomega.gba); superseded by this one.
- Rolled GBAmp3 v1.0.3 (`895252b`: truncated-name staging no
  longer overwritten by fallback search, marquee pacing, ID3
  robustness) and GBAvid v1.0.4 (`2f94e12`: DFS card scan, name
  matching); DSSMM modifications reapplied (ID3 clamp adapted,
  SKIPPED status, Xing check; GBAvid play-error screen).
- 8.5.0 assets replaced in place from `869fe4d1` with condensed
  single GBAmp3/GBAvid correction note; downloaded assets
  sha256-verified. Verifier times now: DE 67s, Omega 124s,
  BLUE 121s, AIR 158s, SuperFW 344s clean-tree.

## 2026-12-18 — pogo.gba plugin roll; 8.5.0 asset refreshed in place

- Rolled the built-in plugins from pogo.gba (vendor commit `d9ac604f`):
  Satoru v1.13, GBAmp3 v1.0.9, GBAtxt v1.0.2, GBAvid v1.0.5 (unchanged),
  Image Viewer v1.0.4, NGPGBA v0.6.6, PCEAdvance v7.7.4, S8GBA v1.1.13 and
  Atari 2600 v0.3.18. Card, PogoShell-loader and save-state adaptations were
  retained; the FluBBa notices were corrected (only GBA_Shared is MIT).
- `make verify-ezfomegade` PASS in the 2026-12-18 five-lane release sweep
  (122s, clean `d9ac604f` tree); hosted isolated-kernel CI run
  `50351414346` succeeded. The 8.5.0 `ezkernelnew.bin` asset(s) were replaced in place
  (1,957,240 bytes; SHA-256 `45b6d0fee615b9720ec10b9880e958b9c14a2b2ef460a26832b33723508ac8ec`); the downloaded assets were verified
  byte-for-byte and the other release assets were preserved. Release
  notes were updated in `1f6826c2`. No hardware qualification is claimed.

## 2026-12-18 (second) — carousel press-vs-hold timing fix

- Replaced the adaptive repeat-delay math with fixed launcher timings: a
  10-frame press-vs-hold window and one step per full 5-frame carousel
  animation. This unifies folder and file carousel pacing (the removed
  delay depended on thumbnail-cache state) and removes the one-fifth
  scaling that rounded the 0-3 frame base to 0.
- Reverted `4d3b011b`: the 5-frame ease-out trajectory
  `{85, 158, 211, 243, 256}` is restored. Host timing tests enforce the
  fixed values and the trajectory. Source commit `3da55d69`.
- `make verify-ezfomegade` PASS (131s). Rebuilt 8.5.0 `ezkernelnew.bin`: 1,957,200 bytes,
  SHA-256 `c65fb9c8ee73f25b5903531d0db1b1ff1c11516c522c4e3a3dafe23a501b0b47`; in-place upload and downloaded verification follow the
  hosted CI run.

Update: the rebuilt asset above was uploaded in place and downloaded byte-for-byte; hosted CI run `50366729266` succeeded.

## 2026-12-18 (third) — pogo.gba roll: Atari 2600 v0.3.19, GBAmp3 v1.0.10, NGPGBA v0.6.4

- Rolled Atari 2600 to v0.3.19 (`75e1f1b`), GBAmp3 to v1.0.10 (`baf0aa3`) and
  NGPGBA to v0.6.4 (`e80820e`, upstream's renumbered rebuild from its verified
  v0.6.3 base). Three-way merges retained all DSSMM adaptations; the A26 lane
  build follows upstream's prototype.gba output. The built a26.gba is
  byte-identical to the official 0.3.19 release asset.
- `make verify-ezfomegade` PASS (105s); source commit `4c457320`. Rebuilt 8.5.0
  `ezkernelnew.bin`: 1,957,800 bytes, SHA-256 `831abc6cbe58fec40fd85a84305a5eddd28d57d83647de2dc1cd641b87758f2d`. In-place upload and downloaded
  verification follow the hosted CI run.

## 2026-12-19 (fifth) — NOR catalog recovery: exhaustive interruption sweep

- `tests/nor-catalog-recovery-host.c`: the primary-erase interruption loop
  now covers every byte boundary (was eight samples), and every header byte
  is flipped once to prove a corrupted header is never trusted as active.
- Audit finding: at cuts where the erased primary reads as a legacy raw
  catalog, an equal synthetic match count can prefer it by the documented
  tie rule; with realistic counts (erased primary has no matches) recovery
  selects the intact shadow, which the test now asserts. No kernel source
  changed; recovery and transaction host tests pass.

## 2026-12-19 (sixth) — corrupt-state inputs for the settings readers

- `tests/launcher-settings-readers-host.c`: added overlong values (64/130
  bytes), invalid UTF-8 and trailing CR/LF/TAB/NUL-adjacent cases. The
  differential run against v8.2.0 matches over 1,585 comparable cases with
  no overrun or behavior change.

## 2026-12-21 - Adversarial audit batch 1

- GBApatch.c: Check_pat rejects .pat files outside 304..MAX_pReadCache_size
  and short reads; iCount2 is clamped to EMax; Check_mde_file initializes
  find_the_mdefile and opens the file once; Get_spend_address rejects the
  unsigned underflow in the ldr pc-relative case.
- showcht.c: the CR removal now only drops an actual CR, so LF-only .cht
  values keep their last character.
- verify-ezfomegade PASS (129s).
- Remaining reported DE findings are tracked in docs/AUDIT-2026-12-21.md.
- Follow-up: the title-thumbnail slots are pitched by header+pixels now
  (prev/next no longer overwrite the previous image's tail) and the stale
  staging assertion uses the real offset. verify-ezfomegade PASS (146s).
- Follow-up: the wrap restore exception is now limited to list-like views, so
  a carousel entered from Settings with an out-of-range restored index is
  clamped instead of opening blank and unresponsive. verify-ezfomegade PASS
  (146s).
- Follow-up: returning to the NOR page from Start/Settings restores and clamps
  the saved NOR selection, and Boot_NOR_game refuses an out-of-range index.
  Previously a stale SD-page selection could index pNorFS unchecked.
  verify-ezfomegade PASS (140s).
- Follow-up batch: FAT16 chain end stops at 0xFFF7; alias display only when a
  name is actually truncated; scrolling compares display units; DrawPic honors
  its horizontal clip; Clear/ClearWithBG/DrawPic reject off-screen origins; the
  text surface clamp no longer treats zero as unlimited; the firmware update
  message prints the version byte; the Chinese font comment matches the code;
  the SETTINGS.TXT language comment lists Thai. verify-ezfomegade PASS (144s).
- Follow-up: a preamble cheat (before any [section]) now compiles under the
  implicit empty section name instead of being selectable but skipped.
  verify-ezfomegade PASS (144s).
- Follow-up: kernel-update source paths and plugin probe paths are rejected or
  skipped when they would be truncated (a truncated path can name a different
  existing file). The IME, NDS/VRAM, RTC and SD-write suspicions are dismissed
  with GBATEK/FatFs evidence in the audit document.
  verify-ezfomegade PASS (121s).
- Follow-up: the save paths that reuse pReadCache (Process_savefile and the
  file-manager save op) now invalidate the materialized background cache, so a
  returning launcher redraw cannot reuse stale bytes. The CP936 length-helper
  suspicion was checked: the helper matches the renderer's two-unit invalid-pair
  placeholder, differing only by one unit for a lone trailing lead byte.
  verify-ezfomegade PASS.

## 2026-12-22 - Game-load slowdown investigation

- Ruled out, with evidence: the PSRAM copy loop, Read_SD_sectors, the FatFs
  configuration and Process_savefile are byte-for-byte unchanged since
  v8.4.0; Slot-Advance's omega-de loader uses the same f_read + one page
  switch + DMA shape.
- Added a LOAD_PROFILE=1 build option that writes /LOADPHASE.TXT (launch
  phase frame counts: rts, pat, trim, copy, makepat, gbapatch) and
  /LOADPROF.TXT (copy read vs copy frames). Normal builds are unchanged;
  verify-ezfomegade PASS (131s).
- A profiling image is in hardware-test/ezfomegade/build-profile/; the
  next step is reading its output from a real launch.

## 2026-12-22 (second) - Fast/Manual engine selection

- Owner measured a 32MiB GBA game (Mother 3): ~25s with Boot engine "Fast"
  and ~8s with "Manual". The condition in the launch path was inverted
  relative to the labels (sel 0 = Fast took the CPU copy; sel 1 = Manual
  used the FPGA loader). The inversion is already present at v8.4.0.
- The launch condition now matches the labels: Fast (0) tries the FPGA
  SD->PSRAM loader through use_internal_engine and falls back to the CPU
  copy for unsupported games; Manual (1) forces the CPU copy.
- The load profiler also splits the FPGA handshake and the patch pass.
- verify-ezfomegade PASS (146s).
- Follow-up: the boot engine defaults to Fast (FPGA loader) when no valid value is stored.

## 2026-12-23 - Shared PogoShell harness -Werror fix

- Removed the unused `u32 res` from `Check_file_type`; the shared harness
  compiles that extracted function with `-Wall -Wextra -Werror`, so the
  isolated-kernel policy job failed at `ba1b1cad`.
- `make check-agent` PASS (including `harnesses/test-shared-pogoshell.py`) and
  `make verify-ezfomegade` PASS (156s, container dev toolchain). The built DE
  kernel is 1,965,856 bytes and its bootloader extraction hash matches the
  published package. Software only; no hardware claim.

## 2026-12-23 - NOR popup cleanup and write progress

- The write-progress band above the bar was a divide-by-zero: a ROM under one
  128 KiB block gave a zero total, and the 32-bit fill width overflowed across
  the panel. `progress_blocks` now rounds up and the bar guards a zero total.
- The `Writing...` panel drops the numeric percentage and panel-row restores.
  It shows the title at the top, the game thumbnail in the middle and the bar
  at the bottom with padding; the bar repaints only its own 96x8 area.
- Please-wait panels extend the frame by one pixel and no longer leave the
  A/B hints visible after the choice.
- test-nor-write-progress.sh covers the zero total, bounded fill and
  percentage dedup. `verify-ezfomegade` PASS (158s). Software only; no
  hardware claim.

## 2026-12-23 (third) - NOR popup follow-up

- Reverted the one-pixel framed panel: it made the popup border thick and did
  not remove the upper-left artifact. The panel keeps its original thin frame.
- The Writing panel's art load now runs before `gfile` is opened. The
  thumbnail path shares `gfile`, so loading it after `f_open` broke the NOR
  write with a File error.
- The garbled band above the bar was the panel-row restore reading
  `gImage_MENU`, which is materialized in `pReadCache` - the same buffer the
  write loop overwrites with ROM data. The restore and percentage text stay
  removed.
- Added test-nor-write-popup-host.sh: real `Loadfile2NOR` with mock FatFs and
  flash for 32 MiB, 1,326,620 bytes, sub-block, exact-block, partial-block and
  multi-block files. It asserts a bounded bar, no percentage text, no panel-row
  restores, art cached before open and drawn before progress.
- `verify-ezfomegade` PASS (176s). Software only; no hardware claim.

## 2026-12-23 (fourth) - Materialized menu image invalidation

- `Loadfile2NOR` now invalidates the materialized popup image before reusing
  `pReadCache` for the write loop. The cache generation mechanism then
  re-decodes the panel instead of drawing ROM data as the frame.
- test-nor-write-popup-host.sh asserts the invalidation happens after the
  panel/art draw and before the first progress update.
- `verify-ezfomegade` PASS (186s). Software only; no hardware claim.

## 2026-12-23 (fifth) - NOR write art source

- The Writing panel now reuses the thumbnail the browser already resolved
  (`launcher_cache_selected`) and copies it out of `pReadCache` into the shared
  thumbnail workspace before the popup image can be materialized. A path
  lookup remains only as a fallback when the cache is invalid. This avoids the
  dark NOTFOUND placeholder seen on hardware.
- EZ native preview scene 14 now stages the real cache/art draw so the popup
  art path stays covered.
- `verify-ezfomegade` PASS (198s). Software only; no hardware claim.

## 2026-12-23 (sixth) - NOR wait panel repaint

- Please-wait panels for delete/format now repaint the browser body from the
  active background before drawing the panel, so list rows no longer peek
  above or below the frame (the upper-left artifact in the owner photo).
- The Writing panel reuses the browser's resolved thumbnail cache and copies
  it out of `pReadCache`, avoiding the dark NOTFOUND placeholder.
- EZ native preview scene 14 mirrors the wait panel for visual coverage.
- `verify-ezfomegade` PASS (193s). Software only; no hardware claim.

## 2026-12-23 (seventh) - Full-stack NOR write preview

- Added a native mGBA scene that runs the real `Loadfile2NOR` against a
  generated virtual-SD ROM and matched browser artwork. `DSSMM_NOR_MOCK`
  replaces only the card/flash primitives (block erase, 32-bit program,
  NOR ID, PPB erase, catalog persist and FatFs) for the preview.
- The preview asserts the Writing panel rendered chromatic game art into
  VRAM and the saved capture, and that the wait panel leaves no row fragments
  above its frame.
- The ROM handle is closed while the thumbnail loads and reopened for the
  write loop, so the art path cannot clobber the open file.
- `verify-ezfomegade` PASS (223s). Software only; no hardware claim.

## 2026-12-23 (eighth) - Uniform popup frame and VRAM-staged write art

- The popup frame ring is repainted opaquely after `DrawPic`, so colour-key
  transparency can no longer let the list show through as a thicker top-left
  edge. `test-popup-button-hints-host` asserts the full ring.
- The NOR write art is scaled once into idle upper VRAM (`0x06014000`) before
  the popup image is materialized, then copied to the panel. This survives
  `Launcher_ResetThumbCache` and `pReadCache` reuse.
- The native mGBA NOR write scene now verifies the captured PNG pixel-for-pixel
  against the seeded source thumbnail, and the wait-panel capture has no row
  fragments above its frame.
- `verify-ezfomegade` PASS (229s). Software only; no hardware claim.

## 2026-12-23 (ninth) - Delete wait panel mirrors writing

- Delete now shows the title's game art and a block progress bar, with the
  title shortened to `Deleting...`.
- `NOR_DrawWaitProgress` reuses the bounded write bar.
- The art is cached from the NOR entry's filename and stored art path before
  the erase.
- `nor-delete-title-host` asserts monotonic progress and a stop at a failed
  block; native preview scene 14 mirrors the panel and its capture is checked.
- `verify-ezfomegade` PASS (197s). Software only; no hardware claim.

## 2026-12-23 (tenth) - NOR panel frame and end-to-end captures

- The NOR panel now draws two one-pixel concentric rectangles with a one-pixel
  theme-fill gap, matching the horizontal carousel filename panel without
  corner blocks. Its background uses one-pixel theme stripes.
- The real-kernel mGBA pipeline passed write, delete, format-confirm and
  format-go. Write/delete artwork matched exactly; the confirmation text
  measured x=120.0/y=80.5; format-go recorded one chip erase.
- `make verify-ezfomegade` PASS (247s). The 1,966,920-byte kernel was copied
  byte-for-byte to the local test package with seven captures and four
  summaries: `hardware-test/ezfomegade/nor-e2e-2026-12-23/`.
  Evidence and hashes: `docs/nor-e2e-2026-12-23.json`.
- Software/emulator evidence only; no physical-card qualification. Work
  remains uncommitted on HEAD `0dffd7d6`; no commit or push was made.

## 2026-12-24 - Game boot menu panel test build

- The GBA game boot menu now uses the NOR popup's double frame and fine
  striped fill. Its moving selection rows use the shared interior-only
  restore; the save-type value redraw also uses the same panel fill.
- The linked-kernel mGBA `boot-menu-walk` and popup host test pass. A local
  1,966,960-byte `ezkernelnew.bin` is ready at
  `hardware-test/ezfomegade/game-boot-menu-2026-12-24/`; its SHA-256 and
  capture are recorded in `docs/game-boot-menu-2026-12-24.json`.
- The complete verifier's first attempt stopped at mGBA/Xvfb window
  discovery; a rerun under outer Xvfb is outstanding. Do not treat it as a
  full-verifier pass. No commit or push; no hardware qualification.

## 2026-12-24 - System browser file-row lookup scope

- `/SYSTEM` already forces plain-list rendering, but each file row's
  favorite check could resolve every unrelated saved favorite through
  FatFs. It now skips resolution across the `/SYSTEM` namespace boundary
  while retaining same-namespace and ordinary alias recovery. File thumbnail
  loading also explicitly bypasses game-art lookups for `/SYSTEM` files.
- The focused host policy test and linked-kernel mGBA scene 12 pass. Evidence:
  `docs/system-browser-lookup-2026-12-24.json`. A full-verifier attempt was
  interrupted after its container was left with Xvfb but no `make` process;
  no full-verifier pass is claimed. No physical-card qualification. Work
  remains uncommitted on HEAD `0dffd7d6`; no commit or push.

## 2026-12-23 (eleventh) - NOR row restore and format frame continuity

- Vacated NOR menu selections now restore the theme's one-pixel horizontal
  stripe pattern inside the panel only; row repaint cannot overwrite either
  concentric frame stroke or its light gap.
- The linked-kernel mGBA menu-walk confirms both vacated rows retain the
  one-pixel stripe pattern. The format-go capture checks both frame strokes
  and gaps at every progress-bar row; all five NOR pipeline scenarios pass.
- `make verify-ezfomegade` PASS (264s). Updated local kernel and eight captures
  are packaged at `hardware-test/ezfomegade/nor-e2e-2026-12-23/`; evidence:
  `docs/nor-e2e-2026-12-23.json`.
- Software/emulator evidence only; no physical-card qualification. Work
  remains uncommitted on HEAD `0dffd7d6`; no commit or push was made.

## 2026-12-24 (second) - Clean verification and integration

- Lane work committed on `ezfomegade` at `a2387299` (previous code commit
  `f5a5e0c9`; wrap host-test extraction fix in `a2387299`). On the clean lane
  tree, `make verify-ezfomegade` PASS (166s; log sha256
  `83bdb3c72db75ae6c4246c20e63cfed1eb06d8947aa9a241764ddfda2784ef6e`).
  The focused system lookup, popup hints and wrap-system host tests pass;
  linked-kernel mGBA scene 12 passes.
- All six linked-kernel NOR scenarios pass: `write`, `delete`, `menu-walk`,
  `boot-menu-walk`, `format`, `format-go`. The production kernel is
  1,966,992 bytes (130,160 bytes below 2 MiB, SHA-256
  `3dd6eeefbe5e9345f30f44aa8534abb950651286c0d2b20e176c8f30ac29c6b5`) and
  was copied byte-for-byte to the refreshed local package at
  `hardware-test/ezfomegade/game-boot-menu-2026-12-24/`.
- Evidence files updated: `docs/system-browser-lookup-2026-12-24.json` and
  `docs/game-boot-menu-2026-12-24.json`. Software/emulator evidence only; no
  physical-card qualification.

## 2026-12-24 (third) - Harness hardening and final integrated verification

- Serialized DE Xvfb fixtures with a build-local `flock` and replaced
  `xdotool search --sync` waits with bounded polling so transient X errors
  cannot abort a valid capture. Commits `da1cafed` and `eee4ff11` were merged
  into `dssmm` and synced to all five lanes at `e0541158`.
- On clean integrated tree `e0541158`, `make verify-all` passes all five
  lanes; DE verifier PASS (199s; log sha256
  `b72e6cf2c48b8ae650db1f6eef526b59fd7ba23dec58d5d6f5e2b1c51aa71b71`).
  Linked-kernel mGBA scene 12 and all six NOR pipeline scenarios pass.
  Local package refreshed at `hardware-test/ezfomegade/game-boot-menu-2026-12-24/`.
  Software/emulator evidence only; no physical-card qualification.
## 2026-12-29 — v8.5.0 release refreshed in place

- Published the current ezkernelnew.bin candidate from source `3c135fbaca7e17d53f58f991ba0968bd966afe69`; make verify-ezfomegade PASS (195s). Hosted isolated-kernel run `52678812085` passed.
- Downloaded replacements match local candidates byte-for-byte; firmware SHA-256 `4856090d7c14741abb93b7448b3d6014f29f53ec11cc0c02688d25b05dc05914`. The release ID and tag were retained. Notes are synchronized from the live release body and the plugin roll is dated 2026-12-29.
- Software evidence only. No new physical qualification is claimed.

# ezfblue cold-start handoff

Purpose: current state for the newer OMEGA DE B / BLUE lane. Read root
`AGENTS.md` and [`docs/AGENT-QUICKSTART.md`](../docs/AGENT-QUICKSTART.md) first;
this file replaces the pre-compaction chronological handoff.

## Current state

- BLUE now dispatches the canonical ordered 33-test EZ core before lane-owned
  checks. The full verifier passed in 115s on the dirty integrated worktree
  based on `90afc3f22e66` (36 software/UI suites); software evidence only.

- Redundant GUI-only host tests were removed across the OMEGA family lanes:
  the launcher art-border/art-style-policy, popup-button-hints,
  NOR format-progress, NOR write-progress and NOR write-popup host tests, plus their
  orphaned `tests/*.c` fixtures. Functional launch/menu/settings/save/plugin,
  carousel, marked-artwork and NOR write/delete-result tests remain; the
  explicit BLUE suite list (`scripts/test-blue-ui.sh`) was updated accordingly.
  `test-system-path-lookup-host.sh` was also replaced with a real behavioral
  host test (mirroring DE) and wired into the BLUE suite. Added
  `test-kernel-size-guard-host.sh` around the production code-size boundary;
  modified `targets/blue/source/draw.c` carries a file-start DSSMM attribution
  header.

- Unpublished plugin-refresh candidate (2026-12-17): updated vendored
  source pins/builds for Satoru v1.13, GBAmp3 v1.0.8, GBAvid, NGPGBA,
  GBAtxt and Atari 2600. Full `make verify-ezfblue` passed (228s;
  `build/verify-ezfblue.log`) before plugin evidence notes were updated.
  The public asset is unchanged pending the authorized in-place replacement.
  Software evidence only; hardware untested.

- Published checkpoint (2026-12-17): the v8.5.0-blue asset was replaced in place from source `4ed4d8e5`; full local and hosted lane checks passed and the downloaded asset matched. Carousel artwork repeat delay is one-fifth of its prior duration; plain-list timing is unchanged. Plugin roll: GBAtxt v1.0.1 and Atari 2600 v0.3.18. Hardware untested. See `docs/releases/v8.5.0-blue-publication.json`.

- Development checkpoint (2026-12-16, commit `7eee48b1`): thumbnail
  carousel key-repeat delay is divided by five; the existing 1–3 frame waits
  become zero at GBA frame granularity. Plain-list delay is unchanged. Focused
  delay test and full `make verify-ezfblue` pass (146s). Software only; no
  hardware claim.
- Plugin roll (2026-12-11): PCEAdvance v7.7.3 (fixes the 8.5.0
  Bloody Wolf/Bomberman '93 black video), Image v1.0.3, Satoru
  v1.02, plus new built-in GBAmp3 v1.0.0 (type 15, `.mp3`).
  Kernel 2,071,136 bytes (26,016 below the 2 MiB limit);
  `make verify-ezfblue` PASS. Owner hardware retest requested.
  See `PROGRESS.md` and `docs/plugins/GBAMP3.md`.
- 8.5.0 in-place correction (2026-12-10): PCEAdvance updated to v7.7.2
  (pogo.gba release; v7.5 menu-exit crashed/corrupted kernel state),
  PocketNES bootmode restored to 5 (preserve EWRAM; regressed to 3),
  Send_FATbuffer/Save_info hardware polls restored to unbounded waits
  (bounded bail could unset the FAT window / abort flash writes).
  Version stays 8.5.0; release assets replaced in place. Hardware
  confirmation pending owner retest.
- Boot error band (2026-12-09): SD-init failure text now draws on a cleared
  band (`Clear(0, 16, 240, 34, 0x7FFF, 1)`) instead of over the packed splash
  health-warning text in the same y=20/33 band, which rendered overlapping
  and unreadable. Verified with the boot harness under startup SD faults
  (`--sd-fault-mode 2`): error lines legible. Mirrors the ezfair fix.
  See `PROGRESS.md`.
- Built-in GBAvid + S8GBA + NGPGBA (2026-12-09): GBAvid (type 10,
  `.agv`), SEGA 8-bit (type 13, `.sms/.gg/.sg/.sc/.col`) and NeoGeo
  Pocket (type 14, `.ngp/.ngc`) embedded from the shared vendored
  sources, joining Satoru/PocketNES/Image/A26/PCE. Satoru pin refreshed
  to pogo.gba `main` `4e24e7f`. Existing per-extension system icons
  reused. Kernel 2,003,680 bytes. Native-launch mGBA cases +
  payload tests + verifier PASS. See `docs/plugins/GBAVID.md`,
  `S8GBA.md` and `NGPGBA.md`.
- Adversarial audit fixes (2026-12-09): compile-time saveMODE table bound,
  cheat value-buffer NUL termination in showcht.c (+ dead Get_KEY_val
  guard), vsnprintf in DEBUG_printf. Folder Shell sort and NOR policy
  bounds were already in place (verified, no change). Boot fault capture
  + verifier + mGBA fixtures PASS; see `PROGRESS.md`.
- Built-in PCEAdvance (2026-12-09): `.pce` files launch the embedded
  FluBBa PCEAdvance ROM (pce.gba, 47,836 bytes, vendored in
  `third_party/pceadvance`, sha256-pinned by
  `scripts/build-pceadvance.sh`) as plugin type 12 with bootmode 3
  ROM entry (boot.s self-copies RO/RW to RAM). The upstream
  `pce.mb` RAM image was tried first and white-screened/hung on
  hardware. Kernel 1,848,728 bytes (248,424 below the 2 MiB limit).
  `make verify-ezfblue` passes incl.
  `tests/test-pceadvance-payload.py` and the native-launch
  `pce-plugin` case; software only, no hardware claim.
  See `docs/plugins/PCEADVANCE.md`.
- Built-in image viewer (2026-12-08): pogo.gba JPG/BMP/GIF/PNG plugin
  (`third_party/image`, pinned `c257938`) embedded like Satoru/PocketNES;
  `.jpg/.jpeg/.png/.gif/.bmp` are plugin type 9 with the `icon_IMG` system
  icon (png/gif added). Compact payload 2,116,136 bytes (9,428 below the
  stock-size seal). `make verify-ezfblue` passes incl. the payload and
  native-launch `image-plugin` cases; software only, lane hardware-untested.
  See `docs/plugins/IMAGE.md`.
- .mb wrap-load cap fix (2026-12-09): same 310,044-byte `pce.mb`
  "File error" regression as DE; mode-2 gate raised to 0x80000
  (2x EWRAM wrap-load). Verified by linked-handoff wrap case +
  `pce-mb-plugin` fixture + full verifier. See `docs/plugins/MB-PLUGINS.md`.
- Interaction-background reclaim + built-in Atari 2600 (2026-12-08):
  MENU/SET/START backgrounds LZ-compressed like DE (boot SD backgrounds
  raw; SWI 0x11 materialization -- this lane's legacy LZ77UnCompWram is
  the SWI 0x12 cart variant), funding built-in A26 v0.3.14 as plugin
  type 11. Compact payload 1,819,664 bytes (305,900 below the
  stock-size seal). `make verify-ezfblue` passes incl.
  `tests/test-a26-payload.py` and native-launch `a26-plugin`;
  software only, lane hardware-untested. See `docs/plugins/A26.md`.
- Video icon: new film-strip `images/icon_video.png/.h` is the
  default file icon for `.agv` files (`Launcher_GetFileIcon`).
  `.agv` playback itself still launches a user `/SYSTEM/PLUG/agv.*`
  plugin (no built-in GBAvid on this lane; SuperFW bundles it).
  `make verify-ezfblue` passes (software only).
- Release: **8.4.2, normal release** (`v8.4.2-blue`, source `0667532b`); the tagged image passed local and hosted software gates.
- All downloaded release assets matched staged bytes; publication evidence: `docs/releases/v8.4.2-blue-publication.json`.
- Hardware: BLUE remains physically untested; the sealed image still needs updater verification.
- GB/GBC core: Merkin's Mix Satoru v0.99-rc1 (pogo.gba `ezflash` build)
  replaces the previous unvarianted build from the older Excalica base.

## Next actions

1. Obtain BLUE hardware coverage when the owner can test.
2. Preserve the sealed stock-size image and official-FPGA-update requirement.
3. Keep save/transfer/reset protocols separate from DE and Original OMEGA.

## Build and verify

```sh
make ezfblue
make verify-ezfblue
```

Output is log-first: the full transcript is in repository-root
`build/verify-ezfblue.log`; `DSSMM_VERBOSE=1` streams it.

## Evidence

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
  [historical generator](https://github.com/voluptuary/dssmm/blob/7fb2d0fd787f66bd37e6ad5dc24ffd4d8646a92c/ezfblue/scripts/generate-help-backgrounds.py), materialized into the file-cache
  buffer on Help entry; pixels identical). Development kernel image
  2,062,984 bytes. `pocketnes-plugin` launch-fixture case passes with
  `f_stat` always missing (see `docs/plugins/POCKETNES.md`).
- 2026-12-08 Built-ins refreshed from pogo.gba `main` (`3afa421`):
  Satoru `ezflash` (167,988 bytes; third-audit sram fix `5ac91cb` on
  rc3) and PocketNES (179,824 bytes; third-audit SRAM chain bounds
  `4717f1e`). `make_pogoshell_arguments` also appends the selected
  file's full path as a bounded third ABI string (BLUE port of
  SuperFW PR #34) so the refreshed GBAvid plays oversize files
  directly by path; older plugins stop at the second string.
  `make verify-ezfblue` passes; hardware remains untested.
- 2026-12-07 Built-in payloads refreshed from pogo.gba `main`
  (`d0bbdaf`): Satoru v0.99-rc3 `ezflash` (167,972 bytes, SHA-256
  `7cfdefce…`) and PocketNES (179,752 bytes). Our RTCSUPPORT=0 guards were
  reapplied to the new Satoru tree (still required upstream). Payload
  host test now also covers loader case 8.
- `docs/blue-sd-launch-validation.json` — SD-launch and native cases.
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

## 2026-12-12 — Built-in music/video default art unreachable on BLUE (fixed)

Same ordering bug as DE: Launcher_LoadThumbnailForPath returned the
NOTFOUND placeholder as a successful load for launchable files,
making the media fallback in Launcher_LoadThumbDataForIndex
unreachable, so .mp3/.agv showed NOTFOUND instead of the embedded
default art. Fix: call Launcher_LoadDefaultMediaArt inside
Launcher_LoadThumbnailForPath after the CUSTOM/<ext>.bmp check and
before the NOTFOUND fallback. make verify-ezfblue PASS (native mGBA
launch fixtures incl. gbamp3/gbavid). Gap: no pixel screenshot of
the default art through the production loader (preview fixture
bypasses the loader; launch fixture auto-launches before capture);
BLUE remains hardware-untested.

## 2026-12-12 — Uploaded media masters, DST1 header, popup-restore fix, audit

- Owner-uploaded music/video masters regenerated into the embedded blobs
  (sentinel-encoded transparency); the embedded loader now marks video art
  DST1 so carousel motion treats sentinel sprocket holes as transparent.
- Fixed the launch-error panel artifact: SD/NOR launch-failure returns now
  set `launcher_restore_popup_region` so the panel region is restored on
  redraw instead of leaving its top bar/margins while scrolling.
  `make verify-ezfblue` PASS; hardware remains untested.

## 2026-12-13 — Audit #2 cleanup (dead code, dedups, fail-closed fixes)

Post-8.5.0 dead/redundant-code audit: removed dead IWRAM/ROM functions
plus dead headers/TUs, shared `nor_poll.h` bounded `NorPollStable`,
snprintf/Save_SET/fail-closed fixes, `EzFpgaWrite` dedup; IWRAM gap
grew 2032 -> 3496 B. `make verify-ezfblue` PASS. Commit `fddf642`.
BLUE remains hardware-untested; closest harness is the native mGBA
fixtures in the verifier.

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
- `make verify-ezfblue` PASS in the 2026-12-18 five-lane release sweep
  (95s, clean `d9ac604f` tree); hosted isolated-kernel CI run
  `50351414346` succeeded. The 8.5.0 `ezbluekernel.bin` asset(s) were replaced in place
  (2,124,252 bytes; SHA-256 `748160ff392e6544b852ef5c491e4821834e3c145f9ef8e55e45fe587060ee6c`); the downloaded assets were verified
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
- `make verify-ezfblue` PASS (113s). Rebuilt 8.5.0 `ezbluekernel.bin`: 2,124,252 bytes,
  SHA-256 `1dd4293c717ccb2e913c5a307b43672561bbf79a2f0f125d951a32103abf15db`; in-place upload and downloaded verification follow the
  hosted CI run.

Update: the rebuilt asset above was uploaded in place and downloaded byte-for-byte; hosted CI run `50366729266` succeeded.

## 2026-12-18 (third) — pogo.gba roll: Atari 2600 v0.3.19, GBAmp3 v1.0.10, NGPGBA v0.6.4

- Rolled Atari 2600 to v0.3.19 (`75e1f1b`), GBAmp3 to v1.0.10 (`baf0aa3`) and
  NGPGBA to v0.6.4 (`e80820e`, upstream's renumbered rebuild from its verified
  v0.6.3 base). Three-way merges retained all DSSMM adaptations; the A26 lane
  build follows upstream's prototype.gba output. The built a26.gba is
  byte-identical to the official 0.3.19 release asset.
- `make verify-ezfblue` PASS (93s); source commit `4c457320`. Rebuilt 8.5.0
  `ezbluekernel.bin`: 2,124,252 bytes, SHA-256 `d799bc9222d4798c758ef0fb4c4bf256d4c0d646b3197408d2d9a3db8195d06e`. In-place upload and downloaded
  verification follow the hosted CI run.

## 2026-12-21 - Splash artwork

- Replaced images/SPLASH.png with the owner's SPLASH-DSSMM artwork from
  docs/media and regenerated images/SPLASH.h and
  targets/blue/source/launcher_splash_lz.h: 9,208 packed bytes with an
  exact 76,800-byte round trip.
- verify-ezfblue PASS (166s). Software evidence only.

## 2026-12-21 - Ported DE audit fixes

- showcht.c: remove only a real CR from cheat values (LF-only files kept
  their last character).
- GBApatch.c: guard the pc-relative address underflow.
- verify-ezfblue PASS (164s).
- Follow-up: a preamble cheat (before any [section]) compiles under the implicit empty section name, matching DE.
- Follow-up: draw.c rejects off-screen origins and honors the horizontal clip; the FAT16 chain walk stops at 0xFFF7. verify-ezfblue PASS (185s).

## 2026-12-21 - Adversarial audit batch 2

- Theme background fast path also checks the image, not only the top-strip
  index; CP936 display clipping scans complete pairs and only when the name
  was truncated; resume/quick-launch identity accepts the LFN or the alias.
- Cheat parsing reserves the value-buffer terminator and resets the value at
  each separator; a pending address alone still commits (address-only rows
  are intentional); .pat files need a complete header; the .mde file is read
  from SYSTEM/SAVER like it is written.
- verify-ezfblue PASS (167s).
- Follow-up: alias flag only on real truncation, pCHEAT bound matches, corrupt patch count rejected, reset-table sentinel checked, .mde result kept, thumbnail loads invalidate the background, empty-folder delete prompt bounded, 3-line title row aligned. verify-ezfblue PASS (185s).
- Follow-up: the Fast/Manual boot-engine condition matches its labels (Fast uses the FPGA loader when supported).
- Follow-up: the boot engine defaults to Fast (FPGA loader) when no valid value is stored.
## 2026-12-29 — v8.5.0 release refreshed in place

- Published the current ezbluekernel.bin candidate from source `3c135fbaca7e17d53f58f991ba0968bd966afe69`; make verify-ezfblue PASS (121s). Hosted isolated-kernel run `52678812085` passed.
- Downloaded replacements match local candidates byte-for-byte; firmware SHA-256 `d799bc9222d4798c758ef0fb4c4bf256d4c0d646b3197408d2d9a3db8195d06e`. The release ID and tag were retained. Notes are synchronized from the live release body and the plugin roll is dated 2026-12-29.
- Software evidence only. No new physical qualification is claimed.

## 2026-12-30 — shared EZ patch-file directory

- BLUE per-ROM `.pat` reads and writes now use `/SYSTEM/PATCH`, matching
  OMEGA DE and Original OMEGA. Added a focused directory-path regression to
  the lane verifier.
- Focused test and full `make verify-ezfblue` passed (120s). Software evidence
  only; BLUE hardware remains untested.

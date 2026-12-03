# superfw cold-start handoff

Purpose: current state for the independent SuperCard SD/Lite/Chis lane. Read
root `AGENTS.md` and [`docs/AGENT-QUICKSTART.md`](../docs/AGENT-QUICKSTART.md)
first; this file replaces the pre-compaction chronological handoff.

## Current state

- Development feedback checkpoint: the GBA load popup uses wider outward
  arrows with inverse L/R glyphs fully inside them, and centered titles for all
  three tabs. The segmented circle is reverted. An A-key selection shows the
  normal progress panel immediately before SD game/header/save work. The
  pending-save screen uses the selected theme and List/Title/Box artwork while
  preserving save-before-SRAM-test order; NDS keeps its text message path.
  Build 1033 source `33d4f3cd42ba96fb22fbed67def1a92b062aef07` passed
  `python3 scripts/agent-flow.py verify superfw` on SD/Lite/Chis; software-only
  images are staged under `hardware-test/superfw/build1033/`. Builds 1029 and
  1027 remain unchanged.
- The horizontal Title mGBA render fixture improved from 564,321 to 533,758
  synthetic cycles/frame (5.4%). Pixel-exact background/artwork tests and
  navigation/feedback checks pass. This measures rendering, not physical
  button-to-launch latency or SuperCard behavior.
- Recent browsing now supports List, Horizontal and Vertical modes through the
  shared carousel/cache, with eight list rows starting below the 19px top bar.
  Pending-save Title/Box art is scaled to a 60px-high viewport, starting at
  y=63 after a 5px downward shift. Production mGBA captures and pixel checks
  pass in both themes, including D-pad selection and first-row bounds. The EZ
  startup splash is deferred: its ~31KB compressed asset exceeds Build 1043
  SD's 512-byte headroom. No hardware result is implied.
- Previous candidate: clean Build 1043 from `821daea9458e28012292c1764934dfea47c174d8`.
  The all-board verifier passed in 1,259s; candidate images, hashes, manifests,
  integrity report and log are under `hardware-test/superfw/build1043/`.
  SD/Lite/Chis images are 523,776 / 505,344 / 1,880,576 bytes. Build 1033 and
  its evidence remain unchanged.
- The verifier now builds SD/Lite concurrently in isolated local worktrees on
  clean matching checkouts; dirty/mismatched trees stay sequential. An earlier
  offline verifier passed in 1,064s at source `55da649`, and Build 1048 passed
  three-board identity/integrity checks. Build 1043 was still the staged
  package at that checkpoint.
- Save recovery now flushes deferred DirectSave byte writes and pending
  SRAM-save sentinels before any SRAM reuse; write errors preserve recovery
  state and block the transition. Startup and the SRAM battery diagnostic use
  the same protection. The synthetic regression and clean all-board verifier
  passed at `9e2a1b938fd718ce8b0da34429ea511ca2abe888`; Build 1054 images,
  manifests, hashes and verification log are under
  `hardware-test/superfw/build1054/`. The package includes no ROM.
- Current local hardware-test candidate: Build 1079 from
  `fadcc9bff318d10ffe53d2dbd12a2733134a8cb3`. Exact-size/read checks protect
  128KiB Flash save loads, full SRAM images are verified before rotation, and
  DirectSave remains available for 128KiB Flash. The full release verifier
  passed; a source/build-number race in its first SD output was caught, that
  image set was rejected, and a clean three-board matrix then passed in
  isolated SD/Lite worktrees with Chis in the primary checkout. Candidate
  images, manifests, checksums, logs and test steps are under
  `hardware-test/superfw/build1079/`, with no ROM. SD/Lite/Chis images are
  518,656 / 506,880 / 1,880,576 bytes.
- The owner reports the Emerald corruption still reproduces on Build 1079 with
  Chis and DirectSave (`Load`, `Automatic`, `Database`). The reported sequence
  played Pokemon Blue through Satoru 0.9-rc1 between Emerald loads. If the owner
  exits or power-cycles without making a new Emerald save, the previous save
  loads on the next attempt. This does not establish that the SD save file was
  overwritten or identify the failing stage; the exact Chis revision, plugin
  filename, and diagnostic log were not provided. Build 1079 is not a proven
  fix or a public release update; see `docs/build-1079-validation.json`.
- Build 1075 also reproduced the warning while forcing SRAM conversion for
  128KiB Flash; its tested board was not provided.
- The published Build 1070 remains available; its Emerald report also lacks
  the tested board and selected save policy.
- Previous diagnostic candidate: Build 1068 from
  `84d79ca8418a88f795b41a3616b8e8829053243f`. It records save mode and
  recovery state in `/SYSTEM/superfwlog.txt`; the owner reported that the
  corruption still reproduces, but the board, save mode and log were not
  provided. Its image and evidence remain under
  `hardware-test/superfw/build1068/`.
- Previous candidate: Build 1065 from
  `fe7d2ac6e2233ea5e02b4ef83287be1d1e100674`. It fixes the independent
  128KiB chip-erase bank-window defect, but the owner reports that the Emerald
  title-transition corruption still reproduces. Board and save mode were not
  identified; see `docs/build-1065-validation.json`.
- Previous candidate: clean Build 1058 from
  `71743abeae18736b540a43973f5c9e59354588d1`. Its launcher/browser navigation
  tests, candidate integrity, and both-theme screenshots remain historical
  evidence.
- Six production mGBA screenshots (ROM information, Patching, Loading in Light
  and Dark) verify arrow colors, glyphs and bounds; see
  `build/mgba/load-popup-theme-{6,7}-screen-{4,5,6}.png`. Six more verify
  pending-save List/Title/Box artwork and panel bounds in both themes; see
  `build/native-settings/visual-pending-save-theme{6,7}-{list,title,box}.png`.
- Release: **8.4.3 Build 1070, normal release** (`v8.4.3-superfw`); firmware source `35ef5ef`, tag still points to `dcc53bc`. All-board local verification passed; hosted SuperFW and integration runs `46983923343` and `46986149177` passed.
- All three downloaded firmware assets match Build 1070; folder art and license assets were preserved. The release body warns that the Emerald save issue still reproduces, with board and save mode unknown. See `docs/releases/v8.4.3-superfw-publication.json`; Build 928 (`v8.4.2-superfw`, source `4093e38`) remains historical.
- Hardware: Only earlier Build 822 has board-identified owner Chis functional
  observations. The Build 1079 Chis/DirectSave report documents a failure, not
  qualification or a confirmed root cause. The Build 1070 report did not
  identify board or save mode. Host tests and CI do not establish physical save
  retention or card compatibility.

- Base: upstream SuperFW 0.23; DS Style 19px top bar with Steel color and Default/Dark order. Start clock corners reach the 19px bar bottom, all seven accents persist, and the empty-Recent slot now uses the `GBA` missing-art placeholder. Native SD folder and multi-system artwork scenes are software fixtures only.
- Development checkpoint: Start selection now expands/contracts between the
  five panel bounds over eight frames; Artwork Off retains the `GBA` fallback
  in populated Recents. Source `bad2587` passed local all-board verification;
  follow-up `d4f46a5` keeps the motion gate dependency-free and hosted CI run
  `46334469636` passed. No new physical result or public release.
- Settings home now slides and contracts the selected row during category
  navigation. Source `584e70f` passed local all-board Build 950 verification;
  a linked Chis mGBA two-press recording showed 17 distinct selection-region
  frames. Hosted CI run `46338001601` passed; integration and the next
  numbered hardware-test package are pending.

- Recovered the interrupted Interface selection motion and browser preview
  fixture after the workspace crash. The restored preview runs the production
  render path; see the Interface checkpoint in `PROGRESS.md`.
- Development builds now bundle Satoru on SD, Lite and Chis. Both Acid2 ROMs
  ran through all three linked board loaders and mGBA controls checks.
  All three flash budgets pass; see `docs/plugins/SATORU.md`.

## Next actions

The global default prefers DirectSave (`autosave_prefer_ds=1`), but per-ROM
settings and load options can override it. DirectSave writes flash data to a
contiguous SD save file; only the unfinished 512-byte flash-byte cache remains
in battery SRAM and is flushed before startup or SRAM reuse. SRAM conversion
stages the full save across two 64 KiB SRAM banks and uses a pending-save
sentinel flushed at startup or before another title/plugin reuses SRAM. Both
paths have those recovery steps in software; the reported hardware failure is
not yet isolated to either path.

1. For the reproduced Build 1079 failure, preserve `/SYSTEM/superfwlog.txt`
   and the Emerald save files before further tests; identify the exact Chis
   revision and Satoru plugin filename if available. Do not treat the recovered
   save on retry as proof that the SD file was overwritten or that the issue is
   fixed.
2. Continue isolating the DirectSave/Chis/plugin handoff using retained files
   and targeted diagnostics. Keep Build 1070 published until a fix is
   established and physically retested. SD currently has 5,632 bytes of
   firmware headroom at UPKR level 9.
3. Keep parity work within the existing RAM/flash budgets. Atari plugin
   development remains in `voluptuary/pogo.gba`, not this repository.

## Build and verify

Direct board builds must be sequential because they share intermediates. On a
clean checkout with matching source bytes and `flock`, `make verify-superfw`
builds SD and Lite in detached local Git worktrees while Chis uses the main
checkout. Dirty trees, missing `flock`, or worktree byte differences fall back
to sequential builds. Worktree creation uses local Git objects, and the
build/test flow uses vendored inputs without network downloads.

The vendored Satoru source remains unchanged. Its DSSMM patch is applied in an
external temporary directory, so no nested `.git` repository or repository-
wide Git/EOL configuration is needed.

```sh
make superfw BOARD=sd
make superfw BOARD=lite
make superfw BOARD=chis
make verify-superfw
```

Output is log-first: full transcripts are in repository-root
`build/build-superfw-<board>.log` and `build/verify-superfw.log`;
`DSSMM_VERBOSE=1` streams them.

## Evidence

- `docs/build-928-validation.json` — published checkpoint.
- `docs/build-1070-validation.json` — save-rotation durability and firmware-size
  checkpoint; hardware retest pending.
- `docs/build-827-validation.json` — workspace/RAM checkpoint and limits.
- `docs/releases/v8.4.2-superfw-publication.json` — publication record; the original Build 911 record is preserved beside it.
- `docs/BUILD-TRACKING.md`, `docs/UI-PARITY.md`, `docs/PLUGIN-COMPATIBILITY.md`.
- `docs/topbar-color-2026-11-28.json` — 19px top bar and ordered Dark/Steel choices; full software verifier passed on the dirty precommit tree.
- `docs/upstream-023-validation.json` — upstream 0.23 source integration at `62340db`, with clean all-board software verification and linked size limits. Current local hardware-test artifacts live under ignored root `hardware-test/superfw/` with a per-build `README.md`.
- Pre-compaction journals:
  `docs/history/journal-pre-compaction-2026-11-26/`.

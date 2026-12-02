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
- Six production mGBA screenshots (ROM information, Patching, Loading in Light
  and Dark) verify arrow colors, glyphs and bounds; see
  `build/mgba/load-popup-theme-{6,7}-screen-{4,5,6}.png`. Six more verify
  pending-save List/Title/Box artwork and panel bounds in both themes; see
  `build/native-settings/visual-pending-save-theme{6,7}-{list,title,box}.png`.
- Release: **8.4.3 Build 989, normal release** (`v8.4.3-superfw`, source `dcc53bc`); (8.4.2 Build 928 `v8.4.2-superfw` source `4093e38` historical.) the owner-authorized in-place asset replacement passed local and hosted software gates.
- All downloaded release assets matched staged bytes; publication evidence: `docs/releases/v8.4.2-superfw-publication.json`, build evidence: `docs/build-928-validation.json`.
- Hardware: Only earlier Build 822 has owner Chis observations. Builds 1029 and
  1033 await physical testing; no result is inferred from screenshots or CI.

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

1. The Satoru migration is the checkpoint before resuming SuperFW parity.
   Keep selector motion, artwork/NOR, plugin Exit and SD/Lite parity within
   the existing RAM/flash budgets. See `docs/UI-PARITY.md`.
2. Record exact physical card/build observations when Build 1029 is tested; do not infer them from mGBA.
3. Keep Atari plugin development in `voluptuary/pogo.gba`, not this repository.

## Build and verify

Build board variants **sequentially** because they share intermediates.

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
- `docs/build-827-validation.json` — workspace/RAM checkpoint and limits.
- `docs/releases/v8.4.2-superfw-publication.json` — publication record; the original Build 911 record is preserved beside it.
- `docs/BUILD-TRACKING.md`, `docs/UI-PARITY.md`, `docs/PLUGIN-COMPATIBILITY.md`.
- `docs/topbar-color-2026-11-28.json` — 19px top bar and ordered Dark/Steel choices; full software verifier passed on the dirty precommit tree.
- `docs/upstream-023-validation.json` — upstream 0.23 source integration at `62340db`, with clean all-board software verification and linked size limits. Current local hardware-test artifacts live under ignored root `hardware-test/superfw/` with a per-build `README.md`.
- Pre-compaction journals:
  `docs/history/journal-pre-compaction-2026-11-26/`.

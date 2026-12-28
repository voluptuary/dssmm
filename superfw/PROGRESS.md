# superfw progress (compact)

Purpose: current working record, newest first. The full pre-compaction journal is
preserved verbatim at `docs/history/journal-pre-compaction-2026-11-26/PROGRESS.md`.

Keep new entries short: what changed, how it was verified, the exact source
commit/build, and the evidence file. Do not paste full logs or release bodies.

## 2026-12-27 — Align the Help topic list with Settings

- Help labels and arrows use the same x positions and 14-pixel rows as
  Settings. The selection highlight and its motion share the Help row anchor.
- Build 2479 (`a1bbc837`): full SD/Lite/Chis verifier passed; see
  [software validation](docs/help-alignment-validation.json).

## 2026-12-27 — Share the Horizontal grid and add Online Help

- DBR3 drops the duplicate Horizontal streams (7,008 raw bytes). Build the
  caption frame on the matching Light/Dark grid when populating the existing
  cache. The linked ARM bus oracle checks every pixel and halfword writes.
- The shared lined panel now uses one scanline map and compact Light/Dark
  profiles. Online Help uses that panel; the existing topics remain.
- A advances highlighted Games, Hardware, and Interface values. The backup
  count wraps from maximum to zero and wraps backward with Left; clock
  actions still open their editor and confirm normally.

## 2026-12-27 — Carousel rendering and Chis splash sound

- From `82ef75fe`: adjacent carousel moves now interpolate four cards between
  the DE resting positions. Quick taps queue behind the current five poses;
  holds start after ten VBlanks and repeat after each full step. Page jumps
  settle directly. Keep a separate dirty footprint for each Mode 4 page.
- Transparent artwork, rounded corners, and outline pixels compose without
  byte writes to VRAM. The host pixel oracle covers all poses and styles;
  the linked `DSSMM_CAROUSEL_EFFECTS=1` NOR fixture compares each horizontal
  Title and vertical Box pose with a full redraw and records emulator cycles.
- Chis starts the existing clip after painting the boot splash and before its
  actual 60-VBlank hold. Linked SFX testing covers the start, timer expiry and
  Sounds Off. SD/Lite still omit the splash and startup clip. Software only;
  cartridge frame pacing and audio onset await the next hardware test.
- Clean `f5de6c48` (Build 2443) passed `make verify-superfw` on SD, Lite, and
  Chis in 456s (`build/verify-superfw.log` at the repository root). Linked
  mGBA dirty/full mean cycles per pose: horizontal Title 750,131/768,918;
  vertical Box 470,721/508,859. All compared poses matched. Chis linked
  with 176 bytes of EWRAM headroom. Hosted runs `52157307934` and
  `52158263590` passed. The local owner test image and build info are in
  `hardware-test/superfw/build-2443/`.

## 2026-12-27 — Reject duplicate plugin bundle tags

- On base `51cb4866`, a duplicate `PCEA` directory entry passed the release
  bundle parser because the lookup and stored keys had different types. The
  focused regression test now passes and is wired into `scripts/verify.sh`.
  The corrected parser reads the same ten tags and sizes from the previously
  verified Chis image. This change affects release tooling, not kernel inputs.

## 2026-12-26 — SYSTEM wrap-scope parity assertion

- Added `test-launcher-wrap-system-host.sh` to the ordered SuperFW subset. It
  extracts and tests production `wrap_enabled_for()` for Off, On, and the
  “On, Not SYSTEM” exception, including case-insensitive descendants and
  SYSTEM-like sibling names. Focused test, `make check-agent`, and full
  `make verify-superfw` pass (546s; `build/verify-superfw.log`). Software only.
- `test-ingame-contrast.sh` now generates `menu_messages.h` into its temporary
  directory from tracked `res/messages.py` instead of depending on an ignored
  build artifact, fixing clean-checkout CI where host tests run before builds.
  Focused test passes in a fresh worktree. Software only.

## 2026-12-26 — mGBA 0.11.0 visual fixtures and clean virtual-SD reset

- The native visual matrix now reruns the settings persistence/corruption
  fixture and restores its pristine virtual-SD image before rendering scenes;
  a previous final corruption case can no longer poison later visual captures.
  Standalone background/browser matrices, native visuals, NOR carousel, Start
  artwork/caption and the optional pinned Atari diagnostic/runtime fixtures pass
  with mGBA 0.11.0.
- `verify-superfw` passes in the full `make verify-all` run (510s). These are
  emulator/host checks only; they do not qualify SuperCard storage protocols or
  physical hardware.

## 2026-12-24 — Harden mGBA window discovery

- Recent-carousel and browser-preview fixtures now poll for the mGBA window
  with a bounded retry instead of aborting on transient `xdotool search --sync`
  X errors (`824301e0`). On clean integrated tree `e0541158`, `make verify-all`
  passes all lanes; SuperFW verifier PASS (548s; log sha256
  `3a94febdf0a737e5b113443e8ab98eb5f72690b2bf1479f5774b8f91893c8b9f`).
  Software-qualified only; no new physical observation.

## 2026-12-17 — Prepare refreshed v8.5.0 plugin build

- Commit `316c9661` refreshes plugin pins and release/plugin notes. Full
  `python3 scripts/agent-flow.py verify superfw` passes (898s;
  `build/verify-superfw.log`). Public Build 2189 assets remain unchanged
  pending the authorized in-place replacement. Software evidence only.

## 2026-12-17 — Build 2242: prevent final-frame carousel artwork shift

- After Build 2239 removed the final one-pixel size shrink, the outgoing art
  still shifted one pixel at the end of motion. The cause was truncating
  position interpolation at offset ±255. `browser_carousel_layout` now rounds
  signed coordinate interpolation to nearest; tests assert position and size
  match settled geometry at offsets ±1 in both orientations/directions.
  `test-browser-motion.sh` passes.
- Staged `hardware-test/superfw/build2242/superfw-chis.fw` (2,073,088 /
  2,097,152; sha256
  `2353db307386464bc53451784700b95234ad5c07547e22256dc61c91b61c2a4f`),
  clean source `ac08be95`. Full `agent-flow verify superfw` PASS (452s);
  full Chis checks PASS (206s), including linked compositor replay. Info
  screen must show Build 2242. Software-qualified only; awaiting owner hardware
  observation.

## 2026-12-17 — Build 2239: fix final carousel art shrink

- Regression: integer-truncated size interpolation left the outgoing card one
  pixel oversized at distance 255, then made it visibly shrink as motion
  reached zero. `browser_carousel_layout` now rounds the interpolated shrink to
  nearest. `tests/browser-motion-test.c` covers the penultimate frame at
  offsets ±1 in both horizontal and vertical layouts; `test-browser-motion.sh`
  passes.
- Staged Chis candidate at
  `hardware-test/superfw/build2239/superfw-chis.fw` (2,073,088 / 2,097,152;
  sha256 `c925645c877a2eac55431764107368bc048931989ec6236700e4a76f668e8701`),
  clean source `6e1ee41e`. Full `python3 scripts/agent-flow.py verify superfw`
  PASS (449s), and full Chis build checks PASS (206s), including linked ARM
  compositor replay. Software-qualified only; awaiting owner hardware result.
  Info screen should show Build 2239.

## 2026-12-17 — Build 2236 Chis hardware-test candidate

- Staged `hardware-test/superfw/build2236/superfw-chis.fw` (2,073,088 /
  2,097,152; sha256 `1393227f5048986e0a0b552592c162738bda6a4a981bfe761a51b84fd703740b`)
  from clean commit `db0adff5`; kernel inputs are identical to verified
  `2af54cd6` (full agent-flow verify PASS 462s applies; board build ran
  with `DSSMM_BUILD_TESTS=none`, i.e. packaging only). First candidate
  with the carousel halving ease-out motion, ARM-mode scaled blit and
  offscreen-item skip. Info screen must show `DSSMM Build 2236`.
  Software-qualified only; awaiting owner hardware observation.

## 2026-12-17 — Carousel render performance and smooth ease-out motion

- Commit `2af54cd6`: carousel artwork blits now use the ARM-mode IWRAM
  scaled/cropped path in `artwork.c` (post-increment addressing,
  barrel-shifter pair packing, no ARM7 division — exact floor sampling
  via error accumulators). The lean sampled general path is the final
  form: `.iwram_code` 0x514, and the SD raw ROM links at
  523,936/524,288 B (352 B headroom). A dedicated half-size path
  (0x934; 436 B over the SD cap) and a 4-pair word-load loop (0x6dc)
  were both reverted after measuring slower in the mGBA preview
  fixture (229,959/179,398/179,242 vs 231,309/177,540/174,055 art
  cycles at offsets 0/128/256).
- `browser_motion.h`: linear 48-unit steps replaced by a stateless
  halving ease-out (256→128→64→32→16→8→4→2→1→0);
  `browser_motion_advance(offset, frames)` composes dropped frames so
  one call per rendered frame keeps the curve regardless of frame
  skips. `BROWSER_MOTION_STEP` is removed; `tests/browser-motion-test.c`
  asserts the exact retargeting and step sequence. This is what makes
  all carousel views (SD/Recents/NOR, Horizontal and Vertical) share
  one consistent smooth transition.
- `menu.c render_browser_carousel`: fully offscreen carousel items are
  skipped before cache lookup, blit and fallback icon (no more
  clamped edge-icon flicker). A per-scanline span merge in
  `carousel_background_restore_rects` was tried and reverted for code
  size (no measurable preview gain against the overhead).
- `test-artwork-compositor-arm.py` detects the ARM entry from bit 0 of
  the symbol value and replays the actual linked `firmware.ewram.elf`:
  36 cases pass with halfword-only VRAM writes, peak stack 332 B.
- Focused suites pass: `test-artwork.sh`, `test-browser-motion.sh`,
  `test-carousel-cache.sh`, `test-fast-carousel-pages.sh`,
  `test-carousel-source.sh`, `test-list-artwork.sh`,
  `test-carousel-cart-bus.py`. Preview fixture (mGBA ROM, no speedups,
  not physical FPS): artwork cycles 252,983 → 231,309 at offset 0,
  177,540/174,055 at offsets 128/256 (background 184,2xx unchanged).
- Full `python3 scripts/agent-flow.py verify superfw` PASS (462s) at
  `2af54cd6`. Board images: SD 524,288/524,288 (raw ROM 523,936),
  Lite 500,224/507,904, Chis 2,073,088/2,097,152. Software-qualified
  only; no hardware or physical FPS claim. Evidence: root
  `build/verify-superfw.log`.

## 2026-12-17 — List selection bar behind artwork; DS OAM strip removed

- Commit `4b9cfabc` (Build 2231): the SD browser List view draws the
  selection bar full width before the artwork, so transparent art pixels
  reveal the bar and opaque pixels cover it; names and sizes stay clipped
  around the art rectangle. DSSMM themes now use the framebuffer selection
  bar alone for SD, Recents and NOR lists, dropping the 16px
  semi-transparent OAM strip that lightened the bar and added a bottom row
  near art edges. Native themes keep the OAM strip only when it cannot
  overlap the artwork.
- `scripts/test-list-artwork.sh` asserts the full-width bar behind 120px
  and 80px art, transparent/opaque compositing, art-edge continuity, row
  text clipping and OAM suppression. Full
  `python3 scripts/agent-flow.py verify superfw` PASS (441s) at this source;
  software-qualified only, no hardware claim. Evidence:
  `build/verify-superfw.log`.

## 2026-12-17 — List view keeps the artwork rectangle on top

- SD browser List view with artwork now clips every row element around the
  art rectangle: the selection bar (split into left/right segments), the
  scrolling name, the right-aligned size and the selection underline never
  paint underneath it, and the art is blitted last. Transparent art columns
  now keep the list background instead of showing whatever row was below
  (DE parity: DE skips its row-buffer spans under the art). Rows that do not
  meet the art are unchanged.
- `scripts/test-list-artwork.sh` extracts the real `render_browser_list`
  (with `draw_menu_selection` and `render_list_artwork`) and asserts no
  bar/text/size/underline inside the art rect, background through
  transparent columns, opaque art present, and full-width bar plus size text
  when the selection is away from the art. The test fails on the previous
  code and passes now.
- Full `make verify-superfw` PASS (457s) at this source; software-qualified
  only, no hardware claim. Evidence: `build/verify-superfw.log`.

## 2026-12-16 — Match the shared PogoShell filename ABI

- Commit `8011044b`: SuperFW now passes up to 47 bytes of the selected filename, bounded by the
  96-byte EWRAM argument block; the legacy table field preserves its first 32
  bytes. Focused `test-pogo-plugins.sh` passes on SD/Lite/Chis. Full
  `make verify-superfw` passes in 531s at `8011044b`; evidence
  is `build/verify-superfw.log`. Includes actual linked-loader ARM replay and
  native mGBA checks; software-only, with no hardware or streaming-performance
  qualification.

## 2026-12-08 — Menu audio fix, DE Interface completion, parity audit

- Audio root cause: menu_beep used wrong PSG1 registers (envelope to
  sweep 0x60, frequency to channel-2 duty 0x68, SOUNDCNT_L 0x037F
  right-only outputs, master-enable 0x84 never written, envelope
  initial volume 2 decaying) — inaudible on hardware despite the
  Sounds setting. Rewritten per GBATEK: sweep off, full constant
  envelope 50% duty, trigger+frequency at 0x64, volume 7/7 both
  outputs (0x1177), master on (0x84=0x80), bias 0x0200 at 0x88.
  Added DE sfx mapping (tab pitch on L/R, menu pitch on START/SELECT)
  and a startup blip via menu_startup_sound() after menu_init
  (gated by persisted Sounds). New test-menu-beep register test
  queued in verify.sh.
- Interface completed to DE order: new Time settings (>) opens the
  clock editor (open_menu_clock moved above the uisettings keypress);
  new Load style row toggles the existing Fast/Slow load setting.
  New UiSet ids appended (existing ids stable; UiSetMAX retargeted).
- View options DE filtering: List folders/Animations/Side size only
  in carousel views; Art position/Vertical/Horizontal side only with
  side art; Art border hidden in plain list. Fixture presets carousel
  view for its View-options flow; screenshots verify both filtered
  and unfiltered panes.
- Settings home: L/R shoulders cycle categories; "System" renamed to
  DE "Open SYSTEM"; Games pane hotkey row renamed to DE "Addon
  hotkey" in DS themes. Standalone menu-visuals DE-mask reference
  updated for the owner-directed -4px label shift (window x19).
- docs/PARITY-AUDIT-2026-12-08.md: measured scene-by-scene comparison
  (matched DE/SF mGBA captures, pixel + frame-column metrics, element
  scores; intentional additions and hardware-bound items exempt).
  Adjusted parity ~84%; remaining gaps: Help pages, Favourites/Start
  source, NOR carousel, list-art rail placement, IGM beeps.
- Evidence: full `make verify-superfw` passes; standalone
  test-native-menu-visuals-mgba.sh passes. Software evidence only.

## 2026-12-08 — Menu standardization pass + GBAvid 5d371d9

- Submenu indicator: Interface "View options" row now shows `>` in
  its value column (ds_value_copy previously stripped the bare
  indicator to blank). Settings home rows already showed `>`.
- Label column: DS settings panes draw first-column text at x=19
  (was 23) truncated to 93px at the divider, so long labels such as
  "Rounded corners" (90px) fit inside the panel frame. Settings
  home labels aligned to x=19/y=24 as well.
- View options order: Side size moved directly above Vertical side.
  Dispatch is by stable UiSet enum, so functions stay tied to the
  correct settings; native-settings fixture now toggles Side size at
  its new position and asserts side_size flips.
- B from View options restores ui_return_selector (the Interface row
  selected on entry) in both DS and native key paths; seloff clamped
  to keep the restored row visible.
- Arrow standardization: localized messages carry `< ... >` (knob,
  boot type, patch type, load/save policy); DS draws now strip them
  via ds_maybe_strip in render_settings (Games/Hardware panes) and
  the GBA load popups (render_gbarom_patching/render_gbarom_loading).
  render_gba_action drops flanking < > in DS themes (selection bar
  remains). Removed copy-pasted View-options activation from
  keypress_menu_settings where UiSetViewOptions==3 collided with
  SettFastSD on A.
- GBAvid vendored source refreshed pogo.gba `0bd5dbe` -> `5d371d9`
  (plugin/main.c + README; gbaSD unchanged): File Browser controls
  moved to Controls page 3. Rebuilt agv.gba: 35,184 bytes, sha256
  efbbd4a7545e469a2f886b35eda8da1d62f5bf040f31536bbc08acb3d82ba538.
  Upstream tip at integration time is `57589f6` (A26 candidate
  staging only; zero gbavid diff, vendored subset verified identical).
- Fixtures updated: browser-preview builder (ds_maybe_strip +
  ui_return_selector stubs), launcher-navigation stubs, native-
  settings Side size assertion, new preview scene 35 (View options
  pane; builder scene range extended to 35).
- Evidence: full `make verify-superfw` passes. Screenshots: Interface
  shows `>` on View options; Games/Hardware panes arrow-free;
  View options shows Side size above Vertical side with "Rounded
  corners" fully inside the panel. Software evidence only.

## 2026-12-08 — DE-parity settings panes, GBAvid 0bd5dbe, .agv video icon

- Settings > Interface reordered/renamed to DE (Theme, Colour, Clock
  format, Language, Sounds, View mode, View options >, Wrap around,
  Start screen, Boot to, then SuperFW-only Recent ROMs, Animation
  speed, Top bar color, Boot mode, Quick start, Last launch). New
  MENUTAB_VIEWOPTS sub-pane mirrors DE View options (Hide system,
  Clean list, List folders, Thumbnails, Art position, Vertical side,
  Horizontal side, Art border, Rounded corners, Animations, Side
  size); position<->enum mapping keeps stable UiSet ids and all
  persisted shared keys/values.
- DS themes force FONT_STYLE_DSSMM (exact DE glyph bytes; Font row
  removed, persisted font parsing/signature kept for native themes).
  DS-style values strip `< >` in Interface and generic Settings
  panes. DE row geometry: y=24, 14px pitch, labels x=23 truncated to
  96px, values x=119, 9 visible rows. "Rounded corners" (90px) now
  fits the 96px label column instead of overflowing the divider.
  Settings panel assets were verified pixel-identical to DE SET.bmp
  after RGB555 quantization; overflow was text metrics, not panels.
- GBAvid vendored source refreshed pogo.gba `3afa421` -> `0bd5dbe`
  (plugin/main.c + README; gbaSD unchanged): palette-ramp menu text
  (d40ee52) and Controls/About tidy + 1.0.2 string (0bd5dbe).
  Rebuilt agv.gba: 35,184 bytes, sha256
  d4c9fa8df901a1faa17160929dd0017fc6d5e202784542b86d356b5a7b0dc830.
- New generated video icon (assets/icons/video.* -> ICON_VIDEO) is
  the default .agv browser icon; icon-resource tests updated for the
  5632/5888-byte packs. Fixture/script anchors updated for the new
  enum/pane and theme-keyed row metrics (theme-settings,
  settings-highlight, launcher-navigation, cartridge-icons,
  icon-resources-arm, browser-preview builder,
  native-settings-preview).
- Evidence: full `make verify-superfw` passes (SD/Lite/Chis builds,
  native settings mGBA boot1/boot2, load-popup visuals, plugin
  previews). Software/emulation evidence only — not hardware
  qualification. Screenshot: Interface pane matches DE order/names
  with no `< >` values.

## 2026-12-08 — Plugin refresh from pogo.gba 3afa421

- Satoru `supercard` (167,688 bytes), PocketNES (179,824 bytes) and
  GBAvid (35,272 bytes) refreshed from pogo.gba `main` `3afa421`:
  third-audit SRAM bounds in Satoru/PocketNES; GBAvid gains the
  PocketNES-font menu, B-exit removal, anywhere/BFS large-file
  streaming, robust SuperCard exit, shaded font, and direct play by
  the full path passed as the third ABI string (PR #34, already on
  this lane). Lane build-script pins bumped; `third_party` notes
  updated (NGPGba license text refreshed, sources unchanged).
- Full `make verify-superfw` re-run after the refresh.

## 2026-12-08 — Adversarial audit: path-buffer bounds

- Bounded every SD-path concatenation that could overrun its
  `MAX_FN_LEN` buffer: browser directory descent now checks length
  before appending to `cpath`; file-manager/open path builds use
  `npf_snprintf`; save-template suffix appends length-check first;
  patch-cache and ROM-config paths are built bounded.
- Hardened `replace_extension`/`file_dirname` in `util.c` to never
  write past `MAX_FN_LEN` (all callers pass such buffers), and the
  scrolling-text buffers in menu/ingame menu to bounded copies.
- Verified: `bash superfw/scripts/verify.sh chis` PASS (board build,
  native suites, mGBA previews) on the dirty-tree candidate; SD/Lite
  board builds also passed inside the same run. No hardware
  qualification implied.

## 2026-12-04 — Per-board verification and update audit

- `a74dbf2` added independent board verifiers, sealed package checks and
  fault injection against the production updater for Chis, SD and Lite.
  Changed or short reads, failed close, wrong board and invalid seal are
  rejected before erase. The fixture checks erase, write and readback failure
  ordering. Physical update, interruption recovery and NOR preservation remain open.
- `2c77558` added verified level-9 font data for SD and Lite. The [cold aggregate CI run](https://github.com/voluptuary/dssmm/actions/runs/47329502299)
  passed all boards in 136 seconds and exercised both font seeds.
  The [isolated card sweep](https://github.com/voluptuary/dssmm/actions/runs/47330580569)
  passed Chis in 121 seconds, SD in 148 and Lite in 116, from the verifier
  step timestamps. The shared audit records how to reproduce the timings.

## 2026-12-03 — Build 1096 published

- Replaced the three firmware assets in place on `v8.4.3-superfw` with Build
  1096, updated the release title, added the Recents save-path fix under
  **New fixes**, and removed only the resolved **Known BUG!** notice. The tag
  remains `dcc53bc`; folder-art and license assets were preserved.
- Downloaded SD/Lite/Chis images match the staged Build 1096 hashes. The DE
  `v8.4.3` release remains `/latest`; hosted SuperFW, integration and final
  synchronized checks passed (`47025607835`, `47026994134`, `47028481773`).
- The owner reports the Recents save issue is fixed on Build 1096; board, save
  settings and test sequence were not included. See
  `docs/releases/v8.4.3-superfw-publication.json` and
  `docs/build-1096-validation.json`.

## 2026-12-03 — Build 1096 Recents save-path fix

- The owner confirmed Emerald's corruption warning on Build 1079 occurred only
  when launching it from Recents while it was not the most-recent entry.
  Launching from the SD browser or selecting it when already first worked.
- Root cause: `browser_open_gba` kept the selected path pointer into the Recents
  table, then `insert_recent_fn` promoted/reordered that table before later
  save-path lookup. A non-first selection could therefore use the old top
  entry's save path. The launch path is now snapshotted before reordering.
- `bash superfw/scripts/test-recents.sh` passed, covering both newest and
  non-first entries, plus a guard that the production path is copied before
  `insert_recent_fn`. `python3 scripts/agent-flow.py verify superfw` passed in
  1,552s at `53351371bf9f1cd843cf00788d23e3ad9dc0a2eb`, Build 1096. All three
  board images and verification logs are staged under
  `hardware-test/superfw/build1096/`; no ROM is included.
- This is a source-level fix, not physical qualification. Chis retest is
  pending; Build 1070 remains published. See
  `docs/build-1096-validation.json`.

## 2026-12-03 — Build 1079 Chis/DirectSave report

- Owner reports the Emerald corruption warning still reproduces on Build 1079
  on Chis with DirectSave, `Load`, `Automatic`, and `Database` options. Pokemon
  Blue via Satoru 0.9-rc1 was played between Emerald loads. Exiting or
  power-cycling without creating a new Emerald save allows the previous save to
  load on the next attempt.
- This narrows the observed configuration but does not establish that the SD
  save was overwritten or identify the failing stage. Exact Chis revision,
  plugin filename, and diagnostic log remain unavailable; no hardware fix or
  qualification is claimed. Details are in
  `docs/build-1079-validation.json` and
  `docs/BOARD-BUILD-SAVE-AUDIT.md`.
- The artwork/README work is committed as `e9aa071` and `8b048df`; the full
  SuperFW verifier passed at `e9aa071` in 1,423s. The save report remains
  unresolved; Build 1070 remains published.

## 2026-12-03 — Build 1079 save-transfer candidate and board audit

- The owner reports Build 1075 still corrupts Emerald while forcing SRAM
  conversion for 128KiB Flash saves; the board is unknown. The candidate now
  requires exact 128KiB loads and verifies full SRAM-image writes before
  rotation. DirectSave remains available for 128KiB Flash.
- The save-transfer fixture passed on SD, Lite and Chis, as did the production
  assembly test for all 32 Flash sectors on the three modeled bank mappings.
  The full release verifier passed in 2,800s. Its first SD artifact captured
  build 1077 while the source commit advanced; the identity gate rejected that
  mixed set. A clean parallel SD/Lite worktree build plus Chis primary build
  then passed at `fadcc9bff318d10ffe53d2dbd12a2733134a8cb3`, Build 1079.
- Candidate images and manifests are staged under
  `hardware-test/superfw/build1079/`; no ROM is included. SD/Lite/Chis are
  518,656 / 506,880 / 1,880,576 bytes, with 5,632 / 1,024 / 216,576 bytes of
  headroom. See `docs/build-1079-validation.json`.
- Firmware profiles and source-level bank mappings are documented in
  `docs/BOARD-BUILD-SAVE-AUDIT.md`. Exact chip capacities and Chis Prime
  revision-specific SRAM behavior remain unverified; no physical save fix or
  hardware qualification is claimed. Next: owner retests Build 1079.

## 2026-12-03 — Build 1065 retest and save-path diagnostics

- Owner reports the 128KiB Emerald save corruption still reproduces on Build
  1065. Board and selected save mode were not identified; the independent
  chip-erase fix is not the reported root-cause fix. The public release remains
  Build 1058.
- Added targeted save-log diagnostics for DirectSave cache metadata/config validation,
  cache flush results, and pending SRAM sentinel handling. The focused cache and
  two-bank save-chain fixture now runs both standard and SuperChis SRAM-bank
  mappings; both variants pass.
- Broad `ENABLE_DISK_LOGGING=1` exceeds the SD limit, so added a targeted
  `SAVE_DIAGNOSTICS=1` option. The all-board release verifier passed in 1,068s
  at `84d79ca8418a88f795b41a3616b8e8829053243f`, Build 1068. Candidate images,
  manifests, hashes, integrity report and instructions are staged in
  `hardware-test/superfw/build1068/`; no ROM is included. SD is exactly 512KiB.
- Next: owner tests the diagnostic image and privately shares
  `/SYSTEM/superfwlog.txt`, board, displayed hash and selected save mode. The
  public Build 1058 release remains unchanged until the reported corruption is
  fixed and hardware retest succeeds. After that release correction, reclaim SD
  image space; the diagnostic image is exactly at the 512KiB limit.

## 2026-12-03 — Build 1065 128KiB flash-bank fix

- Corrected the second-bank SRAM window address in the 128KiB flash-chip erase
  patch. Added production-assembly coverage for both bank-selection variants,
  and extended DirectSave boundary/cache and two-bank save/reload fixtures.
- `python3 scripts/agent-flow.py verify superfw --release` passed all three
  boards and offline host/ARM/mGBA checks in 1,083s at
  `fe7d2ac6e2233ea5e02b4ef83287be1d1e100674`, Build 1065. Candidate identity
  and integrity passed; local images and instructions are under
  `hardware-test/superfw/build1065/`. See `docs/build-1065-validation.json`.
- This verifies the banked chip-erase defect, not the reported Emerald
  title-transition failure. No physical qualification is claimed; hardware
  retest remains pending.

## 2026-12-02 — Build 1058 published in place

- Updated the existing normal `v8.4.3-superfw` release title/body and replaced
  only its three firmware assets with Build 1058 from
  `71743abeae18736b540a43973f5c9e59354588d1`. The tag remains at `dcc53bc`;
  folder art and license assets were preserved.
- Local all-board verification and candidate integrity passed. Hosted full
  kernel sweep `46943160760` passed at `9fe9c41`; downloaded firmware hashes
  match the local candidate. Publication metadata is in
  `docs/releases/v8.4.3-superfw-publication.json`.
- No new hardware qualification is claimed; owner testing remains pending.
  `check-snapshots.py` still reports the unrelated EZ-FLASH baseline difference
  in `ezfomegade/scripts/build-satoru.sh`; this release changed no EZ-FLASH files.

## 2026-12-02 — Build 1058 Start/Recents navigation candidate

- In DSSMM themes, B now stays on Start and returns from Recents to Start;
  native-theme routing is unchanged. The focused launcher and browser
  navigation regressions passed. Recent menu screenshots and pixel checks
  passed in Light and Dark mGBA fixtures.
- Clean all-board verification and candidate identity/integrity checks passed
  at `71743abeae18736b540a43973f5c9e59354588d1`, Build 1058. The local
  candidate and hardware instructions are under
  `hardware-test/superfw/build1058/`; no ROM is included.
- The candidate retains Build 1054's deferred-save recovery fix. Physical menu
  and save-retention checks remain pending.

## 2026-12-02 — Deferred save recovery before SRAM reuse

- DirectSave now keeps its dirty byte-write cache recoverable after SD write
  failures. Startup and every SRAM-reuse path flush the cached sector and any
  pending SRAM-save sentinel first; failures block reuse instead of discarding
  recovery state. The SRAM battery diagnostic uses the same guard.
- `bash scripts/test-superfw-directsave-cache.sh` passed its synthetic
  deferred-write, failed-write retry, invalid-config and pending-save cases.
  Clean `python3 scripts/agent-flow.py verify superfw` passed all three boards
  in 1,227s at `9e2a1b938fd718ce8b0da34429ea511ca2abe888`.
- Build 1054 passed candidate identity/integrity checks. Local images and
  verification evidence are under `hardware-test/superfw/build1054/`.
  Emulator/host tests do not establish game or physical-card qualification;
  128 KiB save-chain testing remains pending.

## 2026-12-02 — Offline parallel board verification

- On a clean checkout, SD and Lite now build in detached local worktrees while
  Chis builds in the primary tree. Dirty trees, missing `flock`, or worktree
  source-byte mismatches fall back to sequential builds. The verifier checks
  the final three-image set before continuing to native tests.
- Satoru's vendored upstream tree remains unchanged. DSSMM applies its patch in
  external temporary storage without creating an inner Git repository or
  changing repository-wide EOL settings. The no-cache Satoru build reproduced
  the verified core hash; GB/GBC mGBA runtime fixtures passed offline.
- `python3 scripts/agent-flow.py verify superfw` passed locally in 1,064s at
  `55da64954b72c8fa713187a3427914f937d09ce5`. `check-build-set.py` passed for
  Build 1048: SD 523,776 bytes, Lite 505,344, Chis 1,880,576. The earlier
  sequential verifier took 1,259s in this environment. Logs are
  `build/verify-superfw.log` and `superfw/build/verify-superfw-*-parallel.log`.
- These are software builds and checks only; Build 1048 is not a staged
  hardware-test package and no hardware qualification is implied.

## 2026-12-02 — Build 1043 Recent views and save artwork

- Recent now follows List/Horizontal/Vertical settings; the list starts below
  the 19px bar. Pending-save Title/Box art scales into a 60px viewport. The
  ~31KB compressed EZ splash is deferred because SD has only 512 bytes free.
- Both themes passed production mGBA screenshots and pixel checks for Recent
  carousel modes, D-pad selection, first-row bounds and pending-save artwork.
  The clean all-board verifier passed (1,259s); build-set identity/integrity
  passed. See `build/verify-superfw.log`.
- Build 1043 is source `821daea9458e28012292c1764934dfea47c174d8`; images and
  evidence are under `hardware-test/superfw/build1043/`. Software-only; owner
  hardware testing is pending.

## 2026-12-02 — Build 1033 pending-save theme and ROM arrows

- The GBA pending-save display now follows the saved theme and List/Title/Box
  artwork preference, shows the recent game, and preserves save flush before
  the SRAM test; the NDS text path is unchanged. ROM-option arrows are wider,
  fully enclose inverse L/R glyphs, and stay inside the panel. Immediate A-key
  progress feedback remains; no segmented loading circle.
- Production mGBA popup captures passed in both themes for all three tabs.
  Pending-save captures passed for both themes and all three artwork modes.
  `test-load-feedback.sh` passed.
- `python3 scripts/agent-flow.py verify superfw` passed on all three boards
  (1,161 s; `build/verify-superfw.log`). Clean Build 1033 is from
  `33d4f3cd42ba96fb22fbed67def1a92b062aef07`; images, hashes and identity
  evidence are in `hardware-test/superfw/build1033/`. Software-only; hardware
  testing is pending.

## 2026-12-01 — Settings selection motion and page markers

- Games/Hardware settings and System/Tools now animate the DS-style selection bar over 8 frames, matching Settings home and Interface. DS-style settings page markers moved 2 px right to avoid clipping. Long settings labels scroll instead of truncating (kept from earlier checkpoint).
- `make verify-superfw` passed (log: `build/verify-superfw.log`, 517 lines, 986s) on the working tree before commit.

## 2026-12-01 — Routine verification aligned with EZ-FLASH

- The top-level build packages one board without running the verifier. Routine verification retains all three board builds, board resource/layout checks and linked loader tests. NOR uses representative scenes; full visual matrices and Start comparisons remain standalone.
- Local `make verify-superfw` passed in 1,007 s (previously 1,220 s in this environment). Full verification still exceeds the few-minute target.

## 2026-12-01 — Built-in Satoru patch application

- Firmware builds now apply the Satoru patch in an isolated scratch Git tree. The previous nested build could silently skip the patch and cache the stock core. Incorporated the display startup and Palette back-out fixes from pogo.gba `bee3304`.
- DSSMM's controls test passed on the patched `superchis` core built inside the worktree with `dmg-acid2.gb` and `cgb-acid2.gbc`; physical Chis retest is pending.

## Latest checkpoint

Local Build 1070 (`35ef5ef`) is staged for hardware testing with checked save-file
rotation and SD UPKR9 compression. Full all-board software verification passed;
the SD image has 6,144 bytes of headroom. The Build 1068 Emerald corruption
report remains unresolved pending owner retest and board/save-mode diagnostics.
The public `v8.4.3-superfw` release remains Build 1058; only earlier Build 822
has owner Chis observations. See `docs/build-1070-validation.json`.

## Recent entries

## 2026-11-30 — Satoru menu polish and full-width selector scroll

- Satoru's main menu again uses text rows; entries that open another menu end
  in `->`, the redundant first-level Palette entry is removed (Display keeps
  `Palette: <name>->`), and the version line is centered on the bottom row.
- SuperFW's Interface and Settings selectors now slide vertically at full
  width; the shrink/expand inset is removed.
- Patched `superchis` payload: 135,444 bytes, SHA-256
  `516483415646e2036c1d14e551e7bbcba80ce1fb6fad634c3aa75589cd9c24a1`.
  Full `make verify-superfw` passed; SD 521,728, Lite 503,296 and Chis
  1,880,576 bytes.
## 2026-11-30 — Lite font planes recover 3.5 KiB

- Lite stores the standard pack's 20,976 CJK glyphs as low-byte then high-byte
  planes before UPKR9 (`tools/pack-lite-font-planes.py`) and the bootloader
  restores the original columns in place (`restore_cjk_font_planes`). The font
  directory, decoded glyph bytes, artwork, consumers and SDRAM layout are
  unchanged; SD and Chis streams are untouched.
- Verified candidate: Lite 503,296 B / 507,904 (4,608 free, up from 1,024), SD
  521,728 / 524,288, Chis 1,880,576 / 2,097,152. The linked ARM boot replay
  compared all 735,576 restored bytes and checked halfword width and guards.
  Full `make verify-superfw` passed (652-line log). The candidate displayed
  Build 971 from the `38591dd` tree; committing advances the counter to 972.
- Rejected alternatives: main-firmware `-Oz` (65 B), Satoru `-Oz` (1,131 B),
  Thumb branch-offset filter (needs inverses on launch paths) and raw LZMA1 (no
  cartridge-safe decoder). Details in `docs/BOOT-RESOURCE-COMPRESSION.md`.

## 2026-11-29 — Start empty-Recent placeholder

- `render_start()` now draws the existing `GBA` missing-art placeholder in the
  Recent thumbnail slot when no recent game exists and artwork mode is on. The
  slot is no longer blank; DE still uses a baked cartridge image, so exact
  artwork parity remains open. See `docs/UI-PARITY.md`.
- `scripts/test-start-caption-mgba.sh` now asserts every placeholder glyph pixel
  against the credited DE ASCII oracle in case 0. Focused run passed all four
  caption cases; full `make verify-superfw` passed (652-line log) with SD/Lite/
  Chis headroom 26624/10752/425472 bytes. No published build or physical result
  changed. Next: review the remaining Start artwork image and selection accent
  within those budgets.

## 2026-11-29 — Build 928 in-place corrections published

- Start clock selection corners now use the full 19px top-bar height, and the
  selected Interface accent is written as `SuperFW.accent` so Dark and Steel
  survive reloads. Focused settings/corner suites, `make verify-superfw` at
  source `4093e38` and hosted run `46274275362` passed.
- The owner-authorized in-place replacement moved `v8.4.2-superfw` to `4093e38`,
  replaced all four assets, appended two New fixes bullets to the existing notes,
  and kept DE `v8.4.2` as `/releases/latest`. All downloaded assets matched local
  bytes. Evidence: `docs/build-928-validation.json` and
  `docs/releases/v8.4.2-superfw-publication.json`; the original Build 911 record
  is archived beside it.

## 2026-11-29 — Interactive Start parity fixture

- The linked native Start preview scene 10 now accepts D-pad input under
  `--showcase`, keeping launch actions disabled. A real mGBA Up input moved the
  highlighted corner from SD Card `(25,92)` to Recent `(25,43)` in two captured
  frames. Static scene behavior and the released Build 911 firmware are unchanged.
- DE/SuperFW comparison identified a remaining empty-Recent image difference:
  DE shows fallback art, while SuperFW leaves the art area blank. See
  `docs/UI-PARITY.md` for reproduction and hardware limits.

## 2026-11-29 — 8.4.2 Build 911, normal release publication

- Tag/source: `v8.4.2-superfw` / `0667532be999f6d0f43a8e01380b679989d6b074`. `make verify-all` exited 0, this project reported PASS, and hosted run `46266218456` succeeded.
- All downloaded assets matched local bytes. Evidence: `docs/releases/v8.4.2-superfw-publication.json`.
- Only earlier Build 822 has owner Chis observations; Build 911, SD and Lite remain physically untested.

## 2026-11-26 — Build822 normal publication

Rebuilt sd/lite/chis from 2f73b53b and confirmed exact build822 hashes. Published
superfw-build822 with all three firmware images and folder-art.zip; downloaded
assets match. Notes use the Build769 cumulative catalog plus 822 cartridge icons,
DE-aligned settings rows and the PCE return fix. --latest=false again made 822
latest; DE v8.4.1 was restored by REST and verified. No new hardware claim:
Chis822 owner reports cover boot, Atari plugin load/Exit and PCE Exit only.

## Recovery, owner822 report and external Atari migration

Recovered clean827/db4e640 all3 builds and passing sourceCI45402219616/all4
integrationCI45402235990. Local full verifier stopped on the new workspace test's
fixed5s marker; retained that failure, reran focused cases successfully, completed
remaining Start/plugin/MiGoomba/resource/host checks, and added bounded completion
polling with a distinct pending color. Bothfonts TitleH/BoxV simultaneous real
save/reload/art checks pass. Kernel inputs/827 bytes unchanged by fixture fix;
docs/build-827-validation.json records composed evidence and limits.

Owner reports Chis822 boots and Atari games load/Exit successfully; exact plugin
revision unspecified. Stop Atari development here: active repository is now
https://github.com/voluptuary/a26.gba and is already ahead. Old recipes/journals
are historical. Original owner a26.zip upload preserved exactly in project
history/imports (SHA d1f97f8b...), removing the need for a root binary that fails
isolation. No Atari engine changes made during this recovery.

Read-only harness review at external66017dcb: added optional pinned mGBA-core
SuperCard model, real image-backed Lite SD reads and memory-multiple callbacks.
Chis NOR/non-Lite ports/plugin handoff remain unqualified. Do not substitute it
for the existing native mocks or combine EZ drivers; retain as an optional future
bus-testing extension. Current change improves SDL fixture completion readiness.
Next: finish default-branch integration/sync and verify a fresh clone can build
all kernels, then owner-requested19px SuperCard top bar and matching colors.

Owner follow-up: delete obsolete a26.zip rather than retaining a live archive.
Removed the temporary project-history ZIP; original upload remains in Git history.
Only lightweight provenance metadata remains. Atari development stays external.

## 2026-11-24 — Shared workspace candidate

Before adding more settings pages, recover main EWRAM by sharing the9600B selected
art hot copy and8192B settings snapshot in one aligned GBA-RAM union. Explicit
settings lease blocks hot-cache writes until parsing/commit/readback/rollback ends;
generation invalidates stale copies afterward. Five SDRAM artwork slots,8192B
config capacity, original transaction semantics and minimum16KiB stack remain.
No byte-parsed settings on cartridge SDRAM. New module is menu_workspace.c/.h.

Focused host/FAT16/FAT32 all3 settings +cache/generation tests, ARM cart-bus tests,
actual linked ARM save/reload and native mGBA simultaneous save/art in TitleH/BoxV
with bothfonts pass. Development Chis link EWRAM248504 (8520free), IWRAM15256;
recovered8144B; native stackpeak14152B unchanged. This is not yet a clean numbered
hardware-test replacement: keep822 until full all3/native/mGBA/IGM gates pass.
Freeze this source and run complete gates next. PR29 (head4fcc015) independently
covers prior Atari guards and822 evidence; merge it only after checks pass, and
do not change HEAD during the next three-board build sequence. Do not combine
new View/submenu features before this memory/ownership checkpoint is validated.

## 2026-11-24 — Build822 validated and delivered

Full local all3/nativeARM/host/mGBA/nativeIGM verifier exits0, including42 menu
visual checks (Settings/Games/Hardware additions),8 NOR carousel checks, native
save/reload and real plugin Exit/MiGoomba fixtures. Chis822/source2f73b53 is in
hardware-test; old799 removed only after matching its recorded hash. All3 clean
builds share source-tree8932bc31...; sizesSD497152/Lite496640/Chis1671680B.
Chis EWRAM256648/257024 (376B free), IWRAM15240; minimum16KiB stack retained.
SourceCI45395110531 and all4 PR28CI45395123043 pass; PR28 merged37d31fa. Report
is docs/build-822-validation.json. No new physical qualification/public release;
DEv8.4.1 latest verified. Atari plugin14d28e63 remains separate, with source ZIP.

Root dssmm and EZ lanes synchronized normally to37d31fa; SuperFW8e54546 includes
that integration plus the later Atari raster guards. Follow-up hardware PR next.
Do not rebuild822 for tool/doc-only changes. Before adding sizeable UI features,
recover main-EWRAM headroom: explore sharing the9600B selected-art cache with the
8192B settings snapshot, with strict ownership/generation guards and full native
save/navigation tests. Do not move byte-parsed settings into cartridge SDRAM or
reduce settings capacity/stack. Current hardware-test artifact must remain until
any future replacement passes the complete gates.

## 2026-11-24 — Atari raster memory guards

Native replay reproduced all three display queues writing81st entries into80-slot
arrays; a real wide-copy player atx160 also writes2B past colvect230. Added queue/
index guards and256B padded collision scratch (all declarations match), with28
queue/index plus3 wide-copy ARM cases. Current external plugin14d28e63ac2d930d8c1849e030a3ff0701e59bc6e940863d5de9884e6b5f4500
passes original input/timer/control, mGBA runtime/menu10 and timer-gated image;
exact corresponding-source ZIP independently reproduces it. hardware-test plugin/
source/notes/JSON updated. No sound/broad game/physical qualification claims.

Build822/source2f73b53 all3 kernels finished clean with identical source-tree hash
8932bc31... before these unrelated optional Atari-tool edits. Native visual/full
gate remains running; don't rebuild firmware for the external-tool change. CI PR28
head stays2f73b53 until its check/merge checkpoint; commit Atari follow-up locally
and push after that merge to avoid restarting the same CI. Preserve prototype
and current kernel/plugin artifacts, private BIOS/session scratch/ownerlock.

## 2026-11-24 — Settings visual parity candidate

Compared native DE Settings/Games captures against linked Chis799. Add native
scenes20/21/22 for Settings home/Games/Hardware via actual category input, without
requiring NOR. Correct DSSMM-font text baseline and13px selection fill/14px row
against the common DE Interface-label pixel mask. Native font spacing remains.
Host highlight bounds pass; full clean all3/native/mGBA gates must pass before
replacing hardware-test Chis799. Atari current plugin/source remain delivered
separately; public769 unchanged. Continue without waiting for hardware feedback.

## 2026-11-24 — Atari timer/WSYNC corrections

The unfinished core read an uninitialized timer value and subtracted time during
WSYNC. Replaced countdown/underflow/status logic, advance clocks in all beam
states, keep palette declarations256 entries, and poll menu every64 emulated
instructions instead of each instruction (still works without video sync).
Actual ARM passes64 timer boundaries including32-bit wrap,20 WSYNC cases and20
real TIA/RIOT input-port cases; original21 input/12 bank/7 return checks retain
passes. Actual runtime mGBA exact picture/menu10 passes; a new original6502 ROM
waits for RIOT underflow before drawing: olde5cdd3ed fails, corrected1b344401 passes.
No private BIOS/card emulation. Counted keypad reads fall5000→79 per5000 emulated
instructions; this is not an FPS/hardware speed claim. Extra correct WSYNC work
increases total cost relative to the broken baseline; no net speed claim.

Updated hardware-test/SYSTEM/PLUG/a26.gba SHA1b34440155cbca8719ecd4329440230bf0effcabe3e3aa91a7f2d62b46b7e69a
and exact independently rebuilt corresponding-source ZIP/notes/JSON. No sound,
physical Exit, broad games or cycle-exact emulation qualification; Chis799 and
public769 remain unchanged. Resume menu parity comparisons after committing this
checkpoint; no user input needed. Preserve current plugin+source in cleanup.

## 2026-11-24 — Experimental Atari hardware-test plugin delivered

Owner explicitly requested the plugin in hardware-test. Delivered
SYSTEM/PLUG/a26.gba (SHAe5cdd3ed708fb6ad59f205299878fbff1ef13998c745032b4e19df0c77d5ca7b),
setup/limits text, validation JSON and exact prepared-source ZIP with original
notices/CREDITS, GPLv3 text and standalone rebuild script. Independently extracting
and rebuilding the source ZIP gives the identical binary. Runtime2K/4K/F8/F6,
L+R menu, no sound; only generated diagnostics qualified. Actual runtime image
with fixed-ABI cold-boot seeding passes exact pixels and ten mGBA menu/Exit-marker
checks, plus21 input/12 bank-hotspot/7 return-header ARM checks. No public release
or firmware change, no physical-card or broad game/Exit/speed qualification.

Current local kernel remains Chis799. Generic extension loader already supports
this external asset. Preserve it alongside its source/notes during cleanup. Owner
will test when convenient; continue Atari compatibility/performance and DSSMM
porting autonomously. Local source archive is not a GitHub firmware source asset;
do not upload it through release tooling. Tracked packaging/runtime replay tools
make this environment reproducible without private BIOS or old prebuilt objects.

## 2026-11-24 — Atari classic menu prototype

Implemented owner-requested L+R/D-pad/A/B classic emulator menus in the separate
source recipe: Controller, Display, Other Settings, Help, Resume, Restart, Exit.
L alone no longer resets. mGBA exposed stale menu pixels on Restart; restoring
the saved framebuffer fixes it. Ten real SDLmGBA0.10.1/Xvfb interaction checks
pass, including Exit to a deliberately substituted return marker (not physical
firmware remapping). No BIOS or emulator changes. Actual ARM startup +21 loader
cases,12 F8/F6 bank hotspots and7 invalid/valid return-header cases pass. Original
6502 exact-pixel diagnostic passes. Native evidence is in atari2600-prototype-
validation.json; replay tools are tracked under tools/.

Runtime remains a source-only experiment: no sound, only the generated diagnostic
qualified, other Atari bank formats unsupported, upstream COPYING/provenance
review and physical compatibility/Exit remain. No plugin distributed; Chis799
hardware-test and public769 stay unchanged. Continue Atari source/license/core
compatibility review, then supply an explicitly experimental external a26 plugin;
subsequent menu parity pass should fix the native Info unlock-hint clipping.

## 2026-11-24 — Clean777 validated and delivered

Full clean verify-superfw passed all3/native ARM/host/mGBA (including both PCE
Exit paths); native IGM exact ELF/halfword replay passed. Source45291139008 and
all4 PR22 CI45291148001 pass; PR22 mergeddeaf85a4 after EZ SD correction releases.
Chis777/source787ed0d4 is in root hardware-test with validation JSON; replaced769
only after old hash matched. No new physical PCE Exit/save/SD-Lite qualification.
Chis mainEWRAM256568/257024, IWRAM15240; Lite IWRAM15648;16KiB stack unchanged.
SD/Lite flash headroom27648/11264B. Public769 unchanged. Preserve compact resources
and do not spend remaining456B Chis main-RAM without recovery. See build-777 JSON.

Atari separate /tmp prototype now compiles current devkitARM and renders generated
4KiB solid-color6502 diagnostic in stockmGBA (160x96 at35,25). Source-only recipe
normalizes case/globals, corrects palette256 bound and moves large buffers to
EWRAM; old objects/embedded games excluded. Not an external plugin or safe physical
startup yet: standard gba.specs startup WAITCNT needs review, runtime arguments,
return, timing, controls, banks and licensing/provenance remain. Retain reproducible
recipe in the project before session close; no Atari core bundled/claimed.

Atari source recipe and optional mGBA pixel check now tracked under tools/;
ATARI2600-PORT-PLAN.md documents clean pinned source/build/run and limitations.
Modern GCC16.1 source build and exact diagnostic-frame test passed; validation
JSON records hashes. No Atari binary/core imported, no firmware inputs changed,
no new dependency/BIOS. Continue with safe startup before runtime Pogo arguments,
Exit and controlled timing/controls/bank tests; resolve missing COPYING before
binary distribution. Chis777 remains the validated physical-test candidate;
this optional prototype does not create a replacement firmware build.

2026-11-24 continuation: Atari custom ROM startup preserves fixed96B ABI,
clears owned BSS/VRAM only and establishes safe WAITCNT/bitmap state. SDK whole
EWRAM clear, not an established fast-wait write, was the confirmed startup issue.
Linked ARM startup +19 runtime2/4KiB copy/mirror/bounds cases pass; mGBA exact
6502 diagnostic passes through the same loader. No runtime Atari binary supplied:
Exit/banked formats/audio/controls/performance/licensing still pending.

Owner reports PCE Exit now works; recorded without assuming an explicit test
build/backend. Reworked HuCard portrait silhouette after viewing online photos;
added reference-informed NGP/NGPC and Atari cartridge icons, original pixels,
existing palette/read-only stream, no photo assets. Host all3/resource ARM checks
pass; native full clean build follows. Added opt-in D-pad showcase mode to existing
native NOR fixture, with synthetic landscape artwork and no launch keys, for
owner-requested README GIFs. Default regression scenes remain unchanged.

Clean799/source30ff43a7 full all3/ARM/host/mGBA/nativeIGM passed; sourceCI45303504271
and all4 PR26 CI45303565021 passed. Chis799 delivered in root hardware-test after
checking/removing superseded777 hash. All boards clean, Chis EWRAM256600/257024
(424B free), IWRAM15240;16KiB stack unchanged. No Atari binary included, public769
unchanged. Owner PCEExit report retained without assuming build/backend.
README GIF work follows with opt-in original sample art; do not rebuild firmware
just for fixture/doc changes. Preserve799 as the current physical-test candidate.

README preview continuation: optional --art-dir imports the original fictional
Title/Box PNGs using the production red-fast216-color cube. Showcase disables
intentional magenta palette/back-page poison and enables real Clean list; ordinary
regression modes retain poison. Exact default scene15/font0/Light/gray GBA hash
633d9ee485d6ca727eb2afe9f11a442f085311e636b95a8247ca630ab25df88f stayed byte-identical.
Actual799 horizontal/vertical motion captures and Start/options previews pass
visual inspection. No new firmware needed for these fixture-only changes.

Owner clarified branding: DS Style Merkin's Mix / Merkin's Mix in current docs;
historical journals/releases retain exact records. Owner799 .a26 Unknown type is
expected without an installed plugin; now prioritize a working MikeDX or PocketStella
external a26 plugin with familiar L+R menus, D-pad/A/B and normal Resume/Reset/Exit.
PocketStella pin1e299b9 has disabled/absent core/video/audio; existing MikeDX native
startup/ROM/render tests are the practical starting point. No a26 binary delivered.
Native Info screenshot also exposes an overlong unlock hint at the bottom; fix
its wrapping/alignment in the subsequent menu parity pass, preserving exact words.

## Recovery / DE launch audit takes priority

Build776 stopped cleanly at Lite link: IWRAM16160 exceeded unchanged stack
start0x03003f00 by32B. Nothing776 was delivered. Moved the fully written-per-frame
512B sprite command buffer to GBA EWRAM (full64 capacity kept, hot pixel code
and16KiB stack unchanged). Partial Lite link nowIWRAM15648/EWRAM241944; memory
guard and36 actual ARM odd-edge cases pass. Full clean777+all3/CI remains pending.
Public/hardware-test769 remains frozen. Source776 includes PCE return/icon and
Start fixes with focused tests; no new physical Exit qualification.

Owner now prioritizes DE SD-launch regression versus Frankie8.2 before other
porting. No interrupted process remains. Continue that audit in ezfomegade lane;
then resume clean SuperFW gates and Atari source prototype. Preserve ownerlock,
private BIOS, artwork archive and session scratch.

## Owner769 PCE follow-up / next candidate in progress

Owner confirms PCE games load at769, but Exit restarts the emulated game and
PCE has no cartridge icon. Recorded prime-build769-hardware-observation.json;
updated current769 known-issue note after archiving its prior body. DE latest
restored/verified v8.4.0; public769 assets unchanged. Backend is not established
by the report. Native PCE lacked portable's known Exit adaptation; candidate
now applies that adapter only to PCE emulator bytes with a validated return
image. Actual native loader ARM and native ROM/header mGBA Exit pass; hardware
return/save timing remains unqualified. GB/GBC bytes remain unchanged.

Added HuCard-style PCE icon using existing shared palette. Unified cartridge
generator/tests replace GG-only names. ICN1 includes both extra tiles; moving
GG out of EWRAM recovers280bytes of data/upload code. Icon pixel/bounds/route
tests pass all3, actual read-only ARM resource oracle passes. No owner ZIP edit.

Start Box geometry now37x37 at39,48 (Title56x37 at30,48). Odd-edge compositor
passes host oracle and36 actual ARM cases (halfword VRAM,332B function stack);
all4 native Start art/style/font captures pass. Full clean all3/CI is next after
focused review; hardware-test/public769 remain frozen. Partial link before
loop-bound experiment used256056/257024 EWRAM and15752 IWRAM,16KiB stack kept.

Atari2600 is now an additional owner goal. Current PLUG pack has no a26 core;
found MikeDX/2600_gba pinned2eb18dd8, legacy Virtual VCS/X2600 GPL source.
See ATARI2600-PORT-PLAN.md. Prototype stays outside tracked source until it
builds and renders generated homebrew; do not ship missing embedded ROMs or
old prebuilt objects. Continue this investigation during clean current-fix gates.

Rejected pair_end scaling-loop variant:93,679 vs93,597 instructions and336 vs
332B stack for the same linked120x80 opaque case; restored the prior form.
These counts are not physical timing. Current focused36-case compositor,
Start art/font4cases, native PCE loader+Exit mGBA, shared icon resource oracle
and all3 icon checks pass. Final partial link256056/257024 EWRAM,15752 IWRAM.
Next: clean commit/build all3 and integration before replacing hardware-test769.

## 2026-11-28 — SuperFW 0.23 and color checkpoint

Commit `e503524` aligns the top bar to 19px and adds ordered Dark and Steel choices while preserving stored IDs. Commit `62340db` integrates reviewed upstream 0.23 at `a58934a7`, including the patch matcher and SD/RTC fixes, while retaining DSSMM bounds and scan windows. The clean `62340db` full verifier passed all three boards and native/host/mGBA checks; see `docs/topbar-color-2026-11-28.json` and `docs/upstream-023-validation.json`. This is software evidence only. Next: integrate through `dssmm`, recheck final release source, and prepare numbered hardware-test/readme artifacts only from validated images.

## 2026-11-30 — Start selection motion checkpoint

Source `bad2587bd17328fbfafcadc13b3819bf2f4ee510` adds an eight-frame
four-corner transition between the Start panels, including the 19px clock bar.
It reuses the Start background and cached artwork without new image buffers.
The prior `8eaf1ac` keeps the GBA fallback visible when Artwork is Off.
`python3 scripts/agent-flow.py verify superfw` passed locally for Build 945 on
all three boards (643-line log at root `build/verify-superfw.log`); the optional
linked mGBA recorder captured eight distinct transition frames. Hosted run
`46333296061` failed only because that recorder imported Pillow, which CI does
not install. The hosted verifier now uses the dependency-free host test for all
eight rectangle steps; follow-up hosted run `46334469636` passed. SD and Lite images are
497,664 bytes each; Chis is 1,671,680 bytes. Chis EWRAM uses
249,536/257,024 bytes. These are software results, not physical timing or
cart qualification. Next: hosted CI, integration through `dssmm`, then extend
selection motion to Settings and other menu rows within the memory budget.

## 2026-11-30 — Settings home motion checkpoint

Source `584e70f478a43796453e59a27757a71fb8849378` slides the Settings
home selection row across categories and contracts its width during transit.
Rapid input begins from the current interpolated position. The all-board local
`python3 scripts/agent-flow.py verify superfw` passed for Build 950 (642-line
log at root `build/verify-superfw.log`). SD/Lite images are 497,664 bytes each;
Chis is 1,671,680 bytes and uses 249,840/257,024 EWRAM bytes. A linked Chis
mGBA recording of two Down presses showed 17 distinct selection-region frames.
Software rendering is qualified; physical timing is not. Hosted CI run
`46338001601` passed; integration and hardware-test packaging are next.

## 2026-11-30 — Recovered Interface motion checkpoint

Recovered the interrupted Interface row animation and brought the browser and
linked Settings preview fixtures up to date. In-page selection moves over
eight frames; scrolling or switching font resets the animation to the new
row geometry. Linked Chis mGBA captures showed four distinct displayed
selection-region frames for each font and settled on the destination row.
The browser-preview mGBA smoke check passed with 11,016 synthetic-art pixels.
Build 954 software artifacts used source
`a53db98747044ceb13a0ee91ecc98d8decb12fae` plus the recovered changes:
SD and Lite are 498,176 bytes each; Chis is 1,671,680 bytes. The full local
`make verify-superfw` passed (655-line `build/verify-superfw-interface.log`).
The worktrees that vanished in the crash were recreated on their existing
branches. Next: the Satoru migration takes priority over further parity work.

## 2026-11-30 — Satoru GB/GBC handler

SuperFW SD, Lite and Chis now build the pinned `superchis` Satoru variant into
`GCEM`. A release-only shoulder tap changes screen size; L+R opens the text
menu. Lite fits at 506,880 bytes with size optimization and level 9 resource
compression. Chis keeps its original NOR entry points and places the media
directory after them. The all-board Build 955 sizes, loader checks, Acid2
results and save fixtures are recorded in `docs/plugins/SATORU.md`.

## 2026-12-02 — Carousel responsiveness optimization

Commit `1e312e36ad1e2d17cd58ebdfaa02672444369462` adds an opaque-image fast
path to cropped artwork scaling and selects the measured background DMA
threshold of 32 halfwords. The horizontal Title mGBA fixture improved from
564,321 to 533,758 synthetic render cycles/frame (30,563 cycles, 5.4%);
horizontal Box measured 466,537, vertical Title 414,360, and vertical Box
374,749. The transparent-blending experiment was discarded because it
regressed the measurement.

Artwork/background pixel checks, all ten background comparisons, feedback
and navigation tests, and `make verify-superfw` passed. The full verifier
built SD (522,240 bytes), Lite (504,320 bytes), and Chis (1,880,576 bytes)
as Build 1027 from the clean source commit. Software-only candidate images
and SHA-256 values are in `hardware-test/superfw/build1027/`. These synthetic
render measurements do not measure physical input latency or qualify hardware.

## 2026-12-02 — ROM option arrow refinement

Commit `73019b890e60babfce6f28df4586c733c76d8764` corrects the option arrows'
palette roles and outward orientation, positions the L/R glyphs fully inside
compact triangles, and centers the ROM information, Patching and Loading
titles. New `test-load-popup-visuals.sh` captures the production renderer in
both themes for all three tabs and checks inverse colors and panel-safe bounds.
All six captures were visually inspected and passed the pixel checks.

`make verify-superfw` passed for all boards (548-line log, 1,231 seconds).
Build-set identity/integrity passed for clean Build 1029: SD 522,240 bytes,
Lite 504,320 bytes, Chis 1,880,576 bytes. Images and per-board manifests are
staged in `hardware-test/superfw/build1029/`; SHA-256 sums are verified.
Superseded local packages 1026, 1008, 1017, 1021 and 1022 were removed;
Build 1027 was preserved unchanged. This is software evidence only; Build 1029
awaits physical testing.

## 2026-12-07 — Oversize plugin games launch plugin-only instead of failing

Selecting a game larger than the appended SDRAM layout (14 MiB payload
bound in `pogo_layout`) failed the whole PogoShell launch with "Invalid
plugin/game size." Large `.agv` videos for the streaming gbavid plugin
(up to 2 GiB) hit this on SuperChis. `load_pogo_plugin` now falls back
to `pogo_layout_plugin_only`: the plugin is copied and launched with
ABI game size 0 (file-name strings preserved), so storage-capable
plugins open the named file from SD themselves; plugins without storage
show their own no-game screen rather than a loader error. Normal
appended launches are unchanged.

Evidence: all three boards build (`make superfw BOARD=chis|sd|lite`).
In the pogo.gba mGBA harness with a source-built Chis firmware, a
15 MiB `.agv` selected in the menu launches gbavid, which streams it
from SD (`load_failures=0`); a small appended `.agv` still plays.
Physical SuperCard behavior remains UNVERIFIED pending owner testing.

## 2026-12-08 — Full selected path in PogoShell arguments

`pogo_arguments` appends the selected file's full path as a third
string in the 96-byte ABI block (after the unchanged plugin/file
short names). Oversize plugin-only launches (gbavid) open that path
directly instead of scanning the card by name; older plugins stop
at the second string and are unaffected. Host ABI test updated with
a third-string assertion and passes on sd/lite/chis; Chis firmware
builds and the gbavid harness plays an oversize /VIDEOS file via
the passed path with the new firmware and via direct-path/BFS
fallback with the previous firmware. Physical testing pending.

## 2026-12-08 — Bundled image viewer (`IMGV`, ICON_IMAGE)

Bundled the pogo.gba JPG/BMP/GIF/PNG viewer (`third_party/image`,
pinned `c257938`) as the `IMGV` vfile on SD/Lite/Chis (38,076 bytes
compressed) for `.jpg/.jpeg/.png/.gif/.bmp` through the portable
PogoShell loader; per-extension PLUG override preserved, oversize
files use the plugin-only streaming fallback. Added the native-style
`ICON_IMAGE` cartridge icon (palette-shared; icon stream now
5888/6144 bytes). Build 1513 board images: SD 424,448/524,288, Lite
424,448/507,904, Chis 2,005,504/2,097,152 bytes. Evidence: full
`make verify-superfw` PASS incl. new
`test-native-plugins-arm.py --native-image` (linked loader, all five
extensions, no PLUG file), boot-resources tag sets with `IMGV`, and
cartridge-icon suites; `make verify-all` PASS. Software evidence
only; no physical SuperCard qualification. Detail:
`docs/plugins/IMAGE.md`.

## 2026-12-08 — Menu SFX: DE samples via DMA FIFO; "Sound effects" default Off

Root-caused the owner-reported stuck-on menu noise: `menu_beep`
never set SOUND1CNT_X bit 14 (length-counter enable), so its
constant-envelope PSG1 tone played forever and retriggers only
changed pitch. Replaced the beep engine with a byte-exact
conversion of DE's UIAudio samples (`tools/convert-de-sfx.py` ->
raw `SFXD` ROM-tail asset, 49,200 bytes) played through the GBA
sound FIFO (DMA1 + timer0 @22050 Hz, DE routing `SOUNDCNT_H=0x0B04`),
paired startup/move/accept/back/tab/menu exactly as DE; the menu
loop polls DMA exhaustion and stops cleanly. Interface label is now
"Sound effects" (on-disk key `Sounds` unchanged for shared
SETTINGS.TXT), default Off for new configs. Evidence:
`test-sfx-de.sh` converter check, new `test-menu-sfx-arm.py`
(linked-firmware DMA/timer/FIFO programming for all six triggers,
poll-stop and Sounds-off gate), full `make verify-superfw` PASS.
Boards at Build 1513: SD 473,600 (50,688 spare), Lite 474,112
(33,792 spare), Chis 2,054,656 (42,496 spare). Software evidence
only; no physical qualification. Detail: `docs/plugins/SFX.md`.

## 2026-12-09 — .mb mode-1 cap raised for wrap-load parity

Raised `pogo_ram_valid` mode 1 (`.mb`) from 0x3FBF8 to 0x80000
so PLUG-loaded FluBBa MB images wrap-load through the EWRAM
mirror like the EZ lanes (e.g. the 310,044-byte PCEAdvance
`pce.mb` rejected by the EZ gate on stock 8.4.3). The reset
copy loop was already unbounded; `.mbz` decompressed bound
unchanged. Evidence: `test-pogo-plugins.sh` boundary updated,
full `make verify-superfw` PASS.

## 2026-12-09 — Built-in PCEAdvance: bundled PCEA is now FluBBa pce.mb

Replaced the bundled scptch PCEAdvance native ROM with FluBBa's
`pce.mb` RAM image (310,044 bytes; UPKR at level 9 = 153,181
bytes) under the same `PCEA` vfile tag, launched via the Pogo
loader at mode 1 (wrap-load, cap 0x80000). `.pce` resolution
order is unchanged (PLUG file first, bundled fallback). The
scptch `.gba.bin` stays in `emu/` for portable-plugin tests.

Chis flash did not fit the swap in the post-trampoline assets
region, so compression is now per-resource: Chis enables
firmware and patch UPKR compression (fonts stay raw FONTS_EXT;
SD/Lite sets unchanged), and the PCEA chunk lives in the slack
before the fixed direct-save offset 0x190000. Boot copies PCEA
to SDRAM ahead of the post-trampoline assets, preserving the
vfile directory order; fixed NOR offsets verified unchanged.

Evidence: full `make verify-superfw` PASS; new `--bundled-pce`
ARM case replaces `--native-pce` (linked loader/FatFs with the
real bundled MB — Exit takes the snapshot/stub fallback because
the MB has no recognized reset body, unlike the scptch ROM);
`test-boot-resources-arm.py` PASS on the stamped hardware-test
image. Chis hardware-test build: `hardware-test/superfw/build1542/`
(stamp 1542 = git count 1541 + 1), 2,034,176 bytes, sha256 in its
SHA256SUMS. No physical qualification claimed.

## 2026-12-09 — Correction: Chis boot assets stay raw (Build 1542 withdrawn)

Build 1542 (above) enabled UPKR compression for the Chis
firmware and patch database to create flash slack. Owner
hardware test: white screen. Rule restated by the owner and
adopted: never compress assets that automatically load at boot;
only user-initiated assets (bundled plugins launched on demand)
are compressed. Chis firmware/patches/fonts are raw again,
exactly as before this round; the 153,181-byte PCEA chunk still
fits the slack before the fixed direct-save offset with raw
boot assets (verified by the linker and boot-resources test).
Replacement hardware-test build is Build 1543
(`hardware-test/superfw/build1543/superfw-chis.fw`); the 1542
folder is removed. SD/Lite keep their pre-existing upstream
compressed boot assets, which their size caps require (raw
firmware+patches+fonts exceed 1 MiB against 512K/496K caps).

## 2026-12-09 — SFX SD-overlay fix + info-screen build stamp (Build 1544)

Owner hardware test of Build 1543: long white screen at boot,
menu eventually appears but inputs lag ~30 s and there is no
sound. Root cause: `menu_sfx_play` called `get_vfile_ptr("SFXD")`
and streamed DMA directly from the assets window (0x09E00000)
while the SD interface was mapped (the menu's normal mode);
every other asset reader switches the SD interface off first.
On hardware the scan therefore walked SD registers instead of
the vfile directory (Unicorn/mGBA flat memory masked this),
hanging boot and every retrigger, and DMA never saw samples.

Fix: copy the sample to a bounce buffer in the SDRAM gap at
0x08E00000 (between the 14 MiB plugin aperture and the font
base; readable while the SD interface is mapped, like the
fonts) under the unmapped mode, then DMA from the bounce with
the SD interface restored. `test-menu-sfx-arm.py` now asserts
the bounce address and byte-exact bounce contents.

Also fixed the info-screen build number not updating between
stamped builds: `make` did not rebuild the payload when only
`DSSMM_BUILD_NUMBER` changed, so the screen kept showing the
previous build. the generated build-stamp header (mtime moves only when the
number changes) is now a dependency of `firmware.ewram.gba`.

Replacement hardware-test build: 1544
(`hardware-test/superfw/build1544/superfw-chis.fw`); the 1543
folder is removed. Verify the info screen shows Build 1544.

## 2026-12-09 — SFX v2: EWRAM chunked bounce (Build 1545)

Build 1544 owner test: boot and responsiveness fixed, but no
sound and PCE/TG16 games no longer load. The SDRAM-gap bounce
(0x08E00000) still puts DMA reads on the cartridge bus:
inaudible on SuperChis and contending with plugin unpack
during launches. SuperFW v2: DMA streams only from an EWRAM
`.sbss` bounce buffer (8192 bytes), refilled by
`menu_sfx_poll()` in chunks directly from the `SFXD` asset
under the unmapped-SD mode (startup clip = 5 chunks, timer
keeps running across refills). `test-menu-sfx-arm.py` asserts
per-chunk buffer contents and the refill sequence.

Replacement hardware-test build: 1545
(`hardware-test/superfw/build1545/superfw-chis.fw`); 1544
folder removed. Test: boot speed, responsiveness, audible
SFX on/off, PCE launch, info screen shows Build 1545.

## 2026-12-09 — PCE reverted to original scptch ROM; SFX EWRAM bounce (Build 1546)

Owner direction after the MB-bundle hardware failures (1544:
silent + PCE not loading; DE .mb white-screen hang): SuperFW
reverts to the original built-in PCE plugin — the committed
scptch ROM under `PCEA` on the native loader path, single-copy
boot layout, `--native-pce` ARM test restored (all reverted
from HEAD). The EZ lanes instead bundle upstream `pce.gba`
(type 12, bootmode 3). SFX remains the EWRAM chunked bounce
from the 1545 entry above (1544's SDRAM-gap bounce was silent
and contended with unpack; 1545 was superseded pre-test by
this revert, so no 1545 hardware placement).

Replacement hardware-test build: 1546
(`hardware-test/superfw/build1546/superfw-chis.fw`, info
screen must show Build 1546).

## 2026-12-09 — SFX v3.1: Timer1 IRQ bit fix (Build 1548)

Build 1547 owner test: PCE boots/exits, per-input click sounds
correct, but random static and the startup sound keeps
repeating on inputs. Cause: expiry capture used IRQ bit 7
(0x0080 = SERIAL) instead of Timer1 bit 4 (0x0010, per
libgba IRQ_TIMER1), so `menu_sfx_expired` was never set, the
REPEAT DMA looped the startup chunk indefinitely, and poll
never refilled/stopped. Fixed all IE/IF/handler sites to
0x0010; test asserts the correct bit.

Also: toggling Sound effects off mid-clip now stops playback
in `menu_sfx_poll()` (owner on 1547: disabling sounds left
static playing while button sounds stopped).

Replacement hardware-test build: 1548
(`hardware-test/superfw/build1548/superfw-chis.fw`).

## 2026-12-09 — SFX v3.2: Timer1 wrap-detect expiry (Build 1549)

Build 1548 owner test: garbled static gone, per-input sounds
correct, but holding dpad to scroll also replays the accept
sound at random. Cause: a Timer1 expiry landing inside the
VBlank handler is lost (the handler clears all IF bits), so
the REPEAT chunk loops until the next input. `menu_sfx_poll()`
now also detects the Timer1 counter wrap directly (counter
reloads on overflow; poll runs every frame, chunks last
>= ~37 ms), which cannot be lost. Regression case in
`test-menu-sfx-arm.py`.

Replacement hardware-test build: 1549
(`hardware-test/superfw/build1549/superfw-chis.fw`); the
1548 folder is removed (1548 was verified staged but the
wrap fix supersedes it before announcement).

## 2026-12-09 — SFX stopped at firmware-update entry (Build 1550)

Build 1549 owner test (flashing 1548 -> 1549 with sounds on):
garbled screeching during the update. `start_flash_update()`
blocks the main loop, so `menu_sfx_poll()` never runs and the
REPEAT DMA loops the accept chunk for the whole flash.
`menu_sfx_stop()` is now called at update entry (plugin
launch entries already stopped SFX). Replacement build: 1550
(`hardware-test/superfw/build1550/superfw-chis.fw`); 1549
superseded before announcement.

## 2026-12-09 — SFX v3.3: Timer1 IRQ stops chunk at expiry (Build 1551)

Build 1549 owner test: no garbled noise, per-input sounds
correct, but the accept sound still replays at random while
scrolling (wrap-detect alone can miss when a frame blocks
longer than a chunk, e.g. SD thumbnail loads). Expiry now
halts DMA/Timer1 directly in the Timer1 IRQ
(`menu_sfx_stop_from_irq`, DE parity); poll only refills the
next chunk or finishes the stop, with wrap-detect retained as
backup. Replacement build: 1551
(`hardware-test/superfw/build1551/superfw-chis.fw`); 1550
superseded before announcement.

## 2026-12-09 — SFX: no loader-entry stop; flash-update host stub (Build 1552)

Owner on 1549: short garbled sound when loading a game. The
loader-entry `menu_sfx_stop()` (added in v3) truncates the
accept clip mid-sample at unpack start. Removed from
`load_pogo_plugin`/`load_extemu_rom`: with IRQ-stop expiry the
clip finishes cleanly (~110 ms) during unpack and DMA reads
only internal RAM — the state 1546 already proved can load PCE
fine. Firmware-update entry still stops SFX (blocking flash).
Also added the `menu_sfx_stop` stub to `flash-update-test.c`
(verifier host-test failure). Replacement build: 1552
(`hardware-test/superfw/build1552/superfw-chis.fw`).

## 2026-12-09 — SFX v4: whole-clip SDRAM bounce, no refill (Build 1553)

Build 1552 owner test (after 1549's scroll repeats): selection
sound still plays at random while continuously scrolling, and
a faint extra sound plays alongside cursor movement on the
start screen. The chunked EWRAM refill design (1547+) is
replaced wholesale: the whole clip is copied to the SDRAM gap
bounce buffer at 0x08E00000 (like 1544, but now with DE's
REPEAT + Timer1-IRQ-stop mechanism instead of finite-count +
poll-on-count, the likely 1544 silence cause), Timer1 IRQ
halts DMA at the exact padded sample count, and poll only
finishes stops (sounds-off toggle / lost-flag wrap backup).
No refill, no chunk boundaries, no replay paths.
`test-menu-sfx-arm.py` updated (whole-clip contents, single
expiry stop). Replacement build: 1553
(`hardware-test/superfw/build1553/superfw-chis.fw`).

## 2026-12-09 — Adversarial audit: patchengine path guard

- `load_rom_patches` length-guards `romfn` before copying into the
  stack `tmp[MAX_FN_LEN]` buffer (plus `.patch` room). Callers were
  already bounded by construction (browser paths are built into
  MAX_FN_LEN buffers with length checks); the callee is now safe
  for any caller. `replace_extension` itself was already bounded.
- Audited clean (no change): recent-list flush (`coff` invariant
  < 772 of the 1024-byte buffer), recent insert/delete count math,
  ROM-config/settings bounded reads (128-byte buffer, rdbytes
  clamped), artwork loader fixed-size reads with width checks,
  plugin path construction (extension length-guarded, 64-byte
  paths), save rotation temp names (length-guarded).
- Space: payload-stage EWRAM at 95.08% (244,376 B) and the Chis
  image at the 2 MiB board cap leave no safe reclaim this pass;
  emulator payloads are already LZ-bundled and boot assets must
  stay raw on Chis per the 1542 lesson.
- Chis build + `test-menu-sfx-arm.py` + `test-boot-resources-arm.py`
  + `make verify-superfw` PASS. Software evidence only; SD/Lite
  remain hardware-unqualified.

## 2026-12-10 — Roll updated PocketNES (PCEAdvance unchanged)

Vendor tree updated on `dssmm` (see `third_party/pocketnes/UPSTREAM.md`):
PocketNES `nes.gba` `6ee9fbdf…` (9.99 rebuild-tree adoption,
probe-disabled hardware-validated candidate, replaced in place
upstream under `pocketnes-v9.99`). SuperFW's `build-pocketnes.sh`
now verifies + stages the vendored release binary. PCEAdvance is
**not** rolled here: SuperFW keeps its scptch PCEAdvance
(`emu/pceadvance-v7.5-scptch.gba.bin`) per owner direction.
Full `make verify-superfw` PASS (SD/Lite/Chis builds + native
tests). Assets rebuilt at the same build number (1672) via
`DSSMM_BUILD_NUMBER=1672` for in-place replacement. Software
evidence only; SD/Lite remain hardware-unqualified, no
board-specific physical qualification claimed for this asset.

## 2026-12-10 — Port DE AMRE save-type fix (PTDB override)

DE→SuperFW port audit: everything else DE-side is already present
or architecturally pre-empted in SF. The one genuine gap was data:
the bundled PTDB encodes Mario Kart (AMRE/AMRJ/AMRP) as EEPROM
(`save_mode=2`, `save_ops=2`), the misclassification DE fixed in
`079fa92` — with the default PatchAuto→PTDB policy that truncates
MKSC saves. `patchmem_lookup` (`patcher.c`) now overrides those
three codes to `SaveTypeSRAM` and drops the EEPROM save ops
(mirroring PatchEngine's own SRAM handling at
`patchengine.c:272-273`, which clears save ops for SRAM games),
leaving the bundled DB binary untouched. Full
`make verify-superfw` PASS. Software evidence only; SD/Lite
remain hardware-unqualified.

## 2026-12-11 — Upstream 0.24 integration

Applied the eight upstream commits between 0.23 (`a58934a`) and
0.24 (`3868e68`) to the DSSMM fork: patcher byte/boundary fixes
(`97c052a`, `d58d7e5`, `db13495`), `copy_func16` cross-boundary
fix (`7f6c2b8`, also bounds-checks handler indices via
`ARRAY_SIZE`), RTC set-status/set-datetime/set-time detection
with new `patch_rtc_setdatetime`/`patch_rtc_settime` routines in
`patches.S` (`8176066`, `b3d2020`), updated `res/patches.db`
(20261210; verified with a host harness built from
`patchmem_lookup` that AMRE remains misclassified there, so the
DSSMM PTDB override still applies), in-game-menu text buffer
widening (`8838780`), and version 0.24. DSSMM's patch-engine
capacity protections are preserved (upstream `push_rtc_op` shape
implemented over `insert_patch`). Full `make verify-superfw`
PASS (SD/Lite/Chis + native tests). Software evidence only;
SD/Lite remain hardware-unqualified.

## 2026-12-11 — Menu SFX adversarial audit fixes

Owner-reported strange audio artifacts during navigation audited
across the SFX engine, trigger paths and IRQ concurrency. Fixes:
- IRQ handler (`main.c`): per-bit acknowledge of serviced
  VBlank/Timer1 bits instead of clear-all-IF (a Timer1 expiry
  latched between check and clear was lost, leaving the REPEAT
  DMA looping garbage past clip end), and `frame_count` now
  increments only on VBlank (Timer1 expiries were drifting
  systime/key-repeat by ~16 ms per clip).
- `menu_sfx_stop_from_irq` now performs the full hardware stop
  (DMA1/TM0/TM1 off, FIFO reset, IE/IF cleared) in IRQ context
  like DE's `UIAudio_StopHardware`, instead of DMA+TM1 only
  (stale prefetched tail burst + held-sample DC until poll).
- Trigger priority now DE order (A > B > START/SELECT > L/R >
  D-pad MOVE; was D-pad first, so chords played the wrong clip),
  and non-move clips fire only on fresh key edges — held A no
  longer machine-gun retriggers ACCEPT every 96 ms fast-repeat
  tick (MOVE still repeats with D-pad holds, as in DE).
- NOR-write entry now stops SFX first (firmware remap under live
  DMA1 streamed flash bytes as audio); firmware-update already did.
- Toggling Sound effects off stops playback immediately in the
  toggle handler (previously a truncated MOVE blip then poll stop).
- `menu_sfx_play` no longer toggles SOUNDCNT_X/master+routing on
  every retrigger (DE sets them once at init): the off/on sequence
  runs only when the master bit is actually clear. Added the DE
  65520-sample clip cap guard (latent; table max is 36704).
- Docs corrected (`docs/plugins/SFX.md`): removed overstated
  "poll refills / IRQ parity" claims; bounce-gap comment now
  states the true unused prefix (256 KiB before `rentries`).
- Browser-preview generator gained a `menu_sfx_stop` forward
  declaration stub for the extracted settings code.
Evidence: Chis build + `test-menu-sfx-arm.py` PASS; full
`make verify-superfw` PASS. Software/emulator evidence only;
artifacts are hardware-audible by nature — retest on Chis
(rapid scrolling, held A, chord presses, Sounds toggle, NOR
write confirm) with the next hardware-test build.

Staged as hardware-test build 1795
(`hardware-test/superfw/build1795/superfw-chis.fw`, 2,058,752
bytes, sha256
`c597fa0412ebcdb15eee83b4dae3963b1d2780317bf59c764f5a9dc746a4864a`;
info screen must show Build 1795), superseding build1792.

## 2026-12-11 — Built-in S8GBA routing fix (sms/gg/sg/sc/col)

Owner report: sms/gg (and other S8GBA systems) do not play via the
built-in payload on SuperFW, while the same S8GBA file in
`/SYSTEM/PLUG` plays, and all systems play on the DE lane. Audit:
the portable loader's bundled-tag chain had no sms/sg/sc/col entry,
so built-ins fell through to the native `vfs:S8GB` legacy-header
path, which does not play on hardware (payload unpack, VFS chain,
synthesized-header layout and `initFileHelper` scan all verified
correct in isolation under Unicorn — failure is in the native
launch environment, same class as PocketNES's documented
native-path black screen). Fix: route built-in S8GBA through the
proven portable PogoShell loader like PocketNES (bundled `S8GB`
payload + ABI block, PLUG loose file still wins); native loaders
remain as fallback. Regression coverage: new `--native-s8gba`
mode in `test-native-plugins-arm.py` (all five extensions through
the bundled payload with no PLUG file, Unicorn replay of the
production loader), gated in `build.sh` for Chis. Full
`make verify-superfw` PASS. Software evidence only; on-card
confirmation with the next hardware-test build required (native
path root cause remains narrowed to launch-environment, not
payload/layout).

## 2026-12-11 — Carousel motion smoothness (background decode cache)

Owner report: carousel scrolling is much less smooth than DE.
Measured costs (Unicorn instruction counts on production code):
one 120x80 scaled blit ≈ 90k instructions, and the RLE background
decode ≈ 91k — during motion SF paid both every frame (full
background re-decode + three scaled blits from SDRAM), exceeding
the ~280k-cycle frame budget before bus waits, hence judder.
DE avoids this by materializing the background once and restoring
only item rects with its VRAM-resident compositor. SF now caches
the decoded background per (dark,kind) in the SDRAM gap
(0x08E10000, clear of the SFX bounce and SDRAM state): settled
frames DMA it whole; motion frames restore only previous/current
item rects via DMA and skip the decode entirely. Borders and
rounded-corner transfers are deferred to settled frames.
Remaining cost is the three software-scaled blits from SDRAM
slots (structural: Chis EWRAM has no room for fast-memory copies,
unlike DE's PSRAM/VRAM-resident path). Carousel host test stubs
updated for the cache statics. Full `make verify-superfw` PASS.
Software evidence only; subjective smoothness needs on-card A/B
against build1798.

## 2026-12-11 — Carousel ghosting fix (per-page prev rects)

Owner report on build1803: smoother, but slight ghosting/leftover
art when scrolling quickly. Cause: the motion rect-restore tracked
only the previous frame's item rects, but Mode 4 pages alternate
per flip — the page being rendered last showed items from two
frames ago, whose edges the restore didn't cover. Prev-item rects
are now tracked per page (restored for the page being drawn) and
restore rects are expanded 1px per side to cover the blit's
even-alignment/box-art recentering. Full `make verify-superfw`
PASS incl. carousel-cache host test (stubs updated) and browser
preview pixel checks. Hardware A/B vs build1803 requested. Staged as hardware-test
build 1806 (`hardware-test/superfw/build1806/superfw-chis.fw`,
2,058,752 bytes, sha256
`385ae9a2d434efdb15b6c6d928f03c5cf86b553507991488b4be5ead522c56e9`;
info screen must show Build 1806). Staged as hardware-test
build 1812 (`hardware-test/superfw/build1812/superfw-chis.fw`,
2,058,752 bytes, sha256
`4f31719496290a38b6eba1936b5be7ca1d16c32755c0bacd8de8479835e8e1fe`;
info screen must show Build 1812).

## 2026-12-11 — Selection bar height +1 (top pixel)

Owner feedback on build1812: centering good, but a visible gap
remained between the frame border and the top row's bar, and the
bar could be 1px taller with the extra pixel on top (bottom edge
confirmed good). DS bar is now 14px starting 1px into the row
(bottom edge unchanged; measured rows 95-108 on the Colour row vs
ink 98-106). Bottom clamp/frame protection unchanged; geometry
host test updated. Full `make verify-superfw` PASS.

## 2026-12-11 — Settings selection bar centering fix

Owner report: the settings selection bar sat ~2px too high
relative to the highlighted text. Measured on a captured
Interface frame: bar rows 94-106 (center 100) vs value-text ink
rows 98-106 (center ~102) — DS font ink starts 4px into its cell.
`draw_menu_selection` now offsets the DS-theme bar 2px down
(centered on ink, even 2px margins top/bottom in the capture);
the existing bottom clamp (row 149) keeps the lowest row inside
the frame border (last DS row bar ends at 136, well clear), and
the native-theme path is unchanged. `test-settings-highlight.sh`
updated for the offset geometry (frame/gap rows 149-151 still
asserted untouched). Full `make verify-superfw` PASS. Owner
build1812 feedback: centering good, bottom edge good, but a gap
remained between frame border and top-row bar and the bar could
be 1px taller on top. DS bar is now 14px starting 1px into the
row (bottom edge unchanged; measured rows 95-108 vs ink 98-106
on the Colour row). Staged as hardware-test build 1815
(`hardware-test/superfw/build1815/superfw-chis.fw`, 2,058,752
bytes, sha256
`c4ec2b920fa7f699a4ac5aa03b1e2e3ad01a3ac3f2a3a3c8313fdf68eb7eaec0`;
info screen must show Build 1815). Staged as hardware-test
build 1809 (`hardware-test/superfw/build1809/superfw-chis.fw`,
2,058,752 bytes, sha256
`bb1968770d9a99be561bc7bfa8189e9456dca66f5352bde7dc81e1f022f4b8e7`;
info screen must show Build 1809).

## 2026-12-11 — Rounded corners CUSTOM Only gate fix

Owner report: with Rounded corners set to CUSTOM Only, all game
art was rounded instead of only CUSTOM-folder art. The list and
carousel sites used `art_rounded_corners != 0`, ignoring the mode
value. Now DE-parity (`Launcher_RoundedCornersForCustom`):
`artwork_info` gains a `custom` flag set by the CUSTOM-folder
loaders in `artwork_file.c` (named candidate 1 and directory art;
mirrored/game-code paths remain false), and a `thumb_rounded_for()`
helper gates list/carousel rounding on it in CUSTOM Only mode
(Full/No Start still round all; Start screen keeps DE's Full-only
gate). Host regression asserts added in `artwork-file-test.c`
(custom true for CUSTOM/box-custom, false for mirrored/game-code)
and a `thumb_rounded_for` stub in `test-carousel-cache.sh`.
Full `make verify-superfw` PASS. Software evidence only.

Staged as hardware-test build 1803
(`hardware-test/superfw/build1803/superfw-chis.fw`, 2,058,752
bytes, sha256
`8c3404f0d76d6a36b70fb4cc93b366d40b792c5b59f14d3c7cd036548999b3fd`;
info screen must show Build 1803) for owner A/B smoothness test.

Staged as hardware-test build 1798
(`hardware-test/superfw/build1798/superfw-chis.fw`, 2,058,752
bytes, sha256
`da5d70ca3a2fca32eaf207a2c7b176128136ad4a5115b55261e8d17beb5f32be`;
info screen must show Build 1798), superseding build1795.

## 2026-12-11 — Hardware-test build 1792 staged (Chis)

Staged `hardware-test/superfw/build1792/superfw-chis.fw`
(2,058,752 bytes, sha256
`56ed1275d41f2bddcf2dfdb4082e26c0a8a8026497352a9338395a986c084d1a`)
from lane tip `89767a0` (upstream 0.24 + PocketNES roll + DE AMRE
port). Info screen must show Build 1792. Software-verified only
(full lane verifier PASS at this source); no physical
qualification claimed.

## 2026-12-11 — Build 1798 owner hardware confirmation (Chis)

Owner tested build1798 on SuperChis: GG and SMS both play through
the built-in S8GBA portable routing (fix verified on hardware);
menu sounds improved with fewer mystery artifacts (SFX audit
fixes effective). Publication deferred by owner decision pending
plugin updates being finished at voluptuary/pogo.gba, to be
included in the next publish round. No asset changes made.

## 2026-12-11 — Plugin roll: PCEAdvance v7.7.3 portable, GBAmp3 built-in, SFXD compressed, carousel name-ghost fix

- PCE: bundled PCEA is now the pogo.gba v7.7.3 ROM via the
  portable loader (scptch native build retired; `vfs:PCEA`
  entry removed, EMU-folder file entry kept). New
  `reset_pce_pogo` adaptor pattern (visoly doReset body) makes
  Exit reach the return stub; preview harness exits green and
  Bloody Wolf renders (previous payload 100% black in mGBA).
- Image viewer v1.0.3 + Satoru v1.02 vendor refresh; S8GBA/
  NGPGBA `feed8c7` Makefile fix. Bundling: SD gains S8GB+PCEA
  (508,416/524,288), Lite gains S8GB only (486,400/507,904;
  PCEA over by ~635 B).
- GBAmp3 v1.0.0 MP3G: Chis-only builtin in the pre-directsave
  slack (205,536 B measured; chunk 54,993 B hybrid build +
  header, ~149,827 B slack remains). Boot copier places the
  MP3G directory entry first in SDRAM; fixed NOR offsets
  unchanged (test-boot-resources asserts). SF build is the
  hybrid (-Os glue, Helix -O3 untouched); SD/Lite use PLUG
  staging (portable loader probes PLUG/mp3.gba first).
- SFXD compressed (49,200 -> 17,216 B) and unpacked once on
  first play to SDRAM 0x08E20000 (hole after the 38,400-byte
  carousel bg cache, before state entries at 0x08E40000).
  This funded the SD/Lite additions above.
- Carousel name ghost fix: during DS-theme motion only item
  rects were restored from the cached background, so the
  previous selection's name showed through under the incoming
  name. The name band (horizontal 42,122,156x16; vertical
  98,85,136x16) is now restored from cache in the same motion
  pass before the new name is drawn.
- Verification: full `make verify-superfw` PASS (all boards,
  boot-resources incl. slack MP3G, native-plugin ARM incl.
  portable pce.gba Exit hook, menu-SFX ARM on the compressed
  bank, plugin-preview Exit green, carousel host suite).
  Software evidence only; Chis hardware retest requested
  (PCE video/Exit, GBAmp3 playback, boot with slack chunk,
  carousel name during scroll).
Staged as hardware-test build 1841
(`hardware-test/superfw/build1841/superfw-chis.fw`, 2,042,368
bytes, sha256
`15e50649d5af60d228783dc54338437f64106ba3d81fd288e3e17110f153a925`;
info screen must show Build 1841).

## 2026-12-11 — Selection bar +1px top pixel; carousel ghost owner-confirmed

Owner on build1841: carousel name ghosting is gone (hardware
confirmation of the name-band restore fix). Remaining nit from
build1815 feedback: a 1px gap between the top settings row's
selection bar and the frame border. DS bar is now 15px starting
at the row top (bottom edge unchanged; measured rows 94-108 vs
ink 98-106 on the Colour row, previously 95-108). Native theme
unchanged; bottom clamp at 149 unchanged. Geometry host test
updated. Full `make verify-superfw` PASS.

## 2026-12-11 — Settings home label: "Open SYSTEM" -> "System"

Owner direction: on the EZ lanes the entry opens the SYSTEM
directory in the browser, but on SuperFW it opens system
options, so the shorter label fits. Settings home category
renamed (DE-parity label deliberately diverged here). Full
`make verify-superfw` PASS.

## 2026-12-12 — GBAmp3 hybrid reverted to upstream -O3; build1857 hardware-good

Owner tested build1857 on hardware: good (boot with slack MP3G
chunk, "System" label, selection bar, carousel). Owner also
measured the built-in (hybrid) MP3 at ~77% decode-load vs
70-71% for the PLUG-staged upstream plugin. The -Os glue build
is reverted: SuperFW now builds the upstream -O3 binary
byte-identical to the EZ lanes/release (144,456 B, sha256
1973d3c9...; MP3G chunk 66,173 B at level 4, slack remaining
138,659 B). Full `make verify-superfw` PASS. Owner A/B meter
check requested (builtin vs PLUG on Chis; expect identical now
that the payload matches).

## Help repository link follow-up

`e791ae39`: `make verify-superfw` passed on SD, Lite, and Chis (Build 2520; `build/verify-superfw.log`). The focused Help test checks five topics and the repository link in About. The staged Chis Build 2511 uses the same firmware source with an earlier build stamp. Cartridge testing is pending.

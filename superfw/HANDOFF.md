# superfw cold-start handoff

Purpose: current state for the independent SuperCard SD/Lite/Chis lane. Read
root `AGENTS.md` and [`docs/AGENT-QUICKSTART.md`](../docs/AGENT-QUICKSTART.md)
first; this file replaces the pre-compaction chronological handoff.

## Current state

- The ordered SuperFW shared-functional subset now includes a production-backed
  SYSTEM wrap-scope assertion matching the EZ “On, Not SYSTEM” behavior.
  `scripts/test-launcher-wrap-system-host.sh` extracts `wrap_enabled_for()` and
  covers Off/On/On-except-SYSTEM, case-insensitive SYSTEM descendants, sibling
  prefixes and pathless NOR/Recents. `scripts/test-ingame-contrast.sh` generates
  the in-game menu message header in its temporary directory from
  `res/messages.py` so clean CI checkouts do not depend on ignored build output.
  Focused tests and full
  three-board verifier pass (546s; `build/verify-superfw.log`); clean-checkout
  CI fix verified by focused test. Software evidence only.

- Unpublished plugin-refresh candidate (2026-12-17, commit `316c9661`):
  refreshed source pins/docs for Satoru v1.13, GBAmp3 v1.0.8, GBAtxt,
  GBAvid, NGPGBA and Atari 2600. `python3 scripts/agent-flow.py verify
  superfw` passes (898s; `build/verify-superfw.log`). The published Build
  2189 assets remain unchanged pending the authorized in-place replacement.
  Software-qualified only; no new board-specific physical qualification.

- Hardware-test candidate Build 2242 (2026-12-17, commit `ac08be95`): Chis
  image at `hardware-test/superfw/build2242/superfw-chis.fw` (2,073,088 bytes,
  sha256 `2353db307386464bc53451784700b95234ad5c07547e22256dc61c91b61c2a4f`;
  Info screen must show Build 2242). Follows Build 2239's size-settle fix by
  rounding signed carousel position interpolation; guards against the
  outgoing art's final one-pixel left/right or vertical shift. Focused motion
  geometry tests pass; full agent-flow verifier PASS (452s) and full Chis
  package checks PASS (206s), including linked compositor replay. Software
  qualified only; awaiting owner hardware observation.

- Hardware-test candidate Build 2239 (2026-12-17, commit `6e1ee41e`): Chis
  image at `hardware-test/superfw/build2239/superfw-chis.fw` (2,073,088 bytes,
  sha256 `c925645c877a2eac55431764107368bc048931989ec6236700e4a76f668e8701`;
  Info screen must show Build 2239). Fixes the delayed one-pixel outgoing-art
  shrink by rounding carousel size interpolation to nearest; focused regression
  covers offsets ±1 in both orientations. Full agent-flow verifier PASS
  (449s) and full Chis build checks PASS (206s), including linked compositor
  replay. Software-qualified only; awaiting owner hardware observation.

- Hardware-test candidate Build 2236 (2026-12-17, commit `db0adff5`):
  Chis image at
  `hardware-test/superfw/build2236/superfw-chis.fw` (2,073,088 bytes,
  sha256 `1393227f5048986e0a0b552592c162738bda6a4a981bfe761a51b84fd703740b`;
  Info screen must show Build 2236). Kernel inputs are identical to the
  verified `2af54cd6` (full agent-flow verify PASS 462s); the staged
  board build was packaging-only. First candidate with the carousel
  halving ease-out motion, ARM-mode artwork blit and offscreen-item
  skip; software-qualified only, awaiting owner hardware observation.

- Carousel performance and smoothness (2026-12-17, commit `2af54cd6`):
  carousel artwork blits run in an ARM-mode IWRAM scaled/cropped
  compositor (sampled general path only; dedicated half-size and
  4-pair word-load variants were measured slower and reverted), and
  carousel motion is a stateless halving ease-out (256→128→64→…→1→0)
  with per-frame composition, replacing the old fixed 48-unit steps;
  this gives every carousel view (SD/Recents/NOR, Horizontal and
  Vertical) the same smooth transition. Fully offscreen carousel items
  are skipped before cache/blit/fallback-icon work. Preview mGBA ROM
  fixture only (not physical FPS): artwork cycles 252,983 → 231,309
  at offset 0 (177,540/174,055 at offsets 128/256); linked-kernel
  compositor oracle 36 cases, stack 332 B. Full
  `python3 scripts/agent-flow.py verify superfw` PASS (462s); SD raw
  ROM 523,936/524,288 (352 B headroom), Lite 500,224/507,904, Chis
  2,073,088/2,097,152. Software-qualified only: on-card smoothness and
  speed remain unqualified until owner hardware testing.

- List-view artwork layering (2026-12-17, commit `4b9cfabc`, Build 2231): with
  art shown, the SD browser List view draws the selection bar full width behind
  the artwork, so transparent art pixels reveal the bar and opaque pixels cover
  it; names and sizes stay clipped around the art rectangle. DSSMM themes use
  the framebuffer bar alone for SD, Recents and NOR lists (the 16px
  semi-transparent OAM strip is gone), while native themes keep the OAM strip
  only when it cannot overlap artwork. Full
  `python3 scripts/agent-flow.py verify superfw` PASS (441s); focused
  `test-list-artwork.sh` covers 120px/80px art, transparent/opaque compositing,
  art-edge continuity and OAM suppression. Software-qualified only; hardware
  retest pending.

- Published checkpoint (2026-12-17): v8.5.0-superfw firmware assets were replaced in place from source `4ed4d8e5`; the release title now says Build 2189. The full all-board release verifier and hosted lane checks passed; downloaded assets matched. Plugin roll includes GBAtxt v1.0.1 and Atari 2600 v0.3.18. Software-qualified, with no board-specific physical qualification for 8.5.0. See `docs/releases/v8.5.0-superfw-publication.json`.

- Development checkpoint (2026-12-16, commit `8011044b`): the portable
  PogoShell filename argument now carries up to 47 bytes, bounded by the shared
  EWRAM argument block; the legacy table field keeps its first 32 bytes. Focused
  loader tests pass on SD/Lite/Chis and full `make verify-superfw` passes in
  531s, including linked native-plugin ARM replay and mGBA checks. Software
  verification only; no hardware or large-file streaming performance claim.
- Hardware-test build 1861 (2026-12-12): Chis image at
  `hardware-test/superfw/build1861/superfw-chis.fw` (2,042,368 bytes,
  sha256 `b0b97c973165b806ab2e921b6c244d1af288c62332c977d89935370d502ba0b8`;
  info screen must show Build 1861). Source `17be4f1`: GBAmp3
  hybrid reverted to the upstream -O3 build (owner meter: hybrid
  77% vs PLUG upstream 70-71%; build1857 otherwise tested good
  on hardware). Full verifier PASS. Owner A/B requested: built-in
  vs PLUG-staged mp3.gba decode-load meter on Chis (expect
  identical now that the payload matches byte-exact).
- Earlier build1857 (hybrid MP3) tested good on hardware
  2026-12-12: boot/slack chunk, "System" label, selection bar
  and carousel all confirmed. Source `70362d3`: Settings
  home label "Open SYSTEM" -> "System" on top of build1846
  (selection bar 15px; on top of build1841
  (plugin roll: portable PCEAdvance v7.7.3 + Exit adaptor,
  GBAmp3 MP3G slack chunk, SFXD compression, carousel
  name-ghost fix — owner-confirmed gone on 1841 hardware).
  Full verifier PASS. Owner retest requested: top-row frame
  gap, Chis boot (slack chunk copier), PCE Bloody Wolf
  video + Exit, MP3 playback, menu sounds.
- Earlier hardware-test builds 1815/1812/1809/1806 (selection-bar
  and Rounded-corners fixes) remain staged under
  `hardware-test/superfw/` for A/B.
- Adversarial audit hardening (2026-12-09): `load_rom_patches` now
  length-guards the ROM path before copying it into the 256-byte
  stack buffer (callers were already bounded by construction; this
  makes the callee safe for any caller). Audit-verified clean: recent
  flush buffer invariant (coff < 772 of 1024), recent insert/delete
  count math, settings/artwork bounded reads, plugin path/id guards.
  Chis build + SFX/boot-resources ARM tests + full verifier PASS;
  see `PROGRESS.md`. S8GBA is not added on SuperFW: Chis keeps its
  bundled SMSAdvance (`SMSA`) for SMS/GG, SD/Lite have no SMS
  emulator (board caps), and the EZ lanes now ship S8GBA instead.
- PCE stays the original bundled scptch ROM (2026-12-09): the
  `PCEA` asset is again the committed
  `emu/pceadvance-v7.5-scptch.gba.bin` on the native loader path
  (owner-confirmed working on Chis). The FluBBa `pce.mb`
  wrap-load bundle and the upstream ROM Pogo-loader bundle
  were both tried and withdrawn after hardware tests (white
  screen/hang, PCE not loading); boot assets (firmware,
  patches, fonts) stay RAW — never compress automatically-loaded
  assets, only user-initiated bundled plugins are compressed
  (Build 1542's compressed Chis boot white-screened; withdrawn).
  SD/Lite keep their pre-existing compressed boot (required by
  their 512K/496K caps). SFX: the DE-sample DMA engine hung on
  hardware scanning/streaming `SFXD` under the mapped SD
  interface (1543: white screen, ~30 s lag, silent); fixed by
  an EWRAM chunked bounce buffer in 1545, still silent in
  1546 (owner-confirmed; PCE loads fine), so playback now
  mirrors DE exactly (REPEAT DMA + Timer1 IRQ stop); the
  chunked refill left random accept repeats while scrolling
  and faint extra sound on the start screen through 1552, so
  1553 bounces the whole clip through the SDRAM gap with no
  refill machinery (Timer1 IRQ stops at exact sample count). Info-screen build
  number now updates reliably (payload rebuilds when the stamp
  changes via the generated build-stamp header). Hardware-test build 1553
  at `hardware-test/superfw/build1553/superfw-chis.fw` (info
  screen must show Build 1553). See
  `docs/PLUGIN-COMPATIBILITY.md` and `docs/plugins/SFX.md`.
- Built-in image viewer (2026-12-08): pogo.gba JPG/BMP/GIF/PNG plugin
  (`third_party/image`, pinned `c257938`) bundled as the `IMGV` vfile on
  all boards for `.jpg/.jpeg/.png/.gif/.bmp` through the portable PogoShell
  loader (per-extension PLUG override preserved), with the new `ICON_IMAGE`
  cartridge-style system icon. Board images at Build 1513 (with the
  later SFXD asset): SD 473,600/524,288, Lite 474,112/507,904,
  Chis 2,054,656/2,097,152 bytes. Full
  `make verify-superfw` passes incl. `scripts/test-native-plugins-arm.py
  --native-image` (linked loader, all five extensions); software evidence
  only, no physical SuperCard claim. See `docs/plugins/IMAGE.md`.
- Menu audio FIXED: menu_beep wrote duty/envelope to the sweep register
  (0x60), frequency to channel 2 (0x68), enabled only the right output and
  never set master-enable (0x84) — silent on hardware. Rewritten to the
  GBATEK PSG1 map (60 sweep off, 62 duty/length/full constant envelope,
  64 trigger+freq, 80 vol 7/7 both outputs, 84 master on, 88 bias) with
  DE-style move/accept/back/tab/menu pitches plus a startup blip
  (`menu_startup_sound`). Follow-up (2026-12-08, owner-reported):
  those beeps never stopped — `menu_beep` omitted SOUND1CNT_X bit 14
  (length-counter enable), so the constant envelope played forever.
  Superseded by the DE-sample DMA FIFO engine below; the interim
  bit fix was covered by `test-menu-beep`/`test-menu-beep-arm`.
- Menu SFX are DE's samples now (2026-12-08): byte-exact conversion
  (`tools/convert-de-sfx.py` -> raw `SFXD` asset, 49,200 bytes)
  played via DMA1 FIFO + timer0 at 22050 Hz with DE routing, paired
  startup/move/accept/back/tab/menu exactly as DE UIAudio. Interface
  label is now "Sound effects" (on-disk key still `Sounds`), default
  **Off** for new configs. Verified by `scripts/test-menu-sfx-arm.py` on the
  linked firmware (all triggers, poll-stop, Sounds-off gate) and
  full `make verify-superfw`; software evidence only. Board images
  at Build 1513 now: SD 473,600/524,288, Lite 474,112/507,904,
  Chis 2,054,656/2,097,152 bytes. See `docs/plugins/SFX.md`.
- Interface gained DE "Time settings" (>) and "Load style" rows in DE
  order (Time, Clock format, Language, Sounds, Theme, Colour, Load
  style, View mode, View options, ...); Time opens the clock editor,
  Load style toggles Fast/Slow load. View options now uses DE context
  filtering (carousel-only rows, art-position/border conditions).
  Settings home shoulders L/R cycle categories. Scored scene-by-scene
  audit: docs/PARITY-AUDIT-2026-12-08.md (~84% adjusted parity; panel
  frame geometry ~99% identical, remaining gaps: Help pages,
  Favourites/Start source, NOR carousel, list-art rail). Full
  `make verify-superfw` passes (software evidence only).
- Menu standardization pass: submenu rows show a bare `>` indicator
  (View options in Interface; Settings home rows already did). DS
  settings label column shifted 4px left (x=23 -> 19, 93px to the
  divider) so "Rounded corners" fits fully inside the panel. View
  options order now puts Side size directly above Vertical side
  (enum-keyed handlers unchanged). B from View options restores the
  Interface row selected on entry. All DS menus standardized: no
  `< ... >` values anywhere (localized messages embed arrows; DS
  draws strip them in Interface, Games/Hardware settings, and the
  GBA load popups; load-popup action row drops its flanking arrows
  in DS themes). Removed a stray View-options activation in the
  generic Settings handler that collided with SettFastSD.
- GBAvid refreshed to pogo.gba `5d371d9` (File Browser controls moved
  to Controls page 3; 35,184 bytes, sha256 `efbbd4a7...538`). Upstream
  tip `57589f6` touches only A26 candidate staging, no GBAvid change.
  Full `make verify-superfw` passes (software evidence only).
- DE-parity settings: Interface pane now uses DE order/names (Theme,
  Colour, Clock format, Language, Sounds, View mode, View options, Wrap
  around, Start screen, Boot to; SuperFW-only rows trail). New View
  options sub-pane holds Hide system, Clean list, List folders,
  Thumbnails, Art position, Vertical/Horizontal side, Art border,
  Rounded corners, Animations, Side size. DS themes force the exact DE
  DSSMM glyphs (Font row removed; persisted `font` key retained for
  native themes). DS-style values carry no `< >` arrows; rows are DE
  geometry (y=24, 14px pitch, labels x=23/96px, values x=119), so
  "Rounded corners" fits inside the panel. Persisted shared keys and
  values are unchanged. Tilde keeps its documented 7px advance so no
  source pixel is dropped (all other glyphs advance 6px like DE).
- GBAvid refreshed to pogo.gba `0bd5dbe` (35,184 bytes, sha256
  `d4c9fa8d...830`): PocketNES palette-ramp menu text at full
  brightness, tidied Controls/About text, 1.0.2 version string.
- New film-strip video icon (`ICON_VIDEO`) is the default for `.agv`
  files in the file browser. Full `make verify-superfw` passes
  (software evidence only; no hardware qualification claimed).
- Bundled emulators updated: Satoru is now the pogo.gba Merkin's Mix
  v0.99-rc1 `supercard` build (vendored `third_party/satoru`, no DSSMM
  patch; `SLOW_ROM_CART=1` per the new variant), and PocketNES is built
  from vendored source (`third_party/pocketnes`) instead of the pinned
  20130701 blob. The old per-lane Satoru patch files are retired.

- Art position parity: Settings > Interface gained Top/Center/Bottom list-art
  placement (shared persisted `Art position` key, default Bottom like DE);
  the SD list preview honors it and the native preview builder gained
  `--art-position`. Full `make verify-superfw` passes.
- List folders parity: Settings > Interface gained the persisted shared
  `List folders` toggle (default Off like DE); with it on, an SD folder
  holding no launchable files renders as a list even when a carousel view
  is selected. Full `make verify-superfw` passes.
- Built-in payloads refreshed from pogo.gba `main` (`d0bbdaf`): Satoru
  v0.99-rc3 `supercard` (167,672 bytes) and PocketNES (179,752 bytes).
  Our RTCSUPPORT=0 guards were reapplied to the new Satoru tree (still
  required upstream). Full `make verify-superfw` passes, including Acid2
  through the native loaders.
- NGPGBA is now built from vendored pogo.gba `main` source (v0.6.2,
  `third_party/ngpgba` via `scripts/build-ngpgba.sh`) instead of the
  pinned v0.5.7 blob; the `RomHeader` ABI is unchanged so the existing
  loader applies. Native-plugin harness pack run passes for the new
  build; full `make verify-superfw` passes.
- Bundled A26 (Atari 2600, pogo.gba v0.3.14 source) and GBAvid (.agv
  video player, pogo.gba plugin + gbaSD) assets added on all boards
  (`A260`/`GBAV` tags) and routed through the PogoShell loader with a
  bundled-asset fallback when no `/SYSTEM/PLUG` file exists for the
  extension. Native harness pack runs pass for both; full
  `make verify-superfw` passes. Images: SD/Lite 380,416 bytes, Chis
  1,982,976 bytes.
- GBAvid updated to pogo.gba `7fa3526`: menu font glyph fix (wrong
  glyphs from `.` onward), About spacing, and oversize named-file
  autoplay pairing with the plugin-only launch fallback below. Vendored
  `third_party/gbavid` refreshed (plugin/main.c + README; gbaSD unchanged)
  and `build-gbavid.sh` pin bumped; bundled `GBAV` payload rebuilt.
- Bundled plugins refreshed from pogo.gba `main` (`3afa421`): Satoru
  `supercard` (167,688 bytes) and PocketNES (179,824 bytes) gain the
  third-audit SRAM chain bounds; GBAvid (35,272 bytes) gains the
  PocketNES-font menu, B-exit removal, anywhere/BFS streaming, robust
  SuperCard exit fallback, and direct play by the kernel-passed full
  path (third ABI string, PR #34). Build-script pins bumped.
- Oversize plugin launch (PR #33): selecting a game larger than the
  14 MiB appended SDRAM layout (e.g. >14 MiB `.agv` for streaming gbavid)
  now falls back to `pogo_layout_plugin_only` — plugin copied and launched
  with ABI game size 0 — instead of failing the whole launch. Fits within
  the bound are unchanged. Verified by `make verify-superfw`; physical
  SuperCard behavior remains UNVERIFIED pending owner testing.
- Sounds parity: shared persisted `Sounds` (On/Off, default On) plus an
  Interface toggle row. Menu navigation/accept/back play short procedural
  square-wave beeps on GBA sound channel 1 (no sample data); the length
  counter stops playback and host builds compile the beep out.
- Vertical/Horizontal side parity: shared persisted `Vertical side`
  (Left/Right/Center/Custom) and `Horizontal side`
  (Top/Bottom/Center/Custom) keys (defaults Center) align carousel side
  art to the focused card's edges in `browser_carousel_layout`; Custom
  keeps the layout's computed position (Center-equivalent on SuperFW).
  Interface rows added; host motion test asserts all four alignments.
- In-game RTC parity: shared persisted `In-game RTC` (On/Off) maps onto
  the existing RTC patch default (`rtcpatch_default`), so DE-written
  settings files carry the hardware RTC patch choice across lanes.
- Start screen parity: shared persisted `Start screen` (On/Off, default
  On) gates the Start panel at boot (Boot to Start falls back to the SD
  browser when off) and the START-key shortcut to it; Interface row added.
  The shared parser also accepts DE's `List art` spelling for `Art
  position`.
- Quick start parity: shared persisted `Quick start hotkey`
  (None/A/B/Select/Start/Right/Left/Up/Down/R/L, default None) and
  `Last launch mode` (Clean/Addon). Holding the hotkey at boot opens the
  last SD game's folder selected and auto-launches it in the recorded
  mode (temporary Boot mode override through the popup auto-confirm);
  every SD/NOR launch records its effective mode and flushes settings
  before loading. NOR recents are not quick-launched.
- Boot mode parity: shared persisted `Boot mode` (Menu/Clean/Addon,
  default Menu) plus an Interface row. Clean/Addon skip the load popup
  by auto-confirming it after preparation; Clean forces cheats, patch
  engine, in-game menu and RTC patch off (NOR: cheats off), Addon keeps
  the prepared defaults.
- Animations parity: shared persisted `Animations` (On/Off, default On)
  plus an Interface toggle row. Off snaps carousel motion to target and
  disables launcher/interface/settings slide motions; the existing anim
  speed row remains the rate control when animations are on.
- Wrap list parity: shared persisted `Wrap list` (Off/On/On, Not SYSTEM,
  default On) now drives browser/carousel wrapping through
  `wrap_enabled_for()`, honoring the /SYSTEM exception for SD browsing.
  Legacy native `carousel_wrap` migrates in both directions at load.
  The Interface "Wrap around" row cycles all three states.
- WASA pruned: the bundled WasabiGBA core (`WASA`, Chis only) is removed
  from the Makefile bundle list, the rom_boot asset table, and the emu.c
  loader dispatch (`.sv` extension no longer routes to a bundled core;
  external PLUG launch is unaffected). Saves 17,901 packed flash bytes
  (~18,432 in the Chis image) plus its loader glue. The vendored payload
  files remain in `emu/` unused. Also: Chis now builds at `-Os` like
  SD/Lite (Makefile default), recovering ~17.5 KB EWRAM (239,384/257,024
  after both changes) that further parity slices need.
- Boot to parity (backend): shared persisted `Boot to` key
  (Start/SD/NOR/Last game/Recents/Favourites, default Start = today's
  behavior) now selects the initial page/tab in `menu_init`, incl. Last
  game opening its folder with the file selected; Favourites falls back
  to Recents (no favourites page on SuperFW). The Interface row was
  added once the `-Os` rebuild recovered ~17.5 KB of EWRAM headroom.
  Shared-values storage shrank to
  15-byte values with a packed baseline/long flag (longest accepted
  value is 14 chars). Full `make verify-superfw` passes.
- Art border / Rounded corners parity: Settings > Interface gained the
  persisted shared `Art border` (Off/Accent/Black/Grey/White) and
  `Rounded corners` (Off/Full/No Start/CUSTOM Only) keys, defaults Off.
  Custom-art blits (carousel, SD list preview, Start last-played) restore
  masked corner pixels on rounded modes and draw the one-pixel DE border
  contour. EWRAM was recovered by sharing the name tables with settings.c,
  shrinking the shared-values buffer to 24 bytes, corner-row-only masking
  and trimming non-canonical rounded aliases. Full `make verify-superfw`
  passes.
- Side size parity: Settings > Interface gained the persisted shared
  `Side size` toggle (Small/Equal, default Small); Equal keeps SD/NOR/
  Recents carousel side art at center size like DE. The layout function
  takes `equal_sides` and the host motion test asserts Equal geometry.
  Full `make verify-superfw` passes.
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
- Current published firmware: Build 1259 from
  `db2fff9f1827e6c987eaeb85cfbca0e6d8a4e739` (release binaries updated in
  place on `v8.4.3-superfw`: 1096 → 1255 → 1259; downloaded hashes match
  the staged `hardware-test/superfw/build1259/` set). Build 1096 from
  `53351371bf9f1cd843cf00788d23e3ad9dc0a2eb` snapshots a GBA path before
  Recents can reorder its backing table, preventing save/cheat paths from
  resolving through a stale row pointer. The focused Recents regression and
  full standard verifier passed; images, manifests, checksums, logs and test
  steps are under `hardware-test/superfw/build1096/`, with no ROM. SD/Lite/Chis
  images are 518,656 / 506,880 / 1,880,576 bytes.
- The owner confirmed Build 1079 fails only when Emerald is not already the
  most recent entry and is launched from Recents. It loads correctly from the
  SD browser or from Recents when it is already first. In `browser_open_gba`,
  promoting a selected older entry reordered `sdr_state->rentries` while
  `fn` still pointed into that table; later save-path calculation could then
  use the former top entry's path. The owner now reports Build 1096 fixes this
  issue; board, save settings and test sequence were not recorded. See
  `docs/build-1096-validation.json`.
- Build 1079's prior exact-transfer and SRAM-bank checks remain recorded in
  `docs/build-1079-validation.json`; it is not the fixed candidate.
- Build 1075 also reproduced the warning while forcing SRAM conversion for
  128KiB Flash; its tested board was not provided.
- Build 1070's prior Emerald report did not identify the tested board or save
  policy; its firmware assets were backed up locally before replacement.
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
- Release: **8.4.3 Build 1259, normal release** (`v8.4.3-superfw`); firmware source `db2fff9`, tag still points to `dcc53bc`. Binaries were updated in place (1096 → 1255 → 1259) with list selection-bar, pending-save alignment, NOR tab-hint and top-bar list fixes; all-board local verification passed and hosted checks are green.
- All three downloaded firmware assets match Build 1259; folder art and license assets were preserved. The release notes record the Recents save-path fix (1096) and the later list/pending-save/tab-hint fixes. See `docs/releases/v8.4.3-superfw-publication.json`; Build 928 (`v8.4.2-superfw`, source `4093e38`) remains historical.
- Hardware: Only earlier Build 822 has board-identified owner Chis functional
  observations. The owner reports Build 1096 fixes the Build 1079 Recents-only
  failure, but the reported board, save mode and test sequence are not
  recorded. SD/Lite remain physically unqualified. Host tests and CI do not
  establish physical save retention or card compatibility.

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
paths have those recovery steps in software. The Build 1079 symptom is now
explained by the independent Recents filename-pointer invalidation, fixed in
Build 1096; the owner reports the issue resolved, without identifying the
board, save mode or test sequence.

1. Retain the owner's Build 1096 fix report without assigning an unreported
   board or save configuration. If those details are provided, record them in
   `docs/build-1096-validation.json`.
2. SD/Lite remain physically unqualified. Use the board package manifest for
   flash headroom at the exact candidate commit.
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
bash superfw/scripts/verify.sh sd  # also lite or chis
```

Output is log-first: full transcripts are in repository-root
`build/build-superfw-<board>.log` and `build/verify-superfw.log`;
`DSSMM_VERBOSE=1` streams them.

The verifier logs individual concurrent checks in
`superfw/build/verify-checks/`. Direct board verification uses the selected
board for linked checks. The all-board verifier executes board-independent
host and renderer tests once. The normal linked plugin probe samples stack
at basic-block boundaries, protects the IWRAM guard on writes, and checks all
cartridge writes. `DSSMM_ARM_IGM=1` also keeps instruction-level stack
tracking and the ARM in-game menu unpacker replay.

UPKR reuses verified compressed inputs from the local cache. The checked-in
[font encodings](res/upkr-seeds/README.md) also avoid full font compression
on a fresh checkout with matching inputs. Level 9 remains
the default for compressed SD/Lite assets. Their changing EWRAM payload uses
level 6 by default, with the same board size limits and exact ARM
decompression checks. Use `FIRMWARE_COMPRESSION_RATIO=9` to compare against
the former level. The root harness documents the seven-card timing sweep.

## Evidence

- `docs/build-928-validation.json` — published checkpoint.
- `docs/build-1070-validation.json` — save-rotation durability and firmware-size
  checkpoint; hardware retest pending.
- `docs/build-827-validation.json` — workspace/RAM checkpoint and limits.
- `docs/releases/v8.4.2-superfw-publication.json` — publication record; the original Build 911 record is preserved beside it.
- `docs/BUILD-TRACKING.md`, `docs/UI-PARITY.md`, `docs/PLUGIN-COMPATIBILITY.md`.
- `docs/topbar-color-2026-11-28.json` — 19px top bar and ordered Dark/Steel choices; full software verifier passed on the dirty precommit tree.
- Pending-save screen in List artwork mode: the game title text sits at
  y=68 with its selection bar at y=70, matching the glyph ink instead of
  straddling the bar's bottom edge.
- Browser/Recents/NOR list selection bars are framebuffer-filled via
  `draw_menu_selection` like settings rows; the old OAM icon-tile strip
  (plus a single-scanline fill in the SD list) rendered as a faint underline
  or nothing in DSSMM light themes.
- NOR load/write popups now use the same L/R tab hints as the SD load
  popup (`render_gba_tab_hints`) instead of the old unicode arrow text
  glyphs, which rendered as plain black triangles.
- Preview scenes 25/26 removed: the firmware Help category was replaced
  by Info in `f56880b`, leaving harness scenes referencing the deleted
  `launcher_help_topic` symbol (builder KeyError). The builder now
  rejects 25/26 up front; this was harness staleness, not a firmware bug.
- 2026-12-06 rollback: ordered Bayer dithering for Mode-4 artwork
  quantization (`e061b2a`) reverted at owner request to the original
  fixed-lookup quantization. Palette, transparency handling and all later
  fixes (list-row geometry, pending-save alignment, top bar) unchanged.
- 2026-12-05 list-row fix: the SD browser and NOR flash browser still placed
  their first row at y=16 from before the 19px top bar, so in List view the
  top entry straddled/clipped under the bar (Recents already started at
  y=20). Both lists now start at y=20 with 7 visible rows, clearing the
  y=144 bottom bar; page/selection math follows `BROWSER_ROWS` /
  `NORGAMES_ROWS`. `make verify-superfw` passes. Showcase captures use
  `--reference --clock-format 12` (builder option) for a visible
  `03:34 PM` clock and no fixture completion marker in the top-right
  corner; see the capture notes in root `docs/media/README.md`.
- 2026-12-07 SD/Lite size fix for the Satoru v0.99-rc1 `supercard` payload
  (76,080 bytes compressed vs 58,410 for the previous patched build; clean
  SD/Lite images overran by 4,608/16,896 bytes): SD/Lite font packs now zero
  the U+4E00 CJK glyph block (`tools/zero-cjk-glyphs.py`; pack 270,230 ->
  12,228 bytes, one shared seed `sd-lite-fonts.upkr`) and omit `zh` from the
  generated message tables (`DROP_LANGS=zh` on those boards only). Chis keeps
  full CJK glyphs and Chinese. Clean builds: SD 264,192/524,288, Lite
  264,704/507,904, Chis 1,907,200/2,097,152 bytes. Rejected alternatives
  (PocketNES is Chis-only; procedural backgrounds save ~1.2 KB; `-Oz` gains
  nothing) are recorded in `docs/BOOT-RESOURCE-COMPRESSION.md`.
- 2026-12-07 PocketNES bundled on SD/Lite too (`BUNDLE_POCKETNES`
  asset, from updated pogo.gba `main` source in `third_party/pocketnes`),
  not loaded from `/SYSTEM/PLUG`. Clean images: SD 328,192/524,288, Lite
  328,704/507,904, Chis 1,917,440/2,097,152 bytes. Wasabi/NGPGBA/
  PCEAdvance/SMSAdvance remain Chis-only.
- `docs/upstream-023-validation.json` — upstream 0.23 source integration at `62340db`, with clean all-board software verification and linked size limits. Current local hardware-test artifacts live under ignored root `hardware-test/superfw/` with a per-build `README.md`.
- Pre-compaction journals:
  `docs/history/journal-pre-compaction-2026-11-26/`.

## 2026-12-09 — game-sheet demo-art in preview fixtures

Root `docs/media/game-art/` now holds 36 Box/Title pairs cut from the
owner `media/game-sheet-*.jpeg` composites (80x80 DST1 boxes, 240x160
titles; no content keying). `scripts/build-native-settings-preview.py`
loads tiny-digger/dino-splash/solar-knight/cyber-fox/space-marauder
(downscaling 240x160 titles to 120x80) and the synthetic game names
match the new covers. Kernel inputs unchanged, so no verifier rerun.

## 2026-12-09 — SMSAdvance removed; S8GBA built in; PocketNES black-screen fix

The built-in SMSAdvance payload (vfs:SMSA) is removed entirely. SEGA
8-bit systems (.sms/.gg/.sg/.sc/.col) now use S8GBA built from
`third_party/s8gba` (pogo.gba `sdt-opt`): user S8GBA plug file is
probed before the bundled `vfs:S8GB` payload in the native loader
tables, and the generic PogoShell probe (sms plug files etc.) still runs
first. `sc`/`col` extensions are registered.

Owner report: the previously bundled PocketNES loaded to a black
screen on Chis. Root cause: the pogo.gba PocketNES build reads its
ROM address from the PogoShell ABI block at `0x0203FBFC`, which the
native header loader never writes. PocketNES is now served through
the portable PogoShell loader as the bundled `PNES` payload (same
pattern as GBAviad/A26/Image); the native NES table is empty and a
user `nes.*` plug still wins.

All vendored plugins refreshed to pogo.gba `sdt-opt` `572487a`
(Satoru v1.01, PocketNES, NGPGBA, GBAvid v1.0.3, Image v1.0.2,
A26 v0.3.15, S8GBA). PCEAdvance unchanged (pogo.gba binary is
byte-identical on both branches; the scptch conversion stands).
Build/test evidence for the rebuilt release is recorded in
`docs/releases/v8.5.0-superfw-publication.json`.

## 2026-12-12 — CUSTOM/<extension>.bmp artwork fallback (audit)

- Adversarial audit found SuperFW had no EZ-style extension-default artwork
  candidate: CUSTOM name and mirrored name were tried, then (Title) the GBA
  game-code path, but never `CUSTOM/<extension>.bmp`. Added that candidate
  last in `artwork_load` (lowercased, EZ-validated extension characters;
  provenance flagged non-custom, mirroring DE). `scripts/test-artwork.sh`
  passes including new title/box extension cases and an invalid-extension
  case; all three board builds pass their size gates.
- Known remaining gap: no dedicated .mp3 list icon (falls back to the
  generic file icon); the ICN1 tile resource has no music-note tile.

## 2026-12-13 — Audit #2 cleanup (dead code, error returns, test gating)

Removed dead unpackers (`upkrunpack.S`/`unpack.S`) and other dead
functions/decls (`get_vfile_size`, `recent_load`, `parse32le`,
`draw_text_idx8`, `sdcard_side_init`, commented crc block); guarded
log.c backends (no-op `write_log` stub keeps direct callers linking);
checked save/settings/flash-backup close+rename results so failures
report honestly; deduped pogo candidate paths, single
`POGO_PAYLOAD_LIMIT` + layout core, artwork game-code validation;
fixed the broken `test-carousel-cache.sh` stub; wired
test-artwork-cart-bus, test-background-video-bus, test-carousel-cart-bus,
test-migoomba-bundle, test-plugin-waitcnt-arm and start-motion into
`verify.sh`; display US spellings (`Color`/`Gray`/`Favorites`, legacy
spellings still parsed). `make verify-superfw` PASS (932-line log).
Note: an early attempt also removed `artwork_load`'s path pre-check as
"redundant"; the ARM cart-bus test proved it is a real guard (invalid
paths must fail with zero opens) — restored before commit.

## 2026-12-14 — Plugin roll correction (GBAmp3 v1.0.1, NGPGBA v0.6.4) republished at Build 2113

Reintegrated GBAmp3 v1.0.1 (`c08b1af`, DSSMM modifications
reapplied; SuperFW payload byte-identical to the EZ lanes at
152,720 bytes) and NGPGBA v0.6.4 (`a8f7bf8`: Z80 poll-slice skip
plus version strings), plus GBAvid/Image build-number pins.
All three board assets were replaced in place on `v8.5.0-superfw`
from source `f88307e` at the natural build number 2113 (release
title updated from Build 1865; release notes: version digits
adjusted, fix bullets and asset-correction paragraph appended);
downloaded assets sha256-verified. `make verify-superfw` PASS.
Software-qualified only; SD/Lite remain physically unqualified.

## 2026-12-14 — GBAmp3 v1.0.2 correction republished at Build 2120; test parity

- Rolled GBAmp3 v1.0.2 (`9889c1c`: depth-first staging search
  fixes subfolder albums missed on full cards — the
  /Music/Tool/Ænima failure, pogo.gba issue #2 — plus key latching
  and analyzer vblank updates). All board assets replaced in
  place on `v8.5.0-superfw` from `f030d80` at natural build
  number 2120 (release title updated); downloaded assets
  sha256-verified. `test-latin1-lfn` (UTF-8 variant) added to
  the verifier queue. Software-qualified only; SD/Lite remain
  physically unqualified.

## 2026-12-15 — GBAmp3 v1.0.3/GBAvid v1.0.4 correction republished at Build 2125

- Rolled GBAmp3 v1.0.3 (`895252b`: truncated-name staging no
  longer overwritten by fallback search, marquee pacing, ID3
  robustness) and GBAvid v1.0.4 (`2f94e12`: DFS card scan); DSSMM
  modifications reapplied. Kernel identity/ABI fixes are not
  needed here (UTF-8-native FatFs). All board assets replaced
  in place on `v8.5.0-superfw` from `869fe4d1` at natural build
  number 2125 (release title updated); downloaded assets
  sha256-verified. Software-qualified only; SD/Lite remain
  physically unqualified.

## 2026-12-16 — Interface list reorder; accent label rename

- DS-style Interface pane: "Top bar color" now sits directly above
  the accent row, and the accent row label reads "Accent color"
  (was "Color"; measured 82px in the default font, inside the 93px
  label zone). Display order only (`ui_interface_items`): the
  UiSet enum, labels array, keypress handlers and the name-keyed
  SETTINGS.TXT persistence (`accent`/`topbar`) are untouched, so
  no setting can be cross-wired by the reorder. Native-theme
  order/labels unchanged. `make verify-superfw` PASS.

## 2026-12-16 — Browser list full width; art overlays the list

- SD browser List view no longer squeezes entries into the left
  112px when artwork is on: names, selection bar and file sizes
  now span the full screen in artwork modes too, and the preview
  art is drawn over the list (after the rows) in its existing
  position instead of reserving the right half. NOR and Recents
  lists were already full-width and are unchanged.
  `make verify-superfw` PASS. Software-qualified only; owner
  hardware retest requested for both changes above.

## 2026-12-18 — pogo.gba plugin roll; 8.5.0 asset refreshed in place

- Rolled the built-in plugins from pogo.gba (vendor commit `d9ac604f`):
  Satoru v1.13, GBAmp3 v1.0.9, GBAtxt v1.0.2, GBAvid v1.0.5 (unchanged),
  Image Viewer v1.0.4, NGPGBA v0.6.6, PCEAdvance v7.7.4, S8GBA v1.1.13 and
  Atari 2600 v0.3.18. Card, PogoShell-loader and save-state adaptations were
  retained; the FluBBa notices were corrected (only GBA_Shared is MIT).
- `make verify-superfw` PASS in the 2026-12-18 five-lane release sweep
  (1620s, clean `d9ac604f` tree); hosted isolated-kernel CI run
  `50351414346` succeeded. The 8.5.0 `superfw-sd.fw`/`-lite.fw`/`-chis.fw` asset(s) were replaced in place
  (524,288 / 500,736 / 2,073,088 bytes; SHA-256 `4a99fc2d7e0bdcffb3da6fe1cb9735d72743a533cfd28f47f38818d71047b795 / 4d67cc24eee4876db72e9dd68af4efef57998ae20e93bd3ab93c1a3b92d763f7 / 1253ced26874df3cdee62de85fe399f7bbf3aef0cfa1de5c599740612a1e8b26`); the downloaded assets were verified
  byte-for-byte and the other release assets were preserved. The release title now records Build 2262. Release
  notes were updated in `1f6826c2`. No hardware qualification is claimed.

## 2026-12-18 (third) — pogo.gba roll: Atari 2600 v0.3.19, GBAmp3 v1.0.10, NGPGBA v0.6.4

- Rolled Atari 2600 to v0.3.19 (`75e1f1b`), GBAmp3 to v1.0.10 (`baf0aa3`) and
  NGPGBA to v0.6.4 (`e80820e`, upstream's renumbered rebuild from its verified
  v0.6.3 base). Three-way merges retained all DSSMM adaptations; the A26 lane
  build follows upstream's prototype.gba output. The built a26.gba is
  byte-identical to the official 0.3.19 release asset.
- `make verify-superfw` PASS (1546s); source commit `4c457320`. Rebuilt 8.5.0
  `superfw-sd.fw`/`-lite.fw`/`-chis.fw`: 524,288 / 500,736 / 2,073,088 bytes, SHA-256 `4e34c6c8799f296106f9420340b9f11148bfc7138d9691267a13f34cfc2ed0ab / 1ceebd59a930d3874a5e50f829c89fe0d4356f9063ed89d43f9f4a600b9dc6b4 / c59fe79880a44c5b0a76141d70e6674fe0a56f6d8add17b844b4ebde7191e038`. The release title now records Build 2269. In-place upload and downloaded
  verification follow the hosted CI run.

## 2026-12-19 — EZ-FLASH fixed carousel trajectory

- Replaced `browser_motion.h`'s halving ease-out formula with the EZ-FLASH
  fixed five-frame table `{85, 158, 211, 243, 256}`. A motion state tracks
  each move, so a mid-animation retarget keeps the EZ lerp and the end
  position is exact rather than asymptotic. `menu.c`, the preview ROM and
  the motion host test were updated.
- `make verify-superfw` PASS (1589s, `DSSMM_ARM_IGM=1`); source `9f4e4464`.
  Board images rebuilt as Build 2272: SD `8715a279`, Lite `86b2dc80`,
  Chis `8d6bca9d`. In-place upload and downloaded verification follow CI.

## 2026-12-19 (second) — Interface settings order and duplicate removal

- Moved Load style down the Interface list to directly above Boot mode.
- Removed the Last launch row: its Clean/Addon values duplicate Boot mode for
  the quick-start path and it has no EZ-FLASH counterpart (EZ's Resume last is
  a different on/off behavior). The persisted `Last launch mode` value and its
  automatic tracking remain for compatibility; only the UI row is gone.
- `make verify-superfw` PASS (701s).

## 2026-12-19 (third) — Load style row decision

- Owner decision after the duplicate scan: keep Hardware → Fast ROM Load
  (`use_slowld`) and remove the Interface → Load style row; restore Last
  launch, which is not a duplicate (different scope from Boot mode).
- `make verify-superfw` PASS (707s).

## 2026-12-19 (fourth) — unify Hide system files state

- Removed the separate `hide_system_files` variable: the shared
  "Hide system files" key now reads and writes `hide_hidden`, the state the
  View options toggle changes, so SETTINGS.TXT can no longer disagree with
  the menu (and cross-cart transfers keep the chosen value).
- `make verify-superfw` PASS (692s).

## 2026-12-19 (fifth) — 8.5.0-superfw Build 2277 published

- Assets replaced in place (source `cec602c0`): SD `6e4aa00f`, Lite `d69bfb7d`,
  Chis `e80dea07`. Release title updated to Build 2277; notes record the
  carousel trajectory, Interface cleanup and Hide system files unification.
- Hosted CI run `50508540693` succeeded; downloaded assets matched the local
  candidates byte-for-byte. SD/Lite remain physically unqualified.

## 2026-12-19 (sixth) — settings round-trip guard for shared keys

- `tests/settings-roundtrip-test.c`: loads `Hide system files = On`,
  `Boot mode = Addon` and `View mode = Vertical` from a real SETTINGS.TXT,
  asserts the menu state matches, then saves after toggling Hide system
  files and asserts the file writes `Off` and reloads it. This guards the
  one-source-of-truth fix against regression.
- `scripts/test-settings-io.sh` passes for all three board variants.

## 2026-12-19 (seventh) — card read-fault injection in the ARM plugin replay

- `scripts/test-native-plugins-arm.py`: new `--fault-read-sector N` fails every
  `sdcard_read_blocks` covering that sector. The run asserts the fault was
  reached, no plugin launched, no crash and no stack-guard write within a
  bounded instruction budget. Verified with sector 0 (`sms.mb`), and the
  normal path still passes.

## 2026-12-19 (eighth) — corrupt-settings boot matrix

- `scripts/test-native-settings-mgba.sh`: after the two normal boots, the
  virtual SD save is corrupted (first 32 KiB XOR pattern) and the linked
  kernel is booted twice more. Each boot must keep the emulator alive,
  produce a 240x160 screenshot with a non-blank sampled palette and leave
  the image bootable again. Both corrupt boots pass.

## 2026-12-20 — Harness debt: corrupt-state matrix, disk fault recovery, WAITCNT handoff, cross-lane settings

- `scripts/test-native-settings-mgba.sh` now boots the linked kernel against
  nine corrupted virtual-SD images: XOR, erased (0xFF), zeroed, boot sector,
  FAT, root directory, and three targeted `/SYSTEM/SETTINGS.TXT` corruptions
  (binary content, hostile text, directory-size lie). Each case starts from
  the pristine post-boot image; the settings cases boot twice so the image the
  first boot leaves must itself stay bootable. Every corrupt boot rendered a
  240x160 non-blank screen without hanging. This is SRAM-backed FatFs
  corruption, not card power-cycle or physical hardware.
- `scripts/test-native-plugins-arm.py` gains `--fault-read-after N` (fail every
  card read after N successes) and `--recover` (rerun the same load without the
  fault and require a launch). The normal SMS load performs 260 reads and no
  writes, so reads are this loader's disk fault surface; write faults stay
  covered by the settings FatFs short-write/commit tests. First-read and
  mid-load faults both failed cleanly and then launched on the recovery run;
  `build.sh` runs the mid-load case.
- The same replay asserts WAITCNT is `0x4000` at every plugin handoff (SMS,
  Satoru GB/GBC, image viewer), checking the cartridge wait state at the
  launch boundary rather than inferring it. No Unicorn cycle model was added:
  Unicorn does not model ARM7TDMI cycles or GBA wait states, and timing
  evidence in this repository stays frame-based; a hand-built cycle number
  would be fabricated.
- `tests/settings-roundtrip-test.c` loads a full EZ-style SETTINGS.TXT (BOM,
  CRLF, comments, padded separators, duplicate keys, all 24 shared keys),
  asserts the menu state, then asserts a save writes each shared key exactly
  once, preserves unknown DE keys and reloads to the same state. The EZ lanes'
  own readers stay pinned by their differential tests; SuperFW is the lane
  that consumes their files, so the cross-lane corpus lives there.
- `make verify-superfw` PASS (778s, log `build/verify-superfw.log`).

## 2026-12-20 - List+Art rail matches DE on Chis; owner confirms plugin Exit

- List+Art preview now uses DE's rail geometry on Chis: a fixed 90x60
  (Title) or 60x60 (Box) slot eight pixels from the right edge with
  Top/Center/Bottom at y=27/60/92, nearest-neighbour scaled into the slot.
  Names and sizes clip around the rail; borders and rounded corners use
  the slot rect. The SD and Lite firmware images are already at their
  flash limit, so those boards keep the previous rail under
  `DSSMM_DE_LIST_ART_RAIL` (Chis-only, like board-specific plugin
  bundling) rather than dropping the parity change.
- `scripts/test-list-artwork.sh` compiles the Chis geometry and asserts the
  scaled transparent/opaque columns, text clipping, size suppression and
  native-theme OAM suppression; it passes.
- Owner reports on SuperChis Prime that Exit works for the built-in
  plugins (PCE return, GG/SMS and PogoShell paths); an earlier Build 777
  observation also recorded a correct PCE exit. The PCE icon already
  exists in software (res/icon-pce.h, ICON_PCECARD for .pce), so both
  items are closed. SD/Lite remain unqualified.
- verify-superfw PASS (`build/verify-superfw.log`).

## 2026-12-20 (second) - Help category restored beside Info on Chis

- Restored the DSSMM Help category from the pre-f56880b implementation:
  a topic list with DE selection motion and seven-line topic pages for
  Controls, Operation, Artwork, Plugins and About. A opens a topic,
  B backs out, START still returns to the Start screen.
- Info remains its own category for the firmware-flash unlock; the
  Settings hub shows six entries on Chis (Interface, Games, Hardware,
  System, Info, Help).
- The SD and Lite flash images cannot hold the extra text/code, so Help
  is bundled Chis-only under `DSSMM_HELP_CATEGORY`, the same
  board-conditional approach as plugin bundling.
- `scripts/test-dssmm-help.sh` (five topics, 36-column bound, selection
  motion, native-font layout) is restored and queued in verify.sh;
  test-launcher-navigation.sh now covers the six-category hub and the
  Help page entry. verify-superfw PASS (727s).

## 2026-12-20 (third) - Help mGBA scenes

- Native preview scenes 36/37 render the Help topic list and the first
  topic page through the real category handler (category clamped, so a
  build without Help stays on the Settings hub). The visual test asserts
  every expected row band has rendered ink over the settings background
  and that the page frame is intact; both fonts pass.
- `build-browser-preview.sh` now defines LAUNCHER_CATEGORY_COUNT,
  DSSMM_HELP_CATEGORY and a launcher_help_move stub so its extracted hub
  and keypress code compiles against the Chis UI.
- verify-superfw PASS (759s).

## 2026-12-20 (fourth) - Favourites storage (milestone 1)

- Added src/favourite.c/h: a DE-compatible /SYSTEM/FAVOURITES.TXT path
  list (10 entries, 256-byte paths) with chunked loading, CRLF and
  non-path row skipping, .bak recovery, overlong-row write blocking,
  atomic tmp/backup save, find and toggle.
- test-favourites.sh covers the absent file, CRLF and duplicates,
  capacity, overflow blocking, short writes, install-rename rollback and
  backup recovery. It caught a read-error latch that survived into the
  next load; favourite_load now resets it per call.
- Not yet wired into the UI (milestone 2). Continuation notes from the DE
  reference: DE toggles a favourite with a double-tap SELECT in both the SD
  list and the Recents view, and stores the Start favourite index in
  SETTINGS.TXT ("Favourite index") with FAVINDEX.TXT as its legacy source.
  SuperFW uses SELECT for delete in those views and L/R for global tab
  switches, so milestone 2 must choose the gesture (double-tap with deferred
  delete, or a new key) before implementing the list view, heart marker and
  Start panel source.

## 2026-12-20 (fifth) - DE gestures everywhere, SD matches Lite, Help on all boards

- Lists use DE's gestures on every board: a long START hold opens the
  delete/file-manager action, a short START still opens Start (on release),
  and a double SELECT toggles a favourite. The timing is in
  src/key_gestures.h and host-tested (deferred Start, long-hold latch,
  double-tap window).
- The SuperCard SD plugin set now matches Lite (Satoru, PocketNES, A26,
  GBAvid, GBAmp3, S8GBA, SFX): Image, PCEAdvance and GBAtxt are no longer
  bundled there, GBAmp3 is. The SD boot ROM is 502,272/524,288 (about
  22 KB headroom; it was 352 bytes) and Lite is 502,252/507,904 (5,652
  bytes). NGPGBA was never bundled on either board (Chis-only). The
  SD/Lite firmware payload compresses at UPKR level 9.
- Help is now enabled on SD and Lite too, and its Plugins page no longer
  claims board-specific built-ins (Info lists the card).
- The owner uploaded splash-screen artwork to docs/media (SPLASH-DSSMM,
  SPLASH-Omega, SPLASH-SuperCard); it is not wired into the boot path yet.

## 2026-12-21 - SuperCard boot splash

- The boot splash uses the owner's SuperCard artwork
  (docs/media/SPLASH-SuperCard.png). scripts/generate-splash.py converts
  it to an 8bpp index bitmap with a four-colour palette and UPKR-compresses
  it (1,240 bytes); the firmware decompresses it in place into the Mode 4
  framebuffer (no extra RAM) after video setup and holds it for 60 frames.
  All three boards fit.
- verify-superfw PASS.

## 2026-12-21 (second) - Adversarial audit batch 1

Fixed after verifying each against the code:
- patcher.c: patch_apply_rom() now rejects a NULL patch (the NOR launch
  passed get_game_patch(), which is NULL with no applicable patch, and the
  function dereferenced it); multi-byte patch writes check their full
  extent (FITS) instead of only the first byte; program writes are bounded
  by MAX_PATCH_PRG and by the operand words in the op stream.
- patchengine.c: both patch loaders close the file on every path; the
  deserializer rejects program lengths past data[].
- nds_loader.c: ARM9/ARM7 load and entry bounds no longer rely on
  overflowing address sums.
- directsave_emu.c: EEPROM/flash size guards use division, so a wrapped
  block_num/4096 or sectnum/4096 cannot pass.
- settings.c: settings_signature() now includes the eight persisted values
  it omitted (art position, list folders, side size, art border, rounded
  corners, boot to, vertical/horizontal side), which were silently dropped
  from saves; settings-roundtrip-test.c covers one of them.
- utf_util.c: utf8_chlen() only accepts complete continuation sequences, so
  truncated UTF-8 cannot walk past the terminator; utf_util_test.c covers
  the truncated cases.
- Corrected contradictory comments: patch DB magic is PDB1 (not PTDB) and
  the emu ident is NGP + 0x1A (not PGN).

Verified but deferred (needs a layout decision):
- menu.c fixed SDRAM buffers (SFX bounce 0x08E00000, carousel BG cache
  0x08E10000, SFXD 0x08E20000) sit inside the tail of t_sdram_state's
  fentries (which ends at 0x08E40000); folders past ~7,930 entries can be
  clobbered. Moving them needs a max-entry/SFX-clip/recent-count trade.

Remaining reported findings from the four sub-audits are listed in
docs/AUDIT-2026-12-21.md for continuation. verify-superfw PASS (876s).

## 2026-12-21 (third) - SDRAM layout fix and more audit findings

- The three fixed SDRAM work buffers (SFX bounce, carousel background
  cache, SFXD bank) moved out of the tail of t_sdram_state: the browser
  entry count is now 16,000 (was 16,384) and the recent list 64 (was 200),
  and the buffers sit at 0x08E20000/0x08E40000/0x08E4A000 before the font
  base. Four static asserts pin the layout. Folders past ~7,900 entries
  could previously clobber the sound/background buffers.
- Also fixed: DLDI exact-fit scan position, a -1 flash read when no NOR
  entry is valid, a save-error message after a failed SRAM dump, a leaked
  savestate file, and two contradictory comments.
- Verification in this environment: all three board builds PASS, six
  affected host tests PASS, and a clean-save mGBA scene boot shows the
  green render marker. The verify-superfw wrapper's isolated-worktree
  path was unreliable in this environment (it built an old commit), so
  the working tree was verified directly instead.

## 2026-12-21 (fourth) - Hardware-test feedback fixes

- List+Art: the DE rail is clamped above the 16px address bar (the Bottom
  position overlapped it by 8px).
- Help: the top-bar text is redrawn every frame (the per-frame bar
  background was erasing the cached header); topic pages now use the Info
  menu's full-width lined panel with padded text and footer hints.
- Settings > System: the selected row's text uses the white selected-text
  palette entry, so a dark accent keeps contrast.
- Interface/View options: A applies the same value change as Right; rows
  with a dedicated A action keep it.
- Verified on the Chis build: board build PASS, Help visual scenes 36/37
  PASS.

## 2026-12-21 (fifth) - Help polish and option wrap

- Help topic hints sit 6px lower inside the panel.
- The About page now reads SuperFW by davidgfnet, DS Style by FrankieT19,
  then "Mixed by Merkin"; topic pages are variable length instead of a
  fixed seven rows.
- Settings value rows (theme, animation speed, top bar, accent) wrap at
  the ends instead of clamping, matching the other modulo rows.

## 2026-12-21 (sixth) - Help hint row standardized

- The B/Start hint row sits at one fixed position on every Help topic page
  (DSSMM font y=134, native y=132) instead of following the text, so short
  pages like About no longer place it high; text rows are capped at seven.
- About's first line reads "SuperFW DSSMM Kernel".

## 2026-12-21 (seventh) - Build 2325 owner confirmation

- Owner reports Build 2325 works on SuperChis Prime. Recorded as a Chis
  physical observation; SD/Lite remain unqualified.

## 2026-12-21 (eighth) - Audit continuation

- patchengine: a trailing hole is annotated only for erased 0xFFFFFFFF
  padding (a long run of real data could be overwritten by the in-game
  menu), and the flash-setup skip is honored inside a window.
- patches.S: the device erase loop clears 64 KiB, not 256 KiB.
- The three patch-generation sites report an error instead of always OK.
- All three board builds PASS; patch-engine and loader-layout host tests PASS.

## 2026-12-21 (ninth) - Load profiler

- `LOAD_PROFILE=1` compiles a Timer 2/3 millisecond clock into load_gba_rom
  and writes /LOADPROF.TXT with the SD read, scratch DMA, erase wait, flash
  program and verify times. Normal builds are unchanged (Chis build PASS).
- A profiling image is in hardware-test/superfw/build-2351-profile/ so the
  dominant half can be measured before optimizing.

## 2026-12-21 (tenth) - Carousel page jump, splash palette order, profiler marker

- Carousel views: Up/Down jump ten entries (DE/OMEGA parity), Left/Right
  step one; list views keep one row per press.
- Boot splash: the palette is loaded before the bitmap and the display is
  blanked during the decode, removing the inverted flash.
- The load profiler writes a "begin" marker as soon as the SD load path is
  entered, so an absent file means the path was not used.
- All three board builds PASS; launcher navigation and carousel motion host
  tests PASS.
- Follow-up: the splash fix now sets the palette first without blanking the display; the decode stays under the correct palette, so there is no inverted or black flash.
- Follow-up: the Up/Down ten-entry jump only applies when the carousel is actually rendered, so folder listings (List folders) keep one row per press.

## 2026-12-21 (eleventh) - Load-path optimization

- load_gba_rom no longer pre-fills the whole scratch block with 0xFF: only
  the tail not covered by file data is filled, producing identical contents
  while removing one full-block pass per block. Chis build and the
  loader-layout host test PASS.
- Remaining ceiling: the SuperCard has no FPGA SD->PSRAM loader, so the copy
  runs at the cartridge-bus rate. The next structural option is overlapping
  the SD read with flash programming (double buffering), which needs
  hardware verification before it can be trusted.

## 2026-12-21 (twelfth) - Satoru v1.20 and the Lite bundle

- Satoru merged from pogo.gba (upstream v1.20).- Follow-up: Satoru v1.20
  pushed the Lite image 2,560 bytes over its 496 KiB budget, so A26 is no
  longer bundled on Lite (all other emulators and Help remain). Lite build
  PASS; Chis and SD PASS; the four EZ lanes PASS.

## 2026-12-21 (thirteenth) - SD/Lite standardization, splash removed

- SD now uses the Lite font pack (plane-reordered) and the same boot
  plane-restore path; the boot-resource test accepts it on both boards.
- The SuperCard boot splash, its asset and its generator were removed.
- A26 is no longer bundled on SD either. Owner policy: SD mirrors Lite, so
  if a plugin does not fit Lite it is dropped from SD too. SD gains ~30KB.
- All three boards PASS.

## 2026-12-22 (second) - IGM unpack contract regression

- A 2026-12 audit change compared upkr_unpack16's return value with a byte
  count. It actually returns the output end address, so every in-game menu
  install failed and GBA loading broke on hardware while all suites passed
  (Build 2277 predates it and loads fine). The check is reverted.
- common.h documents the contract and scripts/test-upkr-contract.sh fails the
  suite if any caller compares the return value with a size. Queued in
  verify.sh.
- Chis board build and the loader-layout host test PASS.

## 2026-12-22 (third) - Payload freshness and the Chis splash

- PocketNES stages pogo's 9.98 release binary (the old 9.99 payload was
  stale). Every staged payload is now checked against
  third_party/payloads/manifest.json, which pins its sha256 AND a
  fingerprint of the vendored source tree, so a source change without a
  refreshed payload fails the build regardless of version strings.
- The boot splash is restored for Chis only behind DSSMM_BOOT_SPLASH; SD
  and Lite stay splash-free. Chis and Lite board builds PASS.

## 2026-12-22 (fourth) - Dark-accent text contrast pass

- Text drawn on the selection fill now uses contrast-aware colour on every
  site found: list rows (SD/NOR/Recents), the System page, the alert/error
  box, popup default/confirm buttons and file-manager popup labels. A
  colour-capable central-text helper was added for the remaining sites.
- Chis board build PASS.

## 2026-12-23 - Verifier catch-up, popup contrast, progress and plugin bundle

- Host tests caught up with source changes that had landed without a full
  verifier run: NOR loader profiler stubs, colour-aware list artwork helpers,
  a folders-only navigation stub, the SFX bounce address read from menu.c, and
  SD/Lite boot media without A260.
- Fixed `timestamp2date` to return a 1-based month (the audit refactor had made
  it 0-based) and updated the upstream `memmove32` test to its byte-exact tail.
- GBA load popup rows now use `selection_text_color()` on every page, and the
  pre-popup feedback panel no longer paints a stuck 0% bar. New host tests
  `test-gbarom-colors.sh` and `test-progress-panel.sh` cover both.
- `verify-superfw` PASS (876s, all three boards; software only).
- Attached the SD/Lite missing-player bundle (PCEAdvance, 2600 GBA, NGPGBA,
  GBAtxt, Image Viewer) to `v8.5.0-superfw`. SD and Lite share one ZIP;
  contents are derived from the board image and hash-verified in a FAT32
  round-trip. See `docs/releases/v8.5.0-superfw-publication.json`.

## 2026-12-23 (second) - Carousel motion cadence and blitter

- Carousel motion advances one trajectory step per rendered frame
  (`fcnt ? 1 : 0`) instead of by elapsed VBlanks, so an overrunning frame no
  longer skips intermediate positions; this matches the EZ-FLASH animation
  loop.
- Unrolled the scaled-art pair loops four pairs at a time and shared the
  transparent-pair blend. Horizontal Title mid-motion fixture: artwork
  177,548 -> 161,074 cycles (-9.3%), total 454,031 -> 437,557. Synthetic
  mGBA cycles, not physical FPS.
- Mode 3 remains a separate architectural question; EZ's smoothness comes
  from its clip-composited motion buffer and VBlank present, not just
  direct color.
- `verify-superfw` PASS (971s, all three boards; software only).

## 2026-12-25 - In-game menu selected text contrast

- The in-game menu now computes a black/white selected-text palette entry
  from the accent `hi_blend` selection fill in `setup_video_frame()` and uses
  it for every selected row draw site (main, reset, save, RTC update, cheat
  checkboxes/text and savestate actions). Popup-hidden rows fall back to the
  normal/disabled row colors so text stays legible on the background.
- Preview generation carries the helper and selected-text slot; the browser
  preview initializes that slot from its selection fill.
- New `test-ingame-contrast.sh` checks AA contrast over every theme/accent
  fill and checks every menu's selected, disabled-selected and popup fallback
  text colors. Queued in `verify.sh`.
- `verify.sh` PASS: host tests, SD/Lite/Chis builds and mGBA preview checks
  (software only).
## 2026-12-29 — v8.5.0 release refreshed in place

- Published the current SD/Lite/Chis plus plugin bundle candidate from source `3c135fbaca7e17d53f58f991ba0968bd966afe69`; make verify-superfw PASS (493s; Build 2565). Hosted isolated-kernel run `52678812085` passed.
- Downloaded replacements match local candidates byte-for-byte; SD/Lite plugin-bundle SHA-256 `e59e238aad684268355a576969be2e96105c41ca31e680553080aed214dc22b1`; all three firmware hashes are recorded in the publication JSON. The release ID and tag were retained. Notes are synchronized from the live release body and the plugin roll is dated 2026-12-29.
- Software evidence only. No new physical qualification is claimed.

## 2026-12-30 — NOR carousel and plugin-return status reconciled

- Confirmed both items previously reported as open were already implemented:
  Chis NOR carousel checks run in the full verifier, and the production PogoShell
  return adapter covers recognized native PCE reset patterns. The verifier also
  runs ARM return and stock-mGBA plugin Exit checks.
- The 2026-12-20 owner report confirms PCE, GG/SMS and PogoShell Exit on
  SuperChis Prime. SD/Lite and arbitrary card-specific plugins remain unqualified.
- Updated `AGENTS.md`, `docs/UI-PARITY.md` and
  `docs/PLUGIN-COMPATIBILITY.md` to supersede stale open-status text. No kernel
  inputs changed; the full verifier passed at the 2026-12-29 release checkpoint.

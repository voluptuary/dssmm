# ezfair cold-start handoff

## Current state

- The 33-test EZ-core AIR audit is complete: 25 behaviors have AIR-local
  equivalents, eight are unsupported by design, and no supported behavior is
  missing coverage. On dirty integrated HEAD `90afc3f22e66`, all 25 AIR host
  scripts passed (80s), all 27 mGBA cases passed, the full verifier passed
  (199s), and `make check-agent` passed. See
  `docs/shared-functional-audit-2026-12-26.json` and
  `../harnesses/shared-functional-matrix.md`. Software evidence only; AIR
  hardware remains untested.

- Unpublished plugin-refresh candidate (2026-12-17): refreshed lane build
  pins/plugin notes for Satoru v1.13, GBAmp3 v1.0.8, GBAtxt v1.0.1 and
  GBAvid. Full `make verify-ezfair` passes (394s;
  `build/verify-ezfair.log`). The public package remains unchanged pending
  the authorized in-place replacement. Software-only evidence.

- Adversarial package audit (2026-12-17): bounded the FPGA FAT/parameter
  table in `Check_game_RTS_FAT()` (fragmented ROM could overwrite the
  `0x1F0` loader parameters or EWRAM past the table; host regression added)
  and moved `draw.c` DMA row staging off the carousel motion buffer.
  Package layout, all `image.bin` regions, LX16 hash/CRC and `ez_define.h`
  addresses verified; kernel 1,024,792 B (23,784 below 1 MiB);
  `make verify-ezfair` PASS. The published v8.5.0-air payload does not
  reproduce from `4ed4d8e5`; clean-build release candidates. See
  `PROGRESS.md`.

- Published checkpoint (2026-12-17): the v8.5.0-air package was replaced in place with the rebuilt package from `aa8ee085` (`b9100c26`); the AIR verifier passed and the downloaded package matched byte-for-byte. It includes GBAtxt v1.0.1 and Atari 2600 v0.3.18. AIR remains hardware untested. See `docs/releases/v8.5.0-air-publication.json`.

- Built-in GBAtxt v1.0.1 (2026-12-16): `.txt`/`.md` launch as plugin type 15,
  with `/SYSTEM/PLUG/txt.*` priority preserved. FatFs's Unicode-to-GBK table
  is represented by a 16-bit index into the reverse table, retaining its
  sentinel for identical fixed-step lookup behavior and reclaiming 43,738
  bytes for the 30,588-byte compressed payload.
  `make verify-ezfair` passes at source commit `260bd106`, including SD/mGBA
  scenario 32; linked kernel
  1,024,712 bytes (23,864 below the 1 MiB boundary). Software evidence only;
  this is not included in published v8.5.0 AIR. See `docs/plugins/GBATXT.md`.
- Plugin roll (2026-12-11): PCEAdvance v7.7.3 (fixes the 8.5.0
  Bloody Wolf/Bomberman '93 black video), Image v1.0.3, Satoru
  v1.02, plus new built-in GBAmp3 v1.0.0 (type 13, `.mp3`).
  Space reclaimed with `-ffunction-sections`/`--gc-sections`
  (53,856 B recovered; full SD-mGBA matrix incl. appearance
  pixel checks PASS on the new link). Kernel 1,017,304 bytes,
  31,272 below the 1 MiB AIR asset boundary; NGPGBA still
  deferred (72 KiB LZ does not fit the remaining headroom).
  `make verify-ezfair` PASS. Owner hardware retest requested
  where hardware permits. See `PROGRESS.md` and
  `docs/plugins/GBAMP3.md`.
- 8.5.0 in-place correction (2026-12-10): embedded PCEAdvance updated
  to v7.7.2 (pogo.gba release); Send_FATbuffer/NorPollStable hardware
  polls restored to unbounded waits. Version stays 8.5.0; release
  assets replaced in place. Hardware confirmation pending.
- Built-in PCEAdvance + GBAvid + S8GBA (2026-12-09): PCE (type 10),
  GBAvid (type 11, save-skipped like the image viewer) and SEGA 8-bit
  S8GBA (type 12, `.sms/.gg/.sg/.sc/.col`) embedded from the shared
  vendored sources, joining Satoru/PocketNES/Image/A26. AIR still probes
  `/SYSTEM/PLUG` before built-ins, so user plugins win per extension.
  NGPGBA deferred: kernel is 1,004,168 B (44,408 below the 1 MiB asset
  boundary) and NGPGBA's ~71 KiB LZ payload would cross it. SD-launch
  dispatch fixed to route types >= 8 to the builtin loader (was
  `>= 4 && != 8 && != 9` -> generic PLUG loader), and NOR-launch args
  rebuild gained type 10/11/12 cases. Fixture scenarios 28/29/30 +
  verifier PASS. See `docs/plugins/PCEADVANCE.md`, `GBAVID.md`,
  `S8GBA.md`.
- Adversarial delta audit (2026-12-09): changes since the Dec-8 deep audit
  reviewed (image/A26 built-ins mirror the audited PocketNES/Satoru launch
  paths; no new unbounded copies; NOR/SD polls bounded). No code changes
  required. Verifier + SD mGBA scenarios PASS.
- Package-bytes harness (2026-12-09): `scripts/build-air-package-harness.py`
  executes a shipped `ezairkernel.bin`'s exact bytes in mGBA (host
  bootloader-model extraction, payload+assets verbatim at 0x08000000,
  only cartridge-boundary entries redirected to the boot bridge in the
  ROM padding zone) -- unlike the SD fixture/boot harness, which
  rebuild with wraps and cannot run stock binaries at all. Current
  (J) and FW4-LX16 (K) payload+themed hybrids added to the local
  `hardware-test/ezfair/` matrix match fix1-era rows pixel-for-pixel
  on the Start screen in this harness; on-cartridge NOR/FPGA garbling
  remains hardware-only evidence. Harness fidelity hardening (inlined
  SD_Response patching, bridge RAM in EWRAM top with canary active,
  seeded NOR catalog flag 8, overridable LX16 constants) and a boot
  error-band firmware fix (error text over themed splash health text)
  landed the same day; J/K payloads rebuilt with the fix. See
  `PROGRESS.md` 2026-12-09 entries.
- Built-in Atari 2600 (2026-12-08): `.a26` files launch the embedded
  pogo.gba A26 v0.3.14 player as AIR type 9 through the NOR builtin-plugin
  loader, with an embedded DSSMM `icon_a26` system icon; a user
  `/SYSTEM/PLUG/<ext>.*` still overrides it. Kernel 887,328 bytes
  (161,248 below the 1 MiB boundary). `make verify-ezfair` passes incl.
  SD-mGBA fixture scenario 27 (`--a26-test`); software only, no AIR
  hardware claim. See `docs/plugins/A26.md`.
- Built-in image viewer (2026-12-08): pogo.gba JPG/BMP/GIF/PNG plugin
  (`third_party/image`, pinned `c257938`) embedded as AIR type 8 through
  the NOR builtin-plugin loader, with an embedded DSSMM `icon_IMG` system
  icon; a user `/SYSTEM/PLUG/<ext>.*` plugin still overrides it. Kernel
  `make verify-ezfair`
  passes incl. SD-mGBA fixture scenario 26 (`--image-test`); software only,
  no AIR hardware claim. See `docs/plugins/IMAGE.md`.
- Experimental lane and root project directory: `ezfair`; working branch:
  `ezfair`.
- The initial five-project `make verify-all` passed at source commit `263910e`;
  see `PROGRESS.md` for the shared-check evidence and exact limitations.
- Upstream: `https://github.com/ezflash-team/ezairkernel`,
  `ceab997cce40f87d99e03dd807818520c577b00a` (Apache-2.0).
- AIR packages default to a DSSMM skin for the AIR bitmap renderer. The lane
  is not yet a DSSMM menu port at DE feature parity. AIR hardware is
  unavailable to the owner.
- Press R in Help to open Recents. Selecting a saved path opens its directory
  and selects the matching SD entry. AIR retains ten recent paths of at most
  127 bytes. AIR stages history in `/SYSTEM/RECENT.TMP` and swaps it into
  `RECENT.TXT` after the write closes. A stranded `RECENT.BAK` supplies the
  previous history when the primary file is missing.
- SELECT in the SD browser cycles Off, Title and Box. The choice persists
  through AIR's settings writer. Legacy enabled preferences still follow
  the shared SD setting until changed on AIR.
- Start matches DE's layout: a Last Played/Favorites panel (bordered
  thumbnail, centered wrapped name, favorite heart when listed; SELECT
  on the panel cycles the source, LEFT/RIGHT cycles favorite entries),
  big SD Card and NOR Flash gradient tiles, and a small Settings icon
  tile. DE navigation applies (DOWN/UP/RIGHT/LEFT between the four
  boxes; A or START confirms). SELECT away from the panel still toggles
  the originating SD entry in Favorites; up to ten paths persist in
  `/SYSTEM/FAVOURITE.TXT`, and START on the Favorites page removes one.
  Recents and Favorites are SD-browser tabs: L from SD opens Recents,
  R from SD opens Favorites (further L/R steps cycle through NOR and
  back), and B from Recents/Favorites returns to Start. Help stays in
  the Settings flow (R from the Settings menu). Theme and Color live
  in Settings > Interface, as on DE.
- Start offers Light, Dark and Auto, plus the sixteen named DE accents
  in Settings > Interface. The DSSMM package defaults to Light and
  Pale Blue. Dark (and Auto at night) remaps DE light greys through
  DE's dark shade table in themed bitmaps and procedural panels, with
  light text on dark panels; browser headers keep the Pale Blue strip
  (one-panel constraint). See the
  [appearance settings](docs/image-bin-framework.md#start-and-appearance).
  Start and Settings headers generate their top-bar gradient from the
  runtime accent color (the SuperFW method), so one background panel
  serves every accent; browser pages keep the baked Pale Blue strip.
  The generated gradient is smooth hue-preserving row bands with no
  per-pixel dither (the GIF recorder quantizes per frame so accent
  cycles keep their row colours). Browser top bars are standardized:
  baked titles use the kernel ASC font, the clock is rightmost, and
  the file counter/NOR free space are centred; Recents/Favorites use
  the standard DS Style/centred-title/clock bar. Themes are Light,
  Dark and Auto (RTC-linked) only.
- Settings is DE's two-pane window on the DE SET artwork: categories
  (Interface, Games, Hardware, System, Help) on the left, the focused
  category's labels and values on the right, with the category name
  centered in the generated-gradient header. UP/DOWN moves within the
  focused pane; A/RIGHT focuses options or edits, LEFT cycles back,
  L/B returns focus or exits. Only options AIR or the theme can act on
  are included (no DE-only rows): Interface carries Date & time (pane
  field editor, applied to the RTC on exit), Language (in-pane
  English/Chinese cycle), Clock format, Theme, Color, View mode,
  nested View options, Boot to and Start source (Recents/Favourites,
  persisted in SETTINGS.TXT); Games carries Auto save as an
  in-pane On/Off toggle and an Addons sub-pane (Reset and Cheat On/Off,
  saved immediately), and Hardware carries Mode B (Rumble/Link) and
  In-game RTC On/Off cycles, both saved immediately;
  System shows model/storage info
  plus Open SYSTEM folder and Reset settings file; Help opens the help
  page with DE chrome (generated topbar with clock, aligned controls
  text, no version/manual clutter). Clean list shortens browser names
  (extension and
  bracketed groups removed); Animations toggles carousel sliding.
  Art border (Off/Accent/Black/Grey/White) outlines carousel
  thumbnails and Rounded corners (Off/Full/No Start) masks their
  corners like DE (no border on Start; rounded there only in Full).
- Forum-pass audit (stock AIR kernel fixes checked against this lane):
  save writes are staged+verified with backup-replace and failures are
  now propagated (pending-save flag kept); the browser clock/cart save
  loads report failure instead of booting on, after retrying the staged
  read (stock ignored read errors and its SD driver copied the window
  anyway after a timeout, so our strictness alone turned transient SD
  timeouts into the spurious "File error"/"Load failed" aborts now fixed
  by the loader retry, read-only close tolerance and four-attempt SD
  read/write burst budgets); cheat selections reset per
  game; discarding a save at the prompt now warns first (START confirms);
  a failed NOR scan no longer wipes a populated catalog; NOR installs
  verify the catalog entry persisted; AMRE (Mario Kart) save type is
  SRAM 32K (was mislabelled EEPROM 8K); the SD delete prompt wraps the
  full filename. The RGB() macro now parenthesises its green/blue
  arguments: call sites passing `air_dark ? shade : n` ternaries
  previously miscomputed green/blue in Dark (maroon instead of grey).
  Stock-only features with no DE equivalent (save
  history, game search, tools menu, per-game emulator settings,
  Snezziboy, diagnostics page) were not adopted; the DE sleep hotkey
  likewise cannot be adopted, as the upstream IRQ patch contains no
  sleep support to toggle. GB/GBC/NES runtime payload fixes are
  binary-bound and unchanged.
- GB/GBC emulation is the built-in Satoru core (pogo.gba Merkin's Mix
  v0.99-rc1, `ezflash` variant, LZ77-embedded via `satoru_payload.s` and
  stream-decompressed into NOR at launch), replacing the old Goomba blob
  and then the earlier ezode build. The `.esv` save path is unchanged;
  Goomba savestate compatibility is unverified (as on DE). The built-in
  NES emulator is likewise the pogo.gba PocketNES plugin build
  (LZ-embedded, launched through the plugin argument ABI with the
  argument block rebuilt at boot), replacing the old PocketNES blob.
  Fixture scenarios 24/25 exercise both full SD-menu load paths.
- 2026-12-07: built-in PocketNES updated to the pogo.gba `main` source
  (`third_party/pocketnes` at `e4e1b82`, adversarial-audit fixes for
  savestate SRMX, mapper r4 clobbers and big-CHR setup). Kernel image
  794,224 bytes; the SD-mGBA fixture suite passes, including the
  PocketNES scenario 25 load path.
- 2026-12-07: built-in payloads refreshed from pogo.gba `main`
  (`d0bbdaf`): Satoru v0.99-rc3 `ezflash` and PocketNES (179,752 bytes).
  Our RTCSUPPORT=0 guards were reapplied to the new Satoru tree (still
  required upstream). Kernel image 795,872 bytes; the SD-mGBA fixture
  suite passes, including GB (scenario 24) and NES (scenario 25) launches
  into the new payloads.
- 2026-12-08: built-in payloads refreshed from pogo.gba `main`
  (`3afa421`): Satoru `ezflash` (167,988 bytes; third-audit sram fix
  on rc3) and PocketNES (179,824 bytes; third-audit SRAM chain
  bounds). Our RTCSUPPORT=0 guards were reapplied. The PogoShell
  argument builder now also appends the selected file's full path as
  a bounded third ABI string (AIR port of SuperFW PR #34) for
  SD-origin launches; NOR-catalog boots pass no third string (the
  catalog stores only the basename). Older plugins stop at the
  second string. Verifier passes.
- 2026-12-07 showcase recapture: the scenario-20 fixture now shows the
  generic `User` topbar name and a 10:47:23 clock in capture builds
  (gated `__wrap_rtc_gettime`/`__wrap_DrawHZText12` in
  `tests/air-sd-mgba.c`, scenario 20 only); `record-scene-walk.py` gained
  `--min-unique-frames`. New `docs/media/ezfair-menus.gif` (full walk)
  and `docs/media/ezfair-carousels.gif` (views/carousels segment) from
  the same recording; the SD-mGBA suite passes with the new PocketNES.
- Third-party PogoShell plugins work like DE: extensions resolve through
  `/SYSTEM/PLUG/<ext>.bin|.gba|.mb|.mbz` (types 4-7, ahead of built-ins),
  launch streams plugin + target file + the 0x58-byte argument header into
  a NOR catalog entry, and the IWRAM argument block (magic 0xFAB0BABE,
  argc/argv, sizes) is rebuilt at boot from the entry (target size is
  carried in `have_RTS`/`reserved2`). The mGBA fixture scenario 21 launches
  PROBE.NES through PLUG/nes.bin and probes the IWRAM block; NOR flash
  writes themselves remain unqualified without AIR hardware.
  Emulator/plugin files load directly with no menu (DE parity), and
  Games > Boot mode (Menu/Clean/Addon, persisted as `Boot mode`) skips
  the SD file menu for GBA files like DE.
  Quick start hotkey (Games pane, START/SELECT/L/A/B) held at boot
  launches the last played entry with its last-used Clean/Addon mode
  (recorded as `Last launch mode` on every SD launch), like DE.
  Boot to also offers Last game (DE parity): the SD browser opens at
  the most recent entry's directory with it selected. The Start
  last-played panel's title stripes carry DE's medium-grey inner frame
  (shade-20 top/bottom rows and right column).
- Settings panes use DE's exact row geometry (rows at y=24 with 14px
  pitch, nine visible rows, labels at x=23, values at x=119, the
  selection highlight `Clear(112,y,112,13)` aligned to the baked right
  pane, and `^`/`v` scroll arrows at x=230). Dark SET artwork comes
  solely from the themed-bitmap shade remap (DE's dark left pane is
  shade 4, already produced by the remap; no procedural fill rectangle).
  The browser clock (`ShowTime`) only redraws when its text changes, so
  half-erased clock frames cannot appear during captures or use.
- Carousel motion is DE's four-slot compositor (prev/centre/next/incoming
  slots lerping with DE's ease-out progress table) in both Horizontal and
  Vertical views, for SD and NOR; it reuses spare `pReadCache` regions for
  the captured slot artwork, so no new static EWRAM buffers are added.
  Side size (Small/Equal in View options, persisted as `Side size`) picks
  the side slot rectangles like DE. Menu sounds (Interface > Sounds,
  default On) play short square-wave beeps for moves, menus, accepts and
  back. Help gained DE's Online guides topic as a text page (DE itself
  shows its QR-code backdrop there).
  Clock format (12 hour / 24 hour, default 24 hour) applies to the SD/NOR
  top-bar clock and the Start clock bar. List folders forces SD directories
  with no launchable files (.gba/.gbc/.gb/.nes) into list view while a
  carousel view is selected, like DE. Hide system files (default On) keeps
  DE system metadata (SYSTEM, IMGS{,2}, dotfiles, kernel files, ...) out
  of the root browser, and `/SYSTEM` always uses list view, like DE.
  Art position (Top/Center/Bottom, default Bottom) places the List + art
  preview in the SD and NOR lists, like DE.
- The production package preserves the pinned LX16 byte range and may be
  published only through the root release gate after an owner request.
- The packaged boot splash uses DE's exact 240×160 BGR555 pixels. Its
  editable PNG and provenance live inside the AIR lane.
- Showcase Box/Title pairs cut from the owner-supplied sheets
  (harvested before the source sheets were removed from the repo)
  live in `docs/media/game-art/` (17 fictional
  games, 80×80 Boxes with transparent margins and matching 120×80
  Titles, brand lettering scrubbed; Pocket Brawler was dropped at the
  owner's request; the scene card installs these BMPs).
- The static NOR carousel now shows Title/Box artwork from valid GBA game codes
  retained in non-emulator NOR catalog records, plus scaled neighboring art.
  The mGBA fixture supplies a synthetic three-entry catalog; it validates
  artwork lookup and rendering, not AIR NOR hardware access.
- The regular NOR list also uses the selected Title/Box artwork. Rows
  beside the preview make room for the art, and selecting an entry without
  artwork restores the full list width.
- Adjacent valid artwork animates between carousel slots (see the motion
  bullet above); nonadjacent, missing, or mismatched-size art uses the
  static redraw. mGBA checks distinct intermediate frames in SD and
  stubbed NOR Title/Box scenes.
- Scaled thumbnails (Start preview, carousel center/sides) keep their
  native aspect ratio, fitted and centered in their box like DE's
  `Launcher_ScaleThumbToBox`, instead of being squished to fill it.
  Carousel title text draws directly on the DE background panels with
  no solid-white fill behind it, wrapped DE-style (SplitTitle: up to
  three lines of 20/20/24 chars with ellipsis) and centred in the DE
  title boxes (39,115,162,39 horizontal; 93,62,141,56 vertical).
- The Start panel shows the last played game (or a cycled favorite):
  scaled thumbnail in the DE thumb box plus the cleaned name centered
  across up to three lines, or the NOTFOUND image in the thumb box and
  "No recent game" / "No favorites" when the source list is empty.
  Panels use DE's banded gradient and striped text area drawn
  procedurally (no stored START image) over DE's 48px square grid, so
  the three main buttons sit between the grid lines as on DE (SD/NOR
  keep DE's small grid gap between their borders);
  selection uses DE corner
  brackets with the pale highlight halo, and the settings button is
  drawn procedurally to match DE's baked button. Confirming the
  panel opens its directory in the SD browser with the entry selected.
  SD carousel folder entries use DE CUSTOM folder art
  (`<art root>/CUSTOM/<folder name>.bmp`) when installed, falling back
  to the stock folder glyph.
- View mode distinguishes Horizontal and Vertical carousels, matching DE:
  Vertical places previous/next previews above and below a scaled center
  thumbnail with the title in a right-hand box (slots animate like
  Horizontal).
  Horizontal remains the default carousel orientation; modes persist as
  `View mode = Horizontal|Vertical` in the shared settings.
- Horizontal carousel captions sit inside DE's baked title box on a
  quiet solid panel; vertical titles use the solid right-hand box panel;
  side previews have no labels or borders, as on DE. Favourite entries
  show DE's heart in the SD carousel title box (45,118 horizontal,
  97,64 vertical); Start carries no heart, as on DE. Start selection
  uses accent corner brackets that glide between boxes over ten
  refreshes like DE (Animations setting).
- File and NOR menus use DE's 168x110 striped panel drawn procedurally
  at (36,25) with vertically centred rows and an accent-filled
  selection bar (rows restored from the panel pattern, as on DE);
  settings panes scroll in an eight-row window like DE lists.
- Page backgrounds are ported from DE's Light (blank) set: the SD, NOR,
  Recent, Settings and Help slots use DE's SD_LIST/NOR artwork with the
  Pale Blue accent strip and baked page titles (lossless PNG conversions
  in `images/bg/`, composited by `scripts/air_theme.py`). Global text is
  dark ink for the light artwork; runtime accents still tint code-drawn
  elements, and the DE art contains none of the flat-skin colors the
  bitmap palette remapper rewrites. The horizontal carousel uses DE's
  SD_HORIZONTAL background in the stock-reserved asset slot with DE
  geometry (center art at y=27, 60x40 side previews, caption inside the
  baked title box). The vertical carousel uses DE's SD_VERTICAL
  background in the stock HELP slot (the Help page draws on the SD
  texture); Start panes are code-drawn to DE geometry with generated
  top bars.
  The text renderer also gained DE's extended Latin glyphs: UTF-8 and
  CP936 accented letters (for example `Café.GBA`) draw as single glyphs
  instead of GBK double-byte fallbacks.
- Transparency follows DE's method: marked BMPs store transparent pixels
  as black on disk with `DST1` in the reserved header bytes; the loader
  tags zero pixels to the `0x8000` sentinel in RAM and every draw path
  (static, scaled, clipped slide) skips the sentinel, so transparent
  Box margins show the background through. The scene card installs the
  console showcase BMPs directly (see `prepare-scene-card.py`).

## Build and verify

```sh
make ezfair
make verify-ezfair
make -C ezfair package
```

The package goes to `build-package/ezairkernel.bin` under `ezfair/`. Use
`AIR_UPSTREAM` for a pinned local base and `AIR_ASSETS` for an edited asset
image. See [the image layout and editing workflow](docs/image-bin-framework.md).
The verifier keeps its payload, package and mGBA outputs in ignored build
directories. With the pinned stock base available, it checks package assembly
and replays the exact packaged DSSMM UI assets in mGBA. Hosted runs without
that base retain synthetic assets. An explicit custom `AIR_ASSETS` input is
checked during assembly while renderer assertions use the synthetic DSSMM skin.

## Next parity checkpoint

- The ordered shared-functional audit is complete. Preserve the per-test
  dispositions in `../harnesses/shared-functional-matrix.md`; its eight
  unsupported-by-design cases are not hardware gaps. The verification evidence
  is `docs/shared-functional-audit-2026-12-26.json`.
- AIR reads the shared `Thumbnails` setting at boot and renders Title or
  centered Box art in the SD list. START+SELECT toggles the persisted static
  carousel: SD shows the selected artwork and scaled neighboring previews;
  NOR now shows selected and neighboring Title/Box artwork for valid GBA
  catalog entries, with the original NOR icon when no matching image exists.
  GB, GBC, NES and GBA SD entries use mirrored art.
  The native fixture checks both styles, transparent and opaque black
  pixels, mirrored NES art, both game-code fallback paths, and carousel
  navigation, scaling and completed motion with incoming transparent art. Its
  NOR fixture checks both artwork sizes and
  side previews against a stubbed catalog without accessing the cartridge NOR.
- The DE-derived Start artwork and last-played tile are implemented. Continue
  with the remaining runtime theme assets, fuller Settings categories and
  boot preferences, NOR catalog controls, and shared third-party plugin
  execution/ABI fixtures. AIR's current linked image leaves
  7,156 static EWRAM bytes free; recover headroom before adding substantial UI
  caches. Keep AIR's cartridge protocols local.
- The next Settings slice starts in `Show_Settings_menu`,
  `Show_Interface_settings` and `Show_View_options` in `source/ezkernelnew.c`.
  Continue with distinct Horizontal/Vertical layouts, additional View
  options and AIR-supported System actions. The DE-derived Start artwork and
  last-played tile are already present.
  Preserve unrelated cartridge settings and SD keys. The
  `--interface-settings` scenario in `scripts/build-air-mgba.py` replays
  immediate edits, the nested View options and Back. Run `make verify-ezfair`
  to include it with the packaged assets when available.
- gbaSD is a reference for register-level test design and RAM-residency
  checks. Its supported-cart list omits AIR and its OMEGA driver uses
  OMEGA-specific mapping. AIR keeps its own SD driver and has a host
  fixture for burst retries, DMA bounds and state restoration.
  See [the pinned gbaSD review](docs/gbasd-review.md).
- The boot-pipeline harness (`scripts/build-air-boot-harness.py`,
  `tests/air-boot-bridge.c`) and the SD-mGBA fixture
  (`tests/air-sd-mgba.c`) now enforce strict memory limits: at first
  SD init they fill the free EWRAM heap (7,156 bytes past
  `__eheap_start`) and the unused IWRAM stack gap with canary patterns
  and re-check them on every key scan; an overflow paints BG palette
  0 magenta in captures (the build script fails on >100 magenta
  pixels). Assets are never unpacked wholesale into RAM — they are
  DMA-drawn directly from ROM, emulator payloads stream through the
  128 KiB `pReadCache` in blocks, and thumbnails reuse its halves.
  Stress runs (populated fragmented FAT32 card with 150 ROMs/artwork,
  Boot-to-SD Box view; full SD-mGBA fixture suite incl. GB/NES launch
  paths) show no canary violation.
- NOR deletion now bounds the selected index and its page/FAT range before
  erase, then compacts within the 64-entry catalog and clears the trailing
  slot. Do not copy another kernel's NOR allocation or erase protocol.
- `FormatNor` now reports confirmation; catalog and NOR-FAT metadata are reset
  only after a confirmed erase. Its hardware erase sequence remains unqualified.
- The linked Recents fixture tests navigation from seeded history. The
  Recents host fixture checks failed reads, writes, closes and rename recovery
  through the production persistence functions. The mGBA Favorites fixtures
  exercise add and remove through production FatFs with a bounded sector
  overlay. Qualify interrupted physical writes, cartridge installation, saves,
  reset and NOR only with AIR hardware.

## Scene-walk showcase capture (2026-12-05)

media/dssmm-ezfair-menus.gif at the repository root was one continuous
deterministic walk of the committed ezfair UI (133 unique frames, 92.1 s,
1.1 MB; hashes in the GIF sidecar JSON; DE Light backgrounds, Pale Blue
strip, generated accent top bars, DE SET panes, DE vertical panes,
sheet-cut showcase art, atomic settled captures, 500 ms minimum and
1500 ms maximum hold per scene for natural pacing). The committed GIF
and sidecar were removed from the repo 2026-12-09 at owner request;
regenerate with the command below.
Scenario 20 in
`tests/air-sd-mgba.c` injects `scene_walk_keys` from `__wrap_scanKeys`: after
360 boot scans, one key is held for the first 2 scans of each 24-scan step.
The step clock therefore only advances when the firmware itself polls keys,
so blocking FatFs saves freeze the walk clock instead of desynchronising it.
`scripts/record-scene-walk.py` never sends host keys; it only samples the
native mGBA window. Reproduce with:

```sh
make -C ezfair image-theme AIR_IMAGE_OUT=build-image/image-themed.bin
python3 ezfair/scripts/build-air-mgba.py --box --favorites \
  --assets ezfair/build-image/image-themed.bin --scenario 20
python3 ezfair/scripts/prepare-scene-card.py --out /tmp/scene-card.img
python3 ezfair/scripts/build-air-mgba.py \
  --assets ezfair/build-image/image-themed.bin \
  --sd-image /tmp/scene-card.img --scenario 20
python3 ezfair/scripts/record-scene-walk.py \
  --rom ezfair/build-mgba/air-sd-fixture.gba --out /tmp/scene.gif
```

The walk covers the Start panel source cycling and tiles, SD folders with
Box previews, the Off/Title/Box and Title/Box carousel views, the SD file
menu and L+START delete confirmation, the synthetic NOR catalog in Title
list and carousel with both NOR file menus, Recents and Favorites via the
SD browser tabs,
Settings, the Interface rows (Clock format, Dark/Light/Auto, all 16 accents,
View mode, nested View options with Thumbnails, Wrap list, List folders and
Hide system files and Art position, Boot to), the Games
Addons pane toggles, the read-only System page, and Help, ending back
on Start. The scene card tours an expanded /ROMS set (13 titles) so
carousel centre and side previews show varied sheet artwork.
`make verify-ezfair` passes with these fixture changes (2026-12-05,
packaged themed assets replayed).

Hard-won capture lessons — check these before extending the walk:

1. Scenario 20 must be in `writable_fixture()` or every
   `Save_AIR_interface` fails with "Unable to save SD settings", reverts the
   change, and parks in `wait_btn()` (B-release only), silently eating the
   following keys. The synthetic NOR catalog likewise only appears when the
   scenario is added to `__wrap_Check_NOR_flash`. Each settings rewrite also
   allocates a fresh data cluster in the fixture overlay, so the walk needs
   `OVERLAY_CAPACITY` headroom (63 sectors, bounded by the 32 KiB SRAM
   window) or a late save fails the same way mid-walk.
2. Many AIR actions fire on key *release* (L/R page tabs, legacy settings,
   Help, file-menu B). A standalone L step releases inside its own step and
   changes page before any chord can use it. `SCENE_WALK_HOLD` repeats the
   previous key for a full step, and the preceding step also holds when the
   next step is a hold — that is how L+START reaches the delete dialog.
3. Opening a legacy `Setting_window` category auto-enters edit mode,
   because it acts on the *release* of the same A press that opened it.
   B does nothing in edit state. Step RIGHT to the OK position, confirm
   with A, then B exits. (The clock row behaves the same way: step across
   all seven date fields to OK.)
4. Start navigation arithmetic desynchronises quietly: DOWN is +2 tiles
   and LEFT/RIGHT is ^1, so two DOWNs from SD Card land on Settings, not
   Recent Games. An off-by-one there made the whole tail look like missed
   key edges. Sheet-review the state after every segment before adding the
   next one.
5. Theme/accent cycles are asymmetric. Interface RIGHT cycles
   DSSMM -> Dark -> Light -> Auto and never returns to DSSMM; Start A
   cycles Light -> Dark -> Auto -> Light. Accent RIGHT from Default visits
   all 16 named accents but never the Default base color again. Capture
   the initial DSSMM/Default frames first if they must appear.
6. X11 grabs tear against the SDL presentation, worst in the SD/NOR lists
   where `ShowTime` redraws the clock every other frame (half-erased
   `00:00:00` / `[ /004]`). The recorder stability-samples (up to 30 grabs
   20 ms apart, requiring 4 identical), coalesces identical ticks, drops
   groups of 2 ticks or fewer and short A-B-A transients, and caps only
   head/tail static holds. Settings panes also redraw atomically
   (off-screen then one DMA flip), and the GIF stores full frames, so
   extracted frames are never delta/torn artifacts — still sheet-review
   the result.
7. The emulator slows well below realtime under sampling load, and nominal
   GIF duration (ticks x frame duration) is not emulated time. Use the
   generous default tick budget and verify the *last* frame is the intended
   ending (Start after Help), not just a frame count.
8. The fixture card boots to SD by default and its solid-colour thumbnails
   are test markers, not showcase art. `prepare-scene-card.py` overwrites
   SETTINGS.TXT (Boot to Start, explicit View mode) and the artwork BMPs
   with the sheet showcase BMPs from `docs/media/game-art/`
   (DST1 transparency included). SD lookup tries mirrored paths
   first, then game-code fallbacks; NOR uses game-code paths only, so both
   roots need Title and Box files. A preview appearing one redraw after a
   selection change is native loader behaviour, not a capture tear.

## Licensing and provenance

See `CREDITS.md`, upstream `LICENSE`, and `COPYING-GPL-2.0`. Preserve upstream
licenses, copyright notices, and the pinned source history when adapting the
kernel.

## 2026-12-09 — game-sheet demo-art

Root `docs/media/game-art/` now holds 36 Box/Title pairs cut from the
owner `media/game-sheet-*.jpeg` composites (80x80 DST1 boxes, 240x160
titles; no content keying). `scripts/prepare-scene-card.py` copies
remapped to the new slugs (same fixture destinations) and downscales
240x160 title masters to the firmware's 120x80 TITLE_WIDTH when
staging; box BMPs copy unchanged. Verified against the existing
`build-mgba/fixture-sd.img`: staged titles decode as 120x80 plain
BMPs, boxes as 80x80. Kernel inputs unchanged, so no verifier rerun.

## 2026-12-10 — GBAvid large-file streaming + SEGA/GBC icons; 8.5.0 corrected

Oversize .agv files now launch GBAvid plugin-only (NOR entry with
ABI filesize 0; player streams from SD) instead of failing the NOR
copy. Added distinct GBC/GG/SG/SC-3000/CV system icons (copied from
ezfomegade/images, first-party DSSMM assets) with extension-aware
selection. Corrected binaries republished in place under v8.5.0-air
(assets rebuilt from e41a4d2, downloads verified); AIR remains
hardware-untested.

## 2026-12-12 — Embedded video art DST1/transparency (audit)

- Owner-uploaded music/video masters are embedded lane-wide. For AIR the
  embedded loader now marks video art DST1 and reports transparency for
  file type 11 so both scaled draw paths skip the 0x8000 sentinel
  sprocket holes (music type 13 unchanged). Sentinel encoding lives in
  the blob; the EZ lanes needed no tagging call for it.
- Adversarial audit baseline: `make verify-ezfair` PASS on this change
  set; hardware remains untested (owner cannot qualify AIR on hardware).

## 2026-12-13 — Audit #2 cleanup (dead Setting_window, dedups, format fixes)

Removed dead `Setting_window` (kept `save_setw_info`/buffer globals),
`WriteFlash`/`WriteFlash_with32word`/`Set_NOR_status`, dead carousel
helpers, unused vars; `DrawHZText12` const-corrected, format/snprintf
fixes (incl. `pagemsg[24]`), shared stream/pad ND loops, arg-name and
page-normalize helpers, mGBA test-script dedup, comment/header
hygiene. `make verify-ezfair` PASS. Commit `0c96896`.

## 2026-12-14 — Plugin roll correction (GBAmp3 v1.0.1) republished

Reintegrated GBAmp3 v1.0.1 (`c08b1af`) into `third_party/gbamp3`
with the DSSMM modifications reapplied (upstream v1.0.1 already
contains the basename-from-ABI-path preselection; the 48-char
`abi_file` capacity, ID3 clamp, browser-status and Xing seek
check were carried over), plus the GBAvid/Image build-number
pins. NGPGBA is not embedded on AIR and is unchanged. The 8.5.0
kernel asset was replaced in place on `v8.5.0-air` from source
`f88307e` (release notes: GBAmp3 fix bullet appended,
asset-correction paragraph added); downloaded asset
sha256-verified. `make verify-ezfair` PASS. Hardware remains
untested; the SD/font-load glitch reported 2026-12-10 predates
this roll and is not explained by it.

## 2026-12-14 — Latin-1 filenames, plugin ABI/PLUG fixes, test standardization, GBAmp3 v1.0.2 correction

- Latin-1 filenames round-trip through CP936 FatFs via private
  GBK pairs (0xF8A1+) with extended Latin glyphs
  (`test-latin1-lfn`); plugin ABI strings convert GBK→UTF-8
  (`test-gbk-utf8-abi`); `/SYSTEM/PLUG` already won on AIR and is
  now regression-locked (`test-plugin-priority`).
- Verifier standardized: payload-reuse + poll-based parallel
  SD-mGBA fixtures (27 cases, per-case X displays, one retry),
  parallel host suite, boot/package harnesses overlapped,
  backgrounded full cppcheck. AIR verify 631s → 151s with
  identical assertions. AIR remains emulator-only; the
  2026-12-10 glitched-screen photo predates these fixes and is
  not explained by them.
- Rolled GBAmp3 v1.0.2 (`9889c1c`) and replaced the `v8.5.0-air`
  kernel asset in place from `f030d80`; downloaded asset
  sha256-verified.

## 2026-12-15 — GBAmp3 v1.0.3/GBAvid v1.0.4 correction; ABI filename untruncated

- ABI filename passed untruncated (≤47 chars, single advance —
  fixes a double-advance introduced with the GBK conversion that
  could offset the third ABI string). AIR identity was already
  LFN/slot-based (`LauncherIoName` alias only when truncated),
  so no identity change was needed here.
- Rolled GBAmp3 v1.0.3 and GBAvid v1.0.4 (staging-search fixes,
  pogo.gba issue #2); DSSMM modifications reapplied. The
  `v8.5.0-air` kernel asset was replaced in place from
  `869fe4d1` with a condensed GBAmp3/GBAvid correction note;
  downloaded asset sha256-verified. Verify 158s. Hardware
  remains untested (owner has no AIR hardware); evidence is
  emulator/host-tier only.

## 2026-12-15 — Plugin refresh correction (Satoru v1.12, GBAmp3 v1.0.7, GBAvid v1.0.5, A26 v0.3.17)

- Rolled Satoru v1.12, GBAmp3 v1.0.7, GBAvid v1.0.5 and 2600 GBA
  v0.3.17 from pogo.gba (DSSMM GBAvid modifications reapplied).
  The `v8.5.0-air` kernel asset was replaced in place from
  `e8ccb387` (2,123,424 bytes, sha256
  `11978b76a7a8532c1c95aee96823125fccd170507f18d7dbe0aa9f887214ef61`)
  together with the refreshed `folder-art.zip` (280,284 bytes,
  sha256
  `1e15c8eb8dd79d1439637e1cc339ab691306aa11097dfd7da44358dd008110e9`);
  downloaded assets sha256-verified. Release notes condensed
  per owner direction (dated addendums replaced by one
  plugin-refresh summary; per-plugin changes live in pogo.gba).
  All-lane verifiers PASS at `e8ccb387`. Hardware remains
  untested (owner has no AIR hardware); evidence is
  emulator/host-tier only.

## 2026-12-16 — Built-in GBAtxt v1.0.1

- Added `.txt`/`.md` built-in type 15; `/SYSTEM/PLUG/txt.*` retains priority.
  The Unicode-to-GBK lookup uses 16-bit reverse-table indexes and retains the
  terminal sentinel. Exhaustive lookup comparison matches the prior behavior
  for all 65,408 non-ASCII BMP inputs; all 21,868 mappings are unchanged.
  The table saves 43,738 bytes for the 30,588-byte compressed plugin.
- At source commit `260bd106`, `make verify-ezfair` PASS (174s): all 15 host
  scripts and all 27 production
  menu SD/mGBA cases pass, including GBAtxt scenario 32. Linked kernel
  1,024,712 bytes, 23,864 below the 1 MiB boundary. `make check-doc-pointers`,
  `python3 tests/test-project-isolation.py` and `git diff --check` pass.
  This is software-only and is not part of the published v8.5.0 AIR release.
- Continuation: review branch-correct integration for this working tree;
  no release or hardware qualification is authorized or implied.

## 2026-12-18 — pogo.gba plugin roll; 8.5.0 asset refreshed in place

- Rolled the built-in plugins from pogo.gba (vendor commit `d9ac604f`):
  Satoru v1.13, GBAmp3 v1.0.9, GBAtxt v1.0.2, GBAvid v1.0.5 (unchanged),
  Image Viewer v1.0.4, NGPGBA v0.6.6, PCEAdvance v7.7.4, S8GBA v1.1.13 and
  Atari 2600 v0.3.18. Card, PogoShell-loader and save-state adaptations were
  retained; the FluBBa notices were corrected (only GBA_Shared is MIT).
- `make verify-ezfair` PASS in the 2026-12-18 five-lane release sweep
  (254s, clean `d9ac604f` tree); hosted isolated-kernel CI run
  `50351414346` succeeded. The 8.5.0 `ezairkernel.bin` asset(s) were replaced in place
  (2,123,424 bytes; SHA-256 `70519113a6a0557d053a0043e65f22cc69891c9102f6bc18a9f4bfa68571ea6b`); the downloaded assets were verified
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
- `make verify-ezfair` PASS (250s). Rebuilt 8.5.0 `ezairkernel.bin`: 2,123,424 bytes,
  SHA-256 `e0a1a387769c40f0f7898f497830d4adf4fc49a5a0adcc12f7c4d80594c3ac71`; in-place upload and downloaded verification follow the
  hosted CI run.

Update: the rebuilt asset above was uploaded in place and downloaded byte-for-byte; hosted CI run `50366729266` succeeded.

## 2026-12-18 (third) — pogo.gba roll: Atari 2600 v0.3.19, GBAmp3 v1.0.10, NGPGBA v0.6.4

- Rolled Atari 2600 to v0.3.19 (`75e1f1b`), GBAmp3 to v1.0.10 (`baf0aa3`) and
  NGPGBA to v0.6.4 (`e80820e`, upstream's renumbered rebuild from its verified
  v0.6.3 base). Three-way merges retained all DSSMM adaptations; the A26 lane
  build follows upstream's prototype.gba output. The built a26.gba is
  byte-identical to the official 0.3.19 release asset.
- `make verify-ezfair` PASS (255s); source commit `4c457320`. Rebuilt 8.5.0
  `ezairkernel.bin`: 2,123,424 bytes, SHA-256 `1fe343a2746cb43d33b51805e37948c4b99c91afd1993e48f6b3823302d94418`. In-place upload and downloaded
  verification follow the hosted CI run.

## 2026-12-19 (eighth) — clipped DIR label and screen-bounds audit

- The folder type label was drawn at x=221; DrawHZText12 aborts a glyph once
  x>232, so "DIR" rendered as "DI". All five DIR draws now use x=212.
- Literal-coordinate audit of every DrawHZText12/DrawPic call across
  ezfair/source: no remaining out-of-bounds draw. Expression-based coordinates
  remain covered by the mGBA pixel fixtures.
- verify-ezfair PASS (308s). docs/media/ezfair-menus.gif replaced with the
  re-recorded scene walk taken after the fix.

## 2026-12-19 (ninth) — 8.5.0-air package a820d779 published

- Replaced ezairkernel.bin in place (source `e6eb969a`; 2,123,424 bytes,
  SHA-256 `a820d779`); the downloaded asset matched. The release body gained
  one kernel-fix bullet for the DIR label; no other note content changed.
- Hosted CI run `50542666121` succeeded. folder-art and license-update assets
  untouched.

## 2026-12-20 (tenth) - SD/Recents browser strip follows the accent

- The SD browser and Recents/Favorites pages now recolour their baked
  top-bar gradient to the selected accent (non-default accents only; the
  default stays byte-identical and keeps the baked strip). Baked glyphs
  (the SD logo) are preserved pixel-exactly, and strip-restoring clears
  (file counter, clock, error text, page redraws) use the same recolour so
  no baked patch reappears.
- No new assets: the strip is generated at runtime from the shared
  TopBar_RowColour() formula already used by Start/Settings/Help. Kernel
  1,026,640 bytes (8 bytes of code), 21,936 below the 1 MiB AIR asset
  boundary.
- Fixture scenario 14 (Dark/Purple) now proves the SD and Recents strips
  match the Start strip (TRACE[50]=0x86, TRACE[58]=0x88); the
  saved-appearance case keeps 0xff. All 27 mGBA cases and verify-ezfair
  PASS (306s).
- NOR keeps its baked strip until it has its own fixture check.

## 2026-12-20 (eleventh) - carousel neighbours wrap at the list ends

- The SD/NOR horizontal and vertical carousels now wrap their side
  previews when Wrap list allows it, matching DE's carousel (DE wraps the
  incoming slot on launcher_wrap_around). "On, Not SYSTEM" keeps the
  system folder non-wrapping through LauncherNavigationWrapAllowed(),
  which follows the same path rule as list navigation.
- LauncherNavigationNeighbour() returns the wrapped neighbour or total
  for no neighbour; the exhaustive host test covers wrap on/off, both
  directions, the SYSTEM exception and single-entry lists.
- verify-ezfair PASS (303s). The boundary presentation itself is covered
  by the host index test; the mGBA cases cover normal-position regressions.

## 2026-12-20 (twelfth) - DE Start artwork

- The Start screen now draws DE's actual START artwork instead of the
  procedural grid/panel approximation: AIR's SD background, 48px grid,
  last-played panel fill/frame/stripes and edge lines are replaced by the
  bitmap, while the dynamic contents (thumbnail, wrapped name, SD/NOR/
  Settings boxes, selection corners, clock) stay procedural on top.
- Space: the artwork is converted losslessly to 8bpp (10 colours) and
  LZ77-compressed by scripts/generate-start-art.py (committed input
  source/start_art.h: 5,028 bytes vs 9,268 for the 16bpp original). It
  decompresses into the free lower half of pReadCache at Start entry;
  the last-played thumbnail keeps +0x10000. No image.bin or asset-table
  growth. Kernel 1,031,648 bytes, 16,928 below the 1 MiB AIR asset
  boundary.
- Dark mode reuses AIR's DE shade remap through AirAppearance_Pixel on
  the ten-entry palette, so the same bitmap serves both themes.
- All 27 mGBA cases and verify-ezfair PASS (286s); the existing Start
  pixel probes (panel divider, saved appearance, Settings return) still
  hold against the DE artwork.

## 2026-12-21 (thirteenth) - Splash artwork

- Replaced images/SPLASH.png with the owner's SPLASH-DSSMM artwork from
  docs/media; image-theme regenerated build-image/image.bin (1,074,848
  bytes). The image-bin splash test now pins the committed artwork instead
  of DE's old firmware pixels.
- verify-ezfair PASS (277s). Software evidence only.

## 2026-12-21 (fourteenth) - Ported DE audit fixes

- GBApatch.c: initialize the .mde result and guard the pc-relative
  address underflow (same defects fixed in the DE lane).
- ezkernelnew.c: the FAT16 chain walk ends at 0xFFF7 instead of treating
  the FAT16 EOC range as data clusters.
- verify-ezfair PASS (305s).
- Follow-up: Read_NORgame_info bounds its copy loop to the NOR catalog array (it wrote twice the array size into EWRAM). verify-ezfair PASS (294s).
- Follow-up: NOR streaming and EMU-to-NOR loads check every f_read (padding only the short tail), the Help pane can reach all five topics, all ten View options rows are selectable, and the weekday index is clamped to 0..6. verify-ezfair PASS (304s).
- Follow-up: cheat parsing bounds address_buf/val_buf/pCHEAT, and the cheat patch copy is clamped to the 0x5400-byte VRAM area. verify-ezfair PASS (296s).
- Follow-up: GBApatch Write() clamps to the full 128 KiB window, SetTrimSize() no longer underflows on a block-aligned ROM size, CheckNes() resets its file-scope NES state, and Get_spend_address() rejects a zero address. verify-ezfair PASS (294s).
- Follow-up: pCHEAT's extern size matches its definition, GetFileListFromNor restores the previous IME, Check_mde_file opens once, draw Clear() rejects off-screen origins, and Save_savefile always closes its file. verify-ezfair PASS (308s).
- Follow-up: Loadfile2NOR closes its file on every early return, checks the catalog before allocating NOR pages, and verifies each block read (padding only the short tail). verify-ezfair PASS (294s).
- Follow-up: the cheat list clamps its window, error 6 has a fallback text, the .mde write result is kept, directory classification is bitwise, and the EMU-to-NOR loader closes its file and checks the catalog before allocation. verify-ezfair PASS (308s).
- Follow-up: favourite hearts use the full LFN, the save file is closed before replacement, the CUSTOM art path cannot truncate, a failed delete is shown, and 64-bit math guards the NOR layout sums. verify-ezfair PASS (304s).
- Follow-up: the cheat-ID file is closed on the no-match path. verify-ezfair PASS (294s).
## 2026-12-29 — v8.5.0 release refreshed in place

- Published the current ezairkernel.bin and Satoru v2.0 bundle candidates from source `3c135fbaca7e17d53f58f991ba0968bd966afe69`; make verify-ezfair PASS (252s). Hosted isolated-kernel run `52678812085` passed.
- Downloaded replacements match local candidates byte-for-byte; firmware SHA-256 `2e6821751a659265caf6e038968e6e5acf276c58cf81b7e2369b58e0110c86f9`. The release ID and tag were retained. Notes are synchronized from the live release body and the plugin roll is dated 2026-12-29.
- Software evidence only. No new physical qualification is claimed.

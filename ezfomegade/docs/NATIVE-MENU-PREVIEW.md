# Native mGBA visual reference

Run `bash scripts/test-native-menu-preview-mgba.sh` with the usual devkitARM
build environment. Stock SDL mGBA 0.11.0, Xvfb and xdotool from the devcontainer
are sufficient; no BIOS or emulator modifications are required.

The opt-in wrapper compiles this project's own kernel translation unit and
assets. It supplies a deterministic clock, name, read-only synthetic directory
and decoded artwork cache, and bypasses hardware initialization/actions. Nine
separate boots capture Start, Settings, Interface, Games, Hardware, View, Info,
horizontal and vertical carousel screens. Screenshots are ignored files under
`build/native-scene-0.png` through `native-scene-8.png`. The SRAM signature must
identify the requested completed native renderer on every boot. PNG dimensions
and nonblank size are checked; these are smoke gates, not pixel-perfect parity
assertions. Inspect the captures or compare with the shared root HTML tool.

The DE fixture also supports scenes 9–13. Run
`bash scripts/test-native-menu-preview-mgba.sh {0..13}` to capture all fourteen
scene IDs; this includes the extra launcher/list presentations beyond the nine
common scenes. Their PNGs are `build/native-scene-9.png` through
`build/native-scene-13.png`.

`python3 scripts/build-native-menu-preview.py --scene N` builds one scene; L/R
can cycle screens and Up/Down changes selection for manual inspection. Native
production menu actions cannot be selected in this fixture. Info uses fixture
text with the actual native text-page renderer. Test ROMs pad a read-only table
at the native PSRAM directory address; they are visual ROMs, never installable
firmware. No card driver or asset is imported from another hardware project.

Production builds omit PREVIEW_SCENE and keep their existing build/layout gates.
Visual tests establish renderer behavior under synthetic state, not SD, NOR,
flash/save timings, game launch or physical-card qualification. Compare commits
by retaining their PNG/JSON outputs; metadata records source commit, dirtiness,
fixture limits and ROM SHA-256. Generated outputs can be rebuilt and must not be
committed as firmware or release assets.

Carousel scenes now accept either D-pad axis and run the production five-step
carousel compositor before redrawing the new selection. L/R still changes
scenes; no launch action is exposed. Optional `--art-dir /path/to/sample-art`
loads the game-sheet PNGs (tiny-digger/dino-splash/solar-knight/…) in
Title120x80 or Box80x80 form — 240x160 title masters are downscaled to
120x80 for the preview; use `--art-style box` for square covers. These are
visual-only decoded-cache inputs, not firmware assets or filesystem-driver
changes. Root docs/media/game-art contains the sample artwork used in
README captures.

## Showcase-capture pitfalls (hard-won; read before re-recording GIFs)

- **List+Art (scene 11) must use the production list entry.**
  `Launcher_DrawListBodyFromCache` draws list rows plus the art
  overlay; `Draw_ModernLauncher_SD` is the horizontal carousel.
  Calling the carousel draw for scene 11 renders a Frankenstein
  frame (blank centre, missing name panel) that looks like a
  kernel bug but is fixture-only — production never calls it
  there, which is why it does not reproduce on hardware.
- **Seed list-art slots AFTER workspace activation.**
  `Launcher_ActivateThumbnailWorkspace` memsets the whole
  thumbnail workspace and invalidates list-art scaled slots on
  mode switch. Any seeding done before the draw (e.g. in
  `preview_artwork`) is wiped by the draw's own activation.
  Mirror production order: activate (`LAUNCHER_VIEW_LIST_ART`),
  then scale pixels into the slot and stamp the slot bookkeeping
  (`preview_seed_list_art_slot`), then draw. The fixture's SD
  seam always misses (`preview_f_open` → `FR_NO_FILE`), so slots
  can only be seeded from the demo pixels, never loaded.
- **Transparency survives only through alpha.** DSSMM BMPs key
  transparency on RGB555 word 0 under the `DST1` marker, with
  visible near-black lifted to (1,1,1) by the DSSCC writer.
  Converting such a BMP to PNG through a plain RGB conversion
  flattens the padding to opaque black — map word 0 to alpha 0
  explicitly (and keep lifted #080808 pixels opaque), or the
  preview will show black bars that the real kernel renders
  transparent. Use DSSCC's `write_ezflash_bmp` for outputs.
- **Folder set is a three-way sync.** Builder `FOLDERS` tuple,
  fixture `console_folders[]`, and the hardcoded Videos index
  (A-enter/B-back in the fixture main loop) must agree.
  `PREVIEW_FOLDER_COUNT` is emitted by the builder from the
  tuple length. Folders without a dedicated art file fall back
  to first-letter art (`V.bmp`, `M.bmp`) in the builder only.
- **Animations are on and cannot be toggled here.** The kernel
  default is `launcher_carousel_animations = 1` and the settings
  reader re-defaults to 1; this fixture never loads a settings
  file (synthetic ROM directory), so there is no SETTINGS.TXT
  lever. The Animations row is also hidden on the standalone
  View page (skipped when not in carousel context), so don't
  chase it via settings screenshots. DE motion smoothness is
  capped by the production five-step compositor (vs SuperFW's
  per-frame advance) — that is firmware behavior, not a capture
  or settings defect.
- **Recorder grabs catch mid-redraw frames.** The fixture
  redraws synchronously on each keypress; 30 fps grabs can land
  on the clear phase (empty panel / blank body), and in dark
  themes those clears are black, which passes naive blank
  filters (darkness counts as "vivid"). Trim segment heads in
  the assembler (`path#2-9999` — the range end is required) and
  keep `--drop-blank` on. A name panel that looks empty for a
  few frames mid-move is this artifact, not a kernel bug;
  vertical carousels legitimately place the name panel on the
  side, so bottom-panel scans false-positive there too.
- **Recorder keys are X11 names** passed to xdotool (`Right`,
  `Down`, `x` = A button, `z` = B, `a`/`s` = L/R), held for two
  capture frames and spread evenly across the recording.
  Settings lists wrap modulo their item count, so a screenshot
  after N presses can look unchanged (full wrap) — sample
  intermediate frames before concluding input was lost.

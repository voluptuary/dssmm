# mGBA testing notes

mGBA SDL and Xvfb/xdotool are part of the standard development container. The standard devcontainer and hosted kernel CI build upstream mGBA 0.11.0 from the verified source tarball at `/opt/mgba-0.11.0`, linked as `/usr/games/mgba`; the earlier Debian 0.10.1 package and 0.10.5 AppImage notes below are historical records. mGBA can execute GBA video modes, OBJ/OAM, DMA and input, and its debugger can inspect emulated CPU/memory. Its command line accepts `--bios FILE` (`-b`). A BIOS is not stored in the repository/container; if one is supplied for local testing, keep it outside the checkout and out of releases. See the [mGBA command-line options](https://github.com/mgba-emu/mgba/blob/master/src/feature/commandline.c).

Opaque, unscaled artwork now uses the GBA's DMA3 for each framebuffer row. DST1-marked artwork retains CPU compositing to preserve transparent pixels; scaled vertical previews also use CPU sampling because GBA DMA has no scaling mode. mGBA can validate these execution paths, but physical timing still matters on the SuperCard bus.

The full `superfw-*.fw` image boots far enough to display its SuperFW splash in mGBA, then cannot initialize the SuperCard SD/Chis/Lite storage interface. mGBA does not emulate those cartridge protocols, nor their SD, NOR or cartridge SDRAM. It therefore cannot validate the real kernel's browser or card timing by itself. Do not call splash/boot execution a menu test.

`scripts/build-browser-preview.sh` builds `build/mgba/browser-preview.gba` and generates disposable data in `build/mgba/fixtures/`. The data contains three synthetic 32 KiB GBA files with header game codes at `0xAC`, matching filename Box BMPs, and Title BMPs in the nested EZ-FLASH code layout. The fixture ROMs have no Nintendo boot logo/code and are intentionally non-launchable. The preview embeds their headers and BMPs, uses the real artwork decoder/blitter, and links the same carousel layout/motion functions used by the kernel. Run `bash scripts/test-browser-preview-mgba.sh` for an Xvfb smoke check: it prints the emulator version, builds the ROM, captures F12, and verifies a known synthetic Title-art color is visible. Debian mGBA 0.10.1 at `/usr/games/mgba` passed this check on 2026-11-14. Box art and key-driven navigation/orientation are not yet visually confirmed; host adapter/artwork tests cover data and path handling. Earlier upstream 0.10.5 AppImage attempts showed a blank frame, so use and record the package/version that actually ran. This harness does not mount the generated FAT tree or boot the full SuperFW firmware. It validates only shared GBA renderer/artwork code. Physical cards remain required for SD latency, NOR behavior, save timing and final UI qualification.

Do not add a BIOS dump to the repository. If a later boot-path test genuinely needs the BIOS, use a lawful dump supplied by the owner; otherwise continue with the BIOS-free renderer harness.

Latest correction: the preview uses hidden-page drawing and a VBlank page switch. The former orange marker was a UI fill, so the smoke check now excludes all four UI colors and requires decoded BMP colors. Horizontal Title and vertical Box pass this stronger check. Set `PREVIEW_VERTICAL=1 PREVIEW_BOX=1` before the smoke command to select vertical Box deterministically; defaults are horizontal Title. This avoids relying on unconfirmed emulator keyboard bindings.

Run `PREVIEW_MATRIX=1 bash scripts/test-browser-preview-mgba.sh` to check all four horizontal/vertical and Title/Box combinations. Generated `view-0-0.png`, `view-0-1.png`, `view-1-0.png`, `view-1-1.png` preserve the latest screenshots in ignored build output. All four initial views rendered decoded BMP colors in mGBA 0.10.1. This does not validate interactive transitions or storage lookup.

The preview now links the production font renderer and extracts the actual draw_text_ovf_rotate helper from menu.c during its build, so selected filenames exercise the real text path. It supplies an empty supplemental font database and uses the embedded ASCII font for synthetic names. Build flag `-Wno-old-style-declaration` suppresses the existing const-static ordering warning in fonts/hangul.h; other warnings remain errors. Vertical Title screenshot with text was visually inspected in mGBA 0.10.1. This still does not render whole production settings/game/system screens.

`PREVIEW_OFFSET=128` freezes a midpoint transition for visual inspection; negative values cover the opposite direction. `PREVIEW_AUTOMOVE=1` automatically retargets selection every 120 rendered frames through the shared motion functions. The filename now follows the layout's visually focused item, matching production. Vertical midpoint and automatic-motion smoke checks passed with mGBA 0.10.1; a screenshot alone does not measure frame pacing or prove keyboard navigation.

`PREVIEW_SCREEN=1 bash scripts/test-browser-preview-mgba.sh` renders the actual production Tools function with its generated English messages and real font helpers. The five common tool rows are included; Chis NOR-only row is not part of this fixture. The preview stubs selection OAM submission and never invokes tool actions. mGBA 0.10.1 screenshot passed (2312 body text pixels), and all five rows were visually inspected without clipping. This is layout evidence only.

`PREVIEW_TIMING=1` measures render() using CPU-clock Timer0 cascaded into Timer1 and prints cycles in the footer before page flip. Timer instrumentation exists only in the preview. With the optimized horizontal sample map, vertical Title reported 1,364,130 cycles in mGBA 0.10.1 (about4.86 GBA frame periods of280896cycles). This includes schematic card/text/background drawing and three embedded images, excludes timer readout/page wait, and uses internal-RAM fixtures rather than SuperCard SDRAM/SD. It demonstrates that this isolated redraw path is still too expensive for fluid animation; it does not measure card speed. Next optimize repeated resampling/redrawing and compare identical scenes.

`PREVIEW_ANIMATION=0` exercises the native-size selected-art preview with extracted production Title/Box placeholders for neighbors. The vertical Box screenshot was visually inspected (5731 BMP-color pixels); timer footer reported1051587cycles for this fixture. This differs from the earlier Title scene and is not a like-for-like performance comparison. Off removes scaling, but framebuffer fill, font and artwork copying/compositing still cost CPU time. Real production-frame/card responsiveness remains unmeasured.

Timing correction: the old preview fill_rect used CPU loops, while production already uses DMA. Preview now uses DMA for background/card fills. Identical vertical Box Off scene changed985694→433206cycles with5731BMP-color pixels unchanged. Prior total-cycle figures must not be presented as production redraw estimates. This still excludes real SD/cartridge memory timing and production per-page reuse. The builder now generates messages_data.h into its output folder, eliminating the previous hidden dependency on an earlier firmware build. Verified in scratch without src/messages_data.h; vertical Title Off passed8604BMP-color pixels.

`PREVIEW_SCREEN=2` renders the extracted production UI-settings function, enum and box/text helpers using fixture preferences (Light, Title, Horizontal, Animation Off). It links the real messages/font path. Initial six rows passed a3020-body-text-pixel check and were visually inspected. The preview clears its generic footer beneath this screen so it does not falsely obscure Save. Supplemental preferences and theme palette remain fixtures; OAM selection, input/scroll/save action and real settings persistence are not exercised by this screenshot.

For lower settings rows, use `PREVIEW_SCREEN=2 PREVIEW_OPTION=9` (Save) or another option index0..9. The preview extracts the actual UI-settings scroll-offset calculation; it does not synthesize input. Save-state screenshot passed3157body-text pixels and was visually checked: Animation/Language/Recent/Text speed/Hidden files/Accent and Save fit. Selection OAM, input and persistence remain separately unverified in mGBA.

`PREVIEW_THEME=6`/`7` selects the actual production Light/Dark palette table extracted from settings.c, mapped to preview background/font/highlight/foreground roles. Default-1 preserves the old schematic palette for earlier artwork checks. Light lower-settings/Save screenshot passed and was visually inspected. Settings smoke now counts non-background foreground pixels (including controls), not exclusively glyph pixels; visual inspection remains required. Accent overrides and OAM palette blending are not modeled yet.

2026-11-15: PREVIEW_OPTION also selects the Tools row (PREVIEW_SCREEN=1),
clamped to the available rows. Production UI-settings/Tools rendering includes
DSSMM Light/Dark framebuffer selection fills. Checked Light Animation, Dark
Accent/lower page and final Tools action. Localized knob labels already containing
arrows are no longer wrapped again. Fixtures still do not execute native menu
input, persistence, OAM or actual card I/O. The separate optional ARM/Unicorn
cartridge-store diagnostic is documented in CAROUSEL-ARTWORK-MEMORY.md; mGBA
configuration is unchanged.

AnimationOff preview now calls production artwork_blit_cropped for all three
native-sized images, matching the new cropped-neighbor layout. Four initial
orientation/art combinations pass screenshot checks. These remain fixture-based;
no SuperCard I/O is emulated. No emulator setup changes.

Animated preview now calls production clipped scaler, preserving DE neighbor
positions instead of the old fit-to-body clamp. Four settled art/orientation
screenshots pass and were visually inspected. Cropped-scaler pixel-reference
checks verify left/right/top/bottom clipping and untouched UI rows/canaries.

PREVIEW_SCREEN=3 extracts the actual main-settings renderer and enum.
PREVIEW_OPTION selects its row (99 selects Save). PREVIEW_CHIS=1 includes the
Chis-only NOR settings; omit it for the SD/Lite layout. Values/date/path helpers
come from tests/settings-preview-fixture.h, explicitly synthetic. Screenshots
checked: Light Chis Fast ROM, Dark SD Savegame-load lower page, and Save. Text
uses production bounds/scrolling; long value fields can still truncate. This
executes presentation only, not input/persistence/storage actions. No emulator
package/version/launch setup changed.

Screens4/5/6 preview the actual ROM-info, patching and loading renderers.
Option0..5 selects ROM save type (6 exercises a long filename/unknown save),
or0..4 selects the patch/loading row. Values are synthetic field fixtures,
not real ROM launch or patch execution. Preview draws popup border/navigation
arrows to expose title overlap; disk OAM and action handlers are excluded.
Checked Light info/Flash128K, Dark long name, patch/In-game and loading/RTC.

The build copies messages.h beside its generated messages_data.h, preventing
an older firmware-generated src/messages_data.h from shadowing fresh preview
messages through quoted includes. Preview remains independently buildable after
make clean. No mGBA package, launch flags or BIOS policy changes.

Screens7/8/9 extract production in-game main/reset/save menu renderers and their
text/selection helpers. PREVIEW_OPTION selects a row. Translation symbols are
namespaced in generated ingame_preview.h to coexist with launcher messages.
Synthetic feature flags allow all six main rows; no game, SD, save/reset action,
register restoration or disk state is exercised. In-game logo and OAM are omitted,
and launcher bars are removed. Preview maps the real menu's font/selection roles
to its existing theme palette. Light main/RTC row and Dark reset/save Back rows
were visually checked. The preview alone suppresses unused-parameter warnings
because production draw callbacks retain unused frame arguments. Production
warnings and flags are unchanged; no mGBA package/launch configuration changed.

Screen10 extracts in-game RTC presentation with a synthetic date/speed.
Option6 checks the solid Update button; numeric controls retain native arrows.
Dark screenshot passed/was inspected. Cheats/states selection rows use the same
bounds-tested helper but their full renderers have not been previewed yet.

Screen11 renders two synthetic cheat titles, one enabled and one disabled; no
cheat opcodes execute. Screen12 uses the production slot renderer and native
slot icon assets with fake valid/empty flags. PREVIEW_STATE_SLOT selects memory
(0) or persistent(-1); PREVIEW_MAKEPERS=0 exercises the persistent-copy prompt
(default-1 is normal). Checked memory option2, persistent option2, and persistent
copy with initial option2 normalized to0. Production signed slot-count types are
preserved in fixtures; no warning suppression was added for their comparisons.
Icon palette128..143 is loaded only for Screen12, protecting artwork palettes
in other previews. Actual read/write/delete/make-persistent operations and game
state restoration are never invoked. No mGBA setup change.

Cheat/state fixture output was inspected: memory Save/Load/Make-persistent,
persistent Save/Load/Delete, persistent-copy Make-persistent/Cancel with option
normalization, and enabled/disabled cheat rows. All four smoke checks pass.
The test header initializes fake cheat entries in RAM and does not execute codes.

## Production UI-settings input replay

Screen2 now calls the extracted production keypress_menu_uisettings handler.
Settings/theme resolver are actual functions; artwork invalidation/filter and
SD persistence are fixture boundaries. save_settings is not exercised by the clock fixture (no SD
write); parent alert dialog is omitted. UI selector/offset use the real signed
types, preventing an unsigned mock from concealing top-bound behavior.

PREVIEW_KEYS supplies space-separated X key names. Each key is held100ms and
released200ms to avoid missing a press between GBA frames. For example:

```sh
PREVIEW_SCREEN=2 PREVIEW_OPTION=3 PREVIEW_THEME=6 PREVIEW_KEYS=Right \
 PREVIEW_EXPECT_ANIMATION=1 bash scripts/test-browser-preview-mgba.sh
```

A two-pixel marker outside controls on the last scanline encodes actual Animation
state (white On, black Off); the PNG checker asserts it independently of text.
Checked On with Right, Off with two Rights plus five Downs to Accent, and four
Ups clamping at Theme followed by Right changing Light to Dark. Screenshots were
inspected and state assertions pass. The On input test also passes after make
clean with no firmware-generated headers. Preview palette reload uses the actual
production theme/accent resolver. No SD/FatFS/save action or full browser-filter
integration is qualified, and no mGBA package/launch flags changed.

## Owner582 follow-up: retired Animation mode

The Animation toggle and experimental instant-mode preview have been removed.
PREVIEW_ANIMATION/PREVIEW_EXPECT_ANIMATION now reject stale invocations rather
than silently report a state assertion for a removed feature. UI settings3 is
Language;2 is Browser view. Current input check uses Screen2/Option2/Right to
change Horizontal to Vertical; screenshot passes and was inspected. All four
normal carousel art/orientation screenshots pass. Other UI key replay remains
available; old Animation-specific examples above are historical and superseded.
No emulator package, launch mapping or BIOS policy changed.

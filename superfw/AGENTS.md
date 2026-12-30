# SuperFW project instructions

Always work in the most token-efficient manner possible: reuse existing findings and validation evidence, read only relevant context, batch independent checks, and avoid duplicate work or unnecessary output. Preserve correctness, required testing, and clear continuation notes.

This project targets SuperCard GBA flash carts and derivatives/clones. Its codebase is upstream SuperFW by davidgfnet, pinned and documented in `docs/UPSTREAM.md`. Read root `AGENTS.md` and `docs/AGENT-QUICKSTART.md`, then this project's compact `HANDOFF.md`; use `PROGRESS.md` for recent entries. Pre-compaction journals are archived under `docs/history/journal-pre-compaction-2026-11-26/`.

On branch `superfw`, edit only `superfw/`, including its journals. All six repository branches retain the complete shared tree of five projects; never remove other project directories. Merge this lane normally into `dssmm`, then synchronize `dssmm` back to this lane. Integrate through `dssmm`, not another hardware branch. Root build/CI/policy changes belong on `dssmm`.

Build one board with `make superfw BOARD=sd|lite|chis`. On a clean checkout with `flock` available and identical source bytes in detached worktrees, `make verify-superfw` builds SD and Lite in those local worktrees while Chis builds in the main checkout, then runs the shared host/ARM and native smoke tests. Dirty trees, missing `flock`, or checkout-byte differences fall back to sequential builds. Use `bash superfw/scripts/verify.sh sd` (also `lite` or `chis`) for an individual board. Direct board builds share intermediates and must remain sequential. This uses local Git objects and vendored sources; builds and verification do not fetch or download dependencies. Satoru builds from the unmodified pogo.gba vendor tree with `VARIANT=supercard`. Full NOR/font matrices and Start caption/artwork comparisons remain standalone under `scripts/test-*-mgba.sh` for parity work. Use the firmware for the exact board.

Preserve upstream copyright headers, `COPYING`, component notices and attribution. Most firmware source is GPL-3.0-or-later; individual components retain their own licenses. Do not move SuperFW code into another kernel directory or relabel its license. The upstream firmware is intended for SuperCard-family hardware; DSSMM's integration and this repository's builds still require independent validation. Do not claim physical hardware testing without recorded evidence.

## Current published checkpoint

`v8.5.0-superfw` is Build 2565 (assets refreshed in place from source
`3c135fba` on 2026-12-29; release title updated to Build 2565). Its tag
still points to `b675fb7`. Current pins include Satoru v2.0 on Chis and v1.20
on SD/Lite, GBAmp3 v1.0.10, GBAtxt v1.0.3, GBAvid v1.0.6, Image Viewer v1.0.4,
NGPGBA v0.6.4, PocketNES v9.99, PCEAdvance v7.7.4, S8GBA v1.1.13 and Atari
2600 v1.0.0. See the publication record for asset hashes. See
`docs/releases/v8.5.0-superfw.md` and the publication record
`docs/releases/v8.5.0-superfw-publication.json` (original Build 1672 record
plus dated correction sections). The owner
reports Build 1096 fixes the Recents 128 KiB flash-save issue, but the test
board, save settings and sequence were not recorded. Only earlier Build 822
has board-identified owner Chis observations; SD/Lite remain physically
unqualified.
(8.4.2 Build 928 evidence `docs/build-928-validation.json` and
`docs/releases/v8.4.2-superfw.md` retained historically; Build 928 source
`4093e38`.) Older "current" blocks below are retained as history and must not
override this checkpoint.

Development GB/GBC builds use Satoru; see `docs/plugins/SATORU.md`. The
bundled `IMGV` image viewer (pogo.gba) serves `.jpg/.jpeg/.png/.gif/.bmp`
through the portable PogoShell loader with `ICON_IMAGE`; see
`docs/plugins/IMAGE.md`. Preserve
the native `GCEM` and SRAM path and verify all three board images. SD/Lite
retain Satoru v1.20 while Chis embeds v2.0. Lite's
`-Os` and higher resource compression keep the existing 496 KiB flash limit.

## Active Prime port continuation

Owner authorized implementation, starting with easy presentation changes. Read docs/PORTING-PLAN.md. Prime omits Auto themes and absent hardware controls; manual Light/Dark remain. Preserve DSSCC pack compatibility as an implementation target. First code checkpoint adds palettes at IDs 6/7, retaining upstream IDs 0–5 and existing saved settings. New configurations on all three boards default to DSSMM Light. Run bash scripts/test-theme-settings.sh for parser/default regression checks; scripts/verify.sh includes it. Direct board builds remain sequential because upstream make clean and intermediate outputs are shared. The clean full verifier isolates SD/Lite with local detached Git worktrees and builds Chis in the primary checkout; dirty trees, missing flock, or different source bytes after checkout select the sequential path. This build/test path uses vendored sources and local Git objects without network downloads. Independent accents are now implemented through menu_theme_colors() and persisted as accent=0..4 (0 preserves native colors). Artwork lookup/preview is implemented for mirrored and CUSTOM name-matched files; continue expanding supported DSSCC fallbacks and coverage. All three boards default to Title artwork and UI settings exposes List/Title/Box; pre-Test-2 unversioned native defaults migrate while Test 2 versioned choices remain. The owner wants all three board variants kept in sync wherever hardware permits, with consistent DSSMM skinning across browser, settings, system/tools, game screens and in-game menus as a top goal. Continue screen by screen without changing SuperFW action/backend paths. New labels remain English for later localization. Do not claim completed DS-style parity or physical validation without evidence.

Artwork continuation: decoder src/artwork.c/.h and exact-read adapter artwork_file.c now feed the SD-browser prototype. scripts/test-artwork.sh runs sanitized decoder/adapter/compositor checks without PIE. Halfword-aligned caller storage is required; output is invalid on failure. Palette20–235 is uploaded by theme reload. Fixed cube quantization loses precision. Optional real-generator crosscheck: python3 tests/test-dsscc-writer.py /path/to/dsscc (pin in docs/DSSCC-FORMAT-AUDIT.md). Read docs/ARTWORK-PREVIEW.md for currently supported paths; do not claim full pack/hardware compatibility.

Current artwork checkpoint: SD browser Start cycles List/title/box; save via UI settings. Read docs/ARTWORK-PREVIEW.md. artwork_file.c checks CUSTOM filename stems before mirrored filename stems; Title mode then reads GBA header game code at 0xAC and uses `/SYSTEM/IMGS/<first>/<second>/<CODE>.bmp`. Reads are exact FatFS reads. Dedicated halfword-aligned preview storage is in cartridge SDRAM state; never add a byte-write cache there. Decoder requires aligned output, and artwork_blit_frame handles Mode4 halfword composition. Scripts test adapter/decoder/compositor and settings. Recent List/Horizontal/Vertical rendering now shares the carousel cache and artwork loader, with synthetic mGBA coverage in both themes; physical SD/NOR visuals, cache behavior and performance remain unqualified. Unrelated artwork fallbacks remain unsupported. Earlier “not wired” entries are historical and superseded by this checkpoint.

Historical checkpoint: superfw-test1 was a prerelease at source8a22da16c2d755de8fc12db7c5482657e6813ecd, with chis/sd/lite .fw assets. Owner reports successful chain-loading and manual themes on one SuperChis Prime v1.0 (SuperFW 0.22); this is a boot/theme smoke test only. SD/Lite, gameplay, saves, artwork, NOR and installation remain untested. The menu is still mostly upstream SuperFW; DSSMM-style layout work remains. See docs/prime-test1-hardware-observation.json, docs/releases/superfw-test1-publication.json and docs/ARTWORK-SETUP.md. Preserve tag/assets. Native version0.22 and upstream bundled emulators remain; no MiGoomba in this port. Root README/downloads are end-user facing. Owner authorized correcting the release notes to reflect this evidence; preserve the archive of the prior body.


Build identity: the Info page shows `SuperFW <version> (<8-digit upstream build hash>)`, then `DSSMM Build N`. `N` is `git rev-list --count HEAD` over full repository history; kernel CI fetches full history. Override with `DSSMM_BUILD_NUMBER=N` only for controlled reproducible builds. Preserve `VERSION_SLUG_WORD` in the firmware header as the upstream commit identifier; it is also displayed after the SuperFW version.


SYSTEM storage (owner update): all `.superfw` resources now target `/SYSTEM`.
Read docs/SYSTEM-LAYOUT.md. Startup migrates legacy contents before pending SRAM
handling, merging directories without overwriting files; conflicts/errors stop
boot for manual resolution. Directory settings are retired; new saves/states use
fixed SAVEGAME/SAVESTATE. Preserve automatic legacy save reads to avoid data loss.
Earlier preserve-.superfw instructions are superseded by the explicit owner
request. Run test-system-layout.sh plus all-board settings/launch checks.


## Workspace cleanup

Before handoff, remove stale ignored compiler outputs and superseded local board/release builds after validation (`make -C superfw clean`, then remove `superfw/build/`). Preserve tracked upstream assets, journals, validation evidence, published tags and GitHub release assets. Never remove user-created untracked files; check `git status` first.

## Historical synchronized release checkpoint

`superfw-test4` was the SuperFW prerelease for all three boards at that checkpoint. SD, Lite and Chis share DSSMM Light/Title defaults, artwork controls, browser styling and SYSTEM paths; version-2 Test 2 preferences are preserved during migration. Chis NOR remains hardware-specific. Tag source, CI, local builds, asset hashes and no-Test-4-hardware-validation statement are in `docs/releases/superfw-test4-publication.json`. Only the newest prerelease page is retained per SuperFW, BLUE and Original OMEGA lane; superseded release bodies/assets are archived at the root and git tags remain. DE `v8.4.3` is now latest stable. Continue workspace cleanup and record physical checks per board.


## Latest artwork/UI follow-up (2026-11-13)

Owner reported that artwork did not display with GBA games grouped under letter folders. Keep lookup order exact: Title checks CUSTOM by ROM filename, mirrored ROM filename, then the GBA game-code path `/SYSTEM/IMGS/<first>/<second>/<CODE>.bmp` from header offset 0xAC; Box checks CUSTOM then mirrored ROM filename only. Both use /SYSTEM/IMGS or /SYSTEM/IMGS2 respectively. Remove the browser artwork frame and top-bar DSSMM text; align option lists/settings left. Font glyphs are fixed height in the existing renderer; no font-size setting is supported. Validate all three boards and hosted suite before release. Owner requests retaining only the newest prerelease for each of SuperFW, BLUE and Original OMEGA after publishing the next build; preserve DE stable.

## Active parity goal (2026-11-14)

Owner requests autonomous work until the SuperFW builds reach DSSMM visual/interaction parity with the EZ-FLASH DSSMM kernel, including fluid carousel views. Use `ezfomegade` as the primary visual reference (the owner calls it EZFODE),
with `ezfomega` as a supporting reference only; port presentation and behavior, not its private card drivers/protocols. Keep all three SuperFW board variants synchronized where hardware allows. Start with standalone rendering/animation seams and preserve native SuperFW actions. The standard image installs source-built mGBA 0.11.0 at `/opt/mgba-0.11.0` (linked as `/usr/games/mgba`); it can exercise GBA CPU/video and debugger paths but does not emulate SuperCard storage/card protocols. BIOS is optional for many homebrew paths. Do not claim card hardware validation from emulator output.

Owner Test 4 feedback: Box artwork appears slowly, Title ROM-header art does not. The candidate loads each bounded BMP with a word-aligned bulk FatFS read plus a cached tail read into an aligned 19,254-byte SDRAM buffer, supports top-down/bottom-up 16-bit BMPs with zero size fields, and tries flat game-code `/SYSTEM/IMGS/<CODE>.bmp` after the nested EZ path. Focused artwork/settings/motion suites pass. `lcov` and `libssl-dev` are installed; the upstream host suite passed once standalone but integrated verifier reruns intermittently hang with AddressSanitizer `DEADLYSIGNAL` in `cimpl_test`. Do not suppress or claim a clean full run. UI settings v4 persists List/Horizontal/Vertical browser mode. `browser_carousel.c` is shared by firmware and the mGBA schematic preview ROM. Full menu parity, physical title art, box-art timing and card behavior remain unverified.

Latest renderer slice aligns carousel artwork geometry with the EZ-FLASH layout: horizontal center 120×80 with 60×40 neighbors; vertical center 84×56 with 48×32 neighbors. `artwork_blit_scaled()` supports the smaller vertical viewport with checked even-width Mode 4 writes. Removed the trial card outlines and fixed the old right-edge clipping. Host artwork/settings/motion tests and clean SD/Lite/Chis builds pass. Read the latest entries in HANDOFF/PROGRESS before changes; full upstream ASAN suite is still intermittent locally.

The isolated mGBA preview now renders the generated Title artwork in stock SDL mGBA 0.11.0 (`/usr/games/mgba`). Run `bash scripts/test-browser-preview-mgba.sh` to rebuild the fake-ROM preview, capture a headless screenshot and assert its known artwork marker. This does not exercise FatFS/card paths or establish full-kernel/hardware behavior. Do not use a plain `mgba` command unless `/usr/games` is on PATH.

Track every candidate using docs/BUILD-TRACKING.md and generated board build-info.json. Commit before producing test images; preserve displayed number/hash plus source fingerprint and image digest in validation evidence. Build 534/hash126ae458 was a dirty-source carousel candidate; its hardware crash/missing-art/sluggishness report is not resolved by synthetic tests.

## Carousel memory rule (2026-11-15)

All carousel cache metadata (flags, path keys and artwork_info) MUST stay in
internal GBA RAM. Only decoded halfword pixel arrays belong in cartridge SDRAM;
ordinary byte writes there are invalid. Every board build checks the linked
metadata address. See docs/CAROUSEL-ARTWORK-MEMORY.md for the ARM regression that
fails on owner-tested Build553 and passes with the fix. Owner confirms List Box
art works and edge crash is fixed, but corrected carousel art still requires
physical retesting. Owner has completed the model switch and authorized continuing the port after
delivering the Chis candidate. Keep Build561 hardware-test image unchanged while
awaiting physical results.

Current continuation: read docs/UI-PARITY.md and latest journals. Filename carousel
art is physically confirmed on Chis561; Title code-art and585 performance remain
unconfirmed. Current local hardware-test image is Chis585/hash45e4dbbc. Keep it
frozen while later UI work proceeds. Owner explicitly requires autonomous
continuation without a permission/model-switch pause.

BMP staging is a separate cartridge-bus constraint: requests directly into SDRAM
must use word-aligned buffers/counts. Read the final1..3bytes into GBA RAM and
copy them with halfword stores; do not restore a whole-file memcpy tail there.
The optional ARM adapter test reproduces a byte-store fault in the old code.

## Build582 owner follow-up (2026-11-15)

Header Title only renders AGS/TCHK; see docs/HEADER-ART-COMPATIBILITY.md and
historical fix944ac13 (planes0, not DST1). Match native bounded opaque code-record
semantics, keep filename parsing strict and retain CUSTOM priority. Owner removes
the Animation toggle/instant-mode feature: normal carousel transitions remain,
old config keys are ignored, new settings version6 omits the key. Cache5 images
(selected±2), prioritizing visible3 and avoiding redraw/hot-copy for outer loads.
Center the SuperFW version/hash Info line until full DE styling. Produce numbered
Chis hardware-test builds after all3 variant builds/gates; continue autonomously
without requiring owner feedback. Owner will identify tested build numbers.

## Owner585 confirmation and new focus goals

Owner physically confirms Chis585's ROM-header images and five-image cache work.
Prioritize docs/FOCUS-GOALS.md: CUSTOM directory artwork in Title/Box, then an
optional credited DE DSSMM system font. Native fallback, byte-safe rendering and
all3 variants remain required. Indexed filesystem work is deferred until these
priorities are implemented; no such library/source change has been made.

Font continuation: UI Font SuperFW/DSSMM is optional, native default; read
FONT-PORT.md. Preserve credited Apache asset, reproducible conversion and native
Unicode fallback. In-game font uses reserved palette word5, not a new payload
field. Run test-dssmm-font.sh alongside settings/artwork/bus tests. Current folder
CUSTOM loader is implemented for List+Art and carousels; full basename including
dots, no header lookup for directories. Both features need physical retesting.

Owner continuation: work continuously without awaiting feedback until stopped or
DE parity is reached, supplying numbered hardware-test builds at validated
milestones. Read LAUNCHER-PORT.md and current UI-PARITY map. Start/category hub and
lossless DE backgrounds are implemented but category children/dialogs remain
unfinished. Never claim100% parity based on presentation fixtures. All3 variants
share launcher features; SD/Lite substitute Recents for unsupported NOR. Keep
palette0..15 backgrounds separate from UI16..19/artwork20..235 and Info logo.
Host sanitizer executables now disable PIE to avoid recurrent ASAN startup loops;
sanitizers remain enabled. Firmware optimization flags are separate.

Current status correction (2026-12-30): Chis NOR carousel presentation is
implemented and covered by the native verifier; SD/Lite have no NOR hardware.
The known PogoShell return paths, including native PCE, have production adapters
and ARM/mGBA coverage. The owner reported on 2026-12-20 that PCE, GG/SMS and
PogoShell Exit work on SuperChis Prime. This supersedes older open-status text
below. It does not qualify SD/Lite hardware or arbitrary card-specific plugins.

Enforce board image budgets on every candidate: SD512KiB/Lite496KiB/Chis2MiB.
Keep native linker MAX_FLASH_SIZE plus independent build/set size gates; record
used/limit/headroom and GBA RAM separately. Never raise hardware budgets to fit
assets. Letter #/A–Z artwork is a generated SD-card CUSTOM pack (LETTER-FOLDER-ART.md),
matching basenames globally and adding zero firmware/RAM cost. Preserve existing
user CUSTOM overrides. Owner588 confirms the optional font works well on Chis.

Owner594 feedback: Start needs NAME.TXT left/time right, stronger selection,
NOR B→Start, and wrapping Up/Down through LastPlayed/SD-or-NOR/Settings/Time.
Implementations are in development; see LAUNCHER-PORT.md. The selected time opens
an HH/MM editor; software clock advances only while the menu runs, preserves
game RTC defaults and uses unset markers until configured. Owner explicitly
requested this clock after the initial hardware-RTC omission. No Auto themes.
Username retains12 complete UTF8 characters from first line, optional BOM.
Background streams now follow unchanged native font prefixes in the existing
1.5MiB SDRAM resource area; keep prefixes, header data_size and native unpack
paths intact. Enforce rounded resource budget, packed flash and GBA RAM separately.

## Build603 continuation (2026-11-16)

Read docs/build-603-validation.json and current HANDOFF. Build603/hashf28de96b is
the current Chis hardware-test image; all3 packages/full local verifier and
hosted43780888958 pass. No physical603/plugin/game/save qualification. Portable
Pogoshell PLUG BIN/GBA/MB/MBZ now precedes native fallback; never import EZ-FLASH
card drivers. Read PLUGIN-COMPATIBILITY.md. Shared SETTINGS.TXT retains unknown
values/private namespaced extras, saves on exit and retires legacy UI sidecar
only on success. RECENT.TXT holds10 portable SD paths; native/NOR history stays
in SUPERFW-RECENT.TXT. Always record selection before launch independently of
menu visibility. New saves use SYSTEM/SAVER with legacy auto-detection.

Owner full artwork archive now lives at tracked root release-assets/folder-art.zip.
Preserve it during cleanup and attach it on all future kernel releases; do not
re-add the public repository ZIP or substitute the generated letter-only pack.
All3 builds enforce exact raw/packed/ELF IGM correspondence; DSSMM_ARM_IGM=1 adds
actual native ARM halfword-unpacker replay. Remaining full DE background/menu/
dialog/font alignment parity work is active. Continue autonomously with numbered
hardware-test milestones. SD603 has only5632bytes flash headroom: optimize or move
assets within existing budgets; never increase hardware limits.

## Post618 owner corrections and next release

Owner explicitly wants only SYSTEM/RECENT.TXT: new commits consolidate the legacy
SUPERFW-RECENT sidecar after successful canonical writes. This supersedes the
Build603 dual-history instruction above. Keep NOR's nor: records without claiming
portable NOR history on EZ-FLASH. Unified SETTINGS.TXT is already implemented;
version10 adds artwork_off for the carousel/Off combination common DE keys cannot
express. Exhaustive all3 roundtrips cover all themes/accents/views/art modes;
other owner-reported physical persistence loss is still under investigation.

Use the new original SuperFW-style Game Gear cartridge icon, not the earlier DE
handheld icon. SMS/PCE portable plugins need safe startup WAITCNT; recognize exact
instruction/address chains, never patch guessed constants or selected game data.
Do not claim plugin Exit works. Internal-RAM hot renderer placement requires
linked RAM/stack, all3 flash budgets and source-pixel validation. Owner requests
publishing the next validated hardware-test milestone as a prerelease for all3,
with the retained full release-assets/folder-art.zip and brief extraction guidance.
Continue normal four-section notes and per-lane prerelease retention. No physical
SD/Lite qualification or complete DE parity is implied.

Historical public SuperFW prerelease was superfw-test5 (Build624/sourcea4cafcaf),
published with three images and full folder-art.zip after all3/local and all4
integration CI; publication record is docs/releases/superfw-test5-publication.json.
Older Test4 release was removed after exact archive; its tag was retained. Keep624 frozen.
Owner requests an adversarial correctness/performance/debt audit after this
publication, including orphan cleanup and concise useful comments/organization,
then continued autonomous porting and numbered hardware-test builds. Broader
settings loss/plugin Exit/SD-Lite physical validation/parity remain unresolved.

Latest continuation: read final audit3 entries in HANDOFF and SOURCE-AUDIT-2026-11-16.
Chis GBA Info has Load/WriteNOR action selector; retain default-No confirmation,
capacity/per-game/source guards and all3 gates. Native metadata wipe removes
existing games only after explicit firmware confirmation; no agent-side physical
NOR testing. test-nor-launch.sh uses simulated flash. Settings read failures must
not overwrite the original config. Real FatFs RAMdisk remount tests are not card
power-cycle validation. At that checkpoint public Test5 was624 and local632
remained until clean gates validated its replacement. Continue the historical
owner624 UI/plugin/performance parity queue.

Owner638 hardware follow-up supersedes previous sidecar migration: runtime must
read/write settings ONLY at SYSTEM/SETTINGS.TXT; UI-SETTINGS/US-SETTINGS are ignored,
not removed. Save UI/hardware changes immediately and on exit, verify written
contents and preserve the prior file on failure. Do not call hardware persistence
fixed from host/remount checks alone. DS modal panels use the shared original
Settings right-panel bevel/stripes with header preserved; no carousel beneath a
launch dialog and no filled Load/Write button. NOR currently uses List chrome;
full NOR carousel remains a goal. Help logo uses palette236..238, preserving BG0..15
and artwork20..235. Continue unresolved plugin Exit/PCE/physical settings/parity.
Owner authorized Test6 release after the newest corrections pass all gates;638
publication was not completed, so publish the next validated correction, not638.

Historical release was superfw-test6, Build640/source4a85efb8. Publication evidence:
docs/releases/superfw-test6-publication.json. All3/local/nativeIGM/all4 CI/download
checks passed; no new physical qualification. Older Test5 page was pruned after
exact archive; its tag was retained. Chis640 was the hardware-test candidate at
that checkpoint; keep it frozen while porting continues. Physical
settings/PCE/plugin Exit/NOR carousel/full parity remained open; the later
Build 928 checkpoint above supersedes every older current-release claim.

URGENT640 settings crash overrides older current-release/save-on-change claims:
owner withdrew Test6. Read SETTINGS-ARM-REGRESSION.md and NATIVE-SETTINGS-PREVIEW.md.
Disable IPA-RA for SuperFW ARM builds; actual GCC16.1 Thumb return clobbers broke
settings string pointers/preservation. Save on exit, not on every change. Native
ELF/FatFs replay and actual linked-menu mGBA two-boot persistence fixture are now
tracked and must remain reproducible in a fresh devcontainer. Standard board
builds run ARM replay; verifier runs mGBA. Use screenshot/frame checks for future
UI uniformity, clipping and stale-background regressions. No private BIOS required.
Do not republish640/reuseTest6 tag. Next corrective milestone: full all3 gates,
new hardware-test image, commit/push PR to dssmm and normal branchsync. No feedback
pause. Physical card/SD timing remains outside mGBA qualification.

## Historical normal release: Build667

Owner authorized a normal release after Build664 feedback. `superfw-build667`
(source a7259a83) was published for Chis/SD/Lite with the full folder-art archive.
Read docs/releases/superfw-build667-publication.json and BACKGROUND-SETTINGS.md.
Only Chis has owner hardware tests; SD/Lite remain untested. Cooperative saves
reuse existing storage; Chis main EWRAM has only200 bytes free. Preserve native
16KiB stack/flash budgets and -fno-ipa-ra. Future feature work must recover space
rather than expand limits. Keep native mGBA/ARM fixtures and rollback coverage.
DEv8.4.3 is now latest; that normal release did not imply complete DE parity.

## Plugin-return reservation and native visual gates (2026-11-21)

Portable plugin payloads remain below14MiB. Preserve firmware backup24..26MiB and
return code26MiB; the patch scanner owns scratch16..24MiB, so20MiB is unsafe for
backup. Boot snapshots installed or chain-loaded firmware; known SMS/PCE Exit
patterns and RAM SoftReset can use it. Never patch guessed SWIs/WAITCNT literals.
Keep halfword-only cartridge transfers/MBZ expansion and actual boot/reset/loader
ARM tests, plus stock mGBA real-plugin Exit fixtures. Physical Exit/PCE remains
unqualified until an owner report identifies the candidate. SD flash has only
2KiB headroom in the current prototype; optimize, never raise budgets.
Optional wrap must protect five index-keyed cache slots across boundaries; simple
index%5 collides for0/15. Retain one/two-entry, negative-cache and persistence tests.
The native visual matrix now covers13 scenes perfont, including Start, clock,
blocking-save notice and NOR progress. Use --reference for deterministic clean
headers when comparing to the EZ-FLASH own-renderer fixtures, not card emulation.

## Loading/return resource constraints (2026-11-22)

Loading panels must use builtin ASCII and internal palette/profile data: game
loads and SDRAM diagnostics can overwrite external fonts/backgrounds. Keep phase
labels accurate (ROMs use SDRAM; saves use SRAM), and use the shared framed
progress renderer. Native scenes13/14 poison the font pointer and check the
corrected fill at (20,78), width200; preserve these checks.
Icon tiles reside in the read-only DBR3 resource tail as ICN1:
standard 6,912/extended 7,168 bytes, independently checked against the C tile array.
Do not restore the main-RAM icon copy. Topbar shade slots249–255 must not overlap
artwork, logo, text or fixture marker palette roles.
Pogoshell return reserves EWRAM0203FFE0..0203FFF3 for a consumed DRET+image-digest
marker. Same-image SDRAM return may reuse the firmware snapshot; other sources
and mismatches must refresh it. The ROM-only boot helper returns Z/R0 explicitly;
keep its ARM regression and the original3KiB boot limit. Native tests do not
qualify physical plugin Exit timing or the outstanding hardware PCE failure.

Owner769 follow-up: PCE loads on Chis but Exit restarts its game; add the same
verified return adapter to native PCE without patching game data/MiGoomba. Add
a native HuCard icon, keep all board artwork resources synchronized and preserve
flash/RAM/16KiB stack budgets. Atari2600 is an additional investigation: no a26
core exists in the current pack. Read ATARI2600-PORT-PLAN.md; use a standalone
prototype and generated homebrew before claiming support or adding a binary.

## Atari project migration (owner direction)

Atari2600 plugin development has moved to https://github.com/voluptuary/pogo.gba.
Do not resume the old Atari implementation/audit TODOs here or update the frozen
local plugin as the latest version. Preserve historical source recipes/evidence;
ordinary kernel Pogoshell compatibility and kernel harness work remain in scope.
The separate repository has progressed beyond this snapshot. The owner authorized deleting the obsolete a26.zip from the active tree after
review. Its original upload remains in Git history; use the active repository
for current plugin work. Owner Build822 boots and loads/exits Atari
on physical Chis; the plugin revision was not specified. This does not qualify
Build827 memory sharing or SD/Lite hardware.

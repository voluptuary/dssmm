# ezfair — experimental EZ-FLASH AIR lane

Read the root `AGENTS.md` and `docs/AGENT-QUICKSTART.md`, then this file and
`HANDOFF.md`. This project is based on EZ-FLASH AIR upstream commit
`ceab997cce40f87d99e03dd807818520c577b00a`. The lane has a DSSMM-themed package around the stock AIR renderer and is
not yet a DSSMM menu port at DE feature parity.

The kernel embeds the pogo.gba JPG/BMP/GIF/PNG viewer as built-in
plugin type 8 for `.jpg/.jpeg/.png/.gif/.bmp` files (a user
`/SYSTEM/PLUG` plugin still overrides it); see
`docs/plugins/IMAGE.md`.
The current development kernel also embeds GBAtxt v1.0.3 as built-in plugin
type 15 for `.txt` and `.md`; `/SYSTEM/PLUG/txt.*` still overrides it. The
published v8.5.0 AIR package was refreshed in place on 2026-12-29 from
`3c135fba`; it includes the Info page, Online Help and an external Satoru v2.0
GB/GBC bundle. Current built-in plugin versions are PocketNES v9.99,
PCEAdvance v7.7.4, S8GBA v1.1.13, GBAvid v1.0.6, GBAtxt v1.0.3, Image Viewer
v1.0.4, Atari 2600 v1.0.0 and GBAmp3 v1.0.10; NGPGBA remains unbundled. See
`docs/plugins/GBATXT.md`.

Keep AIR hardware code, drivers and protocol changes inside `ezfair/`. Do not
reuse another EZ-FLASH model's card protocol. Develop on branch `ezfair` and
merge to `dssmm` normally; synchronize `dssmm` back after integration.

Build and verify from the repository root with `make ezfair` and
`make verify-ezfair`. `make -C ezfair package` assembles an installable AIR
update from the payload and an `image.bin`. The default package generates the
DSSMM AIR skin on the pinned upstream asset base. The upstream Windows linker
and asset image are not committed. `AIR_UPSTREAM` selects a local pinned
base and `AIR_ASSETS` selects a finished image. The package verifies payload
layout and the pinned LX16/FPGA tail. See `docs/image-bin-framework.md` for the
editable image targets and preservation rules. Development packages include
Satoru v2.0 separately under `build-package/SYSTEM/PLUG/` for GB/GBC. Publishing
follows the normal root release gate: only when the owner requests it, after
the lane checks pass and downloaded assets match local bytes. Do not claim AIR
hardware compatibility.
The owner cannot test this lane on hardware; all current evidence is software-only.

The verifier builds an isolated `build-verify/ezairverify.gba` target without
cleaning or overwriting the normal ignored build outputs, then runs the AIR
host suite and an mGBA SD fixture. `harnesses/air-shared-functional-tests.txt`
orders AIR-local equivalents against the 33-test EZ core; the complete mapping
and explicit by-design exclusions are in
`../harnesses/shared-functional-matrix.md`. The host suite covers AIR's
applicable artwork, settings, navigation, cheat, patch, OEM-path, Favorites,
save, size and FatFs behaviors, followed by lane-owned checks. It also checks
the GBA header, fixed-address ROM asset boundary, linked EWRAM limit, IWRAM
placement and AIR FatFs path over a generated FAT32 image containing a
PogoShell plugin and an NES ROM; the full verifier also checks the preprocessed
Cppcheck input. The mGBA fixture verifies Recents/artwork
highlights in VRAM, Title/Box carousel navigation and scaling, completed
carousel motion with incoming transparent artwork, Help-to-Favorites
navigation, opening a seeded Favorite, and, in bounded writable scenarios,
adding and removing Favorites through production FatFs and checking the
persisted path or empty-list reload from its SD-sector overlay.
The deterministic scene-walk capture (scenario 20 in
`tests/air-sd-mgba.c`, `scripts/prepare-scene-card.py` and
`scripts/record-scene-walk.py`) records the full menu walk
(regenerated on demand as media/dssmm-ezfair-menus.gif; the
committed copy was removed 2026-12-09 at owner request); see the
dated capture section in
`HANDOFF.md` for the method and the key-edge, settings-save and
presentation-tear pitfalls before extending the walk or any fixture
key sequence.
The SD browser cycles Off, Title and Box with SELECT and persists the choice
through AIR's existing settings writer. START+SELECT toggles the persisted
carousel presentation: SD uses neighboring scaled artwork with a centered
selected entry, and NOR shows adjacent catalog names. Legacy enabled settings
read the shared SD Title/Box key. The browser supports mirrored artwork and
DSSMM transparency. GBA files retain DSSMM and stock AIR game-code fallbacks.
START opens the Start screen from either browser; B returns. SELECT on
Start toggles the originating SD entry in Favorites. Help > SELECT also
opens Favorites, where START removes an entry and A opens it. AIR stores
up to ten paths in `/SYSTEM/FAVOURITE.TXT` using
staged replacement and backup recovery. Valid neighboring artwork animates
through the selected slot in SD and NOR Title/Box carousels. The Start screen
has DE-derived artwork and a last-played tile. Remaining DE menu parity work
includes the full runtime theme asset set, fuller Settings categories and boot
preferences, and shared third-party plugin execution/ABI coverage. AIR has no
physical cartridge qualification. NOR deletion validates the selected
catalog entry and allocated NOR/FAT extent before erase; keep this AIR
allocation logic separate from other card kernels. NOR format cancellation
preserves its catalog and allocation metadata.

The upstream Apache-2.0 license and component notices are in `LICENSE`,
`COPYING-GPL-2.0` and `CREDITS.md`. Preserve upstream notices and the required
origin/license/modification/date comment at the top of any externally sourced
file that is changed.

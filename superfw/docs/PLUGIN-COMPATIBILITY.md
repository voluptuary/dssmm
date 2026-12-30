# Emulator plugins

## Current return status (2026-12-30)

The recognized PogoShell and native PCE return paths are implemented and covered
by the production ARM return tests and stock-mGBA plugin preview in the full
verifier. The owner reported on 2026-12-20 that PCE, GG/SMS and PogoShell Exit
work on SuperChis Prime. This does not qualify SD/Lite hardware or arbitrary
plugins that depend on card-specific behavior. Older dated failure reports
below describe earlier builds.

## Build769 hardware follow-up and native PCE candidate

Owner reports GG/SMS operation working at746. At769 PCE games load, but Exit
restarts the emulated game. The report does not identify which backend ran.
The bundled native PCE path lacked the verified return adapter already used
by portable plugins. The candidate applies it only to recognized PCE cores,
scanning only emulator bytes and using the existing validated firmware snapshot
and return stub. MiGoomba and unknown reset patterns remain untouched.

The actual linked loader/FatFs replay checks the adapted core and exact game
append. `DSSMM_PLUGIN_SYSTEMS=pce-native bash scripts/test-plugin-preview-mgba.sh`
boots the native ROM/header layout and checks menu Exit reaches a marker in
stock mGBA. Firmware restoration is covered separately by the production ARM
return tests. These checks do not qualify physical PCE Exit/save timing.

SuperFW DSSMM can launch extension-named Pogoshell plugins from `SYSTEM/PLUG`.
For example, a `nes.gba` plugin handles `.nes` games, and `sms.mb` handles `.sms`
games. Copy your existing plugin files into that directory; keep their names.
Selection tries `.bin`, `.gba`, `.mb`, then `.mbz`, in that order. Extension
matching is case insensitive on the SD card. SuperFW's external named emulators
and bundled emulators remain fallbacks when no extension-named plugin exists.
A present but unreadable or invalid plugin reports an error rather than silently
launching a different emulator.

The four formats use the Pogoshell argument block and synthetic ROM directory:
`.bin`/`.gba` execute from cartridge SDRAM; `.mb` runs from internal GBA RAM;
`.mbz` uses the GBA BIOS LZ77 decompressor before RAM entry. The selected game
remains in cartridge SDRAM. RAM payloads must fit below the preserved argument
block, except `.mb` images which wrap-load through the EWRAM mirror by
design (FluBBa MB convention, cap twice EWRAM; restored 2026-12-09 after
the EZ lanes' 261,624-byte gate rejected the 310,044-byte PCEAdvance
`pce.mb`). Loading checks total space, complete reads, compressed-stream bounds and
aligned cartridge writes. No plugin binaries are redistributed by this change.
The old `SYSTEM/emulators` directory is migrated to `SYSTEM/PLUG` without
replacing existing files; resolve conflicting copies manually if startup reports
one. Native SuperFW filenames such as `pocketnes.gba` still work there.

This supports the portable launch format, not EZ-FLASH card registers or drivers.
A plugin with card-specific SD access, save handling or rumble may require an
adapted build. SuperFW continues its native SRAM save preparation; direct card
access and emulator-specific save/state behavior need hardware testing. The
MiGoomba built into the OMEGA-family kernels is not an external plugin file and
is not transferred by copying SYSTEM. SuperFW's bundled Game Boy emulator
remains its fallback.

## Implementation and validation

The portable ABI was compared with DSSMM/DS Style's existing EZ-FLASH loader;
this implementation retains SuperFW's SuperCard mapping and upstream emulator
support. Credit the Pogoshell/plugin authors, DS Style/DSSMM contributors and
SuperFW author David Guillen Fandos. No EZ-FLASH hardware driver was imported.

`bash scripts/test-pogo-plugins.sh` exercises the actual loader and resolver on
all three compile variants: lookup order, case, bounded argument names, layout,
short final transfers, missing files, short/error reads and close failures.
`python3 scripts/test-pogo-reset-arm.py` optionally uses Unicorn to execute the
production ARM reset stub with modeled BIOS clears/decompression, checking ROM
and RAM entry, preserved arguments, stack and WAITCNT at both RAM speeds. It is
not a physical-card or real-BIOS emulator qualification.

Recovery checks also validated all 20 `.mb`/`.mbz` files in the repository's
existing EZFODE plugin pack against the RAM bounds and complete compressed-stream
validator. This establishes format acceptance, not successful emulator gameplay.
No new hardware candidate or release is implied by these focused checks.

Game Gear (`.gg`) aliases the `sms` plugin key, so it uses the same emulator as
`.sms` while keeping its original filename, native GG mode flags and Game Gear
icon. See GAME-GEAR.md for icon credits and two-character save-name coverage.

## Build618 hardware follow-up

The owner reports NES, GB, GBC and NGPC plugins launch on Chis; GG freezes white,
SMS reaches a black screen with an accessible emulator menu, and PCE does not
load. These observations do not qualify gameplay or saves. PCEAdvance in the existing pack resets WAITCNT to `0x14` during startup
(SMSAdvance is no longer bundled; S8GBA is the built-in SEGA 8-bit core),
which is too fast for SuperCard cartridge SDRAM. The loader now recognizes the
complete ARM MOV/LDR/STRH sequence and its WAITCNT literal, replacing just the
MOV value with `0x4000` (default cartridge waits and prefetch). No SD plugin is
modified, and game bytes are never scanned or patched. This applies to recognized
uncompressed BIN/GBA/MB startup code; MBZ timing adaptation remains unsupported.

The owner also reports a crash on emulator Exit. These plugins' cart reset
routines do not provide a verified return to SuperFW, particularly a chain-loaded
copy. This remains a separate compatibility issue; the startup timing correction
does not claim to fix Exit. Power cycling remains the available return method.
Upstream SuperFW already documents a WAITCNT-patched bundled PCEAdvance in
`emu/README.md`; the timing correction follows that hardware requirement.

## 2026-11-21 candidate: exact Exit adaptation and compressed plugins

The above Build618 limits describe the older implementation. The new candidate
also expands validated MBZ streams into separate halfword-only cartridge scratch
before applying the same startup and Exit checks. It reserves SDRAM24..26MiB for
a snapshot of the running firmware and26MiB for a self-contained return stub.
This avoids the existing patch scanner's16..24MiB scratch and the portable
payload's14MiB bound. Boot captures installed or chain-loaded firmware without
writing flash. Exact PCEAdvance7.5 reset routines (and legacy SMSAdvance 2.5 user plugins) can return through
this snapshot; unrecognized reset code is not rewritten. RAM plugins also receive
a guarded ROM0 SoftReset trampoline. This does not promise arbitrary card-specific
plugins will work, nor does it add emulator-specific save-state support.

Validation uses production ARM boot/copy/reset code, full firmware restoration,
invalid-size and cartridge halfword-store guards. The actual linked optimized
loader/FatFs runs against a FAT16 sector fixture for SMS/GG/PCE, MBZ, BIN and GBA
payloads. Stock mGBA runs real SMS/GG/PCE binaries with synthetic homebrew ROMs and
checks their Exit menu reaches a test marker; production restoration is separately
covered by ARM replay. No commercial game, BIOS or extra plugin binary is added
to the repository. Scripts `test-pogo-boot-arm.py`, `test-pogo-return-arm.py`,
`test-native-plugins-arm.py` and `test-plugin-preview-mgba.sh` retain these checks.
Physical Chis Exit, the owner's PCE load error, saves and SD/Lite operation still
require hardware retesting; emulator success is not that qualification.

## 2026-12-07: oversize games launch the plugin without the appended copy

`pogo_layout` bounds the appended plugin+game payload to 14 MiB of
SDRAM, so selecting a larger game (for example a >14 MiB `.agv` for the
streaming gbavid plugin, whose files run to 2 GiB) used to fail the
launch with "Invalid plugin/game size." `load_pogo_plugin` now falls
back to `pogo_layout_plugin_only` for such files: only the plugin is
copied, and the ABI game size passed to the plugin is 0 while the
plugin/file name strings are preserved. Storage-capable plugins (such
as gbavid, which matches the named file in its SD browser and streams
it sector-by-sector) then work unchanged; plugins that rely on the
appended ROM simply see no game loaded instead of a loader error.
Fits within the payload's 14 MiB bound are unaffected. Verified in the
pogo.gba mGBA harness (15 MiB `.agv` streamed from SD after menu
selection; small appended files unchanged); physical testing pending.

## 2026-12-08: full selected path in the PogoShell arguments

When a plugin launches without an appended game (the oversize
fallback above), it previously had to search the card for the
selected file by name. `pogo_arguments` now appends the selected
file's full path as a third NUL-terminated string after the existing
plugin/file short-name strings in the 96-byte argument block at
0x0203FBF8 (bounded by the block; long paths truncate). The first
two strings and all table fields are byte-identical to before, so
existing plugins are unaffected; storage-capable plugins (gbavid)
open the passed path directly and skip any card scan. Covered by
`tests/pogo-plugin-test.c` (third-string assertion) and the
oversize plugin-only launch case.

## 2026-12-09: SuperFW PCE stays the original scptch native ROM

Two replacement bundles were tried and withdrawn after owner
hardware tests, so SuperFW PCE is unchanged from the upstream
layout: the bundled `PCEA` asset is the committed
`emu/pceadvance-v7.5-scptch.gba.bin` native ROM, launched by the
native emulator loader (`vfs:PCEA` + `pceadvance_header` wrapper
append), with the loader's WAITCNT timing correction and exact
reset-body Exit adaptation. (The EZ lanes instead bundle
upstream's `pce.gba` ROM as type 12; see their
`docs/plugins/PCEADVANCE.md`.)

Withdrawn experiments, for the record:

- FluBBa `pce.mb` (310,044-byte RAM image) via the Pogo loader
  at mode 1, with a Chis flash-slack chunk ahead of the fixed
  direct-save offset: white-screened/hung on DE and did not
  load on Chis. The `.mb` is a segmented cart-running image
  (RO at EWRAM, RW at IWRAM, self-copied by `boot.s`); the
  loaders' linear wrap-copy to EWRAM executes data instead of
  its entry code at file offset 0xC0.
- Upstream `pce.gba` via the Pogo loader was not completed on
  SuperFW: the owner directed reverting SuperFW to the original
  bundled plugin, which is confirmed working on Chis hardware.

Boot-path assets are never compressed (owner rule): Chis
firmware, patch database and FONTS_EXT pack stay raw; only
user-initiated bundled plugins are UPKR-compressed. An earlier
Build 1542 candidate that compressed Chis firmware+patches to
make flash room white-screened on hardware and was withdrawn.
The `--native-pce` ARM test (linked loader/FatFs, adapted core
+ exact game append) remains the SuperFW PCE verification.

## 2026-12-11: SuperFW PCE moves to the pogo.gba v7.7.3 ROM (portable)

Superseding the section above: the bundled `PCEA` asset is now
FluBBa's PCEAdvance v7.7.3 ROM from
`third_party/pceadvance` (sha256-pinned by
`scripts/build-pceadvance.sh`), launched through the portable
PogoShell loader like PocketNES/S8GBA. The scptch native ROM
and its `vfs:PCEA` header path are retired (the file-based
`pceadvance` EMU-folder entry remains for user builds).
v7.7.3 fixes the direct-load black video the EZ lanes shipped
in 8.5.0 (VDC DMA burst source offset + chrsettle frame-skip;
Bloody Wolf verified in stock mGBA: previous payload 100%
black, v7.7.3 title screen). The SFXD asset is now
UPKR-compressed (17,216 of 49,200 bytes) and unpacked once on
first play into the SDRAM hole at 0x08E20000. Bundling per
board after the 2026-12-11 roll: SD gains PCEA + S8GB (508,416
of 512 KiB); Lite gains S8GB only (486,400 of 496 KiB; PCEA
would exceed the cap by ~635 bytes); Chis keeps PCEA/S8GB/NGPG
and gains MP3G in the pre-directsave slack (see
`docs/plugins/GBAMP3.md`). The `--native-pce` ARM mode is
replaced by the portable `pce.gba` case in
`test-native-plugins-arm.py` (Exit hook asserted via the new
`reset_pce_pogo` adaptor pattern).

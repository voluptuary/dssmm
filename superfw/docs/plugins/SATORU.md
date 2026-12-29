# GB/GBC emulator

Development builds use Merkin's Mix Satoru v2.0 (`e2ca54eb`) from
[pogo.gba](https://github.com/voluptuary/pogo.gba), based on Excalica's Satoru.
The vendored source in `third_party/satoru` builds offline with
`VARIANT=supercard`, which selects SuperCard cartridge timing.

- Chis includes Satoru and the full existing player set. The boot copier
  joins the two pieces of the compressed `GCEM` plugin in SDRAM. The
  firmware, patch database and font resources are raw; the two fixed NOR
  payload offsets are preserved. The font pack uses the existing composed
  Hangul glyphs and keeps the Chis icon set.
- SD and Lite remain pinned to Satoru v1.20 from `third_party/satoru-v1.20`.
  The full v2.0 payload has no room beside the SD/Lite firmware. A full
  v2.0 `supercard` build can be installed as `/SYSTEM/PLUG/gb.gba` and
  `/SYSTEM/PLUG/gbc.gba` to override the built-in version.
- **L+R** opens the text menu. Tap **L** for fullscreen or **R** for native
  size. Back up existing `.esv` files before trying a new emulator version.

`test-native-plugins-arm.py --native-gbc` checks the `.gb` and `.gbc`
built-in handoff on all three boards. `test-satoru-mgba.sh` runs synthetic GB/GBC
cartridges through the SuperCard build in stock mGBA.

## Earlier built-in Satoru verification

The earlier MiGoomba documentation describes the published 8.4.2 release.

## Emulator checks

The 184,604-byte SuperCard-variant payload built for all three boards has
SHA-256 `f8634291844420ecc17c617d9e5a6eac4ba49e471d5e0e387a389b41f8741cdf`.
Both Acid2 ROMs from `c-sp/game-boy-test-roms` v7.0 run in mGBA 0.10.3
and pass text-menu and solo/chord input checks. The normal screenshots are
byte-for-byte identical to stock Satoru; stock Satoru differs from the
reference images by 952 CGB pixels and 822 DMG pixels.

All 16 synthetic Satoru save, quickload and menu tests passed with the L+R
chord. For every configured variant, synthetic MBC2 and MBC5 battery saves
created with the corresponding previously bundled MiGoomba v0.1 payload
loaded and persisted in Satoru with 64 KiB of emulated GBA SRAM. This covers
these fixtures; older save-state formats and physical persistence remain
unqualified.
The generic Satoru stack check measured a minimum 132 bytes above `.bss`.
The 916-case upstream comparison changed none of 52 screenshots and no
passing result. One already-failing AGE speed-switch test timed out instead.

## Board checks

The menu-polish candidate used devkitARM 16.1.0.
All three board verifiers checked the exact `GCEM` asset and the `.gb` and
`.gbc` ARM/FatFs handoffs.

| Board | Firmware bytes | Flash limit | Bytes free |
| --- | ---: | ---: | ---: |
| SD | 521,728 | 524,288 | 2,560 |
| Lite | 503,296 | 507,904 | 4,608 |
| Chis | 1,880,576 | 2,097,152 | 216,576 |

Lite's font stream now stores each CJK glyph as low-byte and high-byte planes
before UPKR; the bootloader restores the original columns in place. The linked
ARM replay compares the entire restored 735,576-byte pack with the original and
checks the halfword stores and guards. This raised Lite's headroom from 1,024
to 4,608 bytes without changing fonts, artwork or runtime consumers. Details
and rejected alternatives are in `docs/BOOT-RESOURCE-COMPRESSION.md`.

SD and Lite passed in the project verifier. Chis was then rebuilt for the
NOR-safe media layout; the shared preprocessed SD/Lite boot code was
unchanged. The Chis verifier checked both fixed NOR payload bytes and the
media copy boundary. All three linked board loaders assembled both Acid2
ROMs, and the resulting images passed the controls test in mGBA. The Lite
CGB image switched from 160×144 to 240×160 and back. No physical cartridge
tests were performed.

All SuperFW verifier stages passed across the initial SD/Lite run, the
corrected `make superfw BOARD=chis` build, and the verifier's post-build
visual, resource and host checks. The logs are in `build/satoru-validation/`
at the repository root.

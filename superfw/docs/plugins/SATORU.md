# Built-in GB/GBC emulator

Development builds use Merkin's Mix Satoru v1.13 from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba) (`main` at `d361a2e`,
based on Excalica's Satoru) with its `supercard` build configuration
(`SLOW_ROM_CART=1`). The GPL-licensed corresponding source is the vendored
tree in `third_party/satoru`. The build copies that tree and generates the
asset in `build/`; it does not use the network. (The former
`scripts/satoru-dssmm.patch` customisations are already merged in the
pogo.gba tree.)

- **L+R** opens the text menu. Use Up/Down to select, A to enter, and B to go back.
- Tap **L** for 240×160 fullscreen or **R** for the original 160×144 image.
  The change happens on release. A shoulder used with another button cannot
  also activate a single-button display shortcut.
- Satoru's L+Left display cycle, L+Start speed shortcut, and R+Select/R+Start
  quick save/load remain available.
- Main-menu entries are text rows; entries that open another menu end in `->`.
  The redundant first-level Palette entry is removed: the Display row reads
  `Palette: <name>->` and opens the same palette list. The emulator version
  line is centered on the bottom row.

Native GB/GBC launch still uses `GCEM`, the halfword-safe asset decoder,
and the existing game append and SRAM handling. External plugins retain their
precedence. Old emulator save-state compatibility is unverified.
On Chis, the bundled media directory follows the two fixed NOR payloads
(`0x190000` and `0x198000`), which retain their original offsets.

The linked ARM loader test verifies the complete packaged core and game at the
handoff. After building a board, assemble a GB/GBC ROM using the native loader
and exercise the resulting image with Satoru's libmGBA harness:

```sh
python3 scripts/test-native-plugins-arm.py --native-gbc \
    --game-rom /path/to/cgb-acid2.gbc --output-rom build/cgb-acid2.gba
python3 scripts/test-satoru-controls.py /path/to/Satoru/tools/gbtest \
    build/cgb-acid2.gba build/satoru.elf
```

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

# Built-in GB/GBC emulator

Development builds use Merkin's Mix Satoru v1.13 from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba) (`main` at `d361a2e`,
based on Excalica's Satoru) with its `ezflash` build configuration. The
GPL-licensed corresponding source is the vendored tree in
`third_party/satoru`. The kernel build copies that tree and builds the core
with devkitARM; it does not use the network. Generated core images stay in
the build directory. (The former `scripts/satoru-dssmm.patch` customisations
are already merged in the pogo.gba tree.)

- **L+R** or **Select+L** opens the text menu. Use Up/Down to select, A to enter, and B to go back.
- Tap **L** for 240×160 fullscreen or **R** for the original 160×144 image.
  Single-shoulder shortcuts fire on release only when that shoulder was pressed
  alone; a combo cannot also trigger them. **L+Left** cycles Normal, Fullscreen,
  4:3 and 10:9 display modes. L+Start speed and R+Select/R+Start quick
  save/load shortcuts remain available.
- Main-menu entries are text rows; entries that open another menu end in `->`.
  The redundant first-level Palette entry is removed: the Display row reads
  `Palette: <name>->` and opens the same palette list. The emulator version
  line is centered on the bottom row.

The kernel decodes the built-in core into the first PSRAM window using the
halfword-writing BIOS routine and appends the game at the exact decoded size.
The existing `.esv` path, save preparation, and stock-size firmware-free seal
are unchanged. Old emulator save-state compatibility is unverified.

## Software verification

`make verify-ezfblue` passed after the v1.13 refresh and checked the firmware-free
seal. The linked core is 184,912 bytes (SHA-256
`d0c3fe4f4e321a8c9ef2998192ce806f71e2b4ff2d55a7ce60c3a1846bc3e135`).
The verifier checks the compressed payload and loader bounds; the native
mGBA fixture exercises the real kernel launch path through plugin handoff.

No physical cartridge qualification was performed. The earlier MiGoomba
documentation describes the published 8.4.2 release.

### Historical prior-core loader and Acid2 results

The prior-core verifier decoded the exact 135,444-byte linked payload
(SHA-256 `516483415646e2036c1d14e551e7bbcba80ce1fb6fad634c3aa75589cd9c24a1`)
and checked both loader cases and invalid sizes. The linked ARM loader
assembled both Acid2 ROMs from `c-sp/game-boy-test-roms` v7.0 byte-for-byte at
the PSRAM handoff with mocked I/O, BIOS and DMA. The images ran in mGBA 0.10.3
and passed menu and solo/chord tests. Normal-size screenshots matched stock
Satoru; stock differed by 952 CGB pixels and 822 DMG pixels. This is historical
software evidence, not v1.13 gameplay qualification.

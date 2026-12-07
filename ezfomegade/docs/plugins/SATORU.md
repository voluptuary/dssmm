# Built-in GB/GBC emulator

Development builds use Merkin's Mix Satoru v0.99-rc3 from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba) (`main`,
based on Excalica's Satoru) with its `ezflash` build
configuration. The GPL-licensed corresponding source is the vendored tree in
`third_party/satoru`. The kernel build copies that tree and builds the core
with devkitARM; it does not use the network. Generated core images stay in
the build directory. (The former `scripts/satoru-dssmm.patch` customisations
are already merged in the pogo.gba tree.)

- **L+R** opens the text menu. Use Up/Down to select, A to enter, and B to go back.
- Tap **L** for 240×160 fullscreen or **R** for the original 160×144 image.
  The change happens on release. A shoulder used with another button cannot
  also activate a single-button display shortcut.
- Satoru's L+Left display cycle, L+Start speed shortcut, and R+Select/R+Start
  quick save/load remain available.
- Main-menu entries are text rows; entries that open another menu end in `->`.

The kernel decodes the built-in core into the first PSRAM window using the
halfword-writing BIOS routine and appends the game at the exact decoded size.
The existing `.esv` path and save preparation are unchanged. Old emulator
save-state compatibility is unverified.

## Software verification

`make verify-ezfomegade` passed. The verifier decoded the exact 167,972-byte
linked payload and checked both loader cases (including built-in
PocketNES case 8) and invalid sizes. Payload
SHA-256: `7cfdefce5ad59095e5f71470ab3619fb37b23240ee6969dd3ff42e3f962e577d`.
Both Acid2 ROMs were also run appended to the new payload in mGBA: DMG
matched the verified Satoru palette signature (black/cream/orange/purple)
and CGB matched the reference palette structure.

The linked ARM loader assembled both Acid2 ROMs from `c-sp/game-boy-test-roms`
v7.0 byte-for-byte at the PSRAM handoff with mocked I/O, BIOS and DMA. The
assembled images ran in mGBA 0.10.3 and passed menu and solo/chord tests.
The CGB screenshot measured 160×144, then 240×160 after L, then 160×144 after R.
Normal-size screenshots matched stock Satoru byte-for-byte. Stock Satoru differs
from the reference images by 952 CGB pixels and 822 DMG pixels. No physical
cartridge qualification was performed. The earlier MiGoomba documentation
describes the published 8.4.2 release.

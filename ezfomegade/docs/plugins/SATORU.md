# Built-in GB/GBC emulator

Development builds use Merkin's Mix Satoru v1.13 from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba) (`main` at `d361a2e`,
based on Excalica's Satoru) with its `ezflash` build
configuration. The GPL-licensed corresponding source is the vendored tree in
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

The kernel decodes the built-in core into the first PSRAM window using the
halfword-writing BIOS routine and appends the game at the exact decoded size.
The existing `.esv` path and save preparation are unchanged. Old emulator
save-state compatibility is unverified.

## Software verification

`make verify-ezfomegade` passed after the v1.13 refresh. The linked core is
184,912 bytes (SHA-256
`d0c3fe4f4e321a8c9ef2998192ce806f71e2b4ff2d55a7ce60c3a1846bc3e135`).
The verifier checks the compressed payload and loader bounds; the native
mGBA fixture exercises the real kernel launch path through plugin handoff.

No physical cartridge qualification was performed. The earlier MiGoomba
documentation describes the published 8.4.2 release.

### Historical v0.99-rc3 loader and Acid2 results

The earlier verifier decoded the exact 167,972-byte linked payload
(SHA-256 `7cfdefce5ad59095e5f71470ab3619fb37b23240ee6969dd3ff42e3f962e577d`)
and checked both loader cases, including built-in PocketNES case 8, and invalid
sizes. Both Acid2 ROMs were run appended to that payload in mGBA: DMG matched
the verified Satoru palette signature (black/cream/orange/purple), and CGB
matched the reference palette structure. The linked ARM loader assembled both
ROMs from `c-sp/game-boy-test-roms` v7.0 byte-for-byte at the PSRAM handoff
with mocked I/O, BIOS and DMA. The images ran in mGBA 0.10.3 and passed menu
and solo/chord tests. This is historical software evidence, not v1.13 gameplay
qualification.

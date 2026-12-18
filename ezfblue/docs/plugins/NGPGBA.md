# Built-in NGPGBA player (.ngp/.ngc)

Development builds embed FluBBa's NGPGBA v0.6.6 NeoGeo
Pocket/Color emulator from the vendored source in
`third_party/ngpgba` (voluptuary/pogo.gba, pinned in
`third_party/ngpgba/UPSTREAM.md`) as a built-in payload,
like Satoru, PocketNES, the image viewer, GBAvid, the
Atari 2600 player and PCEAdvance. `scripts/build-ngpgba.sh`
builds it with devkitARM in a temporary copy from the pinned
v0.6.6 source. Generated plugin images stay in the build directory.

- `.ngp` and `.ngc` files are typed as built-in plugin
  type 14 by `Check_file_type()` with no `/SYSTEM/PLUG`
  lookup. The existing `gImage_icon_NG` system icon is used.
  Type 14 hands off with bootmode 3 (ROM entry) like the
  other built-in players. NGPGBA boots most titles without
  the stock BIOS (its minimal BIOS/HLE handling is upstream
  behavior); the plugin loads and menus regardless.
- SuperFW already bundles NGPGBA on Chis; this change adds
  the same plugin to the EZ lanes from the shared vendored
  source.

## Software verification

- `make verify-ezfblue` passes and includes
  `tests/test-ngpgba-payload.py`: exact linked payload
  after LZ77 decode, type-14 loader bounds and the
  `.ngp`/`.ngc` mapping. Payload SHA-256:
  `a4414fc07bdd0409b048127a97c8beec9211836b78e1ea69282ec10e7d593c34`.
- `scripts/test-native-launch-mgba.sh` includes an
  `ngpgba-plugin` case (`.ngp` staged with no `PLUG/ngp.*`
  present): the real menu resolves the file as the built-in
  and reaches the bootmode-3 handoff in stock SDL mGBA under
  Xvfb, no BIOS. The fixture stops at the page handoff like
  the other launch cases; plugin-internal menu/exit behavior
  is upstream-tested code behind the same PogoShell ABI.
- Kernel image at the 2026-12-18 plugin roll: 1,978,216-byte compact
  payload (sealed stock-size image 2,124,252 bytes). No physical-cartridge
  qualification was performed for this build.

# Built-in NGPGBA player (.ngp/.ngc)

Development builds embed FluBBa's NGPGBA v0.6.4 NeoGeo
Pocket/Color emulator from the vendored source in
`third_party/ngpgba` (voluptuary/pogo.gba, pinned in
`third_party/ngpgba/UPSTREAM.md`) as a built-in payload,
like Satoru, PocketNES, the image viewer, GBAviad, the
Atari 2600 player and PCEAdvance. `scripts/build-ngpgba.sh`
builds it with devkitARM in a temporary copy (123,292-byte
ROM). Generated plugin images
stay in the build directory.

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

- `make verify-ezfomegade` passes and includes
  `tests/test-ngpgba-payload.py`: exact linked 123,292-byte
  payload after LZ77 decode, type-14 loader bounds and the
  `.ngp`/`.ngc` mapping. Payload SHA-256:
  `1cc8f00f53c3f3fdf7c0743415c74ab929b42182e89f40aef4f93989909275c7`.
- `scripts/test-native-launch-mgba.sh` includes an
  `ngpgba-plugin` case (`.ngp` staged with no `PLUG/ngp.*`
  present): the real menu resolves the file as the built-in
  and reaches the bootmode-3 handoff in stock SDL mGBA under
  Xvfb, no BIOS. The fixture stops at the page handoff like
  the other launch cases; plugin-internal menu/exit behavior
  is upstream-tested code behind the same PogoShell ABI.
- Kernel image after this change: 1,983,088 bytes, 114,064
  bytes below the 2 MiB limit. No physical-cartridge
  qualification was performed for this build.

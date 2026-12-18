# Built-in S8GBA player (.sms/.gg/.sg/.sc/.col)

Development builds embed FluBBa's S8GBA v1.1.13 SEGA 8-bit
emulator (SG-1000/SC-3000/Mark III/Master System/Game Gear/
Othello Multivision/ColecoVision) from the vendored source
in `third_party/s8gba` (voluptuary/pogo.gba commit `9cc8eee`;
see `third_party/s8gba/UPSTREAM.md`) as a built-in payload,
like Satoru, PocketNES, the image viewer, GBAvid, the Atari
2600 player and PCEAdvance. `scripts/build-s8gba.sh` builds
it with devkitARM in a temporary copy (built from the pinned v1.1.13 source) and `patch-crt0.py` preserves the
PogoShell ABI block. Generated plugin images stay in the
build directory.

- `.sms`, `.gg`, `.sg`, `.sc` and `.col` files are typed as
  built-in plugin type 13 by `Check_file_type()` with no
  `/SYSTEM/PLUG` lookup. Existing system icons are used
  (SMS/GG/SG/SC-3000/CV). Type 13 hands off with bootmode 3
  (ROM entry) like the other built-in players. The plugin
  derives its emulated system from the ROM filename
  (`.gg` Game Gear, `.sg` SG-1000, `.sc` SC-3000,
  `.col` ColecoVision, otherwise Master System), matching
  upstream's builder convention. Some systems need
  user-supplied BIOS files to boot games; the plugin loads
  and menus without them.
- SuperFW keeps its bundled SMSAdvance on Chis; S8GBA is not
  added there (duplicate SMS/GG coverage would not fit the
  board caps).

## Software verification

- `make verify-ezfblue` passes and includes
  `tests/test-s8gba-payload.py`: exact linked payload
  after LZ77 decode, type-13 loader bounds and the
  extension mapping.
- `scripts/test-native-launch-mgba.sh` includes an
  `s8gba-plugin` case (`.sms` staged with no `PLUG/sms.*`
  present): the real menu resolves the file as the built-in
  and reaches the bootmode-3 handoff in stock SDL mGBA under
  Xvfb, no BIOS. The fixture stops at the page handoff like
  the other launch cases; plugin-internal menu/exit behavior
  is upstream-tested code behind the same PogoShell ABI.
- Kernel image at the 2026-12-18 plugin roll: 1,978,464-byte compact
  payload (sealed stock-size image 2,124,252 bytes). No physical-cartridge
  qualification was performed for this build.

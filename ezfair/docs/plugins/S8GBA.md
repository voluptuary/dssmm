# Built-in S8GBA player (.sms/.gg/.sg/.sc/.col)

Development builds embed FluBBa's S8GBA v1.1.9 SEGA 8-bit
emulator (SG-1000/SC-3000/Mark III/Master System/Game Gear/
Othello Multivision/ColecoVision) from the vendored source
in `third_party/s8gba` (voluptuary/pogo.gba branch `sdt-opt`;
see `third_party/s8gba/UPSTREAM.md`) as a built-in payload,
like Satoru, PocketNES, the image viewer and the Atari 2600
player. `scripts/build-s8gba.sh` builds it with devkitARM
in a temporary copy (90,880-byte ROM, 54,044-byte LZ77
payload); `patch-crt0.py` preserves the PogoShell ABI block.
Generated plugin images stay in the build directory.

- `.sms`, `.gg`, `.sg`, `.sc` and `.col` files are typed as
  built-in plugin type 12 by `Check_file_type()`. AIR probes
  `/SYSTEM/PLUG` first, so a user-supplied `PLUG/<ext>.*`
  still wins over the built-in. The built-in loads through
  `Air_LoadBuiltinPlugin2NOR` (LZ77-streamed into a NOR
  catalog entry with the PogoShell argument block), like
  PocketNES. The plugin derives its emulated system from
  the ROM filename (`.gg` Game Gear, `.sg` SG-1000,
  `.sc` SC-3000, `.col` ColecoVision, otherwise Master
  System), matching upstream's builder convention. Some
  systems need user-supplied BIOS files to boot games; the
  plugin loads and menus without them. Existing system
  icons are used (SMS/GG/SG/SC-3000/CV).
- NGPGBA is not embedded on AIR: with PCE/GBAvid/S8GBA added
  the kernel is 1,004,168 bytes, and NGPGBA's ~71 KiB LZ
  payload would cross the 1 MiB asset boundary the packager
  requires. It remains available as a user `PLUG/ngp.*`
  plugin; SuperFW bundles it on Chis.

## Software verification

- `make verify-ezfair` passes.
- `scripts/test-air-sd-mgba.sh` includes an `s8gba-test`
  case (scenario 30, `.sms` staged with no `PLUG/sms.*`
  present): the real SD menu resolves the file as the
  built-in and the PogoShell argument block is verified in
  the mGBA fixture.
- Kernel image after this change: 1,004,168 bytes, 44,408
  bytes below the 1 MiB AIR asset boundary. No physical
  cartridge qualification was performed for this build
  (AIR hardware is unavailable to the owner).

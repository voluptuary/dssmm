# Built-in GBAvid player (.agv)

Development builds embed the GBAvid video player (FluBBa,
from the vendored source in `third_party/gbavid`, pinned in
`third_party/gbavid/UPSTREAM.md`) as a built-in payload,
like Satoru, PocketNES, the image viewer and the Atari 2600
player. `scripts/build-gbavid.sh` builds it with devkitARM
in a temporary copy; the Makefile LZ-compresses the result
(`gbalzss --vram e`). Generated plugin images stay in the
build directory.

- `.agv` files are typed as built-in plugin type 11 by
  `Check_file_type()`. AIR probes `/SYSTEM/PLUG` first, so a
  user-supplied `PLUG/agv.*` still wins over the built-in.
  The built-in loads through `Air_LoadBuiltinPlugin2NOR`
  (LZ77-streamed into a NOR catalog entry with the PogoShell
  argument block), like PocketNES. The video player keeps no
  save state: `Process_savefile` skips type 11 like the
  image viewer (type 8).
- The `icon_video` system icon is used for `.agv` files.

## Software verification

- `make verify-ezfair` passes.
- `scripts/test-air-sd-mgba.sh` includes a `gbavid-test`
  case (scenario 29, `.agv` staged with no `PLUG/agv.*`
  present): the real SD menu resolves the file as the
  built-in and the PogoShell argument block is verified in
  the mGBA fixture.
- Kernel image after this change: 1,004,168 bytes, 44,408
  bytes below the 1 MiB AIR asset boundary. No physical
  cartridge qualification was performed for this build
  (AIR hardware is unavailable to the owner).

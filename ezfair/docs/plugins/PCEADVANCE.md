# Built-in PCEAdvance player (.pce)

Development builds embed FluBBa's PCEAdvance v7.7.3 PC Engine /
TurboGrafx-16 emulator in ROM form (`pce.gba`, 53,784 bytes)
from the vendored binary in `third_party/pceadvance`
(voluptuary/pogo.gba `main` at `5c60e7c`; see
`third_party/pceadvance/UPSTREAM.md`) as a built-in payload,
like Satoru, PocketNES, the image viewer and the Atari 2600
player. `scripts/build-pceadvance.sh` verifies the vendored
file's sha256 and stages it as the payload input; the Makefile
LZ-compresses it (`gbalzss --vram e`) like the other built-ins.
Generated plugin images stay in the build directory.

- `.pce` files are typed as built-in plugin type 10 by
  `Check_file_type()`. AIR probes `/SYSTEM/PLUG` first, so a
  user-supplied `PLUG/pce.*` still wins over the built-in.
  The built-in loads through `Air_LoadBuiltinPlugin2NOR`
  (LZ77-streamed into a NOR catalog entry with the PogoShell
  argument block), like PocketNES. The ROM payload's `boot.s`
  self-copies RO/RW to RAM, so it runs from the cartridge
  window. (The upstream `pce.mb` RAM image is not bundled:
  it is a segmented cart-running image whose entry does not
  survive linear wrap-copy; see
  `third_party/pceadvance/UPSTREAM.md`.)
- SuperFW keeps its original bundled PCEAdvance (the scptch
  ROM on the native loader path); this lane uses the same
  upstream ROM payload as the other EZ lanes.

## Software verification

- `make verify-ezfair` passes.
- `scripts/test-air-sd-mgba.sh` includes a `pce-test` case
  (scenario 28, `.pce` staged with no `PLUG/pce.*` present):
  the real SD menu resolves the file as the built-in and the
  PogoShell argument block is verified in the mGBA fixture.
- Kernel image after the 2026-12-11 plugin roll (PCEAdvance
  v7.7.3, Image v1.0.3, Satoru v1.02, GBAmp3 built-in):
  1,017,304 bytes, 31,272 bytes below the 1 MiB AIR asset
  boundary. v7.7.3 fixes the 8.5.0 direct-load black video
  (Bloody Wolf, Bomberman '93): VDC DMA burst source offset +
  chrsettle frame-skip in the previous payload. Bloody Wolf
  verified in stock mGBA (previous payload 100% black, v7.7.3
  title screen); WAITCNT timing is hardware-only evidence.
  No physical cartridge qualification was performed for this
  build (AIR hardware is unavailable to the owner). No physical
  cartridge qualification was performed for this build
  (AIR hardware is unavailable to the owner).

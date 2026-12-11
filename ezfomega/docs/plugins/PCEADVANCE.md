# Built-in PCEAdvance player (.pce)

Development builds embed FluBBa's PCEAdvance v7.7.3 PC Engine /
TurboGrafx-16 emulator in ROM form (`pce.gba`, 53,784 bytes)
from the vendored binary in `third_party/pceadvance`
(voluptuary/pogo.gba `main` at `5c60e7c`; see
`third_party/pceadvance/UPSTREAM.md`) as a built-in payload, like
Satoru, PocketNES, the image viewer, GBAviad and the Atari 2600
player. There is no reproducible source build in the devcontainer
yet (the upstream build needs the original ARM SDT compiler), so
`scripts/build-pceadvance.sh` verifies the vendored file's sha256
and stages it as the payload input. Generated plugin images stay
in the build directory.

- `.pce` files are typed as built-in plugin type 12 by
  `Check_file_type()` with no `/SYSTEM/PLUG` lookup. The existing
  `gImage_icon_PCE` system icon is used. Type 12 hands off with
  bootmode 3 (ROM entry): the payload decompresses to PSRAM and
  executes from the cartridge window, where its `boot.s`
  self-copies RO to EWRAM and RW to IWRAM and continues from the
  copies. (The upstream `pce.mb` RAM image was tried first and
  white-screened/hung on hardware: it is a segmented
  cart-running image whose entry does not survive the loaders'
  linear wrap-copy to EWRAM. User `PLUG/*.mb` files still use the
  wrap-load bootmode 2; see MB-PLUGINS.md.)
- SuperFW previously kept its scptch PCEAdvance build on the
  native loader path; it now bundles this same v7.7.3 binary
  through the portable PogoShell loader (see the SuperFW lane
  notes). This build's exit helper writes the EZ-FLASH page
  registers before SoftReset on EZ lanes. v7.7.3 fixes the
  8.5.0 direct-load black video (Bloody Wolf, Bomberman '93):
  the VDC DMA burst source offset and the chrsettle frame-skip
  that left uploads unrendered until menu Restart.

## Software verification

- `make verify-ezfomega` passes and includes
  `tests/test-pceadvance-payload.py`: exact linked 53,784-byte
  payload after LZ77 decode, type-12 loader bounds and the `.pce`
  mapping. Bloody Wolf (USA) regression captured in stock mGBA
  with the PogoShell ABI preview harness: the previous payload
  renders 100% black; v7.7.3 renders the title screen. WAITCNT
  timing is hardware-only evidence; owner hardware retest of
  the built-in on 8.5.0 is still requested.
- `scripts/test-native-launch-mgba.sh` includes a `pce-plugin`
  case (`.pce` staged with no `PLUG/pce.*` present): the real menu
  resolves the file as the built-in and reaches the bootmode-3
  handoff in stock SDL mGBA 0.10.1 under Xvfb, no BIOS. The
  fixture stops at the page handoff like the other launch cases.
- Kernel image after the 2026-12-11 plugin roll (PCEAdvance
  v7.7.3, Image v1.0.3, Satoru v1.02, GBAmp3 built-in): 2,044,840
  bytes, 52,312 bytes below the 2 MiB limit. No
  physical-cartridge qualification was performed for this build.

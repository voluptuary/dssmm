# Built-in PCEAdvance player (.pce)

Development builds embed FluBBa's PCEAdvance v7.7.4 PC Engine /
TurboGrafx-16 emulator in ROM form (`pce.gba`, 53,816 bytes) from the
vendored binary in `third_party/pceadvance` (source pin `905b249`; see
`third_party/pceadvance/UPSTREAM.md`). v7.7.4 retains the v7.7.3
direct-load video fix and clamps configuration fields loaded from SRAM.
There is no reproducible source build in the devcontainer
yet (the upstream build needs the original ARM SDT compiler), so
`scripts/build-pceadvance.sh` verifies the vendored file's SHA-256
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
  native loader path; it now bundles this same v7.7.4 binary
  through the portable PogoShell loader (see the SuperFW lane
  notes). This build's exit helper writes the EZ-FLASH page
  registers before SoftReset on EZ lanes.

## Software verification

- `make verify-ezfomegade` passes and includes
  `tests/test-pceadvance-payload.py`: exact linked 53,816-byte
  payload after LZ77 decode, type-12 loader bounds and the `.pce`
  mapping.
- Bloody Wolf (USA) regression captured in stock mGBA with the
  PogoShell ABI preview harness: the previous payload renders a
  100% black frame; v7.7.3 renders the title screen. WAITCNT
  timing is hardware-only evidence (see UPSTREAM.md); owner
  hardware retest of the built-in on DE 8.5.0 is still requested.
- `scripts/test-native-launch-mgba.sh` includes a `pce-plugin`
  case (`.pce` staged with no `PLUG/pce.*` present): the real menu
  resolves the file as the built-in and reaches the bootmode-3
  handoff in stock SDL mGBA 0.10.1 under Xvfb, no BIOS. The
  fixture stops at the page handoff like the other launch cases.
- Kernel image after the 2026-12-11 plugin roll (PCEAdvance v7.7.3,
  Image v1.0.3, Satoru v1.02, GBAmp3 built-in): 2,050,104 bytes,
  47,048 bytes below the 2 MiB limit. No physical-cartridge
  qualification was performed for this build.

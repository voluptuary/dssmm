# PCEAdvance plugin binary (vendored)

Current payload: FluBBa's PCEAdvance v7.7.4 (Merkin's Mix) PC Engine /
TurboGrafx-16 emulator, `pce.gba`, from the
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba) source pin
`905b249e858f2f7df347b7cb6e4ce1827100eb85` (2026-12-17). v7.7.4 clamps
configuration fields loaded from SRAM. Upstream reports two identical clean
rebuilds and a smoke-run of the release artifact. The checked-in payload is
53,816 bytes with SHA-256
`8ba9407e58b193ae39e7893d14a18ffc58e623ba352d3dea49be8b34364a372d`.
The original source terms and current third-party notices are retained in
`LICENSES/`; `LICENSES/SOURCE_INDEX.md` records this payload-only import.

The preceding v7.7.3 checkpoint fixed the direct-load black video reported
on DSSMM 8.5.0 EZ-FLASH lanes (Bloody Wolf, Bomberman '93): it corrected the
VDC DMA burst source offset, disabled the broken `chrsettle` frame-skip and
restored palette refreshes. Its boot WAITCNT store `0x40c0` was
hardware-verified by the owner on SuperFW/DSSMM 8.5.0 and EZ-Flash/DSSMM
8.4.3 (mGBA ignores WAITCNT, so that part is hardware evidence only). Those
fixes remain in v7.7.4, which has not been retested on hardware.

- `pce.gba` — 53,816 bytes, SHA-256
  `8ba9407e58b193ae39e7893d14a18ffc58e623ba352d3dea49be8b34364a372d`.
  This is the verbatim upstream SDT build (see `ADAPTATION.md`
  in this directory for the upstream build history and hardware
  notes). Its `boot.s` detects cart vs RAM execution and copies
  RO to EWRAM / RW to IWRAM itself, so the loaders run it from
  the cartridge window like other ROM plugins (bootmode 3 / ROM
  entry) instead of wrap-loading a RAM image.
- `README.md`, `ADAPTATION.md` — upstream adaptation/build notes,
  retained with the repository's LF line endings.
- `LICENSES/` — license, source index and third-party notices from
  the v7.7.3 release zip. The retained FluBBa terms (free to use with
  credit to FluBBa and Loopy (PocketNES base)) also cover the v7.7.4
  payload; no license change was made in this refresh.
- `src/SOURCE.TXT` — FluBBa's terms as previously vendored. Credits
  are retained in each lane's `docs/plugins/PCEADVANCE.md`.

History: the lanes briefly bundled the upstream `pce.mb` RAM
image (310,044 bytes) instead. On hardware it white-screened
and hung on DE (and would not load on SuperFW): the `.mb` is a
segmented cart-running image (RO linked at EWRAM, RW at IWRAM,
self-copied by `boot.s`), so the loaders' linear wrap-copy to
EWRAM + jump-to-base executes data, not the entry code at file
offset 0xC0. The `.gba` build above is the form its `boot.s`
expects and the form upstream owner-verified on GB Micro and
SuperChis. (User-supplied `PLUG/*.mb` files still use the
wrap-load path on the EZ lanes; see `MB-PLUGINS.md`.)

There is no reproducible source build in the DSSMM devcontainer
yet (the upstream build needs the original ARM SDT 2.51
compiler); the lanes therefore vendor this checked-in binary and
`scripts/build-pceadvance.sh` verifies its sha256 and copies it
into the build as the payload input.

DSSMM does not modify `pce.gba`.

# PCEAdvance plugin binary (vendored)

`pce.gba` is FluBBa's PCEAdvance v7.5 PC Engine/TurboGrafx-16
emulator for GBA in ROM (`.gba`) form, taken from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
`main` at commit `5c60e7cf114114bdf7dcbd5d170ca62f6d136f66`
(2026-12-09), directory `pceadvance/`:

- `pce.gba` — 47,836 bytes, sha256
  `3f7557f3cabd55274550a183ea564b4df982b3162a2196306c0e2a20aa59f58c`.
  This is the verbatim upstream SDT build (see `ADAPTATION.md`
  in this directory for the upstream build history and hardware
  notes). Its `boot.s` detects cart vs RAM execution and copies
  RO to EWRAM / RW to IWRAM itself, so the loaders run it from
  the cartridge window like other ROM plugins (bootmode 3 / ROM
  entry) instead of wrap-loading a RAM image.
- `README.md`, `ADAPTATION.md` — upstream adaptation/build notes,
  retained as imported (CRLF line endings normalized to LF).
- `src/SOURCE.TXT` — FluBBa's terms: free to use with credit to
  FluBBa and Loopy (PocketNES base). No separate license file
  exists in the restored upstream tree (see the upstream
  `THIRD_PARTY_NOTICES.md` PCEAdvance entry). Credits are retained
  in each lane's `docs/plugins/PCEADVANCE.md`.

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

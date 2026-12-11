# PCEAdvance plugin binary (vendored)

`pce.gba` is FluBBa's PCEAdvance v7.7.3 (Merkin's Mix) PC
Engine/TurboGrafx-16 emulator for GBA in ROM (`.gba`) form, taken
from the [voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
`pceadvance-v7.7.3` release asset `pceadvance-v7.7.3.zip`
(zip sha256 `da4e4309633379dfdace73d6583def463c6aced02c70065f7fc58e25b2517567`,
tag commit `c51927db589ffbd8fc883e22ee9f4e45cbfb26ad`), imported
2026-12-11. v7.7.3 fixes the direct-load black video reported on
the DSSMM 8.5.0 EZ-FLASH lanes (Bloody Wolf, Bomberman '93):
the VDC DMA burst source offset doubled its source pointer
conversion (`lsr#16` on the `src<<17` representation), so tile
uploads via burst DMA landed at twice the intended source; the
chrsettle frame-skip then stopped rendering after three frames
without a covered VRAM/scroll write, and the broken paldirty
gate suppressed palette refreshes. Menu Restart masked both
by forcing the skipped render. The boot WAITCNT store is now
`0x40c0` (owner hardware-verified on SuperFW/DSSMM 8.5.0 and
EZ-Flash/DSSMM 8.4.3; mGBA ignores WAITCNT, so this part is
hardware evidence only). SuperFW now bundles this same binary
through its portable PogoShell loader, replacing its scptch
PCEAdvance build. The previous binary was the in-place v7.7.2
replacement `d02ee10d…` (exit-sequence fixes from `ea5ff50` +
`1ba9b30`, merged `ca2805a`), which carried the video bugs
above; `LICENSES/` files are refreshed from the v7.7.3 zip.

- `pce.gba` — 53,784 bytes, sha256
  `a4aa5f4efa69bef246537414be9799eb5f2c4f4f90f8439ea0cc17d4de179740`.
  This is the verbatim upstream SDT build (see `ADAPTATION.md`
  in this directory for the upstream build history and hardware
  notes). Its `boot.s` detects cart vs RAM execution and copies
  RO to EWRAM / RW to IWRAM itself, so the loaders run it from
  the cartridge window like other ROM plugins (bootmode 3 / ROM
  entry) instead of wrap-loading a RAM image.
- `README.md`, `ADAPTATION.md` — upstream adaptation/build notes,
  retained as imported (CRLF line endings normalized to LF).
- `LICENSES/` — license, source index and third-party notices from
  the v7.7.3 release zip (FluBBa's terms: free to use with credit to
  FluBBa and Loopy (PocketNES base)).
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

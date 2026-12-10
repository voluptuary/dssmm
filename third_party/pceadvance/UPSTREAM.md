# PCEAdvance plugin binary (vendored)

`pce.gba` is FluBBa's PCEAdvance v7.7.2 (Merkin's Mix) PC
Engine/TurboGrafx-16 emulator for GBA in ROM (`.gba`) form, taken
from the [voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
`pceadvance-v7.7.2` release asset `pceadvance-v7.7.2.zip`.
The asset was replaced in place under the same tag on 2026-12-10
(zip sha256 `9ed8b4f2856d9e71e81f60a49add9a6bbae6d114de0119e514feede6c5ddfa9d`;
pogo.gba commits `ea5ff50` + `1ba9b30`, merged `ca2805a`, published
`6f61da4`) with the visoly exit-sequence fixes: PocketNES's full
EZ/SC/Visoly reset sequence in `doReset`, the `lr` save/restore in
`init_flashcart`, the `get_word` RLE run decrement, multiboot
removal, and About-page centering; owner hardware-confirmed as
candidate `pce-d02ee10d.gba` before publish. This supersedes the
original v7.7.2 zip (sha256
`18f68751058d11bd3e80d30c11f39ae34543a851a8b70555e7ae4a25daf54980`,
tag commit `773f045396d3711778103282498a429c0ead778b`, pce.gba
56,212 bytes `348c11e2…`), whose exit re-entered the plugin instead
of returning to DSSMM kernels. Its `LICENSES/` files are vendored
alongside the binary. v7.7.2 fixes the upstream hardware timer
reload bug and the in-game-menu exit crash of v7.5, which corrupted
kernel RAM state on EZ lanes after returning to the menu.
SuperFW does **not** use this binary (it keeps its scptch
PCEAdvance); only the EZ-FLASH lanes vendor it.

- `pce.gba` — 53,796 bytes, sha256
  `d02ee10de887064db34108b291e70d944cc7348484b5b85d526062c360ecb606`.
  This is the verbatim upstream SDT build (see `ADAPTATION.md`
  in this directory for the upstream build history and hardware
  notes). Its `boot.s` detects cart vs RAM execution and copies
  RO to EWRAM / RW to IWRAM itself, so the loaders run it from
  the cartridge window like other ROM plugins (bootmode 3 / ROM
  entry) instead of wrap-loading a RAM image.
- `README.md`, `ADAPTATION.md` — upstream adaptation/build notes,
  retained as imported (CRLF line endings normalized to LF).
- `LICENSES/` — license, source index and third-party notices from
  the v7.7.2 release zip (FluBBa's terms: free to use with credit to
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

# GBAvid vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
branch `main` at commit `6a2dcd7ad05d66e3190a57cb680c4ed0e1953a4f`
(GBAvid v1.0.6), directory `gbavid/`:
the AGV video player PogoShell plugin (`plugin/`, DSSMM entry
preserving the kernel argument block, appended-file autoplay and SD
streaming) plus the `gbaSD` SD-access layer it builds against
(`gbaSD/src`, `gbaSD/include`, `gbaSD/fatfs`, with its `LICENSE` and
`CREDITS.md`). The host-only `converter/ffmpeg-core/ffmpeg-core.wasm` remains excluded.
The synthetic
sample encoder (`encoder/make_sample_agv.py`) is included for test
sample generation.

Licensing note: component license texts inside the tree (notably
`gbaSD/LICENSE` and the notices in `plugin/`) are authoritative; see
also the upstream `THIRD_PARTY_NOTICES.md` at the pinned commit.

DSSMM does not fetch GBAvid during a build. SuperFW builds this tree
locally (`superfw/scripts/build-gbavid.sh`, driving
`plugin/Makefile` in a scratch copy) and bundles the resulting
`agv.gba` as the `GBAV` firmware asset for `.agv` files (verified
2026-12-08: 35,184 bytes, sha256
efbbd4a7545e469a2f886b35eda8da1d62f5bf040f31536bbc08acb3d82ba538,
with the documented devkitARM toolchain).
Generated outputs are never committed. Vendor history is a squashed
copy from the pinned upstream tree; this note is the provenance
record.

Update (2026-12-14): `plugin/Makefile` BUILD_NUMBER pinned to
the `gbavid-v1.0.3` tag count (1660) and the browser/scanning
title casing set to "GBAvid", both from upstream `d862e2e`;
lane build scripts pin `d862e2e...` as their revision label.
The DSSMM modifications recorded above (charter date header,
play-error screen, dead `menu_draw_u32` removal, comment
spellings) are retained; no other upstream delta exists since
the v1.0.3 tree.
Update (2026-12-15): refreshed to pogo.gba `gbavid-v1.0.4`
(`2f94e12843296873231ed4a268475f9800ca19eb`): depth-first card
scan replacing the 24-entry BFS queue and generalized
kernel-name matching (same staging failure class as GBAmp3
issue #2, fixed there by v1.0.3). The DSSMM modifications
recorded above (charter date header, play-error screen, dead
`menu_draw_u32` removal, comment spellings) are retained; the
title casing and BUILD_NUMBER pin are now upstream's own.

Update (2026-12-15): refreshed to `gbavid-v1.0.5`
(`ddcc88e`): mixed-case standardized Controls columns and
About casing/title. BUILD_NUMBER now pinned upstream to the
v1.0.5 tag count (2069). The DSSMM modifications recorded
above (charter date header, play-error screen, dead
`menu_draw_u32` removal, comment spellings) were reapplied.

Refresh (2026-12-17): imported the upstream adversarial audit at
`b3a1c086ef5aa84865db62a21bf09e54c50ce782`, including the bounded
160-byte launch-ABI parser with an explicit terminator. DSSMM's
play-error/card-layer adaptations remain intact; generated payloads
are rebuilt locally.

Refresh (2026-12-18): current source pin is
`b3a1c086ef5aa84865db62a21bf09e54c50ce782`; the built-in player remains
GBAvid v1.0.5. The audit bounds the launch-ABI parser to its 160-byte window
with an explicit sentinel, updates GBAmp3/2600gba correctness paths, and
removes unused GBAvid drawing glue. DSSMM's readable play-failure panel and
runtime-selected card disk layer remain.

# GBAvid vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba) `main` at
commit `3afa42193804be30d2451f8dc179f2174a5a47c7` (on top of
`7fa3526`'s menu-font/About/oversize-autoplay fixes: PocketNES-font
menu text, B-exit removal, anywhere large-file streaming with a
robust SuperCard exit fallback, shaded-font/single-pass BFS card
scan, and direct play by kernel-passed full path — the third ABI
string added by DSSMM PR #34 in SuperFW and ported to the EZ lanes),
directory `gbavid/`:
the AGV video player PogoShell plugin (`plugin/`, DSSMM entry
preserving the kernel argument block, appended-file autoplay and SD
streaming) plus the `gbaSD` SD-access layer it builds against
(`gbaSD/src`, `gbaSD/include`, `gbaSD/fatfs`, with its `LICENSE` and
`CREDITS.md`). The upstream offline converter bundle
(`converter/`, including the WASM ffmpeg core) and the pristine
`upstream-player/` reference copies are excluded: they are host-side
encoding/reference material, not firmware build inputs. The synthetic
sample encoder (`encoder/make_sample_agv.py`) is included for test
sample generation.

Licensing note: component license texts inside the tree (notably
`gbaSD/LICENSE` and the notices in `plugin/`) are authoritative; see
also the upstream `THIRD_PARTY_NOTICES.md` at the pinned commit.

DSSMM does not fetch GBAvid during a build. SuperFW builds this tree
locally (`superfw/scripts/build-gbavid.sh`, driving
`plugin/Makefile` in a scratch copy) and bundles the resulting
`agv.gba` as the `GBAV` firmware asset for `.agv` files (verified
2026-12-08: 35,272 bytes with the documented devkitARM toolchain).
Generated outputs are never committed. Vendor history is a squashed
copy from the pinned upstream tree; this note is the provenance
record. The upstream offline encoder GUI (`exe/`, `converter/`) is
excluded as host-side material, as before.

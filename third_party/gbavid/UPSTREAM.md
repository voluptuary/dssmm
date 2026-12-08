# GBAvid vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba) `main` at
commit `7fa352640443aeb89509915a3d0160b15514941b` (adds the menu
font glyph fix from `.` onward, About spacing, and oversize
named-file autoplay that pairs with the plugin-only launch fallback), directory `gbavid/`:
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
`agv.gba` as the `GBAV` firmware asset for `.agv` files. Generated
outputs are never committed. Vendor history is a squashed copy from
the pinned upstream tree; this note is the provenance record.

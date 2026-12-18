# Image viewer vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
branch `main` at commit `26e45aa5e39bc6bf73601cf0d869281ffd96d86c`
(GBA Image Viewer v1.0.4; decoder and card-scan audit), directory
`image/`: the JPG/BMP/GIF/PNG viewer PogoShell plugin
(`plugin/`, GPL-2.0-or-later per the SPDX headers in its sources, with
TJpgDec under ChaN's terms in `plugin/tjpgd-LICENSE.txt`), its host
decoder/view tests (`tests/`, 160 checks) and the synthetic
test-image generator (`make-test-images.py`). The upstream
`README.md` is retained verbatim as the plugin description; its
build/test section refers to that repository's harness scripts, while
in DSSMM the plugin is built by each lane's
`scripts/build-image.sh` (see a lane's `docs/plugins/IMAGE.md`) and
verified with the DSSMM harnesses.

Historical refresh (2026-12-11): Image v1.0.3 introduced picojpeg,
view-aware BMP/PNG fast paths and a Git build number in About. The current
v1.0.4 refresh is recorded below.

The plugin builds against the gbaSD SD-access layer via the relative
path `../../gbavid/gbaSD`, which resolves to the already-vendored
`third_party/gbavid/gbaSD` tree (Xinon232's gbaSD with ChaN's FatFs;
see `third_party/gbavid/UPSTREAM.md`). That tree is byte-identical to
the `gbavid/gbaSD` tree at the pinned commit above (the upstream
commit range adds only `image/`), so no second copy is vendored
here. `plugin/sc_disk.c` (GPL-3.0-or-later) is the plugin's own
runtime cart-detect diskio adaptation, as in the GBAvid plugin.

Each kernel build copies `third_party/image` next to a copy of
`third_party/gbavid` in a scratch directory and builds
`image/plugin/Makefile` there with devkitARM; no network is used and
generated images are never committed. Vendor history is a squashed
copy from the pinned upstream tree; this note is the provenance
record. Local audit changes to the vendored files are described below;
every modified source file carries the provenance header required by the
root charter.

Update (2026-12-14): `plugin/Makefile` BUILD_NUMBER pinned to
the `image-v1.0.3` tag count (1843), from upstream `d862e2e`;
lane build scripts pin `d862e2e...` as their revision label.
The DSSMM audit modifications to the vendored files (malformed BMP
dimension rejection, view clipping and error-reporting honesty) are retained;
focused host regressions cover BMP bounds and left-edge clipping.

Refresh (2026-12-18): current Image plugin pin is v1.0.4 at
`26e45aa5e39bc6bf73601cf0d869281ffd96d86c`. This includes the decoder and
card-scan audit, including the depth-first scan replacing the bounded queue
that could miss later folders on large cards. The DSSMM error-screen
classification and regression tests for malformed BMP dimensions and
left-clipped view segments are retained locally; host and lane verifiers
cover software paths only.

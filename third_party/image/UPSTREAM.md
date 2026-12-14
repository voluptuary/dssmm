# Image viewer vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
branch `sdt-opt` at commit `572487a373922e2dba3e220501c82a3aff1c263c`
(image code tip `a934a9aba10933a27f9015473818d468e3f1558f`, GBA Image
Viewer v1.0.2; supersedes `main` pin
`c2579386d0954f079413082676dc61c6fe3eb0ab`, v1.0), directory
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

Update (2026-12-11): refreshed to pogo.gba `image-v1.0.3` (image
code tip `1142152ddb037d92df07d3f57870e5c23709df3e`): picojpeg
JPEG decoder, view-aware BMP/PNG fast paths with a PNG fast-table
unfilter loop, and the git build number in About. The lane builds
produce a 92,920-byte ROM (same size as the upstream release
binary; container build bytes differ in build metadata only).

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
record. DSSMM does not modify the vendored files; any future DSSMM
change to a vendored file must carry the modification header the
root charter requires.

Update (2026-12-14): `plugin/Makefile` BUILD_NUMBER pinned to
the `image-v1.0.3` tag count (1843), from upstream `d862e2e`;
lane build scripts pin `d862e2e...` as their revision label.
The DSSMM audit modifications to the vendored files (BMP
dimension rejection, view clipping, IO/unsupported
error-reporting honesty, charter date headers, host-test
coverage) are retained; upstream added no functional change
since the v1.0.3 tree.
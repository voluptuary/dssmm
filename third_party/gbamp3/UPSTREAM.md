# GBAmp3 vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
at commit `cf555f99a492198423cb955146326739b31e0dc0`
(`gbamp3-v1.0.0` tag; imported 2026-12-11), directory
`gbamp3/`: the MP3 player PogoShell plugin (`main.c`, `startup.S`,
`sc_disk.c`, `ffconf.h`, `font8x8n.h`, `Makefile`) with the vendored
fixed-point Helix decoder (`helix/`, GPL-3.0-or-later). Like the
GBAvid/Image plugins it builds against the gbaSD SD-access layer
(Xinon232's gbaSD with ChaN's FatFs, GPL-3.0-or-later) via the
relative path `../gbavid/gbaSD`, which resolves to the
already-vendored `third_party/gbavid/gbaSD` tree (see
`third_party/gbavid/UPSTREAM.md`); `sc_disk.c` replaces gbaSD's
diskio with the runtime SuperCard data-path select, as in the
GBAvid plugin. The upstream `exe/` re-encoder bundle (Windows
host tooling) is not vendored: it is not a firmware build input.
License texts from the v1.0.0 release zip are retained in
`LICENSES/` (`LICENSE`, `SOURCE_INDEX.md`,
`THIRD_PARTY_NOTICES.md`, and the gbaSD/Helix GPL-3.0 texts).

In DSSMM the plugin is built from this checked-in source by each
lane's `scripts/build-gbamp3.sh` (devkitARM, no network); the
container build reproduces the upstream v1.0.0 release binary
byte-exact (144,456 bytes, sha256
`1973d3c9d7378602fea01323c039bf8ba4c9da1a5df08b63605e6563a54b70f9`).
Vendor history is a squashed copy from the pinned upstream tree;
this note is the provenance record. DSSMM does not modify the
vendored files; any future DSSMM change to a vendored file must
carry the modification header the root charter requires.

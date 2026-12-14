# GBAmp3 vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
at commit `c08b1af0f4b2284260ecce29484c1ad68c906a94`
(`gbamp3-v1.0.1` tag; imported 2026-12-11, refreshed 2026-12-14), directory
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
License texts from the v1.0.1 release zip are retained in
`LICENSES/` (`LICENSE`, `SOURCE_INDEX.md`,
`THIRD_PARTY_NOTICES.md`, and the gbaSD/Helix GPL-3.0 texts).

In DSSMM the plugin is built from this checked-in source by each
lane's `scripts/build-gbamp3.sh` (devkitARM, no network); the
container build with the DSSMM modifications below is 152,720
bytes, sha256
`54fd7d7c52097099eaa365e7b8144df15d8f558cac98682847cd710d219d637a`
(upstream v1.0.1 release binary: 152,624 bytes). Vendor history
is a squashed copy from the pinned upstream tree; this note is
the provenance record.

DSSMM modifications (each file carries the charter header with
its change date): `main.c` -- overflow-safe ID3 frame-size clamp
in `parse_id3`, `abi_file` capacity 48 to match dirent names,
`browser_status` declared before `play_from` with a
"SKIPPED: NOT PLAYABLE MP3" first-failure status, and a checked
`f_lseek` restore in `xing_duration_sec`. Upstream v1.0.1 already
contains the basename-from-ABI-path preselection the DSSMM tree
added in v1.0.0, so only the capacity enlargement was carried
over. `helix/helix_mp3.c` -- dead default-IO glue removed,
stdio file backend returns `-ENOTSUP`. `sc_disk.c` -- naming and
header corrections only. `LICENSES/SOURCE_INDEX.md` and
`LICENSES/THIRD_PARTY_NOTICES.md` were refreshed from the
v1.0.1 release zip (2026-12-14).

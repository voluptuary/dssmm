# GBAmp3 vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
at commit `9889c1ced6454603cda2c38dc422169c6756d6b3`
(`gbamp3-v1.0.2` tag; imported 2026-12-11, refreshed 2026-12-14), directory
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
container build with the DSSMM modifications below is 156,296
bytes, sha256
`e485ab51d47e8241244560323903f038c87fcb88b581177d43b041dcf6d283cb`
(upstream v1.0.2 release binary: 156,136 bytes). Vendor history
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

Refresh (2026-12-14): rolled to `gbamp3-v1.0.2` (`9889c1c`):
depth-first browser staging search replacing the 24-entry
breadth-first queue that missed subfolder albums on full cards
(the directory-with-Æ failure), key-press latching between decode
chunks, and analyzer updates tied to vblank. The DSSMM
modifications above were reapplied unchanged; LICENSES are
identical to the v1.0.1 zip.

Refresh (2026-12-15): rolled to `gbamp3-v1.0.3` (`895252b`,
tag `gbamp3-v1.0.3`): truncated-filename staging no longer
overwrites a valid primary staging with the fallback search,
wanted-name matching handles kernel truncation forms for both
the ABI filename and the ABI path basename, marquee pacing by
elapsed samples, and ID3 parsing robust to zero-size frames
and inter-frame padding (title/artist/album buffers now 64
chars; upstream also adopted the 48-char ABI filename buffer,
so that DSSMM enlargement is dropped). The remaining DSSMM
modifications above (ID3 clamp adapted to the new loop,
browser-status staging, Xing seek check) were reapplied.
Container build with DSSMM modifications: 157,256 bytes,
sha256 `c04f54427414a46c0ea6179fb3fe15e5684da64b114538725fa52704e55976c9`
(upstream v1.0.3 release binary: 157,064 bytes,
`5c3296383dcf358b3e9592f54be8c9d779e7f373e48bd0363ca6171d2db66514`).

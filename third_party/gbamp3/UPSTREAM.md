# GBAmp3 vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
at commit `baf0aa3e95e435c1c92f7012bd7f3791c4f03417`
(GBAmp3 v1.0.10; imported/refreshed 2026-12-18), directory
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
The retained plugin, gbaSD and Helix license texts and attribution indexes
are under `LICENSES/`; upstream license terms remain component-specific.

In DSSMM the plugin is rebuilt from this checked-in source by each lane's
`scripts/build-gbamp3.sh` with devkitARM and no network. The retained local
PogoShell and runtime-selected card adaptations are described below. Vendor
history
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

Refresh (2026-12-15): rolled to `gbamp3-v1.0.4` (`67fc243`):
the beyond-window seek-scan now also harvests TIT2/TPE1/TALB
(and v2.2 TT2/TP1/TAL) text frames missed when a large embedded
cover pushed them past the 16KB first-pass window (aMOTION
originals fell back to the 30-char ID3v1 title). The DSSMM
modifications above were reapplied (ID3 clamp adapted to the
new loop); LICENSES refreshed from the v1.0.7 zip (restructured upstream: NOTICES.md replaces THIRD_PARTY_NOTICES.md).
The DSSMM modifications recorded above were adopted upstream
in v1.0.5 (commit `6d14927`, "adopt DSSMM-local fixes"), so the
vendored `main.c` is now byte-identical to upstream apart from
the charter date header; `helix/helix_mp3.c` and `sc_disk.c`
retain their DSSMM header/naming touches. Refresh
(2026-12-15): rolled to `gbamp3-v1.0.5`.

Refresh (2026-12-15): rolled to `gbamp3-v1.0.7` (`88ad6f4`):
mixed-case Controls pages (v1.0.6) and an About submenu
(v1.0.7) on top of v1.0.5. No DSSMM functional modifications
remain (all adopted upstream in v1.0.5); the vendored `main.c`
differs from upstream only by the charter date header.
`LICENSES/THIRD_PARTY_NOTICES.md` refreshed from the v1.0.7
release zip.

Refresh (2026-12-16): same-tag trim at `7aade42` (source
`e26da01`): `FF_USE_FASTSEEK` off in `ffconf.h` (plain seeks
only, -752 bytes). Container build is byte-identical to the
upstream v1.0.7 release binary (158,432 bytes, sha256
`5429b6e817fcd965239a08bc25ff3a8e12c66d569f9ae22c96476bbc04a430bd`).
Lane pins in Omega/BLUE/AIR/SuperFW build scripts were stale
at the v1.0.5 commit and are corrected to this pin.

Refresh (2026-12-17): GBAmp3 v1.0.8 at pogo.gba commit
`9387f235edbcc7cc7f32fef13fb9b285e40ec36d`. Includes the
loading screen/spinner, bounded album-directory staging, and
centered browser status. The upstream audit fixes for ID3v2 footers,
seek failure/ring reset, VBR size handling, channel reporting, and
post-seek load metering are also retained. DSSMM keeps its
`FF_USE_FASTSEEK=0` size trim and card-specific SD layer; generated
ROMs are built locally, never committed.

Refresh (2026-12-18): current pin is GBAmp3 v1.0.9 at
`196d141239f1b6d2c909bc76312a6e42f81a394d`. It includes the Dec. 16
correctness audit (wide file-size handling, seek/ring-state reset, ID3v2
footer handling, channel reporting from the decoder, and session-relative
load measurement) and the v1.0.9 version bump. The DSSMM-specific play
failure screen and SuperCard runtime-selected `sc_disk.c` adaptation remain;
`helix/helix_mp3.c` keeps the no-stdio backend. Rebuilds are local from the
vendored tree and use the source revision in each lane script.

Refresh (2026-12-18, second): current pin is GBAmp3 v1.0.10 at
`baf0aa3e95e435c1c92f7012bd7f3791c4f03417`. It keeps album art visible
while playing. The DSSMM play-failure screen, SuperCard runtime-selected
`sc_disk.c` adaptation, `FF_USE_FASTSEEK=0` size trim and no-stdio Helix
backend are retained.

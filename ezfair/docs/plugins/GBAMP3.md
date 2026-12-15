# Built-in GBAmp3 player (.mp3)

Development builds embed the pogo.gba GBAmp3 v1.0.5 MP3 player
from the vendored source in `third_party/gbamp3`
(voluptuary/pogo.gba `gbamp3-v1.0.5`; see
`third_party/gbamp3/UPSTREAM.md`) as a built-in payload, joining
Satoru, PocketNES, the image viewer, GBAviad, the Atari 2600
player, PCEAdvance and S8GBA. `scripts/build-gbamp3.sh` builds
it with devkitARM in a temporary copy staged next to the
vendored gbaSD tree (157,832-byte ROM as built by the lane script, including
the DSSMM modifications recorded in `third_party/gbamp3/UPSTREAM.md`).

- `.mp3` files are typed as built-in plugin type 13 by
  `Check_file_type()`. AIR policy: `/SYSTEM/PLUG` still wins per
  extension (types 4–7 are probed first), so a user-staged
  `PLUG/mp3.gba` overrides the built-in. Selecting a file loads
  the plugin with its browser staged in that file's directory
  (full-path PogoShell ABI); oversize files launch plugin-only
  (ABI filesize 0) like oversize GBAvid. Playback is mono decode
  on ARM7TDMI: gap-free at 22050 Hz and below (upstream limits).
- Room for the built-in came from linker dead-code reclaim
  (`-ffunction-sections -fdata-sections` + `--gc-sections`,
  53,856 bytes recovered), not from dropping features. NGPGBA
  remains deferred: its ~72 KiB LZ payload still exceeds the
  31,272-byte headroom left under the 1 MiB AIR asset boundary.

## Software verification

- `make verify-ezfair` passes (structural payload validator,
  placement gates, host suite).
- `scripts/test-air-sd-mgba.sh` includes a `gbamp3-test` case
  (scenario 31, `.mp3` staged with no `PLUG/mp3.*` present): the
  real SD menu resolves the file as the built-in, the payload is
  streamed to NOR, and the PogoShell argument block is verified
  in the mGBA fixture. The same run's appearance scenes
  (start-screen/interface pixel assertions) pass on the
  gc-sections link, i.e. no corrupted-element regression.
- Kernel image after the 2026-12-11 plugin roll: 1,017,304
  bytes, 31,272 bytes below the 1 MiB AIR asset boundary. No
  physical-cartridge qualification was performed (AIR hardware
  is unavailable to the owner).

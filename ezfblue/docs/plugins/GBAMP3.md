# Built-in GBAmp3 player (.mp3)

Development builds embed the pogo.gba GBAmp3 v1.0.8 MP3 player
from the vendored source in `third_party/gbamp3`
(voluptuary/pogo.gba `gbamp3-v1.0.8`; see
`third_party/gbamp3/UPSTREAM.md`) as a built-in payload, like
Satoru, PocketNES, the image viewer, GBAviad, the Atari 2600
player, PCEAdvance, S8GBA and NGPGBA. `scripts/build-gbamp3.sh`
builds it with devkitARM in a temporary copy staged next to the
vendored gbaSD tree (161,440-byte ROM as built by the lane script, including
the DSSMM modifications recorded in `third_party/gbamp3/UPSTREAM.md`). Generated plugin images stay in the build directory.

- `.mp3` files are typed as built-in plugin type 15 by
  `Check_file_type()` with no `/SYSTEM/PLUG` lookup. Type 15
  hands off with bootmode 3 (ROM entry) like the other built-in
  players. Selecting a file loads the plugin with its browser
  staged in that file's directory (full-path PogoShell ABI);
  oversize files launch plugin-only without the appended ROM
  window, like oversize GBAvid. Playback is mono decode on
  ARM7TDMI: gap-free at 22050 Hz and below, with dropouts on
  higher-rate/stereo files (upstream documented limits).
- Controls (upstream): B exits to the kernel menu, START pauses,
  Left/Right seek, L/R switch tracks, L+R opens the player menu.

## Software verification

- `make verify-ezfblue` passes and includes
  `tests/test-gbamp3-payload.py`: exact linked 161,440-byte
  payload after LZ77 decode, type-15 loader bounds and the
  `.mp3` mapping. Payload SHA-256:
  `5a8c42907e32a2df9206f306d4e914faad2eb253be48f59873064c7d81a20cf7`.
- `scripts/test-native-launch-mgba.sh` includes a `gbamp3-plugin`
  case (`.mp3` staged with no `PLUG/mp3.*` present): the real menu
  resolves the file as the built-in and reaches the bootmode-3
  handoff in stock SDL mGBA under Xvfb, no BIOS. The fixture stops
  at the page handoff like the other launch cases; plugin-internal
  playback/exit is upstream-tested code behind the same
  PogoShell ABI, and owner hardware retest is requested.
- The lane verifier checks the kernel against the firmware-free BLUE
  seal and size/RAM budgets. No physical-cartridge qualification is implied.

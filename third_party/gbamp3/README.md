# GBAmp3

MP3 player plugin for DSSMM/PogoShell kernels (EZ-Flash Omega DE,
SuperCard/SuperFW). Stage as `SYSTEM\PLUG\mp3.gba`; selecting an `.mp3`
file in the kernel menu loads the plugin with a file browser staged in
that file's directory. Selecting a file in the browser starts playback.

## Controls

Player screen (metadata, EQ bars, elapsed/remaining trackbar, control
list — D-pad selects, A confirms):

- `L` previous track, `R` next track (skips unplayable files)
- `B` back to the browser; `B` in the browser exits to the kernel menu
- `START` pause/resume; `Left`/`Right` seek ∓10 s (or adjust Volume
  when the Volume row is selected)
- `L+R` menu: Resume, Controls, Other Settings (Auto Next Track
  on/off), Exit

Track end auto-advances to the next playable file unless Auto Next
Track is turned off in Other Settings.

## Playback limits (ARM7TDMI @ 16.7 MHz)

Everything is decoded as mono at native rate: channel 1's
scalefactors, Huffman decoding, dequantization, IMDCT and stereo
polyphase are skipped (side-info bit lengths advance the
reservoir), and channel 0 is played (duplicated to both outputs).
For mid/side-coded files channel 0 is the mid signal, i.e. a proper
mono mix; for independent L/R files only the left channel is heard.
MP3 decoding is still compute-bound on the GBA CPU. Measured in
the harnesses (on-screen CPU figure, decode only):

- 22.05 kHz mono: ~83% (sine) to ~90% (dense content) — realtime
- 32 kHz mono: ~130% — occasional gaps
- 44.1 kHz stereo (channel-0 decode): ~167% — frequent gaps

For gap-free playback encode mono files at 22050 Hz (or lower). The
decoder still plays higher-rate files; expect dropouts.

## Build

Host devkitARM (no Docker), like the other plugins in this repository:

```
source work/offline/devkitpro/devkitarm.sh
make -C gbamp3 clean
make -C gbamp3
```

Output: `gbamp3/mp3.gba` (stage-ready plugin name). The SD/FatFs layer
is shared with GBAvid (`../gbavid/gbaSD`); MP3 decoding is a vendored
fixed-point Helix decoder (`helix/`, see `../THIRD_PARTY_NOTICES.md`).
Modified-in-this-repository notes are at the change sites (ARMv4T
assembly macros, IWRAM placement of hot decoder routines).

## Harness checks

Generic plugin harness (`scripts/test-plugin.sh`, SuperCard/Chis) and
the EZ-Flash runner (`ezflash-mgba-runner`, ezfomegade kernel) with a
generated tone MP3 staged as the selected file; verified: browser in
the selected file's directory, play with ID3 metadata + EQ + trackbar,
Pause/Play, Next/Prev, corrupt-file skip (manual and automatic),
auto-next wrap, Auto Next off (stays at track end), seek ±10 s, volume,
B back to browser, B/L+R-menu Exit to the kernel menu on both harnesses,
and non-silent audio capture (`POGO_CAPTURE_AUDIO`).

## DSSMM vendoring

DSSMM copies this directory over `third_party/gbamp3`; keep it drop-in: self-contained build inputs, LF line endings, and no DSSMM-only edits inside the tree. The contract and the full switch list are in the pogo.gba repository's [`docs/provenance/dssmm-vendoring.md`](https://github.com/voluptuary/pogo.gba/blob/main/docs/provenance/dssmm-vendoring.md).

Build entry: `make -C gbamp3`.

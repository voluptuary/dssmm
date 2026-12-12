# Built-in GBAmp3 player (.mp3)

SuperFW bundles the pogo.gba GBAmp3 v1.0.0 MP3 player
(`third_party/gbamp3`, pinned in `third_party/gbamp3/UPSTREAM.md`)
as the `MP3G` asset on Chis, served through the portable
PogoShell loader like PocketNES/S8GBA/PCEAdvance. SD and Lite
do not bundle it (flash caps below); selecting an `.mp3` there
still works when `mp3.gba` is staged in `/SYSTEM/PLUG`, which
the portable loader probes first on every board.

- `.mp3` files resolve via the `mp3` emu platform entry
  (portable-only loaders) and the loader's `MP3G` bundled tag.
  Selecting a file loads the plugin with its browser staged in
  that file's directory (full-path PogoShell ABI). Playback is
  mono ARM7TDMI decode: gap-free at 22050 Hz and below
  (upstream documented limits). Controls (upstream): B exits
  to the menu, START pauses, Left/Right seek, L/R tracks,
  L+R player menu.
- SuperFW builds the upstream flags unmodified: the payload is
  byte-identical to the EZ lanes and the upstream release
  (144,456-byte ROM, 66,173-byte UPKR asset at the Chis
  level-4 ratio). An earlier -Os-glue hybrid build measured
  ~6 points higher on the plugin's decode-load meter (77% vs
  70-71% owner-observed) and was reverted 2026-12-12; the slack
  placement makes the shrink unnecessary.
- Chis placement: the MP3G chunk sits in the slack before the
  fixed directsave offset (0x190000), not in the
  post-trampoline assets region, whose 2 MiB cap has no room
  for it. The boot copier copies the chunk's directory entry
  to SDRAM first so `get_vfile_ptr` finds it in order; fixed
  NOR offsets are unchanged. Boot-loaded assets stay raw
  (owner rule from Build 1542); the chunk is a user-launched
  plugin asset, UPKR-compressed like the other bundled
  plugins. Measured slack after placement: 138,659 bytes.
- Board sizes after the 2026-12-11 roll: SD 508,416 of
  524,288 (gains S8GB+PCEA; MP3G/NGPG do not fit even after
  SFXD compression), Lite 486,400 of 507,904 (gains S8GB only;
  PCEA over by ~635 bytes, MP3G/NGPG do not fit).

## Software verification

- `make verify-superfw` passes, including
  `test-boot-resources-arm.py` (slack MP3G directory entry and
  fixed-offset asserts on the Chis image) and the linked
  loader/FatFs ARM tests.
- Plugin-internal playback/exit is upstream-tested code behind
  the same PogoShell ABI (owner hardware-confirmed upstream);
  Chis hardware retest of the slack-chunk boot path and MP3
  playback is requested. No board-specific physical
  qualification is claimed.

# Menu sound effects (DE samples via DMA FIFO)

SuperFW menu sounds are the EZ-FLASH DE lane's UIAudio samples,
converted byte-exact and played through the GBA sound FIFO
(DMA1 + timer 0 at 22050 Hz) with DE's routing values
(`SOUNDCNT_H=0x0B04`, bias `0x0200`). The samples live uncompressed
in the raw `SFXD` ROM-tail asset (49,200 bytes, all boards);
`tools/convert-de-sfx.py` regenerates `res/sfx-de.bin` and
`src/res/sfx-de.h` from `../../ezfomegade/source/*_raw.h` and
`--check` verifies the committed files byte-exact. Trigger pairing
mirrors DE UIAudio exactly:

| SuperFW trigger | DE sample |
| --- | --- |
| Menu open (startup) | `startup_raw` |
| D-pad move | `move_raw` |
| A (accept) | `accept_raw` |
| B (back) | `back_raw` |
| L/R (tab) | `tab_raw` |
| START/SELECT (menu) | `menu_raw` |

The DE 8000 Hz launch clip is not converted: SuperFW has no
launch-sound trigger (its accept sound plays instead).

Playback mirrors DE UIAudio exactly: DMA1 in FIFO timing with
REPEAT and a 4-word count loops the current chunk while Timer1
(cascading from Timer0) expires after the chunk's sample count;
the VBlank IRQ handler captures the Timer1 expiry for
`menu_sfx_poll()` (`main.c`), which refills or stops cleanly.
Retriggering stops the previous clip first, as DE does. SFX is
not stopped at plugin-launch entry: the accept clip finishes
naturally via its Timer1 IRQ stop during unpack (stopping it
at loader entry truncated the sample into a garble, reported
on 1547+). Firmware update entry does stop SFX outright,
since flashing blocks the poll loop indefinitely.

The whole sample is copied to a bounce buffer in the SDRAM
gap at 0x08E00000 (between the plugin aperture and the fonts)
under the unmapped-SD mode, and DMA streams from there; the
Timer1 IRQ stops DMA/Timer1 at the clip's exact padded sample
count (DE parity), so no chunk refill or poll timing can loop
or replay a clip. History (owner hardware tests): Build 1543
scanned/streamed the `SFXD` asset window (0x09E00000) under
the mapped SD interface — SD registers instead of the vfile
directory — hanging boot and every retrigger with no sound;
1544 fixed the scan mode (SDRAM bounce, finite-count DMA)
and restored boot/responsiveness but stayed silent with PCE
broken; 1547-1552 (EWRAM chunked bounce + REPEAT/Timer1)
restored correct clicks but left refill/expiry artifacts
(random accept repeats while scrolling, faint extra sound on
the start screen, load-time garble from loader-entry stops).
Whole-clip bounce + IRQ stop removes the refill machinery;
loader entry no longer stops SFX (the clip finishes naturally
during unpack), while firmware-update entry still does.

History: the earlier PSG1 square-wave beeps never stopped because
`menu_beep` omitted SOUND1CNT_X bit 14 (length-counter enable) —
with a constant envelope the tone played forever and retriggering
only changed pitch (owner-reported constant noise). That interim
bit fix was verified, then superseded by this sample engine.

## Setting

Interface settings shows **“Sound effects”** (on-disk key remains
`Sounds` for shared DE/SuperFW `SETTINGS.TXT` compatibility).
Default is **Off** for new/unset configurations; an existing
saved `Sounds = On` is preserved.

## Software verification

- `scripts/test-menu-sfx-arm.py` (per board, from `build.sh`):
  runs the actual linked `menu_sfx_play`/`menu_sfx_poll`/
  `menu_startup_sound` under Unicorn ARM, maps the packaged ROM,
  and asserts DMA1 source (the SDRAM bounce buffer, contents
  byte-equal to the `SFXD` sample), FIFO destination, word
  count, timer reload, routing registers, poll-stop and the
  Sounds-off gate for every trigger.
- `scripts/test-sfx-de.sh`: converter `--check` (byte-exact
  against DE sources).
- Full `make verify-superfw` passes with both. Analog output and
  SuperCard speaker behaviour are not modelled; no physical
  qualification is claimed.

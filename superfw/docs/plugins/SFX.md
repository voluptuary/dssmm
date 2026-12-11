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

Playback mirrors DE UIAudio: DMA1 in FIFO timing with REPEAT and
a 4-word count loops the whole clip while Timer1 (cascading from
Timer0) expires after the clip's padded sample count; the shared
IRQ handler services Timer1 with a per-bit acknowledge (no
clear-all-IF) and runs the full hardware stop in IRQ context, so
expiry cannot be lost or leave TM0/FIFO running. `menu_sfx_poll()`
is only a backup (wrap-detect + sounds-off stop). Triggers mirror
DE priority (A > B > START/SELECT > L/R > D-pad move) and fire
non-move clips only on fresh key edges, so held-key auto-repeat
cannot machine-gun retrigger them (MOVE repeats with D-pad
holds, as in DE). Retriggering stops the previous clip first, as
DE does. The master-enable/routing registers are programmed only
when the master bit is actually clear, not toggled per play. SFX
is not stopped at plugin-launch entry: the accept clip finishes
naturally via its Timer1 IRQ stop during unpack (stopping it
at loader entry truncated the sample into a garble, reported
on 1547+). Firmware update and NOR-write entry do stop SFX
outright: both remap cartridge windows under the playing DMA
and block the poll loop.

The whole sample is copied to a bounce buffer in the SDRAM
gap at 0x08E00000 (between the plugin aperture and the fonts)
under the unmapped-SD mode, and DMA streams from there; the
Timer1 IRQ performs the full stop (DMA/TM0/TM1 off, FIFO reset)
at the clip's exact padded sample count (DE parity). History (owner hardware tests): Build 1543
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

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

Playback is one-shot DMA (repeat off, exact word count); the menu
loop polls DMA exhaustion each frame (`menu_sfx_poll()` in
`main.c`) and stops the hardware cleanly, so sounds never loop or
stick. Retriggering stops the previous clip first, as DE does.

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
  and asserts DMA1 source (inside `SFXD`), FIFO destination, word
  count, timer reload, routing registers, poll-stop and the
  Sounds-off gate for every trigger.
- `scripts/test-sfx-de.sh`: converter `--check` (byte-exact
  against DE sources).
- Full `make verify-superfw` passes with both. Analog output and
  SuperCard speaker behaviour are not modelled; no physical
  qualification is claimed.

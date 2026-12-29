# Project provenance and credits

Each independent project preserves its own authorship and contribution history:

- [Definitive Edition Rev. A/B](https://github.com/voluptuary/dssmm/blob/dssmm/ezfomegade/CREDITS.md)
- [Original OMEGA](https://github.com/voluptuary/dssmm/blob/dssmm/ezfomega/CREDITS.md)
- [BLUE](https://github.com/voluptuary/dssmm/blob/dssmm/ezfblue/CREDITS.md)
- [EZ-FLASH AIR](https://github.com/voluptuary/dssmm/blob/dssmm/ezfair/CREDITS.md) — experimental DSSMM-themed update package around AIR's bitmap renderer; published as a prerelease, not physically qualified.
- [SuperFW](https://github.com/voluptuary/dssmm/tree/dssmm/superfw) — separate upstream firmware by David Guillen Fandos (`davidgfnet`) for SuperCard GBA carts, published as SuperFW 8.5.0 Build 2277. See `superfw/CREDITS.md` and `superfw/COPYING`.

Merkin's Mix is maintained by Merkin / voluptuary. See those records for the contributions of FrankieT19, Sterophonick, the EZ-FLASH team, exploitz86, SkillerCMP, aidiadayo, Kekun, ChaN and other contributors. Kernel-input baselines are recorded in projects.json. Platform hardware protocols remain independent.

Built-in PogoShell plugins from [voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
include 2600 GBA, GBAmp3, GBAtxt, GBAvid, the Image viewer, NGPGBA,
PCEAdvance, PocketNES, S8GBA and Satoru. Their authors, source pins and
component-specific terms are recorded in each `third_party/<plugin>/UPSTREAM.md`
and retained license files; no single license applies to all components.
For NGPGBA/S8GBA, only GBA_Shared is MIT-licensed. Other FluBBa-authored
components keep their all-rights-reserved notices; the noncommercial repo-use
clarification is recorded at
[FluBBaOfWard/NGPGBA#6](https://github.com/FluBBaOfWard/NGPGBA/issues/6).

Development GB/GBC builds use Merkin's Mix [Satoru](https://github.com/Excalica/Satoru),
by **Excalica**, configured per card. AIR and SuperCard SD/Lite load it from SD. Its GPL-2.0 corresponding source is
vendored under `third_party/satoru`; the card-specific build configuration
and current pin are documented in each project's `docs/plugins/SATORU.md`.
Development builds also bundle the JPG/BMP/GIF/PNG image viewer plugin from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba) (`image/`,
Merkin), built against Xinon232's gbaSD/FatFs (ChaN) with TJpgDec by ChaN
for JPEG; its corresponding source is vendored under `third_party/image`;
see each project's IMAGE plugin notes.
Earlier development builds bundled [MiGoomba](https://github.com/michyprima/migoomba)
by **michyprima**, based on **Jaga / EvilJagaGenius**, **Dwedit** and **FluBBa**;
its historical provenance remains in `docs/plugins/MIGOOMBA.md`.
Upstream also acknowledges **Minucce**, **Nuvie**, **Radimerry**,
**Therealteamplayer** and **Endrift / mGBA**, alongside Sterophonick/EZ-FLASH.

SuperFW is kept as a separate GPL-3.0-or-later project; its code and hardware protocols are not part of Merkin's Mix.

Upstream URLs and pinned commits are recorded in the component and project
provenance records. Their commit graphs are not merged into DSSMM's branch
ancestry: SuperFW derives its build number from `git rev-list --count HEAD`,
so adding upstream parents would alter recorded build identities. Imported
source is tracked locally; builds do not clone repositories or initialize
submodules.

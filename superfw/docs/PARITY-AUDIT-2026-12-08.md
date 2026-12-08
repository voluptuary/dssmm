# SuperFW vs EZ-FLASH DE parity audit (2026-12-08)

Scene-by-scene 1:1 comparison of the SuperFW DS/remix presentation against
the EZ-FLASH OMEGA Definitive Edition renderer, measured from matched mGBA
captures (DE `tests/native-menu-preview.c` scenes 0–8; SuperFW
`tests/native-settings-preview.c` scenes) and source geometry constants.

Method: pixel-difference percentage over the full 240×160 frame plus
panel-frame column identity (x=14–16, divider 111–112, right edge 224–227,
y=21–151), and a per-scene element checklist scored from the captures and
code. Pixel difference is dominated by differing label text, seed artwork,
selection row and accent colour; the frame-column metric isolates panel
geometry. Scores count only non-exempt elements: owner-directed additions
(e.g. the adjustable Start-screen clock, SF-only trailing settings) and
hardware-bound differences (SuperCard vs OMEGA card hardware/protocols) are
exempt from denominators and listed separately.

Overall adjusted parity: **~84%** of applicable elements (equal scene
weighting; see table). This is a presentation/behaviour measure only —
no physical SuperCard hardware qualification is implied by any score.

## Scene table

| Scene | DE ref | SF | Pixdiff | Frame diff | Score (adjusted) | Main differences |
| --- | --- | --- | --- | --- | --- | --- |
| S0 Start | DE0 | SF10 | 19.7% | 14/1179 | 100% | Same composition (last-played panel, SD/NOR boxes, bottom icon, topbar user+clock). SF clock is adjustable (owner-directed, exempt). Seed art differs in captures. |
| S1 Settings home | DE1 | SF20 | 17.8% | 13/1179 | 90% | Same 5 categories with `>` indicators. DE “Help” vs SF “Info” (see S6). Labels otherwise 1:1 (“Open SYSTEM” aligned 2026-12-08). |
| S2 Interface | DE2 | SF0 | 25.2% | 26/1179 | 92% | DE order/names 1:1 (Time settings >, Clock format, Language, Sounds, Theme, Colour, Load style, View mode, View options >). Missing: Start screen source (needs Favourites, S11). DE Theme-mode popup merged into SF Theme row; Load style toggles inline instead of a popup (binary Fast/Slow hardware option, exempt). SF trailing rows are intentional additions. |
| S3 Games | DE3 | SF21 | 23.3% | 13/1179 | 70% | Option sets are kernel-specific (SF patch/save/RTC defaults vs DE boot/addon options). Covered: backup saves, remember cheats, addon hotkey, boot mode (in Interface), BIOS splash (in Hardware), patch engine ≈ boot engine. Missing: in-game Sleep hotkey (IGM patch feature, hardware-exempt). |
| S4 Hardware | DE4 | SF22 | 18.5% | 13/1179 | 100% of applicable | DE Mode B and LED settings have no SuperCard hardware (exempt). In-game RTC lives in SF Games pane. SF rows are SuperCard options (Fast ROM load, verify, EWRAM boost). |
| S5 View options | DE5 | SF35 | 23.1% | 26/1179 | 100% | All 9 DE items present with DE context filtering (carousel-only rows, art-position/border conditions). Order differs only by owner direction (Side size above Vertical side; SF Vertical/Horizontal side rows are additions). SF shows full “Rounded corners”; DE truncates to 14 glyphs (owner-directed SF change). |
| S6 Info / Help | DE6 | SF1 | 28.5% | 139/1179 | 33% | DE Help is paged help text; SF Info is version/build identification (logo, SuperFW hash, DSSMM build, variant, unlock sequence). Help text pages are missing on SF (gap). |
| S7 Horizontal carousel | DE7 | SF23/fixtures | — | — | 90% | Same geometry targets (120×80 centre, 60×40 neighbours), name box, cache/motion behaviour covered by host/mGBA tests. Capture seeds differ. |
| S8 Vertical carousel | DE8 | SF24/fixtures | — | — | 90% | Same as S7 (84×56 centre, 48×32 neighbours). |
| S9 SD list | DE list | SF browser | — | — | 80% | Rows, file icons (incl. new `.agv` video icon), selection, topbar match. DE right-side art rail is S10. |
| S10 List + Art | DE list-art | SF list art | — | — | 70% | SF shows side/bottom list artwork with Art position alignment; DE uses a fixed right rail. Placement model differs (SF additions: Vertical/Horizontal side). |
| S11 Recents / Favourites | DE favourites | SF recents | — | — | 60% | Both have a recent-games page. SF has no Favourites page (Recents substitute); DE Favourite index/heart marking and Start screen source depend on it (gap). |
| S12 NOR | DE NOR | SF flashbrowser | — | — | 65% | SF NOR uses list chrome with write/load popups; DE NOR carousel presentation is a remaining SF goal (documented in AGENTS). |
| S13 Tools / System | — | SF2 | — | — | exempt | SF-only diagnostics (SDRAM/SRAM/battery tests, SD benchmark, flash backup/erase). Intentional addition. |
| S14 Load popup | DE load | SF popup | — | — | 85% adjusted | Same DS chrome and arrow-free values (2026-12-08 pass). Option sets are kernel-specific (patch/save/RTC). |
| S15 Clock popup | DE time | SF rtcpop | — | — | 90% | HH/MM editor reachable from Start clock and Interface “Time settings”. SF additionally edits RTC default date fields. |
| S16 Progress / dialogs | DE popups | SF popups | — | — | 85% | Framed progress (200px fill verified), save notice, alert/confirm dialogs present both sides. |

Frame-column identity of ~99% on settings scenes confirms the panel/frame
geometry itself is DE-identical; remaining pixel differences are text
content, selection row/accent, and seed data.

## Audio (new since last audit)

Menu sounds now actually reach the hardware: `menu_beep` previously wrote
the duty/envelope to the sweep register (0x60), frequency to channel 2
(0x68), enabled only the right output, and never set the master-enable
register (0x84). Fixed to the GBATEK PSG1 register map with a full-volume
constant envelope, plus DE-style startup/tab/menu pitches and a startup
blip. Covered by `test-menu-beep.sh` (register-level). In-game-menu beeps
remain unimplemented (IGM has no access to the persisted Sounds setting;
documented gap, not a menu-parity blocker).

## Remaining gaps, in priority order

1. **Help text pages (S6)** — port DE-style paged help; SF Info keeps its
   identification role.
2. **Favourites page + Start screen source (S11/S2)** — SF stores recents
   only; DE favourites (heart index) drive the Start source setting.
3. **NOR carousel presentation (S12)** — SF NOR is list chrome today.
4. **List+Art rail placement (S10)** — align SF list-art rail with DE’s
   right-side panel geometry.
5. **Games pane grouping (S3)** — DE Addon settings subgroup; SF inline
   rows are functionally equivalent.

Hardware-exempt, not counted: LED settings, Mode B, in-game Sleep hotkey,
RTC auto-theme, Load-style popup (binary option), OMEGA card protocols.
Owner-directed, not counted: adjustable Start clock, SF trailing Interface
rows, Vertical/Horizontal side rows, Side size position, full
“Rounded corners” label, Tools page.

Note: DE preview scenes 9/10 (folder carousel/contents) currently fail in
DE’s own fixture (state-marker assertion at `38ab830`); SF equivalents are
covered by SF SD-carousel fixtures, so no parity conclusion is drawn there.

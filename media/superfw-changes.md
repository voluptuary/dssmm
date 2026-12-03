# SuperFW: user-facing features, changes and fixes

This list covers DSSMM-specific changes made after work began from the original
SuperFW 0.22 source. It excludes features already present in that base and
changes made upstream for SuperFW 0.23.

## Features added

- Added a Start screen with last-played game artwork, SD and (on Chis) NOR
  shortcuts, an optional username and a configurable 12/24-hour menu clock.
- Added List, horizontal carousel and vertical carousel browsing, including
  wraparound, recent-game carousels and neighboring game pictures while
  scrolling.
- Added List, Title and Box artwork modes, including DSSCC filename-matched
  artwork, higher-priority CUSTOM images, GBA ROM-header title art, folder
  pictures, global `#`/A–Z folder art and marked transparency.
- Added Light/Dark themes, selectable accents, independent top-bar colors
  (including Steel), an optional DSSMM font and grouped settings.
- Added artwork carousels for Chis NOR games, alongside NOR capacity and
  management screens.
- Added extension-based BIN/GBA/MB/MBZ plugin lookup before native emulator
  fallbacks.
- Added an update-menu unlock sequence: Down, Up, Left, Right within five
  seconds.

## Changes made

- Restyled the browser, settings and system screens with DS Style backgrounds,
  framed panels, icons and clearer game-selection feedback. Displayed game names
  can hide No-Intro tags without renaming files; settings selection has animated
  movement.
- Moved portable settings, recent-game history, new saves and optional
  Pogoshell plugins under `SYSTEM`. Settings save automatically, and older
  settings/save locations remain supported during migration.
- Replaced the bundled GB/GBC emulator with Satoru, with a text menu and
  L/R-based display controls. Its saves are not compatible with MiGoomba saves;
  convert or back up existing saves before switching.
- Game Gear uses the SMS plugin. Icons identify Game Boy/Color, Game Gear,
  PC Engine, Neo Geo Pocket/Color and Atari 2600 files; Atari 2600 games still
  require a separate plugin, which is not bundled.
- Restyled ROM information, Loading and Patching options; the pending-save
  screen now follows the selected theme and artwork mode. Loading and flashing
  progress screens provide clearer feedback.
- B returns from the SD root and Recents to Start.

## Fixes implemented

- Improved preservation of pending DirectSave and SRAM-based saves before
  shared memory is reused. A failed recovery blocks the transition instead of
  silently discarding pending data.
- Improved settings and recent-history writes: read/write failures are surfaced,
  and a failed settings replacement does not discard the previous file.
- Fixed artwork clipping and transparency issues, stale or missing carousel
  pictures, and artwork refresh while browsing.
- Corrected the native PC Engine plugin return path; the owner reported that
  Exit returned to the menu on Chis Build 822.
- The owner reports Build 1096 fixes a save-path problem when launching a game
  from Recents while it is not the most-recent entry. The tested board, save
  settings and sequence were not recorded.

These notes do not imply hardware qualification. Only earlier Build 822 has
board-identified owner observations on Chis; SD and Lite remain physically
untested.

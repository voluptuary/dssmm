[![Sponsor voluptuary](https://img.shields.io/badge/Sponsor-voluptuary-%23EA4AAA?style=flat&logo=github-sponsors)](https://github.com/sponsors/voluptuary)

# DS Style Merkin's Mix (DSSMM)

DSSMM brings a Nintendo DS-inspired game menu to EZ-FLASH OMEGA-family cards,
an experimental DSSMM-themed update package to EZ-FLASH AIR, and a separate
SuperFW port to SuperCard-family cards. Browse games by their artwork, return
to favorites and recently played titles, and make the menu your own.

Maintained by [Merkin](https://github.com/voluptuary), Merkin's Mix builds on
[FrankieT19’s DS Style forks](https://github.com/FrankieT19), EZ-FLASH’s kernels
and Sterophonick’s SimpleLight. The separate SuperCard port builds on
[David Guillen Fandos’s SuperFW](https://github.com/davidgfnet/superfw).

## What DSSMM offers

- **A visual game library:** list, artwork list, horizontal and vertical carousel
  views, with title screens or box covers and previews of neighboring games.
- **Artwork for more than GBA:** match images by filename for supported emulator
  systems, use existing GBA title packs, and give folders their own pictures.
  Compatible transparent artwork blends into the menu background.
- **Faster access to your games:** a Start screen, last-played shortcuts, recent
  games and configurable startup behavior. OMEGA-family builds also offer favorites.
- **A tidier library:** optional wrap-around navigation and Clean list names that
  hide tags such as `(USA)` and `(En)` without renaming your files.
- **Personal touches:** DS Style backgrounds, Light/Dark themes, accents and
  artwork choices. OMEGA-family builds also support clock-based Auto themes;
  SuperFW offers an optional DSSMM font and independent top-bar colors.
- **Convenient game and card controls:** built-in Satoru GB/GBC emulation,
  clearer NOR management where supported, and save/settings improvements.
  OMEGA-family builds include optional remembered cheat selections and collapsible groups.

Features and plugin compatibility depend on the card. SuperFW is still being
ported toward the EZ-FLASH version’s appearance and behavior.

## See it in action

| | EZ-FLASH DSSMM | SuperFW DSSMM |
| --- | --- | --- |
| Artwork browsing | ![EZ-FLASH folder, title and box artwork browsing](docs/media/ezflash-carousels.gif) | ![SuperFW folder, SD box art and NOR artwork browsing](docs/media/superfw-carousels.gif) |
| Start and menus | ![EZ-FLASH Start and settings menus](docs/media/ezflash-menus.gif) | ![SuperFW Start, settings, game options and pending-save screen](docs/media/superfw-menus.gif) |

Development previews recorded from the actual menu renderers in mGBA, using
fictional game artwork and synthetic directory entries. The NES cover is tall,
the Game Boy cover is square, and the letter folder art has transparent margins.
They show the interface, not a measurement of physical-card performance;
released builds may differ.

## Choose the kernel for your exact card

**The three OMEGA-family kernels are not interchangeable. Check your card before
installing an update.**

| Your cartridge | Kernel download | Update file | Status |
| --- | --- | --- | --- |
| EZ-FLASH OMEGA **Definitive Edition Rev. A or Rev. B** | [DSSMM 8.5.0](https://github.com/voluptuary/dssmm/releases/tag/v8.5.0) | `ezkernelnew.bin` | Stable release |
| **Original EZ-FLASH OMEGA** | [DSSMM 8.5.0 — OMEGA](https://github.com/voluptuary/dssmm/releases/tag/v8.5.0-omega) | `ezkernel.bin` | Experimental; not hardware-verified |
| Newer EZ-FLASH OMEGA **Definitive Edition B / BLUE** | [DSSMM 8.5.0 — BLUE](https://github.com/voluptuary/dssmm/releases/tag/v8.5.0-blue) | `ezbluekernel.bin` | Experimental; not hardware-verified |

**The older Definitive Edition Rev. B and the newer Definitive Edition B / BLUE
are different cards.** Use only the kernel and supporting SYSTEM files intended
for your model, and follow its release instructions.

> [!WARNING]
> **The Original OMEGA and BLUE ports have not been tested on physical hardware.**
> Installation, booting, games, saves, plugins, cheats/save states and NOR still
> need verification. BLUE’s sealed update image also needs updater verification.
> **Use these experimental builds with caution and at your own risk.**
> Back up the SD card and saves; avoid powering off during updates or writes.

## EZ-FLASH AIR (experimental)

**[Download DSSMM 8.5.0 — AIR](https://github.com/voluptuary/dssmm/releases/tag/v8.5.0-air)**
(`ezairkernel.bin`) for EZ-FLASH AIR only. This is a prerelease package and has
not been tested on physical hardware.

Software and emulator checks passed, but installation, boot, saves, plugins,
NOR timing and the update itself remain physically unverified. Back up the
complete SD card and saves first, and do not interrupt any update, save or NOR
operation. See the [AIR package and image workflow](ezfair/docs/image-bin-framework.md)
for the pinned asset layout and local package steps. This package is not
compatible with OMEGA-family cards. GB/GBC support uses the separate
[Satoru v2.0 bundle](https://github.com/voluptuary/dssmm/releases/download/v8.5.0-air/ezair-satoru-bundle.zip); extract it to the SD card root.

## SuperCard and SuperChis

**[Download SuperFW 8.5.0 (Build 2565)](https://github.com/voluptuary/dssmm/releases/tag/v8.5.0-superfw)**
for **SuperChis/SuperChis Prime**, **SuperCard SD** or **SuperCard Lite**. Choose
the file for your exact card. The optional folder-art pack is included.

This developing port adds DS Style backgrounds, horizontal/vertical artwork
carousels, grouped settings, custom folder art and a Start screen with last-played
artwork and a 12/24-hour clock. Choose a DSSMM font, theme, accent and top-bar color.
Settings save when you leave their menu; artwork, settings, saves and plugins
live under `SYSTEM`.

Chis also supports an artwork carousel for its NOR library. When selecting a GBA
game, use the D-pad to choose loading or writing to NOR; replacing games requires
confirmation. Hardware-specific features stay with the cards that support them.
Prime has no hardware RTC or rumble, so themes switch manually.

8.5.0 is software-qualified for SD/Lite/Chis (Build 2565). No board-specific
physical qualification has been recorded for 8.5.0; SD and Lite remain physically unqualified. Only SuperChis Prime v1.0 has historical hardware
testing. Full EZ-FLASH menu parity and plugin compatibility are still in
progress. Read the release’s known issues, back up saves/current firmware and
follow [SuperFW’s installation and recovery guide](https://superfw.davidgf.net/docs/install/flash/).
These files are for SuperCard-family hardware, not OMEGA-family cards.

### Make and add artwork

1. Open [DS Style Card Companion (DSSCC)](https://github.com/voluptuary/dsscc/releases/latest),
   choose **Custom Pack → Scan SD Card…** (Custom Art in older versions), and
   select the SD-card root. Enable **Include Game Boy Advance files** if wanted,
   and choose both thumbnail sizes.
2. Check the images, select **Mirrored** output and choose **Build Pack**.
3. Copy the generated `IMGS` and `IMGS2` contents into `SYSTEM/IMGS` and
   `SYSTEM/IMGS2`, preserving subfolders.
4. On SuperFW, use **Start → Settings → Interface → Artwork** to choose Title
   or Box, then leave the submenu to save. Title is the default. **Start** opens
   the Start screen while browsing.
5. For folder pictures, extract the release’s `folder-art.zip` at the SD-card
   root and merge its `SYSTEM` folder. Keep your own same-named CUSTOM images
   if preferred.

SuperFW checks CUSTOM images first, then filename-matched artwork; Title mode
also supports GBA ROM-header artwork. Letter folders and custom folder pictures
are supported. See [artwork setup](superfw/docs/ARTWORK-SETUP.md) for examples
and troubleshooting; OMEGA-family owners can use their card’s guide below.

## GB/GBC games

The kernels use [Satoru](https://github.com/Excalica/Satoru) by Excalica for
Game Boy and Game Boy Color; Satoru is heavily based on MiGoomba by michyprima.
In development builds, AIR loads it from `/SYSTEM/PLUG`; SuperCard SD and
Lite retain built-in v1.20, and Chis and the OMEGA family embed v2.0.
Back up `.esv` saves before updating; old emulator save states are not guaranteed
compatible. Prefer in-game battery saves when moving between emulator versions.
Satoru is GPL-2.0; its corresponding source is vendored under `third_party/satoru`.

## Guides

For installation, mirrored artwork and optional emulator plugins, start with
the guide for your card family:

- [First-time setup: OMEGA family](docs/setup/omega-family.md)
- [First-time setup: EZ-FLASH AIR](docs/setup/ezflash-air.md)
- [First-time setup: SuperCard family](docs/setup/supercard-family.md)
- [Definitive Edition Rev. A/B](ezfomegade/README.md)
- [Original OMEGA](ezfomega/README.md)
- [Definitive Edition B / BLUE](ezfblue/README.md)
- [SuperFW artwork and SD setup](superfw/docs/ARTWORK-SETUP.md) · [SuperFW manual](https://superfw.davidgf.net/)
- [DS Style Card Companion](https://github.com/voluptuary/dsscc) for finding and preparing artwork

## Credits

DSSMM builds on the work of the following contributors:

- **Merkin** — Merkin's Mix development and maintenance, artwork and
  transparency support, refreshed splash screens and system icons, rendering
  optimizations, kernel fixes and the platform ports, with AI assistance.
- **FrankieT19** — the DS Style foundations, animated carousels and launch
  presentation, separately authored v8.0 interface and navigation refinements,
  and the Original OMEGA DS Style adaptation used as that port's foundation.
- **The EZ-FLASH team**, including **fengflash** and **Windirt Young** — the
  original kernel sources and hardware foundations, including the BLUE source.
- **Sterophonick** — SimpleLight, part of the custom-kernel foundation.
- **exploitz86** — remembered per-game cheat selections, cheat-menu row and
  collapsed-group handling, and localized setting labels.
- **SkillerCMP** — the collapsible cheat-group foundation and cheat, save-state
  and patch-system contributions in the upstream lineage.
- **aidiadayo** — Thai language support.
- **Excalica** — Satoru, the GPL-2.0 Game Boy/Game Boy Color emulator used by the
  kernels.
- **Kekun** — the font-header capitalization correction used for compatibility
  with case-sensitive build systems.
- **ChaN** — FatFs, the filesystem library used by the kernels.
- **GamingFanboy365** - PocketNES improvements.
- **Titney** - Argie video player foundation for GBAvid
- **Xinon232** - gbaSD used for file streaming from SD storage
- **michyprima** — MiGoomba, the GB/GBC emulator in DSSMM 8.4.0 and a foundation
  on which Satoru is based. MiGoomba builds on **Jaga / EvilJagaGenius**'s
  Jagoomba Color, **Dwedit**'s Goomba Color and **FluBBa**'s Goomba. Its upstream
  acknowledgments also credit **Minucce**, **Nuvie**, **Radimerry**,
  **Therealteamplayer** and **Endrift / mGBA**.
- **David Guillen Fandos (davidgfnet)** — author of SuperFW, maintained as a separate
  upstream project under `superfw/`; its source retains upstream licenses and credits.
- **Copilot, ChatGPT, and Claude** — contributions to interface integration, testing and
  release documentation. Other AI-assisted development work
  is recorded in the project history.

Thank you also to the upstream component authors, artwork/tool contributors,
and everyone who has tested builds and reported problems. The platform
[credit records](CREDITS.md) retain detailed attribution and provenance.

The repository includes the [Apache License 2.0](LICENSE). Component licenses and
third-party notices, including the GPL-2.0 text for Satoru, are collected in
[LICENSE](LICENSE). Individual components retain their own licenses and
attribution notices.

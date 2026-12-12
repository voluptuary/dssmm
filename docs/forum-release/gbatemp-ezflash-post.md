[Release] DS Style Merkin's Mix (DSSMM) Kernel for the EZ-FLASH OMEGA / OMEGA DE / BLUE

⚠ READ THIS FIRST — PICK THE EXACT FILE FOR YOUR CARD ⚠

There are three different cards in the OMEGA-DE family and three different files. Using another model's file can break your cartridge:

- EZ-FLASH OMEGA Definitive Edition Rev. A/B → ezkernelnew.bin (release v8.5.0)
- EZ-FLASH OMEGA (original, 2019) → ezkernel.bin (release v8.5.0-omega)
- EZ-FLASH OMEGA Definitive Edition B / BLUE (newer) → ezbluekernel.bin (release v8.5.0-blue)

The Definitive Edition Rev. A/B build is the primary, hardware-tested lane. The Original OMEGA and BLUE builds are software/emulator tested only — no physical confirmation on those cards yet — so updating those two is at your own risk. No warranty is offered by the developer: if it breaks your cartridge, your saves, or anything else, that is entirely your own risk.
Back up the SD card and your .esv saves first, and never interrupt a write or update.

DSSMM for the EZ-FLASH OMEGA family — an alternative kernel

This is an unofficial alternative kernel/menu for the EZ-FLASH OMEGA Definitive Edition Rev. A/B, the original EZ-FLASH OMEGA and the newer OMEGA DE B / BLUE, built from FrankieT19's DS Style (Merkin's Mix) foundation (the v7.5 base and v8.0 UI work) and continued here. It is not made by EZ-FLASH Team, and it is not an official update.
All testing so far is a mix of on-hardware use (Definitive Edition Rev. A/B) and emulator-only fixtures (Original OMEGA and BLUE have not run it on real cards yet). See the warning at the top.

AI wrote all of this so... sorry if it's weird. I made a few edits to make it not so bad.

What's new in 8.5.0 compared to 8.4.3

Built-in emulators — no separate plugin files needed (a user plugin in /SYSTEM/PLUG still wins per extension)

- Built-in PCEAdvance 7.7.3 for PC Engine/TurboGrafx-16 (.pce)
- Built-in Satoru v1.02 for Game Boy and Game Boy Color (.gb and .gbc) replacing MiGoomba so save files are not cross compatible and need to be converted. My DSSCC app can do this. I did make some modifications to Satoru also those being: L+R opens the menu which is text based instead of icons, and tap L → Fullscreen, tap R → Native just like on a real GBA!
- Built-in S8GBA for SEGA 8-bit Master System, Game Gear, SG-1000, SC-3000 and ColecoVision (.sms, .gg, .sg, .sc, .col). Some SEGA systems need user-supplied BIOS files to boot games.
- Built-in PocketNES 9.99 for Nintendo Entertainment System (.nes) built off of the continued work by GamingFanboy365
- Built-in Atari 2600 v0.3.15 for Atari 2600 (.a26)
- Built-in NGPGBA is now v0.6.3 with some added game compatability and fixes (.ngp, .ngc)
- Built-in GBAvid v1.0.3 a video player that will play large converted files (tested up to 2GB) directly from anywhere on your SD card. Built off of the work by Titney and their Argie video player. (.agv)
- Built-in GBAmp3 v1.0.0 an MP3 player that can directly play 16000Hz 64kbps mono MP3's at full speed. You can directly convert existing MP3's to this format with this converter (https://github.com/voluptuary/pogo.gba/blob/main/gbamp3/exe/GBAmp3%20Re-encoder.exe).
- Built-in Image Viewer v1.0.3 supporting various image files (.bmp, .jpg, .gif, .png)
- Added system icons for most of the previously unsupported game files.

The menu (carried over from 8.4.3 and earlier)

- DS Style Start screen with last-played/Favourites panel, SD Card and NOR tiles and a Settings tile; SELECT cycles the panel source.
- List, List + Art and horizontal/vertical carousels; Title/Box artwork with mirrored, header-code, nested NOR and CUSTOM folder art, marked transparency, side previews, configurable borders and rounded corners (including CUSTOM Only), favorites, recents and last-played startup.
- Themes, accent colors, customizable launcher/Start layouts, multilingual settings/help, Thai/Chinese support, text/Markdown viewer, Clean list, wrap scopes, 12/24-hour clocks and hidden-system controls.
- Optional remembered cheats (off by default), kernel installation from /SYSTEM/KERNELS, and faster artwork rendering/indexed lookup.

New fixes in 8.5.0

- Fixed the boot SD-card init failure screen showing overlapping, unreadable text over the splash warning.
- Fixed a cheat-file parsing edge case where a previous entry's leftover text could leak into the next value, a slow folder sort on large directories (DE and Original OMEGA), and a save-type table bound that could misclassify games if the database grows; corrected the Mario Kart: Super Circuit (AMRE) save type from EEPROM to SRAM 32K.
- Large .agv video files now stream from the SD card instead of failing (part of the GBAvid bullet above).

Model notes

- Definitive Edition Rev. A/B: the primary lane; this is the build to use if you have this card.
- Original OMEGA: hardware-untested. Native/plugin combinations remain limited to 32 MiB, NOR deletion keeps the newest-title restriction, and flash polling / metadata power-loss limits remain.
- BLUE: hardware-untested. The image is a stock-size, firmware-free file with a full-image seal — FPGA/firmware updates still require the official BLUE kernel, and physical validation is outstanding. Use the official kernel's update flow to install it.

Start-to-finish guide

Before you start

- Check the label on your cartridge and match it to the list at the top. If it says any other model (AIR, SuperCard, etc.) or you are not sure, stop here — each file in this thread is for one exact model only.
- A PC with a working card reader (or USB microSD adapter).
- A Game Boy Advance, Game Boy Advance SP, or Nintendo DS Lite, with fresh batteries or mains power. Never start an update on low batteries.

Downloads (pick exactly your model)

- DE Rev. A/B: https://github.com/voluptuary/dssmm/releases/tag/v8.5.0
- Original OMEGA: https://github.com/voluptuary/dssmm/releases/tag/v8.5.0-omega
- BLUE: https://github.com/voluptuary/dssmm/releases/tag/v8.5.0-blue

Install

1. Back up the SD card and saves first.
2. DE Rev. A/B / Original OMEGA: copy ezkernelnew.bin (DE) or ezkernel.bin (Original OMEGA) to the SD card root and boot the cartridge — it installs itself. Do not power off during the update.
3. BLUE: copy ezbluekernel.bin to the SD card and install it with the official BLUE kernel's update option (the image is firmware-free and seal-checked). FPGA/firmware updates still require the official kernel.
4. Optional: extract folder-art.zip (attached to each release) onto the SD card, preserving its SYSTEM folder layout, for the full title/box artwork pack.

If something goes wrong

- Black screen / nothing boots after an update started: power off and stop. Do not keep power-cycling. Put the microSD card back in your PC, restore your backup (delete the new kernel .bin from the root and copy the backed-up one back, or restore the whole card), safely eject and power on. You should be back on your previous kernel.
- Still boots the old menu: power off and check on your PC that the .bin file is in the card root with exactly the right name for your model (not in a folder, not .bin.txt). Recopy it and wait for the copy to finish before ejecting. Then try again.
- Wrong-file error / damaged copy: power off and copy the file again (or restore the backup) — a damaged copy or the wrong model's file is the usual cause.
- The cartridge shows nothing at all after an interrupted update: power off and stop — don't keep retrying. Ask in the release thread before trying anything else.

Credits & notes

Thanks to FrankieT19 for the DS Style foundation (the v7.5 base and v8.0 UI work); to EZ-FLASH for the original kernels and multi-game lineage; and to Sterophonick, exploitz86 (remembered cheats, with collapsible groups originating with SkillerCMP), aidiadayo, Kekun and ChaN (FatFs). Emulator lineage: Excalica (Satoru), Dwedit and GamingFanboy365 (PocketNES), FluBBa (PCEAdvance, S8GBA, GBAvid, NGPGBA lineage), Titney (Argie video player base for GBAvid), michyprima (earlier MiGoomba), Jaga / EvilJagaGenius, and the other emulator authors. Merkin Mix artwork and port work is maintained by Merkin / voluptuary. Full credits and licenses: CREDITS.md in each release's source.
This project was developed with AI assistance.

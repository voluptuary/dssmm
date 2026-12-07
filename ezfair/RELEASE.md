[SIZE=7][B][COLOR=red]⚠ WARNING — READ THIS FIRST ⚠[/COLOR][/B][/SIZE]

[B][COLOR=red]This kernel has NOT been tested on real EZ-FLASH AIR hardware.[/COLOR][/B]

[B][COLOR=red]Updating your cartridge with it carries a real risk of bricking your flashcard.[/COLOR][/B]

[B][COLOR=red]No warranty is offered by the developer. If it breaks your cartridge, your saves, or anything else, that is entirely your own risk.[/COLOR][/B]

[B]If you are not comfortable with that, stop reading now and keep your stock kernel.[/B] Everything below (features, walkthroughs, and the install guide) is provided for people who understand and accept that risk.

[IMG]https://raw.githubusercontent.com/voluptuary/dssmm/dssmm/docs/media/ezfair-carousels.gif[/IMG]
[IMG]https://raw.githubusercontent.com/voluptuary/dssmm/dssmm/docs/media/ezfair-menus.gif[/IMG]

[B][SIZE=6]DSSMM for EZ-FLASH AIR — an alternative kernel[/SIZE][/B]

This is an unofficial alternative kernel/menu for the retail [B]EZ-FLASH AIR[/B], built from EZ-FLASH Team's own AIR kernel source with DS Style (Merkin's Mix) menus, artwork and behaviour ported over from the EZ-FLASH OMEGA Definitive Edition kernel. It is [B]not[/B] made by EZ-FLASH Team, and it is [B]not[/B] an official update. Do not use files for any other EZ-FLASH model (OMEGA, OMEGA DE, BLUE, etc.) on an AIR — this package is AIR-only.

All testing so far is emulator-only (mGBA fixtures). No physical AIR cartridge has run this kernel. See the warning at the top.

[B][SIZE=5]What's new compared to the stock AIR kernel[/SIZE][/B]

[B]Start screen & browsing[/B]
[LIST]
[*]DE-style Start screen: Last Played/Favourites panel with artwork thumbnail and wrapped game name, big SD Card and NOR Flash tiles, and a Settings tile. SELECT cycles the panel source (Last Played/Favourites), LEFT/RIGHT cycle favourite entries.
[*]SD browser tabs: L opens Recents, R opens Favourites, further L/R steps cycle through NOR and back. B returns to Start.
[*]Recents (last 10 games) and Favourites (up to 10, `/SYSTEM/FAVOURITE.TXT`) with staged, backup-protected history writes.
[*]Confirming the Start panel opens the game's folder with it selected. "Boot to Last game" can also open straight into the most recent game's directory.
[/LIST]

[B]Artwork views & carousels[/B]
[LIST]
[*]SELECT in the SD browser cycles Off / Title / Box artwork; START+SELECT toggles the carousel.
[*]Horizontal and Vertical carousels for SD and NOR (Title and Box), with DE's sliding four-slot motion, scaled side previews, and a Side size (Small/Equal) option.
[*]Mirrored artwork with DSSMM transparency (DST1): transparent Box margins show the background through.
[*]Custom folder art from artwork packs (`CUSTOM/<folder>.bmp`), with automatic fallback to the stock folder glyph.
[*]List view (List / List + art) with Art position (Top/Center/Bottom), Clean list name shortening, List folders (folders with no launchable files shown as a list), and Hide system files.
[*]NOR list and carousel show Title/Box artwork by game code, with the stock icon when no matching image exists.
[/LIST]

[B]Themes, accents & settings[/B]
[LIST]
[*]DE two-pane Settings (Interface / Games / Hardware / System / Help) with DE row geometry and navigation.
[*]Theme: Light, Dark and Auto (RTC-linked). Colour: all 16 DE accent colours. The Start and Settings headers generate their top-bar gradient from the selected accent, so colours apply everywhere, not just on one screen.
[*]Interface: Date & time editor (applied to the RTC), Language (English/Chinese), Clock format (12/24 hour), Theme, Color, View mode, nested View options (Thumbnails, Wrap list, Clean list, Animations, Art border, Rounded corners, List folders, Hide system files, Art position, Side size), Boot to (Start/SD/NOR/Recents/Favourites/Last game) and Start source.
[*]Games: Auto save toggle, Addons pane (Reset and Cheat), Boot mode (Menu/Clean/Addon — skip the file menu like DE), and a Quick start hotkey held at boot that launches the last played game in its last-used mode.
[*]Hardware: Mode B (Rumble/Link) and in-game RTC cycles, saved immediately.
[*]System: model/storage info, Open SYSTEM folder, Reset settings file.
[/LIST]

[B]Help, sounds & small things[/B]
[LIST]
[*]Help page with DE chrome, including an Online guides text topic. R in Help opens Recents.
[*]Menu sounds (Interface > Sounds, on by default).
[*]DE boot splash, DE Light page backgrounds, standardized top bars (clock rightmost, file counter/NOR free space centred).
[*]Extended Latin glyphs: accented filenames like `Café.GBA` draw correctly instead of fallbacks.
[/LIST]

[B][SIZE=5]Built-in emulators[/SIZE][/B]

[LIST]
[*][B]GB/GBC:[/B] built-in Satoru (Merkin's Mix v0.99-rc1, `ezflash` variant). Saves use the `.esv` path. Note: old Goomba savestate compatibility is unverified.
[*][B]NES:[/B] built-in PocketNES from the current pogo.gba main source, including its latest savestate/mapper/big-CHR fixes. No separate plugin file is needed for NES.
[*]Third-party PogoShell plugins in `/SYSTEM/PLUG/` (`.bin`/`.gba`/`.mb`/`.mbz`) are supported like on DE. Plugin execution on real hardware is untested (see warning).
[/LIST]

[B][SIZE=5]Fixes over stock behaviour[/SIZE][/B]

[LIST]
[*]Save writes are staged, verified and backup-replaced; failures are reported and the pending-save flag is kept, instead of losing the save silently.
[*]Save load failures are reported instead of booting the game anyway.
[*]Discarding a save at the prompt now warns first (START confirms).
[*]Cheat selections reset for each game.
[*]A failed NOR scan no longer wipes a populated NOR catalog; NOR installs verify the catalog entry was written.
[*]NOR deletion validates the catalog entry and allocation before erasing; cancelling a NOR format preserves the catalog and metadata.
[*]Mario Kart (AMRE) save type corrected to SRAM 32K (was mislabelled).
[*]The SD delete prompt now wraps and shows the full filename, and the top-bar clock only redraws when its text changes (no half-erased clock).
[/LIST]

[B]Honest differences from stock:[/B] a few stock-only tools (save history viewer, game search, the Tools menu, per-game emulator settings, Snezziboy, and the diagnostics page) are not present in this build, and the DE sleep hotkey is not available. Everything else above replaces the stock menus with the DS Style behaviour shown in the walkthroughs.

[B][SIZE=5]Beginner guide: updating a retail EZ-FLASH AIR from Windows — start to finish[/SIZE][/B]

Read the warning at the top again. If you still want to continue, work through the steps in order. Do not skip the backup.

[B]Before you start — checklist[/B]
[LIST]
[*]Your cartridge label says [B]EZ-FLASH AIR[/B]. If it says any other model (OMEGA, OMEGA DE, BLUE, etc.), or you are not sure, [B]stop here[/B] — this update is AIR-only and using it on another model can break the cartridge.
[*]A Windows PC with a working card reader (or USB microSD adapter).
[*]A Game Boy Advance, Game Boy Advance SP, or Nintendo DS Lite, with [B]fresh batteries or mains power[/B]. Never start an update on low batteries.
[*]The download for this release: a single file named [B]`ezairkernel.bin`[/B]. If your browser downloads it inside a `.zip`, unzip it first and keep the name exactly `ezairkernel.bin`.
[/LIST]

[B]Check the file you downloaded[/B]
[LIST]
[*]The name must be exactly [B]`ezairkernel.bin`[/B] — not `ezairkernel.gba` (that is only part of the update and will not work by itself) and not `ezairkernel.bin.txt`.
[*]It should be roughly [B]2.1 MB[/B]. If it is only a few hundred KB, you have the wrong file — stop and re-download.
[/LIST]

[B]Step 1 — Back up the whole card (do not skip this)[/B]
[LIST]
[*]Put the microSD card in your PC's card reader.
[*]Open [B]This PC[/B] in File Explorer. Your microSD card appears as a new drive letter (e.g. `E:`). [B]Double-check it is the microSD drive and not your Windows drive (usually `C:`)[/B] — you should see your folders such as `SYSTEM` inside it.
[*]Make a new folder on your PC, e.g. `AIR backup`, in your Documents folder.
[*]Open the microSD drive, select everything (Ctrl+A), copy (Ctrl+C), open the backup folder and paste (Ctrl+V).
[*][B]Wait until the copy finishes completely.[/B] Then open the backup folder and check your `SYSTEM` folder and at least one game/save file are really in there. This backup is your way back to the stock kernel and it keeps your saves safe. Leave the card plugged in for the next steps.
[*]Do not format the card at any point in this guide. If Windows ever asks "You need to format the disk before you can use it", click [B]Cancel[/B], eject the card, and ask in the release thread instead.
[/LIST]

[B]Step 2 — Turn on file extensions (so you can see the real filename)[/B]
[LIST]
[*]In File Explorer, click the [B]View[/B] tab at the top.
[*]Tick [B]File name extensions[/B].
[*]Now filenames show their ending, e.g. `ezairkernel.bin`. (If your downloaded file shows as `ezairkernel.bin.txt`, it is wrong — delete the `.txt` ending before using it.)
[/LIST]

[B]Step 3 — Copy the update file onto the card[/B]
[LIST]
[*]Find the downloaded [B]`ezairkernel.bin`[/B] on your PC (usually in your Downloads folder).
[*]Copy it (Ctrl+C).
[*]Open the microSD card drive again (check the drive letter and that you can see the `SYSTEM` folder — that confirms it is the right drive), then paste (Ctrl+V) [B]in the root of the card[/B] — the top level, next to your folders. Do not put it inside a folder, and do not rename it.
[*]If Windows asks whether to replace a file with the same name, choose [B]Replace[/B]. (Your backup from Step 1 keeps the old copy safe.)
[*][B]Wait until the copy progress bar finishes completely[/B] before ejecting the card. Then look in the card root and confirm `ezairkernel.bin` is really there with exactly that name.
[/LIST]

[B]Step 4 — Remove the card safely and put it in the cartridge[/B]
[LIST]
[*]Close any File Explorer windows showing the card.
[*]In File Explorer, right-click the microSD drive and choose [B]Eject[/B] (or use the "Safely Remove Hardware" icon in the system tray). Wait for Windows to say it is safe to remove, then take the microSD card out of the reader.
[*]Push the microSD card into the slot on the EZ-FLASH AIR cartridge until it sits fully in place. Don't force it — if it does not go in easily, stop and check the orientation.
[*]With the console [B]switched off[/B], put the cartridge into your console.
[/LIST]

[B]Step 5 — Power on and (if asked) confirm the update[/B]
[LIST]
[*]Turn the console on with fresh batteries / mains power.
[*]One of two things happens:
[*]Either the console boots straight into the menu (skip to Step 6), or it first shows a [B]"Rev.Air FIRMWARE UPDATE"[/B] screen with your current version, the version it will update to, [B]Press [A] to update[/B] and [B]Press [B] to cancel[/B]. This is the cartridge's own FPGA firmware update prompt — it is part of the stock update mechanism and the updated firmware is included in this package. Seeing it is normal the first time.
[*]If you see that screen and you are sure you want to update, press [B]A[/B]. If you don't want it, press [B]B[/B] to cancel — cancelling just boots normally and changes nothing.
[*]If the screen instead says [B]"check crc32 error!"[/B], the file on the card is corrupt or the wrong file. Press [B]B[/B] to return, power off, and go back to Step 3 with a fresh copy (or restore your backup as described below). Do not press A on an error screen.
[*][B]During the update a progress percentage counts up. Do not turn the console off, do not take the cartridge or microSD card out, and do not touch anything until it finishes.[/B] Interrupting this step is the main way to brick the cartridge.
[*]When it finishes it says [B]"update finished, power off manual"[/B]. Turn the console off yourself, wait a few seconds, then turn it on again.
[/LIST]

[B]Step 6 — Check it worked[/B]
[LIST]
[*]You should see the DS Style Start screen: a last-played panel with artwork and game name, and SD Card / NOR Flash tiles.
[*]Try the basics: START opens Start from the browser and B returns; SELECT cycles Off/Title/Box artwork in the SD browser; START+SELECT toggles the carousel.
[*]Launch one game you know works on the stock kernel, then power off and on again to confirm the menu still boots and your save is still there.
[*]Leave `ezairkernel.bin` in the root of the card afterwards — the cartridge loads this kernel file from there when it powers on, so don't delete it. Keep your PC backup until you are fully satisfied.
[*]Optional cover art: put your own `.gba` files in folders, and Title art (120×80 BMP) in `SYSTEM/IMGS` and Box art (80×80 BMP) in `SYSTEM/IMGS2`, following the folder structure of your ROMs — see the walkthroughs at the top.
[/LIST]

[B]If something goes wrong[/B]
[LIST]
[*][B]Black screen / nothing boots after the update prompt started:[/B] power off and stop. Do not keep power-cycling. Put the microSD card back in your PC, restore your Step 1 backup onto the card (delete the new `ezairkernel.bin` from the root and copy the backed-up one back, or restore the whole card), safely eject, and power on. You should be back on the stock kernel.
[*][B]Still boots the stock-looking menu:[/B] power off and check on your PC that `ezairkernel.bin` is in the card root with exactly that name (not in a folder, not `.txt`). Recopy it, wait for the copy to finish, eject safely, and try again.
[*][B]"check crc32 error!" screen:[/B] press B to return, power off, and copy the file again (or restore the backup) — the copy on the card is damaged or is the wrong file.
[*][B]Windows says you need to format the drive:[/B] click Cancel. Never format during this process — formatting erases your games and saves. Eject the card and ask in the release thread.
[*][B]The cartridge shows nothing at all after an interrupted update:[/B] power off and stop — don't keep retrying. Ask in the release thread before trying anything else.
[/LIST]

[B][SIZE=5]For builders: making the update yourself, start to finish[/SIZE][/B]

The guide above installs a ready-made [B]`ezairkernel.bin`[/B]. If you are building it from this repository instead (git + devkitARM toolchain + Python 3 with Pillow + make — the repository devcontainer provides all of these), work through these steps from the repository root. The output at every stage is the same single update file you then install with the Windows steps above: [B]`ezairkernel.bin`[/B]. Note the intermediate `ezairkernel.gba` by itself is [B]not[/B] the update file.

[B]Standard DSSMM package[/B]
[LIST]
[*]Clone the repository and go to its root: `git clone https://github.com/voluptuary/dssmm.git && cd dssmm`
[*]Build the package: `make -C ezfair package`
[*]Output: `ezfair/build-package/ezairkernel.bin` — the DSSMM skin generated on the pinned upstream asset base. If the pinned base is not available locally the packager downloads it; for offline builds set `AIR_UPSTREAM=/path/to/stock/image.bin` or place the pinned file at `ezfair/.upstream/image.bin`.
[*]Check the output file exists with exactly that name (roughly 2.1 MB), then install it with the Windows steps above.
[/LIST]

[B]Custom update with a recompiled image.bin[/B]
[LIST]
[*]`make -C ezfair image-theme` — generate the DSSMM-themed base image at `ezfair/build-image/image.bin` (add `AIR_UPSTREAM=/path/to/stock/image.bin` for offline use).
[*]`make -C ezfair image-extract AIR_ASSETS=build-image/image.bin` — export the editable PNGs and `colors.json` into `ezfair/build-image/image/`. (Without `AIR_ASSETS` it exports the pinned stock image instead.)
[*]Edit those PNGs and `colors.json`. Keep every region at its fixed size and never edit the FPGA (LX16) region — the tools preserve and verify the pinned tail.
[*]`make -C ezfair image-build` — rebuild `ezfair/build-image/image.bin` from your edits.
[*]`make -C ezfair image-verify` — verify the rebuilt image (size, layout and LX16 tail). Do not continue if this fails.
[*]`make -C ezfair package AIR_ASSETS=build-image/image.bin` — assemble the final `ezfair/build-package/ezairkernel.bin` from the recompiled assets. The packager validates the GBA header, payload boundary, asset size and LX16 hash before writing the output, and rejects a custom image whose tail does not match the pinned bytes.
[*]Install the produced `ezairkernel.bin` with the Windows steps above.
[/LIST]

Do not use the upstream `build.bat` / `Link_kernel_image.exe` flow for this package — the DSSMM packager assembles the update itself and performs the LX16 validation described above.

---

[URL=https://github.com/sponsors/voluptuary][IMG]https://img.shields.io/badge/Sponsor-voluptuary-%23EA4AAA?style=flat&logo=github-sponsors[/IMG][/URL]

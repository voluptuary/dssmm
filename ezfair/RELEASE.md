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
[*]APPROPRIATE[/LIST]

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

[B][SIZE=5]Beginner guide: updating a retail EZ-FLASH AIR from Windows[/SIZE][/B]

Read the warning at the top again. If you still want to continue:

[B]What you need[/B]
[LIST]
[*]A retail [B]EZ-FLASH AIR[/B] cartridge (not any other EZ-FLASH model).
[*]Its microSD card, and a Windows PC with a card reader (or a USB microSD adapter).
[*]The download for this release: one file named [B]`ezairkernel.bin`[/B]. Nothing else needs to be downloaded.
[*]A Game Boy Advance, Game Boy Advance SP, or Nintendo DS Lite to test in afterwards, with fresh batteries (or plugged into mains power). [B]Do not start an update on low batteries.[/B]
[/LIST]

[B]Step 1 — Back up everything (do not skip this)[/B]
[LIST]
[*]Put the microSD card in your PC's card reader.
[*]Open [B]This PC[/B] in File Explorer and open the microSD card drive.
[*]Make a new folder on your PC, e.g. `AIR backup`, in your Documents folder.
[*]Select everything on the card (in File Explorer press Ctrl+A) and copy it into the backup folder (Ctrl+C, then Ctrl+V in the backup folder).
[*][B]Wait until the copy finishes completely[/B] before removing the card. This backup is your way back to the stock kernel and it keeps your saves safe.
[/LIST]

[B]Step 2 — Turn on file extensions (so you can see the real filename)[/B]
[LIST]
[*]In File Explorer, click the [B]View[/B] tab at the top.
[*]Tick [B]File name extensions[/B].
[*]Now filenames show their ending, e.g. `ezairkernel.bin`. (If your file shows as `ezairkernel.bin.txt`, it is wrong — delete the `.txt` ending.)
[/LIST]

[B]Step 3 — Copy the update file onto the card[/B]
[LIST]
[*]Find the downloaded [B]`ezairkernel.bin`[/B] on your PC (usually in your Downloads folder).
[*]Copy it (Ctrl+C).
[*]Open the microSD card drive and paste it (Ctrl+V) [B]in the root of the card[/B] — the top level, next to your folders. Do not put it inside a folder, and do not rename it.
[*]If Windows asks whether to replace a file with the same name, choose [B]Replace[/B]. (Your backup from Step 1 keeps the old copy safe.)
[*]Leave the file there afterwards. The cartridge loads this kernel file from the root of the card when it powers on, so don't delete it after updating.
[/LIST]

[B]Step 4 — Remove the card safely[/B]
[LIST]
[*]In File Explorer, right-click the microSD drive and choose [B]Eject[/B] (or use the "Safely Remove Hardware" icon in the system tray).
[*]Wait for Windows to say it is safe, then take the microSD card out of the reader.
[*]Push the microSD card into the slot on the EZ-FLASH AIR cartridge until it sits fully in place. Don't force it.
[*]Put the cartridge into your console.
[/LIST]

[B]Step 5 — Power on and (if asked) confirm the update[/B]
[LIST]
[*]Turn the console on with fresh batteries / mains power.
[*]The card may first show a [B]"Rev.Air FIRMWARE UPDATE"[/B] screen with your current version, the version it will update to, [B]Press [A] to update[/B] and [B]Press [B] to cancel[/B]. This is the cartridge's own FPGA firmware update prompt — it is part of the stock update mechanism and is included in this package.
[*]If you see that screen and you are sure you want to update, press [B]A[/B]. If you don't want it, press [B]B[/B] to cancel.
[*][B]During the update a progress percentage counts up. Do not turn the console off, do not take the cartridge or microSD card out, and do not touch anything until it finishes.[/B] Interrupting this step is the main way to brick the cartridge.
[*]When it finishes it says [B]"update finished, power off manual"[/B]. Turn the console off yourself, wait a few seconds, then turn it on again.
[*]If no update prompt appears, that is also normal — it means the cartridge's internal firmware is already at the included version. The console should boot straight into the menu in the walkthroughs above.
[/LIST]

[B]Step 6 — Check it worked[/B]
[LIST]
[*]You should see the DS Style Start screen with a last-played panel, SD Card and NOR Flash tiles.
[*]Press START in the SD browser to see Start, SELECT to cycle Off/Title/Box artwork, and START+SELECT to toggle the carousel.
[*]Put some of your own `.gba` files in a folder and artwork in `SYSTEM/IMGS` (Title, 120×80) and `SYSTEM/IMGS2` (Box, 80×80) BMP format if you want cover art — see the walkthrough GIFs above.
[/LIST]

[B]If something goes wrong[/B]
[LIST]
[*]Power off. Take the microSD card back to your PC.
[*]Restore: delete the new `ezairkernel.bin` from the card root and copy back the backed-up one from Step 1 (or restore the whole card from your backup).
[*]Safely eject, put the card back, and power on. You should be back on the stock kernel.
[*]If the cartridge shows nothing at all after an interrupted update prompt, power off and stop — don't keep retrying. Ask in the release thread before trying anything else.
[/LIST]

[B][SIZE=5]Credits & notes[/SIZE][/B]

Based on EZ-FLASH Team's AIR kernel (Apache-2.0). Game Boy/GBC emulation is Satoru (Merkin's Mix from pogo.gba), NES emulation is PocketNES (pogo.gba main), both built from source. Menu, artwork and behaviour ported from DSSMM for EZ-FLASH OMEGA DE. Full credits and licenses are in the repository.

This build is verified only in emulation (mGBA). Real-hardware behaviour — booting, saves, NOR writes, plugins, and the update itself — is untested. By installing it you accept the risk stated at the top.

[B][SIZE=5]For builders: making the update with a recompiled image.bin[/SIZE][/B]

The guide above installs a ready-made [B]`ezairkernel.bin`[/B]. If you are building from this repository instead (devkitARM environment), the update package is assembled from the GBA payload plus an `image.bin` asset segment whose pinned FPGA (LX16) tail is preserved and hash-checked:

[B]Standard DSSMM package[/B]
[LIST]
[*]From the repository root run: `make -C ezfair package`
[*]Output: `ezfair/build-package/ezairkernel.bin` (DSSMM skin generated on the pinned upstream asset base; the pinned base is downloaded if not available locally — for offline builds set `AIR_UPSTREAM=/path/to/stock/image.bin` or place it at `ezfair/.upstream/image.bin`).
[/LIST]

[B]Custom/recompiled assets[/B]
[LIST]
[*]`make -C ezfair image-theme` — generate the DSSMM-themed `build-image/image.bin` (add `AIR_UPSTREAM=/path/to/stock/image.bin` for offline use).
[*]`make -C ezfair image-extract AIR_ASSETS=build-image/image.bin` — export editable PNGs and `colors.json` to `ezfair/build-image/image/` (without `AIR_ASSETS` it exports the pinned stock image instead).
[*]Edit the PNGs/`colors.json` there. Region sizes stay fixed and the LX16 tail must remain the pinned bytes — the verifier rejects corrupted or mismatched tails.
[*]`make -C ezfair image-build` — rebuild `build-image/image.bin` from the edited assets.
[*]`make -C ezfair image-verify` — verify the rebuilt image (size, layout and LX16 tail).
[*]`make -C ezfair package AIR_ASSETS=build-image/image.bin` — assemble the final `ezfair/build-package/ezairkernel.bin` from the recompiled assets. The packager validates the GBA header, payload boundary, asset size and LX16 hash before writing the output; a custom image that fails the LX16 check is rejected.
[/LIST]

---

[URL=https://github.com/sponsors/voluptuary][IMG]https://img.shields.io/badge/Sponsor-voluptuary-%23EA4AAA?style=flat&logo=github-sponsors[/IMG][/URL]

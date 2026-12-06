# Showcase sample artwork

Original fictional game covers and title screens generated with the built-in image_gen tool for the README previews. The Game Boy Box sample has a square retail cover with a silver gray system sidebar. The NES Box sample keeps a 3:4 portrait cover centered on a transparent 80x80 canvas. Their separate 120x80 Title samples are landscape in-game title screens with no retail packaging or transparent margins. These are sample images, not released games or bundled emulator content. Prompts and source/thumbnail fingerprints are in prompts.json. The selected high-resolution source images are also kept in the ignored local `.release-assets/preview-source/` folder for deterministic thumbnail conversion.

## Sheet-cut pairs

Nine more fictional pairs — `<slug>-box.png/.bmp` (80×80, retail aspect
preserved, sheet background keyed transparent) and matching
`<slug>-title.png/.bmp` (120×80) — were cut from the owner-supplied
composite `media/art-sheet.png` by `cut_sheet.py` in this folder
(projection segmentation, flood-keyed backgrounds, DST1 BMPs). Brand
lettering on the source sheet (Nintendo, SEGA, Hudson, SNK credit lines)
is scrubbed to the surrounding background during the cut. `manifest.json`
indexes every pair with its source coordinates. These replace the earlier
script-generated consoles set, which has been removed.

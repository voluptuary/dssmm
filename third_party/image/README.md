# image — JPG/BMP/GIF/PNG viewer plugin for DSSMM (PogoShell)

Loads common image files and renders them on the GBA screen:
select an image in the kernel menu (or launch the plugin and pick
from its SD browser) and it opens fitted to the screen.

## Staging

The plugin binary is extension-named like every PogoShell plugin, so
stage one copy per supported extension in `SYSTEM/PLUG/`:

```text
SYSTEM\PLUG\jpg.gba
SYSTEM\PLUG\jpeg.gba
SYSTEM\PLUG\png.gba
SYSTEM\PLUG\gif.gba
SYSTEM\PLUG\bmp.gba
```

(all five are the same `image/plugin/image.gba` build). Images can
live anywhere on the card; the harness script stages them with
`PLUGIN_ALIASES=png,gif,bmp,jpeg` (see Build and test).

## Supported formats and limits

- **PNG** — all colour types, 1/2/4/8/16-bit samples, palette,
  tRNS transparency (composited over black), Adam7 interlace.
- **GIF** — 87a/89a, first frame only, global/local palettes,
  interlace, transparent index (composited over black).
- **BMP** — uncompressed 1/4/8/16/24/32 bpp (plus BI_BITFIELDS for
  16/32 bpp incl. V4/V5 headers), top-down and bottom-up.
- **JPEG** — baseline colour (4:4:4 / 4:2:2 / 4:2:0) and grayscale
  via picojpeg (public domain, vendored in `plugin/picojpeg.c`),
  with TJpgDec as fallback for files picojpeg rejects. Pictures
  at least 8x the screen in both dimensions decode via picojpeg's
  1/8-size reduce mode (much faster; zooming into them shows the
  reduced sampling). Progressive JPEGs show "UNSUPPORTED IMAGE
  FORMAT".

Downscaled/scrolled views skip discarded work where the format
allows: BMP seeks over invisible rows and (for sparse downscale
samples) reads only sampled pixels' bytes; PNG still inflates and
unfilters every row (filter dependencies) but converts only
sampled pixels of visible rows; the view sink also caches its
per-row sample position so per-pixel segment streams avoid
repeated divisions. GIF/JPEG decode paths are unchanged in this
respect (GIF palette conversion is a plain lookup; JPEG uses
picojpeg reduce mode above).

Files up to the standard PogoShell payload bound (14 MiB, the
kernel's appended-plugin limit) load either appended at launch or
streamed from SD. Images whose dimensions exceed what the GBA can
process (over 4096 px in either dimension, or over 6 megapixels)
show **"IMAGE TOO LARGE TO DISPLAY"** instead of rendering.

## Controls

| Keys | Action |
|---|---|
| (load) | Fit to screen, aspect preserved (never upscaled past native) |
| SELECT | Toggle fit / stretch-fill screen |
| A | Zoom in 2x per press, up to native resolution (1:1, rounded) |
| B | Zoom out 2x per press |
| D-pad | Scroll the image (when zoomed in) |
| L+R | Menu: Resume / Controls / About / Exit (back to the kernel) |

Zoom keeps the visible centre; scroll steps are 1/8 of the visible
image per press and clamp at the edges. While an image is rendering
a centred popup shows `RENDERING` with a spinner, percentage, and
progress bar — and **L+R works during rendering**: it aborts the
decode and opens the menu (Resume re-renders, Exit leaves). The fit
view stays cached in RAM, so SELECT fit/stretch toggles and
zooming back out to fit are instant; zooming in and scrolling
re-decode at the new view behind the popup.

## Layout

- `plugin/` — the plugin: `main.c` (entry/SD browser/menu/kernel
  exit, adapted from `gbavid/plugin/`), `img_*.c` decoders + view
  mapper (original code here, except TJpgDec), `sc_disk.c` (SuperCard
  SD data-path probe copied from gbavid), gbaSD/FatFs via
  `../../gbavid/gbaSD`.
- `make-test-images.py` — generates the synthetic test images
  (quadrant/gradient PNG/BMP/GIF/JPG incl. Adam7 interlaced PNG,
  oversize variants) into `work/image-test/`.
- `tests/` — host tests for the decoders + view mapper (128 checks,
  no GBA needed), plus a deterministic mutation fuzzer under
  ASan/UBSan (`tests/run-fuzz.sh [iterations]`; third-party decoders are
  ASan-only and the alignment check is excluded because GBA structs need
  only 4-byte alignment).

## Build and test

```sh
source work/offline/devkitpro/devkitarm.sh
bash image/tests/run-host-tests.sh     # host decoder/view tests
bash image/tests/run-fuzz.sh 8000       # sanitizer mutation fuzzing
make -C image/plugin                   # -> image/plugin/image.gba
python3 image/make-test-images.py

# Chis harness, appended launch per format:
PLUGIN_NAME=jpg PLUGIN_GBA=image/plugin/image.gba \
PLUGIN_ROM=work/image-test/quad.jpg \
TEST_FRAMES=4200 bash scripts/test-plugin.sh
# (repeat with png/gif/bmp/jpeg + their PLUGIN_NAME)

# All six kernel profiles (exFAT):
PLUGIN_NAME=jpg PLUGIN_GBA=image/plugin/image.gba \
PLUGIN_ROM=work/image-test/quad.jpg \
PLUGIN_ALIASES=png,gif,bmp,jpeg SIX_PROFILE_INCLUDE_CONTROL=0 \
SIX_PROFILE_FRAMES=5200 bash scripts/verify-six-profile-image.sh
```

Verified in the mGBA harnesses (2026-12-08):

- Host tests: 160 checks pass (all formats, fit/stretch/zoom/scroll
  views, palette/RGBA/16-bit/interlaced PNG, oversize rejection,
  progressive/grayscale JPEG rejection).
- Chis (SuperCard model): appended fit rendering for jpg/jpeg/png/
  gif/bmp (exact quadrant colours), SELECT stretch, A zoom to
  native, B zoom back out, D-pad scroll (both axes), L+R menu /
  Controls / About screens, menu Exit back to the kernel menu,
  "IMAGE TOO LARGE TO DISPLAY" for an oversize-dimension PNG and
  for an 18 MB noise PNG via the #34 full-path direct launch
  (merged firmware), and the SD browser (dummy launch → list →
  select quad.png).
- Six-profile exFAT gate passes; SuperFW SD/Lite/Chis captures show
  the full image. EZ-Flash DE/Omega/Blue render the full image on
  fat32 with the bundled kernels (the pinned vendor EZ kernels
  predate the DSSMM #32 exFAT fix and abort exFAT launches for all
  plugins — see `docs/provenance/ez-exfat-filetxn.md`), including
  SD-browser streaming and menu Exit back to the EZ kernel menu.

Physical card behavior remains `UNVERIFIED`.

## DSSMM vendoring

DSSMM copies this directory over `third_party/image`; keep it drop-in: self-contained build inputs, LF line endings, and no DSSMM-only edits inside the tree. The contract and the full switch list are in the pogo.gba repository's [`docs/provenance/dssmm-vendoring.md`](https://github.com/voluptuary/pogo.gba/blob/main/docs/provenance/dssmm-vendoring.md).

Build entry: `make -C image/plugin`.

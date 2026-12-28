# Background rendering and profiling

Ten stored Light/Dark streams use the DBR3 run-fill resource pack. Horizontal
draws use the grid stream and rebuild the caption frame before caching the page.
Each
16-bit token stores two4-bit palette indices and a run length of1–256 halfwords.
The decoder bounds each run against the remaining frame; DMA3 fills long runs,
and aligned halfword stores handle short tails. Background/scaler hot functions
run in IWRAM. Existing settled-frame and selected-image reuse remain unchanged.
No new image buffer or hardware driver is added.

The native font prefixes and header sizes remain byte-identical. DBR3 drops
7,008 bytes of duplicate Horizontal streams. The SD/Lite UPKR benefit is much
smaller; the Chis pack stores these bytes raw. Historically, retiring unused
QR Help streams reduces the appended blob from58652 to33320bytes and leaves
491520bytes in the rounded extended-font resource partition. Help now uses an
opaque framed panel. Build624 used DBR1/twelve backgrounds; historical validation
records still describe that released format. Firmware flash, EWRAM and the16KiB
minimum IWRAM stack are checked separately on every board.

## Measured fixture costs

Same stock mGBA0.10.1 vertical scene, explicit Light theme and DSSMM font:

| Rendering stage | Background cycles | Artwork cycles | Total cycles |
| --- | ---: | ---: | ---: |
| Original LZ fixture |700922|502309|1296968|
| Run-fill with DMA |310810|502309|906856|
| IWRAM hot functions (Build624) |184241|254317|532310|
| Exact remainder scaler |184241|147096|425089|

The remainder scaler replaces per-column/per-row division while preserving exact
integer sampling, fractional scaling and clipped edges. Its art cost is about42%
lower and total fixture cost about20% lower than624. These are synthetic ROM
fixture cycles, not physical firmware FPS: code/art mapping differs, and the
fixture lacks the firmware's selected-art hot cache and idle-frame reuse.

## 2026-12-02 responsiveness pass

The horizontal Title fixture measured **564,321 cycles/frame** at source
`7b4f04e` (206,455 background; 263,026 artwork). An opaque-image scaler fast
path and a measured background DMA crossover of 32 halfwords reduced the same
fixture to **533,758 cycles/frame** (185,954 background; 252,964 artwork), a
30,563-cycle / **5.4% reduction**. The identical count was observed on repeated
threshold-32 runs. The DMA threshold sweep was 4: 561,964; 8: 554,259; 16:
535,228; 32/64: 533,758; 128: 547,274; 256: 550,777. Threshold 32 was chosen
over 64 because it matches the best timing while using fewer CPU-filled runs.
Opaque/transparent output is checked by `test-artwork.sh`; the ten GBA background
images are compared pixel-for-pixel by `test-background-mgba.sh`.

These are render-path fixture measurements, not cartridge I/O or physical input
latency. They do show less CPU time spent drawing the menu while inputs are
polled between frames.

Reproduce counters:

```sh
PREVIEW_THEME=6 PREVIEW_FONT=1 PREVIEW_VERTICAL=1 PREVIEW_TIMING=1 \
  bash scripts/test-browser-preview-mgba.sh
python3 scripts/read-preview-timing.py build/mgba/browser-preview-0.png
```

Timing mode clears its debug rectangle before printing. The exact-glyph reader
avoids manual transcription ambiguity; dark counters require `--dark`. Timer
reads are absent when timing mode is disabled. No private BIOS or emulator patch
is needed.

## Correctness checks

- `test-artwork.sh`:132 fractional/clipped/transparency scenes compare every
  visible pixel and guard against the independent division formula.
- `test-dssmm-background.sh`: all ten decoded source frames and padding guards.
- `test-background-video-bus.py`: actual ARM embedded/standard/extended/missing-tag
  paths, read-only font assets and halfword video writes.
- `test-background-mgba.sh`: actual GBA DMA path in stock SDL mGBA under Xvfb;
  compares all38400 pixels and frame guards for each of ten scenes.
- `tests/test-preview-pixels.py`: standard-library PNG decoding and a chromatic
  artwork oracle, so gray background panels cannot be mistaken for artwork.

The shared PNG reader and glyph matching use no Pillow or OCR package. Keep any
private BIOS outside the repository/releases and document changes to the stock
emulator/harness setup in root local-development records.

## Shared settings/artwork workspace

The selected-image hot copy and the complete settings snapshot now share one
9600-byte, FIL-aligned GBA EWRAM union. The settings capacity stays8192 bytes and
the five authoritative artwork slots stay in cartridge SDRAM. A lease covers
settings parsing or the entire cooperative write/readback/rollback transaction.
While leased, the carousel reads its authoritative image instead of overwriting
the workspace. A generation change forces a fresh hot copy afterward, including
settings reads that did not start a save. Stable framebuffer pages remain valid.
No byte-parsed settings live on the cartridge bus, and the16KiB stack minimum is
unchanged. This recovers roughly8KiB main EWRAM before further menu additions.

Host checks interleave navigation with saves/failures and reject artwork access
while leased. The production carousel extraction tests unchanged scratch bytes
while busy and exactly one recopy when the generation changes; the ARM cartridge
bus model retains its no-byte/unaligned-store assertions. Native visual tests can
also exercise real linked FatFs settings IO while forcibly composing art:

```sh
DSSMM_PREVIEW_SAVE_CAROUSEL=1 DSSMM_PREVIEW_FONTS=1 DSSMM_NOR_SCENES="16 19" bash scripts/test-native-nor-carousel-mgba.sh
```

This opt-in mode uses a separate virtual SD/save fixture, requires observing an
active lease, reloads the persisted changed clock-format setting, and checks the
normal Title/Box focus/neighbor pixels. Bothfonts were checked locally; the
DSSMM-font pair is part of verify.sh. The standard mGBA 0.11.0/Xvfb setup adds no
BIOS, emulator patch, new dependency or physical SuperCard timing claim.

## 2026-12-23 motion-step and blitter pass

The carousel now advances exactly one trajectory step per rendered frame;
it previously advanced by elapsed VBlanks, which skipped intermediate
positions whenever a frame overran. The scaled-art pair loops are also
unrolled four pairs at a time. On the horizontal Title motion fixture at
`PREVIEW_OFFSET=128`, artwork cost dropped from 177,548 to 161,074 cycles
(-9.3%) and the total fixture from 454,031 to 437,557. These are synthetic
mGBA ROM fixture cycles, not physical firmware FPS or input latency.

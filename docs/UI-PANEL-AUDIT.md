# UI panel storage audit

Scope: OMEGA Definitive Edition Rev. A/B, Original OMEGA, BLUE, AIR, and
SuperFW SD/Lite/Chis. Unless noted otherwise, linked-symbol sizes are from the
builds preceding the popup change; resource and prototype sizes exclude new
renderer code, alignment, and final packaging.

| Lane / boards | Where the panels live | Best next space saving |
| --- | --- | --- |
| DE Rev. A and Rev. B | Shared kernel. The NOR dialogs were already mostly procedural. Non-NOR dialogs and some partial redraws still used the two built-in MENU backgrounds (8,760 linked bytes). | After MENU, share the NOR grid with the horizontal browser and draw its caption box. The two uncompressed horizontal images account for 153,600 linked bytes. |
| Original OMEGA | Same built-in Light/Dark panel pixels and linked sizes as DE, with its own kernel and cart I/O. | Apply the same horizontal reconstruction and verify Original's launch and redraw paths. |
| BLUE | Same built-in Light/Dark panel pixels and linked sizes as DE. The update is padded/sealed to the stock size. | Reclaim payload headroom inside the seal; do not count it as a smaller download. |
| AIR | Main dialogs, Start panels, and Help text are already drawn in code. The NOR format progress label still restores 13 rows from the 128×110 MENU slot. The stock `HELP` slot supplies vertical carousel art; `help_reserved` supplies horizontal art. | Match the procedural popup style and have format restore its own rows. Assets are outside the executable in a fixed-offset image segment; that change does not shrink the update or the kernel. |
| SuperFW SD | Mode 4. Info and Help topics share the procedural lined panel; Help's index shares the Settings background. Background streams are appended to the compressed font pack. | Compact the lined panel's row data. Measure the compressed pack and the linked firmware separately before counting any savings from replacing a background stream. |
| SuperFW Lite | Same UI/resource paths as SD, with a smaller flash limit. | Same change as SD; measure the Lite image independently. |
| SuperFW Chis | Same procedural Info/Help panel. Background streams are appended to the uncompressed extended font pack. | Compact the lined-panel data first to reclaim loaded EWRAM; Build 2443 had 176 bytes free at the linker limit. Reusing the grid for Horizontal would remove 7,008 bytes of art from the raw pack before code and alignment. |

## Implemented savings

| Kernel | Change | Before | After | Bytes saved |
| --- | --- | ---: | ---: | ---: |
| DE Rev. A/B | Procedural MENU | 1,967,992 | 1,958,808 | 9,184 |
| Original OMEGA | Procedural MENU | 1,961,904 | 1,952,688 | 9,216 |
| BLUE | Procedural MENU, development payload | 1,987,448 | 1,978,176 | 9,272 |
| DE Rev. A/B | Online Help link over the NOR grid | 1,958,808 | 1,940,288 | 18,520 |
| DE Rev. A/B | Repeating List stripes | 1,940,288 | 1,788,600 | 151,688 |

The DE Help popup reads “For help visit: github.com/voluptuary/dssmm”.
The detailed offline topics remain available. The List renderer keeps two
DMA-aligned rows per theme and no extra framebuffer. Native scene 11 compares
selection and scroll updates against an immediate full redraw in Light and
Dark, including independently checking exposed pixels through transparent,
rounded and bordered artwork. These results are software verification.
The final DE List verifier passed in 173 seconds and hosted run `52161582702`
passed. The Original OMEGA and BLUE popup verifiers passed locally in 140 and
137 seconds, respectively. The shared policy suite passed.

## SD/Lite compressed size

The SD/Lite pack was measured with the production font-plane transform and
UPKR level 9. Baseline: 12,449 compressed bytes. Removing just the Horizontal
streams produced 12,327 bytes; just List produced 12,436 bytes; both produced
12,313 bytes. Removing only the Settings streams produced 12,262 bytes
(187 bytes saved). These are resource-only measurements. The Horizontal/List
reduction of 136 bytes and the Settings reduction exclude new code and flash
alignment, so neither is likely to improve SD/Lite headroom meaningfully.

## Horizontal: one grid and a caption box

- Compared raw RGB555 pixels, not BMP headers. The three OMEGA-family
  kernels have identical built-in Horizontal pixels in both themes. In
  Light, `NOR` and `SD_HORIZONTAL` differ at 1,298 pixels, all within
  x=39–200 and y=112–157. AIR's packaged assets have the same 1,298 body
  differences plus 146 pixels in the baked header.
- Reconstructed the exact Light and Dark reference images using the
  corresponding SuperFW grid references. The same five row shapes matched
  all 38,400 RGB555 pixels in each theme: outer frame on rows 112/157,
  gap on 113/156, inner rules on 114/155, and alternating body runs on
  115–154. The narrow bevel at the left/right is part of the existing
  caption art and can be preserved.
- In the OMEGA-family kernels, the NOR-writing screen can already LZ-decode
  its 9,096-byte Light grid directly to VRAM. The browser also needs a
  background source for clipped restores, side-icon composites, and
  transparent/rounded artwork on every move. Use the same grid/caption
  composition for those paths; do not repeatedly decompress into the
  shared FatFs/read cache during motion. Keep the custom theme's independent
  artwork path and the procedural top-bar overlay.
- In SuperFW, compose the caption when the existing horizontal background
  cache is populated. The cache can still serve dirty rectangles on both
  Mode 4 pages. Use halfword writes and preserve the adjacent pixel at the
  odd left edge. AIR should retain its stock asset offsets and supplied
  asset compatibility; repurposing a fixed slot is a separate change.

## Other candidates

- **Color top bars:** DE, Original OMEGA, and BLUE already render the
  accent strips from `launcher_topbar_rows[16][19][2]` (1,216 linked
  bytes per kernel). The per-accent top-bar BMPs are source art; their
  full 240×19 pixel arrays are absent from the ELF. Removing those BMP
  files would not shrink the firmware. SuperFW also generates its bar
  colors at runtime. AIR's Start/Settings use a runtime gradient; the
  packaged browser images retain one baked Pale Blue strip for the
  fixed-layout bitmap path, not sixteen linked strips.
- **Color folder and GBA icons:** each OMEGA-family ELF still has 16
  copies of each 16×14 RGB555 icon (32 × 448 = 14,336 bytes). Compared
  corresponding pixels across all accents in all three lanes. The
  transparent mask is invariant, and unique cross-accent color tuples
  give one 8-class folder shape and one 66-class GBA shape. A shared
  index map and per-accent RGB555 palettes can reproduce the exact
  images in 2,648 data bytes with bit-packed maps, about 11.4 KiB less
  before code and alignment. Regenerate only when Color changes if a
  stable, budgeted pair of scratch icons can be reserved; otherwise
  benchmark the indexed blitter. Verify the selected-row transparent
  key and carousel scaling. AIR has one fixed image slot per icon;
  SuperFW uses single indexed sprites and palette colors, not per-accent
  RGB555 image copies.
- **Settings:** the OMEGA-family pair uses 18,360 linked bytes. A lossless
  row-template estimate (one index per row, 16-bit template offsets, and
  three bytes per RGB555 span) is 5,656 bytes before renderer code.
  Preserve the two panes and incremental text/arrow restores. SuperFW's pair
  is already 5,412 bytes in its run-length streams; the generic row template
  would be larger there.
- **Info/Help in SuperFW:** there is no dedicated body bitmap to remove.
  The shared profile is 1,048 linked bytes (two themes × 131 rows × four
  bytes), but has only six distinct rows per theme. Both themes use the
  same 131-row sequence of template indices. Reconstructing both profiles
  from one index map plus two sets of six templates matched all rows in
  179 data bytes, 869 fewer before code. The regular alternating interior
  rows and exceptions at y=42, 90, and 138 allow an even smaller description.
  This targets loaded EWRAM; SD/Lite flash savings depend on compression.
  The small SuperFW logo also serves the in-game menu.
- **Help and Start in the OMEGA-family:** Original OMEGA and BLUE still link
  18,524 bytes of Online Help artwork; DE now reuses the NOR grid. Ordinary
  help topics already use rendered text.
  Start's 18,564-byte pair mixes pane outlines and static graphics. Simple
  row templating nearly matches the compressed size for Start and loses for
  Help. Identify and preserve the distinct artwork before replacing
  either backdrop.
- **Browser List and Vertical:** each mode originally accounted for 153,600
  linked bytes across Light/Dark on DE, Original OMEGA, and BLUE. Every List
  pixel was reconstructed exactly from the absolute screen row: Light
  alternates RGB555 `0x739c`/`0x7fff` and Dark `0x0c63`/`0x0000`. The
  highlight, cached row, and clipped-art paths must all use that same row
  phase. In regression tests, compare the frame after moving selection and
  scrolling with a fresh redraw at the destination, including transparent
  artwork. Vertical needs additional geometry and a separate performance
  measurement at stock speed.

# UI panel storage audit

Scope: OMEGA Definitive Edition Rev. A/B, Original OMEGA, BLUE, AIR, and
SuperFW SD/Lite/Chis. Unless noted otherwise, linked-symbol sizes are from the
builds preceding the popup change; resource and prototype sizes exclude new
renderer code, alignment, and final packaging.

| Lane / boards | Implemented | Remaining candidates |
| --- | --- | --- |
| DE Rev. A and Rev. B | Shared kernel. Procedural popup and Info frame, repeating List rows, shared Horizontal/Vertical/NOR scanlines, and indexed accent icons. | Settings and Start still use lossless LZ77 backdrops. |
| Original OMEGA | The same visual sources as DE, with its own kernel and cart I/O. | Settings and Start still use lossless LZ77 backdrops. |
| BLUE | The same visual sources as DE. The update is padded and sealed to the stock size. | Future kernel reductions reclaim payload headroom inside the seal. |
| AIR | Procedural popup and Info frame. The stock `HELP` slot supplies vertical carousel art; `help_reserved` supplies horizontal art. The unused English-manual slot stores the indexed Info logos. | Assets occupy a fixed-offset segment. Removing a reference does not shrink the update or the kernel. |
| SuperFW SD | Mode 4. Info and Help share the compact lined panel. Horizontal builds the caption over the grid. | Measure the compressed pack and linked firmware separately; SD/Lite resources already compress well. |
| SuperFW Lite | Same UI/resource paths as SD, with a smaller flash limit. | Compare firmware alignment and board budgets independently. |
| SuperFW Chis | Same compact panel and Horizontal compositor; stores the extended resource pack raw. | Keep firmware flash and loaded EWRAM deltas separate. |

## Implemented savings

| Kernel | Change | Before | After | Bytes saved |
| --- | --- | ---: | ---: | ---: |
| DE Rev. A/B | Procedural MENU | 1,967,992 | 1,958,808 | 9,184 |
| Original OMEGA | Procedural MENU | 1,961,904 | 1,952,688 | 9,216 |
| BLUE | Procedural MENU, development payload | 1,987,448 | 1,978,176 | 9,272 |
| DE Rev. A/B | Online Help link over the NOR grid | 1,958,808 | 1,940,288 | 18,520 |
| DE Rev. A/B | Repeating List stripes | 1,940,288 | 1,788,600 | 151,688 |
| DE Rev. A/B | Shared carousel/NOR rows and indexed accent icons | 1,788,600 | 1,498,776 | 289,824 |
| Original OMEGA | Shared browser rows, icons, and Online Help | 1,952,688 | 1,492,624 | 460,064 |
| BLUE | Shared browser rows, icons, and Online Help | 1,978,176 | 1,518,624 | 459,552 |

On all four EZ-FLASH lanes, Settings → Info centers the themed EZ-FLASH
logo above the kernel version, board variant, and repository link. The board
row starts at y=96. Light uses the white-background logo with a black outline;
Dark uses the black-background logo with a white outline. DE also
displays the build number. Help retains its offline topics and About
credits. The List renderer keeps two
DMA-aligned rows per theme and no extra framebuffer. Native scene 11 compares
selection and scroll updates against an immediate full redraw in Light and
Dark, including independently checking exposed pixels through transparent,
rounded and bordered artwork. These results are software verification.
Original OMEGA and BLUE share the indexed icons and List, Horizontal, and
Vertical row sources with DE. AIR packages its Info logos without moving
the asset segment or changing the LX16/FPGA bytes. SuperFW aligns its five
Help topics with the other Settings lists on all three boards and shows the
repository link in About.

The Info and Help changes passed the hosted checks for
[DE](https://github.com/voluptuary/dssmm/actions/runs/52231680013),
[Original OMEGA](https://github.com/voluptuary/dssmm/actions/runs/52231682573),
[BLUE](https://github.com/voluptuary/dssmm/actions/runs/52231689372),
[AIR](https://github.com/voluptuary/dssmm/actions/runs/52232408890), and
[SuperFW](https://github.com/voluptuary/dssmm/actions/runs/52231641577).
Native mGBA captures checked SuperFW's Help list with both fonts in both
themes.

On DE, Top bar color and Accent color are independent and include Dark
and Light. Either redraws without a synchronous card write. The final
selection commits after 24 idle VBlanks, before another edit, or on exit.
The host oracle checks all eighteen top-bar transitions, backward wrap,
preserved top-bar glyphs, and legacy settings migration. On
SuperFW, A applies the forward action on Games and Hardware value rows, and
backup count wraps in both directions. Existing clock and confirmation
actions still open or confirm their editor.

## SuperFW compressed size

The SD/Lite pack was measured with the production font-plane transform and
UPKR level 9. Baseline: 12,449 compressed bytes. Removing just the Horizontal
streams produced 12,327 bytes; just List produced 12,436 bytes; both produced
12,313 bytes. Removing only the Settings streams produced 12,262 bytes
(187 bytes saved). These are resource-only measurements. The Horizontal/List
reduction of 136 bytes and the Settings reduction exclude new code and flash
alignment, so neither is likely to improve SD/Lite headroom meaningfully.

Build 2460 (`74acebcc`) was measured against Build 2443 (`f5de6c48`):

| Board | Loaded EWRAM before → after | Flash image before → after | Remaining flash headroom |
| --- | ---: | ---: | ---: |
| SD | 235,856 → 235,328 | 480,256 → 480,768 | 43,520 |
| Lite | 236,168 → 235,624 | 480,256 → 480,256 | 27,648 |
| Chis | 256,848 → 256,368 | 2,079,232 → 2,079,232 | 17,920 |

The SD/Lite font pack went from 12,449 to 12,327 compressed bytes. The linked
compressed firmware and package alignment offset that gain on flash. Chis
now has 656 bytes of EWRAM headroom, up from 176 bytes. The existing fixed
NOR offsets keep its final image size unchanged.

Local verifiers passed: DE 179s, Original OMEGA 140s, BLUE 145s, AIR 220s,
and SuperFW SD/Lite/Chis 451s. Hosted lane runs passed: DE `52167820324`,
Original OMEGA `52193283914`, BLUE `52193588062`, AIR `52192990290`, and
SuperFW `52193473086`. The linked SuperFW mGBA replay compared every
Horizontal and Vertical pose with a fresh redraw using transparent,
rounded, bordered artwork.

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
- The OMEGA-family kernels store one pool of contiguous RGB555 rows for the
  NOR grid and both carousel layouts. Full draws, clipped restores, side-icon
  composites and transparent/rounded motion use the same row source. There
  is no decoded framebuffer in the FatFs/read cache. Custom theme artwork
  still uses the bitmap path, and the top bar remains procedural.
  The 78-row pool expands to all 38,400 original pixels per page and
  theme. Vertical keeps its original art backdrop and is not a popup.
- In SuperFW, compose the caption when the existing horizontal background
  cache is populated. DBR3 stores the grid once and removes 7,008 raw bytes of
  duplicate streams. The cache still serves dirty rectangles on both
  Mode 4 pages. The ARM oracle checks exact pixels and halfword writes,
  including preservation of adjacent pixels at the odd left edge. AIR retains
  its stock asset offsets and supplied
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
- **Color folder and GBA icons:** each OMEGA-family ELF formerly stored 16
  copies of each 16×14 RGB555 icon (32 × 448 = 14,336 bytes). Compared
  corresponding pixels across all accents in all three lanes. The
  transparent mask is invariant, and unique cross-accent color tuples
  give one 8-class folder shape and one 66-class GBA shape. A shared
  index map and per-accent RGB555 palettes can reproduce the exact
  images in 2,648 data bytes with fully bit-packed maps. The implementation
  uses a byte per GBA pixel and two folder indices per byte to keep palette
  lookup simple. It regenerates one pair of aligned scratch icons when the
  new Color is first used. AIR has one fixed image slot per icon;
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
  from one index map plus two sets of six templates now matches all rows in
  179 data bytes, 869 fewer before code. The regular alternating interior
  rows and exceptions at y=42, 90, and 138 allow an even smaller description.
  This targets loaded EWRAM; SD/Lite flash savings depend on compression.
  The small SuperFW logo also serves the in-game menu.
- **Help and Start in the OMEGA-family:** the older Online Help popup reused
  the NOR grid. Settings → Info now shows the repository link.
  Start's 18,564-byte pair mixes pane outlines and static graphics. Simple
  row templating nearly matches the compressed size for Start and loses for
  Help. Identify and preserve the distinct artwork before replacing
  either backdrop.
- **Browser List and Vertical:** each mode originally accounted for 153,600
  linked bytes across Light/Dark on DE, Original OMEGA, and BLUE. Every List
  pixel was reconstructed exactly from the absolute screen row: Light
  alternates RGB555 `0x739c`/`0x7fff` and Dark `0x0c63`/`0x0000`. The
  highlight, cached row, and clipped-art paths now use that same row phase.
  Compare the frame after moving selection and scrolling with a fresh redraw
  at the destination, including transparent artwork. Vertical uses the same
  exact-row pool as Horizontal.

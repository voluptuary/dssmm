# ezfair cold-start handoff

## Current state

- Experimental lane and root project directory: `ezfair`; working branch:
  `ezfair`.
- The initial five-project `make verify-all` passed at source commit `263910e`;
  see `PROGRESS.md` for the shared-check evidence and exact limitations.
- Upstream: `https://github.com/ezflash-team/ezairkernel`,
  `ceab997cce40f87d99e03dd807818520c577b00a` (Apache-2.0).
- AIR packages default to a DSSMM skin for the AIR bitmap renderer. The lane
  is not yet a DSSMM menu port at DE feature parity. AIR hardware is
  unavailable to the owner.
- Press R in Help to open Recents. Selecting a saved path opens its directory
  and selects the matching SD entry. AIR retains ten recent paths of at most
  127 bytes. AIR stages history in `/SYSTEM/RECENT.TMP` and swaps it into
  `RECENT.TXT` after the write closes. A stranded `RECENT.BAK` supplies the
  previous history when the primary file is missing.
- SELECT in the SD browser cycles Off, Title and Box. The choice persists
  through AIR's settings writer. Legacy enabled preferences still follow
  the shared SD setting until changed on AIR.
- Start opens on boot and with START from the SD or NOR browser. Use the
  D-pad and A to open SD, NOR, Recents, Favorites, Settings or Help.
  B returns to the browser or returns to Start from a page opened there.
  SELECT on Start toggles the SD entry that was selected when Start opened.
  Help > SELECT also opens Favorites, where START removes an entry.
  Up to ten paths persist in `/SYSTEM/FAVOURITE.TXT`.
- Start offers Light, Dark and Auto, plus the sixteen named DE accents.
  The DSSMM package defaults to Light and Pale Blue. See the
  [appearance settings](docs/image-bin-framework.md#start-and-appearance).
- Settings opens Interface, Games, Hardware, System and Help from Start
  or the browser. A and Right apply an edit immediately; Left cycles the
  other way and B goes back. Interface opens nested View options for
  Thumbnails and Wrap list. Theme, Color, View mode and Boot to remain in
  Interface. The original AIR controls supply clock, language, add-ons,
  autosave and Mode B in their corresponding categories. System currently
  shows read-only model and configuration information.
- The production package preserves the pinned LX16 byte range and may be
  published only through the root release gate after an owner request.
- The packaged boot splash uses DE's exact 240×160 BGR555 pixels. Its
  editable PNG and provenance live inside the AIR lane.
- The static NOR carousel now shows Title/Box artwork from valid GBA game codes
  retained in non-emulator NOR catalog records, plus scaled neighboring art.
  The mGBA fixture supplies a synthetic three-entry catalog; it validates
  artwork lookup and rendering, not AIR NOR hardware access.
- The regular NOR list also uses the selected Title/Box artwork. Rows
  beside the preview make room for the art, and selecting an entry without
  artwork restores the full list width.
- Adjacent valid artwork now slides through the center viewport for SD and NOR
  Title/Box selections. A single 19,200-byte image lease in the existing
  `pReadCache` workspace avoids new static EWRAM buffers; nonadjacent, missing,
  or mismatched-size art uses the static redraw. mGBA checks distinct
  intermediate frames in SD and stubbed NOR Title/Box scenes.

## Build and verify

```sh
make ezfair
make verify-ezfair
make -C ezfair package
```

The package goes to `build-package/ezairkernel.bin` under `ezfair/`. Use
`AIR_UPSTREAM` for a pinned local base and `AIR_ASSETS` for an edited asset
image. See [the image layout and editing workflow](docs/image-bin-framework.md).
The verifier keeps its payload, package and mGBA outputs in ignored build
directories. With the pinned stock base available, it checks package assembly
and replays the exact packaged DSSMM UI assets in mGBA. Hosted runs without
that base retain synthetic assets. An explicit custom `AIR_ASSETS` input is
checked during assembly while renderer assertions use the synthetic DSSMM skin.

## Next parity checkpoint

- AIR reads the shared `Thumbnails` setting at boot and renders Title or
  centered Box art in the SD list. START+SELECT toggles the persisted static
  carousel: SD shows the selected artwork and scaled neighboring previews;
  NOR now shows selected and neighboring Title/Box artwork for valid GBA
  catalog entries, with the original NOR icon when no matching image exists.
  GB, GBC, NES and GBA SD entries use mirrored art.
  The native fixture checks both styles, transparent and opaque black
  pixels, mirrored NES art, both game-code fallback paths, and carousel
  navigation/scaled artwork. Its NOR fixture checks both artwork sizes and
  side previews against a stubbed catalog without accessing the cartridge NOR.
- Continue with the DE Start artwork and last-played tile, full runtime
  theme asset parity, fuller Settings categories and boot preferences,
  NOR catalog controls and
  shared plugin execution path/ABI fixtures. The current linked image leaves
  7,156 static EWRAM bytes free; recover headroom before adding substantial UI
  caches. Keep AIR's cartridge protocols local.
- The next Settings slice starts in `Show_Settings_menu`,
  `Show_Interface_settings` and `Show_View_options` in `source/ezkernelnew.c`.
  Continue with distinct Horizontal/Vertical layouts, additional View
  options, AIR-supported System actions, and the DE last-played Start tile.
  Preserve unrelated cartridge settings and SD keys. The
  `--interface-settings` scenario in `scripts/build-air-mgba.py` replays
  immediate edits, the nested View options and Back. Run `make verify-ezfair`
  to include it with the packaged assets when available.
- gbaSD is a reference for register-level test design and RAM-residency
  checks. Its supported-cart list omits AIR and its OMEGA driver uses
  OMEGA-specific mapping. AIR keeps its own SD driver and has a host
  fixture for burst retries, DMA bounds and state restoration.
  See [the pinned gbaSD review](docs/gbasd-review.md).
- NOR deletion now bounds the selected index and its page/FAT range before
  erase, then compacts within the 64-entry catalog and clears the trailing
  slot. Do not copy another kernel's NOR allocation or erase protocol.
- `FormatNor` now reports confirmation; catalog and NOR-FAT metadata are reset
  only after a confirmed erase. Its hardware erase sequence remains unqualified.
- The linked Recents fixture tests navigation from seeded history. The
  Recents host fixture checks failed reads, writes, closes and rename recovery
  through the production persistence functions. The mGBA Favorites fixtures
  exercise add and remove through production FatFs with a bounded sector
  overlay. Qualify interrupted physical writes, cartridge installation, saves,
  reset and NOR only with AIR hardware.

## Licensing and provenance

See `CREDITS.md`, upstream `LICENSE`, and `COPYING-GPL-2.0`. Preserve upstream
licenses, copyright notices, and the pinned source history when adapting the
kernel.

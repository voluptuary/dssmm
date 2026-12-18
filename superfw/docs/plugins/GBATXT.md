# Built-in GBAtxt editor (.txt/.md)

SuperFW bundles the pogo.gba GBAtxt v1.0.2 text viewer/editor
(`third_party/gbatxt`, pinned in `third_party/gbatxt/UPSTREAM.md`)
as the `GBTX` asset on Chis, served through the portable
PogoShell loader like PocketNES/S8GBA/PCEAdvance. SD and Lite
do not bundle it (flash caps below); selecting a `.txt`/`.md`
there still works when `txt.gba` is staged in `/SYSTEM/PLUG`,
which the portable loader probes first on every board.

- `.txt` and `.md` files resolve via the `txt`/`md` emu platform
  entries (portable-only loaders) and the loader's `GBTX`
  bundled tag. Selecting a file opens it directly in the editor
  (full-path PogoShell ABI, staged copy fallback), saving
  overwrites it in place. Editor behaviour itself (controls,
  undo, 128 KiB cap, Options persisted in the SRAM save file)
  is the vendored plugin's; see `third_party/gbatxt/README.md`.
- SuperFW builds the upstream flags unmodified: the payload is
  generated from the pinned v1.0.2 source; board assets are built
  locally and checked by each lane verifier.
- Placement: the `GBTX` chunk sits in the post-trampoline assets
  region with the other bundled plugins; on Chis the image
  stays within the 2 MiB cap (2,073,088 bytes at the first
  build). SD (512 KiB) and Lite (496 KiB) flash caps leave no
  room for the bundled asset, hence PLUG staging there.

## Software verification

- `make verify-superfw` passes (all three boards), including
  the boot-resources tag check (`GBTX` in the Chis asset set),
  the ARM settings/plugin replays and the mGBA menu fixtures.
  Editor behaviour on hardware is not qualified by these
  checks; see the plugin README for controls.

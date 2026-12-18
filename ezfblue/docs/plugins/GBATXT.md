# Built-in GBAtxt editor (.txt/.md)

Development builds embed the GBAtxt PogoShell plugin from the
vendored tree in `third_party/gbatxt` (voluptuary/pogo.gba `main`
at `c2f6eba`, GBAtxt v1.0.1; see `third_party/gbatxt/UPSTREAM.md`)
as a built-in payload, like Satoru, PocketNES and the image
viewer. The kernel build copies the vendored GBAtxt and GBAvid
trees (GBAtxt builds on the shared gbaSD layer in
`third_party/gbavid/gbaSD`) and builds the plugin with devkitARM
via `scripts/build-gbatxt.sh`; it does not use the network.
Generated plugin images stay in the build directory. (Bundling
became possible after the procedural top-bar strips freed the
compact payload's layout headroom.)

- `.txt` and `.md` files are typed as built-in plugin type 16 by
  `Check_file_type()`; a user plugin in `/SYSTEM/PLUG` (for
  example `txt.gba`) still wins per extension. `LoadEMU2PSRAM()`
  decompresses the payload to PSRAM, appends the file and the
  PogoShell argument block, and hands off with bootmode 3. Files
  too large for the appended window launch the editor alone and
  it opens the file by path, truncating to its 128 KiB cap.
- Like the other built-in plugins, launching goes through the
  kernel's normal savefile stage: the per-file `.esv` in
  `/SAVER` is loaded into cart SRAM before launch and flushed
  back on return, which carries the editor's persisted Options
  settings.
- Editor behaviour itself (controls, undo, save-in-place) is the
  vendored plugin's; see `third_party/gbatxt/README.md`.

## Software verification

- `make verify-ezfblue` passes and includes
  `tests/test-gbatxt-payload.py`: exact linked 35,844-byte
  payload after LZ77 decode, type-16 loader bounds and the
  `.txt`/`.md` mapping. Payload SHA-256:
  `84c6a026d678ff657945e754ad5915619e57e524ba9a54974150e413c69391f1`.
- `scripts/test-native-launch-mgba.sh` includes a `txt-plugin`
  case (`.txt` staged with `f_stat` always missing): the real
  menu resolves the file and reaches the bootmode-3 plugin
  handoff in stock SDL mGBA 0.10.1 under Xvfb, no BIOS. The
  fixture stops at the handoff; editor behaviour on hardware
  is not qualified by it.

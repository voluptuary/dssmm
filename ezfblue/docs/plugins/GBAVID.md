# Built-in GBAvid player (.agv)

Development builds embed the GBAvid PogoShell plugin from the
vendored tree in `third_party/gbavid` (voluptuary/pogo.gba `main`
at commit `6a2dcd7a` (GBAvid v1.0.6; see `third_party/gbavid/UPSTREAM.md`) as a built-in
payload, like Satoru, PocketNES and the image viewer — the same
bundling SuperFW-Chis already ships as its `GBAV` asset. The
kernel build copies the vendored tree and builds the plugin with
devkitARM via `scripts/build-gbavid.sh`; it does not use the
network. Generated plugin images stay in the build directory.

- `.agv` files are typed as built-in plugin type 10 by
  `Check_file_type()` with no `/SYSTEM/PLUG` lookup (unlike
  SuperFW, where a user PLUG file still overrides the bundled
  player), so playback no longer needs a separate `agv.*` plugin
  copy on the card. The existing film-strip `icon_video` remains
  the system icon. `LoadEMU2PSRAM()` decompresses the payload to
  PSRAM, appends the video and the PogoShell argument block
  (including the third full-path string), and hands off with
  bootmode 3.
- Appended layout follows the plugin's own 14 MiB ROM-window
  check (`0x08000000`–`0x08E00000`). An `.agv` that does not fit
  the appended window launches the player alone (ABI game size 0,
  full path passed), and the player streams the file from SD —
  the same oversize path SuperFW uses. Like the other built-in
  plugins, launching goes through the kernel's normal savefile
  stage.
- Player behaviour itself (controls, streaming, EZ return to the
  kernel menu) is the vendored plugin's; see
  `third_party/gbavid/README.md`.

## Software verification

- `make verify-ezfblue` passes and includes
  `tests/test-gbavid-payload.py`: exact linked 36,648-byte payload
  after LZ77 decode, type-10 loader bounds and the `.agv` mapping.
  The updated linked payload SHA-256 is
  `6a0df17c1768195838a705934489cea8e0eb85353c5923a56e594d1c4068874e`.
- `scripts/test-native-launch-mgba.sh` includes a `gbavid-plugin`
  case (`.agv` staged with `f_stat` always missing): the real menu
  resolves the file and reaches the bootmode-3 plugin handoff in
  stock SDL mGBA 0.10.1 under Xvfb, no BIOS. The fixture stops at
  the page handoff like the other launch cases; the oversize
  plugin-only branch shares the same handoff with ABI size 0.
- Player execution/streaming itself was verified upstream in the
  pogo.gba harnesses recorded in `third_party/gbavid/README.md`
  (appended and oversize direct-path playback on all profiles).
- Kernel image at the 2026-12-18 plugin roll: 1,978,464-byte compact
  payload (sealed stock-size image 2,124,252 bytes; earlier space was
  reclaimed by compressing
  the interaction-only MENU/SET/START backgrounds; boot-path SD
  backgrounds stay raw). No physical-cartridge qualification was
  performed.

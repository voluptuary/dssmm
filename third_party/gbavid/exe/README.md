# AGV Encoder — single-file Windows exe

Two implementations live here, sharing the upstream encoder core in
`../converter/` (`agv_batch_encode.py` v4.9f, CC0 by argie, plus a local
`--vertical` TATE option):

- **`native/`** — the current encoder: a native C port (Win32 GUI +
  headless `--agv-encode`, MinGW-w64). One self-contained exe with a
  static FFmpeg and the GBA player stub embedded; no Python/NumPy.
- **`python/`** — the original Python/PyInstaller encoder (Tkinter GUI
  + NumPy), preserved as the reference implementation. Its
  `build-windows-exe.sh` still builds `AGV-Encoder.exe` the old way.

Both produce the same `.AGV` files (video payloads byte-identical;
audio may differ by ±1 LSB dither rounding on some CPUs due to
floating-point library differences). Only one of them is shipped in a
release at a time — the published `AGV-Encoder.zip` carries the native
C build (since the v1.0.3 release-asset replacement, 2026-12-14); the
Python build is preserved here as the reference implementation.

**`AGV-Encoder.exe`** (one file, no installer, no support frameworks)
is a self-contained offline desktop GUI for converting videos (with
optional subtitle burn-in) to `.AGV` SD-stream files or standalone
`.GBA` ROMs for GBAvid. Copy the exe anywhere and double-click:
everything needed is inside it (the native build inflates its bundled
FFmpeg — GPLv3, license text in the release zip — into the output
folder per batch). Nothing is downloaded or uploaded at runtime.

- **File picker + batch queue**: add one or many videos (Browse button,
  or drag files onto the exe), optionally paired `.ass`/`.srt`/`.vtt`
  subtitle files (same-stem pairing next to the video, or pick a subtitle
  file explicitly).
- **All website settings** (gbavideo.github.io encoder): frame rate
  (original/20/30/24/25/15/12), vertical-video 90° CCW rotation, aspect
  framing (auto DAR crop/fit, forced 16:9 / 4:3 crop/fit, 3:2 stretch,
  raw pixels), bitrate kbps (plus Auto), contrast/saturation, subtitle
  height/outline, subtitle burn-in + track selection + plain-white
  normalization, audio sample rate (21024/18157/16384/13379), voice
  compression, output format (.AGV / .GBA / both), output folder,
  overwrite toggle.
- Encodes run with a live progress bar and streamed log; Cancel stops
  gracefully and cleans up staged files.

## Build (native C)

```sh
bash native/build-windows-exe.sh   # MinGW-w64; needs network on first
                                   # run only (FFmpeg essentials fetch,
                                   # cached in native/build/ afterwards)
# -> native/AGV-Encoder.exe next to this README's native/ folder
```

The Python build remains available as `bash python/build-windows-exe.sh`
(PyInstaller under Wine; see `python/`).

Verified under Wine: GUI renders and queues files passed on the command
line; Encode All streams the encoder log with live progress; the headless
`--agv-encode` path produces valid `.agv` files byte-identical to the
Python build's video payloads. All working/temp files (subtitle staging,
audio spool, FFmpeg scratch, staged FFmpeg) stay in the output folder,
never next to the source video or in the system temp folder. The exe is unsigned, so SmartScreen may warn on
first launch ("More info → Run anyway").

# DSSMM offline harnesses

The repository-wide entry point is:

```sh
python3 harnesses/run.py
# equivalent:
make verify-harnesses
```

Run it from the standard DSSMM devcontainer after its toolchain is installed;
that environment provides GCC, dosfstools and mtools for the shared-card test.
The runner makes no network requests, installs no packages, and downloads no
ROMs, images, emulator source, or test data. It runs the shared policy checks,
all five project verifiers, then the deterministic SuperFW ARM artwork
compositor microbenchmark. SuperFW's SD, Lite, and Chis builds remain
sequential.

The per-project verifiers own the hardware-specific tests and fixtures. The
shared PogoShell conformance test builds one local FAT32 image from
`harnesses/fixtures/shared-card.json`, reads it through each kernel's own
FatFs implementation, and checks external-plugin paths and ABI arguments
against the four production menu kernels. AIR remains an upstream baseline
without the DSSMM plugin ABI and is covered by its own verifier only. Built-in
GB/GBC cores are intentionally lane-adaptable and remain covered by their own
verifiers.

- host tests exercise card/filesystem shims and virtual storage paths;
- plugin and launch tests use local synthetic fixtures;
- native ARM and mGBA/Xvfb tests perform headless rendering and screenshot
  assertions where supported;
- the SuperFW compositor benchmark reports executed ARM instructions for a
  fixed synthetic workload. These are not physical GBA cycles or hardware
  performance measurements.

Each run records the source commit, dirty-tree state, tool versions, command
durations, exit status, and full logs under the ignored `build/harnesses/`
directory. Screenshots and other project-specific artifacts remain in their
own project build directories. A passing run establishes software behavior
only, not cartridge qualification or physical save/SD behavior.

The checked Pogo harness at commit
`3e3ac393e6f0ed6edd4de933a57560958cd1daa7` uses separate C card models,
mGBA bus callbacks, and a six-profile raw-image runner. That runner depends on
an external mGBA source checkout and prepared SD image, so it was not copied
into the offline path. The root folder now provides the shared entry point and
structured run evidence while kernel-specific tests stay in their owning
directories and card protocols remain separate.

The Satoru `tools/gbtest` review highlighted deterministic checkpoints,
explicit guest-state and framebuffer pass conditions, VRAM/stack guards, and
repeatable instruction profiling. DSSMM's existing native fixtures provide
pixel/guard assertions and storage-state checks; this runner makes their
outcomes reproducible and adds a fixed-workload instruction-count benchmark.
It does not import Satoru's externally sourced ROM suites or require a
separate Satoru checkout.

See [SD virtualization coverage](shared-sd.md) for what the local tests do and
do not emulate.

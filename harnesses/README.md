# DSSMM offline harnesses

The repository-wide entry point is:

```sh
python3 harnesses/run.py
# equivalent:
make verify-harnesses
```

Run it from the standard DSSMM devcontainer after its toolchain is installed.
The runner makes no network requests, installs no packages, and downloads no
ROMs, images, emulator source, or test data. It runs the shared policy checks,
all four project verifiers, then the deterministic SuperFW ARM artwork
compositor microbenchmark. SuperFW's SD, Lite, and Chis builds remain
sequential.

The per-project verifiers own the actual tests and fixtures:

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

This layout follows the useful repository-level organization of
`pogo.gba/harnesses` while retaining DSSMM's project ownership boundaries:
kernel-specific tests stay in their respective project directories. The
offline runner adopts deterministic workload assertions and explicit results
from the Satoru `gbtest` approach, but does not import its externally sourced
ROM suites or require a separate Satoru checkout.

See [SD virtualization coverage](shared-sd.md) for what the local tests do and
do not emulate.

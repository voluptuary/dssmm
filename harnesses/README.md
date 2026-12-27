# DSSMM offline harnesses

## Fast path

Use the smallest check that covers the change:

```sh
make verify-ezfomegade      # run only the verifier for the changed lane
make check-agent            # shared docs, isolation and host harness checks
make verify-harnesses       # explicit full five-lane offline sweep
```

Substitute the changed project in `make verify-<project>`. Documentation,
policy and test-only changes need shared checks, not a firmware build. Changes
to `Makefile`, `.devcontainer/`, `projects.json` or `scripts/project.py` affect
kernel build dispatch and require the full `make verify-harnesses` sweep.

For per-card elapsed times, run
`python3 harnesses/run.py --card-timings --budget-seconds 180`.
See the [verification audit](verification-audit.md) for cache controls,
coverage and update safety gaps.

Run the full suite from the standard DSSMM devcontainer after its toolchain is
installed. All fixtures and build inputs are local or vendored; test commands
do not download ROMs, images, emulator source, test data or packages. The
runner itself does not sandbox child processes from network access.

`python3 harnesses/run.py` and `make verify-harnesses` are equivalent. The
runner executes shared policy/tests, all five project verifiers, then the
deterministic SuperFW ARM artwork-compositor microbenchmark. Direct SuperFW
board builds share intermediates and must be sequential; the clean
`verify-superfw` verifier may build SD and Lite in isolated worktrees.

The per-project verifiers own the hardware-specific tests and fixtures. The
shared PogoShell conformance test builds one local FAT32 image from
`harnesses/fixtures/shared-card.json`, reads it through each kernel's own
FatFs implementation, and checks external-plugin paths and ABI arguments
against the four production menu kernels. The AIR verifier separately mounts a generated FAT32 image in mGBA, reads
synthetic plugin and ROM data, and checks the themed browser and Recents in
VRAM. DSSMM plugin ABI execution on AIR remains open. Built-in
GB/GBC cores are intentionally lane-adaptable and remain covered by their own
verifiers.

The ordered EZ family core and the AIR/SuperFW applicable subsets are listed
in `ez-shared-functional-tests.txt`, `air-shared-functional-tests.txt`, and
`superfw-shared-functional-tests.txt`. See
[`shared-functional-matrix.md`](shared-functional-matrix.md) for the
cross-lane behavior map and explicit coverage gaps. Each suite runs these
applicable assertions before its lane-specific checks.

- host tests exercise card/filesystem shims and virtual storage paths;
- plugin and launch tests use local synthetic fixtures;
- native ARM and mGBA/Xvfb tests perform headless rendering and screenshot
  assertions where supported;
- the SuperFW compositor benchmark reports executed ARM instructions for a
  fixed synthetic workload. These are not physical GBA cycles or hardware
  performance measurements.

Each run records source commit and branch, dirty paths, selected environment
variables, tool versions/status, per-step timeouts, command durations, exit
status and full logs under ignored `build/harnesses/`. The default timeout is
two hours per step; use `--step-timeout 0` only when intentionally disabling
the bound. Screenshots and project artifacts remain in their project build
directories. A passing run establishes software behavior only, not cartridge
qualification or physical save/SD behavior.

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

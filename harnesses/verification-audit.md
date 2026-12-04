# Verification audit and timing budget

The target is 180 seconds of wall time **per card**, from the start of its
local verifier through its verdict. Record the checkout, toolchain, CPU
allocation and cache state. GitHub container setup, dependency installation
and queue time are separate. A passing verifier that exceeds the budget
still has valid test evidence and needs performance work.

Run the seven verifiers in a fixed order without competing builds:

    python3 harnesses/run.py --card-timings --budget-seconds 180

For a cold-cache measurement, use fresh DSSMM_UPKR_CACHE and
DSSMM_SATORU_CACHE directories and a fresh worktree. The caches can be shared
across the seven cards in a sweep. Repeat against the same commit and caches
to measure repeated verification. The tracked SD and Lite font seeds are
available in a fresh checkout and are validated against the current source
and decoded input. DSSMM_UPKR_NO_CACHE=1 bypasses both cache and seeds to
measure full recompression.
A different input, compressor executable or compression level selects a
different entry. The run manifest keeps durations, outcomes and log paths.
A failed card still lets the sweep collect the later cards; an interruption
ends the run.

Run all SuperFW boards together with `make verify-superfw`, or run
`bash superfw/scripts/verify.sh chis` (also `sd` or `lite`). The aggregate
runs common host and renderer checks once. Standalone board runs include the
shared tests and run settings and browser fixtures against that board's
linked firmware. Chis adds NOR and bundled PCE cases.
DSSMM_SUPERFW_BUILD_JOBS and DSSMM_SUPERFW_CHECK_JOBS set local parallelism.
Use separate checkouts for concurrent invocations of the board verifier.

Hosted CI still selects changed projects by path. It runs a selected
SuperFW project as three separate card jobs, each with a clean checkout
and its full standalone verifier. The job summary reports the command
duration and flags overruns. The local budget command returns a failing
exit status on overruns as well as on test failures.

## Timing findings

The original DE and OMEGA runs finished in 246 and 329 seconds during the
audit. Those runs overlapped other work and serve as bottleneck evidence,
not as isolated benchmark scores. DE's transcript attributed 72 seconds to
the artwork differential, 96 to native launch and 49 to native menu
screens. The native launch matrices now link once and run the same five
scenarios. The artwork differential compares the full frame and the DMA
count directly for every original case.

All seven complete card jobs passed both the
[first isolated hosted sweep](https://github.com/voluptuary/dssmm/actions/runs/47330580569)
at `c00091a` and the
[repeat sweep](https://github.com/voluptuary/dssmm/actions/runs/47331234939)
at `8ed2322`. The first sweep uses the verifier step's timestamped output.
The repeat uses the verifier step's elapsed-time summary. Both exclude
checkout and dependency installation.

| Card | First sweep | Repeat |
| --- | ---: | ---: |
| OMEGA DE | 24 s | 24 s |
| Original OMEGA | 48 s | 48 s |
| BLUE | 32 s | 30 s |
| AIR | 27 s | 26 s |
| SuperFW Chis | 121 s | 122 s |
| SuperFW SD | 148 s | 133 s |
| SuperFW Lite | 116 s | 114 s |

On the audit host, compressing one 243,700-byte SuperFW payload took roughly
4 seconds at UPKR level 4, 40 at level 7 and 129 at level 9. The level-9
font jobs for SD and Lite each exceeded three minutes of CPU time during the
cold probe. On hosted CI before the seeds, the cold aggregate passed in
291 seconds, with SD and Lite build phases taking 183 and 198 seconds. The
verified font seeds preserve level-9 compression and reduce the cold cost.
The [first hosted run with seeds](https://github.com/voluptuary/dssmm/actions/runs/47329502299)
passed the complete aggregate in 136 seconds. Chis, SD and Lite build
and linked phases took 25, 52 and 51 seconds respectively. The aggregate
shares checks and overlaps builds. Treat individual timings from the budget
command as the standalone measurement, and retain logs on overruns.

The warm SuperFW aggregate passed in 278 seconds on the audit host at
`d21320f`. It performed one shared pass and built and validated all three
board images. Its overlapping package/link phases took 86 seconds for Chis,
107 for SD and 105 for Lite. The verified images had 216,576, 5,120 and
512 bytes of flash headroom, respectively. These are phase timings and do
not substitute for individually timed complete board verifiers.
The standalone Chis run at `d21320f` passed locally in 230 seconds.
Use the isolated hosted sweep as the baseline for the 180-second target.
Local CPU and cache conditions can still cause an overrun.

## Coverage and gaps

| Target | High-value offline evidence | Remaining qualification |
| --- | --- | --- |
| OMEGA DE | Size and linked layout, save failures, NOR status, patch bounds, native menu-to-launch stages | Exact candidate on supported revisions, flash update and recovery |
| Original OMEGA | Linked layout, save failures, NOR scan/write flow, patch bounds, native menu-to-launch stages | Physical update acceptance and reset/save/NOR behavior |
| BLUE | Stock-size, firmware-free package and full-image seal, linked layout, native launch and save failures | Physical acceptance on the exact BLUE revision. FPGA updates require the official BLUE kernel |
| AIR | Header/layout, package round-trip and pinned LX16 tail, save fixtures, native FAT32 browser and Recents | Physical package acceptance and recovery, flash/FPGA sequencing, native third-party launches. Real package smoke requires the pinned stock asset locally |
| SuperFW Chis | Embedded board, seal, budget, linked boot, settings, save bank, plugins and NOR renderer | CFI/erase geometry, NOR preservation and update/recovery on the exact board |
| SuperFW SD | Embedded board, seal, budget, compressed boot, settings and save bank, portable and GB/GBC loaders | Physical flash address permutation, SD/save and interrupted update recovery |
| SuperFW Lite | SD functional contract with Lite transport, Lite font restore and a smaller flash budget | Physical Lite bus/flash identification, SD/save and interrupted update recovery |

The goal is equivalent assertions for shared behavior and explicit coverage
for hardware variations. The shared PogoShell fixture compares four production
kernels. AIR exercises FAT32 plugin-file access and still needs linked
loader/handoff coverage. The EZ launcher replay mocks save, FAT transfer,
patch and final cartridge reset. SuperFW's destructive-update unlock test
covers confirmation input only. Cppcheck warnings and performance findings
are diagnostic in the current AIR verifier and do not gate the build.

## Adversarial findings

- A valid SuperFW checksum could accompany a mislabeled board manifest.
  The checker now validates the embedded board, firmware magic and both
  boot branches alongside size, seal, file hash and source provenance.
  Negative tests mutate and reseal images to exercise semantic checks.
- A raw SuperFW update can reach the confirmation prompt with a GBA header
  and without native SuperFW board or seal validation. Its recovery use
  needs separate qualification. The updater rechecks the reopened file's
  size, header, native/raw classification and close result before erase.
  Native images must also pass the existing board and checksum checks.
  The partial final read stages only the necessary 512-byte blocks.
- Wrong flash ID, failed read/write/readback, power loss, bad erase geometry
  and lack of an independent recovery method are distinct failure modes.
  The Chis updater falls back to whole-chip erase when CFI supplies no
  sector size. The mock verifies the known-geometry sector path. Exact
  hardware qualification must establish how the fallback affects NOR data
  and confirm the update job preserves NOR outside the firmware region.
  Offline fixtures cannot establish physical safety. Record exact board
  and revision, original firmware, candidate digest, recovery method, and
  observed erase, program, readback and cold boot before claiming physical
  update qualification. Exercise interruption first in a software mock.
- Check the exact assembled candidate and match downloaded bytes to its
  recorded digest before publication. Development binaries and renderer
  captures provide evidence for the paths they actually execute.

The production update path now has a fault-injection fixture for all three
SuperFW variants. It checks that size changes, short reads, close failures,
header changes, wrong boards and invalid seals do not reach erase. It also
checks failure ordering for erase, programming and readback, and that
the staged tail ends on the promised boundary. The fixture replaces the
hardware flash calls. Actual flash mapping, interrupted physical writes
and recovery on each cartridge still require evidence.

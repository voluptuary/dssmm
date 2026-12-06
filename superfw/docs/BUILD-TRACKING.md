# DSSMM build tracking

The displayed DSSMM number is the complete Git revision count. Commit production
changes before making a candidate. All three boards built at the same commit use
the same number; rerunning a build does not allocate a different number.

`scripts/build.sh` captures that number and passes it explicitly to Make. Each
board image gets an ignored `build/<board>/build-info.json` containing the number,
commit, dirty status, project file fingerprint and firmware hash. Preserve those
records with validation evidence before cleaning output. A successful build does
not qualify runtime or hardware behavior. Record hardware reports by board,
build number, displayed hash and image hash when available.

## Build 1259 published in place on v8.4.3-superfw

Source `db2fff9f1827e6c987eaeb85cfbca0e6d8a4e739`; clean all-board builds
at the same commit (displayed number 1259) and the full
`make verify-superfw` pass. Published by replacing the release binaries
in place on `v8.4.3-superfw` (title updated to Build 1259; folder-art and
license assets preserved; DE remains `releases/latest`). Adds the
framebuffer list selection-bar fix on top of Build 1255. Images,
manifests, checksums, the verification log and test steps are staged
locally under `hardware-test/superfw/build1259/`; no ROM is included.
Hardware retest pending.

## Build 1254 NOR tab-hints hardware-test candidate

Source `b58c9ba34e96a5334ecee6c9eacfbdd17e414e5d`; clean all-board builds
at the same commit (displayed number 1254) and the full
`make verify-superfw` pass. NOR load/write popups now use
`render_gba_tab_hints` (L/R arrow badges) like the SD load popup instead
of the old unicode arrow glyphs that rendered as plain black triangles;
a firmware-wide audit found no other missed tab-hint sites (remaining
arrow glyphs are intentional direction triangles). Preview scenes 25/26
were removed as stale (Help category replaced by Info in `f56880b`).
Images, manifests, checksums, the verification log and test steps are
staged locally under `hardware-test/superfw/build1254/`; no ROM is
included. Hardware retest pending.

## Build 1248 dither rollback hardware-test candidate

Source `42c37bb9041020a2537ece07de2856f6ed970ff0`; clean all-board builds
at the same commit (displayed number 1248) and the full
`make verify-superfw` pass. Reverts the ordered Bayer dithering of
`e061b2a` to the original fixed-lookup RGB555 quantization at owner
request, keeping all later fixes (19px top bar list geometry, pending-save
List alignment with the bar dropped 2px onto the title text). Images,
per-board manifests, checksums, the verification log and test steps are
staged locally under `hardware-test/superfw/build1248/`; no ROM is
included. Hardware retest pending.

## Build 1234 pending-save list alignment hardware-test candidate

Source `c5cbb0853165704a7ad97e2c3f6d60696beed369`; clean all-board builds
at the same commit (displayed number 1234) and the full
`make verify-superfw` pass. The pending-save screen in List artwork mode
drew the game title 2px below its selection bar; text now aligns at bar
y=68 like settings rows. Images, per-board manifests, checksums, the
verification log and test steps are staged locally under
`hardware-test/superfw/build1234/`; no ROM is included. Physical
pending-save alignment on SD/Lite/Chis is not qualified by the software
verifier and needs owner retest.

## Build 1079 save-transfer hardware-test candidate

Source `fadcc9bff318d10ffe53d2dbd12a2733134a8cb3`; source fingerprint
`136f7aa9b72b097c2a69b53ab056710a5a983edc882706acec278c4d7c5cb399`.
The full release verifier passed in 2,800 seconds. A source/build-number race
invalidated its first SD output, so that set was rejected; clean SD/Lite
worktree builds plus a Chis primary build then passed board ARM checks and the
three-image identity/integrity gate. Focused 128KiB save-transfer and
production bank-switch tests pass on SD, Lite and Chis. See
`docs/build-1079-validation.json`.

Images, per-board manifests, checksums, test steps and logs are staged locally
under `hardware-test/superfw/build1079/`; no ROM is included. SD is 518,656 /
524,288 bytes (5,632 free), Lite is 506,880 / 507,904 (1,024 free), and Chis
is 1,880,576 / 2,097,152 (216,576 free). Build 1075 still reproduced Emerald
corruption on its forced SRAM-conversion path; Build 1079 is not a proven fix
or release. Board and save-mode hardware retest is pending.

## Build 1068 save-diagnostics candidate

Source `84d79ca8418a88f795b41a3616b8e8829053243f`. The clean
`SAVE_DIAGNOSTICS=1 python3 scripts/agent-flow.py verify superfw --release`
passed all three boards in 1,068 seconds, including host/ARM/mGBA checks.
Focused DirectSave and production 128KiB bank tests pass on standard and
SuperChis mappings. The firmware logs selected save mode and pending SRAM /
DirectSave recovery to `/SYSTEM/superfwlog.txt`. Images, manifests, hashes,
integrity report, verification log and test instructions are staged locally
under `hardware-test/superfw/build1068/`; no ROM is included. The SD image is
exactly 512 KiB. This is a diagnostic candidate, not a save fix or release.

## Build 1065 hardware-test candidate

Source `fe7d2ac6e2233ea5e02b4ef83287be1d1e100674`. The clean
`python3 scripts/agent-flow.py verify superfw --release` passed for SD, Lite
and Chis in 1,083 seconds. Focused regressions for production 128 KiB flash
bank routines, deferred DirectSave-cache recovery, and synthetic two-bank SRAM
save/reload across title reuse passed. Candidate identity/integrity passed.
Images, per-board manifests, SHA-256 sums, verification log and test
instructions are staged locally under `hardware-test/superfw/build1065/`; no
ROM is included. The chip-erase bank-window defect is verified, but the
owner reports that the Emerald title-transition corruption still reproduces on
this build. Card and selected save mode were not identified. Build 1065 did not
fix the reported symptom; the public release remains Build 1058.

- SD: 523,776 bytes; 512 bytes below its limit.
- Lite: 505,856 bytes; 2,048 bytes below its limit.
- Chis: 1,880,576 bytes; 216,576 bytes below its limit.

## Build 1058 hardware-test candidate

Source `71743abeae18736b540a43973f5c9e59354588d1`. The clean
`python3 scripts/agent-flow.py verify superfw` passed for SD, Lite and Chis in
1,047 seconds. The launcher-navigation and browser-navigation regressions and
candidate identity/integrity checks passed. Images, per-board manifests,
SHA-256 sums, verification log and test instructions are staged locally under
`hardware-test/superfw/build1058/`; no ROM is included. Physical menu and
save-retention testing is pending.

- SD: 523,776 bytes; 512 bytes below its limit.
- Lite: 505,856 bytes; 2,048 bytes below its limit.
- Chis: 1,880,576 bytes; 216,576 bytes below its limit.

## Build 1054 hardware-test candidate

Source `9e2a1b938fd718ce8b0da34429ea511ca2abe888`. The clean
`python3 scripts/agent-flow.py verify superfw` passed for SD, Lite and Chis in
1,227 seconds. The focused deferred-DirectSave/pending-SRAM recovery test and
the three-board candidate identity/integrity gate passed. Images, per-board
manifests, SHA-256 sums, verification log and test instructions are staged
locally under `hardware-test/superfw/build1054/`; no ROM is included. Physical
save-retention testing is pending.

- SD: 523,776 bytes; 512 bytes below its limit.
- Lite: 505,856 bytes; 2,048 bytes below its limit.
- Chis: 1,880,576 bytes; 216,576 bytes below its limit.

## Reported hardware candidates

- Build 534, displayed hash `126ae458`: owner reports carousel first-file edge
  crash, no Title/Box carousel artwork, and severe slowdown with artwork enabled;
  artwork List mode improves responsiveness. Commit 126ae458 has no carousel
  implementation, so this candidate contained uncommitted source. Its complete
  source/image identity cannot be reconstructed from the displayed hash alone.
- Edge crash investigation: current carousel Left navigation used unsigned step
  subtraction at index zero. The production-navigation regression fails on that
  code and passes after signed arithmetic. Hardware retest still required.
- Missing artwork and slow carousel rendering remain open hardware findings;
  newer cache/renderer changes are not established fixes until retested.

## Build 1043 hardware-test candidate

Source `821daea9458e28012292c1764934dfea47c174d8`, displayed Build 1043.
The clean `python3 scripts/agent-flow.py verify superfw` passed for SD, Lite and
Chis in 1,259 seconds. Candidate identity/integrity passed; images, per-board
manifests, SHA-256 sums, verification log and report are staged under
`hardware-test/superfw/build1043/`. Sizes are SD 523,776/524,288 bytes, Lite
505,344/507,904 bytes, and Chis 1,880,576/2,097,152 bytes. Physical testing is
pending; Build 1033 and its package are unchanged.

Run `python3 superfw/scripts/check-build-set.py` from the repository root before
using a three-board set as a candidate. It requires clean matching manifests,
identical source commit/build number/project fingerprint, matching image hashes,
valid GBA header checksums, embedded sizes, and full firmware seals. It emits a
JSON report on success. This is integrity/identity validation; it does not replace
build logs, tests, or runtime/hardware qualification. It correctly rejects the
existing diagnostic set because Lite was built with modified source.

## Build 1033 hardware-test candidate

Source `33d4f3cd42ba96fb22fbed67def1a92b062aef07`, displayed Build 1033.
The clean SD, Lite and Chis images passed `python3 scripts/agent-flow.py verify
superfw` and candidate identity/integrity validation. Images, per-board
manifests, SHA-256 sums and the validation report are staged under
`hardware-test/superfw/build1033/`. Sizes are SD 523,264/524,288 bytes, Lite
504,832/507,904 bytes, and Chis 1,880,576/2,097,152 bytes. Build 1029 and the
retained Build 1027 package are unchanged. Physical testing is pending.

## Build 553 result and Build 561 retest

Owner confirms Chis553 no longer crashes at the first entry and Box art works
in List view; carousel artwork is absent. Build561 (76b7a493) moves byte-written
carousel metadata from cartridge SDRAM into GBA RAM. Its ARM bus regression
passes and553 fails. All three clean board builds and hosted CI pass; see
build-561-validation.json. Chis561 was delivered as a local hardware-test image.
Physical artwork/performance confirmation is still pending.

## Current local candidate: Build582

Source842bad386c5c3f5616a4b01eaa4f5e3f8596c5c2, displayed hash842bad38.
All three clean variants share fingerprint and pass integrity/memory gates and
hosted verification. Chis582 is the current hardware-test image; earlier local
images were superseded after their evidence was retained. Build581 was not
distributed after the BMP-tail audit. See build-582-validation.json. Physical
Header Title matching, speed and in-game save/restore qualification remain open.

## Current local candidate: Build588

Source2a150a379d28bac81418ece349a0bf343b963b15, hash2a150a37.
All three clean variants pass integrity/memory and hosted gates. Chis588 in
root hardware-test supersedes585 locally. See build-588-validation.json for
local ASAN startup limitation and successful full non-PIE sanitizer rerun.
Owner physically confirms585 header art/cache; new directory CUSTOM and font
remain unqualified on hardware.

## Image budgets are mandatory

The native linker enforces the complete packed image budget. build.sh and
check-build-set.py independently reject oversized images and report byte margins:
SD512KiB, Lite496KiB, Chis2048KiB, matching board-specific upstream MAXFSIZE.
Do not loosen these limits to make a build pass. The main GBA RAM link and
carousel placement gates remain separate; packed-size margin does not imply RAM
headroom. Background streams total3070bytes and use existing VRAM, with no new
framebuffer. SD-card artwork packs add no firmware bytes.

Validated594 image sizes/margins: SD504320/524288bytes (19968free),
Lite472064/507904 (35840free), Chis1671680/2097152 (425472free).
Chis main EWRAM255656/257024 leaves1368static bytes; runtime stack peaks/timing
are not established by this accounting. See build-594-validation.json.

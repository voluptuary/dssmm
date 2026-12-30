# ezfair progress log

## 2026-12-29 — Initialize thumbnail read counts

- Initialized both FatFs read counts so open/read/seek failure paths have a
  defined count. Added a production-extracted host test for open failure, read
  failure with an untouched count, short reads, and marked artwork. The test
  passed directly and in `make verify-ezfair` (252s); Cppcheck no longer
  reports `legacyUninitvar`. Source `5a0bcdc4`; see
  `build/verify-ezfair.log`. Software only.

## 2026-12-27 — Themed Info page

- Settings > Info shows the centered EZ-FLASH logo, kernel version, board
  variant, and project link. The logos use the unused stock English-manual
  slot, leaving the fixed asset layout and FPGA data intact. Source `a04ae2a7`
  passed the full verifier and both theme captures; see
  [validation](docs/info-page-validation.json).

## 2026-12-27 — Online Help panel

- Online Help draws the DSSMM repository address in the same striped
  double-frame style as DE, over AIR's existing NOR grid slot. The offline
  help pages and fixed-offset image package still work independently.
- In Settings, A and Right take priority for a forward edit; Left reverses
  the value when pressed on its own.

## 2026-12-26 — Complete ordered AIR functional-parity audit

- Classified all 33 EZ-core tests: 25 equivalent AIR assertions, eight
  unsupported by design, and no missing supported behavior. Added AIR-local
  reader, theme, cache, cheat-row, NES/patch-write and CP936 artwork-path
  checks; the linked mGBA fixture now waits for and asserts incoming transparent
  artwork through carousel motion. Evidence:
  `docs/shared-functional-audit-2026-12-26.json` and
  `../harnesses/shared-functional-matrix.md`.
- `make verify-ezfair` PASS (199s; 25 host scripts in 80s and 27 mGBA cases),
  `make check-agent` PASS. Software only; AIR remains hardware-untested.

## 2026-12-26 — Ordered AIR shared-functional subset

- AIR now dispatches its ordered applicable shared tests before lane-owned
  checks. On dirty integrated HEAD `90afc3f22e66`, all 17 host scripts passed
  in 77s and the full verifier passed in 199s. Software only; no hardware
  qualification.

## 2026-12-24 — Harden mGBA window discovery

- AIR mGBA fixture now polls for the mGBA window with a bounded retry instead
  of aborting on transient `xdotool search --sync` X errors (`41692e2f`). On
  clean integrated tree `e0541158`, `make verify-all` passes all lanes; AIR
  verifier PASS (280s; log sha256
  `d1c8684d766fee7978adb0e146a13e5c8adbf53624837797f4a7af8c80a683b1`).
  Software only; hardware untested.

## 2026-12-17 — Prepare refreshed v8.5.0 AIR plugin build

- Refreshed lane build pins/plugin notes. Full `make verify-ezfair` passes
  (394s; `build/verify-ezfair.log`); the public package remains unchanged
  pending the authorized in-place replacement. Software-only evidence.

## 2026-12-17 — Adversarial package/layout audit, bounded FPGA FAT table

- Bounded the FPGA FAT/parameter table in `Check_game_RTS_FAT()`: fragment
  pairs were written with no capacity check, so a fragmented GBA ROM could
  overwrite the parameter words at `0x1F0` (game size, DMA mode, sectors per
  cluster, save mode) that the loader sends to the FPGA, or write EWRAM past
  the `0x400`-byte table. It now uses `fat_table_builder.h`
  (`FatTableLimit`/`FatTableAppendPair`), closes the file and reports
  failure on overflow. New `test-fat-table-builder-host.sh` extracts the
  production function and covers exact capacity, both overflow directions,
  terminators and region boundaries; it fails on the previous code.
- `draw.c` DMA row staging (`Clear`, themed direct `ClearWithBG`/`DrawPic`)
  now uses the unused top of `pReadCache` (`0x1F000`) instead of offset 0,
  which aliases `AIR_MOTION_PREV_OFFSET`; dark-theme vertical carousel motion
  could otherwise draw a corrupted previous artwork.
- Package audit of `build-package/ezairkernel.bin` (deterministic rebuild,
  same SHA twice): payload GBA header/entry/checksum, zero padding to
  `0x100000`, all 20 `image.bin` regions contiguous/4-byte aligned/in bounds
  with dimensions matching, LX16/FPGA tail header-pinned hash and CRC-32
  equal to `LX16_FW_crc32`, every `ez_define.h` `gImage_*`/`gl_color_*`
  address inside its region, and no asset address outside the segment. No
  failures.
- Memory constraints: IWRAM static end leaves 2,984 B of user stack; a
  `-fcallgraph-info` build measures the worst-case static chain at 2,760 B.
  EWRAM heap leaves 4,516 B.
- Release integrity: the published v8.5.0-air `ezairkernel.bin`
  (`f26f60ab…`) does not reproduce from its recorded source `4ed4d8e5`
  (clean deterministic rebuild `e2148e21…` for the kernel). Its S8GBA blob
  differs from the pinned source build (same V1.1.11 string and decompressed
  size) and the payload carries a small code shift, consistent with a stale
  build artifact at packaging time. Release candidates must be clean builds
  and compared against a fresh rebuild.
- `make verify-ezfair` PASS (246s) with the fixes; kernel 1,024,792 bytes,
  23,784 below the 1 MiB AIR asset boundary. Software evidence only.

## 2026-12-16 — Embed GBAtxt v1.0.1

- Added GBAtxt as built-in plugin type 15 for `.txt`/`.md`; AIR's
  `/SYSTEM/PLUG/txt.*` override remains first. FatFs's Unicode-to-GBK table
  now stores 16-bit indexes into the existing reverse table, reclaiming
  43,738 bytes with the reverse-table sentinel retained. An exhaustive
  lookup comparison found all 21,868 mappings and all 65,408 non-ASCII BMP
  inputs identical to the previous implementation. The linked kernel is
  1,024,712 bytes,
  23,864 below the 1 MiB
  asset boundary.
- The first exhaustive check caught U+FFE5 falling through the 16-step search
  when the index omitted FatFs's terminal sentinel. The sentinel index was
  restored; the exhaustive lookup comparison now passes.
- At source commit `260bd106`, `make verify-ezfair` PASS (174s): all 15 host
  scripts, the full 27-case
  production-menu SD/mGBA matrix including GBAtxt scenario 32, package/layout
  guards and active-source Cppcheck completed. Existing compiler/Cppcheck
  diagnostics remain; no failure. `make check-doc-pointers` and
  `python3 tests/test-project-isolation.py` PASS. Software evidence only;
  published v8.5.0 AIR and AIR hardware are unchanged/unqualified.

  Correction: the poll restoration must keep the original two-phase
  handshake (wait res!=0, then res!=1); the bounded rewrite had
  inverted the second phase to wait FOR ==1, dropping buffer
  control before the FPGA transfer finished -> SD GBA white screen.

## 2026-12-11 — Plugin roll: PCEAdvance v7.7.3, Image v1.0.3, Satoru v1.02, GBAmp3 built-in

- Same roll and root cause as the DE lane (see ezfomegade
  PROGRESS 2026-12-11): 8.5.0 black video came from the pogo
  PCEAdvance payload bugs (VDC DMA burst offset + chrsettle
  frame-skip), not the AIR launch path (kernel-side paths are
  unchanged between 8.4.3 and 8.5.0 apart from the additive ABI
  string). Bloody Wolf verified in stock mGBA.
- PCEAdvance v7.7.3 binary (`a4aa5f4e…`), Image v1.0.3
  (92,920 B), Satoru v1.02 (ezflash 172,684 B); S8GBA `feed8c7`
  Makefile fix (shared vendor tree). New built-in GBAmp3 v1.0.0
  (type 13, `.mp3`; PLUG still wins per AIR policy) with an
  SD-mGBA `gbamp3-test` fixture case (scenario 31).
- Room made without dropping features: `-ffunction-sections
  -fdata-sections` + `-Wl,--gc-sections` recovered 53,856 bytes
  of dead code. Kernel 1,017,304 bytes, 31,272 below the 1 MiB
  AIR asset boundary. NGPGBA (~72 KiB LZ) remains deferred: it
  still does not fit the remaining headroom.
- Verification: `make verify-ezfair` PASS — full SD-mGBA matrix
  (all plugin launch tests incl. gbamp3, boot/appearance scenes
  with pixel assertions) passes on the gc-sections link, i.e.
  no corrupted-element regression observed. Software evidence
  only; no hardware qualification (AIR hardware unavailable).

## 2026-12-10 — 8.5.0 in-place correction: PCEAdvance v7.7.2 + poll restoration

- PCEAdvance binary updated v7.5 -> v7.7.2 (pogo.gba release asset, sha
  verified; shared third_party). Send_FATbuffer/NorPollStable bounded
  polls restored to unbounded waits (8.4.3 hardware semantics). Full
  lane verifier passes; hardware retest pending owner. Assets replaced
  in place at 8.5.0.

## 2026-12-09 — Built-in PCEAdvance + GBAvid + S8GBA; Satoru pin refresh

- PCEAdvance (type 10), GBAvid (type 11) and S8GBA (type 12) embedded
  from the shared vendored sources (`third_party/pceadvance`,
  `third_party/gbavid`, `third_party/s8gba`), joining
  Satoru/PocketNES/Image/A26. AIR's `/SYSTEM/PLUG`-first typing is
  preserved (user plugins win per extension).
- Bug found by the new fixture scenarios: SD-launch dispatch routed
  every `is_EMU >= 4` except 8/9 to the generic PLUG-file loader, so
  the new builtin types never reached `Air_LoadBuiltinPlugin2NOR`
  (File error at the Writing stage). Routing is now `>= 4 && < 8` for
  the PLUG loader; NOR-catalog relaunch args rebuild gained
  type 10/11/12 cases mirroring 8/9.
- Satoru pin refreshed via the shared `third_party/satoru` update
  (lane script revision bumped). NGPGBA intentionally not embedded:
  kernel 1,004,168 B leaves 44,408 B under the 1 MiB asset boundary;
  NGPGBA's ~71 KiB LZ payload would cross it.
- Verification: SD mGBA scenarios 28 (`pce-test`), 29 (`gbavid-test`)
  and 30 (`s8gba-test`) PASS (PogoShell argument-block traces);
  `make verify-ezfair` PASS. Software evidence only; AIR hardware
  remains unavailable (no hardware claim).

## 2026-12-09 — Adversarial delta audit (no code changes)

- Reviewed everything since the Dec-8 deep audit: eab5a76 image/A26
  built-ins (launch dispatch mirrors Air_LoadBuiltinPlugin2NOR
  PocketNES/image/A26 paths with identical size/header checks; process
  savefile skips state for type 8 by design), the package-bytes harness
  bridge/shim authored this session, and the boot error-band fix.
  `git show` copy audit of eab5a76's ezkernelnew.c hunks: no new
  strcpy/strcat/sprintf/memcpy sites.
- Re-verified clean (unchanged since Dec-8 audit fixes): bounded polls,
  guarded copies, vsnprintf DEBUG path.
- `make verify-ezfair` PASS (ran this session before/after harness
  hardening; kernel inputs for the delta paths unchanged since).
  Software evidence only; no AIR hardware claim.

## 2026-12-09 — Harness fidelity fixes + splash error-band fix

- Package-bytes harness hardening (all capture-verified):
  - Inlined `SD_Response` FPGA reads (Ezcard_OP inlines
    `*(vu16*)0x9E00000` into `Wait_SD_Response` and friends) are now
    patched at the load site to return ready (0), matching the
    bridge model instead of aliasing fixture-ROM/SD bytes as FPGA
    status (4 sites on the current payload).
  - Bridge RAM moved from the SRAM window (mGBA-initialized to
    erased 0xFF, and overlapped by the payload's own save-area
    pattern writes) to the top 4 KiB of EWRAM, excluded from the
    heap canary fill. Previously the 0xFF-filled statics silently
    disabled the canary and SET-info mode 0, and made the NOR
    shadow read as an erased catalog. The canary now runs in
    package mode (1 visible magenta pixel: the payload writes heap
    after canary init, which the check cannot distinguish from
    overflow).
  - NOR catalog seed (fault flag 8) now also triggers on an erased
    (0xFF) shadow, fills the title field, and the bridge count
    excludes erased slots like production. Seeded NOR lists render
    identically on fix1 and current payloads; the earlier fix1
    row garble was erased-slot FF bytes fed to fix1's unbounded
    GBK text draw (current bounds-checks blank them).
  - LX16 ver/CRC/size are overridable at bridge compile time
    (`--bridge-lx16-*`, `#ifndef` guards in `ez_define.h`), so
    FW4-constant payloads capture correctly under `--fpga-fw 4`
    instead of invoking the real FW update against a mismatched
    tail.
- Firmware fix: boot SD-init error text is now drawn on a cleared
  band (`Clear(0,16,240,34,0x7FFF,1)` in the `f_mount` failure
  branch). The themed splash carries the health-warning text in
  exactly that band (stock splash is plain), so SD-init failures
  previously rendered overlapping, unreadable text. Verified with
  `--sd-fault-mode 2` (startup failures): error lines are legible.
  J/K hardware-test payloads rebuilt with the fix (J sha256
  `6fc29aa0...`, K sha256 `6eaaec42...`, SHA256SUMS refreshed).
- Cause checks that came back clean: VRAM garbage at boot
  (fault flag 4) and SPI-busy modelling (flag 1) leave the Start
  screen pixel-identical; periodic SD faults (mode 1) are handled
  gracefully by the payload's retries.
- `make verify-ezfair` PASS. Software evidence only.

## 2026-12-09 — Package-bytes harness + current/FW4 hybrid rows

- New `scripts/build-air-package-harness.py`: runs a shipped
  `ezairkernel.bin` in mGBA as the cartridge leaves it -- host
  bootloader-model extraction from a FAT32 SD image, then the exact
  package bytes (payload padding + image.bin segment) mapped at
  0x08000000. Only cartridge-boundary entries are redirected to the
  boot bridge linked into the ROM padding zone (direct entry
  sequences, or BL/B call-site retargets for tiny clustered stubs);
  no payload rebuild, so shipped code layout/addresses/assets are
  what executes. `tests/air-package-bridge-shim.c` supplies the
  standalone link (string ops + `__real_` SRAM sinks); the bridge
  gained an `AIR_PACKAGE_BRIDGE` guard for its mode-5 RTC seed.
  Existing harnesses are unchanged.
- Hybrid matrix (owner hardware-test rows J/K added locally under
  `hardware-test/ezfair/`, gitignored): J = current payload +
  themed assets (ver-5 LX16); K = current payload with FW4
  ver/CRC constants + themed UI + stock FW4 LX16 tail. A fix1
  payload rebuilt at `3849b37` is byte-identical to the published
  fix1 package, and the themed image.bin is unchanged since fix1
  (sha256 `3215b7e7...`), so fix1-payload + current-image hybrid
  equals row A byte-for-byte.
- Harness captures (populated SD, Boot-to-Start settings): A/J/K
  and the fix1 hybrid are pixel-identical clean Start screens and
  match the rebuild boot harness exactly (0 differing pixels);
  current payload + stock assets differs only in the baked
  backgrounds. The Start panel's no-recent placeholder (scaled
  NOTFOUND asset) renders as a tiny mushy icon in every variant --
  kernel-drawn, present since long before fix1, not caused by the
  themed image or recent payload changes. On-cartridge NOR/FPGA
  garbling is not reproducible in mGBA (NOR is an empty shadow,
  FPGA/SPI are function-level models); hosted stock binaries
  without symbol maps still cannot run in the harness.
- `make verify-ezfair` PASS. Software evidence only.

## 2026-12-08 — PogoShell full-path ABI + plugin refresh (pogo.gba 3afa421)

- `Air_PogoShellArguments` now appends the selected file's full path
  as a third string in the 96-byte ABI block (bounded), after the
  unchanged plugin/file short-name strings and table fields — the
  AIR port of SuperFW PR #34. SD-origin plugin/built-in launches pass
  `currentpath`-joined paths; NOR-catalog boots pass NULL (the
  catalog records only the basename) and keep prior behavior. Older
  external plugins stop at the second string and are unaffected.
- Built-in Satoru/PocketNES refreshed from pogo.gba `3afa421`
  (third-audit SRAM chain bounds in both; sizes 167,988 / 179,824
  bytes via the lane build scripts, pins bumped).
- `make verify-ezfair` PASS. Software evidence only; no AIR hardware
  qualification implied.

## 2026-12-08 — Deep adversarial audit of the ezfair tree

- Fixed catalog-full overflow: every NOR loader now refuses to write
  `pNorFS[game_total_NOR]` at/after `MAX_NOR` (returns NOR-full), and
  `GetFileListFromNor` caps its entry count during the catalog rebuild
  swap. A 64-entry catalog with free flash space previously wrote past
  the array into adjacent EWRAM.
- Fixed unterminated/short NOR filename handling in `Process_savefile`
  and `FRAM_save_op` (bounded copy + force NUL at [99], length guard,
  GB-name cap at 98 so the `.esv` rewrite stays in bounds), and the
  same class in `make_pat_name`/`make_mde_name`/`Check_cht_file`/
  `Open_cht_file` (force NUL, require length >= 4 before the
  extension-rewrite writes).
- Fixed unbounded cheat-parser writes in `showcht.c`: section names
  now stop at `MAX_KEY_LEN-1` in all three parsers, and
  `Get_all_Section_val` caps line entries at the `pCHTbuffer`
  capacity instead of overrunning `pReadCache` on crafted `.cht`
  files with thousands of sections.
- Fixed unbounded `f_read` in `Check_mde_file`: oversized `.mde`
  files (>128 KiB) are rejected instead of overflowing `pReadCache`;
  short reads are no longer treated as found.
- Fixed `DrawPic` clipped copy length (`w` -> clipped `ww`) and
  `DrawHZText12` right-edge handling: the width clamp now applies to
  the effective length variable (it previously adjusted an unused
  one, so long filenames drew past the edge and wrapped), per-glyph
  edge guards added, GBK lead/trail ranges validated before index
  computation. `DEBUG_printf` now uses `vsnprintf`.
- Reviewed and left as-is (documented residuals): unbounded NOR
  toggle-bit polls and `Send_FATbuffer` waits (upstream-identical;
  hang vs. corrupt trade-off on faulty hardware), GBK glyph index
  reads bounded by ROM window (garbage glyph only), `PatchInternal`
  ROM-data index compare (garbage-in only), multi-GB size overflow
  in `fileneedsize` (unreachable with real cards; NOR-full guard
  covers it).
- `make verify-ezfair` PASS; boot harness on the populated stress
  card clean with canaries. No hardware qualification implied.
- Residual-risk follow-up (same day): bounded all NOR toggle-bit polls
  (new `NorPollStable`, 0x100000 tries, safe abort with chip reset /
  page-mode restore), `Send_FATbuffer` waits, and the FW-update SPI
  busy poll (timeout now reports and halts instead of hanging);
  GBK glyph index now clamped to `sizeof(acHZK12)` before drawing;
  `CheckNes`/`PatchNes` ROM-data indexes bounded to the 128 KiB block;
  `fileneedsize` rounding guarded against >124 MiB files. Remaining
  cppcheck hits are libgba-header noise, proven FatFs false positives
  (vendor file left untouched), and same-width-on-ARM-EABI format
  mismatches (one `%ld` fixed).

## 2026-12-08 — Strict-memory canaries stress the boot sequence

- Added canary checks to both harnesses: the free EWRAM heap
  (7,156 bytes past `__eheap_start`) and the unused IWRAM stack gap
  (static end `0x03007578` to the IRQ-stack reserve) are pattern-filled
  at first SD init and re-verified on every key scan; violations paint
  BG palette 0 magenta (boot harness) or set `TRACE[63]` (SD fixture).
- Audit: assets are DMA-drawn directly from ROM and never unpacked
  wholesale into RAM; emulator payloads LZ-stream through the 128 KiB
  `pReadCache` in blocks; thumbnails reuse its halves; FatFs LFN uses a
  static buffer and the kernel calls no `malloc`, so heap writes would
  indicate overflow. Tightest budget is IWRAM stack (~2.6 KiB gap).
- Stress: populated fragmented FAT32 card (150 ROMs, artwork, full
  Recents/Favourites, Boot-to-SD Box view) boots clean with no canary
  violation; the full SD-mGBA fixture suite (carousel/artwork, GB/NES
  full load paths, scene walk, settings) passes with canaries active.
  No memory overflow reproduced in emulation; remaining hardware-only
  variables are FPGA firmware pairing (see the FW5/K1.06 note in
  `hardware-test/ezfair/`) and IRQ/SD timing.

## 2026-12-08 — Root-cause the spurious save-load failures vs stock

- Line-by-line diff against upstream `ceab997` and the stock FW4/Kernel
  1.05 binary: stock `Loadsavefile` ignores `f_read` errors/short counts
  and always returns success, `Process_savefile` ignores its result, and
  stock `Read_SD_sectors` retries once then copies the SRAM window anyway
  and returns success. Our lane returned failure on any short/errored
  read or close error, propagated SD timeouts as errors, and aborted the
  boot ("File error") or showed "Load failed" — so a transient SD timeout
  that stock tolerated became a hard load failure. The stock payload has
  no "Load failed"/"Save failed" strings; both messages are ours.
- Fix keeps genuine-failure reporting without the spurious aborts:
  `Loadsavefile` retries the staged read up to three attempts and ignores
  a close error after a complete read-only read (staged bytes are already
  in RAM); `Read_SD_sectors` allows four attempts per four-sector burst
  before reporting failure (still never copies stale window data).
  Persistent read/short failures still return failure with no SRAM
  mutation. Host tests updated for the retry/close contract and the
  four-attempt budget; both pass. No hardware qualification claimed.
- Same audit, save-write side: stock `Save_savefile`/`SavefileWrite`
  ignored write/close results and always reported success. Ours reports
  failure (and keeps the pending-save flag), so `Write_SD_sectors` now
  also allows four attempts per burst (re-staging the burst each time)
  before reporting failure. The NOR-install catalog readback checks
  (`Loadfile2NOR`, plugin/Satoru/PocketNES loaders) were kept: they only
  fire when the persisted catalog entry genuinely differs, and their
  save/readback paths and page-mode handling are unchanged from stock.
  Full file-by-file diff vs upstream `ceab997` re-checked: FatFs
  (`ff.c`/`ffconf.h`/`diskio.c`) byte-identical, `GBApatch.c` identical,
  `Check_game_RTS_FAT`/`Get_saveMODE`/`Get_savefilesize`/
  `Wait_SD_Response` identical; remaining diffs are UI strings, the AMRE
  save-type fix and declarations.

## 2026-12-05 — Use the DE-compatible SD settings file on AIR

- Start and Interface update `/SYSTEM/SETTINGS.TXT`, creating `/SYSTEM`
  on a new card. The writer stages and closes a replacement, preserves
  unrelated settings and comments, and recovers from a missing primary.
- Interface adds View mode and Boot to. Shared names and values match
  supported DE settings. AIR currently renders one carousel layout for
  both the Horizontal and Vertical values.
- The host FatFs fixture passed fresh-card creation, exact preservation of
  unedited lines and recovery after a failed rename. The linked fixture
  exercised preview, Cancel, Save and return to Start with the SD writer.
  See the [artifact evidence](docs/themed-package-validation.json) and
  [next Settings checkpoint](HANDOFF.md#next-parity-checkpoint).

## 2026-12-05 — Add Settings categories and an Interface editor on AIR

- Settings offers Interface, Games & hardware and Help. The Games &
  hardware entry uses the original AIR clock, add-on, language, autosave
  and Mode B controls. Shoulders still switch pages on key release.
- Interface previews Theme and Colour and edits Thumbnails and Browser
  layout. A saves all changes through the existing AIR settings writer.
  B restores the previous appearance without a write.
- The production build, payload layout and update assembly passed with
  7,156 bytes of static EWRAM headroom. The new linked fixture covers
  preview, cancel, a single combined settings write and return to Start.
  See the [package record](docs/themed-package-validation.json) and
  [next Settings checkpoint](HANDOFF.md#next-parity-checkpoint).

## 2026-12-05 — Add AIR Start and runtime appearance

- Start opens on boot and from SD/NOR. It links to SD, NOR, Recents,
  Favourites, Settings and Help, and offers Theme and Colour controls.
  The shared boot setting keeps direct SD boot available.
- Light, Dark and RTC-based Auto use the AIR bitmap palette and the
  sixteen named DE selection colours. DSSMM defaults to Light/Pale Blue.
  On-device changes use an AIR settings word and override shared SD keys.
- The production build and update package passed structural checks.
  The linked fixture exercised boot, SD and Recents navigation and checked
  the new settings words with packaged assets. Physical settings writes
  remain unqualified. See [validation](docs/themed-package-validation.json).

## 2026-12-05 — Render artwork in the regular AIR NOR list

- The list shows the selected Title or Box artwork and gives the preview
  room beside the lower rows. Selecting a record without eligible artwork
  restores the full-width list. The existing NOR loader and scratch area
  are reused. Static EWRAM headroom remains 7,156 bytes.
- Both linked mGBA cases passed with a stubbed NOR catalog. The stock
  20-region image rebuilt byte-for-byte. The production update contains the
  expected payload and themed assets with the pinned LX16 tail. See the
  [validation record](docs/themed-package-validation.json).
- With the pinned stock asset available, the lane verifier now takes its
  mGBA assets directly from the checked package. The synthetic fixture
  remains available for hosted runs and custom package checks.

## 2026-12-05 — Animate AIR carousel artwork transitions

- Added a four-step vertical slide when adjacent, same-size artwork is selected
  in either the SD or NOR Title/Box carousel. The previous image is retained in
  a 19,200-byte lease below the existing `pReadCache` thumbnail scratch area;
  no additional static image buffer or cartridge protocol was introduced.
  Missing, nonadjacent or fallback-size art uses the static view.
- Feature source commit: `837da24`.
- The mGBA fixture observes intermediate rendered pixels for SD Title and
  stubbed NOR Title/Box transitions. `make verify-ezfair` passed (101s),
  including the host suite, linked EWRAM guard and all AIR emulator scenarios.
  `make -C ezfair package` and `python3 ezfair/scripts/verify_air_payload.py
  ezfair/ezairkernel.gba` passed. Payload: 693,952 bytes, SHA-256
  `bfa1504953a6bfe029be13d9381ed6ec4d36e99e66cff6dba9cbaec1c00076b1`;
  package: 2,123,424 bytes, SHA-256
  `79fb18e47b1a3ba9fee120b7a03182eacae8aba749eb916542d95327f408423b`.
  Static EWRAM headroom remains 7,156 bytes.
- This is local software evidence only; NOR catalog records are synthetic and
  AIR hardware remains unqualified. Next: fuller NOR list/catalog presentation,
  runtime themes and third-party plugin execution/ABI coverage.
  See `docs/themed-package-validation.json`.

## 2026-12-05 — Render GBA artwork in the AIR NOR carousel

- The static NOR carousel now reads each non-emulator catalog entry's stored
  four-byte GBA game code and loads matching Title/Box art from the selected
  DSSMM artwork root, falling back to stock Title art. Neighbor entries render
  scaled previews; invalid codes, emulator entries and missing images retain
  the NOR icon. No AIR NOR access or erase protocol changed.
- The linked mGBA fixture injects a three-entry catalog and verifies selected
  plus both neighboring pixels for Title and Box artwork. The complete SD mGBA
  suite, `make verify-ezfair`, `make -C ezfair package` and
  `python3 ezfair/scripts/verify_air_payload.py ezfair/ezairkernel.gba` passed.
  Payload: 693,416 bytes, SHA-256
  `085b46b11f78d6e27315a07a8cf9c0aa543aab0eb58f98fb4ab8e7c157ca4a9c`;
  package: 2,123,424 bytes, SHA-256
  `ba4cac40cd536056602cf786fe142817b182e70c9b2485643ec27f84f9a33a44`.
  Static EWRAM headroom remains 7,156 bytes.
- Evidence is local software only; the catalog is stubbed and physical AIR NOR
  behavior remains unqualified. Next: animated carousel motion and fuller NOR
  list/catalog presentation without expanding the EWRAM footprint.
  See `docs/themed-package-validation.json`.

## 2026-12-04 — Propagate AIR SD transfer failures

- Kept AIR's existing cartridge handshake. Each four-sector read burst gets
  its own retry budget. An exhausted retry reports failure before copying
  stale data, and a write timeout disables SD before returning failure.
- The host fixture exercises production transfer code with mock registers
  and DMA, including independent retries, an LBA crossing a 16-bit boundary,
  partial tails and timeout cleanup. Physical cartridge behavior remains open.
- The package preserves the pinned LX16 bytes and leaves 7,156 bytes of static
  EWRAM free. Package SHA-256
  `d7803461772ba7df2085842acb63bca600b6bdf67f80eff25225a424ab692fce`.
- [gbaSD review](docs/gbasd-review.md) records its supported hardware,
  contributors, license and relevance to AIR test design.

## 2026-12-04 — Add a memory-bounded AIR carousel presentation

- START+SELECT toggles the persisted static carousel presentation while SELECT
  retains Off/Title/Box cycling and can select Carousel Box. The SD screen
  centers the selected item and scales neighboring mirrored artwork into
  compact cards; the NOR view presents neighboring catalog names without
  changing AIR's NOR protocol. This is not yet DE's animated carousel.
- The mGBA SD fixture covers the chord, entry navigation, and scaled mirrored
  side artwork in Title and Box modes, and verifies selected artwork remains
  centered while neighboring previews load into the shared scratch buffer.
  `bash ezfair/scripts/test-air-sd-mgba.sh`,
  `make verify-ezfair`, `make -C ezfair package` and
  `python3 ezfair/scripts/verify_air_payload.py ezfair/ezairkernel.gba`
  passed. The payload is 692,928 bytes (SHA-256
  `393be7bb3cf1e0e71538899202781ad234d777eb2c30e2631bab9ca7beb0e414`),
  with 7,156 static EWRAM bytes free; package is 2,123,424 bytes (SHA-256
  `762ccc1f9686ca4fc33792393ab5167f7dd4b9ac1cfa0e7fb1189ad0434edf5b`).
  Full evidence is in `docs/themed-package-validation.json`.
- Evidence is local software only. Runtime themes, animation, fuller NOR
  presentation, third-party plugin execution, and hardware qualification
  remain open.

## 2026-12-04 — Require AIR NOR allocation ownership before erase

- Extended the extracted production-helper fixture to check that deletion
  accepts only fully allocated FAT spans and rejects mixed/free, zero-length,
  null and out-of-range spans. This exercises the latest guard without
  issuing any NOR operation.
- `bash ezfair/scripts/test-air-nor-catalog-host.sh`, `make verify-ezfair`,
  `make -C ezfair package` and
  `python3 ezfair/scripts/verify_air_payload.py ezfair/ezairkernel.gba`
  passed. The payload is 691,792 bytes (SHA-256
  `9ec23d03338baf32dac75a0461a8874058c0a5af88fac87ca7c553500bfa305f`),
  with 7,156 static EWRAM bytes free; package is 2,123,424 bytes (SHA-256
  `57c6cd51d1abef001ea0a431481118f284e7c3c5a99a963b012cee4cf2e7d4b5`).
  Full details are in `docs/themed-package-validation.json`.
- Evidence is local software only. No physical NOR erase or AIR behavior was
  qualified. Next: continue toward the SD/NOR carousel and broader NOR catalog
  parity while respecting AIR's limited EWRAM; plugin execution remains open.

## 2026-12-04 — Bound AIR NOR catalog removal

- NOR menu entry now rejects invalid catalog indices/counts, and deletion
  validates the selected page and FAT allocation span before touching flash,
  showing the localized file error on invalid catalog metadata.
  Catalog compaction stays within `MAX_NOR` and clears the vacated last slot,
  including when all 64 entries are populated. `FormatNor` now reports whether
  the user confirmed; cancellation leaves catalog and allocation metadata
  intact.
- `bash ezfair/scripts/test-air-nor-catalog-host.sh`, `make -C ezfair`,
  `make verify-ezfair`, `make -C ezfair package` and
  `python3 ezfair/scripts/verify_air_payload.py ezfair/ezairkernel.gba` passed.
  Software validation only; the AIR-specific NOR behavior remains unqualified
  on hardware; no AIR flash erase was exercised.

## 2026-12-04 — Strengthen AIR boundary and image-source checks

- Added exact maximum-length Favorite path coverage through list validation and
  production persistence/reload. The AIR image-bin host test now also asserts
  that extraction, successful edits and rejected edits never mutate the pinned
  source image.
- `bash ezfair/scripts/test-launcher-favourites-host.sh`,
  `bash ezfair/scripts/test-favourites-store-host.sh` and
  `bash ezfair/scripts/test-image-bin-host.sh` passed; `make verify-ezfair`,
  `make check-doc-pointers` and `git diff --check` passed.

## 2026-12-04 — Exercise Favorite creation through the FAT32 fixture

- Extended the mGBA SD write overlay to the Favorites-add scenario. Scripted
  navigation adds `/ROMS/AARDVARK.NES`, then checks production FatFs persisted
  that exact path and that the Favorites screen navigated back to `/ROMS`.
- `bash ezfair/scripts/test-air-sd-mgba.sh` passed all Title/Box/Recents,
  seeded Favorite, removal/reload and creation/reload scenarios. The add trace
  was `53a1b2c3d4e5f6a7c9ffffffffff00fffffffffffff4f5ff0500fffaffffff`
  with five overlay sectors and no overflow.
- `make verify-ezfair` passed the host suite, linked checks and mGBA fixtures.
  The host Favorites tests also round-trip the longest valid path through the
  production persistence functions. `make check-doc-pointers`, JSON parsing
  and `git diff --check` passed. This is software fixture evidence only.

## 2026-12-04 — Exercise Favorites writes through the FAT32 fixture

- Added a bounded, test-only SRAM sector overlay for the mGBA SD bridge;
  ordinary fixtures remain write-protected. The seeded Favorites scenario
  removes its entry through the production menu/FatFs path, reopens the list,
  and confirms the persisted file is empty.
- `bash ezfair/scripts/test-air-sd-mgba.sh` passed the original Title/Box/
  Recents scenarios and both Favorites navigation and write/reload scenarios.
  Software fixture evidence only.

## 2026-12-04 — Add a persistent AIR Favorites list

- START toggles launchable SD entries into a ten-path Favorites list; Help >
  SELECT opens it, A follows a saved path, and START removes an entry.
- Favorites use staged writes with backup recovery. Host tests cover path
  bounds, case-insensitive duplicates, capacity/removal, and preservation of
  the previous file across read/write/close/rename faults.
- `make verify-ezfair` passed all 12 host tests, linked payload checks, and
  mGBA replay for Help access, selecting a seeded Favorite and navigating to
  its directory, alongside Recents/artwork fixtures. `make -C ezfair package`
  produced a 2,123,424-byte DSSMM-themed AIR update with the pinned LX16 tail.
  Software evidence only; no AIR hardware is available.
- See `docs/themed-package-validation.json` (`favourites_checkpoint`).



## 2026-12-04 — Preserve AIR Recents during failed writes

- Stage and close the replacement before moving `RECENT.TXT` aside.
  When the primary file is missing, reopen history from the backup.
- The production functions passed host fault injection for read, write,
  close, rename and rollback failures, with retry and duplicate handling.
  The AIR build, lane verifier and LX16-safe update package passed. See
  the [validation record](docs/themed-package-validation.json).

## 2026-12-04 — Select and persist artwork style on AIR

- SELECT cycles Off, Title and Box using the existing AIR settings word
  and save path. Legacy enabled settings still follow the shared SD key.
- The linked mGBA fixture covers all three redraws and saved values, preserves
  an unrelated settings word, and boots a stored Title override on a shared
  Box card. Build, package and lane verifier passed, including replay with
  production assets. The package retains the pinned LX16 bytes.
- See the [validation record](docs/themed-package-validation.json) and
  [next parity checkpoint](HANDOFF.md#next-parity-checkpoint).

## 2026-12-03 — Render DSSMM Box art and transparent previews on AIR

- AIR reads the shared Title/Box setting at boot, centers 80×80 Box art in
  the SD preview and composites marked DSSMM transparency. GB, GBC and NES
  now use mirrored artwork alongside GBA.
- The native fixture replays navigation at the kernel's input polling
  boundary and checks both styles in independent boots. It checks mirrored
  NES art, transparent and opaque black pixels, and both game-code fallbacks.
- See the [validation record](docs/themed-package-validation.json) and
  [next parity checkpoint](HANDOFF.md#next-parity-checkpoint).

## 2026-12-03 — Load DSSMM mirrored GBA Title artwork on AIR

- AIR resolves the visible directory and filename through FatFs to look up
  mirrored GBA Title art. It tries the DSSMM game-code tree next and retains
  the stock game-code fallback.
- The mGBA fixture checks the preview pixels for a long-name ROM opened by
  alias, a malformed mirrored bitmap with valid DSSMM game-code art, and a
  game with only stock art. The AIR build, verifier and update-package check
  passed. See the [validation record](docs/themed-package-validation.json).

## 2026-12-03 — Build the DSSMM-themed AIR update

- Added the reproducible DSSMM bitmap skin and default update package,
  byte-exact stock image extraction and rebuild, named color editing and
  fixed-offset tests. The packaged LX16 range matches the upstream pin.
- Connected Help to Recents, repaired file selection through the SD
  browser's normal directory scan and reload history before recording.
- `make ezfair`, `make verify-ezfair` and production package verification
  passed. The native mGBA fixture confirms SD selection redraw and
  Recents-to-SD navigation. See [validation](docs/themed-package-validation.json)
  and [the next checkpoint](HANDOFF.md#next-parity-checkpoint).

## 2026-12-03 — image.bin rebuild framework and LX16-safe custom UI packaging

- Added `scripts/image_bin_tool.py` with extract/build/verify for AIR image.bin
  regions (GBA BGR555 PNG round-trip for image regions, raw for manuals/gap/LX16).
  The tool always preserves the pinned LX16/FPGA tail and rejects tail corruption.
- `package_air.py` now accepts custom `image.bin` assets when size and LX16 tail
  match; the full upstream SHA-256 is no longer required for custom UI builds.
  `tests/test-air-payload.py` covers custom-UI-allowed, wrong-size and bad-LX16 cases.
- `make -C ezfair image-extract/image-build/image-verify` added; `build-image/`
  ignored by existing build* rule. `test-image-bin-host.sh` added to host suite.
- Local `make verify-ezfair` PASS: host suite (now includes image-bin round-trip/
  LX16 guard), payload checks, cppcheck, mGBA fixture. No AIR hardware qualification.

## 2026-12-03 — Browser highlight, compact Recents and package smoke

- SD/NOR browser rows now draw selected text at 0x7FFF and selection bars over
  the full row/icon area; Refresh_filename redraws icons to avoid transparent
  selection artifacts. `make verify-ezfair` PASS after the change.
- Added a minimal Recents page (PAGE_NUM RECENT, L/R reachable, 10 entries *
  128 bytes EWRAM, `/SYSTEM/RECENT.TXT` on SD). Launches from SD menu record
  the full path; selecting a recent rescans the target directory and positions
  the cursor. No permanent large path cache; RAM cost 1,280 bytes.
- `verify-air.sh` smoke-tests real package assembly/verification when the
  pinned upstream `image.bin` is available locally. Offline synthetic package
  coverage remains in `tests/test-air-payload.py`.
- Local `make verify-ezfair` PASS on merge `749b1e1`: host suite 8/8, payload
  checks, cppcheck, mGBA fixture. Payload 689,048 bytes; static EWRAM free
  8,436 bytes; IWRAM gap 10,768 bytes (link-time bounds). No AIR hardware
  qualification.

## 2026-12-03 — Long-name records, save error paths and the adapted host suite

- Long names now keep a bounded display field and address FatFs through its
  unique 8.3 alias. FatFs supplies `altname` for every entry it can read, so
  entries without an alias are rejected instead of being opened through a
  possibly colliding truncated prefix. `MAX_folder` moved from `0x100` to
  `0x60` to pay for the per-record alias; `MAX_files` stays at `0x200`, and no
  browser capacity was reduced.
- `Loadsavefile` now stages the complete save in `pReadCache` before touching
  cartridge SRAM, and fails without mutation on a short read, read error or
  close error. `Save_savefile` and `SavefileWrite` now check every `f_write`
  and `f_close` result and report failure. AIR still has no journal/transaction
  layer, so a media failure during a multi-sector write can leave an incomplete
  save; the tests record that limitation rather than claiming atomicity.
- Added the AIR host suite and verifier checks: kernel size guard at the
  `0x100000` asset boundary, FatFs long-name identity, save creation/full-size/
  failure reporting, save-load clamp and fault staging, launcher navigation,
  launcher name policy, IWRAM/EWRAM static placement, and preprocessed
  Cppcheck input. Test names match the DE lane where the check is equivalent;
  DE-only carousel, NOR catalog, themes, artwork, PSRAM and favourites/Recents
  checks have no AIR implementation and are documented as not applicable.
- The Makefile `.gba` recipe rejects payloads at or above 1 MiB and reports the
  remaining asset-boundary headroom. The linked payload is 687,176 bytes.
- `make verify-ezfair` passed locally in 39s on `af1e108` plus this change:
  host suite 8/8, structural payload checks, and the mGBA FAT32 fixture. Static
  EWRAM headroom is 9,716 bytes and the IWRAM static-to-IRQ-stack gap is
  10,768 bytes. These are link-time bounds, not runtime high-water marks. No
  AIR hardware is available; nothing here qualifies a card.

## 2026-12-03 — Package and emulate the AIR update

- Added `scripts/package_air.py` and an opt-in `make package` target. It places
  the linked payload at offset 0 and the pinned upstream `image.bin` at
  `0x100000`, matching `Link_kernel_image.exe`; assembly rejects a different
  asset size or SHA-256. A downloaded run produced a 2,123,424-byte local
  `build-package/ezairkernel.bin` without committing or publishing it.
- Added an mGBA fixture that embeds a generated FAT32 SD image in ROM and wraps
  AIR's FatFs, disk, RTC and save seams. `verify-air.sh` now mounts the image,
  reads `/SYSTEM/PLUG/nes.bin`, `/ROMS/PROBE.NES` and the synthetic
  `AIRTEST.GBA` launch target, and checks the SRAM trace plus the GBA launch
  menu. This is emulator evidence only; it does not prove card boot, plugin
  execution or physical AIR compatibility.
- Focused host tests cover the update layout and pinned-asset rejection.
- `make verify-ezfair` and `make check-agent` passed locally at `84d5b7b`.
  [Hosted AIR checks](https://github.com/voluptuary/dssmm/actions/runs/47153271728)
  passed for the same commit after the shared pointer allowlist was updated.
  An earlier `329795c` run failed only on the missing `build-mgba/` pointer and
  was superseded; no kernel input changed. Evidence remains software-only.

## 2026-12-03 — Fit AIR's linked static data in EWRAM

- The upstream baseline map ended static EWRAM at `0x02040628`, 1,576 bytes
  beyond the GBA's EWRAM boundary. Removed its unused Recents reader, renderer,
  launch branch and 5,120-byte cache. The stock menu did not expose Recents.
  No browser entries, cheat capacity, or NOR transfer space were reduced.
- `make ezfair` and `make verify-ezfair` passed with devkitARM GCC 16.1.0 on
  `6d22b83` plus this change. The verifier reports 3,444 bytes of unallocated
  EWRAM above static data, and a 686,824-byte payload ending below the fixed ROM
  asset segment at offset `0x100000`. It rejects both static EWRAM overflow and
  payloads that overlap the asset segment. This does not measure runtime heap use.
- [Hosted AIR checks](https://github.com/voluptuary/dssmm/actions/runs/47145905151)
  passed for `5563b1d`.

## 2026-12-03 — Begin DSSMM browser parity

- Ported DE-style vertical wrapping to the SD and NOR lists. SD selection
  survives tab changes and rescans, including offsets beyond 255 entries.
  Directory changes are bounded and commit the new path only after FatFs
  accepts it.
- Guarded directory capacity, empty and folder-only selections, short
  filenames, and incomplete thumbnail reads. Entries with names of 100
  bytes or more are skipped until full-length name handling is ported, so a
  truncated name cannot be used as a launch or deletion target.
- `make ezfair` and `make verify-ezfair` passed with devkitARM GCC 16.1.0
  from base `08915a5516cb3fd41d38ba24001deadbc22f70e6` plus these lane changes.
  Logs: `build/build-ezfair.log` and `build/verify-ezfair.log`. The verifier
  exercised empty/single/short/full lists, wrap, scrolling, stale selection
  and file-row bounds; the isolated payload measured 687,248 bytes with
  entry offset `0xc0`. This is host and build evidence only.
- [Hosted AIR checks](https://github.com/voluptuary/dssmm/actions/runs/47145222695)
  passed for `6d22b83`.
- Continue with the AIR list renderer fixture and asset layout in `HANDOFF.md`.

## 2026-12-03 — Harden the AIR payload verifier

- Added focused positive/negative tests for the GBA header checker and made the
  verifier build into `build-verify/ezairverify.gba`, preserving normal build
  outputs. It checks header structure, entry-point bounds and checksum only.
- `make verify-ezfair` passed before integration at base `7fe32b7`, and again
  in the clean full-lane run at `2eb4cf6`: 687,032-byte payload, `ezairverify`
  title and entry offset `0xc0`. This is structural software evidence only;
  bootability and hardware compatibility are not established.

## 2026-12-03 — Validate the initial AIR payload

- `make verify-all` passed for all five projects. On the AIR lane, the verifier
  built `ezairkernel.gba` in 8 seconds; this is only the GBA payload, not a
  complete AIR update image.
- The sweep ran at source commit `263910e` with only the pending
  `ezfair/CREDITS.md` documentation edit. `make check-agent`,
  `make check-isolation`, both project isolation/merge tests, and
  `make check-doc-pointers` passed afterward. No AIR kernel inputs changed.
- AIR remains experimental and physically unqualified; no hardware behavior
  is claimed.

## 2026-12-03 — Establish EZ-FLASH AIR lane

- Added the initial `ezfair` project from EZ-FLASH AIR upstream commit
  `ceab997cce40f87d99e03dd807818520c577b00a`, retaining its Apache-2.0 license
  and recording bundled component provenance.
- Added Linux build dispatch and a case-sensitive-filesystem shim. The current
  stage builds only the GBA kernel payload; DSSMM UI work and hardware
  qualification remain open.

## 2026-12-08 — Built-in image viewer (AIR type 8)

Embedded the pogo.gba JPG/BMP/GIF/PNG viewer (`third_party/image`,
pinned `c257938`) as AIR plugin type 8 through
`Air_LoadBuiltinPlugin2NOR()` ("IMAGE VIEWER"/`img.gba`), with the DE
`icon_IMG` system icon embedded in-kernel. AIR's PLUG-first lookup is
preserved, so a user `/SYSTEM/PLUG/<ext>.*` still overrides the
built-in. Type 8 skips the `.esv` savefile stage (no save state).
Kernel 847,864 bytes (200,712 below the 1 MiB boundary). Evidence:
`make verify-ezfair` PASS incl. new SD-mGBA fixture scenario 26
(`--image-test`: real menu launch, argument-block asserts),
`make verify-all` PASS. Software evidence only; AIR hardware
unavailable, no qualification claimed. Detail: `docs/plugins/IMAGE.md`.

## 2026-12-08 — Built-in Atari 2600 (AIR type 9)

Embedded the pogo.gba A26 v0.3.14 player (`third_party/a26`, pinned
`d0bbdaf`) as AIR plugin type 9 through `Air_LoadBuiltinPlugin2NOR()`
("ATARI 2600"/`a26.gba`), with the DE `icon_a26` asset embedded
in-kernel. PLUG lookup still wins on AIR, consistent with the other
AIR built-ins. Kernel 887,328 bytes (161,248 below the 1 MiB
boundary). Evidence: `make verify-ezfair` PASS incl. SD-mGBA fixture
scenario 27 (`--a26-test`). Software only; no AIR hardware claim.
Detail: `docs/plugins/A26.md`.

## 2026-12-10 — Hardware audit fixes (field garble + blue-screen reports)

Full diff audit of ezfair vs pinned upstream `ceab997` after a real-AIR
report (garbled live menu tiles with readable splash/backgrounds, then
official package hanging on a blue screen). Proven by disassembly:
`NORflash_OP.c NorPollStable` was emitted out-of-line in ROM and called
after `SetRompage_MODE` remapped the aperture to the NOR page (upstream
polls were inline in IWRAM), bounded, and proceeded-as-success — NOR
writes could corrupt catalog/game data persistently. Fixed: poll is
now always-inline in its IWRAM callers with a 16M bound; timeouts issue
chip reset and propagate as errors through `Block_Erase`/
`WriteFlash_with64word`/`Loadfile2NOR` (return 3, catalog not saved),
all `Air_FlushNorBlock` streaming loaders (failure latch checked before
catalog save), `FormatNor`, and the NOR delete path (erase checked
before catalog removal is persisted). `Ezcard_OP.c NorPollStable` pinned
always-inline (was inlined; now guaranteed).
- Themed bitmap draws: per-pixel CPU copy straight to VRAM (multi-frame
  tearing on hardware, invisible to mGBA) replaced by DMA for the
  identity/DSSMM-skin cases (`AirAppearance_DmaOk`) and one-row EWRAM
  staging + DMA otherwise (`air_appearance.c`, `draw.c`). First attempt
  (full-frame compose into `pReadCache`) broke the SD fixture via the
  thumbnail buffer alias at `pReadCache+0x10000`; row staging avoids it.
- SD retries no longer re-issue sector registers into a possibly
  in-flight burst: disable window + `delay(200000)` recovery interval
  before each retry (read and write paths).
- `FW_update`: per-block SPI busy poll now retries the block 8 times
  and restarts the whole image once instead of halting mid-program on
  the first timeout (partial FPGA bitstream risk). CRC gate unchanged.
- Harness: boot and package harnesses (`build-air-boot-harness.py`,
  `build-air-package-harness.py`, incl. fragmented extraction,
  populated+fragmented package capture, memory canaries) are now gated
  in `verify-air.sh` instead of documentation-only; captures always run
  under `xvfb-run`. Placement guard now also requires `Block_Erase`/
  `WriteFlash_with64word`/`Save_info_2_NOR` in IWRAM and forbids an
  out-of-line ROM `NorPollStable`.
Evidence: `make verify-ezfair` PASS (719 s) incl. gated boot/package
harnesses and placement guard; `nm` confirms no `NorPollStable` symbol
(inlined) and NOR writers at `0x0300xxxx`. Software/emulator evidence
only — AIR hardware remains unavailable and unqualified; the field
report's exact cause (static corruption vs redraw tearing, FW-update
prompt/A-press, NOR writes, flashed asset sha) still needs reporter
answers. Also fixed in passing: `scripts/assemble-showcase-gifs.py`
registered in `SHARED_TOOLS` (`project_policy.py`, on `dssmm`), which
had broken project verification since the media commit.

## 2026-12-10 — Roll updated pogo.gba PCEAdvance + PocketNES

Vendor tree updated on `dssmm` (see `third_party/pceadvance/UPSTREAM.md`,
`third_party/pocketnes/UPSTREAM.md`): PCEAdvance `pce.gba` `d02ee10d…`
(exit-sequence visoly fixes: PocketNES sequence port, `init_flashcart`
lr save/restore, `get_word` RLE decrement, multiboot removed) and
PocketNES `nes.gba` `6ee9fbdf…` (9.99 rebuild-tree adoption,
probe-disabled hardware-validated candidate). Lane scripts: PCE pin
sha; PocketNES now verifies + stages the vendored release binary
(offline rebuild in this container drifts from release bytes).
Full `make verify-ezfair` PASS incl. gated boot/package harnesses,
SD-mGBA fixture and payload tests. Software/emulator evidence
only; AIR hardware remains unavailable and unqualified.

## 2026-12-10 — Port remaining DE fixes (audit)

DE→AIR port audit found four applicable gaps, now ported:
cheat-parser NUL termination (DE `a6c3aaf`): `_klen`/`_vlen`
bounds leave NUL room in `Get_KEY_val`/`Get_CHT_val`/
`Get_all_Section_val`, global `_paramv` terminated at entry and
after each `0xd` trim, multiline append bounded at
`MAX_BUF_LEN-1`; saveMODE table scan bound `3000` →
`sizeof(saveMODE_table)/sizeof(SAVE_MODE_)`; Shell sorts for
`Sort_folder`/`Sort_file` (AIR tie-breaks preserved); and the
exFAT ≥100-char LFN gap from DE `a948b93`: alias-less long names
were dropped at scan (invisible in browser) — records now keep
the truncated display prefix plus the full LFN in an 8-slot
per-scan overflow table (EWRAM-budgeted; placement guard passes
at 4,500 B free), resolved transparently in
`File_io_name`/`Folder_io_name` so launch/art/delete paths
address the real file. Full `make verify-ezfair` PASS incl.
long-name host test and placement guard. Software/emulator
evidence only; AIR hardware remains unavailable and unqualified.

## Info board row and theme logo follow-up

`b15f072c`: `make verify-ezfair` passed (`build/verify-ezfair.log`). mGBA AIR virtual SD fixture in Light and Dark: 3072 logo pixels matched the source BMP in BGR555, and all 308 outline pixels matched the theme color in each capture. The board row starts at y=96. Cartridge testing is pending.

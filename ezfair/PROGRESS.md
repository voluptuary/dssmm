# ezfair progress log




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

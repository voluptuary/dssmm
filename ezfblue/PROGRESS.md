# ezfblue progress (compact)

## 2026-12-29 — Remove redundant cheat section guards

- Removed the duplicate `section_len` check in both cheat section readers;
  the original `MAX_KEY_LEN - 1` bound remains. Source `56e1b46b` passed
  `make verify-ezfblue` (121s); Cppcheck no longer reports
  `identicalInnerCondition`. See `build/verify-ezfblue.log`. Software only.

Purpose: current working record, newest first. The full pre-compaction journal is
preserved verbatim at `docs/history/journal-pre-compaction-2026-11-26/PROGRESS.md`.

Keep new entries short: what changed, how it was verified, the exact source
commit/build, and the evidence file. Do not paste full logs or release bodies.

## 2026-12-27 — Themed Info page

- Settings > Info presents the themed EZ-FLASH logo, kernel version, board
  variant, and project link. Help retains offline topics. Source `8ee1ff40`
  passed the full verifier and both theme captures; see
  [validation](docs/info-page-validation.json).

## 2026-12-27 — Shared browser graphics and Online Help

- NOR, Horizontal, and Vertical share a lossless scanline pool; List repeats
  two aligned rows. Artwork motion and dirty repairs use the same background
  source as a full draw. Accent icons share indexed shapes.
- Online Help draws the repository address in a procedural popup over the
  grid. Standalone payload measured 1,518,624 bytes; the stock seal remains.

## 2026-12-27 — Procedural popup chrome

- Replace both built-in MENU textures (8,760 linked bytes) with the same
  two one-pixel black frames and alternating one-pixel stripes used for
  NOR, SD and Settings dialogs. Row repairs share the procedural fill.
  `test-popup-chrome-host.sh` checks the exact Light/Dark frame and stripes;
  the normal verifier still checks the stock-size update seal.

## 2026-12-26 — Ordered EZ core

- BLUE now runs the canonical 33-test EZ core before lane-owned checks.
  `make verify-ezfblue` passes in 115s on dirty integrated worktree based on
  `90afc3f22e66` (36 suites); software evidence only. Added production-backed
  `test-kernel-size-guard-host.sh` and behavioral `test-system-path-lookup-host.sh`,
  and a file-start attribution header to `targets/blue/source/draw.c`.

## 2026-12-24 — Harden mGBA window discovery

- Native launch/menu-preview fixtures now poll for the mGBA window with a
  bounded retry instead of aborting on transient `xdotool search --sync` X
  errors (`64ea3127`). On clean integrated tree `e0541158`, `make verify-all`
  passes all lanes; BLUE verifier PASS (114s; log sha256
  `317daceb76f14c43ef6e27de9fcd0c2eabde536c4b0be0f6f323dcf83e95a5e3`).
  Software only; hardware untested.

## 2026-12-17 — Prepare refreshed v8.5.0-blue plugin build

- Updated lane build pins/plugin notes for upstream plugin refreshes. Full
  `make verify-ezfblue` passes (228s; `build/verify-ezfblue.log`); public asset
  remains unchanged pending the authorized in-place replacement. Software
  evidence only; hardware untested.

## 2026-12-16 — Reduce artwork-carousel repeat delay

- Commit `7eee48b1` divides the thumbnail-carousel repeat delay by five at all
  six navigation sites; the 1–3 frame waits truncate to zero. Plain-list
  navigation is unchanged. `test-thumbnail-repeat-delay-host.sh` and full
  `make verify-ezfblue` pass (146s; `build/verify-ezfblue.log`). Software
  evidence only.
  Correction: the poll restoration must keep the original two-phase
  handshake (wait res!=0, then res!=1); the bounded rewrite had
  inverted the second phase to wait FOR ==1, dropping buffer
  control before the FPGA transfer finished -> SD GBA white screen.

## 2026-12-11 — Plugin roll: PCEAdvance v7.7.3, Image v1.0.3, Satoru v1.02, GBAmp3 built-in

- Same roll and root cause as the DE lane (see ezfomegade
  PROGRESS 2026-12-11): the 8.5.0 black video came from the
  first built-in pogo PCEAdvance payload (VDC DMA burst offset +
  chrsettle frame-skip), not a kernel launch-path change.
  Bloody Wolf (USA) verified in stock mGBA: previous payload
  100% black, v7.7.3 title screen.
- PCEAdvance v7.7.3 binary (`a4aa5f4e…`), Image v1.0.3
  (92,920 B), Satoru v1.02 (ezflash 172,684 B), S8GBA/NGPGBA
  `feed8c7` Makefile fix; new built-in GBAmp3 v1.0.0 (type 15,
  `.mp3`) with payload test + native-launch case.
- Verification: `make verify-ezfblue` PASS; kernel 2,071,136
  bytes, 26,016 below the 2 MiB limit (packaged BLUE image size
  unchanged). Software evidence only.

## 2026-12-10 — 8.5.0 in-place correction: PCEAdvance v7.7.2 + launch-path fixes

- PCEAdvance binary updated v7.5 -> v7.7.2 (pogo.gba release asset, sha
  verified; shared third_party). PocketNES bootmode 3 -> 5 restored.
  Bounded hardware polls in Send_FATbuffer/Save_info restored to
  unbounded waits (8.4.3 semantics). Full lane verifier passes;
  hardware retest pending owner. Assets replaced in place at 8.5.0.

## 2026-12-09 — Built-in GBAvid + S8GBA + NGPGBA; Satoru pin refresh

- GBAvid (type 10), S8GBA (type 13, SEGA 8-bit systems) and NGPGBA
  (type 14) embedded from the shared vendored sources
  (`third_party/gbavid`, `third_party/s8gba`,
  `third_party/ngpgba`), joining Satoru/PocketNES/Image/A26/PCE.
  Folder Shell sort and NOR policy bounds were already in place
  (verified in the audit pass; no change).
- Satoru pin refreshed via the shared `third_party/satoru` update
  to pogo.gba `main` `4e24e7f` (lane script revision bumped).
- Verification: boot-harness fault capture (banded error), folder
  capture, explicit native-launch mGBA cases
  (`gbavid-plugin`/`s8gba-plugin`/`ngpgba-plugin`, bootmode-3
  handoff), menu-preview fixture, payload tests for types
  10/13/14, and `make verify-ezfblue` PASS. Folder names render
  blank in the boot-harness SD image on this lane (pre-existing
  harness-environment behavior; name path untouched here).
  Kernel 2,003,680 B (93,472 below the 2 MiB limit). Software
  evidence only; no hardware claim.

## 2026-12-09 — Adversarial audit fixes

- Check_saveMODE loop bound is now
  sizeof(saveMODE_table)/sizeof(SAVE_MODE_) instead of a hardcoded 3000.
- showcht.c: Get_CHT_val now NUL-terminates the global value buffer after
  stripping the CR (single-line and multi-line paths) and clears it per
  line; dead Get_KEY_val guard widened to leave room for the terminator.
- draw.c DEBUG_printf: vsprintf -> vsnprintf (no live callers).
- Verified already-correct (no change): Shell-sort folders with
  MAX_folder clamp, NOR filename copy (entry length guard), NOR policy
  span/allocation bounds, artwork-record validation (size/magic/hash).
  Note: folder names render blank in the boot harness SD image on this
  lane (pre-existing harness-environment behavior; name path untouched
  by this change, verifier mGBA fixtures pass).
- Boot fault capture + `make verify-ezfblue` + explicit menu-preview
  mGBA fixture PASS. Software evidence only; no hardware claim.

## 2026-12-09 — Boot SD-init error band

- `f_mount` failure now clears a white band before drawing the
  init-error/power-off lines; the packed splash (health-warning
  layout, identical across lanes) previously drew through the same
  band. Before: overlapping garbled text (boot-harness capture with
  `--sd-fault-mode 2 --sd-fault-param 200`). After: legible banded
  error. Mirrors the ezfair fix from the same day.
- `make verify-ezfblue` PASS. Software evidence only; no hardware claim.

## 2026-12-08 — .agv video file icon

- Added original film-strip video icon (`images/icon_video.png` +
  generated RGB555 bitmap header `icon_video.h`, 16x14 @16bpp in
  the existing `gImage_icon_*` layout) and mapped extension
  `agv` to it in `Launcher_GetFileIcon`, matching the EXE/IMG icon
  palette (grey frame, white body, blue play triangle). This is
  the same default icon added on SuperFW for its bundled GBAvid;
  this lane has no built-in GBAvid, so playback still uses a user
  `/SYSTEM/PLUG/agv.*` plugin when present.
- Evidence: lane verifier passes; no hardware claim.

## 2026-12-08 — PogoShell full-path ABI + plugin refresh (pogo.gba 3afa421)

- `make_pogoshell_arguments` now appends the selected file's full
  path as a third string in the 96-byte ABI block (bounded), after
  the unchanged plugin/file short-name strings and table fields —
  the BLUE port of SuperFW PR #34. Older/external plugins stop at
  the second string and are unaffected; storage plugins (new
  GBAvid) open the passed path directly instead of scanning the card.
- Built-in Satoru/PocketNES refreshed from pogo.gba `3afa421`
  (third-audit SRAM chain bounds in both; sizes 167,988 / 179,824
  bytes). Lane build-script pins bumped accordingly.
- `make verify-ezfblue` PASS. Software evidence only; BLUE remains
  physically untested.

## 2026-12-08 — Adversarial audit residuals

- Bounded NOR toggle-bit polls in `Save_info_2_NOR` (with IME-safe
  abort), `BlueVendor_Block_Erase`, `WriteFlash*` and the chip-erase
  completion loop; bounded both `Send_FATbuffer` waits. The flash
  guards host test now extracts `NorPollStable` with the wrappers.
- `DrawHZText12Surface`: effective-length clamp now applies when
  `len==0` too (long strings previously drew past the right edge),
  GBK lead/trail ranges validated, glyph index bounded by
  `sizeof(acHZK12)`.
- `GBApatch`: `make_pat_name`/`make_mde_name` terminate bounded
  copies and reject short names. (`Check_mde_file` already clamped
  its read; NOR loader entry already guards catalog-full/size.)
- `showcht`: section-name copies bounded in all three parsers.
- `make verify-ezfblue` PASS. Software evidence only; BLUE remains
  physically untested.

## 2026-12-01 — Built-in Satoru patch application

- Firmware builds now apply the Satoru patch in an isolated scratch Git tree. The previous nested build could silently skip the patch and cache the stock core. Incorporated the display startup and Palette back-out fixes from pogo.gba `bee3304`.
- DSSMM's controls test passed on the patched generic core with `dmg-acid2.gb` and `cgb-acid2.gbc`; physical BLUE testing is pending.

## Latest checkpoint

8.4.2, normal release (`v8.4.2-blue`, source `0667532b`) is published. Full local and hosted checks passed; downloaded assets match. BLUE remains physically untested; the sealed image still needs updater verification.

## Recent entries

## 2026-11-30 — Satoru text-menu polish

- Satoru's main menu again uses text rows; entries that open another menu end
  in `->`, the redundant first-level Palette entry is removed (Display keeps
  `Palette: <name>->`), and the version line is centered on the bottom row.
- Patched generic payload: 135,444 bytes, SHA-256
  `516483415646e2036c1d14e551e7bbcba80ce1fb6fad634c3aa75589cd9c24a1`.
  `make verify-ezfblue` passed with the exact decoded payload, seal and both
  Acid2 loader cases. No physical cartridge test.
## 2026-11-29 — 8.4.2, normal release publication

- Tag/source: `v8.4.2-blue` / `0667532be999f6d0f43a8e01380b679989d6b074`. `make verify-all` exited 0, this project reported PASS, and hosted run `46266218456` succeeded.
- All downloaded assets matched local bytes. Evidence: `docs/releases/v8.4.2-blue-publication.json`.
- BLUE remains physically untested; the sealed image still needs updater verification.

## 2026-11-27 — Recent artwork path correction

BLUE source f1a9d64 retains complete names beyond the old 99-byte index limit and
loads Start/Recent artwork using the resolved ROM directory. The project
verifier passed. An exFAT/mGBA card-model fixture showed a visible Recent name
with generic art before the correction and matching art afterward. See
`docs/recent-art-2026-11-27.json`. Owner hardware qualification remains open.

## 2026-11-23 — Reproduced silent SD launch refusal without FAT alias

- Native mGBA actual launch UI/path replay: SFN case reaches all phases, exFAT-
  style alias-free long name silently returns before load. FatFs confirms no SFN
  on exFAT. Corrected optional-alias/canonical paths and clipped-name lookup by
  recorded directory entry; file/PSRAM record sizes and hardware protocols stay.
- Added production-helper sanitizer and native mGBA launch fixtures. FAT/exFAT,
  long filename and quick-clean pass; disabled-addon fallback oracle now accounts
  for its intentionally absent patch stage. Full validation is next. Reports are
  not physically qualified, and no release has changed.

- Full local production verifier passed, including stock-size image/layout and
  existing suites. All5 native mGBA launch cases now reach expected handoff;
  disabled-addon quick mode correctly skips patching. Sanitized actual path
  helpers pass. Proceed with project-only commit/push/PR and hosted checks.

- PR18 merged980ba8f after clean source45095029573 and all4 integration45095035057
  passed. Forced local production rebuild, layout and sealed stock-size package
  pass. Ignored BLUE-only hardware-test imagef88a7bd and JSON are ready; no public
  release/tag/FPGA changes or hardware qualification. Normal lane synchronization
  preserves the full tree and the separate active SuperFW build.

2026-11-23: Owner now authorizes publication of affected SD-launch kernels. Prepare8.4.2-blue-test5 from previously validatedf88a7bd correction; only version/notes changed. Preserve firmware-free sealed stock-size packing and all hardware warnings. Final production rebuild/package and hosted checks required before publish.

2026-11-24: v8.4.2-blue-test5 published at9bc24e0 after source45293538639 and all4 PR24 CI45293549636 passed. Firmware remains sealed stock2124252B; firmware and full folder-art.zip downloaded byte-identically, canonical notes match, latest restored/verifiedDEv8.4.1. Physical BLUE operation remains untested. Publication JSON retained. Superseded Test4 page removal follows root archived metadata; retain tag. Synchronize via dssmm.

Owner relabel2026-11-24: current public BLUE Test5 is v8.4.1-blue-test5, matching DE/OMEGA8.4.1. Same release ID/source9bc24e0 and assets verified unchanged. Preserve this owner label; original8.4.2 publication report records history. Embedded binary version remains unchanged; coordinate future EZ versions, never silently replace the existing binary. See blue-test5-owner-relabel.json.

## 2026-11-07 17:31 UTC — 8.3.0 follow-up release and repository cleanup started

- **User request:** incorporate the hardware-tested F-011/F-036 fixes into this repository's existing 8.3.0 release, update release notes, commit/push/create a PR, rename the audit ledgers to uppercase filenames, update every current reference, and remove superseded `files/carousel-performance/` and `files/upstream-ui/` artifacts if no active workflow needs them.
- **Target clarification:** the PR/release target is this checkout's `origin`, `voluptuary/ezfode-dssmm-kernel`. `merkin-agent/ezfode-dssmm-kernel` is the fork where this work was previously carried out and is not the current publication target. The user clarified this after an initial mistaken interpretation; no Merkin release or branch was modified.
- **Starting state:** branch `fix/save-and-settings-transactions` at `fc430da` (current `origin/main`), with F-011/F-036 source/test work and audit notes uncommitted. Existing `origin` release `v8.3.0` has the earlier 2,012,736-byte asset. Existing `CHANGELOG.md` already carries the cumulative release sections.
- **Folder decision:** verified `files/upstream-ui/` and `files/carousel-performance/` are referenced only from historical audit prose and their own raw logs; no production source, test script, or build uses them. `test-upstream-ui-host.sh` compares current code to Git commit `1cca2d6` and does not load those folders. Their integration/results are summarized in `files/REVIEW_ARCHIVE.md`, `HANDOFF.md`, and this ledger, so the raw folders are being removed and obsolete path claims are being corrected.
- **Changes already in progress:** renamed `handoff.md`/`progress.md` to `HANDOFF.md`/`PROGRESS.md`, replaced current references to lower-case names and the former prompt filename, updated the audit script's checkpoint filename, added the save/settings fix to the 8.3.0 changelog, and removed the superseded evidence folders and user-authorized integrated Claude patch archive. Root `AGENTS.md` is the current instruction file. A duplicate `files/AGENTS.md` deletion was already present in the shared worktree; preserve that state.
- **Next:** correct historical status wording and stale references, refresh the official candidate at `files/candidate/8.3.0/`, run the full audit/build, prepare the source ZIP from the final commit, commit and push to `origin`, create and merge the PR if repository rules permit, then update this repository's existing v8.3.0 tag/release assets and verify remote hashes. Never publish the candidate to `merkin-agent`.
- Completion: all this platform's published release bodies match canonical notes on GitHub; release metadata/assets are unchanged. Shared commit72f5fe293f8a3ec62ddf24852917af0b340e9b4f is synchronized across all branches. No kernel inputs changed.

2026-11-21: Added opt-in own-kernel mGBA native visual reference with nine
separate-boot scenes, deterministic clock/files/artwork and SRAM completion
checks. No hardware action/driver change. See docs/NATIVE-MENU-PREVIEW.md.
Production verifier and screenshot validation recorded before integration.

Native9-scene stock mGBA run and normal full project verifier passed. Added
Start clock draw used by the real native Start loop and retested scene0. Exact
capture/source hashes and limits: docs/native-menu-preview-validation.json.
No production behavior/driver changes or hardware qualification.

## 2026-11-07 17:15 UTC — F-022/F-032 evidence recheck after hardware report

- **Objective:** Test whether remaining NOR issues have a revision-agnostic code fix using current repository mapping and primary vendor/product sources.
- **Repository evidence:** `source/ez_define.h` maps settings, save records, and NOR catalog to `0x7B0000`, `0x790000`, and `0x7A0000`; `Save_info` erases a full `0x10000`-byte sector. No project-owned revision-specific reservation map documents `0x7C0000`. It cannot safely be treated as spare merely because current kernel metadata uses three other offsets.
- **Primary-source check:** EZ-FLASH's [original Omega DE download page](https://www.ezflashomega.com/pages/EZ-Flash-Omega-Definitive-Edition-Downloads.html) says the latest package is applicable to Rev.A/Rev.B, that Rev.B firmware added S98 `020` support, and that an earlier firmware fixed EEPROM-save behavior on a “specific S71 chip.” It does not identify that S71 orderable part or define a spare S71 sector map. Infineon's [S29WS512P datasheet](https://www.infineon.com/assets/row/public/documents/10/49/infineon-s29ws512p-s29ws256p-s29ws128p-512-256-128-mb-32-16-8-m-x-16-bit-1.8-v-simultaneous-read-write-flash-datasheet-en.pdf) confirms the sector-erase table's 3-second maximum excludes the embedded `00h` preprogram step. Those values therefore do not bound total erase duration. No source establishes identical S71 parts/protocol/timing across all accepted revisions.
- **Conclusion:** No hardware-agnostic F-022 timeout or F-032 shadow sector can be added safely from the available evidence. The missing inputs are actual S71 part markings/revision-to-part mapping and an authoritative firmware/kernel S71 allocation map. Keep both findings open; no NOR code changed. Third-party board reports were not used as allocation authority.
- **Validation/state:** Read-only source/vendor review only. The current candidate remains 8.3.0, and the user's normal boot/save/settings hardware result is recorded above. No commit, push, or release change.

## 2026-11-07 17:13 UTC — Owner hardware report for save/settings candidate

- **Phase/subsystem:** F-011/F-036 candidate validation. **Candidate (now at release path):** `files/candidate/8.3.0/ezkernelnew.bin`, SHA-256 `bf5e34f5d26d6bad846fbce67704414238f38f3d90f68d3196133f780264a92f`.
- **User-reported hardware result:** “this build loads fine, saves seem to work, settings are retained across power cycles.” This is direct owner hardware feedback. It confirms normal boot, ordinary save use, and persistent settings on this image; save-mode specifics and fault/power-loss injection were not reported.
- **Updated assessment:** The earlier startup hang was not reproduced on this candidate, and the settings transaction passed both host fault injection and normal hardware persistence. Keep the startup root cause unknown; do not claim it was diagnosed. F-036 ordinary write-failure preservation is host-injected and normal save operation is hardware-reported; FatFs rename interruption remains an untested recovery limitation. Do not call SD power-loss recovery hardware-verified.
- **Remaining review:** F-022 still lacks complete timing limits and verified IDs for all supported S71 parts; F-032 still lacks a revision-safe spare catalog sector. No code change to either is justified from the evidence currently in the repository. The candidate contains no F-022/F-032 changes.
- **Repository state:** The local branch was aligned to `origin/main` at `fc430da` after the AGENTS rename/update. Firmware and audit-log work remains uncommitted and unpushed; v8.3.0 release assets remain unchanged.
- **Next:** Finish an offline review for hardware-agnostic F-022/F-032 mitigations using repository maps and primary vendor specifications. If that confirms the existing evidence gap, record them as blocked on exact cartridge/flash-part data rather than adding guessed protocol changes. Preserve the user report and candidate hash in handoff.

## 2026-11-07 17:03 UTC — SD save/settings transactional replacement work

- **Objective:** Address the verified F-036 existing-save loss and F-011 settings truncation/write-error risks without changing NOR protocols or adding unmeasured UI/render work.
- **Implementation:** Added `source/file_transaction.h`, a shared staged writer for `/SYSTEM/SETTINGS.TXT` and single-basename files under `/SYSTEM/SAVER/`. It stages and closes the full payload before touching the old destination, checks write/close errors, journals the absolute path and whether a prior destination existed, renames the old file to a recoverable backup, promotes the stage, and runs recovery before settings reads, ordinary save loads, and manual FRAM save operations. Transaction work buffers are placed in EWRAM so the target doesn't consume additional scarce IWRAM.
- **F-036 regression:** Changed `Save_savefile` and `SavefileWrite` to use staged transactions. The host harness now sweeps every `disk_write` call in first-save creation, verifies failed existing-save replacement preserves the old LFN save byte-for-byte, covers full media, successful replacements, settings replacement, and recovery states.
- **FAT rename boundary:** Repository FatFs registers the destination entry before deleting the source; an interruption can leave duplicate directory entries that may reference the same cluster chain. Recovery therefore refuses to unlink or guess in the ambiguous duplicate-entry states, preserving all transaction files for manual recovery. This avoids automatic destruction but can block further save/settings access after power loss during the rename critical section. This residual limitation is explicit; the host test models the ambiguous state. No physical SD-card interruption test was available.
- **NOR triage:** Rechecked `Wait_Flash_Operation`, `Save_info`, `NOR_EraseAllPPB`, and `Save_info_if_changed` against the existing F-022 evidence. A finite timeout still cannot be justified across accepted/unknown S71 IDs or the unbounded datasheet erase preprogram phase; changing polling or adding time constants would be a hardware-specific guess. F-032 still has no verified spare 64 KiB S71 sector across supported revisions; the prior `0x7C0000` shadow proposal remains rejected. No NOR code changed.
- **Validation:** Forced production build passed: `omega-de-ds-style-multisystem-kernel.gba`, 2,014,248 bytes (82,904 bytes below 2 MiB). Focused `bash scripts/test-savefile-host.sh` passed, including injected write failures, byte-for-byte old-save preservation, settings persistence, and safe refusal on ambiguous FAT rename states. `scripts/rebuild-and-verify-audit.sh` completed successfully: all 31 host scripts, browser scenarios, JavaScript syntax, whitespace checks, and configured Cppcheck on four firmware files passed. No hardware test has been performed.
- **Candidate:** `files/candidate/8.3.0/ezkernelnew.bin`, 2,014,248 bytes, SHA-256 `bf5e34f5d26d6bad846fbce67704414238f38f3d90f68d3196133f780264a92f`. Experimental only; About version remains 8.3.0. Candidate README calls out the unresolved power-loss rename window and requests checks for startup, artwork/menu responsiveness, settings, GBA save export/load, and manual FRAM save.
- **Remaining:** F-011's write-error truncation is addressed in host evidence, but the earlier hardware startup/thumbnail stall is still unexplained and this new integrated image needs hardware testing before the finding can close. F-036's ordinary write-failure data loss is addressed; power loss during FatFs directory rename remains an explicit recovery limitation. F-022 and F-032 are not safely solvable from verified evidence in this workspace. Do not publish this candidate as a release.

## 2026-11-02 — Archived final parallel-audit patch 0018

- Added patch 0018 as `claude/patches/0018-Screen-artwork-rows-for-the-transparent-sentinel-two.patch` in the then-tracked Claude archive, completing the parallel audit's patch sequence; the archive was later retired after integration. Confirmed all 18 archived patches apply in order to base `83e350d`.
- Updated the archive README and Claude handoff/progress records. They distinguish the preserved submitted proposal from the adapted, shipped v8.1.0 implementation: the latter checks exact sentinel candidate pairs during the batched scan instead of rescanning transparent rows.
- Owner hardware testing of the integrated v8.1.0 build reports responsiveness about the same as the prior build, with a possible marginal improvement; the host differential/fuzz and target-build evidence is recorded above.
- Current archive: 344,979 bytes, SHA-256 `118d8e4875e6b7434bdb50bdda9c25b7fb54895cdc88418183c8e68c62a98e1c`. The pre-existing archive members outside the three updated archive records and the newly added patch were verified byte-identical. The duplicate standalone copy has now been removed; the archive retains the exact original patch (SHA-256 `d817ecaff96bf042323d5aaa26121764e9c6de62ce1034d39556cfe2feb3d95c`).

## 2026-11-02 — Published DS Style Merkin Mix 8.1.0

- Bumped the About-screen build label to `DS Style Merkin Mix 8.1.0`.
- Updated the cumulative release notes through v8.0.0, including the newly hardware-tested artwork row-scan optimization. The notes ask users to report responsiveness in the [GBAtemp DS Style thread](https://gbatemp.net/threads/ds-style-a-nintendo-ds-inspired-custom-kernel-for-ez-flash-omega-omega-de.680565/).
- Published stable [v8.1.0](https://github.com/voluptuary/ezfode-dssmm-kernel/releases/tag/v8.1.0) from commit `8bbd5545240fe3d2176f5e63f30a889e0c5d9238`, with annotated tag `v8.1.0`. Asset `files/candidate/8.1.0/ezkernelnew.bin` is 2,066,480 bytes, SHA-256 `a43002724fca4792f21865e2c61eb02e4184d14809efad915dfcd90a8fc93541`; the downloaded release asset was byte-identical. GitHub reports the release as non-draft, non-prerelease, and latest.
- The build, complete audit script, all 13 host suites, browser installer scenarios, JS syntax, whitespace, and targeted Cppcheck passed. Differential drawing tests matched the prior implementation; helper fuzz had zero mismatches. Owner hardware testing reports comparable performance with a possible marginal improvement; invite broader user feedback, not as a guarantee of measurable acceleration.

## 2026-11-02 — Transparent-artwork row-scan optimization candidate

- Reviewed patch 0018 (then preserved in the Claude archive, later retired after integration) against the current v8.0.0 source. The finding is valid: both row-drawing paths first compare pixels individually to detect transparency before deciding between DMA and masked copying. This exact scan is performed even for opaque artwork.
- Applied the optimization with a correctness adjustment: scan aligned pairs using 32-bit loads, screen batches for bit-15 candidates, and compare only candidate pairs exactly as they are found. This preserves the exact `0x8000` sentinel rule (including non-sentinel values with bit 15 set) while avoiding the patch's second full-row scan whenever transparency exists. Unaligned leading pixels and odd tails use 16-bit reads; nonpositive/null spans return safely. No state or call-site behavior was added.
- Added `scripts/test-launcher-artwork-draw-host.sh` and `tests/launcher-artwork-draw-host.c`, and wired the regression into `scripts/rebuild-and-verify-audit.sh`. The harness compares both drawing routines against reference `83e350d`, checks framebuffer hashes and DMA-copy counts over 120,000 scenarios, fuzzes the helper against an exact pixel scan over 766,800 cases, and uses alignment sanitization to catch unsafe wide loads.
- Validation passed: the differential test reports identical output and 2,650,289 DMA row copies; helper fuzz reports zero mismatches; all 13 host suites passed; the full audit build/browser/JS/whitespace/Cppcheck script passed. ARM disassembly confirms aligned word loads in the grouped scan.
- Hardware-test build: `files/candidate/8.0.0-transparent-draw-test/ezkernelnew.bin`, 2,066,480 bytes (30,672 bytes below the 2 MiB limit), SHA-256 `cbc4c13dca76560c6db2523a5ff2c24a2054d7e69d61a2a627cd7b0175651e92`. The owner subsequently tested the optimized build on hardware and reports performance about the same as the prior build, with a possible marginal improvement; no measured benchmark is claimed.

## 2026-11-01 17:33 UTC — Published DS Style Merkin Mix 8.0.0

- Published stable release [`v8.0.0`](https://github.com/voluptuary/ezfode-dssmm-kernel/releases/tag/v8.0.0) from commit `ed0f530a7e43d72e449ac00ddd6807ccb35e43e4`; its Git tag retains the established leading `v`, while the About screen displays `DS Style Merkin Mix 8.0.0`.
- Uploaded `ezkernelnew.bin` (2,066,312 bytes, SHA-256 `f7b258acd3914f816bc69e8aaa49c270562015b9737e0490989c414fe8980cf2`). The downloaded release asset matched the candidate byte-for-byte; GitHub reports the release as non-draft, non-prerelease, and latest.
- Production build and `scripts/rebuild-and-verify-audit.sh` passed, including the FAT-table regression, browser installer scenarios, JavaScript syntax, whitespace, and targeted Cppcheck. The About string was verified in the binary. Fragmented-card behavior has not been tested on physical hardware.
- Settings persistence no longer reproduces per the user's hardware report for v7.4.6b. Continue the audit; F-022, F-032, and F-036 remain open.

## 2026-10-16 00:47 UTC — Long-LFN save backup path defect

- **Objective:** Finish save compatibility review after widening save identity to the full LFN.
- **Verified finding, Medium:** `Backup_savefile` in `source/ezkernelnew.c` uses two `MAX_path_len` (256-byte) arrays for the absolute backup path `/SYSTEM/BACKUP/SAVER/<basename>`. The directory prefix through the final slash is 21 bytes. Its existing `snprintf` check returns for a 234-byte basename or longer, while `Process_savefile` now accepts save basenames through 255 bytes. With backup enabled, primary save loading still proceeds but this optional backup silently does not happen for long LFNs. This path was not found in the earlier check of primary save buffer lengths.
- **Reproduction by source bounds:** `strlen(prefix) == 21`; with basename length 234, the path length is 255 and trips `written >= sizeof(temp_filename)-1`. Maximum 255-byte basename plus prefix and backup digit/NUL needs 278 bytes, so `MAX_path_len+32` (288 bytes) is sufficient.
- **Planned fix/test:** Enlarge both `Backup_savefile` path arrays and use a small shared checked path-builder helper so host tests can cover the maximum legal basename plus backup suffix. Also create/open the resulting nested path on the host FatFs fixture. Then run host fixture, target `make`, one-config Cppcheck, and `git diff --check`.
- **Current memory state before this extra change:** final link uses `.sbss` 226,360 bytes, EWRAM heap margin about 19,392 bytes, IWRAM ends at `0x03007cd8` with 808 bytes to physical end. Backup buffer growth is local stack storage and does not add static EWRAM/IWRAM; maximum local growth is 64 bytes per two arrays (128 bytes total frame).
# 2026-10-16 02:45 UTC — User-authorized untested non-chip release preparation

- **Objective:** Commit and push the completed changes that are independent of NOR chip protocols, then publish the resulting build explicitly as untested.
- **Current state verified:** fork release `v7.4.3` is published at `voluptuary/ezfode-dssmm-kernel`; feature branch is cleanly pushed through `95e7989`, with F-022 edits still uncommitted. User-owned `files/` remains untracked and untouched.
- **Scope decision:** include only F-026 stack/heap relocation and F-009 LFN/save-path changes, already committed and pushed through `70f6040`. Exclude `e2a8d97` Timer1/S71 NOR execution change and all current NOR/metadata-flash source edits because flash interrupt safety remains open. Exclude the audit ledgers and `files/` from the firmware release asset.
- **Release metadata finding:** `source/launcher_version.h` at the selected source commit still says `v7.4.1`, although the current published fork release is v7.4.3. The isolated release branch needs a version bump and changelog entry before the build.
- **Plan:** prepare `v7.4.4-untested` from isolated commit `70f6040`, build the target image, label the GitHub release prerelease and hardware-untested, and verify the pushed commit/tag/release asset. This is not an audit-complete or hardware-tested release.
- **Commands/evidence:** `git status`, `git log`, `git show`, fork-scoped `gh release list/view`, Makefile/build workflow, and source version header inspected. No build, commit, push, tag, or release has occurred yet.
- **Build milestone:** created isolated worktree/branch `release/v7.4.4-untested` at `70f6040`, changed only `source/launcher_version.h` and the top of `CHANGELOG.md`, and ran `make` successfully. Output is `omega-kernel-release-v7.4.4-untested.gba`, 2,094,112 bytes, SHA-256 `00b8ec49270aee11c8b42474f617ff4a4adedb766ab4233dcd77675116f5414d`. Binary scan confirms the `v7.4.4` version text; `git diff --check` passes. This was build-only validation, with no hardware/runtime testing.
- **Commit/publication status:** release metadata remains uncommitted; branch and tag have not been pushed; no GitHub release exists yet. The original feature worktree remains untouched apart from the audit ledger checkpoint. No source/runtime tests were added or run.
- **At that checkpoint, planned next steps were:** commit the two release metadata files, package a byte-identical `ezkernelnew.bin`, verify its digest, push the branch/tag, publish a clearly marked prerelease, and verify remote state. The later 8.0.0 entry below records the completed stable release.

## 2026-12-08 — Built-in image viewer (plugin type 9)

Embedded the pogo.gba JPG/BMP/GIF/PNG viewer (`third_party/image`,
pinned `c257938`; 64,608-byte plugin, 50,280-byte LZ77 payload) like
Satoru/PocketNES: `.jpg/.jpeg/.png/.gif/.bmp` return type 9 in
`Check_file_type()` before the PLUG lookup, bootmode 3, `icon_IMG`
system icon extended to png/gif. Compact payload 2,116,136 bytes
(9,428 below the 2,125,564-byte stock-size seal). Evidence:
`make verify-ezfblue` PASS (incl. payload test and native-launch
`image-plugin` mGBA case), `make verify-all` PASS. Software evidence
only; lane remains hardware-untested. Detail: `docs/plugins/IMAGE.md`.

## 2026-12-08 — Interaction-background reclaim + built-in Atari 2600 (type 11)

Applied the DE interaction-only background compression (MENU/SET/START
blank+dark LZ77, boot SD backgrounds raw) to reclaim ROM space, and
embedded the pogo.gba A26 v0.3.14 player as built-in plugin type 11
for `.a26`. Materialization uses BIOS SWI 0x11 directly (legacy
`LZ77UnCompWram` here is the SWI 0x12 cart variant, wrong for EWRAM
destinations). Compact payload 1,819,664 bytes (305,900 below the
stock-size seal). Evidence: `make verify-ezfblue` PASS incl. payload
test and native-launch `a26-plugin` case. Software only, lane
hardware-untested. Detail: `docs/plugins/A26.md`.

## 2026-12-09 — .mb wrap-load cap fix (PCEAdvance pce.mb)

Same regression as DE: the mode-2 payload gate (261,624 bytes)
rejects wrap-designed FluBBa MB images such as the 310,044-byte
`pce.mb` ("File error" on stock 8.4.3). Blue's handoff copy loop
was already unbounded; raised the gate to 0x80000 (2x EWRAM) in
`kernel_boot_policy.h`. Evidence: `test-blue-boot.py` linked
handoff gains a 310,044-byte wrap case (mirror modelled),
native-launch `pce-plugin`/`pce-mb-plugin` cases pass, full
`make verify-ezfblue` PASS. Detail: `docs/plugins/MB-PLUGINS.md`.

## 2026-12-09 — Built-in PCEAdvance ROM (.gba)

Bundled payload is upstream `pce.gba` (47,836 bytes) as type
12 bootmode 3 (ROM entry), replacing the `.mb` wrap-load trial
that hung on DE hardware. Kernel (development image)
1,848,728 bytes. Full `make verify-ezfblue` PASS.
See `docs/plugins/PCEADVANCE.md`.

## 2026-12-09 — PCE payload swapped to scptch ROM

Same binary SuperFW bundles natively (47,964 bytes) replaces
the upstream `pce.gba` payload, per owner direction after the
`.mb` hardware hang. Kernel (development image) 1,848,824
bytes; full verifier PASS.

## 2026-12-10 — NOR poll placement audit fix (ezfair class)

`NORflash_OP.c NorPollStable` was emitted out-of-line in ROM and
called from the IWRAM writers after `SetRompage_MODE` remapped the
aperture — the same placement bug proven in ezfair. It is now
always-inline in its IWRAM callers with the bound raised to 16M
double-reads. The vendor writers' timeout exits also leaked
`REG_IME=0` (early return skipped the restore); they now issue the
chip reset `0xF0`, restore the page, and restore `REG_IME` before
returning. BLUE's frontend adapter already verifies every vendor
erase/program by readback, so timeouts surface as write failures
there. `Ezcard_OP.c NorPollStable` likewise pinned always-inline
(unbounded, as before). `nm` confirms no `NorPollStable` symbol and
writers in IWRAM. The boot harness (`build-boot-harness.py`,
previously ungated) is now gated in `verify-blue-port.sh` (capture
under `xvfb-run` + fragmented extraction). Evidence: full
`make verify-ezfblue` PASS (see commit). Software/emulator evidence
only; BLUE remains hardware-untested.

## 2026-12-10 — Port remaining DE fixes (audit)

DE→BLUE port audit found three applicable gaps, now ported:
AMRE save type `0x22→0x11` (DE `079fa92`); the three
`Launcher_InvalidateMaterializedBG()` call sites from DE `4bed69b`
(start preview cache, thumb-cache load, start last-thumb draw —
BLUE's `Launcher_LoadThumbnailAtPath` writes `pReadCache+0x10000`
inside the materialized BG, same clobber geometry; DE's ordering
asserts added to `test-interaction-background-host.sh`); and the
`.mb` asm fail-stop in `reset.s Blue_CopyPlugin` (DE parity:
size >0x80000, unaligned, or zero now hangs instead of
copy-wrapping through the EWRAM mirror; C-side gate already
existed). Full `make verify-ezfblue` PASS incl. the extended
interaction-background test. Software/emulator evidence only;
BLUE remains hardware-untested.

## 2026-12-10 — Roll updated pogo.gba PCEAdvance + PocketNES

Vendor tree updated on `dssmm` (see `third_party/pceadvance/UPSTREAM.md`,
`third_party/pocketnes/UPSTREAM.md`): PCEAdvance `pce.gba` `d02ee10d…`
(exit-sequence visoly fixes) and PocketNES `nes.gba` `6ee9fbdf…`
(9.99 rebuild-tree adoption, probe-disabled candidate). Lane
scripts: PCE pin sha; PocketNES now verifies + stages the vendored
release binary. Full `make verify-ezfblue` PASS incl. gated boot
harness and native plugin-launch fixtures for the updated payloads.
Software/emulator evidence only; BLUE remains hardware-untested.

## Info board row and theme logo follow-up

`43880c24`: `make verify-ezfblue` passed (`build/verify-ezfblue.log`). mGBA linked native scene 6 in Light and Dark: 3072 logo pixels matched the source BMP in BGR555, and all 308 outline pixels matched the theme color in each capture. The board row starts at y=96. Cartridge testing is pending.

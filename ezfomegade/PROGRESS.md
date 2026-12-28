# ezfomegade progress (compact)

Purpose: current working record, newest first. The full pre-compaction journal is
preserved verbatim at `docs/history/journal-pre-compaction-2026-11-26/PROGRESS.md`.

Keep new entries short: what changed, how it was verified, the exact source
commit/build, and the evidence file. Do not paste full logs or release bodies.

## 2026-12-27 — Themed Info page

- Info centers the uploaded EZ-FLASH logo above the kernel version, build,
  board variant, and project link. Build 2479 (`66f053d8`) passed the full
  verifier and both theme captures; see [validation](docs/info-page-validation.json).

## 2026-12-27 — Split Settings colors and move Info to the main menu

- Load style is directly below Interface. Info is above Help and shows
  the Git build count and centered project link. Help keeps its framed
  offline topics and About credits; the Online guides entry is gone.
- Top bar color and Accent color cycle independently, including Dark and
  Light. Old Colour/Color choices seed both when no overrides are saved.
  The fast top-bar repaint also handles the black/white glyph transition.

## 2026-12-27 — Shared carousel rows and faster Color changes

- Horizontal, Vertical, and the NOR grid share an exact ROM scanline pool;
  both clipped background and animation restoration use those same rows.
  Accent icons share indexed shapes with per-Color palettes.
- Settings redraw Color immediately and coalesce the SD write until idle,
  another edit, or exit. The Color oracle checks all 16 accent transitions,
  the wrap in both directions, and preservation of the top-bar glyphs.

## 2026-12-27 — Generate the List background from two repeating rows

- Replaced both full-screen built-in SD List textures with two aligned
  stripe rows per theme. Full drawing, row-cache fills and clipped art
  restores use the absolute screen row, with no new framebuffer or RAM
  cache. Production kernel is 1,788,600 bytes, down 151,688 bytes from
  the preceding Online Help build.
- The host oracle matches all 38,400 pixels per theme against the original
  assets. Linked mGBA scene 11 matches selection and scrolling against
  fresh redraws and independently checks exposed stripe colors through
  transparent rounded, bordered art in both themes. See
  `build/list-background-{0,1}.log` at the repository root.

## 2026-12-27 — Procedural Online Help

- Online Help reuses the NOR grid and draws a centered repository address
  in the procedural popup. Offline help topics stay available. Removed the
  18,524 linked bytes of Light/Dark Help backdrops.
- `test-help-background-host.sh` verifies the shared grid and popup calls and
  exact centered text. Native menu preview scene 6 uses the production
  Online Help renderer.
- `0aaf4af5` passed the full verifier in 196s and the linked scene 6
  capture. The kernel measured 1,940,288 bytes.

## 2026-12-27 — Procedural popup chrome

- Built-in dialogs now use the same two one-pixel black frames, one-pixel
  gap and alternating one-pixel stripes. Row and settings-area repairs use
  the same stripe phase. Removed both linked MENU backgrounds (8,760 asset
  bytes); retained source artwork and the optional custom theme path.
- `test-popup-chrome-host.sh` checks full Light/Dark panels, surrounding
  pixels, and the ROM-menu, NOR and Settings repair paths.
- Full `make verify-ezfomegade` passed in 190s (`build/verify-ezfomegade.log`
  at the repository root). The kernel shrank from 1,967,992 to 1,958,808
  bytes; the linked ELF has no built-in MENU symbols.
- On `504621d0`, linked mGBA NOR management, boot-menu movement, and format
  replay passed (`build-boot-harness/nor-pipeline/`). All checked inner and
  outer rules were intact and vacated rows returned to one-pixel stripes.

## 2026-12-27 — Reuse nested carousel artwork lookups

- On base `f239b847`, each uncached neighbor loaded before the first
  carousel frame, restarting FatFs path traversal and the mirrored artwork
  directory scan. Keep the open directory cursor and a bounded, progressively
  populated lookup index in the unused 2 KiB of the browser PSRAM tail.
  FatFs validates the full filename at the indexed record; the ordinary
  artwork search remains the fallback. The five-frame transition is unchanged.
- `test-carousel-lookup-scaling-host.sh` measured the next lookup near the end
  of a two-level, 240-image collection at 96 → 9 sector reads on FAT32 and
  124 → 6 on exFAT. It also checks reverse lookup, stale hints, and rebuilds.
  Linked mGBA 0.11.0 smoke replays entered two levels of FAT32 folders and
  moved through distinct artwork in both views
  (`build/audit-de-carousel-{linked,vertical}.log` at repository root).
- Full `make verify-ezfomegade` passed (198s, 47 host scripts;
  `build/verify-ezfomegade.log` at repository root). Kernel: 1,967,992 bytes;
  EWRAM heap: 7,024 bytes; IWRAM stack gap: 2,152 bytes. `make check-agent`
  passed. Software evidence; no cartridge timing measured.

## 2026-12-27 — Last Played NOR artwork and replay checks

- Reproduced on base `51cb4866`: Start → Last Played wrote `ATEST.GBA` with
  `AAA.GBA` artwork from SD index zero (6,144 mismatched pixels;
  `build/audit-de-last-played-before.log`). Both NOR write actions now use
  indexed artwork only from the SD browser, and Start uses the resolved path.
- The linked replay now runs the production catalog callback through the
  bridge's persistence seam, checks exact flash/hold/save counts, and exits
  mGBA even when no window was discovered. `make verify-ezfomegade` passed
  (192s, 47 host scripts) with mGBA 0.11.0. Both write paths had zero art
  mismatches, 11 erase/program calls each and two catalog saves each (boot
  initialization and title commit). Production kernel: 1,967,072 bytes.
  Evidence: `build/verify-ezfomegade.log` and
  `build-boot-harness/nor-pipeline/{write,last-played-write}/summary.json`.
- Optional delete, NOR and boot-menu walks, format confirmation, and format
  execution all passed (`build/audit-de-nor-optional.log`). Delete recorded
  16 block erases and one catalog save; format recorded one chip erase and
  one catalog save. Software evidence only.

## 2026-12-26 — Ordered EZ core and NOR replay budget

- DE now dispatches the same ordered 33-test core as OMEGA and BLUE. On dirty
  integrated worktree based on `90afc3f22e66`, all 47 host scripts pass in 108s
  and the full verifier passes in 136s (`build/verify-ezfomegade.log`). Default
  NOR boot replay is 28s; optional write+delete replay passes in 51s.
  Production erase/progress, format cancellation/confirmation/failure paths and
  shared artwork checks remain. Modified `source/draw.c` carries a file-start
  DSSMM attribution header. Software only.

## 2026-12-24 — Integrated verification and Xvfb harness hardening

- Hardened DE mGBA fixtures with serialized Xvfb startup and bounded window
  polling (`da1cafed`, `eee4ff11`). On clean integrated tree `e0541158`,
  all-lane `make verify-all` passes; DE verifier PASS (199s). Linked-kernel
  scene 12 and all six NOR scenarios pass; local package refreshed. Evidence:
  `docs/system-browser-lookup-2026-12-24.json` and
  `docs/game-boot-menu-2026-12-24.json`. Software only; no physical
  qualification.

## 2026-12-24 — Clean lane verification and integration

- At clean `ezfomegade` commit `a2387299`, `make verify-ezfomegade` passes
  (166s), all six linked-kernel NOR scenarios pass, and linked-kernel mGBA
  scene 12 plus focused lookup/popup/wrap host tests pass. Production
  `ezkernelnew.bin` is 1,966,992 bytes (SHA-256 `3dd6eeef`), packaged at
  `hardware-test/ezfomegade/game-boot-menu-2026-12-24/`. Evidence:
  `docs/system-browser-lookup-2026-12-24.json` and
  `docs/game-boot-menu-2026-12-24.json`. Software only; no physical
  qualification.

## 2026-12-24 — System browser file-row lookup scope

- `/SYSTEM` file rows now avoid unrelated favorite path scans and game-art
  lookup. Focused host test and linked-kernel mGBA scene 12 pass. The full
  verifier attempt was interrupted with a stranded Xvfb wrapper; no full
  verifier pass is claimed. Evidence:
  `docs/system-browser-lookup-2026-12-24.json`. Software only; no physical
  qualification.

## 2026-12-24 — Game boot menu panel

- Game boot menu now shares the NOR popup frame and striped row restore.
  Linked-kernel mGBA menu-walk and popup host test pass. Local test build and
  capture are at `hardware-test/ezfomegade/game-boot-menu-2026-12-24/`;
  evidence: `docs/game-boot-menu-2026-12-24.json`. Full lane verifier rerun
  remains outstanding after an Xvfb window-discovery failure. No hardware
  qualification.

## 2026-12-23 — NOR row restore and format frame continuity

- At HEAD `0dffd7d6` (dirty worktree), vacated NOR menu rows restore one-pixel
  theme stripes without repainting the frame. Five linked-kernel mGBA
  scenarios and `make verify-ezfomegade` pass (264s). Updated production
  image/eight captures are in the local package; evidence:
  `docs/nor-e2e-2026-12-23.json`. Software only; no physical qualification.

## 2026-12-23 — NOR panel frame and end-to-end captures

- At HEAD `0dffd7d6` (dirty worktree), the NOR panel uses two thin concentric
  rectangles, a one-pixel gap and one-pixel theme stripes. Real-kernel mGBA
  write/delete/format-confirm/format-go pipeline and
  `make verify-ezfomegade` pass (247s). Seven captures, four summaries and the
  1,966,920-byte `ezkernelnew.bin` are in the local test package. Evidence:
  `docs/nor-e2e-2026-12-23.json`. Software only; no hardware qualification.

## 2026-12-17 — Prepare refreshed v8.5.0 plugin build

- Commit `1560f2a1` updates the lane build pins/notes for upstream plugin
  refreshes; the current public asset is unchanged pending the authorized
  in-place replacement. `python3 scripts/agent-flow.py verify ezfomegade`
  passes (180s; `build/verify-ezfomegade.log`). Software only; no hardware
  qualification.

## 2026-12-16 — Reduce artwork-carousel repeat delay

- Commit `31fdadcc` scales the existing thumbnail-carousel repeat delay to
  one fifth; 1–3 frame values truncate to zero at frame granularity. Plain-list
  navigation is unchanged. Focused `test-launcher-navigation-host.sh` and full
  `make verify-ezfomegade` pass (162s; `build/verify-ezfomegade.log`). Software
  evidence only.

## 2026-12-16 — Keep repeat scaling at the carousel call sites

- Commit `2feb90b0` applies integer `/ 5` scaling only to the six thumbnail-
  carousel delay assignments; the plain-list delay is not scaled. The shared
  `test-thumbnail-repeat-delay-host.sh` checks all six call sites and frame
  rounding. Full `make verify-ezfomegade` passes in 90s; evidence:
  `build/verify-ezfomegade.log`. Software evidence only.
  Correction: the poll restoration must keep the original two-phase
  handshake (wait res!=0, then res!=1); the bounded rewrite had
  inverted the second phase to wait FOR ==1, dropping buffer
  control before the FPGA transfer finished -> SD GBA white screen.

## 2026-12-11 — Plugin roll: PCEAdvance v7.7.3, Image v1.0.3, Satoru v1.02, GBAmp3 built-in

- Root cause of the 8.5.0 EZ direct-load black video (Bloody Wolf,
  Bomberman '93; audio plays, menu enters, no frames rendered):
  8.4.3 DE had no built-in PCE payload (`.pce` used user-staged
  `/SYSTEM/PLUG` builds); 8.5.0 shipped the first built-in pogo
  PCEAdvance, which carried the VDC DMA burst source-offset bug
  and the chrsettle frame-skip (menu Restart forced the skipped
  render, masking both). Kernel-side launch paths (loader, ABI,
  bootmode 3, rompage 0x200, reset stub) are functionally
  unchanged 8.4.3 -> 8.5.0 apart from the additive third ABI
  string. Reproduced in stock mGBA: previous payload = 100%
  black frame on Bloody Wolf (USA); v7.7.3 = title screen.
- Rolled pogo.gba updates lane-wide: PCEAdvance binary v7.7.3
  (`a4aa5f4e…`, WAITCNT 0x40c0 in boot.s), Image viewer v1.0.3
  (picojpeg; 92,920 B), Satoru v1.02 (ezflash 172,684 B), and the
  S8GBA/NGPGBA `feed8c7` grit-dependency Makefile fix (serial
  builds unchanged). PocketNES/A26/GBAvid builds already match
  their releases; no change.
- New built-in GBAmp3 v1.0.0 MP3 player (type 15, `.mp3`,
  bootmode 3; oversize files launch plugin-only like GBAvid):
  vendored source `third_party/gbamp3` (container build is
  byte-identical to the upstream release), `build-gbamp3.sh`,
  `gbamp3_payload.s`, `test-gbamp3-payload.py`, native-launch
  `gbamp3-plugin` case + fixture extension list.
- Verification: `make verify-ezfomegade` PASS (all 8 payload
  tests exact-linked; native-launch matrix incl. gbamp3 PASS).
  Kernel 2,050,104 bytes, 47,048 below the 2 MiB limit. Plugin
  execution beyond the handoff is upstream-tested; WAITCNT and
  playback-on-hardware remain owner-retest items. Software
  evidence only; no hardware claim.

## 2026-12-09 — Boot SD-init error band

- `f_mount` failure now clears a white band before drawing the
  init-error/power-off lines; the packed splash (health-warning
  layout, identical across lanes) previously drew through the same
  band. Before: overlapping garbled text (boot-harness capture with
  `--sd-fault-mode 2 --sd-fault-param 200`). After: legible banded
  error. Mirrors the ezfair fix from the same day.
- `make verify-ezfomegade` PASS. Software evidence only; no hardware claim.

## 2026-12-09 — Built-in S8GBA + NGPGBA; Satoru pin refresh

- S8GBA (FluBBa, MIT) vendored from voluptuary/pogo.gba `sdt-opt`
  (`third_party/s8gba`, new) and embedded as plugin type 13 for
  `.sms/.gg/.sg/.sc/.col`; NGPGBA (vendored `third_party/ngpgba`)
  embedded as type 14 for `.ngp/.ngc`. Existing system icons reused
  (SMS/GG/SG/SC-3000/CV/NG). Bootmode range extended to types < 15.
- Satoru vendoring refreshed to pogo.gba `main` `4e24e7f` (upstream
  merge `0cf8c9b`): ezflash 172,424 B / supercard 172,124 B, both
  link RTCSUPPORT=0 without local guards now (upstream adopted two
  of the three guard sites; verified by builds).
- PCEAdvance binary verified byte-identical to the pinned vendored
  copy across pogo.gba main/sdt-opt (single blob in repo history);
  no change. PocketNES/A26/Image/GBAviad plugin sources likewise
  unchanged since pins (GBAviad encoder-only commit excluded).
- Verification: `test-native-launch-mgba.sh` extended with
  `s8gba-plugin`/`ngpgba-plugin` cases (PASS, bootmode-3 handoff);
  `test-s8gba-payload.py`/`test-ngpgba-payload.py` added (exact
  linked payloads, loader bounds); existing payload tests updated
  for the new symbols/bootmode range. Kernel 1,983,088 B
  (114,064 below the 2 MiB limit). `make verify-ezfomegade` PASS.
  Software evidence only; no hardware claim.

## 2026-12-09 — Adversarial audit fixes (cheat parser, folder sort, save-mode bound)

- showcht.c: Get_CHT_val now NUL-terminates the global value buffer after
  stripping the CR (both single-line and multi-line paths) and clears it
  per line, so stale tails from a previous longer value can no longer
  leak into key/value compares; dead Get_KEY_val guard widened to leave
  room for the terminator (MAX_KEY_LEN-1).
- Sort_folder: bubble sort replaced with the Shell sort already used by
  Sort_file (O(n^2) comparisons + 3 DMA copies per swap -> insertion with
  gap halving); ordering identical (filename, then altname).
- Check_saveMODE loop bound is now
  sizeof(saveMODE_table)/sizeof(SAVE_MODE_) instead of a hardcoded 3000
  (the FFFF terminator made it safe today; the bound would silently
  misclassify games past entry 3000 if the table grows).
- draw.c DEBUG_printf: vsprintf -> vsnprintf (no live callers; hardening).
- Audited clean (no change): thumbnail fixed-size loader, indexed-name
  copying, settings parser, NOR write-path copies (length-guarded), GBK
  glyph bounds in DrawHZText12. Space: kernel 1,857,912 B (239,240 below
  the 2 MiB limit); largest ROM consumers are the six 76.8 KiB background
  bitmaps and the CP936 conversion tables -- recompression judged too
  behavior-risky for this pass.
- Boot-harness normal capture + `make verify-ezfomegade` PASS. Software
  evidence only; no hardware claim.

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

## 2026-12-10 — 8.5.0 in-place correction: PCEAdvance v7.7.2, PocketNES bootmode, hardware polls

- Owner-reported on 8.5.0 hardware: GBA files load to a white screen
  (persistent across power cycles); after exiting PCEAdvance, a GBA
  launch was attempted through PCEAdvance. Embedded PCEAdvance was
  v7.5 (pogo.gba main pin) although the 8.5.0 notes claim v7.7.2;
  v7.7.2 fixes the in-game-menu exit crash and hardware timer reload
  bug whose RAM corruption fits both symptoms. Vendored binary
  replaced from the pogo.gba `pceadvance-v7.7.2` release asset
  (56,212 B, sha256 348c11e2...; zip sha verified), LICENSES added,
  build pin updated.
- PocketNES bootmode: eed1aeb dropped the type-8 `? 5` case when
  generalizing the ternary to types 9-14, so PocketNES booted via
  mode 3 (EWRAM clear) instead of mode 5 (preserve EWRAM), wiping
  kernel menu state before its exit-return resume. Restored.
- Send_FATbuffer and Save_info legacy polls: 69cafef bounded the
  hardware waits at 1M polls; on real hardware a bail leaves the
  FPGA FAT window unset (game boots into garbage/white) and can
  abort NOR erase/program mid-settings-write, persisting corrupt
  settings across power cycles. Restored unbounded 8.4.3 waits.
- Evidence: full `make verify-ezfomegade` passes incl. native-launch
  mGBA matrix (pocketnes-plugin now expects bootmode 5). Hardware
  retest pending owner; assets replaced in place at 8.5.0.

## 2026-12-08 — PogoShell full-path ABI + plugin refresh (pogo.gba 3afa421)

- `make_pogoshell_arguments` now appends the selected file's full
  path as a third string in the 96-byte ABI block (bounded), after
  the unchanged plugin/file short-name strings and table fields —
  the DE port of SuperFW PR #34. Older/external plugins stop at the
  second string and are unaffected; storage plugins (new GBAvid)
  open the passed path directly instead of scanning the card.
- Built-in Satoru/PocketNES refreshed from pogo.gba `3afa421`
  (third-audit SRAM chain bounds in both; sizes 167,988 / 179,824
  bytes). Lane build-script pins bumped accordingly.
- `make verify-ezfomegade` PASS. Software evidence only.

## 2026-12-08 — Adversarial audit residuals

- Bounded the legacy NOR toggle-bit polls in `Save_info`, both
  `Send_FATbuffer` waits, and the firmware-update SPI poll (bounded
  retries with safe abort instead of hangs on faulty hardware).
- `DrawHZText12Surface`: effective-length clamp now applies when
  `len==0` too (long strings previously drew past the right edge),
  GBK lead/trail ranges validated, glyph index bounded by
  `sizeof(acHZK12)`.
- `GBApatch`: `make_pat_name`/`make_mde_name` terminate bounded
  copies and reject short names; `Check_mde_file` rejects oversized
  `.mde` files instead of overflowing `pReadCache` and no longer
  treats short reads as found.
- Cppcheck clean apart from libgba DMA macro noise and dead
  feature-flag branches. `make verify-ezfomegade` PASS. Software
  evidence only; no hardware qualification implied.

## 2026-12-03 — Remove duplicate IWRAM placement test

- The verifier now relies on `run-host-test-suite.sh` to run
  `test-launcher-iwram-placement.sh` once, rather than invoking it a second
  time. The full `make verify-harnesses` pass covered DE and all other lanes;
  see the root harness manifest `build/harnesses/20261203T145450Z-60760/run.json`.

## 2026-12-01 — Built-in Satoru patch application

- Firmware builds now apply the Satoru patch in an isolated scratch Git tree. The previous nested build could silently skip the patch and cache the stock core. Incorporated the display startup and Palette back-out fixes from pogo.gba `bee3304`.
- DSSMM's controls test passed on the patched `ezode` core with `dmg-acid2.gb` and `cgb-acid2.gbc`; physical DE retest is pending.

## Latest checkpoint

8.4.2, stable/latest (`v8.4.2`, source `0667532b`) is published. Full local and hosted checks passed; downloaded assets match. Affected-card Recent-artwork and SD-launch confirmation is pending.

## Recent entries

## 2026-11-30 — Satoru text-menu polish

- Satoru's main menu again uses text rows; entries that open another menu end
  in `->`, the redundant first-level Palette entry is removed (Display keeps
  `Palette: <name>->`), and the version line is centered on the bottom row.
- Patched `ezode` payload: 135,572 bytes, SHA-256
  `4f28d2b94346e7b50774cb53434756b028c0f8b9e3a36241df41fbbfbca5d402`.
  `make verify-ezfomegade` passed with the exact decoded payload and both
  Acid2 loader cases. No physical cartridge test.
## 2026-11-29 — 8.4.2, stable/latest publication

- Tag/source: `v8.4.2` / `0667532be999f6d0f43a8e01380b679989d6b074`. `make verify-all` exited 0, this project reported PASS, and hosted run `46266218456` succeeded.
- All downloaded assets matched local bytes. Evidence: `docs/releases/v8.4.2-publication.json`.
- Affected-card Recent-artwork and SD-launch confirmation is pending.

## 2026-11-27 — Recent artwork path correction

DE source afb649f retains complete names beyond the old 99-byte index limit and
loads Start/Recent artwork using the resolved ROM directory. The project
verifier passed. An exFAT/mGBA card-model fixture showed a visible Recent name
with generic art before the correction and matching art afterward. See
`docs/recent-art-2026-11-27.json`. Owner hardware qualification remains open.

## 2026-11-23 — DE SD-launch regression investigation

Owner prioritizes this before SuperFW porting. Frankie8.2 referencecff4b2f
copies the record filename; DSSMM resolver rejects long alias-free names before
opening the launch menu. exFAT altname is empty by design. Actual DE native
mGBA reproduces before d701ee (directory only), FAT control d7ffaa. Corrected
optional aliases, canonical paths and bounded offset-based clipped-name lookup
pass all5 native cases and sanitized host paths. No driver/save/transfer/fragment
guards changed. Full DE verifier running next; no physical confirmation/release.
See SD-LAUNCH-AUDIT.md and sd-launch-validation.json. BLUE already has this
pure-path correction; OMEGA clipped-name audit and SuperFW gates follow.

Full DE verifier passed (43 host scripts, native five-case mGBA launch, production build, browser and memory checks). Removed duplicate native invocation; host-suite discovery retains it. Owner authorizes corrective release8.4.1; physical affected-card confirmation pending. OMEGA/BLUE audit/publication follows.

2026-11-24: v8.4.1 published at a948b936 after source45293394157 and all4 PR23 CI45293418303 passed; PR23 merged70f7230. Firmware and full folder-art.zip downloaded byte-identically; canonical notes match, GitHub latest explicitly verifiedv8.4.1. SD regression software-reproduced/fixed; affected physical-card confirmation pending. Publication JSON retained. Synchronize via dssmm; no other driver changed.

2026-11-24: Added real carousel-motion input and optional original title/box
artwork to native preview for owner-requested README GIFs. All9 native mGBA
scenes pass, production code unchanged. L/R scene navigation remains; no game/
flash launch path. Root capture tool/media remain universal on dssmm.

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
system icon extended to png/gif. Kernel 2,095,408 bytes (1,744 below
the 2 MiB limit). Evidence: `make verify-ezfomegade` PASS (incl.
`tests/test-image-payload.py` exact-payload/bounds checks and the
native-launch `image-plugin` mGBA case), vendored decoder host tests
160/160, `make verify-all` PASS. Software evidence only; no physical
cartridge qualification. Detail: `docs/plugins/IMAGE.md`.

## 2026-12-08 — Interaction-background compression + built-in GBAvid (type 10)

Reclaimed ROM space by LZ77-compressing the user-initiated MENU popup,
Settings (SET) and Start (START) backgrounds (blank+dark: 381,120 raw
bytes to 45,684 packed; generator/checker
`scripts/generate-interaction-backgrounds.py`, raw grit headers remain
canonical, round-trip exact). They materialize into `pReadCache` like
HELP, unified under a kind/generation scheme invalidated by chunk
reads, thumbnail scratch loads, thumb-cache resets, list-row fill,
shared audio buffer and save-table staging; boot-path SD backgrounds
stay raw. With the freed space, GBAvid (`third_party/gbavid`, pinned
`5d371d9`; 35,184-byte plugin) is now built in as plugin type 10 for
`.agv` (oversize files launch plugin-only and stream by full path,
SuperFW parity; built-in preempts PLUG lookup on this lane). Kernel
1,789,840 bytes (307,312 below the 2 MiB limit). Evidence:
`make verify-ezfomegade` PASS incl. `tests/test-gbavid-payload.py`,
native-launch `gbavid-plugin` mGBA case and the interaction-background
round-trip checker; menu-preview scene captures pass on materialized
backgrounds. Software evidence only. Detail: `docs/plugins/GBAVID.md`.

## 2026-12-08 — Built-in Atari 2600 (plugin type 11)

Embedded the pogo.gba A26 v0.3.14 player (`third_party/a26`, pinned
`d0bbdaf`; 57,376-byte plugin) as built-in plugin type 11 for `.a26`,
matching SuperFW's bundled `A260`; `icon_a26` already existed. Kernel
1,828,752 bytes (268,400 below the 2 MiB limit). Evidence:
`make verify-ezfomegade` PASS incl. `tests/test-a26-payload.py` and
native-launch `a26-plugin` mGBA case. Software evidence only.
Detail: `docs/plugins/A26.md`.

## 2026-12-09 — .mb wrap-load regression fix (PCEAdvance pce.mb)

Owner-reported: stock 8.4.3 DE rejects the 310,044-byte `pce.mb`
with "File error" while the same game launches on SuperFW-Chis.
Root cause: the Nov-11 hardening's 261,624-byte mode-2 gate
(`KernelPluginPayloadValid` + `DE_BootHandoff` bound) rejects
FluBBa MB images, which are wrap-loaded through the EWRAM mirror
by design and were copied unchecked pre-hardening. Raised the
mode-2 cap to 0x80000 (2x EWRAM) in `kernel_boot_policy.h` and
the handoff compare; `.mbz` keeps its decompressed bound.
Evidence: linked-handoff Unicorn test gains a 310,044-byte wrap
case (mirror modelled, entry landing verified); native-launch
fixture gains `pce-plugin`/`pce-mb-plugin` cases; full
`make verify-ezfomegade` PASS. Detail: `docs/plugins/MB-PLUGINS.md`.

## 2026-12-09 — Built-in PCEAdvance ROM (.gba) + start-screen bg fix (Build 1517)

The upstream `pce.mb` RAM image (tried as type 12 bootmode 2)
white-screened and hung on hardware: it is a segmented
cart-running image whose entry code does not survive the
linear wrap-copy. Bundled payload is now upstream `pce.gba`
(47,836 bytes) as type 12 bootmode 3 (ROM entry; boot.s
self-copies RO/RW). Kernel 1,857,800 bytes.

Also fixed owner-reported start-screen corruption at the
bottom settings icon / button corners (returns when the cursor
leaves an element): start/preview thumbnail loads write
`pReadCache + 0x10000`, inside the materialized START
background, without bumping its generation, so the next start
draw copied the thumbnail tail into the background's bottom
rows. `Launcher_DrawStartLastThumb`,
`Launcher_StartPreviewEnsureCached` and
`Launcher_LoadThumbCacheForIndex` now invalidate after
consuming the thumb; ordering asserted by
`test-interaction-background-host.sh`. Harness scenes were
pixel-identical pre/post PCE (single-draw capture cannot show
the re-entry clobber). Full `make verify-ezfomegade` PASS.
Hardware-test build: `hardware-test/ezfomegade/build1517/`.

## 2026-12-09 — PCE payload swapped to scptch ROM (Build 1518)

Owner direction: bundle the exact PCEAdvance ROM SuperFW
ships natively (WAITCNT-patched scptch, 47,964 bytes, vendored
in `third_party/pceadvance`) on every lane except parked AIR,
replacing the upstream `pce.gba` payload (not hardware-tested
on DE). Kernel 1,857,896 bytes; full verifier PASS. Owner
confirmed the 1517 start-screen fix on hardware. Delivery:
`hardware-test/ezfomegade/build1518/ezkernelnew.bin`.

## 2026-12-09 — PCE payload back to upstream pce.gba (Build 1519)

The scptch ROM (Build 1518) loads on DE but its Exit never
returns to the kernel (owner-reported): scptch's exit helper
writes SuperCard FPGA page registers, so its SoftReset
re-enters the plugin. Upstream `pce.gba`'s exit helper writes
the EZ-FLASH page registers before SoftReset (verified by
disassembly), so EZ lanes bundle upstream `pce.gba` again;
SuperFW keeps scptch natively (its loader patches the exit
hook). Bytes are identical to the 1517 delivery; folder is
build1519 per the independent-increment rule.

## 2026-12-10 — Gate boot harness (repo-wide harness audit)

No kernel source changes: the DE NOR poll path already uses the
IWRAM-resident `Wait_Flash_Operation` with error returns, unlike
the extracted ROM-resident helper found in ezfair/ezfomega/ezfblue
(fixed on those lanes). The boot harness
(`scripts/build-boot-harness.py`: host bootloader extraction +
cart-boundary bridge in mGBA with memory canaries) was previously
ungated; it is now run by `verify-ezfomegade.sh` (capture under
`xvfb-run` plus a fragmented-extraction run) so future kernel work
is checked against the closest available harness by default.
Evidence: full `make verify-ezfomegade` PASS (see commit).
Software/emulator evidence only.

## 2026-12-10 — Roll updated pogo.gba PCEAdvance + PocketNES

Vendor tree updated on `dssmm` (see `third_party/pceadvance/UPSTREAM.md`
and `third_party/pocketnes/UPSTREAM.md`): PCEAdvance `pce.gba`
`d02ee10d…` (exit-sequence visoly fixes incl. the `get_word` RLE
decrement and `init_flashcart` lr save/restore; owner
hardware-confirmed upstream, exit verified in EZ harness) and
PocketNES `nes.gba` `6ee9fbdf…` (9.99 rebuild-tree adoption,
probe-disabled candidate). Lane scripts updated: PCE pin sha;
PocketNES now verifies + stages the vendored release binary
(offline source rebuild drifts with this container's devkitARM).
Full `make verify-ezfomegade` PASS incl. payload tests and gated
boot harness. Kernel sha256 `e650d9bb…`. Software/emulator
evidence only; DE hardware retest of PCE exit still requested.

## 2026-12-13 — Live-capture launch fixture; menus GIF redone as one session

Added the live menu-flow fixture and recorder described in HANDOFF
(2026-12-13) and replaced docs/media/ezflash-menus.gif with a single live
30 fps capture through the real kernel main loop. Software/emulator
evidence only.

## Info board row and theme logo follow-up

`43880c24`: `make verify-ezfomegade` passed (`build/verify-ezfomegade.log`). mGBA linked native scene 6 in Light and Dark: 3072 logo pixels matched the source BMP in BGR555, and all 308 outline pixels matched the theme color in each capture. The board row starts at y=96. Cartridge testing is pending.

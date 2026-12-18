# PCEAdvance DSSMM plugin (original-compiler build)

This plugin is FluBBa's PCEAdvance v7.5 (upstream commit `2403e5f`,
imported by history-preserving subtree merge — see
`THIRD_PARTY_NOTICES.md`) built **verbatim from the pristine
upstream sources with the original ARM SDT 2.51 compiler**, under
Wine. The emulator sources in `src/` are unmodified upstream SDT
form (the only edits are the small, separately documented fixes
listed under Known issues, applied directly to the SDT sources).

## Why the restart (2026-12-09)

The earlier devkitPro path (SDT→GAS conversion with
`tools/sdt2gas.py`, gbavid-derived startup, custom IWRAM layout)
was extensively optimized and verified in the mGBA harness —
guest behavior matched the SuperFW-embedded upstream binary
byte-for-byte in VRAM dumps — but **every converted build
black-screen freezes on GB Micro + SuperChis hardware**
(milestones 001–013), while FluBBa's SDT-built binaries (EZ4 zip
and the SuperFW-embedded `pceadvance-v7.5-scptch.gba.bin`) run
there. The conversion/adaptation layer is therefore treated as
defective for hardware use and abandoned; the previous work
remains in git history (`84a1495` and earlier). This build
restores the upstream build exactly: original compiler, original
`boot.s` copy-to-IWRAM boot, original `C_entry` Pogoshell scan
(the DSSMM kernel synthesizes the legacy table — that is how the
embedded upstream binary finds ROMs on the same hardware).

**Hardware confirmation (owner, GB Micro + SuperChis, 2026-12-09):**
the verbatim build 021 (`current/pceadvance/pce-021-sdt.gba`,
sha256 `51588325…`) loads the smoke ROM (menu hotkeys and exit to
SuperFW work) and **Bonk's Adventure loads and is playable**.
(Smoke guest inputs were unresponsive on 021 and on the SuperFW
binary alike: root-caused 2026-12-09 to a multitap pad-select bug
in the smoke ROM itself — its poll never reset the pad counter,
so it read empty pads 2–5 forever. Fixed in `test-rom/smoke.asm`
by inserting the write-`$01`-then-`$03` select reset at the start
of `readjoy`; ROM rebuilt, sha256 `3cc893ac…`. Harness-verified on
022: Right→scrollx, Down→scrolly, Button I→bg cycle, idle joy
`$00`; hardware retest pending with 022.) The SDT build path is therefore proven on hardware;
the GAS-conversion defect remains isolated to the conversion/
adaptation layer (see git history milestones 001–020).

### devkitPro conversion divergence — root-cause investigation (2026-12-09)

Binary comparison SDT 021 vs GAS 020/013 (entry, header, startup)
plus harness counters narrowed the hardware-only freeze:

- Eliminated: header/checksum (both correct), `__libc_init_array`
  (empty range in GAS), WAITCNT value (ablation 020 still froze;
  kernel leaves 0x4000 in both), startup timer/VRAM clears
  (ablations 019/020 still froze), ROM-window scalar stores
  (identical dropped count in harness for GAS and SDT builds;
  SDT's identical RTC-probe store at `0x080000C8` is
  hardware-proven safe by 021).
- **Prime suspect found: squeezed IRQ stack reserve.** The custom
  `gba_pce.ld` set `__sp_irq=0x03007FF8` / `__sp_usr=0x03007FB8` —
  only **64 bytes** between user-stack top and IRQ-stack top,
  versus stock devkitARM `gba_cart.ld` (`__sp_irq=0x03007FA0`,
  `__sp_usr=0x03007F00`, 160-byte reserve) used by the
  hardware-proven gbavid/a26 plugins. Real BIOS IRQ entry plus
  the handler pushes registers on the IRQ stack; exceeding 64 B
  overwrites live user-stack frames at the top of the user stack
  (outermost return addresses), producing a wild return/freeze
  under IRQ load (timers/VBlank during loadcart). mGBA's HLE BIOS
  stack usage is smaller/different, consistent with the GAS
  builds passing every harness test. The squeezed layout was
  present from the first adaptation commit (`ac978cb`), matching
  freezing from milestone 001/002 onward. SDT uses a single
  `0x03007F00` stack with ~4 KiB below it (PCE_RAM ends
  `0x3006E00`), so it cannot collide this way.
- Discriminator built: GAS tree at `7274213` rebuilt in
  `work/gas-rebuild/` with **only** the stack tops restored to
  stock (`__sp_irq=0x03007FA0`, `__sp_usr=0x03007F00`), staged as
  `current/pceadvance/pce-023-gas-stackfix.gba` (sha256
  `b7cc3200…`): harness smoke loads with VRAM byte-identical to
  the SuperFW binary, irqtest reaches phase `$66`. **Owner
  hardware test: 023 also boots to black screen (2026-12-09) —
  the IRQ-reserve squeeze is eliminated as the sole cause.**
  Note 023's base tree also contains the IRQ/timer fixes below,
  shared with 022, which itself boots black on hardware (021
  verbatim works). Single-fix ablations were staged
  (`pce-024-sdt-cronly.gba` `98832efd…`, `pce-025-sdt-timeronly.gba`
  `e41d1eb3…`); the culprit was then identified from the
  Mednafen HuC6270 reference — the CR gates in 022/024 (and in
  023's GAS base) use EX bits 5/4 instead of the real VSYNC/RCR
  enables bit3/bit2, which blacks Bonk. See Known issues for the
  reverted fix set and build 026. GAS cause remains open: 023
  black is now explained by its CR gates alone, so the stack
  change was never isolated on hardware.
- **devkitPro revival (027, staged):** branch `gas-revival`
  carries the GAS tree (`7274213`) with CR gates reverted to
  upstream logic, timer auto-clear removed, TIMER_W1 reload
  kept, and stock devkitARM stack tops
  (`__sp_irq=0x3007FA0`/`__sp_usr=0x3007F00`). Candidate
  `current/pceadvance/pce-027-gas-revival.gba` (`b214c9bc…`)
  is harness-identical to the SDT builds (smoke VRAM = SuperFW
  binary, corrected irqtest `$66`, fixed-smoke joypad scrolls;
  measured user-stack depth 172 B of the 256 B between PCE_RAM
  end `0x3007E00` and `__sp_usr`). **Owner results: 027 black on
  Bonk; 028 (027 + SDT IRQ transplant: IRQ-unmasked mode, no IME
  masking, SWI helpers) shows a white screen.** The piled-on GAS
  tree is therefore not promotable; see clean conversion below.
  Until then main keeps the SDT canonical tree (026 proven).
- **Clean conversion of 026 (029, staged):** per owner direction,
  branch `gas-clean` (`5d1afe7`) re-converts the proven 026 SDT
  sources with the mechanical converter and only
  conversion-necessary fixes (GAS IWRAM image exceeds upstream
  PCE_RAM, so the ac978cb layout-fit moves; RAM-state moves for
  vdcRegPtr/joypad/oldtilerow-class vars; scrollbuff sentinel +
  hard-bound scan; converter uncommenting of `; bl newX` in
  `newframe` re-commented — that bug wedges the first frame via
  lr clobber; stock stacks; System mode IRQ-unmasked `0x9F` so
  BIOS IntrWait matches the SDT/kernel environment). Upstream
  logic otherwise verbatim (SWI helpers, scan load path, no IME
  masking, no DMA3, no optimizations). Candidate
  `current/pceadvance/pce-029-gas-clean.gba` (`3c1eff0e…`):
  harness smoke loads (VRAM diff 393 vs SuperFW — chrshift-class
  rendering fidelity still open), corrected irqtest `$66`,
  joypad OK. **Owner results: 029 white-screen freeze; 030
  black again.** **Per owner direction (2026-12-09) the script
  conversion is abandoned; branch `gas-manual` hand-converted
  the 026 sources line by line** (headers/map offsets/macros
  hand-written; memory/arcadecard/io/sound/cart/cdrom
  hand-written; vdc/h6280 hand-audited line-by-line against
  pristine SDT with upstream SWI helpers and CR gates).
  Key manual-conversion findings: converter uncommented
  `; bl newX` in newframe (lr-clobber wedge); missing
  `.type %function` on C-called asm exports breaks Thumb→ARM
  veneers (fade-loop white freeze in the manual tree, fixed);
  PCE_RAM layout fit to 0x3005E00 + PCE_PALETTE to EWRAM.
  Candidate `current/pceadvance/pce-031-manual.gba`
  (`961ec0db…`): harness smoke loads (VRAM diff 866 vs SuperFW —
  rendering fidelity still open), corrected irqtest `$66`,
  joypad OK. **Pending owner hardware test (smoke, then Bonk);
  promote `gas-manual` only if it loads.** Neither earlier GAS
  branch is promoted; main keeps the SDT canonical tree (026
  proven).

## Build

> **Build hygiene (2026-12-09, SDT audit 043):** `make` now tracks
> header deps (`src/*.h`) for all objects. Before this fix,
> candidates 039-042 were incremental stale-object mixes:
> `equates.h` changes (CD buffer relocation in 039) did not
> rebuild untouched objects, e.g. `cdrom.o` still referenced the
> pre-039 CD_PCM_RAM address while `cart.o` used the new one.
> Clean rebuilds (`rm src/*.o`) are the trustworthy baseline;
> 026 also reproduces bit-identical from clean objects, 043 is
> the first clean-built post-menu candidate (`8fa62106…`,
> behaviorally identical gates to 042).


Requires ARM SDT 2.51 under Wine. The toolchain zip is vendored in
this repository (`vendor/offline/toolchain/ARM_SDT_251_win32.zip`,
archive.org item `arm-sdt-2-51`, sha256 `88cf5797…`) and extracted
to gitignored `work/sdt-dl/` by the normal offline setup — no
download needed:

```sh
python3 scripts/setup-offline-workspace.py   # extracts SDT to work/sdt-dl/
make -C pceadvance -j1
```

Host prerequisite: `wine` with wine32:i386 on Ubuntu (the SDT
executables are 32-bit; wine64 alone cannot run them — see
`WORKSPACE.md` → Fresh fork quickstart). Setup also copies
`MFC42.DLL`/`MSVCRT.DLL` from the archive root into `Bin/` (as the
SDT installer does; a bare unzip leaves `armasm.exe` unable to load
`armasm.dll`). To use a different SDT install instead, extract the
archive.org zip manually into `work/sdt-dl/` and copy those DLLs
into `ARM251/Bin/`.

`make -C pceadvance` runs `armasm`/`armcc`/`armlink` from
`work/sdt-dl/ARM_SDT_251/ARM251/Bin` via Wine (prefix
`work/sdt/wineprefix`). Options replicate `src/pceadvance.apj`:
asm `-APCS 3/interwork -CPU ARM7TDMI -ARCH 4T -PreDefine 'BUILD
SETS "GBA"'`, C `-Ospace -apcs 3/interwork`, link
`-ro-base 0x02000000 -rw-base 0x03000000 -first boot.o(rom_code)
-bin` (+ embedded lib path). The header (title `PCEAdvance`,
gamecode `PCEA`, checksum `0x6e`) is in `boot.s`; no `gbafix`
step is applied. Override `SDT_DIR`/`WINE`/`WINEPREFIX` for other
installs. (The toolchain zip is vendored under `vendor/offline/`
for offline reproducibility — see `vendor/offline/README.md` and
`THIRD_PARTY_NOTICES.md`; extracted trees stay in gitignored
`work/`.)

Layout: RO is linked at EWRAM `0x02000000` and RW at IWRAM
`0x03000000`; `boot.s` copies RO→EWRAM and RW→IWRAM at startup
and continues execution from the copies (cart-running path), so
branches stay in range and hot code runs from RAM, as upstream
designed.

## Test ROMs

- `test-roms/pce-smoke.pce` — GPL smoke ROM (`test-rom/smoke.asm` +
  `make_smoke.py`, pceas; `test-roms/PCE-SMOKE-LICENSE.txt`).
- `test-roms/pce-bench.pce` — GPL CPU/VDC-DMA benchmark
  (`test-rom/bench.asm` + `make_bench.py`).
- `test-roms/pce-irqtest.pce` — GPL interrupt/status delivery test
  (`test-rom/irqtest.asm` + `make_irqtest.py`); phases recorded in
  RAM `$2010-$201C`, read via harness IWRAM dumps.
- `test-roms/pce-dmatest.pce` — GPL VDC DMA decrement test
  (`test-rom/dmatest.asm` + `make_dmatest.py`).
- `test-roms/pce-soundtest-beep.pce` — MIT sound test from
  pce-devel/PCE_Soundtest (`test-roms/PCE_SOUNDTEST-LICENSE.txt`).

Harness check (SuperCard/Chis model):

```sh
PLUGIN_GBA=pceadvance/pceadvance.gba PLUGIN_ROM=test-roms/pce-smoke.pce \
  PLUGIN_NAME=pce TEST_FRAMES=6000 TEST_OUT=work/pce-test/run \
  bash scripts/test-plugin.sh
```

## Known issues

- **VDC CR/status bits: upstream was correct; an earlier "fix"
  based on a wrong spec broke Bonk (reverted).** Authoritative
  reference (Mednafen Beetle-PCE HuC6270 core, fetched
  2026-12-09): CR bit7=BG enable, bit6=sprite enable (burst
  mode = neither set), bits5–4=EX external sync, **bit3=VSYNC
  IRQ enable, bit2=RCR IRQ enable**, bit1=sprite-overflow IRQ,
  bit0=sprite0 IRQ; status: `0x01` sprite0, `0x02` overflow,
  `0x04` RCR, `0x08` SAT-DMA complete, `0x10` VRAM-DMA complete,
  `0x20` VSYNC. Upstream `VDC_Check`/`VBL_Check` (bit3 gate,
  status `0x20`) and `irq_scanlinehook` (bit2 gate, status
  `0x04`) match this exactly. Builds 022/024 gated on bits5/4
  (EX bits) from a faulty spec recollection and boot black with
  Bonk on hardware while passing harness tests whose guest ROM
  (`pce-irqtest.pce`) encoded the same wrong spec — circular
  validation. All CR changes reverted to verbatim upstream;
  irqtest rewritten to the real spec (CR `$88`/`$8C`, raster
  status `$04`) plus a proper `$1403` timer ack. Discrimination
  (harness): corrected irqtest reaches phase `$66` on verbatim
  021 and on 026, stuck at `$11` on 022.
- **Timer pending auto-clear removed (also wrong).** Upstream
  protocol is guest-acked: VDC pending clears on status-port
  read (`_VDC0R`), timer pending on `$1403` write (`_IRQ3W`);
  guests identify the IRQ1 source from pending bits, so
  clearing timer pending at delivery in `irq6280` (022/025)
  could misroute handlers. Removed; irqtest handler now acks
  `$1403` like real games (021 then also reaches `$66` — the
  earlier "timer storm" was the test guest not acking).
- **Timer reload (kept, sole remaining source delta vs 021):**
  `TIMER_W1` tested `r1,#0` (always zero, counter never
  reloaded on enable); Mednafen `TimerWrite` reloads on the
  0→1 enable edge (`timer_value = timer_load`), confirming a
  real upstream bug. Fix: `tst r0,#1` after the bic (rising-edge
  bits), marked in `src/io.s`. Build 026
  (`current/pceadvance/pce-026-sdt-timerreload.gba`, sha256
  `bf719fc6…`) differs from hardware-proven 021 only by this
  fix (plus top-of-file comments); harness smoke VRAM
  byte-identical to the SuperFW binary, irqtest `$66`.
  **Owner-verified on GB Micro + SuperChis: 026 loads Bonk
  (2026-12-09).** This SDT tree is the hardware-proven canonical
  build.
- **Beep ROM corruption (unisolated):** with soundmode OFF the
  beep ROM corrupts globals0 in a regular pattern (alternating
  `&vdcRegPtrL` pointers and descending MAWR-encoded fields,
  onset within ~35 guest frames); with soundmode DS its frame
  counter ran sane and WAV capture was non-silent on the GAS
  build. Whether the verbatim SDT build shows the same is
  untested on hardware.
- **Rendering:** smoke text shows upstream scaled-mode glyph
  artifacts (scroll-dependent substitutions, speckles absent in
  the SDT/SuperFW binary's harness output, present in the GAS
  build's — that divergence was the chrshift row mapping, fixed
  there by enabling the self-modify store; in this build the
  store lands naturally since code runs from RAM copies).
  Hardware load/gameplay on GB Micro + SuperChis is owner-
  confirmed for 021 and 026 (see above; Bonk black on 022/023 —
  both carry the wrong CR gates).
- **WAITCNT overwrite removed (2026-12-11, owner report: Bloody
  Wolf and several other games fail on this plugin but play on
  the SuperFW built-in emulator):** `boot.s` forced
  `WAITCNT=0x0014` at startup. SuperFW's embedded scptch build
  carries a documented manual WAITCNT patch that NOPs exactly
  that store, leaving the kernel's `0x4000` in place; PocketNES'
  `waitcnt.s` probe documents the same SuperCard-SDRAM misread
  hazard (SuperFW only patches WAITCNT writes of database
  games, not plugins). The store is now a nop in `src/boot.s`,
  mirroring scptch byte-for-byte at that spot. mGBA ignores
  WAITCNT timing effects, so harness boots are unchanged apart
  from capture phase; hardware retest of the failing games is
  the confirmation (candidate `pce-269fd365`).
- **First-load emuflags aligned with restart (2026-12-11, owner
  report: Bloody Wolf does not load directly but loads after
  menu Restart):** the Pogoshell first-load path passed
  `g_emuflags & 0x304` (USCOUNTRY from the filename check),
  while the rommenu/restart path passes
  `romflags | (g_emuflags & 0x300)` — romflags read zero from
  the synthesized header tail, so restart loads always ran
  with USCOUNTRY clear (joycode JP stub). First load now uses
  the same `& 0x300` mask, making direct load identical to
  the restart load the owner verified working. (The US
  joycode stub is an address-as-instruction trick in `io.s`
  whose immediate depends on layout; the JP stub is the
  owner-proven path.) Hardware retest pending
  (candidate `pce-18585d44`).
- **chrsettle frame-skip disabled (2026-12-11, owner report:
  Bloody Wolf loads with audio but black video on first load;
  menu Restart shows video):** the SDT 038 optimization skipped
  `chrfinish` rendering after 3 frames without a covered VRAM/
  scroll write resetting `chrsettle`. Tiles uploaded during
  guest init via write paths that do not reset it (e.g.
  MemWid/CR writes) never rendered on first load, while
  Restart masked it by forcing a chrfinish via menu restore.
  The skip is removed (always render, as upstream; measured
  cost ~0.4% on smoke gates). Hardware retest pending
  (candidate `pce-54cb791c`, includes the WAITCNT and emuflags
  fixes).
- **Auto-reset after first load (2026-12-11, owner request:
  Bloody Wolf still loads with audio but black video on
  direct load, while menu Restart shows video):** the
  Pogoshell first-load path now triggers the normal menu
  Restart sequence exactly once after the initial `loadcart`
  (`restart()` -> `pce_menu_restore()` + stack reset +
  `rommenu()` again, guarded by a one-shot static so the
  re-entry does not loop). This replicates the owner-verified
  manual Restart state (forced chrfinish/sprite reload,
  restored DISPCNT buffers) on every direct launch.
  Candidate `pce-50562219` (includes WAITCNT, emuflags and
  chrsettle fixes); hardware retest pending.
- **VDC DMA burst source-offset bug (2026-12-11, root cause of
  the Bloody Wolf black-video reports):** in `DMALen_H_W`'s
  unrolled inc->inc burst path, the source pointer conversion
  used `lsr#16` on the `src<<17` representation and then
  shifted left again, doubling the source offset — every
  burst DMA copied from 2x the intended VRAM source (and the
  tail conversion corrupted `dmasource` persistently). Fixed
  to `lsr#17` (word address, then `<<1` for the byte pointer),
  matching the destination conversion's arithmetic. The
  one-shot auto-reset above is removed as redundant now that
  the root cause is fixed (direct load is again a single
  loadcart). Candidate `pce-424b8b25` (includes WAITCNT,
  emuflags and chrsettle fixes); hardware retest of direct
  Bloody Wolf load pending.
- **Paldirty gate + emuflags root causes (2026-12-11, owner report:
  Bloody Wolf/Bomberman black screen with sound on direct load,
  fixed by menu Restart; bisected with the actual ROMs on SC +
  EZ-Flash Omega DE harnesses):** two independent breaks.
  (1) The SDT 037 `paldirty` optimization gate in `endframe`
  never fired in practice: guest palette writes fill
  `PCE_PALETTE` (byte-identical to the pre-037 build) but
  `PCEPALBUFF` stays zero, so the VBLANK DMA feeds an all-black
  palette while tiles/CPU/PSG run normally. Menu Restart masked
  it via the `ui.c` force-copy paths (`PaletteTxAll` called
  directly, bypassing the gate) — hence "Restart fixes it".
  Gate removed (always transmit, as upstream; ~1% cost).
  (2) The Dec-11 first-load emuflags alignment to `&0x300`
  (dropping USCOUNTRY) independently broke Bloody Wolf;
  reverted to `&0x304` (keeper behavior). The Dec-11 WAITCNT
  nop, chrsettle always-render, and DMA burst `lsr#17`
  conversion were each bisected innocent in-harness and are
  kept. Verified: Bloody Wolf title (SC + EZ DE) and Bomberman
  '93 gameplay/title render with the fix and are black without
  it; smoke capture unchanged (`0cf94e53…`). Candidate
  `pce-a9376d06` (clean rebuild x2 reproduced); hardware
  retest pending. **Hardware retest of it (owner): still black
  on direct load for both games, but entering/exiting the menu
  now initializes video (no Restart needed)** — guest data is
  already correct; only a display-path initialization that the
  menu-exit restore performs (forced full `chrfinish` via
  `chrmemreload=0` + DISPCNT buffer restore) was missing on
  direct load. The remaining hardware-only delta vs every
  harness-working build was the Dec-11 WAITCNT nop (kernel
  `0x4000` left in place; harness innocent both ways, but
  every title-rendering build had the upstream `0x0014` store).
  Store restored. Candidate `pce-5069d75f` (clean rebuild x2
  reproduced, includes paldirty + emuflags fixes); SC + EZ
  hardware retest pending. Published as v7.7.3 (tag
  `pceadvance-v7.7.3`) with WAITCNT=`0x40c0`: owner hardware
  works on SuperFW/DSSMM 8.5.0 and EZ-Flash/DSSMM 8.4.3;
  EZ-Flash/DSSMM 8.5.0 remains black (kernel-side).
- CD-ROM games need a System Card BIOS (not available); the CD
  path is untested. Multiboot client sources (`mbclient.c`, `client.h`,
  `bootclient*`, `vdc_new.s`) were removed from the tree 2026-12-14 as
  unreferenced leftovers (multiboot transfer removed; the symbols live in
  `src/ui.c`); see `docs/provenance/failed-experiments.md`.
- Sound output uses the original PSG/DirectSound mixing; audio
  quality/sync in the harness is not yet verified for this build
  (WAV capture via `POGO_CAPTURE_AUDIO` works on the GAS build).

### MODE3 menu (gbavid/image style) + EWRAM buffer relocation (2026-12-09, milestone 039, branch `sdt-opt`)

- Menu rewritten from BG2 tilemap to a MODE3 bitmap in gbavid/image
  style (helpers ported from `gbavid/plugin/main.c`; PocketNES
  `font8x8n` const data in `src/font8x8n.h`). Items/actions/input
  logic unchanged; new Controls submenu (B/A autofire, controller,
  swap A-B); About page (VERSION 7.7.0, BUILD = `git rev-list`
  count via Makefile `PCEADVANCE_BUILD_NUMBER`, credits);
  XGFLASH2 header line dropped; emuname `PogoPCE`→`PCEAdvance`.
- **CD_PCM_RAM overlap (load-bearing):** upstream places
  CD_PCM_RAM (64K ADPCM temp at 0x2007288) overlapping the ROexec
  tail, and loadcart memsets 8K of it on every load. On 038
  everything needed fits below 0x2007288; menu growth (+0x680 ui
  code) pushed `memory.o` (`memset_`/`bytecopy_`) into the zone,
  so loadcart zeroed the executing memset code and hung
  (BIOS-halt PC, r0=r1=CD_PCM_RAM). Fix: END_OF_EXRAM margin
  0x2A00→0x800 in `equates.h` lifts PCE_CD_RAM/CD_PCM_RAM above
  ROexec (039: ROlimit 0x2008934, CD_PCM_RAM 0x2009488, spare
  0xB54 — watch on future RO growth). This also explains the
  earlier reverted buffer-move attempt (EWRAM buffers at
  0x2008000 sat inside the memset zone).
- **DISPCNT buffer patch:** `vblankinterrupt` reloads DISPCNT per
  scanline (HBLANK DMA3) from `pcevdcbuffer`/`tmpvdcbuffer`/
  `dmavdcbuffer`. ui() saves all three (1440 B to the
  END_OF_EXRAM..PCMWAV EWRAM gap at 0x2029488), patches entries
  to MODE3|BG2, restores them at exit. Do not call `endframe()`
  at exit from ui context (tested: wild return ~600 frames
  later); the restore + next guest endframe suffices.
- **Exit re-render:** the MODE3 framebuffer overwrites the VRAM
  tile cache, BG2 tile0 and the LZ77 font tiles. Exit restores
  the buffers, sets `g_chrmemreload=0` and calls `chrfinish()`
  (full tile re-render), zeroes the BG2 tile0 area and re-uploads
  the font. Verified in harness: smoke/bench gates identical to
  038; menu pages and exit-to-game clean. **Hardware test
  pending** (menu open/navigate/exit + Bonk on GB Micro).
- **Kernel exit (2026-12-10):** menu Exit previously fell through to
  upstream `doReset` (visoly.s), which writes only Flash2Advance/
  Visoly cart registers and soft-resets — on DSSMM kernels nothing
  maps the firmware back in, so the BIOS re-entered the plugin in
  the RAM window and it restarted without a game (owner report:
  garbled screen, fade to black, PCEAdvance restarts game-less, on
  both EZ-Flash Omega DE and SuperChis). Now uses PocketNES's
  exit method (owner direction): `exit()` keeps its prelude, then
  `doReset` stops DMA/IME, restores default waitstates, runs the
  full FluBBa visoly sequence (EZ-Flash page-back writes,
  SuperCard firmware-map writes, Visoly writes, M3/G6 reads —
  ported from PocketNES src/visoly.s into SDT syntax in
  src/visoly.s), clears the soft-reset flag with VRAM-clear only,
  and soft-resets to the cartridge entry (the DSSMM kernel after
  the writes above).
  Port bugs caught by harness instruction traces: (1) `io.o`
  lacked a dependency on the INCLUDEd `visoly.s`, so an early
  candidate silently linked the stale upstream `doReset`
  (verified absent new tables in the staged harness image);
  Makefile now has an explicit `io.o` rule. (2) `get_word`
  repeat path missing `sub r4,r4,#1` (restored). (3)
  `init_flashcart` ended in `bx lr` with `lr` clobbered by the
  inner `bl get_word` calls, jumping back into `do_reads`
  forever (counters decrementing in lockstep past zero);
  PocketNES never returns from `VISOLY_START` but this plugin
  must, so `init_flashcart` now saves/restores `lr`.
  Verified (EZ harness, ezfomegade kernel, real launch
  navigation): smoke/scroll/sprite/bench launch → run → Exit →
  kernel save-data dialog → kernel menu → relaunch, failures=0.
  SC/Chis harness: launch/menu/About OK; Exit completes visoly
  and reaches the kernel, but the Chis kernel then loops in its
  IWRAM stub/BIOS wait (white screen) — PocketNES shows the
  identical SC-harness pattern at exit despite its
  hardware-proven exit, so the SC post-SoftReset kernel reboot
  is modelled divergent; physical SuperChis `UNVERIFIED`.
  About reformatted to the repository standard (left-justified
  mixed-case lines y=64..88, vertically centered block, no
  PocketNES-core line). Multiboot removed: Link Transfer menu
  item/function gone, `mbclient.o` out of build/link
  (`max_multiboot_size`/`mb_header` defined in `ui.c`).
  Hardware confirmation on EZ Omega DE + SuperChis pending
  (candidate `current/pce-d02ee10d.gba` staged, not published).
- **Incremental redraw (040):** per-page line cache in ui.c
  (`pce_menu_begin` draws header/footer once per page;
  `pce_menu_line` repaints only lines whose text/selection
  changed; clock repaints only on displayed-time change).
  Full-screen fills per keypress (flashing) are gone.
- **041 fixes:** (a) Restart now runs the same
  `pce_menu_restore()` as normal exit (DISPCNT buffers, tile
  re-render, tile0, font) — previously it skipped restore and
  rommenu/game inherited patched MODE3 DISPCNT entries and
  framebuffer-corrupted font tiles (garbled screen). (b) Exit
  crash on hardware (power cycle): `chrfinish()` was called
  directly from C, but it expects r10=`wram_globals0` base
  preset by asm callers (endframe/run loop load it; chrfinish
  doesn't) — MAP accesses went wild from C context. Now via
  asm trampoline `pce_chrfinish_force` (cart.s) setting r10.
  (c) Page transitions are incremental too: `pce_menu_begin`
  erases only title/body/footer bands (full fill only on first
  open). Note: blue backdrop right after Restart in the smoke
  ROM is its Button-I bg cycle seeing the still-held A press —
  expected guest behavior, not palette corruption.
- **Sprite tile restore (042):** `pce_menu_restore()` also sets
  `g_sprmemreload=1`, forcing sprDMA_do to clear SPRTILELUT/
  alloc and re-decode sprite tiles (the framebuffer overwrote
  OBJ tile data at 0x06010000+; BG tiles were already covered
  by the chrfinish force). Verified with `pce-sprite.pce`.

## devkitPro conversion — abandoned (owner direction, 2026-12-09)

All devkitPro/GAS conversion attempts (script-converted,
clean-converted, and hand-converted trees; candidates 027–036)
freeze on GB Micro + SuperChis hardware (black or white screen,
varying by build) despite passing every mGBA harness gate, while
the SDT builds (021 verbatim, 026 with TIMER_W1 reload fix) load
smoke and play Bonk on the same hardware. Root cause was not
isolated (candidates investigated and eliminated: CR gates —
that was a real bug in 022/023/024 but 027+ with correct gates
still froze; stack reserve; WAITCNT; startup clears; IntrWait vs
VCOUNT; LZ77; readconfig; Sound_reset_). Per owner direction the
conversion effort is abandoned and its branches
(`gas-revival`, `gas-clean`, `gas-manual`), candidate binaries
(027–036) and scratch trees have been deleted. Development
continues on this SDT tree only: `make -C pceadvance` (Wine +
ARM SDT 2.51 from `work/sdt-dl/`, gitignored) reproduces the
hardware-proven 026 binary byte-for-byte (`bf719fc6…`, staged as
`current/pceadvance/pce-026-sdt-timerreload.gba`).

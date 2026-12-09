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
the verbatim build 021 (`candidate/pceadvance/pce-021-sdt.gba`,
sha256 `51588325…`) loads the smoke ROM (menu hotkeys and exit to
SuperFW work; guest inputs unresponsive on smoke — the same
behavior as the SuperFW-embedded binary, so a shared upstream/ROM
quirk, not this build) and **Bonk's Adventure loads and is
playable**. The SDT build path is therefore proven on hardware;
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
  `candidate/pceadvance/pce-023-gas-stackfix.gba` (sha256
  `b7cc3200…`): harness smoke loads with VRAM byte-identical to
  the SuperFW binary, irqtest reaches phase `$66`. **Hardware
  verification pending owner test (smoke first): if 023 loads,
  the IRQ-reserve squeeze was the conversion defect and a
  devkitPro build can be trusted with stock stack layout; if it
  still freezes, next suspects are ROM-window execution timing
  and PCE_RAM/stack adjacency (user stack is only 256 B above
  PCE_RAM end `0x3007E00` in this layout).

## Build

Requires ARM SDT 2.51 under Wine (proprietary toolchain, not
vendored here):

```sh
# one-time fetch (archive.org item arm-sdt-2-51), under gitignored work/
mkdir -p work/sdt-dl
curl -L -o work/sdt-dl/ARM_SDT_251_win32.zip \
  https://archive.org/download/arm-sdt-2-51/ARM_SDT_251_win32.zip
(cd work/sdt-dl && unzip -q ARM_SDT_251_win32.zip)

make -C pceadvance
```

`make -C pceadvance` runs `armasm`/`armcc`/`armlink` from
`work/sdt-dl/ARM_SDT_251/ARM251/Bin` via Wine (prefix
`work/sdt/wineprefix`). Options replicate `src/pceadvance.apj`:
asm `-APCS 3/interwork -CPU ARM7TDMI -ARCH 4T -PreDefine 'BUILD
SETS "GBA"'`, C `-Ospace -apcs 3/interwork`, link
`-ro-base 0x02000000 -rw-base 0x03000000 -first boot.o(rom_code)
-bin` (+ embedded lib path). The header (title `PCEAdvance`,
gamecode `PCEA`, checksum `0x6e`) is in `boot.s`; no `gbafix`
step is applied. Override `SDT_DIR`/`WINE`/`WINEPREFIX` for other
installs. The toolchain itself is never committed.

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

- **VDC interrupt enable bits + timer reload/pending (upstream
  bugs, fixed in this build as minimal direct SDT edits, marked
  `Modified in this repository` in `src/h6280.s`/`src/io.s`):**
  upstream `VDC_Check`/`VBL_Check` gated vsync status/pending on
  CR bit3 (burst) instead of bit5 (VSYNC IRQ), and
  `irq_scanlinehook` gated raster on CR bit2 instead of bit4 with
  raster status on bit2 instead of bit4; `TIMER_W1` tested
  `r1,#0` (always zero, so the counter never reloaded on enable);
  `irq6280` never cleared timer pending (re-delivery after RTI).
  Fixes: vsync status sets every frame, VSYNC pending gated on
  CR bit5, raster gated/status on CR bit4, TIMER_W1 tests the
  rising-edge bits (`tst r0,#1` after the bic), `irq6280` clears
  timer pending bit on delivery (r12==TIM_VECTOR). Harness
  evidence (`pce-irqtest.pce`, Chis model): verbatim 021 stuck at
  phase `$11` (vsync IRQ never delivered, timer count 0); fixed
  build (`candidate/pceadvance/pce-022-sdt-irqfix.gba`, sha256
  `16bd6822…`) reaches phase `$66`, timer count 11,466 @1500
  frames → 50,001 @3000 frames with the liveness counter
  advancing (finite cadence, main thread progresses), and smoke
  VRAM is byte-identical to the SuperFW-embedded upstream binary
  (0/98,304 diff bytes). Hardware confirmation of the fixes
  (games polling VDC status / waiting on VSYNC or raster IRQs) is
  pending owner test of 022; physical behaviour UNVERIFIED.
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
  confirmed for 021 (see above); 022's fixes are UNVERIFIED on
  hardware pending owner test.
- CD-ROM games need a System Card BIOS (not available); the CD
  path is untested. Multiboot client (`mbclient.c`, `bootclient*`)
  is built verbatim from upstream.
- Sound output uses the original PSG/DirectSound mixing; audio
  quality/sync in the harness is not yet verified for this build
  (WAV capture via `POGO_CAPTURE_AUDIO` works on the GAS build).

# S8GBA in pogo.gba — PogoShell plugin adaptation

<!-- Modified in this repository: added for the PogoShell/DSSMM plugin conversion. -->

Upstream FluBBaOfWard/S8GBA (Sega 8-bit: SG-1000/SC-3000/Mark III/
Master System/Game Gear/Othello/Coleco, Z80 + SegaVDP + SN76496) was
imported by history-preserving subtree merge at `ef82d70`; see the
S8GBA entry in `../THIRD_PARTY_NOTICES.md` for provenance and the
vendored submodule pins. This file records only the local delta.

## Plugin conversion (same pattern as NGPGBA/Satoru)

- `Makefile`: cartridge builds link with the repository
  `gba_cart.specs`/`gba_cart.ld` (newlib malloc/reent `.data` in
  EWRAM, IWRAM stack-headroom assert), then `gbafix` and
  `patch-crt0.py` (skips crt0's whole-EWRAM clear so the DSSMM
  PogoShell ABI block at `0x0203FBF8` survives into `main()`).
- `source/Shared/FileHelper.c` `getPogoFile()`: DSSMM PogoShell ABI
  first (`{filesize, addr, 0xFAB0BABE, 2}` at `0x0203FBF8`, cmdline
  at `0x0203FC08`), bounded legacy scan retained below.
- `source/Main.c` `emuFlagsForRomName()`: the ABI load path derives
  emuFlags from the ROM filename exactly like FluBBa's builder
  (`.gg`→`GG_MODE`, `.sg`→`SG_MODE`, `.sc`→`SC_MODE`,
  `.col`/`.rom`→`COL_MODE`, `(j)`→`COUNTRY`) instead of passing 0.
  Without this, GG ROMs whose header byte is not a GG system byte
  (e.g. WingWarriors.gg has `0x4C`) were detected as SMS on
  hardware: SMS scaling tables and 1-byte CRAM palette handling
  garbled GG colors/display. `loadCart` additionally syncs
  `GG_MODE` when the header itself detects GG.
- `source/Cart.s` `checkMachine`/`checkForHeader`: fall back to
  `romSpacePtr` when `romBase` is still 0 (loadROM calls
  checkMachine before loadCart sets romBase). Without this the
  header byte was read from BIOS padding at `0x7FFF`, making
  detection depend on the host BIOS byte (masked by mGBA,
  wrong on hardware).
- `source/Cart.s`: upstream `MiniBios.sms` (Power Base Converter
  mini BIOS, copyrighted, excluded by upstream `.gitignore`) is
  replaced by an original minimal boot BIOS written for this
  repository. This is load-bearing, not cosmetic: `loadCart`
  maps the BIOS at `$0000` at boot (`BankMap4=$E3`) and expects
  it to switch MemCtrl to the cartridge, so a zero stub left the
  Z80 executing zeros (black screen on every ROM, while FluBBa's
  own release binary rendered in the same harness). The
  replacement implements the standard mini-BIOS entry points
  (`$0006`/`$0010` VDP-address helpers, `$0019` CRAM clear,
  `$002C` sprite terminator, `$0038` IRQ handler, `$003F` VDP
  register defaults via OTIR table at `$004D`, `$0093` write-byte
  loop) and the `$0072` boot flow: set SP, init VDP regs, clear
  CRAM, write sprite terminator, copy the `$00A0` tail to
  `$C100`, jump there, `MemCtrl=$AB` (cart mapped on SMS and GG
  bankswitch logic), mark `$C000`, `jp $0000`. Real BIOS files,
  when loaded, still take precedence (`biosBase`). No BIOS
  files are vendored.

## Menu standardization (PocketNES style, repo-wide rule)

Shared FluBBa menu already matches the base style (`*` marker in
column 0, gray normal / light-blue selected, `->` submenu marks).
Local changes:

- Main page: no centered "Main Menu" header; centered bottom line
  `S8GBA v1.1.9` (`Shared/EmuMenu.c` `setupSubMenu()`, menu 1).
- Names: "Controller->" → "Controls->" (page "Controls"),
  "Settings->" → "Other Settings->" (page already "Other Settings").
- Exit: main-menu "Exit" (last item) calls `exitEmulator()`
  directly — no confirmation page (NGPGBA pattern). The former
  "Exit?" Yes/No page (`quitItems`/`menu10`/`ui10`) is removed
  entirely; menu slot 10 remains as a dummy so indices are
  unchanged.
- About page: game name from `currentFilename` (set from the
  PogoFile name in `main()`); upstream appended an uninitialized
  catalog buffer. `resetConsole()` now closes the menu after
  `loadCart()` (matches `loadROM()` ending). "SMS 2 Buttton" typo
  fixed.

## Build / test

Offline host toolchain (see `../WORKSPACE.md`):

```
source work/offline/devkitpro/devkitarm.sh
make -C s8gba clean && make -C s8gba -j4
```

Note: the upstream Makefile has no dependency from `Main.o` to the
grit-generated `EmuFont.h`, so a parallel build can race it
("EmuFont.h: No such file or directory"); just rerun `make`
(the header exists after the first attempt) or build with `-j1`
for clean builds.

Harness verification follows the generic DSSMM playbook in
`../harnesses/README.md` (plugin name for staging: `sms.gba`;
ROM extensions `.sms`/`.gg`/`.sg`/`.sc`). Menu captures are
verified in the Chis harness with `load_failures=0`, and a
plugin-gate debug run proved the Z80 executes guest code and
writes guest RAM on its first frame. Test ROMs used: the
in-repo original `../test-roms/s8-smoke.sms` and retrobrews/
sms-games homebrew staged under ignored `../work/` only
(per-game distribution rights — do not commit/redistribute).
Desktop reference: Gearsystem headless captures via
`../scripts/capture-gearsystem-reference.sh` (see
`../docs/provenance/gearsystem-reference.md`); GG rendering
(WingWarriors) and SMS gameplay (2048) match the reference.

Boot/display (fixed 2026-12-09): games now boot and render in
the harness — 2048 title + gameplay (B = SMS Button 1 starts),
Pong Master gameplay, Wah Munchers and Artillery Master title
screens, and the in-repo smoke ROM (solid backdrop). Root
cause of the earlier black screen was the missing mini-BIOS
(see above): with the BIOS mapped at `$0000` and no boot code
there, the Z80 executed zeros and never switched the cartridge
in (`romBase`/`romMask` dumps showed BIOS space selected).
Physical GBA results remain `UNVERIFIED` until owner-tested
(`candidate/s8gba/{sms,gg,sg,sc}.gba` staged for
`SYSTEM\PLUG\`); do not publish a release until the game
screen is hardware-confirmed.

## System compatibility verification (2026-12-09, harness + Gearsystem)

| System | Detection | Rendering/input evidence |
|---|---|---|
| Master System | header byte / `.sms` | 2048 + Pong Master gameplay vs Gearsystem (system=0, 256x192) ✓ |
| Game Gear | `.gg` extension flags (header byte unreliable) | WingWarriors title/gameplay vs Gearsystem (system=1, 160x144) ✓ |
| SG-1000 | `.sg` → `SG_MODE` | Cheril Perils + Jet Paco (Mojon Twins, LGPL) title+gameplay vs Gearsystem (system=2) ✓ after joypad fix below |
| SG-1000 II | same path as SG-1000 (manual select) | same code path/VDP as SG-1000; not separately ROM-tested |
| SC-3000 | `.sc` → `SC_MODE` | TMS9918 smoke ROM renders; Gearsystem has no SC-3000 distinction (detects SMS for `.sc`) |
| Mark III | manual machine select | 2048 title identical to SMS auto (SMS1 VDP path exercised) |
| Othello Multivision | manual machine select | Cheril title identical to SG-1000 auto (same VDP/RAM) |
| ColecoVision | `.rom` → `COL_MODE`, cart-direct boot when no Coleco BIOS loaded | TMS9918 smoke renders; BIOS-dependent carts (BankPanic) stay black without a Coleco BIOS file — upstream FluBBa binary also fails BankPanic without BIOS (backdrop only). Known limitation. |

SG joypad fix (`source/io.s` `sgReset`): PPI port C now defaults
to the joypad row (`$FF`). SG-1000 games (SGlib) read joypads at
`$DC`/`$DD` directly with no PPI writes, but `IOPortA_SG_R` only
returns joypad data when `(portC & 7) == 7` (SC-3000 keyboard
row logic) and PPI reset leaves port C at 0 — SG joypad input
was dead (`$FF` forever) while rendering worked. SC-3000
keyboard code writes its row before every keyboard read, so the
default is harmless there. Verified: Jet Paco mission start and
Cheril level start now respond to the stick/buttons.

## Upstream missing-feature work (2026-12-09)

The upstream README lists three missing items. GG EEPROM support
was implemented and retained below. Pixel-accurate sprite
collision and timestamped PSG DAC playback were prototyped,
verified against Gearsystem in the harness, and then removed at
owner direction after Accurate mode was reported to freeze games;
only the upstream sprite-scan collision path and direct PSG
writes remain. The upstream `Missing:` list in `README.md` is
left as-is (upstream text).

### GG EEPROM (93C46) save

- Detection: CRC32 of the ROM against known GG EEPROM titles
  (plus the repo `test-roms/gg-eeprom-smoke.gg` fixture) in
  `loadROM` (`source/FileHandling.c`), after `loadCart` (the C
  `checkMachine()` there is a no-op NGP remnant; `gMachine` is
  only valid once loadCart's asm checkMachine has run).
- Serial protocol at `$8000` (DI/SK/CS, DO readback), control
  `$FFFC` (bit7 init, bit3 enable), direct bytes `$8008-$8087`;
  state machine in `FileHandling.c`, window/remap in `Cart.s`,
  write intercept in `Memory.s` (`rom_W` and `ram1_W` — small
  carts (`romMask<4`) dispatch `$FFFC` through `ram1_W` without
  bankswitch decode, so both paths are hooked). Data persists in
  the first 128 bytes of the NVRAM block; slot-2 mirrors refresh
  on bank changes while enabled.
- Verified: `gg-eeprom-smoke.gg` passes (serial WRITE `$1234` @5,
  READ back, direct bytes) in Gearsystem (forced EEPROM mapper)
  and S8GBA harness runs; game reads verified against the
  desktop reference during development.

### Removed Accurate-mode prototypes

Pixel-accurate collision and PSG DAC speech were removed after
owner hardware testing found that enabling Accurate froze games.
The shipped code therefore returns to the upstream behavior:
`SpriteParserM4` performs its original coarse collision check
only in the existing Perfect Sprites scan path, and PSG writes go
directly to the SN76496 mixer. There is no Renderer menu option.
The earlier `sms-sprite-collision.sms` and `sms-psgdac.sms` test
ROMs remain in `test-roms/` as historical test fixtures, but they
no longer describe shipped behavior.

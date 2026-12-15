# Third-Party Notices and Attributions

This repository contains original work and third-party/open-source components.
Each component remains under its own license. When distributing binaries or
source, comply with all applicable licenses.

## Repository licensing summary

- **Default repository license:** GNU General Public License, version 2
  (`LICENSE`), unless a file or directory states otherwise.
- **Component licenses:** see sections below and license files kept with each
  component.
- **If outside software brought into this repository does not state a license,**
  treat it as GPL-2.0 for repository handling until the actual license is
  verified, and record the verification in this file.

## Satoru

- **Path:** `satoru/`
- **Upstream project:** Satoru (Game Boy / Game Boy Color emulator for GBA)
- **Upstream author:** Excalica
- **Upstream source:** https://github.com/Excalica/Satoru
- **Imported revision:** `0cd2693` (upstream master HEAD including
  the `v1.11` tag, 2026-12-15; the range includes upstream `v1.1`
  tag `ce90960`, 2026-12-14), subtree-merged into `satoru/` on top
  of the previous import `517844a` (upstream master HEAD including
  the `v1.02` tag `6b22ca9`, 2026-12-10), itself on top of the
  previous import
  `cc01649130ea887c663dfc8fe34a573db7689c36` (upstream `v1.01` tag,
  2026-12-09), itself on `4520562ee516fee2a5747e7a5e1e920065a87273`
  (upstream `v1.0` tag `e790a53`, 2026-12-08); upstream commits are
  ancestors. Previous imports were upstream
  `305237271e9bd91ca5405f877e5163e3a6fa0bcc` ("v0.99-rc1"), before
  that `4436f2b` ("Version v0.9-rc1"). The v1.02 bring-in adds
  upstream's quick save/load in fullscreen, Li Cheng and Sintax
  mapper support, the Link's Awakening fullscreen sprite-DMA fix,
  and upstream's multiboot removal (adopted: mbclient and the
  Link/Multiboot menu entries are gone); our in-game version
  stays aligned to upstream (`VERSION "v1.02"`). The v1.11
  bring-in adds upstream's per-game save keys with save migration,
  per-game clocks/palettes in multi-ROM compilations, the working
  delete menu, game-list names, Sachen multicarts starting their
  own menu, delay-loop speedups, and the v1.1 fullscreen/SGB fixes;
  our in-game version stays aligned to upstream (`VERSION "v1.11"`).
  The v1.01
  bring-in adds upstream's fullscreen/io/lcd/sgb/state fixes and
  timeout handling. The v1.0 bring-in includes
  the fullscreen renderer's changed-lines redraw (fixing the grey
  hash marks at the top left on SuperChis Prime / EZ-Flash Omega DE
  with the DSSMM plugin, Pokémon Trading Card Game, reported by
  Merkin), CPU-core shortcuts, and the JR sled linker sections;
  upstream `tools/`, `docs/`, `.github/` and README translations
  remain excluded per the Merkin slimming, `PERMISSIONS.md` kept.
- **Local changes on top (Merkin's Mix, reapplied on the import):** text
  main menu instead of icon tiles; Display-menu palette row and preview
  fixes; shoulder-button hotkey on release; `DATA2` trimmed to
  `fontpal.bin designs.bin` (menu-icon/logo3D bins not embedded, icon-tile
  menu not carried over); upstream Rocket Games/Wisdom Tree mapper support
  kept from upstream. The upstream RTC clock menu is included as a text
  menu entry (hidden when the game has no MBC3/HuC-3/TAMA5 clock).
- **License:** GPL-2.0-or-later (see `satoru/LICENSE`)
- **Original copyright notice retained (from upstream Satoru README, as
  imported into this repository):**

  > Copyright (C) 2026 Excalica
  >
  > Satoru is free software: you can redistribute it and/or modify it under the
  > terms of the GNU General Public License as published by the Free Software
  > Foundation, either version 2 of the License, or (at your option) any later
  > version (GPL-2.0-or-later). It is distributed WITHOUT ANY WARRANTY; see
  > [LICENSE](LICENSE) for details.

- **Upstream credits retained by Satoru:** FluBBa (Goomba), Dwedit (Goomba
  Color), EvilJagaGenius/Jaga (Jagoomba Color), Minucce, Sterophonick,
  EZ-Flash, Nuvie, Radimerry, Therealteamplayer (Jagoomba Color), Michele
  Primavera/michyprima (MiGoomba, Maelle), Endrift (mGBA), Lior Halphon/LIJI32
  (SameBoy), Sindre Aamås/libretro (Gambatte), Nintendo Power 62-83 (Super Game
  Boy palettes), gbdev (Pan Docs), and others listed in Satoru source/history.
- **Local modifications:** this repository contains modified Satoru source files;
  modified files carry a top-of-file notice stating they were modified in this
  repository. Full change history is in Git.

## miniLZO (bundled in Satoru)

- **Path:** `satoru/src/minilzo.107/`
- **Author:** Markus Franz Xaver Johannes Oberhumer
- **License:** GNU General Public License v2+ (see `satoru/src/minilzo.107/COPYING`)
- **Copyright:** Copyright (C) 1996-2000 Markus Franz Xaver Johannes Oberhumer

## NGPGBA (Neo Geo Pocket emulator for GBA)

- **Path:** `ngpgba/`
- **Upstream:** <https://github.com/FluBBaOfWard/NGPGBA> at `b7155bb0531000fa6f1cd7617bb1a25258cea8ea`
  (V0.6.0, 2026-08-19), subtree-merged into `ngpgba/` preserving upstream
  history. Its six git submodules were vendored the same way at the pinned
  commits (also history-preserving subtrees; `ngpgba/.gitmodules` removed):
  TLCS900H `d5884bd3145aaf2e5ed8914d4aefde297e3e256f`, ARMZ80
  `920a177b7ee268cb8ab475daf74cd0bd800bfc79`, GBA_Shared (as `Shared`)
  `1778b1b8310601d0c433bcc689fdf4458b1ca0f1`, K2GE
  `e6b936de7abe43b5244893e59a4323d97e910c17`, NGPFlash
  `be56050eaaeb92964bc2ddcb7ecde339547a3e87`, SN76496
  `7ceeaf0c502152c343f42176441449283782710e` (all under
  <https://github.com/FluBBaOfWard/>).
- **License:** MIT for FluBBa-authored code (NGPGBA itself and the
  TLCS900H, ARMZ80, GBA_Shared, K2GE, NGPFlash and SN76496 submodules).
  No LICENSE file exists upstream for NGPGBA or those submodules except
  GBA_Shared's MIT text (`ngpgba/source/Shared/LICENSE.txt`, retained);
  source headers carry "Copyright © Fredrik Ahlström. All rights
  reserved." The author confirmed the license on FluBBaOfWard/NGPGBA#6
  (2026-12-07): "Please don't use GPL for my work, you can't change the
  license of the Shared library from MIT." See
  `ngpgba/LICENSE-FLUBBA-MIT.txt`. (An earlier revision of this entry
  treated the unstated components as GPL-2.0 per repository policy;
  corrected per the author's statement.) The ECL library inside
  GBA_Shared is by Evgeniy Evstratov under its own `COPYING` (retained).
  All upstream copyright notices are retained in-tree. This repository's
  own modifications remain GPL-2.0 (repo-root `LICENSE`).
- **Credits:** Fredrik Ahlström (FluBBa) — author of NGPGBA and of the
  TLCS900H, ARMZ80, GBA_Shared, K2GE, NGPFlash and SN76496 submodules.
  Evgeniy Evstratov — ECL compression/hash library (`ngpgba/source/Shared/ECL/`).
  Upstream README additionally thanks Loopy (PocketNES) and Dwedit; see
  `ngpgba/README.md` Credits and `ngpgba/History.txt` (retained upstream).
- **Local modifications:** `ngpgba/source/TLCS900H/TLCS900H.s` and
  `ngpgba/source/ARMZ80/ARMZ80.s` — data-table sections declared `"ax"` to
  match the preceding code sections (current GNU as rejects mid-file
  `.iwram` attribute changes, which broke the build); both files carry a
  top-of-file modification notice. Post-import fixes (each file carries a
  top-of-file notice; Git history has details):
  `ngpgba/source/Shared/SRAMHandler.c` lazy `GBA_SRAM_SIZE` initialization
  (the mutable `.data` initializer is not applied under PogoShell plugin
  launch, leaving size 0 and hanging `bytecopy_`);
  `ngpgba/source/Shared/FileHelper.c` DSSMM PogoShell ABI in
  `getPogoFile()` (filesize/addr/magic/argc block at `0x0203FBF8`, legacy
  filesystem scan kept as fallback); `Makefile` + `patch-crt0.py` skip
  devkitARM crt0's whole-EWRAM clear so the kernel ABI block survives
  startup; `biosHLE.c` `VECT_FLASHERS` now issues the sector-erase
  command `0x30` (was never sent); `bios.c` writes the flash
  device/manufacturer IDs at `0x6E86`–`0x6E88` like the real BIOS and
  the `0x3015` flash-check patch inside `installHleBios`; `Main.c`
  installs the HLE BIOS even when `initFileHelper()` finds no appended
  ROMs (DSSMM plugin launches), restoring the pre-d16a9f2 fallback;
  `ngpgba/source/NGPFlash/NGPFlash.s` word loads honor flash ID-read
  mode, autoselect byte 2 returns `0x00`, word stores to flash program
  both bytes (`FlashWriteWordLO`, routed from `Memory.s`), and the
  save region is redirected to an EWRAM overlay (`flashOverlay`
  in `Cart.s`; MB builds alias it onto `SCRATCH_BUFF` under
  `FLASH_OVERLAY_SCRATCH` with the SRAM save-state paths hard-disabled).
  Later follow-ups: `NGPFlash.s` implements the HI chip through the shared
  state machine (chip-aware protect/modified tables and per-chip overlay
  halves, heap-allocated at reset; HLE `FLASHWRITE`/`FLASHERS`/`FLASHALLERS`
  route HI selects instead of erroring), `FileHandling.c` wires
  `loadNVRAM`/`saveNVRAM` to the packed SRAM save blocks (were stubs;
  autosave-on by default; staged decompress so a corrupt block cannot
  poison the overlay);
  `biosHLE.c` `VECT_FLASHWRITE` source pointer is absolute (no bank
  add, per SDK); `ngpgba/source/TLCS900H/TLCS900H_int.s` timers keep
  running while the CPU is halted and divide by power-of-two rates via
  shifts; `TLCS900H.s` `encode_r0_pc` fast-path bank decode;
  `FileHandling.c` Autosave Settings and Swap A-B default On; `Gui.c`
  `resetConsole()` closes the menu after `loadCart()` (matching
  `loadROM()`), instead of staying paused in the menu over reset
  graphics state; `Gfx.s` tile/tilemap conversion moved from the
  VBlank IRQ handler to `endFrameGfx` (guest frame-sync point);
  `Cart.s`/`Cart.h` `SCRATCH_BUFF` allocation reduced to the 32 KiB
  SRAM copy (BUFFER2 still aliases `biosSpace`) so the multiboot build
  fits EWRAM (the earlier single-OAM-buffer alias there was reverted to
  the upstream double-buffer layout); `ngpgba/gba_mb.ld` and
  `ngpgba/gba_mb.specs` are derived from the devkitARM `gba_cart.ld` /
  `gba_mb.specs` toolchain scripts (devkitPro license in the pinned
  toolchain) with the MB layout changes noted in `gba_mb.ld`. The
  tracked `ngpgba/ngc.mb` is FluBBa's v0.5.9 PogoShell multiboot build
  (upstream issue FluBBaOfWard/NGPGBA#2), uploaded by the repository
  owner as the known-working MB reference.

## PocketNES (NES emulator for GBA, PogoShell control plugin)

- **Path:** `pocketnes/` (renamed from `PocketNES/` on 2026-12-06)
- **Upstream:** <https://github.com/Dwedit/PocketNES> at `9c07f3d1d2a26b957769c5cde942060cc9ea6e64`
  (2025-07-19), imported as a history-preserving subtree (upstream commits
  remain reachable ancestors). Previously this source lived only as a git
  bundle in `vendor/offline/sources/`; it moved to the repository root on
  2026-12-06 (bundle removed).
- **License:** no license file or license statement in the upstream repository
  as of this import. Per repository policy the owner authorizes GitHub source
  use under GPL-2.0 (the same handling previously recorded for the bundle in
  `vendor/offline/README.md`); built PocketNES binaries are not published
  from this project. `pocketnes/CLAUDE.md` and `pocketnes/AI_Instructions.md`
  are the fork's contributor guides, carried with the port; `AGENTS.md` in
  this repository governs local work (including committing no generated
  binaries, which deviates from the fork's rebuild-and-commit rule).
- **GamingFanboy365 port:** <https://github.com/GamingFanboy365/pocketnes>
  changes were ported on top of the Dwedit tree as 44 cherry-pick-equivalent
  commits with original authors/dates preserved (new mappers 28/37/38/41/82/
  89/113/114/211/225 + aliases, MMC5 CHR/ExRAM/battery-RAM rework, MMC2/MMC4
  $FD/$FE latches, banked CHR-RAM and >256K CHR, direct $4011 raw-PCM playback
  (`dac.s`), scaled-rendering BG reload machinery (`bg_reload_*`), SuperCard-
  safe WAITCNT probing (`waitcnt.s` + build guard), unofficial-opcode fixes,
  NES 2.0 header parsing, `builder.py`; see `pocketnes/README.md` Additions).
  Binary-only rebuild commits and PR screenshot binaries from the fork were
  not ported (binaries are rebuilt here). The fork's initial-import commit is
  superseded by the Dwedit-HEAD base (its mapper-30 and modern-toolchain
  fixes are already upstream; its CRLF/`src/Mappers/` layout was normalized
  to this tree's LF/`src/mappers/`). Fixes that merely backported Dwedit's own
  2025 changes into the fork (Konami VRC IRQs, MMC5 sprite list, mapper 118,
  mapper 218 boot mirroring) needed no porting — they are already in the base.
- **Local integration fixes:** `_sprite_chr_map` exported for `bigchr.c`;
  `rom_is_compressed` restored (commented out upstream) for
  `bg_reload_prepare_vblank`; `map19.s` `m5_ntmapping` call guarded for
  `LESSMAPPERS` (MB) builds; `pcm_mix` exit branch uses `b_long2` for the MB
  layout's branch range. Modified third-party files carry the usual
  top-of-file notice where the upstream file format allows; otherwise this
  section and Git history record the changes.

## PCEAdvance (PC Engine / TurboGrafx-16 emulator for GBA)

- **Path:** `pceadvance/`
- **Upstream project:** PCEAdvance v7.5 (2005-10-14) by Fredrik
  Ahlström (FluBBa), based on Loopy's PocketNES.
- **Upstream source:** https://github.com/patters-match/pceadvance
  (copy restored by patters from the Web Archive), imported at commit
  `2403e5fc1567847ef9f999b395377378183fcb03` (branch `main`) via a
  history-preserving subtree merge, so upstream commits are ancestors
  of `main` and the imported tree is byte-identical to that commit.
  The upstream `ez4` branch (patters' EZ-Flash IV/3in1 enhancement)
  was not imported.
- **License/credits:** No license file in the restored tree. FluBBa's
  terms in `pceadvance/src/SOURCE.TXT`: "You are free to do anything
  you want with it. I only ask that if you do use any of it in your
  own project, you give me and Loopy some credit for it." The credits
  in `pceadvance/README.md` (FluBBa; thanks to Loopy for PocketNES,
  Hoe for the ROM Builder, Zeograd, Charles MacDonald and David
  Shadoff) are retained as imported. (FluBBa's later MIT confirmation
  for his NGPGBA components, FluBBaOfWard/NGPGBA#6, is recorded under
  NGPGBA above; no separate license statement for PCEAdvance 7.5 was
  found in the restored tree, so this import is handled under
  FluBBa's SOURCE.TXT terms with credits retained.)
- **Local modifications:** the imported tree was pristine at import.
  It has since been adapted in place into a DSSMM PogoShell plugin:
  SDT assembly converted to GNU as (`pceadvance/tools/sdt2gas.py`),
  DSSMM startup/exit/link glue added alongside `src/`, and targeted
  fixes listed in `pceadvance/ADAPTATION.md` (each marked
  "Modified in this repository" at the site). Upstream history
  remains reachable ancestors of `main` via the subtree merge.
- **Build toolchain (not shipped code):** the canonical build uses
  ARM's proprietary Software Development Toolkit 2.51 (© ARM Ltd)
  under Wine — the devkitPro/GAS conversion freezes on hardware, see
  `pceadvance/ADAPTATION.md`. The public archive.org copy (item
  `arm-sdt-2-51`, sha256 `88cf5797…`) is vendored at
  `vendor/offline/toolchain/ARM_SDT_251_win32.zip` solely so fresh
  forks can rebuild offline; setup extracts it to gitignored
  `work/sdt-dl/`. Compiler runtime code linked into builds is ARM's
  embedded library, as in FluBBa's original SDT-built binaries.


## S8GBA (Sega 8-bit emulator for GBA)

- **Path:** `s8gba/`
- **Upstream project:** S8GBA V1.1.9 by Fredrik Ahlström (FluBBa)
  (SG-1000/SC-3000/Mark III/Master System/Game Gear/Othello/Coleco).
- **Upstream source:** https://github.com/FluBBaOfWard/S8GBA
  (branch `main`), imported at commit
  `ef82d704aa2501c73ed96091eb8d5a0020602da6` via a
  history-preserving subtree merge (upstream commits are
  ancestors). Its five submodules were vendored in-tree at the
  upstream pins (ARMZ80 `1ea42721`, SegaVDP `18002f10`, Shared/
  GBA_Shared `1778b1b8`, SN76496 `7ceeaf0c`, PPI8255 `ee9f75aa`)
  so the PogoShell conversion's menu edits have a stable home,
  matching the ngpgba/satoru pattern in this repository; the
  submodule internal histories are not preserved (infeasible
  without pushing forked submodule commits), pins recorded here.
- **License/credits:** MIT (see `s8gba/source/Shared/LICENSE.txt`:
  "The MIT License (MIT) Copyright (c) 2021-2026 Fredrik
  Ahlström"); component headers retain FluBBa/copyright notices.
- **Local modifications:** PogoShell/DSSMM plugin conversion and
  PocketNES-standardized menu, each marked "Modified in this
  repository" at the site; see `s8gba/ADAPTATION.md`.

## gbaSD (SD card access for GBA flashcarts)

- **Path:** `gbavid/gbaSD/` (history-preserving subtree import; upstream
  commits remain reachable ancestors of `main`)
- **Upstream:** <https://github.com/Xinon232/gbaSD> at
  `c8a850f743dc4372ef899c9da4f8e52bccf5a2b7`
- **License:** GPL-3.0-or-later (see `gbavid/gbaSD/LICENSE`). Components:
  SuperCard SD driver from SuperFW by David Guillen Fandos (GPL-3.0-or-later),
  changed by Halim Jarrar; EZ-Flash Omega driver by Halim Jarrar
  (GPL-3.0-or-later, written after the Apache-2.0 kernel sources and
  ezfo-disc_io — no file of those projects is included); EverDrive GBA
  driver ported from krikzz's edio-gba (MIT, notice kept in the file);
  FatFs R0.15 w/patch1 by ChaN (see `gbavid/gbaSD/CREDITS.md`).
  `gbavid/plugin/sc_disk.c` is this repository's adaptation of gbaSD's
  FatFs diskio glue plus the SuperCard CMD/data-port protocol (GPL-3.0-or-later,
  headers kept in the file): one binary runtime-probes the standard vs
  Lite/Chis SuperCard data port instead of a compile-time board define.

## Helix MP3 decoder (GBAmp3)

- **Path:** `gbamp3/helix/` (vendored snapshot; no upstream history import)
- **Wrapper + fixed-point core:** Lefucjusz/Helix-MP3-Decoder
  <https://github.com/Lefucjusz/Helix-MP3-Decoder> at
  `e4f5adadb5126708144e55a862f59e318cbffb51` (2025-06-13), GPL-3.0-or-later
  (see `gbamp3/helix/LICENSE`). The libhelix core itself is the
  RealNetworks Helix fixed-point MP3 decoder under RPSL/RCSL 1.0
  (license blocks kept in every file).
- **ARM polyphase assembly:** `libhelix/real/arm/asmpoly_gcc.S` from
  Mikrocontroller-net/arm-mp3-aac-player
  <https://github.com/Mikrocontroller-net/arm-mp3-aac-player> at
  `e8f945c53bde73c2d597beece664a16868de35b1` (2021-02-06), RPSL block
  kept in the file; replaces the generic C `polyphase.c` symbol-for-symbol
  under the same `xmp3_` statname mangling.
- **Local modifications:** ARMv4T block in `real/assembly.h`
  (SMULL/SMLAL exist on ARM7TDMI; CLZ falls back to `__builtin_clz`),
  `.iwram` section attributes on IMDCT/FDCT32/Dequantize/
  DequantChannel/DecodeHuffman/polyCoef (ROM fetch waitstates dominate
  decode on GBA), each marked at the site. GBAmp3 additionally enables
  a forced-mono decode policy (`forceMono` field + `MP3SetForceMono`
  setter; channel-1 scalefactor/Huffman skip via side-info bit lengths
  in `DecodeFrame`, channel-1 dequantize/joint-stereo skip in
  `Dequantize`, single IMDCT, mono polyphase branch in `Subband`),
  marked at each site; the wrapper enables it unconditionally in
  `helix_mp3_init`. Hand-written ARM assembly replacements for
  `FDCT32` (`real/arm/asmdct32.S`), `idct9` (`real/arm/asmdct9.S`)
  and `DequantBlock` (`real/arm/asmdequant.S`), all bit-exact vs
  the C versions (Unicorn-verified), plus `GetBits`/
  `RefillBitstreamCache` inlined into `coder.h` and `restrict` on
  `DequantBlock` parameters.

## picojpeg (JPEG decoding in the image plugin)

- **Path:** `image/plugin/picojpeg.c`, `image/plugin/picojpeg.h`
- **Source:** vendored from AGoodShell
  <https://github.com/true-citizen/AGoodShell> (cloned 2026-12-10,
  HEAD `f4f602b45a354058cac28fb58588567610328afa` (2026-12-09)) `third_party/picojpeg/`, itself
  picojpeg by Rich Geldreich, public domain (header kept in file).
- **Local modifications:** none to the decoder logic; build places
  its hot sections in IWRAM (`image/plugin/Makefile` objcopy
  renames). `image/plugin/img_jpg.c` (this repository) drives it via
  the ImgReader callback and keeps TJpgDec as fallback.

## AGoodShell PNG decoder patterns (image plugin)

- **Path:** `image/plugin/img_png.c` (this repository's decoder)
- **Source patterns:** 9-bit Huffman peek table and per-filter
  specialized unfilter loops adapted from AGoodShell
  <https://github.com/true-citizen/AGoodShell> `media/png.c`
  (same clone/HEAD as the picojpeg entry above). No files vendored;
  the patterns are reimplemented against this repository's
  ImgReader/PngDec interfaces. AGoodShell states no license in
  those files; treated as GPL-2.0 per repository policy.

## argie EZ-FLASH .AGV player/encoder sources

- **Path:** `gbavid/upstream-player/` (pristine copies for reference;
  `gbavid/plugin/` contains this repository's adapted implementation)
- **Upstream:** <https://gbavideo.github.io/> site repository
  `gbavideo/gbavideo.github.io` at `325dbdbd82923db93c1f22075ab2a9a1a77fb1af`
  (`gbc/player_sd.c`, `gbc/diskio.c`, `gbc/agv_batch_encode.py`,
  `gbc/agv_encode_template.bat`, `gbc/gba.ld`); format documentation at
  <https://gbavideo.github.io/gbc/ezflash-agv-docs.html>.
- **License:** no license file or statement in the upstream repository as
  of this import. Per repository policy, treat as GPL-2.0 until verified,
  then update this entry. The AGV stream format itself is documented by
  the source decoder; `gbavid/encoder/make_sample_agv.py` is an original
  encoder written against that documented format.

## AGV offline converter bundle (gbavid/converter)

- **Path:** `gbavid/converter/` (`agv_batch_encode.py`,
  `agv_encode_template.bat`, `ffmpeg.js`, `814.ffmpeg.js`,
  `ffmpeg-core/ffmpeg-core.{js,wasm}`) — vendored from the same upstream
  site repository/sections as the argie player above for offline/local
  encoding use. The batch encoder header states CC0 / Public Domain
  (created by Gemini 4 Argon (argie) for Kestrel (@OkLynx) & #aivillage).
- **FFmpeg WASM core:** `@ffmpeg/core` 0.12.6 (FFmpeg project,
  LGPL-2.1-or-later as built for ffmpeg.wasm) and the `@ffmpeg/ffmpeg`
  JS glue (MIT, ffmpeg.wasm project). Converter tooling only; none of
  it is linked into the plugin binary. The upstream `gbavid/converter/`
  copies of the batch encoder/template duplicate the pristine reference
  copies in `gbavid/upstream-player/` (kept there for provenance) so the
  converter can be used in place.

## ngpcdev sample ROM (test fixture)

- **Path:** `test-roms/ngpcdev-sample.ngc`
- **Source:** <https://github.com/sodthor/ngpcdev> `2585b8ab933f11246bcb00bf45c6b1d7d8f12d0f`,
  `SAMPLE_2/SAMPLE_NGPCRAFT.ngc` (Neo Geo Pocket graphics sample).
- **License:** MIT (sodthor, 2024); full text in `test-roms/NGPCDEV-LICENSE.txt`.
  Used only as an open-source NGPGBA plugin test fixture.

## Ngpcraft emulator (desktop diagnostic reference, not vendored)

- **Path:** `work/ngpcraft-emu/` (git-ignored local clone; not committed)
- **Source:** <https://github.com/Tixul/Ngpcraft_emulator> at
  `d7c662e802028a93a646f44a547ece64ef79efe4`.
- **License:** MIT (tixul, 2026); license text in the clone's `LICENSE`.
  Used only as a headless desktop reference for NGP/NGPC behaviour,
  like Stella for Atari; see `docs/provenance/ngpcraft-reference.md`.

## Gearsystem emulator (desktop diagnostic reference, not vendored)

- **Path:** `work/gearsystem-emu/` (git-ignored local clone; not committed)
- **Source:** <https://github.com/drhelius/Gearsystem> at
  `82c7ed2319afab047633a9df4a72b18ac03fe1df`.
- **License:** GPL-3.0 (Ignacio Sanchez, drhelius); license text in
  the clone's `LICENSE`. Used only as a headless desktop reference
  for SMS/GG/SG-1000 behaviour, like Stella for Atari; the repo's
  own runner `scripts/gearsystem_reference.cpp` links the upstream
  core at build time inside ignored `work/`. See
  `docs/provenance/gearsystem-reference.md`.

## a26 / Atari 2600 GBA plugin

- **Path:** `2600gba/`
- **License:** GPL-3.0-or-later for repository adaptations as stated in source
  headers; upstream Virtual VCS/x2600-derived sources retain their original GPL
  notices. See `2600gba/COPYING` and `2600gba/NOTICE.txt`.
- **Upstream provenance (from `2600gba/NOTICE.txt`):** Experimental DSSMM Atari2600
  plugin based on MikeDX/2600_gba (upstream commit
  `2eb18dd8a5b832c939efe510b4e493ad4cf25437`). Virtual VCS/X2600: Alex Hornby,
  Daniel Boris and the x64 contributors. See `2600gba/CREDITS` and notices retained
  in each source file.
- **Local modifications:** files modified in this repository carry a
  top-of-file notice where applicable; Git history records details.

## DSSMM / DSSMM-related harness code

- **Path:** `harnesses/third_party/dssmm/`
- **DSSMM license:** Apache License 2.0 (`harnesses/third_party/dssmm/LICENSE`)
- **SuperFW (bundled under DSSMM):** GPL-3.0
  (`harnesses/third_party/dssmm/superfw/COPYING`), with additional license
  files under `harnesses/third_party/dssmm/superfw/docs/licenses/`.
- **Prebuilt 8.4.3 test kernels:** unmodified upstream release assets from
  `dcc53bc25fdbff3501ef78b7f6daf35c93f43f3f`; see
  `vendor/offline/kernels/README.md` for corresponding source, per-board tags,
  and the release license archive.
- **Local modifications:** no repository-local modifications to tracked DSSMM
  third-party source files at the time of this notice unless explicitly marked.

## TJpgDec (JPEG decoder for the image plugin)

- **Path:** `image/plugin/tjpgd.c`, `image/plugin/tjpgd.h`
  (license text kept as `image/plugin/tjpgd-LICENSE.txt`)
- **Upstream project:** TJpgDec — Tiny JPEG Decompressor by ChaN
  (R0.01d, 2020)
- **Upstream source:** RT-Thread packages copy,
  https://github.com/RT-Thread-packages/TJpgDec at commit
  `3346fde52e2bb7ab3b3247b85884fc5b8d81366d` (pristine ChaN R0.01d,
  decoder logic unmodified; the RT-Thread `rt_inline` keyword is
  replaced with `static` and the header configuration is fixed for
  the GBA: RGB565 output, no reader scaling, no RT-Thread
  dependency — see the top-of-file comments in both files).
- **License:** ChaN's terms in `image/plugin/tjpgd-LICENSE.txt` —
  free software for education/research/commercial use with no
  warranty; redistributions of source must retain the copyright
  notice, which the vendored headers do. Baseline YCbCr JPEG only
  (progressive/grayscale report unsupported in the plugin).

## mGBA (test harness dependency)

- **Path:** `harnesses/third_party/mgba/`
- **License:** Mozilla Public License 2.0 (`harnesses/third_party/mgba/LICENSE`)
- **Local modifications:** `harnesses/patches/mgba-rtc-fault-hooks.patch` is
  applied by `scripts/setup-offline-workspace.py` after the pinned snapshot is
  extracted. It adds weak `pogoRtcFault*` hooks to `src/gba/cart/gpio.c` so the
  harness can inject optional RTC faults; stock mGBA builds and the default-off
  runner path are unchanged. The modified file carries a top-of-file comment.

## Test ROMs / assets

- **Path:** `test-roms/`
- **flappy.a26:** test ROM used for harness validation, staged from the
  RetroBrew 2600 catalog (`flappy_the_duck`; see
  `docs/provenance/atari2600-homebrew-roms.md`). Provenance/license must
  be verified before redistribution outside the established project workflow;
  if license is not stated, treat as GPL-2.0 for repository handling until
  verified and recorded here.
- **Path:** `harnesses/third_party/mgba/cinema/gb/acid/` (part of the
  vendored mGBA tree above)
- **Game Boy Acid2 display tests:** DMG Acid2 and CGB Acid2 by Matt Currie
  (`mattcurrie`), MIT-licensed, from the upstream `mattcurrie/dmg-acid2`
  v1.0 and `mattcurrie/cgb-acid2` v1.1 releases (`test.gb`/`test.gbc` with
  reference captures). No other Game Boy test ROMs are currently in tree.

## Vendor offline binaries

- **Path:** `vendor/offline/`
- **Contents:** pinned offline build inputs/kernels/firmware used by harnesses.
- **License/provenance:** recorded in `docs/provenance/` and component source
  locations where available. Do not add proprietary firmware or copyrighted
  ROMs. One build-time exception: the ARM SDT 2.51 toolchain zip (proprietary,
  archive.org `arm-sdt-2-51`) in `toolchain/`, needed to reproduce the
  PCEAdvance binary offline; see the PCEAdvance section above and
  `vendor/offline/README.md`. If a component has no stated license, treat as
  GPL-2.0 for repository handling until verified and recorded.

## Repository source availability

Source code for repository-maintained components is in Git at this repository
root. See `src/README.md` for the root source index.

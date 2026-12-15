# Third-party notices — gbamp3

Excerpted from THIRD_PARTY_NOTICES.md in https://github.com/voluptuary/pogo.gba (the full repo-wide record). Repository-authored code and modifications are GPL-2.0 (see LICENSE in this archive); upstream components remain under their own terms below.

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
  decode on GBA), each marked at the site. GBAmp3 originally carried a
  forced-mono decode policy (`forceMono` field + `MP3SetForceMono`
  setter; channel-1 scalefactor/Huffman skip via side-info bit lengths
  in `DecodeFrame`, channel-1 dequantize/joint-stereo skip in
  `Dequantize`, single IMDCT, mono polyphase branch in `Subband`),
  marked at each site; it was removed per owner direction (the wrapper
  now records "MP3SetForceMono is NOT used" — stereo files decode both
  channels). Hand-written ARM assembly replacements for
  `FDCT32` (`real/arm/asmdct32.S`), `idct9` (`real/arm/asmdct9.S`)
  and `DequantBlock` (`real/arm/asmdequant.S`), all bit-exact vs
  the C versions (Unicorn-verified), plus `GetBits`/
  `RefillBitstreamCache` inlined into `coder.h` and `restrict` on
  `DequantBlock` parameters.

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


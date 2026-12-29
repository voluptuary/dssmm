# Boot resource compression

SD and Lite need compressed firmware/resources to fit their original flash
limits. Chis retains raw resources. All three retain the same supported menu
artwork; board guards omit Chis-only NOR data/icons and extended fonts on
SD/Lite. SD/Lite also omit Chinese: their font packs zero the CJK Unified
Ideographs glyph block and their message tables drop the `zh` language (see
"SD/Lite size fix after the Satoru v0.99-rc1 update" below); Chis keeps full
CJK coverage and all languages, using the native composed Hangul font with
its NOR icon set. SD/Lite retain built-in Satoru v1.20; Chis keeps
all its existing bundled plugins, including Satoru. The Chis boot copier
joins the two pieces of Satoru's compressed stream around the fixed NOR
payloads. The first 464 KiB of the media directory (including the `GCEM`
header) fits before `0x190000`; the rest follows the trampoline at
`0x198000`. Firmware, patches, and the Chis font pack stay raw. Recheck
the split when updating Satoru: the prefix must fit below directsave and
must not exceed the complete compressed stream plus its header.

SD and Lite use UPKR level 9 for static resources and level 6 by default for
the changing EWRAM firmware payload. Verified precompressed font data avoids
recompressing matching inputs on a fresh checkout. The [font seed record](../res/upkr-seeds/README.md)
documents regeneration and the cache bypass. Chis uses level 4 where it
compresses assets. The flash limits are 512 KiB for SD, 496 KiB for Lite and
2 MiB for Chis.

On SD/Lite the CJK glyph block is zeroed by `tools/zero-cjk-glyphs.py`
before compression (directory and offsets unchanged), so those boards render
CJK ideographs as blank cells; Chis retains those glyphs. Lite stores each
16-column CJK glyph as its 16 low bytes followed by its 16
high bytes before compression; with the block zeroed the plane pass copies
zeros and the bootloader restore is a no-op over them. The normal UPKR decoder runs first, then the
bootloader restores the original columns in place with halfword stores. Only
the bundled Lite stream uses this layout. The original font directory, glyphs,
backgrounds, icons, font consumers and SDRAM layout are unchanged. The board
build's linked ARM replay checks the entire restored pack against the original
bytes and checks the cartridge write width and boundaries.

Build 749 switched SD/Lite fonts and backgrounds to the existing UPKR codec
at level 4. A distinct `.pack.upkr` filename prevents incremental builds from
mistaking older apultra data for the new format. The decoded FO font prefix,
DBR2 backgrounds and ICN1 icon bytes remain identical. One cartridge-safe
halfword decoder handles compressed boot resources; Chis omits unused boot
decoders entirely. Main-menu rendering never decodes these compressed streams.

The native ARM replay checks the actual linked font callsite, each packaged
resource, exact output/guards, halfword stores and preserved source register.
It also verifies each board's bundled-media directory and unchanged boot limits.

Offline measurements for the734296-byte standard resource pack:

| Method | Packed bytes | ARM decoder instructions |
| --- | ---: | ---: |
| Previous apultra | 308252 | 10144522 |
| UPKR4, existing compact halfword decoder | 277868 | 71707618 |
| UPKR4, inline arithmetic/halfword decoder | 277868 | 52105327 |
| UPKR9 | 274047 | Not measured |

These are instruction counts, not GBA cycles or physical boot timing. UPKR
saves about30KiB but spends more CPU on SD/Lite startup. The inline decoder
reduces that extra work; carousel rendering is unaffected. Chis raw-font startup
does not incur this font-decoding cost. Level 9 took over 8 minutes for another
3,821 bytes on the measured resource pack; it is used for SD/Lite to preserve
their tighter flash budgets, while Chis remains at level 4. The initial SD
prototype fit 493,056 of 524,288 bytes; current margins are recorded in each
candidate's validation evidence.

Byte-plane/delta/XOR preprocessing and smaller apultra windows produced larger
packs and were rejected. Run memory-heavy compressor experiments serially:
four parallel apultra processes caused three local benchmark OOM kills. No
firmware check was running then, and no source or owner data was lost.

## Lite size investigation after Satoru

The 735,576-byte standard resource pack was the largest opportunity. Per-glyph
byte planes differ from splitting the entire pack or grouping multiple glyphs:
UPKR level 4 produces 273,519 bytes for per-glyph planes, versus 278,128 for
the original layout and 280,622–282,460 for groups of two to sixteen glyphs.
The per-glyph inverse can work in place using registers and needs no second
SDRAM copy. At Lite's real level 9 the per-glyph layout packs to 270,230 bytes
(270,232 embedded) instead of 274,301 (274,304 embedded), so the final Lite
image is 503,296 bytes with 4,608 free, up from 1,024 free. The bootstrap gains
one in-place pass over the 20,976-glyph block. A whole-block plane split
produced 272,267 bytes at level 4 but would require a more involved inverse for
a small additional saving.

Other measured options:

| Experiment | Result | Tradeoff |
| --- | --- | --- |
| Lite main firmware `-Oz` instead of `-Os` | 65 bytes smaller after UPKR9 in the probe | Too small to justify changing compiler optimization |
| Satoru `-Oz`, LTO and section GC | 1,131 bytes smaller after UPKR4 | Changes the core binary; requires upstream regression, timing and save checks |
| Reversible Thumb branch-offset filter plus UPKR4 | 2,800 bytes smaller for the Lite firmware payload; 1,026 for Satoru | Host round trip only; needs inverse filters on every relevant boot and launch path |
| Raw LZMA1, per-glyph planes with lower-plane bits reversed | 248,817 bytes for the font pack, 25,484 below the original UPKR9 stream | Host lossless round trip only; needs a bounded cartridge-safe decoder and boot-time testing |

The LZMA delta is before decoder code and padding. The existing bootloader must
still fit its 3 KiB IWRAM limit; a separate decoder stage would need review.

Keep upstream decoder/tool sources and authorship. The old apultra tool remains
available for reproducible comparisons; production compressed resources use
UPKR. No BIOS, emulator patch or new dependency is required.

## SD/Lite size fix after the Satoru v0.99-rc1 update

The v0.99-rc1 `supercard` Satoru compresses to 76,080 bytes at UPKR9 versus
58,410 for the previous patched `superchis` build (+17,670). Clean SD and
Lite images then exceeded their limits by 4,608 and 16,896 bytes. Measured
and rejected:

| Option | Result |
| --- | --- |
| Drop bundled PocketNES from SD/Lite | Saves nothing: PocketNES (with Wasabi/NGPGBA/PCEAdvance/S8GBA) is bundled on Chis only (`BUNDLE_OTHER_EMULATORS`) |
| Procedural backgrounds/panels | Panels already draw procedurally from `dssmm_panel_profile` (1,048 bytes). The ten background RLE streams occupy 33,324 pack bytes but removal saves only 1,248 compressed bytes, since they are near-zero-entropy scanline runs; not worth pixel-difference risk |
| Firmware `-Oz` | 127,236 vs 126,895 compressed with `-Os` (worse) |
| Satoru `-Oz` (clean build) | Byte-identical 167,120-byte payload (assembly-dominated) |
| Satoru config trims (VISOLY/RUMBLE/SHANTAE/SPLASH off) | About 150 compressed bytes total |
| Plane-split every 16-column font block | 270,055 vs 270,230 bytes (175 saved) |
| `RTCSUPPORT 0` in Satoru | Upstream rc1 link error: `sram.c`/`ui.c` reference `rtc` outside `RTCSUPPORT` guards (the new clock menu); unrelated to the removed `menuicons.bin`, which rc1 dropped upstream |

Adopted for SD/Lite only: zero the U+4E00 CJK glyph block in the font pack
(`tools/zero-cjk-glyphs.py`) and omit `zh` from the generated message tables
(`DROP_LANGS=zh` in the SD/Lite board branches of the `Makefile`; language
selection persists by two-letter code with English fallback, so existing
settings are unaffected). The pack compresses from 270,230 to 12,228 bytes
and both boards share one UPKR seed. Clean-board results: SD 264,192 of
524,288 bytes, Lite 264,704 of 507,904 bytes, Chis 1,907,200 of 2,097,152
bytes with `zh` and full CJK glyphs retained.

PocketNES (updated pogo.gba `main` source, 178,552 bytes; UPKR9 asset
64,014 bytes on SD/Lite) is now bundled on SD/Lite as well as Chis
(`BUNDLE_POCKETNES`), using the headroom freed above: clean images are
SD 328,192/524,288 and Lite 328,704/507,904 bytes; Chis is 1,917,440 of
2,097,152 bytes. The other emulators remain Chis-only.

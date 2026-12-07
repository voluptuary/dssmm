# SuperFW compressed font data

These are UPKR level-9 encodings of existing SuperFW and DSSMM artwork,
font and tile data. They contain no kernel or emulator executable. The
original font sources and licensing are described in [the font credits](../fonts/README.md)
and [SuperFW's upstream records](../../docs/UPSTREAM.md). Compression does not
change the original licenses.

- SD and Lite use `res/fonts-dssmm-nocjk.pack`: the normal DSSMM resource
  pack (`res/fonts-dssmm.pack`) with the CJK Unified Ideographs glyph block
  zeroed by `tools/zero-cjk-glyphs.py` (Chinese is not supported on those
  boards; see `docs/BOOT-RESOURCE-COMPRESSION.md`).
- Lite additionally passes that pack through
  `tools/pack-lite-font-planes.py` before compression. With the CJK block
  zeroed the plane-split output is byte-identical to the SD input, so both
  boards share the single `sd-lite-fonts.upkr` seed. The linked Lite boot
  fixture checks that the on-cart decoder restores the original byte layout.

The manifest pins the encoder source, uncompressed input and compressed
bytes. Builds with matching inputs decode the seed and compare every byte
before using it. A changed input or encoder runs the usual compressor.
`DSSMM_UPKR_NO_CACHE=1` rebuilds without seeds or local cache entries.

To update these resources, use the pinned toolchain and run:

    DSSMM_UPKR_NO_CACHE=1 make -B -C superfw BOARD=sd res/fonts-dssmm-nocjk.pack.upkr
    DSSMM_UPKR_NO_CACHE=1 make -B -C superfw BOARD=lite res/fonts-dssmm-lite.pack.upkr

Record SHA-256 for the corresponding inputs, the encoder source and the
output in the manifest (both board entries share the one seed file). Verify both board builds and their linked ARM
resource replay before committing updated seeds.

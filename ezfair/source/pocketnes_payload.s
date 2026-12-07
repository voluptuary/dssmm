/* PocketNES plugin payload (LZ77), built from the vendored source in
   third_party/pocketnes (see scripts/build-pocketnes.sh). DSSMM
   modification: ezfair build integration, 2026-12-07. */
	.section .rodata.pocketnes, "a", %progbits
	.balign 4
	.global pocketnes_lz
pocketnes_lz:
	.incbin "pocketnes.gba.lz"

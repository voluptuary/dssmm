/* Satoru GB/GBC core payload (LZ77), built from the vendored GPL Satoru
   source in third_party/satoru plus scripts/satoru-dssmm.patch;
   see scripts/build-satoru.sh. DSSMM modification: ezfair build
   integration mirroring ezfomegade, 2026-12-07. */
	.section .rodata.satoru, "a", %progbits
	.balign 4
	.global satoru_lz
satoru_lz:
	.incbin "satoru.gba.lz"

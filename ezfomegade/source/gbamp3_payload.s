/* Built-in GBAmp3 plugin payload (LZ77), built from the vendored
   source in third_party/gbamp3 (see scripts/build-gbamp3.sh).
   Launched for .mp3 files as plugin type 15; see LoadEMU2PSRAM. */
	.section .rodata.gbamp3, "a", %progbits
	.balign 4
	.global gbamp3_lz
gbamp3_lz:
	.incbin "gbamp3.gba.lz"

/* Built-in GBAtxt plugin payload (LZ77), built from the vendored
   source in third_party/gbatxt (see scripts/build-gbatxt.sh).
   Launched for .txt/.md files as plugin type 16; see LoadEMU2PSRAM. */
	.section .rodata.gbatxt, "a", %progbits
	.balign 4
	.global gbatxt_lz
gbatxt_lz:
	.incbin "gbatxt.gba.lz"

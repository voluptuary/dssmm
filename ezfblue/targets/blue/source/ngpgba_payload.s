/* Built-in NGPGBA plugin payload (LZ77), built from the vendored
   source in third_party/ngpgba (see scripts/build-ngpgba.sh).
   Launched for .ngp/.ngc files as plugin type 14; see LoadEMU2PSRAM. */
	.section .rodata.ngpgba, "a", %progbits
	.balign 4
	.global ngpgba_lz
ngpgba_lz:
	.incbin "ngpgba.gba.lz"

/* Built-in Atari 2600 (a26) plugin payload (LZ77), built from the
   vendored source in third_party/a26 (see scripts/build-a26.sh).
   Launched for .a26 files as plugin type 11; see LoadEMU2PSRAM.
   Original file in this repository. */
	.section .rodata.a26, "a", %progbits
	.balign 4
	.global a26_lz
a26_lz:
	.incbin "a26.gba.lz"

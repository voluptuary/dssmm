/* Built-in S8GBA plugin payload (LZ77), built from the vendored
   source in third_party/s8gba (see scripts/build-s8gba.sh).
   Launched for .sms/.gg/.sg/.sc/.col files as plugin type 13;
   see LoadEMU2PSRAM. */
	.section .rodata.s8gba, "a", %progbits
	.balign 4
	.global s8gba_lz
s8gba_lz:
	.incbin "s8gba.gba.lz"

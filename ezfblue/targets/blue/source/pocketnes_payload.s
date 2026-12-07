/* Built-in PocketNES plugin payload (LZ77), built from the vendored
   source in third_party/pocketnes (see scripts/build-pocketnes.sh).
   Launched for .nes files as plugin type 8; see LoadEMU2PSRAM. */
	.section .rodata.pocketnes, "a", %progbits
	.balign 4
	.global pocketnes_lz
pocketnes_lz:
	.incbin "pocketnes.gba.lz"

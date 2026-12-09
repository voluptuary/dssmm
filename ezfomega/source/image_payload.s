/* Built-in image viewer plugin payload (LZ77), built from the vendored
   source in third_party/image (see scripts/build-image.sh).
   Launched for .jpg/.jpeg/.png/.gif/.bmp files as plugin type 9;
   see LoadEMU2PSRAM. Original file in this repository. */
	.section .rodata.image, "a", %progbits
	.balign 4
	.global image_lz
image_lz:
	.incbin "image.gba.lz"

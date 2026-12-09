/* Built-in GBAvid plugin payload (LZ77), built from the vendored
   source in third_party/gbavid (see scripts/build-gbavid.sh).
   Launched for .agv files as plugin type 10; see LoadEMU2PSRAM.
   Original file in this repository. */
	.section .rodata.gbavid, "a", %progbits
	.balign 4
	.global gbavid_lz
gbavid_lz:
	.incbin "gbavid.gba.lz"

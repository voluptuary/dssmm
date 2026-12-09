/* Built-in PCEAdvance plugin payload (LZ77 of the FluBBa PCEAdvance
   ROM), built from the vendored binary in third_party/pceadvance
   (see scripts/build-pceadvance.sh). Launched for .pce files as
   plugin type 12 with bootmode 3 (ROM entry; boot.s self-copies
   RO/RW to RAM); see LoadEMU2PSRAM.
   Original file in this repository. */
	.section .rodata.pceadvance, "a", %progbits
	.balign 4
	.global pceadvance_lz
pceadvance_lz:
	.incbin "pceadvance.gba.lz"

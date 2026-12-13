/* Satoru GB/GBC payload (built by scripts/build-satoru.sh from
 * third_party/satoru; the fallback GB/GBC runner in LoadEMU2PSRAM). */
	.section .rodata.satoru, "a", %progbits
	.balign 4
	.global satoru_lz
satoru_lz:
	.incbin "satoru.gba.lz"

	EXPORT doReset
;
; FluBBa Visoly cart-reset sequence, same as PocketNES (src/visoly.s):
; EZ-Flash page-back writes, SuperCard firmware-map writes, Visoly
; writes, then M3/G6 reads, then soft reset to the cartridge entry
; (the DSSMM kernel firmware after the writes above).
; Modified in this repository: upstream PCEAdvance's doReset wrote
; only the Visoly registers, so on DSSMM kernels the soft reset
; re-entered this plugin in the RAM window instead of the kernel.
;
init_flashcart
	stmfd sp!,{lr}	;save return: bl do_writes/do_reads clobber lr (PocketNES
				;never returns from VISOLY_START, this plugin must)
	adr r2,rom_addresses
	adr r3,data_values
	mov r4,#0	;number of same address in a run
	mov r5,#0	;number of same value in a run
	ldr r1,=6+4+1508	;6 EZ writes, 4 SC writes, 1508 Visoly writes
	bl do_writes
	mov r1,#14+14	;14 M3 reads, 14 G6 reads
	bl do_reads
	ldmfd sp!,{pc}

do_reads
	stmfd sp!,{lr}
0
	bl get_word		;Get the address to read from
	ldrh r0,[r12]		;perform the read
	subs r1,r1,#1
	bne %B0
	ldmfd sp!,{pc}

do_writes
	stmfd sp!,{lr}
0
	bl get_word		;Get the address to write to
	bl get_hword		;Get the value to write
	strh r0,[r12]		;perform the write
	subs r1,r1,#1
	bne %B0
	ldmfd sp!,{pc}

get_word
	movs r4,r4			;any left in the run? jump ahead
	bne %F1
	ldr r12,[r2],#4		;read address
	movs r12,r12			;if address == 0, or address > 65536, it's a legitimate address
	bxeq lr
	cmp r12,#0x10000	;otherwise, it's a RLE length
	bxgt lr
	sub r4,r12,#1		;process first word
	ldr r12,[r2],#4
	bx lr
1
	ldr r12,[r2,#-4]	;read old word again
	sub r4,r4,#1		;decrease remaining count
	bx lr

get_hword
	movs r5,r5			;any left in the run? jump ahead
	bne %F1
	ldrh r0,[r3],#2		;read data
	movs r0,r0			;if data == 0, or data > 512, it's a proper data word
	bxeq lr
	cmp r0,#0x200		;otherwise it's a RLE length
	bxgt lr
	sub r5,r0,#1		;process first halfword
	ldrh r0,[r3],#2
	bx lr
1
	ldrh r0,[r3,#-2]	;read old halfword again
	sub r5,r5,#1		;decrease remaining count
	bx lr

; Restore cartstart & Softreset (same sequence as PocketNES io.s doReset,
; executed in place: this plugin already runs from EWRAM)
doReset
	mov r1,#REG_BASE
	mov r0,#0
	strh r0,[r1,#REG_DM0CNT_H]	;stop all DMA
	strh r0,[r1,#REG_DM1CNT_H]
	strh r0,[r1,#REG_DM2CNT_H]
	strh r0,[r1,#REG_DM3CNT_H]
	add r1,r1,#0x200
	str r0,[r1,#8]		;interrupts off
	strh r0,[r1,#4]		;default wait states (REG_WAITCNT) for whatever runs next
	bl	init_flashcart
	mov	r0, #0
	ldr	r1,=0x3007ffa	;must be 0 before swi 0x00 is run, otherwise it tries to start from 0x02000000.
	strh 	r0,[r1]
	mov	r0, #8	;VRAM clear (PocketNES value)
	swi	0x010000
	swi	0x000000

rom_addresses
;ez flash
	DCD   0x09FE0000
	DCD   0x08000000
	DCD   0x08020000
	DCD   0x08040000
	DCD   0x09880000
	DCD   0x09FC0000
;SC
	DCD   4
	DCD   0x09FFFFFE
;Visoly
	DCD   (0x00987654 * 2) + 0x08000000
	DCD   1001
	DCD   (0x00012345 * 2) + 0x08000000
	DCD   (0x00987654 * 2) + 0x08000000
	DCD   (0x00012345 * 2) + 0x08000000
	DCD   (0x00765400 * 2) + 0x08000000
	DCD   (0x00013450 * 2) + 0x08000000
	DCD   500
	DCD   (0x00012345 * 2) + 0x08000000
	DCD   (0x00987654 * 2) + 0x08000000
	DCD   0x096B592E
;M3 (reads)
	DCD   0x08E00002
	DCD   0x0800000E
	DCD   0x08801FFC
	DCD   0x0800104A
	DCD   0x08800612
	DCD   0x08000000
	DCD   0x08801B66
	DCD   0x08800008
	DCD   0x0800080E
	DCD   0x08000000
	DCD   0x080001E4
	DCD   0x080001E4
	DCD   0x08000188
	DCD   0x08000188
;G6 (reads)
	DCD   0x09000000
	DCD   0x09FFFFE0
	DCD   3
	DCD   0x09FFFFEC
	DCD   3
	DCD   0x09FFFFFC
	DCD   3
	DCD   0x09FFFF4A
	DCD   0x09200000
	DCD   0x09FFFFF0
	DCD   0x09FFFFE8

data_values
;ez_flash
	DCW   0xD200
	DCW   0x1500
	DCW   0xD200
	DCW   0x1500
	DCW   0x8000
	DCW   0x1500
;SC
	DCW   0xA55A
	DCW   0xA55A
	DCW   0
	DCW   0
;visoly
	DCW   0x5354
	DCW   500
	DCW   0x1234
	DCW   0x5354
	DCW   500
	DCW   0x5678
	DCW   0x5354
	DCW   0x5354
	DCW   0x5678
	DCW   0x1234
	DCW   500
	DCW   0xABCD
	DCW   0x5354
	DCW   0

	END

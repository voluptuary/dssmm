/* Modified in this repository: hand-written ARM assembly idct9 for
 * GBAmp3 (replaces the static inline C version in imdct.c; identical
 * fixed-point arithmetic via SMULL highs). Runs from IWRAM. */
	.syntax unified
	.cpu arm7tdmi
	.arm
	.section .iwram,"ax",%progbits
	.global idct9
	.type idct9,%function
/* args: r0 = x (int[9], in-place)
   stack slots (sub sp,#160): a1..a27 at [sp,#0..104], m1=[sp,#108] m3=112 m5=116 m6=120 m7=124 m8=128 m9=132 m10=136 m11=140 m12=144 */
idct9:
	stmfd sp!,{r4-r6,lr}
	sub sp,sp,#152
	mov r4,r0			@ x base
	ldr r5,=0x6ed9eba1	@ c9_0
	ldr r6,=0x620dbe8b	@ c9_1 (reloaded as needed below via literal pool)
	ldr r0,[r4,#0]
	ldr r1,[r4,#24]
	sub r0,r0,r1
	str r0,[sp,#0]
	ldr r0,[r4,#4]
	ldr r1,[r4,#20]
	sub r0,r0,r1
	str r0,[sp,#4]
	ldr r0,[r4,#4]
	ldr r1,[r4,#20]
	add r0,r0,r1
	str r0,[sp,#8]
	ldr r0,[r4,#8]
	ldr r1,[r4,#16]
	sub r0,r0,r1
	str r0,[sp,#12]
	ldr r0,[r4,#8]
	ldr r1,[r4,#16]
	add r0,r0,r1
	str r0,[sp,#16]
	ldr r0,[r4,#8]
	ldr r1,[r4,#32]
	add r0,r0,r1
	str r0,[sp,#20]
	ldr r0,[r4,#4]
	ldr r1,[r4,#28]
	add r0,r0,r1
	str r0,[sp,#24]
	ldr r0,[sp,#20]
	ldr r1,[sp,#16]
	sub r0,r0,r1
	str r0,[sp,#28]
	ldr r0,[sp,#8]
	ldr r1,[sp,#24]
	sub r0,r0,r1
	str r0,[sp,#32]
	ldr r0,[sp,#4]
	ldr r1,[r4,#28]
	sub r0,r0,r1
	str r0,[sp,#36]
	ldr r0,[sp,#12]
	ldr r1,[r4,#32]
	sub r0,r0,r1
	str r0,[sp,#40]
	ldr r2,[r4,#12]
	ldr r1,=0x6ed9eba1
	smull r0,r3,r1,r2
	str r3,[sp,#108]
	ldr r2,[sp,#36]
	ldr r1,=0x6ed9eba1
	smull r0,r3,r1,r2
	str r3,[sp,#112]
	ldr r2,[sp,#16]
	ldr r1,=0x620dbe8b
	smull r0,r3,r1,r2
	str r3,[sp,#116]
	ldr r2,[sp,#20]
	ldr r1,=0x163a1a7e
	smull r0,r3,r1,r2
	str r3,[sp,#120]
	ldr r2,[sp,#28]
	ldr r1,=0x620dbe8b
	smull r0,r3,r1,r2
	str r3,[sp,#124]
	ldr r2,[sp,#16]
	ldr r1,=0x163a1a7e
	smull r0,r3,r1,r2
	str r3,[sp,#128]
	ldr r2,[sp,#32]
	ldr r1,=0x5246dd49
	smull r0,r3,r1,r2
	str r3,[sp,#132]
	ldr r2,[sp,#24]
	ldr r1,=0x7e0e2e32
	smull r0,r3,r1,r2
	str r3,[sp,#136]
	ldr r2,[sp,#8]
	ldr r1,=0x5246dd49
	smull r0,r3,r1,r2
	str r3,[sp,#140]
	ldr r2,[sp,#32]
	ldr r1,=0x7e0e2e32
	smull r0,r3,r1,r2
	str r3,[sp,#144]
	ldr r0,[r4,#0]
	ldr r1,[r4,#24]
	mov r1,r1,asr #1
	add r0,r0,r1
	str r0,[sp,#44]
	ldr r1,[sp,#108]
	mov r1,r1,lsl #1
	ldr r0,[sp,#44]
	add r2,r0,r1
	str r2,[sp,#48]
	sub r2,r0,r1
	str r2,[sp,#52]
	ldr r0,[sp,#0]
	ldr r1,[sp,#40]
	mov r1,r1,asr #1
	add r0,r0,r1
	str r0,[sp,#56]
	ldr r0,[sp,#116]
	ldr r1,[sp,#120]
	mov r0,r0,lsl #1
	mov r1,r1,lsl #1
	add r0,r0,r1
	str r0,[sp,#60]
	ldr r0,[sp,#124]
	ldr r1,[sp,#128]
	mov r0,r0,lsl #1
	mov r1,r1,lsl #1
	sub r0,r0,r1
	str r0,[sp,#64]
	ldr r0,[sp,#60]
	ldr r1,[sp,#64]
	add r0,r0,r1
	str r0,[sp,#68]
	ldr r0,[sp,#132]
	ldr r1,[sp,#136]
	mov r0,r0,lsl #1
	mov r1,r1,lsl #1
	add r0,r0,r1
	str r0,[sp,#72]
	ldr r0,[sp,#140]
	ldr r1,[sp,#144]
	mov r0,r0,lsl #1
	mov r1,r1,lsl #1
	sub r0,r0,r1
	str r0,[sp,#76]
	ldr r0,[sp,#76]
	ldr r1,[sp,#72]
	sub r0,r0,r1
	str r0,[sp,#80]
	ldr r0,[sp,#48]
	ldr r1,[sp,#60]
	add r0,r0,r1
	str r0,[sp,#84]
	ldr r0,[sp,#52]
	ldr r1,[sp,#60]
	add r0,r0,r1
	str r0,[sp,#88]
	ldr r0,[sp,#52]
	ldr r1,[sp,#64]
	add r0,r0,r1
	str r0,[sp,#92]
	ldr r0,[sp,#48]
	ldr r1,[sp,#64]
	add r0,r0,r1
	str r0,[sp,#96]
	ldr r0,[sp,#52]
	ldr r1,[sp,#68]
	sub r0,r0,r1
	str r0,[sp,#100]
	ldr r0,[sp,#48]
	ldr r1,[sp,#68]
	sub r0,r0,r1
	str r0,[sp,#104]
	ldr r0,[sp,#84]
	ldr r1,[sp,#72]
	add r0,r0,r1
	str r0,[r4,#0]
	ldr r0,[sp,#56]
	ldr r1,[sp,#112]
	mov r1,r1,lsl #1
	add r0,r0,r1
	str r0,[r4,#4]
	ldr r0,[sp,#92]
	ldr r1,[sp,#76]
	add r0,r0,r1
	str r0,[r4,#8]
	ldr r0,[sp,#100]
	ldr r1,[sp,#80]
	sub r0,r0,r1
	str r0,[r4,#12]
	ldr r0,[sp,#0]
	ldr r1,[sp,#40]
	sub r0,r0,r1
	str r0,[r4,#16]
	ldr r0,[sp,#104]
	ldr r1,[sp,#80]
	add r0,r0,r1
	str r0,[r4,#20]
	ldr r0,[sp,#96]
	ldr r1,[sp,#76]
	sub r0,r0,r1
	str r0,[r4,#24]
	ldr r0,[sp,#56]
	ldr r1,[sp,#112]
	mov r1,r1,lsl #1
	sub r0,r0,r1
	str r0,[r4,#28]
	ldr r0,[sp,#88]
	ldr r1,[sp,#72]
	sub r0,r0,r1
	str r0,[r4,#32]
	add sp,sp,#152
	ldmfd sp!,{r4-r6,pc}
		.ltorg

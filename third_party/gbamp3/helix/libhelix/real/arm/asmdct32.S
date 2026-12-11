/* Modified in this repository: hand-written ARM assembly FDCT32 for
 * GBAmp3 (replaces libhelix real/dct32.c C version; identical
 * fixed-point arithmetic via SMULL highs). Statname symbol matches
 * the C version (xmp3_FDCT32). Runs from IWRAM. */
	.syntax unified
	.cpu arm7tdmi
	.arm
	.section .iwram,"ax",%progbits
	.global xmp3_FDCT32
	.type xmp3_FDCT32,%function
/* args: r0=buf r1=dest r2=offset r3=oddBlock stack[0]=gb
   regs: r4=buf r5=dest r6=offset r7=oddBlock r8=es r9=cptr r10=chunk/d r11=endptr
   stack slots (sub sp,#80): A0..A7=[sp,#0..28] B0..B7=[sp,#32..60] tmp=[sp,#64] COS4=[sp,#72] */
xmp3_FDCT32:
	stmfd sp!,{r4-r11,lr}
	ldr r10,[sp,#36]	@ gb arg. Modified in this repository: load AFTER stmfd (was before, clobbering caller r10 with gb: broke stereo decode layout-dependently)
	sub sp,sp,#80
	mov r4,r0
	mov r5,r1
	mov r6,r2
	mov r7,r3
	mov r8,#0
	cmp r10,#6
	bge 1f
	rsb r8,r10,#6
	mov r10,#0
2:	cmp r10,#32
	bge 3f
	ldr r0,[r4,r10,lsl #2]
	mov r0,r0,asr r8
	str r0,[r4,r10,lsl #2]
	add r10,r10,#1
	b 2b
3:
1:
	ldr r9,=dcttab
	ldr r10,=0x5a82799a
	str r10,[sp,#72]
	@ D32FP(0,1,5,1)
	ldr r0,[r4,#0]
	ldr r1,[r4,#124]
	ldr r2,[r4,#60]
	ldr r3,[r4,#64]
	add r10,r0,r1
	sub r11,r0,r1
	ldr r1,[r9],#4
	smull ip,r0,r1,r11
	mov r0,r0,lsl #1
	add r11,r2,r3
	sub r3,r2,r3
	ldr r2,[r9],#4
	smull ip,r1,r2,r3
	mov r1,r1,lsl #5
	add r2,r10,r11
	str r2,[r4,#0]
	sub r2,r10,r11
	ldr r3,[r9]
	smull ip,r11,r3,r2
	mov r11,r11,lsl #1
	str r11,[r4,#60]
	add r2,r1,r0
	str r2,[r4,#64]
	sub r2,r0,r1
	smull ip,r1,r3,r2
	mov r1,r1,lsl #1
	str r1,[r4,#124]
	add r9,r9,#4
	@ D32FP(1,1,3,1)
	ldr r0,[r4,#4]
	ldr r1,[r4,#120]
	ldr r2,[r4,#56]
	ldr r3,[r4,#68]
	add r10,r0,r1
	sub r11,r0,r1
	ldr r1,[r9],#4
	smull ip,r0,r1,r11
	mov r0,r0,lsl #1
	add r11,r2,r3
	sub r3,r2,r3
	ldr r2,[r9],#4
	smull ip,r1,r2,r3
	mov r1,r1,lsl #3
	add r2,r10,r11
	str r2,[r4,#4]
	sub r2,r10,r11
	ldr r3,[r9]
	smull ip,r11,r3,r2
	mov r11,r11,lsl #1
	str r11,[r4,#56]
	add r2,r1,r0
	str r2,[r4,#68]
	sub r2,r0,r1
	smull ip,r1,r3,r2
	mov r1,r1,lsl #1
	str r1,[r4,#120]
	add r9,r9,#4
	@ D32FP(2,1,3,1)
	ldr r0,[r4,#8]
	ldr r1,[r4,#116]
	ldr r2,[r4,#52]
	ldr r3,[r4,#72]
	add r10,r0,r1
	sub r11,r0,r1
	ldr r1,[r9],#4
	smull ip,r0,r1,r11
	mov r0,r0,lsl #1
	add r11,r2,r3
	sub r3,r2,r3
	ldr r2,[r9],#4
	smull ip,r1,r2,r3
	mov r1,r1,lsl #3
	add r2,r10,r11
	str r2,[r4,#8]
	sub r2,r10,r11
	ldr r3,[r9]
	smull ip,r11,r3,r2
	mov r11,r11,lsl #1
	str r11,[r4,#52]
	add r2,r1,r0
	str r2,[r4,#72]
	sub r2,r0,r1
	smull ip,r1,r3,r2
	mov r1,r1,lsl #1
	str r1,[r4,#116]
	add r9,r9,#4
	@ D32FP(3,1,2,1)
	ldr r0,[r4,#12]
	ldr r1,[r4,#112]
	ldr r2,[r4,#48]
	ldr r3,[r4,#76]
	add r10,r0,r1
	sub r11,r0,r1
	ldr r1,[r9],#4
	smull ip,r0,r1,r11
	mov r0,r0,lsl #1
	add r11,r2,r3
	sub r3,r2,r3
	ldr r2,[r9],#4
	smull ip,r1,r2,r3
	mov r1,r1,lsl #2
	add r2,r10,r11
	str r2,[r4,#12]
	sub r2,r10,r11
	ldr r3,[r9]
	smull ip,r11,r3,r2
	mov r11,r11,lsl #1
	str r11,[r4,#48]
	add r2,r1,r0
	str r2,[r4,#76]
	sub r2,r0,r1
	smull ip,r1,r3,r2
	mov r1,r1,lsl #1
	str r1,[r4,#112]
	add r9,r9,#4
	@ D32FP(4,1,2,1)
	ldr r0,[r4,#16]
	ldr r1,[r4,#108]
	ldr r2,[r4,#44]
	ldr r3,[r4,#80]
	add r10,r0,r1
	sub r11,r0,r1
	ldr r1,[r9],#4
	smull ip,r0,r1,r11
	mov r0,r0,lsl #1
	add r11,r2,r3
	sub r3,r2,r3
	ldr r2,[r9],#4
	smull ip,r1,r2,r3
	mov r1,r1,lsl #2
	add r2,r10,r11
	str r2,[r4,#16]
	sub r2,r10,r11
	ldr r3,[r9]
	smull ip,r11,r3,r2
	mov r11,r11,lsl #1
	str r11,[r4,#44]
	add r2,r1,r0
	str r2,[r4,#80]
	sub r2,r0,r1
	smull ip,r1,r3,r2
	mov r1,r1,lsl #1
	str r1,[r4,#108]
	add r9,r9,#4
	@ D32FP(5,1,1,2)
	ldr r0,[r4,#20]
	ldr r1,[r4,#104]
	ldr r2,[r4,#40]
	ldr r3,[r4,#84]
	add r10,r0,r1
	sub r11,r0,r1
	ldr r1,[r9],#4
	smull ip,r0,r1,r11
	mov r0,r0,lsl #1
	add r11,r2,r3
	sub r3,r2,r3
	ldr r2,[r9],#4
	smull ip,r1,r2,r3
	mov r1,r1,lsl #1
	add r2,r10,r11
	str r2,[r4,#20]
	sub r2,r10,r11
	ldr r3,[r9]
	smull ip,r11,r3,r2
	mov r11,r11,lsl #2
	str r11,[r4,#40]
	add r2,r1,r0
	str r2,[r4,#84]
	sub r2,r0,r1
	smull ip,r1,r3,r2
	mov r1,r1,lsl #2
	str r1,[r4,#104]
	add r9,r9,#4
	@ D32FP(6,1,1,2)
	ldr r0,[r4,#24]
	ldr r1,[r4,#100]
	ldr r2,[r4,#36]
	ldr r3,[r4,#88]
	add r10,r0,r1
	sub r11,r0,r1
	ldr r1,[r9],#4
	smull ip,r0,r1,r11
	mov r0,r0,lsl #1
	add r11,r2,r3
	sub r3,r2,r3
	ldr r2,[r9],#4
	smull ip,r1,r2,r3
	mov r1,r1,lsl #1
	add r2,r10,r11
	str r2,[r4,#24]
	sub r2,r10,r11
	ldr r3,[r9]
	smull ip,r11,r3,r2
	mov r11,r11,lsl #2
	str r11,[r4,#36]
	add r2,r1,r0
	str r2,[r4,#88]
	sub r2,r0,r1
	smull ip,r1,r3,r2
	mov r1,r1,lsl #2
	str r1,[r4,#100]
	add r9,r9,#4
	@ D32FP(7,1,1,4)
	ldr r0,[r4,#28]
	ldr r1,[r4,#96]
	ldr r2,[r4,#32]
	ldr r3,[r4,#92]
	add r10,r0,r1
	sub r11,r0,r1
	ldr r1,[r9],#4
	smull ip,r0,r1,r11
	mov r0,r0,lsl #1
	add r11,r2,r3
	sub r3,r2,r3
	ldr r2,[r9],#4
	smull ip,r1,r2,r3
	mov r1,r1,lsl #1
	add r2,r10,r11
	str r2,[r4,#28]
	sub r2,r10,r11
	ldr r3,[r9]
	smull ip,r11,r3,r2
	mov r11,r11,lsl #4
	str r11,[r4,#32]
	add r2,r1,r0
	str r2,[r4,#92]
	sub r2,r0,r1
	smull ip,r1,r3,r2
	mov r1,r1,lsl #4
	str r1,[r4,#96]
	add r9,r9,#4
	@ second pass (looped x4, r11=endptr=r4+128, r10=chunk)
	add r11,r4,#128
	mov r10,r4
	4:
	ldr r1,[r10,#0]
	str r1,[sp,#0]
	ldr r1,[r10,#28]
	str r1,[sp,#28]
	ldr r1,[r10,#12]
	str r1,[sp,#12]
	ldr r1,[r10,#16]
	str r1,[sp,#16]
	ldr r0,[sp,#0]
	ldr r1,[sp,#28]
	add r2,r0,r1
	str r2,[sp,#32]
	sub r2,r0,r1
	ldr r1,[r9],#4
	smull r0,r3,r1,r2
	mov r3,r3,lsl #1
	str r3,[sp,#60]
	ldr r0,[sp,#12]
	ldr r1,[sp,#16]
	add r2,r0,r1
	str r2,[sp,#44]
	sub r2,r0,r1
	ldr r1,[r9],#4
	smull r0,r3,r1,r2
	mov r3,r3,lsl #3
	str r3,[sp,#48]
	ldr r0,[sp,#32]
	ldr r1,[sp,#44]
	add r2,r0,r1
	str r2,[sp,#0]
	sub r2,r0,r1
	ldr r1,[r9]
	smull r0,r3,r1,r2
	mov r3,r3,lsl #1
	str r3,[sp,#12]
	ldr r0,[sp,#48]
	ldr r1,[sp,#60]
	add r2,r0,r1
	str r2,[sp,#16]
	sub r2,r1,r0
	ldr r1,[r9],#4
	smull r0,r3,r1,r2
	mov r3,r3,lsl #1
	str r3,[sp,#28]
	ldr r1,[r10,#4]
	str r1,[sp,#4]
	ldr r1,[r10,#24]
	str r1,[sp,#24]
	ldr r1,[r10,#8]
	str r1,[sp,#8]
	ldr r1,[r10,#20]
	str r1,[sp,#20]
	ldr r0,[sp,#4]
	ldr r1,[sp,#24]
	add r2,r0,r1
	str r2,[sp,#36]
	sub r2,r0,r1
	ldr r1,[r9],#4
	smull r0,r3,r1,r2
	mov r3,r3,lsl #1
	str r3,[sp,#56]
	ldr r0,[sp,#8]
	ldr r1,[sp,#20]
	add r2,r0,r1
	str r2,[sp,#40]
	sub r2,r0,r1
	ldr r1,[r9],#4
	smull r0,r3,r1,r2
	mov r3,r3,lsl #1
	str r3,[sp,#52]
	ldr r0,[sp,#36]
	ldr r1,[sp,#40]
	add r2,r0,r1
	str r2,[sp,#4]
	sub r2,r0,r1
	ldr r1,[r9]
	smull r0,r3,r1,r2
	mov r3,r3,lsl #2
	str r3,[sp,#8]
	ldr r0,[sp,#52]
	ldr r1,[sp,#56]
	add r2,r0,r1
	str r2,[sp,#20]
	sub r2,r1,r0
	ldr r1,[r9],#4
	smull r0,r3,r1,r2
	mov r3,r3,lsl #2
	str r3,[sp,#24]
	ldr r0,[sp,#0]
	ldr r1,[sp,#4]
	add r2,r0,r1
	str r2,[sp,#32]
	sub r2,r0,r1
	ldr r1,[sp,#72]
	smull r0,r3,r1,r2
	mov r3,r3,lsl #1
	str r3,[sp,#36]
	ldr r0,[sp,#8]
	ldr r1,[sp,#12]
	add r2,r0,r1
	str r2,[sp,#40]
	sub r2,r1,r0
	ldr r1,[sp,#72]
	smull r0,r3,r1,r2
	mov r3,r3,lsl #1
	str r3,[sp,#44]
	ldr r0,[sp,#32]
	str r0,[r10,#0]
	ldr r0,[sp,#36]
	str r0,[r10,#4]
	ldr r0,[sp,#40]
	ldr r1,[sp,#44]
	add r2,r0,r1
	str r2,[r10,#8]
	ldr r0,[sp,#44]
	str r0,[r10,#12]
	ldr r0,[sp,#16]
	ldr r1,[sp,#20]
	add r2,r0,r1
	str r2,[sp,#48]
	sub r2,r0,r1
	ldr r1,[sp,#72]
	smull r0,r3,r1,r2
	mov r3,r3,lsl #1
	str r3,[sp,#52]
	ldr r0,[sp,#24]
	ldr r1,[sp,#28]
	add r2,r0,r1
	str r2,[sp,#56]
	sub r2,r1,r0
	ldr r1,[sp,#72]
	smull r0,r3,r1,r2
	mov r3,r3,lsl #1
	str r3,[sp,#60]
	ldr r0,[sp,#56]
	ldr r1,[sp,#60]
	add r2,r0,r1
	str r2,[sp,#56]
	ldr r0,[sp,#48]
	ldr r1,[sp,#56]
	add r2,r0,r1
	str r2,[r10,#16]
	ldr r0,[sp,#52]
	ldr r1,[sp,#60]
	add r2,r0,r1
	str r2,[r10,#20]
	ldr r0,[sp,#52]
	ldr r1,[sp,#56]
	add r2,r0,r1
	str r2,[r10,#24]
	ldr r0,[sp,#60]
	str r0,[r10,#28]
	add r10,r10,#32
	cmp r10,r11
	bne 4b
	b shuffle_start
	.ltorg
shuffle_start:
	@ shuffle sample 0
	mov r10,r6
	sub r10,r10,r7
	and r10,r10,#7
	mov r10,r10,lsl #2
	add r10,r10,#4096
	add r10,r10,r5
	tst r7,#1
	bne 5f
	add r10,r10,#4352
	5:
	ldr r0,[r4,#0]
	str r0,[r10]
	str r0,[r10,#32]
	@ shuffle samples 16..31
	mov r10,r6,lsl #2
	add r10,r10,r5
	tst r7,#1
	beq 6f
	add r10,r10,#4352
	6:
	ldr r0,[r4,#4]
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#100]
	ldr r1,[r4,#116]
	add r0,r0,r1
	str r0,[sp,#64]
	ldr r1,[r4,#68]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#36]
	ldr r1,[r4,#52]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#84]
	ldr r1,[sp,#64]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#20]
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#116]
	ldr r1,[r4,#108]
	add r0,r0,r1
	str r0,[sp,#64]
	ldr r1,[r4,#84]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#52]
	ldr r1,[r4,#44]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#76]
	ldr r1,[sp,#64]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#12]
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#108]
	ldr r1,[r4,#124]
	add r0,r0,r1
	str r0,[sp,#64]
	ldr r1,[r4,#76]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#44]
	ldr r1,[r4,#60]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#92]
	ldr r1,[sp,#64]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#28]
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#124]
	ldr r1,[r4,#92]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#60]
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#124]
	str r0,[r10]
	str r0,[r10,#32]
	@ shuffle samples 16..1
	mov r10,r6
	sub r10,r10,r7
	and r10,r10,#7
	mov r10,r10,lsl #2
	add r10,r10,#64
	add r10,r10,r5
	tst r7,#1
	bne 7f
	add r10,r10,#4352
	7:
	ldr r0,[r4,#4]
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#120]
	ldr r1,[r4,#100]
	add r0,r0,r1
	str r0,[sp,#64]
	ldr r1,[r4,#68]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#56]
	ldr r1,[r4,#36]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#88]
	ldr r1,[sp,#64]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#24]
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#104]
	ldr r1,[r4,#120]
	add r0,r0,r1
	str r0,[sp,#64]
	ldr r1,[r4,#88]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#40]
	ldr r1,[r4,#56]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#72]
	ldr r1,[sp,#64]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#8]
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#112]
	ldr r1,[r4,#104]
	add r0,r0,r1
	str r0,[sp,#64]
	ldr r1,[r4,#72]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#48]
	ldr r1,[r4,#40]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#80]
	ldr r1,[sp,#64]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#16]
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#96]
	ldr r1,[r4,#112]
	add r0,r0,r1
	str r0,[sp,#64]
	ldr r1,[r4,#80]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#32]
	ldr r1,[r4,#48]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	ldr r0,[r4,#64]
	ldr r1,[sp,#64]
	add r0,r0,r1
	str r0,[r10]
	str r0,[r10,#32]
	@ es clip (rare)
	cmp r8,#0
	beq 9f
	mov r0,#31
	sub r0,r0,r8
	mov r9,#1
	mov r9,r9,lsl r0
	sub r9,r9,#1
	mov r0,#31
	sub r0,r0,r8
	mov r11,r0
	mov r10,r6
	sub r10,r10,r7
	and r10,r10,#7
	mov r10,r10,lsl #2
	add r10,r10,#4096
	add r10,r10,r5
	tst r7,#1
	bne 8f
	add r10,r10,#4352
	8:
	ldr r0,[r10]
	mov r1,r0,asr #31
	mov r2,r0,asr r11
	cmp r1,r2
	beq 21f
	eor r0,r1,r9
	21:
	mov r0,r0,lsl r8
	str r0,[r10]
	str r0,[r10,#32]
	mov r10,r6,lsl #2
	add r10,r10,r5
	tst r7,#1
	beq 22f
	add r10,r10,#4352
	22:
	mov ip,#16
	23:
	ldr r0,[r10]
	mov r1,r0,asr #31
	mov r2,r0,asr r11
	cmp r1,r2
	beq 20f
	eor r0,r1,r9
	20:
	mov r0,r0,lsl r8
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	subs ip,ip,#1
	bne 23b
	mov r10,r6
	sub r10,r10,r7
	and r10,r10,#7
	mov r10,r10,lsl #2
	add r10,r10,#64
	add r10,r10,r5
	tst r7,#1
	bne 24f
	add r10,r10,#4352
	24:
	mov ip,#16
	25:
	ldr r0,[r10]
	mov r1,r0,asr #31
	mov r2,r0,asr r11
	cmp r1,r2
	beq 20f
	eor r0,r1,r9
	20:
	mov r0,r0,lsl r8
	str r0,[r10]
	str r0,[r10,#32]
	add r10,r10,#256
	subs ip,ip,#1
	bne 25b
	9:
	add sp,sp,#80
	ldmfd sp!,{r4-r11,pc}
		.ltorg
	.section .rodata,"a",%progbits
	.align 2
dcttab:
	.word 0x4013c251,0x518522fb,0x404f4672,0x40b345bd,0x6d0b20cf,0x42e13c10,0x41fa2d6d,0x41d95790
	.word 0x48919f44,0x43f93421,0x5efc8d96,0x52cb0e63,0x46cc1bc4,0x4ad81a97,0x64e2402e,0x4a9d9cf0
	.word 0x7c7d1db3,0x43e224a9,0x4fae3711,0x6b6bcf26,0x6e3c92c1,0x56601ea7,0x5f4cf6eb,0x519e4e04
	.word 0x4140fb46,0x52036742,0x4545e9ef,0x4cf8de88,0x73326bbf,0x539eba45,0xbebf04ba,0xadfc98be
	.word 0x4545e9ef,0xb3072178,0x8ccd9441,0x539eba45,0x4140fb46,0x52036742,0x4545e9ef,0x4cf8de88
	.word 0x73326bbf,0x539eba45,0xbebf04ba,0xadfc98be,0x4545e9ef,0xb3072178,0x8ccd9441,0x539eba45

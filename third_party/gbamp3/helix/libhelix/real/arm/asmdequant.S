/* Modified in this repository: hand-written ARM assembly DequantBlock
 * for GBAmp3 (replaces the C version in dqchan.c; identical
 * fixed-point arithmetic). Runs from IWRAM. */
	.syntax unified
	.cpu arm7tdmi
	.arm
	.section .iwram,"ax",%progbits
	.global DequantBlock
	.type DequantBlock,%function
/* args: r0=inbuf r1=outbuf r2=num r3=scale
   regs: r4=in r5=out r6=num r7=work/scale/shift r8=scalef r9=scalei r10=tab16 r11=mask
   stack (sub sp,#20): tab4=[sp,#0..12] sx=[sp,#16] */
DequantBlock:
	stmfd sp!,{r4-r11,lr}
	sub sp,sp,#20
	mov r4,r0
	mov r5,r1
	mov r6,r2
	mov r7,r3
	and r0,r3,#3
	ldr r10,=pow43_14
	add r10,r10,r0,lsl #6
	ldr r1,=pow14
	ldr r8,[r1,r0,lsl #2]
	mov r9,r3,asr #2
	cmp r9,#31
	movgt r9,#31
	add r2,r9,#3
	cmp r2,#31
	movgt r2,#31
	cmp r2,#0
	movlt r2,#0
	mov r3,#0
	str r3,[sp,#0]
	ldr r3,[r10,#4]
	mov r3,r3,asr r2
	str r3,[sp,#4]
	ldr r3,[r10,#8]
	mov r3,r3,asr r2
	str r3,[sp,#8]
	ldr r3,[r10,#12]
	mov r3,r3,asr r2
	str r3,[sp,#12]
	mov r11,#0
.Lloop:
	ldr r3,[r4],#4
	str r3,[sp,#16]
	bic r0,r3,#0x80000000
	cmp r0,#4
	blo .Lsmall4
	cmp r0,#16
	blo .Lsmall16
	cmp r0,#64
	blo .Lmid
	mov r0,r0,lsl #17
	mov r7,#0
	cmp r0,#0x08000000
	bge .Lnorm1
	mov r0,r0,lsl #4
	add r7,r7,#4
.Lnorm1:
	cmp r0,#0x20000000
	bge .Lnorm2
	mov r0,r0,lsl #2
	add r7,r7,#2
.Lnorm2:
	cmp r0,#0x40000000
	bge .Lnorm3
	mov r0,r0,lsl #1
	add r7,r7,#1
.Lnorm3:
	ldr r1,=0x5a82799a
	cmp r0,r1
	ldr r2,=poly43lo
	ldrge r2,=poly43hi
	ldr r3,[r2,#0]
	smull ip,r1,r3,r0
	ldr r3,[r2,#4]
	add r1,r1,r3
	smull ip,r3,r1,r0
	ldr r1,[r2,#8]
	add r3,r3,r1
	smull ip,r1,r3,r0
	ldr r3,[r2,#12]
	add r1,r1,r3
	smull ip,r3,r1,r0
	ldr r1,[r2,#16]
	add r3,r3,r1
	ldr r0,=pow2frac
	ldr r1,[r0,r7,lsl #2]
	smull ip,r2,r3,r1
	mov r2,r2,lsl #3
	smull ip,r3,r2,r8
	ldr r1,=pow2exp
	ldr r1,[r1,r7,lsl #2]
	sub r7,r9,r1
	b .Lintscale
.Lmid:
	sub r0,r0,#16
	ldr r1,=pow43
	ldr r3,[r1,r0,lsl #2]
	smull ip,r2,r3,r8
	mov r3,r2
	sub r7,r9,#3
	b .Lintscale
.Lsmall16:
	ldr r3,[r10,r0,lsl #2]
	cmp r9,#0
	bge .Ls16r
	rsb r2,r9,#0
	mov r3,r3,lsl r2
	b .Lstore
.Ls16r:
	mov r3,r3,asr r9
	b .Lstore
.Lsmall4:
	ldr r3,[sp,r0,lsl #2]
	b .Lstore
.Lintscale:
	cmp r7,#0
	bge .Lshr
	rsb r7,r7,#0
	ldr r2,=0x7fffffff
	mov r2,r2,asr r7
	cmp r3,r2
	ble .Lshl
	ldr r3,=0x7fffffff
	b .Lstore
.Lshl:
	mov r3,r3,lsl r7
	b .Lstore
.Lshr:
	mov r3,r3,asr r7
.Lstore:
	orr r11,r11,r3
	ldr r0,[sp,#16]
	cmp r0,#0
	rsblt r3,r3,#0
	str r3,[r5],#4
	subs r6,r6,#1
	bne .Lloop
	mov r0,r11
	add sp,sp,#20
	ldmfd sp!,{r4-r11,pc}
	.ltorg

/* Modified in this repository; see Git history for details. */
/* Assembly threaded interpreter core for the 6507 (see HANDOFF.md).
 *
 * Registers: r4 = &a26_cpu_state, r5 = PC, r6 = A, r7 = X, r8 = Y,
 * r9 = SP, r10 = theRom, r11 = theRam. Flags and clocks stay in the
 * memory struct at the same offsets the C core used, so harness gate
 * sampling (which reads PC/clocks/registers from IWRAM) sees baseline
 * values: registers sync to memory at every loop head and PC before
 * every decWrite call; clkcount is stored by handlers at the same
 * source points the C cases assigned it. */
	.syntax unified
	.thumb
	.section .iwram,"ax",%progbits
	.global mainloop
	.thumb_func
	.extern init_hardware, tv_on, do_screen, atari_menu
	.extern exec_slow_op, load_exec_operand, decRead, decWrite, hotspot_fetch, a26_spin_add
	.extern a26_cpu_state, theRom, theRam, beam_offset, beam_origin

/* a26_cpu_state offsets */
	.equ ST_PC, 0
	.equ ST_A, 2
	.equ ST_X, 3
	.equ ST_Y, 4
	.equ ST_SP, 5
	.equ ST_CLK, 8
	.equ ST_CLKC, 12
	.equ ST_ZERO, 16
	.equ ST_SIGN, 20
	.equ ST_CARRY, 24
	.equ ST_OVF, 28
	.equ ST_DEC, 32
	.equ ST_BRK, 36
	.equ ST_INT, 40


/* Sync register-resident guest state to a26_cpu_state. Required before
 * any C call that can observe CPU state (decRead/decWrite via beam/timer
 * paths, do_screen/menu at edges, exec_slow_op, ADC/SBC helpers reading
 * AC). Cheap paths (implied/branch/immediate handlers) skip it entirely.
 * Scratch is r2 (dead at every call site); r0/r1 args are preserved. */
	.macro SYNC_REGS
	strh r5, [r4, #ST_PC]
	strb r6, [r4, #ST_A]
	strb r7, [r4, #ST_X]
	mov r2, r8
	strb r2, [r4, #ST_Y]
	mov r2, r9
	strb r2, [r4, #ST_SP]
	.endm

mainloop:
	push {r4-r7, lr}
	sub sp, #16
	mov r12, r8
	mov r0, r12
	str r0, [sp, #0]
	mov r12, r9
	mov r0, r12
	str r0, [sp, #4]
	mov r12, r10
	mov r0, r12
	str r0, [sp, #8]
	mov r12, r11
	mov r0, r12
	str r0, [sp, #12]
	bl init_hardware
	bl tv_on
	ldr r4, =a26_cpu_state
	movs r0, #1
	str r0, [r4, #ST_ZERO]
	movs r0, #0
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_CARRY]
	str r0, [r4, #ST_OVF]
	str r0, [r4, #ST_DEC]
	str r0, [r4, #ST_BRK]
	str r0, [r4, #ST_INT]
	movs r0, #0xFF
	strb r0, [r4, #ST_SP]
	ldrh r5, [r4, #ST_PC]
	ldrb r6, [r4, #ST_A]
	ldrb r7, [r4, #ST_X]
	ldrb r0, [r4, #ST_Y]
	mov r8, r0
	ldrb r0, [r4, #ST_SP]
	mov r9, r0
	ldr r0, =theRom
	mov r10, r0
	ldr r0, =theRam
	mov r11, r0
	ldr r0, =asm_menu_poll
	movs r1, #0
	str r1, [r0]
	b .Lhead

.Lhead:
	ldr r1, =beam_offset
	ldr r0, [r1]
	ldr r2, [r4, #ST_CLKC]
	movs r3, r2
	lsls r3, #1
	adds r2, r2, r3
	adds r0, r0, r2
	cmp r0, #0
	blt .Lfast
	ldr r2, =beam_origin
	ldr r2, [r2]
	cmp r2, #0
	bge .Lmenu_keys
	ldr r2, =asm_menu_poll
	ldr r3, [r2]
	adds r3, #1
	str r3, [r2]
	movs r1, #63
	ands r3, r3, r1
	bne .Ldo_screen
.Lmenu_keys:
	ldr r0, =0x04000130
	ldr r0, [r0]
	mvns r0, r0
	movs r1, #0x80
	lsls r1, #2
	tst r0, r1
	beq .Ldo_screen
	SYNC_REGS
	bl atari_menu
	cmp r0, #0
	beq .Lcont
	b .Lexit
.Lcont:
.Ldo_screen:
	ldr r0, [r4, #ST_CLKC]
	SYNC_REGS
	bl do_screen
	ldr r1, =spin_state
	movs r2, #0
	str r2, [r1, #8]
	b .Lfetch
.Lfast:
	ldr r1, =beam_offset
	str r0, [r1]
.Lfetch:
	movs r1, r5
	movs r0, #0xFF
	lsls r0, #5
	ands r1, r0
	cmp r1, r0
	beq .Lfetch_hotspot
	movs r0, r5
	movs r1, r0
	lsls r1, #19
	bpl .Lfetch_ram
	mov r2, r10
	ldr r1, =0xFFF
	ands r0, r0, r1
	ldrb r3, [r2, r0]
	b .Ldispatch
.Lfetch_ram:
	mov r2, r11
	movs r1, #0x7F
	ands r0, r0, r1
	ldrb r3, [r2, r0]
.Lfetch_hotspot:
	movs r0, r5
	ldr r1, =0xFFF
	ands r0, r0, r1
	bl hotspot_fetch
	movs r3, r0
.Ldispatch:
	movs r0, r3
	lsls r0, #2
	ldr r1, =asm_dispatch
	ldr r1, [r1, r0]
	mov pc, r1

/* Slow path: sync already done at head; run one C instruction. */
slow_stub:
	movs r0, r3
	SYNC_REGS
	bl exec_slow_op
	ldrh r5, [r4, #ST_PC]
	ldrb r6, [r4, #ST_A]
	ldrb r7, [r4, #ST_X]
	ldrb r0, [r4, #ST_Y]
	mov r8, r0
	ldrb r0, [r4, #ST_SP]
	mov r9, r0
	b .Lbottom


	.ltorg
.Lbottom:
	ldr r0, [r4, #ST_CLKC]
	ldr r1, [r4, #ST_CLK]
	adds r1, r1, r0
	str r1, [r4, #ST_CLK]
	b .Lhead

.Lexit:
	SYNC_REGS
	ldr r0, [sp, #12]
	mov r11, r0
	ldr r0, [sp, #8]
	mov r10, r0
	ldr r0, [sp, #4]
	mov r9, r0
	ldr r0, [sp, #0]
	mov r8, r0
	add sp, #16
	pop {r4-r7, pc}

	.ltorg


	.ltorg
/* ---- Group G: jumps, stack ops, memory RMW ---- */
/* window read: r0 = fast_exec_read(r0) */
h_fast_read:
	movs r1, r0
	lsls r1, #19
	bmi 1f
	mov r2, r11
	movs r1, #0x7F
	ands r0, r1
	ldrb r0, [r2, r0]
	bx lr
1:	mov r2, r10
	ldr r1, =0xFFF
	ands r0, r0, r1
	ldrb r0, [r2, r0]
	bx lr
/* PUSH: r1 = value; decWrite(SP+0x100, value); SP-- */
h_pull:
	push {lr}
	mov r0, r9
	adds r0, #1
	mov r9, r0
	movs r2, #1
	lsls r2, #8
	adds r0, r2
	SYNC_REGS
	bl decRead
	pop {pc}
/* GET_SR reconstruction -> r0 */
h_getsr:
	movs r0, #0x20
	ldr r1, [r4, #ST_SIGN]
	movs r2, #0x80
	ands r1, r2
	orrs r0, r1
	ldr r1, [r4, #ST_ZERO]
	cmp r1, #0
	bne 1f
	movs r1, #2
	orrs r0, r1
1:	ldr r1, [r4, #ST_CARRY]
	cmp r1, #0
	beq 2f
	movs r1, #1
	orrs r0, r1
2:	ldr r1, [r4, #ST_OVF]
	cmp r1, #0
	beq 3f
	movs r1, #0x40
	orrs r0, r1
3:	ldr r1, [r4, #ST_DEC]
	cmp r1, #0
	beq 4f
	movs r1, #8
	orrs r0, r1
4:	ldr r1, [r4, #ST_BRK]
	cmp r1, #0
	beq 5f
	movs r1, #0x10
	orrs r0, r1
5:	ldr r1, [r4, #ST_INT]
	cmp r1, #0
	beq 6f
	movs r1, #4
	orrs r0, r1
6:	bx lr
/* SET_SR: r0 = byte -> flag fields (clobbers r1,r2,r3) */
h_setsr:
	movs r1, r0
	movs r2, #0x80
	ands r2, r1
	str r2, [r4, #ST_SIGN]
	movs r2, r1
	movs r3, #2
	ands r2, r3
	cmp r2, #0
	bne 1f
	movs r2, #1
	b 2f
1:	movs r2, #0
2:	str r2, [r4, #ST_ZERO]
	movs r2, #1
	ands r2, r1
	str r2, [r4, #ST_CARRY]
	movs r2, #4
	ands r2, r1
	str r2, [r4, #ST_INT]
	movs r2, #8
	ands r2, r1
	str r2, [r4, #ST_DEC]
	movs r2, #0x40
	ands r2, r1
	str r2, [r4, #ST_OVF]
	movs r2, #0x10
	ands r2, r1
	str r2, [r4, #ST_BRK]
	bx lr
h_jmp_abs:	/* 4C */
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r5, r0
	movs r0, #3
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_jmp_ind:	/* 6C: NMOS page-wrap bug */
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r3, r0
	bl h_fast_read
	movs r1, r0
	movs r0, r3
	movs r2, #0xFF
	ands r0, r2
	movs r2, #1
	lsls r2, #8
	orrs r0, r2
	bl h_fast_read
	lsls r0, #8
	orrs r0, r1
	movs r5, r0
	movs r0, #5
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_jsr:	/* 20 */
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r3, r0
	push {r3}
	adds r5, #2
	movs r1, r5
	lsrs r1, #8
	mov r0, r9
	movs r2, #1
	lsls r2, #8
	adds r0, r2
	SYNC_REGS
	bl decWrite
	mov r0, r9
	subs r0, #1
	mov r9, r0
	movs r1, r5
	movs r2, #0xFF
	ands r1, r2
	mov r0, r9
	movs r2, #1
	lsls r2, #8
	adds r0, r2
	SYNC_REGS
	bl decWrite
	mov r0, r9
	subs r0, #1
	mov r9, r0
	pop {r3}
	movs r5, r3
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_rts:	/* 60 */
	adds r5, #1
	bl h_pull
	movs r3, r0
	push {r3}
	bl h_pull
	pop {r3}
	lsls r0, #8
	orrs r0, r3
	adds r0, #1
	movs r5, r0
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_rti:	/* 40 */
	adds r5, #1
	bl h_pull
	bl h_setsr
	bl h_pull
	movs r3, r0
	push {r3}
	bl h_pull
	pop {r3}
	lsls r0, #8
	orrs r0, r3
	movs r5, r0
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_brk:	/* 00 */
	adds r5, #2
	movs r0, #1
	str r0, [r4, #ST_BRK]
	movs r1, r5
	lsrs r1, #8
	mov r0, r9
	movs r2, #1
	lsls r2, #8
	adds r0, r2
	SYNC_REGS
	bl decWrite
	mov r0, r9
	subs r0, #1
	mov r9, r0
	movs r1, r5
	movs r2, #0xFF
	ands r1, r2
	mov r0, r9
	movs r2, #1
	lsls r2, #8
	adds r0, r2
	SYNC_REGS
	bl decWrite
	mov r0, r9
	subs r0, #1
	mov r9, r0
	bl h_getsr
	movs r1, r0
	mov r0, r9
	movs r2, #1
	lsls r2, #8
	adds r0, r2
	SYNC_REGS
	bl decWrite
	mov r0, r9
	subs r0, #1
	mov r9, r0
	movs r0, #1
	str r0, [r4, #ST_INT]
	movs r0, #0xFE
	lsls r0, #8
	bl h_fast_read
	movs r3, r0
	movs r0, #0xFF
	lsls r0, #8
	bl h_fast_read
	lsls r0, #8
	orrs r0, r3
	movs r5, r0
	movs r0, #7
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_pha:	/* 48 */
	adds r5, #1
	ldr r2, =beamadj
	movs r3, #5
	str r3, [r2]
	movs r1, r6
	mov r0, r9
	movs r2, #1
	lsls r2, #8
	adds r0, r2
	SYNC_REGS
	bl decWrite
	mov r0, r9
	subs r0, #1
	mov r9, r0
	ldr r2, =beamadj
	movs r3, #0
	str r3, [r2]
	movs r0, #3
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_php:	/* 08 */
	adds r5, #1
	bl h_getsr
	movs r1, r0
	movs r2, #0xEF
	ands r1, r2
	mov r0, r9
	movs r2, #1
	lsls r2, #8
	adds r0, r2
	SYNC_REGS
	bl decWrite
	mov r0, r9
	subs r0, #1
	mov r9, r0
	movs r0, #3
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_pla:	/* 68 */
	adds r5, #1
	bl h_pull
	movs r6, r0
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r0, #4
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_plp:	/* 28 */
	adds r5, #1
	bl h_pull
	bl h_setsr
	movs r0, #4
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
	.ltorg
h_asl_zp:
	movs r0, r5
	adds r0, #1
	SYNC_REGS
	bl decRead
	movs r3, r0
	push {r3}
	bl h_load_sum
	pop {r3}
	movs r1, r0
	lsrs r1, #7
	str r1, [r4, #ST_CARRY]
	lsls r0, #1
	movs r1, #0xFF
	ands r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #2
	movs r0, #5
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_lsr_zp:
	movs r0, r5
	adds r0, #1
	SYNC_REGS
	bl decRead
	movs r3, r0
	push {r3}
	bl h_load_sum
	pop {r3}
	movs r1, r0
	movs r2, #1
	ands r1, r2
	str r1, [r4, #ST_CARRY]
	lsrs r0, #1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #2
	movs r0, #5
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_rol_zp:
	movs r0, r5
	adds r0, #1
	SYNC_REGS
	bl decRead
	movs r3, r0
	push {r3}
	bl h_load_sum
	pop {r3}
	movs r1, r0
	lsls r1, #1
	ldr r2, [r4, #ST_CARRY]
	cmp r2, #0
	beq 1f
	adds r1, #1
1:	cmp r1, #0xFF
	bhi 2f
	movs r2, #0
	b 3f
2:	movs r2, #1
3:	str r2, [r4, #ST_CARRY]
	movs r2, #0xFF
	ands r1, r2
	movs r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #2
	movs r0, #5
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_ror_zp:
	movs r0, r5
	adds r0, #1
	SYNC_REGS
	bl decRead
	movs r3, r0
	push {r3}
	bl h_load_sum
	pop {r3}
	movs r1, r0
	ldr r2, [r4, #ST_CARRY]
	cmp r2, #0
	beq 1f
	movs r2, #1
	lsls r2, #8
	orrs r1, r2
1:	movs r2, #1
	ands r2, r1
	str r2, [r4, #ST_CARRY]
	lsrs r1, #1
	movs r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #2
	movs r0, #5
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_inc_zp:
	movs r0, r5
	adds r0, #1
	SYNC_REGS
	bl decRead
	movs r3, r0
	push {r3}
	bl h_load_sum
	pop {r3}
	adds r0, #1
	movs r1, #0xFF
	ands r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #2
	movs r0, #5
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_dec_zp:
	movs r0, r5
	adds r0, #1
	SYNC_REGS
	bl decRead
	movs r3, r0
	push {r3}
	bl h_load_sum
	pop {r3}
	movs r1, #0xFF
	subs r0, #1
	ands r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #2
	movs r0, #5
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_asl_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r3, r0
	push {r3}
	SYNC_REGS
	bl decRead
	pop {r3}
	movs r1, r0
	lsrs r1, #7
	str r1, [r4, #ST_CARRY]
	lsls r0, #1
	movs r1, #0xFF
	ands r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #3
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_lsr_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r3, r0
	push {r3}
	SYNC_REGS
	bl decRead
	pop {r3}
	movs r1, r0
	movs r2, #1
	ands r1, r2
	str r1, [r4, #ST_CARRY]
	lsrs r0, #1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #3
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_rol_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r3, r0
	push {r3}
	SYNC_REGS
	bl decRead
	pop {r3}
	movs r1, r0
	lsls r1, #1
	ldr r2, [r4, #ST_CARRY]
	cmp r2, #0
	beq 1f
	adds r1, #1
1:	cmp r1, #0xFF
	bhi 2f
	movs r2, #0
	b 3f
2:	movs r2, #1
3:	str r2, [r4, #ST_CARRY]
	movs r2, #0xFF
	ands r1, r2
	movs r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #3
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_ror_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r3, r0
	push {r3}
	SYNC_REGS
	bl decRead
	pop {r3}
	movs r1, r0
	ldr r2, [r4, #ST_CARRY]
	cmp r2, #0
	beq 1f
	movs r2, #1
	lsls r2, #8
	orrs r1, r2
1:	movs r2, #1
	ands r2, r1
	str r2, [r4, #ST_CARRY]
	lsrs r1, #1
	movs r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #3
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_inc_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r3, r0
	push {r3}
	SYNC_REGS
	bl decRead
	pop {r3}
	adds r0, #1
	movs r1, #0xFF
	ands r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #3
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_dec_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r3, r0
	push {r3}
	SYNC_REGS
	bl decRead
	pop {r3}
	movs r1, #0xFF
	subs r0, #1
	ands r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #3
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_asl_zpx:
	bl h_fetch1
	adds r0, r7
	movs r3, r0
	push {r3}
	bl h_load_sum
	pop {r3}
	movs r1, r0
	lsrs r1, #7
	str r1, [r4, #ST_CARRY]
	lsls r0, #1
	movs r1, #0xFF
	ands r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #2
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_lsr_zpx:
	bl h_fetch1
	adds r0, r7
	movs r3, r0
	push {r3}
	bl h_load_sum
	pop {r3}
	movs r1, r0
	movs r2, #1
	ands r1, r2
	str r1, [r4, #ST_CARRY]
	lsrs r0, #1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #2
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_rol_zpx:
	bl h_fetch1
	adds r0, r7
	movs r3, r0
	push {r3}
	bl h_load_sum
	pop {r3}
	movs r1, r0
	lsls r1, #1
	ldr r2, [r4, #ST_CARRY]
	cmp r2, #0
	beq 1f
	adds r1, #1
1:	cmp r1, #0xFF
	bhi 2f
	movs r2, #0
	b 3f
2:	movs r2, #1
3:	str r2, [r4, #ST_CARRY]
	movs r2, #0xFF
	ands r1, r2
	movs r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #2
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_ror_zpx:
	bl h_fetch1
	adds r0, r7
	movs r3, r0
	push {r3}
	bl h_load_sum
	pop {r3}
	movs r1, r0
	ldr r2, [r4, #ST_CARRY]
	cmp r2, #0
	beq 1f
	movs r2, #1
	lsls r2, #8
	orrs r1, r2
1:	movs r2, #1
	ands r2, r1
	str r2, [r4, #ST_CARRY]
	lsrs r1, #1
	movs r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #2
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_inc_zpx:
	bl h_fetch1
	adds r0, r7
	movs r3, r0
	push {r3}
	bl h_load_sum
	pop {r3}
	adds r0, #1
	movs r1, #0xFF
	ands r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #2
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_dec_zpx:
	bl h_fetch1
	adds r0, r7
	movs r3, r0
	push {r3}
	bl h_load_sum
	pop {r3}
	movs r1, #0xFF
	subs r0, #1
	ands r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #2
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_asl_absx:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	adds r0, r7
	lsls r0, #16
	lsrs r0, #16
	movs r3, r0
	push {r3}
	SYNC_REGS
	bl decRead
	pop {r3}
	movs r1, r0
	lsrs r1, #7
	str r1, [r4, #ST_CARRY]
	lsls r0, #1
	movs r1, #0xFF
	ands r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #3
	movs r0, #7
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_lsr_absx:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	adds r0, r7
	lsls r0, #16
	lsrs r0, #16
	movs r3, r0
	push {r3}
	SYNC_REGS
	bl decRead
	pop {r3}
	movs r1, r0
	movs r2, #1
	ands r1, r2
	str r1, [r4, #ST_CARRY]
	lsrs r0, #1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #3
	movs r0, #7
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_rol_absx:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	adds r0, r7
	lsls r0, #16
	lsrs r0, #16
	movs r3, r0
	push {r3}
	SYNC_REGS
	bl decRead
	pop {r3}
	movs r1, r0
	lsls r1, #1
	ldr r2, [r4, #ST_CARRY]
	cmp r2, #0
	beq 1f
	adds r1, #1
1:	cmp r1, #0xFF
	bhi 2f
	movs r2, #0
	b 3f
2:	movs r2, #1
3:	str r2, [r4, #ST_CARRY]
	movs r2, #0xFF
	ands r1, r2
	movs r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #3
	movs r0, #7
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_ror_absx:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	adds r0, r7
	lsls r0, #16
	lsrs r0, #16
	movs r3, r0
	push {r3}
	SYNC_REGS
	bl decRead
	pop {r3}
	movs r1, r0
	ldr r2, [r4, #ST_CARRY]
	cmp r2, #0
	beq 1f
	movs r2, #1
	lsls r2, #8
	orrs r1, r2
1:	movs r2, #1
	ands r2, r1
	str r2, [r4, #ST_CARRY]
	lsrs r1, #1
	movs r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #3
	movs r0, #7
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_inc_absx:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	adds r0, r7
	lsls r0, #16
	lsrs r0, #16
	movs r3, r0
	push {r3}
	SYNC_REGS
	bl decRead
	pop {r3}
	adds r0, #1
	movs r1, #0xFF
	ands r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #3
	movs r0, #7
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_dec_absx:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	adds r0, r7
	lsls r0, #16
	lsrs r0, #16
	movs r3, r0
	push {r3}
	SYNC_REGS
	bl decRead
	pop {r3}
	movs r1, #0xFF
	subs r0, #1
	ands r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	movs r1, r0
	movs r0, r3
	SYNC_REGS
	bl decWrite
	adds r5, #3
	movs r0, #7
	str r0, [r4, #ST_CLKC]
	bl .Lbottom

	.ltorg

/* ---- Group H: ADC/SBC (ALU body in C helpers, exact decimal paths) ---- */
h_adc_imm:
	bl h_fetch1
	movs r1, #2
	str r1, [r4, #ST_CLKC]
	SYNC_REGS
	bl a26_adc_op
	movs r6, r0
	adds r5, #2
	bl .Lbottom
h_sbc_imm:
	bl h_fetch1
	movs r1, #2
	str r1, [r4, #ST_CLKC]
	SYNC_REGS
	bl a26_sbc_op
	movs r6, r0
	adds r5, #2
	bl .Lbottom
h_adc_zp:
	bl h_fetch1
	SYNC_REGS
	bl decRead
	movs r1, #3
	str r1, [r4, #ST_CLKC]
	SYNC_REGS
	bl a26_adc_op
	movs r6, r0
	adds r5, #2
	bl .Lbottom
h_sbc_zp:
	bl h_fetch1
	SYNC_REGS
	bl decRead
	movs r1, #3
	str r1, [r4, #ST_CLKC]
	SYNC_REGS
	bl a26_sbc_op
	movs r6, r0
	adds r5, #2
	bl .Lbottom
h_adc_zpx:
	bl h_fetch1
	adds r0, r7
	SYNC_REGS
	bl decRead
	movs r1, #4
	str r1, [r4, #ST_CLKC]
	SYNC_REGS
	bl a26_adc_op
	movs r6, r0
	adds r5, #2
	bl .Lbottom
h_sbc_zpx:
	bl h_fetch1
	adds r0, r7
	SYNC_REGS
	bl decRead
	movs r1, #4
	str r1, [r4, #ST_CLKC]
	SYNC_REGS
	bl a26_sbc_op
	movs r6, r0
	adds r5, #2
	bl .Lbottom
h_adc_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	SYNC_REGS
	bl decRead
	movs r1, #4
	str r1, [r4, #ST_CLKC]
	SYNC_REGS
	bl a26_adc_op
	movs r6, r0
	adds r5, #3
	bl .Lbottom
h_sbc_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	SYNC_REGS
	bl decRead
	movs r1, #4
	str r1, [r4, #ST_CLKC]
	SYNC_REGS
	bl a26_sbc_op
	movs r6, r0
	adds r5, #3
	bl .Lbottom
h_adc_absx:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	movs r2, r7
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #4
	b 2f
1:	movs r2, #5
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	str r2, [r4, #ST_CLKC]
	SYNC_REGS
	bl a26_adc_op
	movs r6, r0
	adds r5, #3
	bl .Lbottom
h_sbc_absx:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	movs r2, r7
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #4
	b 2f
1:	movs r2, #5
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	str r2, [r4, #ST_CLKC]
	SYNC_REGS
	bl a26_sbc_op
	movs r6, r0
	adds r5, #3
	bl .Lbottom
h_adc_absy:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	mov r2, r8
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #4
	b 2f
1:	movs r2, #5
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	str r2, [r4, #ST_CLKC]
	SYNC_REGS
	bl a26_adc_op
	movs r6, r0
	adds r5, #3
	bl .Lbottom
h_sbc_absy:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	mov r2, r8
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #4
	b 2f
1:	movs r2, #5
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	str r2, [r4, #ST_CLKC]
	SYNC_REGS
	bl a26_sbc_op
	movs r6, r0
	adds r5, #3
	bl .Lbottom
h_adc_izx:
	bl h_fetch1
	adds r0, r7
	movs r1, #0xFF
	ands r0, r1
	bl h_ptr_zp
	SYNC_REGS
	bl decRead
	movs r1, #6
	str r1, [r4, #ST_CLKC]
	SYNC_REGS
	bl a26_adc_op
	movs r6, r0
	adds r5, #2
	bl .Lbottom
h_sbc_izx:
	bl h_fetch1
	adds r0, r7
	movs r1, #0xFF
	ands r0, r1
	bl h_ptr_zp
	SYNC_REGS
	bl decRead
	movs r1, #6
	str r1, [r4, #ST_CLKC]
	SYNC_REGS
	bl a26_sbc_op
	movs r6, r0
	adds r5, #2
	bl .Lbottom
h_adc_izy:
	bl h_fetch1
	bl h_ptr_zp
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	mov r2, r8
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #5
	b 2f
1:	movs r2, #6
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	str r2, [r4, #ST_CLKC]
	SYNC_REGS
	bl a26_adc_op
	movs r6, r0
	adds r5, #2
	bl .Lbottom
h_sbc_izy:
	bl h_fetch1
	bl h_ptr_zp
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	mov r2, r8
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #5
	b 2f
1:	movs r2, #6
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	str r2, [r4, #ST_CLKC]
	SYNC_REGS
	bl a26_sbc_op
	movs r6, r0
	adds r5, #2
	bl .Lbottom

/* ---- Group A: implied ops (no memory operand) ---- */
h_tax:	/* AA: X = A, NZ from A */
	movs r7, r6
	str r6, [r4, #ST_SIGN]
	str r6, [r4, #ST_ZERO]
	b h_a1
h_txa:	/* 8A: A = X, NZ from X */
	movs r6, r7
	str r7, [r4, #ST_SIGN]
	str r7, [r4, #ST_ZERO]
	b h_a1
h_tay:	/* A8: Y = A, NZ from A */
	mov r8, r6
	str r6, [r4, #ST_SIGN]
	str r6, [r4, #ST_ZERO]
	b h_a1
h_tya:	/* 98: A = Y, NZ from Y */
	mov r0, r8
	movs r6, r0
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	b h_a1
h_tsx:	/* BA: X = SP, NZ from SP */
	mov r7, r9
	str r7, [r4, #ST_SIGN]
	str r7, [r4, #ST_ZERO]
	b h_a1
h_txs:	/* 9A: SP = X, no flags */
	mov r9, r7
	b h_a1
h_inx:	/* E8: X++, NZ */
	adds r7, #1
	movs r0, #0xFF
	ands r7, r0
	str r7, [r4, #ST_SIGN]
	str r7, [r4, #ST_ZERO]
	b h_a1
h_iny:	/* C8: Y++, NZ */
	mov r0, r8
	adds r0, #1
	movs r1, #0xFF
	ands r0, r1
	mov r8, r0
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	b h_a1
h_dex:	/* CA: X--, NZ */
	movs r0, #0xFF
	subs r7, #1
	ands r7, r0
	str r7, [r4, #ST_SIGN]
	str r7, [r4, #ST_ZERO]
	b h_a1
h_dey:	/* 88: Y--, NZ */
	mov r0, r8
	subs r0, #1
	movs r1, #0xFF
	ands r0, r1
	mov r8, r0
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	b h_a1
h_clc:	/* 18: C = 0 */
	movs r0, #0
	str r0, [r4, #ST_CARRY]
	b h_a1
h_sec:	/* 38: C = 1 */
	movs r0, #1
	str r0, [r4, #ST_CARRY]
	b h_a1
h_cli:	/* 58: I = 0 */
	movs r0, #0
	str r0, [r4, #ST_INT]
	b h_a1
h_sei:	/* 78: I = 1 */
	movs r0, #1
	str r0, [r4, #ST_INT]
	b h_a1
h_cld:	/* D8: D = 0 */
	movs r0, #0
	str r0, [r4, #ST_DEC]
	b h_a1
h_sed:	/* F8: D = 1 */
	movs r0, #1
	str r0, [r4, #ST_DEC]
	b h_a1
h_clv:	/* B8: V = 0 */
	movs r0, #0
	str r0, [r4, #ST_OVF]
	b h_a1
h_nop:	/* EA: nothing */
	b h_a1
h_a1:	/* shared tail: PC++, clkcount = 2 */
	adds r5, #1
	movs r0, #2
	str r0, [r4, #ST_CLKC]
	bl .Lbottom


/* ---- Group B: relative branches ---- */
/* r0 = LOADEXEC(PC+1) (window fetch, no hotspot semantics as in C) */
h_fetch1:
	movs r0, r5
	adds r0, #1
	movs r1, r0
	lsls r1, #19
	bmi 1f
	mov r2, r11
	movs r1, #0x7F
	ands r0, r0, r1
	ldrb r0, [r2, r0]
	bx lr
1:	mov r2, r10
	ldr r1, =0xFFF
	ands r0, r0, r1
	ldrb r0, [r2, r0]
	bx lr
/* Taken path shared tail: r2 = sign-extended operand, r5 = PC (pre-add) */
h_branch_taken:
	movs r3, #0
	/* Spin detection: taken backward branch repeating a validated
	 * read-only poll loop fast-forwards clkcount to the beam edge. */
	movs r0, r5
	adds r0, #2
	movs r1, r2
	lsls r1, #24
	asrs r1, #24
	adds r0, r1
	lsls r0, #16
	lsrs r0, #16
	cmp r0, r5
	bhs h_spin_done
	ldr r1, =spin_state
	ldr r2, [r1, #0]
	cmp r2, r0
	bne h_spin_reset
	ldr r2, [r1, #4]
	cmp r2, r5
	bne h_spin_reset
	ldr r2, [r1, #8]
	adds r2, #1
	str r2, [r1, #8]
	cmp r2, #4
	blo h_spin_done
	movs r1, r5
	bl a26_spin_add
	movs r3, r0
	b h_spin_done
h_spin_reset:
	ldr r1, =spin_state
	str r0, [r1, #0]
	str r5, [r1, #4]
	movs r2, #0
	str r2, [r1, #8]
h_spin_done:
	adds r5, #2
	lsls r5, #16
	lsrs r5, #16
	movs r1, r5
	lsrs r1, #8
	lsls r2, #24
	asrs r2, #24
	adds r5, r2
	lsls r5, #16
	lsrs r5, #16
	movs r0, r5
	lsrs r0, #8
	cmp r0, r1
	beq 1f
	movs r0, #4
	b 2f
1:	movs r0, #3
2:	adds r0, r3
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_branch_nt:
	adds r5, #2
	movs r0, #2
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_bpl:	/* 10: sign clear */
	bl h_fetch1
	movs r2, r0
	ldr r1, [r4, #ST_SIGN]
	movs r3, #0x80
	ands r1, r3
	bne h_branch_nt
	b h_branch_taken
h_bmi:	/* 30: sign set */
	bl h_fetch1
	movs r2, r0
	ldr r1, [r4, #ST_SIGN]
	movs r3, #0x80
	ands r1, r3
	beq h_branch_nt
	b h_branch_taken
h_bvc:	/* 50: overflow clear */
	bl h_fetch1
	movs r2, r0
	ldr r1, [r4, #ST_OVF]
	cmp r1, #0
	bne h_branch_nt
	b h_branch_taken
h_bvs:	/* 70: overflow set */
	bl h_fetch1
	movs r2, r0
	ldr r1, [r4, #ST_OVF]
	cmp r1, #0
	beq h_branch_nt
	b h_branch_taken
h_bcc:	/* 90: carry clear */
	bl h_fetch1
	movs r2, r0
	ldr r1, [r4, #ST_CARRY]
	cmp r1, #0
	bne h_branch_nt
	b h_branch_taken
h_bcs:	/* B0: carry set */
	bl h_fetch1
	movs r2, r0
	ldr r1, [r4, #ST_CARRY]
	cmp r1, #0
	beq h_branch_nt
	b h_branch_taken
h_bne:	/* D0: zero clear (zero_result != 0) */
	bl h_fetch1
	movs r2, r0
	ldr r1, [r4, #ST_ZERO]
	cmp r1, #0
	beq h_branch_nt
	b h_branch_taken
h_beq:	/* F0: zero set (zero_result == 0) */
	bl h_fetch1
	movs r2, r0
	ldr r1, [r4, #ST_ZERO]
	cmp r1, #0
	bne h_branch_nt
	b h_branch_taken


	.ltorg
/* ---- Group C: immediate loads/ALU/compare + accumulator shifts ---- */
/* NZ store tail: r0 = value (sign_result = zero_result = r0, as C) */
h_nz_tail:
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #2
	movs r0, #2
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_lda_i:	/* A9 */
	bl h_fetch1
	movs r6, r0
	b h_nz_tail
h_ldx_i:	/* A2 */
	bl h_fetch1
	movs r7, r0
	b h_nz_tail
h_ldy_i:	/* A0 */
	bl h_fetch1
	mov r8, r0
	b h_nz_tail
h_ora_i:	/* 09 */
	bl h_fetch1
	orrs r6, r0
	movs r0, r6
	b h_nz_tail
h_and_i:	/* 29 */
	bl h_fetch1
	ands r6, r0
	movs r0, r6
	b h_nz_tail
h_eor_i:	/* 49 */
	bl h_fetch1
	eors r6, r0
	movs r0, r6
	b h_nz_tail
h_cmp_i:	/* C9: C = (A >= op) */
	bl h_fetch1
	cmp r6, r0
	bhs 1f
	movs r1, #0
	b 2f
1:	movs r1, #1
2:	subs r2, r6, r0
	str r1, [r4, #ST_CARRY]
	movs r0, r2
	str r2, [r4, #ST_SIGN]
	movs r1, #0xFF
	ands r2, r1
	movs r0, r2
	b h_nz_tail
h_cpx_i:	/* E0: C = (X >= op) */
	bl h_fetch1
	cmp r7, r0
	bhs 1f
	movs r1, #0
	b 2f
1:	movs r1, #1
2:	subs r2, r7, r0
	str r1, [r4, #ST_CARRY]
	movs r0, r2
	movs r1, #0xFF
	ands r0, r1
	b h_nz_tail
h_cpy_i:	/* C0: C = (Y >= op) */
	bl h_fetch1
	mov r1, r8
	cmp r1, r0
	bhs 1f
	movs r1, #0
	b 2f
1:	movs r1, #1
2:	mov r2, r8
	subs r2, r0
	str r1, [r4, #ST_CARRY]
	movs r0, r2
	movs r1, #0xFF
	ands r0, r1
	b h_nz_tail
h_asl_a:	/* 0A */
	movs r1, r6
	lsrs r2, r1, #7
	str r2, [r4, #ST_CARRY]
	lsls r1, #1
	movs r2, #0xFF
	ands r1, r2
	movs r6, r1
	movs r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #1
	movs r0, #2
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_lsr_a:	/* 4A */
	movs r2, r6
	movs r0, #1
	ands r2, r0
	str r2, [r4, #ST_CARRY]
	lsrs r6, #1
	movs r0, r6
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #1
	movs r0, #2
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_rol_a:	/* 2A */
	movs r1, r6
	lsls r1, #1
	ldr r2, [r4, #ST_CARRY]
	cmp r2, #0
	beq 1f
	adds r1, #1
1:	cmp r1, #0xFF
	bls 1f
	movs r2, #1
	b 2f
1:	movs r2, #0
2:	str r2, [r4, #ST_CARRY]
	movs r2, #0xFF
	ands r1, r2
	movs r6, r1
	movs r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #1
	movs r0, #2
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_ror_a:	/* 6A */
	movs r1, r6
	ldr r2, [r4, #ST_CARRY]
	cmp r2, #0
	beq 1f
	movs r2, #1
	lsls r2, #8
	orrs r1, r2
1:	movs r3, r1
	movs r2, #1
	ands r3, r2
	str r3, [r4, #ST_CARRY]
	lsrs r1, #1
	movs r6, r1
	movs r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #1
	movs r0, #2
	str r0, [r4, #ST_CLKC]
	bl .Lbottom


	.ltorg
/* ---- Groups D/E: zero-page and absolute loads/stores/ALU ---- */
/* r0 = zp addr -> r0 = value (LOAD_ZERO semantics) */
h_nz3_tail:
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #2
	movs r0, #3
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_nz4_tail:
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #3
	movs r0, #4
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
/* CMP tails: carry already stored; r0 = masked result */
h_cmp3_tail:
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #2
	movs r0, #3
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_cmp4_tail:
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #3
	movs r0, #4
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_lda_zp:
	bl h_fetch1
	SYNC_REGS
	bl decRead
	movs r6, r0
	b h_nz3_tail
h_ldx_zp:
	bl h_fetch1
	SYNC_REGS
	bl decRead
	movs r7, r0
	b h_nz3_tail
h_ldy_zp:
	bl h_fetch1
	SYNC_REGS
	bl decRead
	mov r8, r0
	b h_nz3_tail
h_lda_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	SYNC_REGS
	bl decRead
	movs r6, r0
	b h_nz4_tail
h_ldx_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	SYNC_REGS
	bl decRead
	movs r7, r0
	b h_nz4_tail
h_ldy_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	SYNC_REGS
	bl decRead
	mov r8, r0
	b h_nz4_tail
h_ora_zp:
	bl h_fetch1
	SYNC_REGS
	bl decRead
	orrs r6, r0
	movs r0, r6
	b h_nz3_tail
h_and_zp:
	bl h_fetch1
	SYNC_REGS
	bl decRead
	ands r6, r0
	movs r0, r6
	b h_nz3_tail
h_eor_zp:
	bl h_fetch1
	SYNC_REGS
	bl decRead
	eors r6, r0
	movs r0, r6
	b h_nz3_tail
h_ora_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	SYNC_REGS
	bl decRead
	orrs r6, r0
	movs r0, r6
	b h_nz4_tail
h_and_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	SYNC_REGS
	bl decRead
	ands r6, r0
	movs r0, r6
	b h_nz4_tail
h_eor_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	SYNC_REGS
	bl decRead
	eors r6, r0
	movs r0, r6
	b h_nz4_tail
h_cmp_zp:
	bl h_fetch1
	SYNC_REGS
	bl decRead
	cmp r6, r0
	bhs 1f
	movs r1, #0
	b 2f
1:	movs r1, #1
2:	str r1, [r4, #ST_CARRY]
	subs r2, r6, r0
	movs r0, r2
	movs r1, #0xFF
	ands r0, r1
	b h_cmp3_tail
h_cpx_zp:
	bl h_fetch1
	SYNC_REGS
	bl decRead
	cmp r7, r0
	bhs 1f
	movs r1, #0
	b 2f
1:	movs r1, #1
2:	str r1, [r4, #ST_CARRY]
	subs r2, r7, r0
	movs r0, r2
	movs r1, #0xFF
	ands r0, r1
	b h_cmp3_tail
h_cpy_zp:
	bl h_fetch1
	SYNC_REGS
	bl decRead
	mov r1, r8
	cmp r1, r0
	bhs 1f
	movs r1, #0
	b 2f
1:	movs r1, #1
2:	str r1, [r4, #ST_CARRY]
	mov r2, r8
	subs r2, r0
	movs r0, r2
	movs r1, #0xFF
	ands r0, r1
	b h_cmp3_tail
h_cmp_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	SYNC_REGS
	bl decRead
	cmp r6, r0
	bhs 1f
	movs r1, #0
	b 2f
1:	movs r1, #1
2:	str r1, [r4, #ST_CARRY]
	subs r2, r6, r0
	movs r0, r2
	movs r1, #0xFF
	ands r0, r1
	b h_cmp4_tail
h_cpx_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	SYNC_REGS
	bl decRead
	cmp r7, r0
	bhs 1f
	movs r1, #0
	b 2f
1:	movs r1, #1
2:	str r1, [r4, #ST_CARRY]
	subs r2, r7, r0
	movs r0, r2
	movs r1, #0xFF
	ands r0, r1
	b h_cmp4_tail
h_cpy_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	SYNC_REGS
	bl decRead
	mov r1, r8
	cmp r1, r0
	bhs 1f
	movs r1, #0
	b 2f
1:	movs r1, #1
2:	str r1, [r4, #ST_CARRY]
	mov r2, r8
	subs r2, r0
	movs r0, r2
	movs r1, #0xFF
	ands r0, r1
	b h_cmp4_tail
h_bit_zp:
	bl h_fetch1
	SYNC_REGS
	bl decRead
	movs r2, r0
	str r0, [r4, #ST_SIGN]
	movs r1, #0x40
	ands r2, r1
	str r2, [r4, #ST_OVF]
	ands r0, r6
	str r0, [r4, #ST_ZERO]
	adds r5, #2
	movs r0, #3
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_bit_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	SYNC_REGS
	bl decRead
	movs r2, r0
	str r0, [r4, #ST_SIGN]
	movs r1, #0x40
	ands r2, r1
	str r2, [r4, #ST_OVF]
	ands r0, r6
	str r0, [r4, #ST_ZERO]
	adds r5, #3
	movs r0, #4
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
	.ltorg
h_sta_zp:
	bl h_fetch1
	movs r3, r0
	movs r1, #0x80
	ands r1, r3
	beq 1f
	mov r2, r11
	movs r1, #0x7F
	movs r0, r3
	ands r0, r1
	movs r1, r6
	strb r1, [r2, r0]
	b 2f
1:	movs r0, r3
	movs r1, r6
	ldr r2, =beamadj
	movs r3, #5
	str r3, [r2]
	SYNC_REGS
	bl decWrite
	ldr r2, =beamadj
	movs r3, #0
	str r3, [r2]
2:	adds r5, #2
	movs r0, #3
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_stx_zp:
	bl h_fetch1
	movs r3, r0
	movs r1, #0x80
	ands r1, r3
	beq 1f
	mov r2, r11
	movs r1, #0x7F
	movs r0, r3
	ands r0, r1
	movs r1, r7
	strb r1, [r2, r0]
	b 2f
1:	movs r0, r3
	movs r1, r7
	ldr r2, =beamadj
	movs r3, #5
	str r3, [r2]
	SYNC_REGS
	bl decWrite
	ldr r2, =beamadj
	movs r3, #0
	str r3, [r2]
2:	adds r5, #2
	movs r0, #3
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_sty_zp:
	bl h_fetch1
	movs r3, r0
	movs r1, #0x80
	ands r1, r3
	beq 1f
	mov r2, r11
	movs r1, #0x7F
	movs r0, r3
	ands r0, r1
	mov r1, r8
	strb r1, [r2, r0]
	b 2f
1:	movs r0, r3
	mov r1, r8
	ldr r2, =beamadj
	movs r3, #5
	str r3, [r2]
	SYNC_REGS
	bl decWrite
	ldr r2, =beamadj
	movs r3, #0
	str r3, [r2]
2:	adds r5, #2
	movs r0, #3
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_sta_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r6
	ldr r2, =beamadj
	movs r3, #9
	str r3, [r2]
	SYNC_REGS
	bl decWrite
	ldr r2, =beamadj
	movs r3, #0
	str r3, [r2]
	adds r5, #3
	movs r0, #4
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_stx_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r7
	ldr r2, =beamadj
	movs r3, #9
	str r3, [r2]
	SYNC_REGS
	bl decWrite
	ldr r2, =beamadj
	movs r3, #0
	str r3, [r2]
	adds r5, #3
	movs r0, #4
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_sty_abs:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	mov r1, r8
	ldr r2, =beamadj
	movs r3, #9
	str r3, [r2]
	SYNC_REGS
	bl decWrite
	ldr r2, =beamadj
	movs r3, #0
	str r3, [r2]
	adds r5, #3
	movs r0, #4
	str r0, [r4, #ST_CLKC]
	bl .Lbottom


	.ltorg
/* ---- Group F: indexed + indirect addressing ---- */
/* r0 = zp index (already wrapped) -> r0 = pointer from theRam mirror
 * (LOAD_ZERO_ADDR semantics: fast_exec_read window reads) */
h_ptr_zp:
	mov r1, r11
	movs r2, r0
	movs r3, #0x7F
	ands r2, r3
	ldrb r2, [r1, r2]
	adds r0, #1
	movs r3, #0xFF
	ands r0, r3
	movs r3, #0x7F
	ands r0, r3
	ldrb r0, [r1, r0]
	lsls r0, #8
	orrs r0, r2
	bx lr
/* LOAD_ZERO(sum in r0) -> value in r0: RAM window direct, else decRead */
h_load_sum:
	push {lr}
	movs r1, r0
	movs r3, #0xA0
	lsls r3, #2
	ands r1, r3
	movs r2, #0x80
	cmp r1, r2
	beq 1f
	SYNC_REGS
	bl decRead
	pop {pc}
1:	mov r2, r11
	movs r1, #0x7F
	ands r0, r1
	ldrb r0, [r2, r0]
	pop {pc}
h_nz24_tail:
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #2
	movs r0, #4
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_nz6_tail:
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #2
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_lda_zpx:
	bl h_fetch1
	adds r0, r7
	bl h_load_sum
		movs r6, r0
	b h_nz24_tail
h_ldy_zpx:
	bl h_fetch1
	adds r0, r7
	bl h_load_sum
		mov r8, r0
	b h_nz24_tail
h_ldx_zpy:
	bl h_fetch1
	mov r1, r8
	adds r0, r1
	bl h_load_sum
		movs r7, r0
	b h_nz24_tail
h_lda_absx:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	movs r2, r7
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #4
	b 2f
1:	movs r2, #5
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	movs r3, r0
		movs r6, r0
	str r3, [r4, #ST_SIGN]
	str r3, [r4, #ST_ZERO]
	adds r5, #3
	str r2, [r4, #ST_CLKC]
	bl .Lbottom
h_lda_absy:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	mov r2, r8
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #4
	b 2f
1:	movs r2, #5
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	movs r3, r0
		movs r6, r0
	str r3, [r4, #ST_SIGN]
	str r3, [r4, #ST_ZERO]
	adds r5, #3
	str r2, [r4, #ST_CLKC]
	bl .Lbottom
h_ldx_absy:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	mov r2, r8
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #4
	b 2f
1:	movs r2, #5
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	movs r3, r0
		movs r7, r0
	str r3, [r4, #ST_SIGN]
	str r3, [r4, #ST_ZERO]
	adds r5, #3
	str r2, [r4, #ST_CLKC]
	bl .Lbottom
h_ldy_absx:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	movs r2, r7
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #4
	b 2f
1:	movs r2, #5
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	movs r3, r0
		mov r8, r0
	str r3, [r4, #ST_SIGN]
	str r3, [r4, #ST_ZERO]
	adds r5, #3
	str r2, [r4, #ST_CLKC]
	bl .Lbottom
h_lda_izx:
	bl h_fetch1
	adds r0, r7
	movs r1, #0xFF
	ands r0, r1
	bl h_ptr_zp
	SYNC_REGS
	bl decRead
		movs r6, r0
	b h_nz6_tail
h_lda_izy:
	bl h_fetch1
	bl h_ptr_zp
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	mov r2, r8
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #5
	b 2f
1:	movs r2, #6
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	movs r3, r0
		movs r6, r0
	str r3, [r4, #ST_SIGN]
	str r3, [r4, #ST_ZERO]
	adds r5, #2
	str r2, [r4, #ST_CLKC]
	bl .Lbottom
h_ora_zpx:
	bl h_fetch1
	adds r0, r7
	bl h_load_sum
	orrs r6, r0
	movs r0, r6
	b h_nz24_tail
h_and_zpx:
	bl h_fetch1
	adds r0, r7
	bl h_load_sum
	ands r6, r0
	movs r0, r6
	b h_nz24_tail
h_eor_zpx:
	bl h_fetch1
	adds r0, r7
	bl h_load_sum
	eors r6, r0
	movs r0, r6
	b h_nz24_tail
h_ora_absx:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	movs r2, r7
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #4
	b 2f
1:	movs r2, #5
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	orrs r6, r0
	movs r0, r6
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #3
	str r2, [r4, #ST_CLKC]
	bl .Lbottom
h_ora_absy:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	mov r2, r8
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #4
	b 2f
1:	movs r2, #5
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	orrs r6, r0
	movs r0, r6
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #3
	str r2, [r4, #ST_CLKC]
	bl .Lbottom
h_and_absx:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	movs r2, r7
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #4
	b 2f
1:	movs r2, #5
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	ands r6, r0
	movs r0, r6
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #3
	str r2, [r4, #ST_CLKC]
	bl .Lbottom
h_and_absy:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	mov r2, r8
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #4
	b 2f
1:	movs r2, #5
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	ands r6, r0
	movs r0, r6
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #3
	str r2, [r4, #ST_CLKC]
	bl .Lbottom
h_eor_absx:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	movs r2, r7
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #4
	b 2f
1:	movs r2, #5
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	eors r6, r0
	movs r0, r6
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #3
	str r2, [r4, #ST_CLKC]
	bl .Lbottom
h_eor_absy:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	mov r2, r8
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #4
	b 2f
1:	movs r2, #5
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	eors r6, r0
	movs r0, r6
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #3
	str r2, [r4, #ST_CLKC]
	bl .Lbottom
h_ora_izx:
	bl h_fetch1
	adds r0, r7
	movs r1, #0xFF
	ands r0, r1
	bl h_ptr_zp
	SYNC_REGS
	bl decRead
	orrs r6, r0
	movs r0, r6
	b h_nz6_tail
h_and_izx:
	bl h_fetch1
	adds r0, r7
	movs r1, #0xFF
	ands r0, r1
	bl h_ptr_zp
	SYNC_REGS
	bl decRead
	ands r6, r0
	movs r0, r6
	b h_nz6_tail
h_eor_izx:
	bl h_fetch1
	adds r0, r7
	movs r1, #0xFF
	ands r0, r1
	bl h_ptr_zp
	SYNC_REGS
	bl decRead
	eors r6, r0
	movs r0, r6
	b h_nz6_tail
h_ora_izy:
	bl h_fetch1
	bl h_ptr_zp
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	mov r2, r8
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #5
	b 2f
1:	movs r2, #6
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	orrs r6, r0
	movs r0, r6
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #2
	str r2, [r4, #ST_CLKC]
	bl .Lbottom
h_and_izy:
	bl h_fetch1
	bl h_ptr_zp
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	mov r2, r8
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #5
	b 2f
1:	movs r2, #6
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	ands r6, r0
	movs r0, r6
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #2
	str r2, [r4, #ST_CLKC]
	bl .Lbottom
h_eor_izy:
	bl h_fetch1
	bl h_ptr_zp
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	mov r2, r8
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 1f
	movs r2, #5
	b 2f
1:	movs r2, #6
2:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	eors r6, r0
	movs r0, r6
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #2
	str r2, [r4, #ST_CLKC]
	bl .Lbottom
h_cmp_zpx:
	bl h_fetch1
	adds r0, r7
	bl h_load_sum
	cmp r6, r0
	bhs 1f
	movs r1, #0
	b 2f
1:	movs r1, #1
2:	str r1, [r4, #ST_CARRY]
	subs r2, r6, r0
	movs r0, r2
	movs r1, #0xFF
	ands r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #2
	movs r0, #4
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_cmp_absx:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	movs r2, r7
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 3f
	movs r2, #4
	b 4f
3:	movs r2, #5
4:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	movs r3, r0
	cmp r6, r3
	bhs 1f
	movs r1, #0
	b 2f
1:	movs r1, #1
2:	str r1, [r4, #ST_CARRY]
	subs r2, r6, r3
	movs r0, r2
	movs r1, #0xFF
	ands r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #3
	str r2, [r4, #ST_CLKC]
	bl .Lbottom
h_cmp_absy:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	mov r2, r8
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 3f
	movs r2, #4
	b 4f
3:	movs r2, #5
4:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	movs r3, r0
	cmp r6, r3
	bhs 1f
	movs r1, #0
	b 2f
1:	movs r1, #1
2:	str r1, [r4, #ST_CARRY]
	subs r2, r6, r3
	movs r0, r2
	movs r1, #0xFF
	ands r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #3
	str r2, [r4, #ST_CLKC]
	bl .Lbottom
h_cmp_izx:
	bl h_fetch1
	adds r0, r7
	movs r1, #0xFF
	ands r0, r1
	bl h_ptr_zp
	SYNC_REGS
	bl decRead
	cmp r6, r0
	bhs 1f
	movs r1, #0
	b 2f
1:	movs r1, #1
2:	str r1, [r4, #ST_CARRY]
	subs r2, r6, r0
	movs r0, r2
	movs r1, #0xFF
	ands r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #2
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_cmp_izy:
	bl h_fetch1
	bl h_ptr_zp
	movs r1, r0
	movs r3, r1
	movs r2, #0xFF
	ands r3, r2
	mov r2, r8
	adds r3, r2
	adds r0, r2
	cmp r3, #0xFF
	bhi 3f
	movs r2, #5
	b 4f
3:	movs r2, #6
4:	push {r2}
	lsls r0, #16
	lsrs r0, #16
	SYNC_REGS
	bl decRead
	pop {r2}
	movs r3, r0
	cmp r6, r3
	bhs 1f
	movs r1, #0
	b 2f
1:	movs r1, #1
2:	str r1, [r4, #ST_CARRY]
	subs r2, r6, r3
	movs r0, r2
	movs r1, #0xFF
	ands r0, r1
	str r0, [r4, #ST_SIGN]
	str r0, [r4, #ST_ZERO]
	adds r5, #2
	str r2, [r4, #ST_CLKC]
	bl .Lbottom
	.ltorg
h_sta_zpx:
	bl h_fetch1
	adds r0, r7
		movs r1, r6
	ldr r2, =beamadj
	movs r3, #9
	str r3, [r2]
	SYNC_REGS
	bl decWrite
	ldr r2, =beamadj
	movs r3, #0
	str r3, [r2]
	adds r5, #2
	movs r0, #4
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_sty_zpx:
	bl h_fetch1
	adds r0, r7
		mov r1, r8
	SYNC_REGS
	bl decWrite
	adds r5, #2
	movs r0, #4
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_stx_zpy:
	bl h_fetch1
	mov r1, r8
	adds r0, r1
		movs r1, r7
	SYNC_REGS
	bl decWrite
	adds r5, #2
	movs r0, #4
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_sta_absx:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	movs r2, r7
	adds r0, r2
	lsls r0, #16
	lsrs r0, #16
		movs r1, r6
	SYNC_REGS
	bl decWrite
	adds r5, #3
	movs r0, #5
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_sta_absy:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	mov r2, r8
	adds r0, r2
	lsls r0, #16
	lsrs r0, #16
		movs r1, r6
	SYNC_REGS
	bl decWrite
	adds r5, #3
	movs r0, #5
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_stx_absy:
	movs r0, r5
	adds r0, #1
	bl load_exec_operand
	mov r2, r8
	adds r0, r2
	lsls r0, #16
	lsrs r0, #16
		movs r1, r7
	SYNC_REGS
	bl decWrite
	adds r5, #3
	movs r0, #5
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_sta_izx:
	bl h_fetch1
	adds r0, r7
	movs r1, #0xFF
	ands r0, r1
	bl h_ptr_zp
	movs r1, r6
	SYNC_REGS
	bl decWrite
	adds r5, #2
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom
h_sta_izy:
	bl h_fetch1
	bl h_ptr_zp
	mov r1, r8
	adds r0, r1
	lsls r0, #16
	lsrs r0, #16
	movs r1, r6
	SYNC_REGS
	bl decWrite
	adds r5, #2
	movs r0, #6
	str r0, [r4, #ST_CLKC]
	bl .Lbottom


	.ltorg

	.section .data,"aw",%progbits
	.align 2
asm_dispatch:
	.word h_brk,h_ora_izx,slow_stub,slow_stub,slow_stub,h_ora_zp,h_asl_zp,slow_stub
	.word h_php,h_ora_i,h_asl_a,slow_stub,slow_stub,h_ora_abs,h_asl_abs,slow_stub
	.word h_bpl,h_ora_izy,slow_stub,slow_stub,slow_stub,h_ora_zpx,h_asl_zpx,slow_stub
	.word h_clc,h_ora_absy,slow_stub,slow_stub,slow_stub,h_ora_absx,h_asl_absx,slow_stub
	.word h_jsr,h_and_izx,slow_stub,slow_stub,h_bit_zp,h_and_zp,h_rol_zp,slow_stub
	.word h_plp,h_and_i,h_rol_a,slow_stub,h_bit_abs,h_and_abs,h_rol_abs,slow_stub
	.word h_bmi,h_and_izy,slow_stub,slow_stub,slow_stub,h_and_zpx,h_rol_zpx,slow_stub
	.word h_sec,h_and_absy,slow_stub,slow_stub,slow_stub,h_and_absx,h_rol_absx,slow_stub
	.word h_rti,h_eor_izx,slow_stub,slow_stub,slow_stub,h_eor_zp,h_lsr_zp,slow_stub
	.word h_pha,h_eor_i,h_lsr_a,slow_stub,h_jmp_abs,h_eor_abs,h_lsr_abs,slow_stub
	.word h_bvc,h_eor_izy,slow_stub,slow_stub,slow_stub,h_eor_zpx,h_lsr_zpx,slow_stub
	.word h_cli,h_eor_absy,slow_stub,slow_stub,slow_stub,h_eor_absx,h_lsr_absx,slow_stub
	.word h_rts,h_adc_izx,slow_stub,slow_stub,slow_stub,h_adc_zp,h_ror_zp,slow_stub
	.word h_pla,h_adc_imm,h_ror_a,slow_stub,h_jmp_ind,h_adc_abs,h_ror_abs,slow_stub
	.word h_bvs,h_adc_izy,slow_stub,slow_stub,slow_stub,h_adc_zpx,h_ror_zpx,slow_stub
	.word h_sei,h_adc_absy,slow_stub,slow_stub,slow_stub,h_adc_absx,h_ror_absx,slow_stub
	.word slow_stub,h_sta_izx,slow_stub,slow_stub,h_sty_zp,h_sta_zp,h_stx_zp,slow_stub
	.word h_dey,slow_stub,h_txa,slow_stub,h_sty_abs,h_sta_abs,h_stx_abs,slow_stub
	.word h_bcc,h_sta_izy,slow_stub,slow_stub,h_sty_zpx,h_sta_zpx,h_stx_zpy,slow_stub
	.word h_tya,h_sta_absy,h_txs,slow_stub,slow_stub,h_sta_absx,h_stx_absy,slow_stub
	.word h_ldy_i,h_lda_izx,h_ldx_i,slow_stub,h_ldy_zp,h_lda_zp,h_ldx_zp,slow_stub
	.word h_tay,h_lda_i,h_tax,slow_stub,h_ldy_abs,h_lda_abs,h_ldx_abs,slow_stub
	.word h_bcs,h_lda_izy,slow_stub,slow_stub,h_ldy_zpx,h_lda_zpx,h_ldx_zpy,slow_stub
	.word h_clv,h_lda_absy,h_tsx,slow_stub,h_ldy_absx,h_lda_absx,h_ldx_absy,slow_stub
	.word h_cpy_i,h_cmp_izx,slow_stub,slow_stub,h_cpy_zp,h_cmp_zp,h_dec_zp,slow_stub
	.word h_iny,h_cmp_i,h_dex,slow_stub,h_cpy_abs,h_cmp_abs,h_dec_abs,slow_stub
	.word h_bne,h_cmp_izy,slow_stub,slow_stub,slow_stub,h_cmp_zpx,h_dec_zpx,slow_stub
	.word h_cld,h_cmp_absy,slow_stub,slow_stub,slow_stub,h_cmp_absx,h_dec_absx,slow_stub
	.word h_cpx_i,h_sbc_izx,slow_stub,slow_stub,h_cpx_zp,h_sbc_zp,h_inc_zp,slow_stub
	.word h_inx,h_sbc_imm,h_nop,slow_stub,h_cpx_abs,h_sbc_abs,h_inc_abs,slow_stub
	.word h_beq,h_sbc_izy,slow_stub,slow_stub,slow_stub,h_sbc_zpx,h_inc_zpx,slow_stub
	.word h_sed,h_sbc_absy,slow_stub,slow_stub,slow_stub,h_sbc_absx,h_inc_absx,slow_stub
asm_menu_poll:
	.word 0
spin_state:
	.word 0xFFFF
	.word 0xFFFF
	.word 0

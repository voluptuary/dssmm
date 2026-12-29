 .text	@game speed hacks (Shantae and other WayForward games, Dragon Warrior 3, Bionic
	@Commando): ROM, IWRAM is needed by every game. What setup patched is in IWRAM (wf_*)
	.pushsection .iwram.0, "ax", %progbits	@Shantae calls it constantly (17% of its time)
@----------------------------------------------------------------------------
_EB:@	Shantae Speed Hack (RNG hack)
@----------------------------------------------------------------------------
	@xx = [c381]
	@xx = xx + xx << 4 + 0x5393
	@[C381] = xx
	@got +13 FPS from this hack
	ldr r12,=wf_rng_addr
	ldr r12,[r12]
	ldrb r1,[r12,#0]
	ldrb r0,[r12,#1]
	orr r1,r1,r0,lsl#8
	add r2,r1,r1,lsl#4
	add r2,r2,#0x0093
	strb r2,[r12,#0]
	add r2,r2,#0x5300
	mov r2,r2,lsr#8
	strb r2,[r12,#1]
	add gb_pc,gb_pc,#2
	fetch 272
	.ltorg
	.popsection

 @.text

@----------------------------------------------------------------------------
_EC:@	Shantae Speed Hack (copy 32 bytes)
@----------------------------------------------------------------------------
@copy 0x20 bytes from HL (not word aligned) to DE (word aligned), jump ahead 0x5F bytes, eat 644 cycles
@	@okay to clobber r3,r4 (set to zero afterwards),lr
@	@got +4 FPS from this hack
@	and r1,gb_hl,#0xF0000000
@	adr_ r2,memmap_tbl
@	ldr r1,[r2,r1,lsr#26]
@	add r1,r1,gb_hl,lsr#16
@	and r0,gb_de,#0xF0000000
@	ldr r0,[r2,r0,lsr#26]
@	add r0,r0,gb_de,lsr#16
@	
@	mov r2,#32
@	bl memcpy_unaligned_src
@	add gb_hl,gb_hl,#0x00200000
@	add gb_de,gb_de,#0x00200000
@	add gb_pc,gb_pc,#0x5F
@	fetch 644
	
	@new hack: treat it as canonical source of DMA buffer C4C0
	and r1,gb_hl,#0xF0000000
	adr_ r2,memmap_tbl
	ldr r1,[r2,r1,lsr#26]
	add r1,r1,gb_hl,lsr#16
	@r1 = true source address  (in GBA ROM/VRAM)
	@and r0,gb_de,#0xF0000000
	@ldr r0,[r2,r0,lsr#26]
	@add r0,r0,gb_de,lsr#16
	mov r0,gb_de,lsr#16
	@r0 = dest address value (in GBC RAM)
	
	adrl_ r12,vram_packet_dest
	ldrh r2,[r12,#0] @vram_packet_dest
	cmp r0,r2
	bne not_continuing_packet
	ldr r2,[r12,#4] @vram_packet_src
	cmp r1,r2
	bne not_continuing_packet
	add r2,r0,#0x20
	strh r2,[r12,#0] @vram_packet_dest
	add r2,r1,#0x20
	str r2,[r12,#4] @vram_packet_src
continuing_packet:
	
	add gb_hl,gb_hl,#0x00200000
	add gb_de,gb_de,#0x00200000
	add gb_pc,gb_pc,#0x5F
	
	fetch 644
	
not_continuing_packet:
	blx_long new_dma_packet
	b continuing_packet


	
@	@old hack:
@	
@	
@	@copy 0x20 bytes from HL (not word aligned) to DE (word aligned), jump ahead 0x5F bytes, eat 644 cycles
@	@okay to clobber r3,r4 (set to zero afterwards),lr
@	@got +4 FPS from this hack
@	
@	
@	
@	
@	and r1,gb_hl,#0xF0000000
@	adr_ r2,memmap_tbl
@	ldr r1,[r2,r1,lsr#26]
@	add r1,r1,gb_hl,lsr#16
@	and r0,gb_de,#0xF0000000
@	ldr r0,[r2,r0,lsr#26]
@	add r0,r0,gb_de,lsr#16
@	
@	mov r2,#32
@	ands r12,r1,#3
@	
@	beq 3f
@	
@	stmfd sp!,{r3,r4}
@	
@	mov r12,r12,lsl#3
@	rsb lr,r12,#32
@	@r12 = RSHIFT
@	@lr = LSHIFT
@	bic r1,r1,#3
@	ldr r3,[r1],#4
@	mov r3,r3,lsr r12
@0:	
@	ldr r4,[r1],#4
@	orr r3,r3,r4,lsl lr
@	str r3,[r0],#4
@	mov r3,r4,lsr r12
@	subs r2,r2,#4
@	bne 0b
@	ldmfd sp!,{r3,r4}
@1:
@	add gb_hl,gb_hl,#0x00200000
@	add gb_de,gb_de,#0x00200000
@	add gb_pc,gb_pc,#0x5F
@	fetch 644
@3:
@	adr lr,1b
@	@aligned
@	b memcpy__

@----------------------------------------------------------------------------
_FC:@	Shantae Speed Hack (off-page call)
@----------------------------------------------------------------------------
	@adds up to +2FPS
@ROM0:0540 E1               pop hl
	@pop hl
	and r1,gb_sp,#0xF0000000
	adr_ r2,memmap_tbl
	ldr r1,[r2,r1,lsr#26]
	add r1,r1,gb_sp,lsr#16
	ldrb r12,[r1]   @low byte
	ldrb r0,[r1,#1]	@high byte
	orr r0,r12,r0,lsl#8
	
	@r1 = address of stack before pop hl
	@r0 = hl from stack
	
	@read 16 bit address from (hl)
	and r12,r0,#0xF000
	@r2 = memmap_tbl
	ldr r12,[r2,r12,lsr#10]
	add r12,r12,r0
	@r12 = address of hl from stack
	ldrb lr,[r12],#1
	ldrb r2,[r12],#1
	
	@store to C200, C201
	strb_ lr,xgb_ram+0x200
	strb_ r2,xgb_ram+0x201
	
	orr r2,lr,r2,lsl#8
	
	@r2 = address to jump to
	ldrb lr,[r12],#1
	@lr = bank number to switch to
	
	@put address to jump to into hl
	mov gb_hl,r2,lsl#16
	
	add r0,r0,#3
	
	@store hl to stack
	strb r0,[r1,#0] @high byte
	mov r0,r0,lsr#8
	strb r0,[r1,#1] @low byte
	
	@store value from FF91 to stack
	adr_ r12,xgb_hram
	ldrb r0,[r12,#0x11]
	strb r0,[r1,#-1] @high byte
	@todo: encode flags and store to r1,#-2
	
	ldr r0,=wf_fc_byte	@0x05, 0x04 for Zapped (wayforward_hacks)
	ldrb r0,[r0]
	strb r0,[r1,#-3] @high byte
	mov r0,#0x64
	strb r0,[r1,#-4] @low byte
	
	sub gb_sp,gb_sp,#0x00040000
	
	and r0,gb_flg,#0xA0000000	@nC
	and r12,gb_flg,#0x50000000	@Zh
	mov r12,r12,lsr#23
	orr r0,r12,r0,lsr#25			@N
	
	strb r0,[r1,#-2] @low byte
	
	@set E = A, set D = page number, set [ff91] = page number
	mov r0,lr
	mov gb_de,gb_a,lsr#8
	orr gb_de,gb_de,r0,lsl#24
	adr_ r12,xgb_hram
	strb r0,[r12,#0x11]
	@bankswitch to page number
	bl_long map4567_
	@jump to hl
	mov gb_pc,gb_hl,lsr#16
	encodePC_rom
	fetch 224
	
	@.text
	
@----------------------------------------------------------------------------
_ED_wf:@	Shantae Speed Hack (replaces 5 instructions). Opcode $ED: it was $FD, which is now the
	@one illegal opcode that no hack takes in any game (hack_mul16 leaves $ED to these games)
@----------------------------------------------------------------------------
	@1314:
	@push de	16
	@ld hl,0	16
	@add hl,bc	8
	@ld a,(hl)	8
	@cp a,ff	8
	@game doesn't actually need new values of HL or A, just whether the memory byte = FF or not
	
	@SP is in C000-CFFF
	ldr_ r1,memmap_tbl + 0x0C * 4
	subs gb_sp,gb_sp,#0x00020000
	mov r0,gb_de,lsr#16
	strmib r0,[r1,gb_sp,lsr#16]!
	mov r0,r0,lsr#8
	strmib r0,[r1,#1]
	

	@BC is in D000-DFFF
	ldr_ r1,memmap_tbl + 0x0D * 4
	ldrb r0,[r1,gb_bc,lsr#16]
	@mov gb_a,r0,lsl#24   @game doesn't care about A here
	@game only cares if byte = FF, not other flags
	cmp r0,#0xFF
	moveq gb_flg,#PSR_Z
	movne gb_flg,#PSR_C
	
	add gb_pc,gb_pc,#7
	
	fetch 56

@----------------------------------------------------------------------------
_F4:@	Shantae Speed Hack (replaces 7 instructions)
@----------------------------------------------------------------------------
	@1383:
	@ld a,c		4
	@add a,0x7E	8		(0x7B for wendy)
	@ld c,a		4
	@jc nc,138a	8/12
	@inc b		4
	@pop de		12
	@dec e		4
	@total:		44
	ldr r1,=wf_f4_add		@0x7E (Shantae) or 0x7B (wayforward_hacks)
	ldrb r1,[r1]
	add gb_bc,gb_bc,r1,lsl#16
	@SP is in C000-CFFF
	ldr_ r1,memmap_tbl + 0x0C * 4
	ldrb r0,[r1,gb_sp,lsr#16]!
	ldrb r2,[r1,#1]
	subs r0,r0,#1
	add gb_sp,gb_sp,#0x00020000
	mov gb_de,r0,lsl#16
	orr gb_de,r2,lsl#24
	@only cares about zero flag
	moveq gb_flg,#PSR_Z
	movne gb_flg,#0

	add gb_pc,gb_pc,#8

	fetch 44

@----------------------------------------------------------------------------
_E3:@	Shantae Speed Hack (replaces 13 instructions)
@----------------------------------------------------------------------------
	@131E:
	@ld hl,0016		16
	@add hl,bc		8
	@ld a,(hl)		8
	@sub a,00		8
	@ldi (hl),a		8
	@ld a,(hl)		8
	@sbc a,01		8
	@ldd (hl),a		8
	@ldi a,(hl)		8
	@cp a,80		8
	@ld a,(hl)		8
	@sbc a,00		8
	@bit 7,a		8
	@total:			112 cycles
	ldr_ r1,memmap_tbl + 0x0D * 4
	add r1,r1,gb_bc,lsr#16
	ldrb r0,[r1,#0x17]
	sub r0,r0,#1
	strb r0,[r1,#0x17]
	ldrb r1,[r1,#0x16]
	cmp r1,#0x80
	sublt r0,r0,#1
	tst r0,#0x80
	moveq gb_flg,#PSR_Z
	movne gb_flg,#0
	add gb_pc,gb_pc,#(0x1332 - 0x131E - 1)  @19
	@does not care about values of a or hl
	fetch 112
	
@[bc + 0x17] -= 1		@bc is in RAM D000
@a = [bc + 0x17]
@if ([bc + 0x16] < 0x80)
@	a--
@Z = !(a & 0x80)
	
	

@----------------------------------------------------------------------------
_E4:@	Shantae Speed Hack (replaces 9 instructions)
@----------------------------------------------------------------------------
	@1334:
	@ld hl,0002		16
	@add hl,bc		8
	@ldi a,(hl)		8
	@ld e,a			4
	@ldi a,(hl)		8
	@ld d,a			4
	@ld a,(hl)		8
	@ld (FF00+91),a	12
	@ld (2000),a	16
	@total:			84
	ldr_ r1,memmap_tbl+0x0D * 4
	add r1,r1,gb_bc,lsr#16
	ldrb r0,[r1,#0x4]
	adr_ r2,xgb_hram - 0x80
	strb r0,[r2,#0x91]
	strb_ r0,mapperdata
	ldrb gb_de,[r1,#2]
	ldrb r2,[r1,#3]
	orr r2,gb_de,r2,lsl#8
	mov gb_de,r2,lsl#16
	bl_long map4567_
	add gb_pc,gb_pc,#(0x1342 - 0x1334 - 1)  @13
	@does not care about values of a or hl
	fetch 84

@BC in RAM D000
@de = [bc + 0x02]  new DE in ROM 4000
@newBank = [bc + 0x04]
@[ff91] = newBank
@set new bank


@----------------------------------------------------------------------------
_DB:@	Shantae Speed Hack (replaces 8 instructions)
@----------------------------------------------------------------------------
	@1342:		
	@ld a,(de)	8
	@inc de 	8
	@ld l,a 	4
	@ld h,06 	8
	@ldi a,(hl)	8
	@ld h,(hl)	8
	@ld l,a 	4
	@@jp hl 	4
	@total:		52 - 4
	ldr_ r1,memmap_tbl+0x04*4
	add r1,r1,gb_de,lsr#16
	add gb_de,gb_de,#0x10000
	ldrb r0,[r1,#0]
	orr r0,r0,#0x0600
	ldr_ r1,memmap_tbl+0x00*4
	ldrb r0,[r1,r0]!
	ldrb r1,[r1,#1]
	orr r0,r0,r1,lsl#8
	mov gb_hl,r0,lsl#16
	mov gb_a,r0,lsl#24
	
	sub cycles,cycles,#48 * CYCLE
	@proceed to JP HL
	b_long _E9
	
@hl = 0x0600 + [de++]
@hl = [hl]
@a = l
@jp hl

@----------------------------------------------------------------------------
_DD:@	Shantae Speed Hack (replaces 15 instructions)
@----------------------------------------------------------------------------
	@1362:
	@ld hl, 0016	16
	@add hl,bc 		8
	@ld a, (de) 	8	load low byte
	@inc de 		8
	@add (hl) 		8	add to low byte
	@ldi (hl),a 	8	store back low byte
	@ld a, (de) 	8	load high byte
	@inc de 		8
	@adc (hl) 		8	add to high byte with carry
	@ldd (hl),a 	8	store back high byte
	@ldi a, (hl) 	8	load low byte
	@cp a,80 		8	compare with 0x80
	@ld a, (hl) 	8	load high byte
	@sbc a,00 		8	
	@bit 7,a 		8
	@total:			128
	
	@de in ROM at 4000-7FFF, not halfword aligned
	ldr_ r12,memmap_tbl+0x04*4
	ldrb r0,[r12,gb_de,lsr#16]!
	ldrb r1,[r12,#1]
	orr r0,r0,r1,lsl#8
	add gb_de,gb_de,#0x20000
	@bc in RAM D000, is NOT halfword aligned
	ldr_ r12,memmap_tbl+0x0D*4
	add r12,r12,gb_bc,lsr#16
	ldrb r2,[r12,#0x17]
	ldrb r1,[r12,#0x16]
	orr r1,r1,r2,lsl#8
	add r0,r0,r1
	strb r0,[r12,#0x16]
	mov r1,r0,lsr#8
	strb r1,[r12,#0x17]
	tst r0,#0x80
	subeq r0,r0,#0x100
	tst r0,#0x8000
	moveq gb_flg,#PSR_Z
	movne gb_flg,#0
	add gb_pc,gb_pc,#(0x1376 - 0x1362 - 1)  @19
	@does not care about values of a or hl
	fetch 128

@----------------------------------------------------------------------------
_D3:@	Shantae Speed Hack (replaces 8 instructions)
@----------------------------------------------------------------------------
	@1378:				
	@ld hl,0002 		16
	@add hl,bc 			8
	@ld a,e 			4
	@ldi (hl),a 		8
	@ld a,d 			4
	@ldi (hl),a 		8
	@ld a, (ff00+91)	8
	@ld (hl),a 			8
	@total:				64
	ldr_ r1,memmap_tbl+0x0D*4
	add r1,r1,gb_bc,lsr#16
	mov r0,gb_de,lsr#16
	strb r0,[r1,#2]!
	mov r0,r0,lsr#8
	strb r0,[r1,#1]
	adr_ r2,xgb_hram - 0x80
	ldrb r0,[r2,#0x91]
	strb r0,[r1,#2]
	add gb_pc,gb_pc,#(0x1383 - 0x1378 - 1) @10
	@does not care about values of a or hl
	fetch 64

@ROM0:0541 5F               ld e,a			4
@ROM0:0542 2A               ldi a,(hl)		8
@ROM0:0543 EA 00 C2         ld (c200),a		16
@ROM0:0546 2A               ldi a,(hl)		8
@ROM0:0547 EA 01 C2         ld (c201),a		16
@ROM0:054A 2A               ldi a,(hl)		8
@ROM0:054B 57               ld d,a			4
@ROM0:054C E5               push hl			16
@ROM0:054D F0 91            ld a,(ff00+91)	12
@ROM0:054F F5               push af			16
@ROM0:0550 21 64 05         ld hl,0564		16
@ROM0:0553 E5               push hl			16
@ROM0:0554 FA 00 C2         ld a,(c200)		16
@ROM0:0557 6F               ld l,a			4
@ROM0:0558 FA 01 C2         ld a,(c201)		16
@ROM0:055B 67               ld h,a			4
@ROM0:055C 7A               ld a,d			4
@ROM0:055D E0 91            ld (ff00+91),a	16
@ROM0:055F EA 00 20         ld (2000),a		16
@ROM0:0562 7B               ld a,e			4
@ROM0:0563 E9               jp hl			4

	.text

	@sabrina zapped RNG
_EB_2:
@0AE1:
	ldr r1,=XGB_RAM - 0xC000 + 0xC274
	ldr r0,[r1]
	add r0,r0,#0x00000001
	
	@todo: more accurate estimation for cycles of 32-bit increment
	@The game adds $C0,$45,$A5,$55 to bytes 3,2,1,0 with the carry running from byte 3 down
	@(and in from the flags): one 32-bit add of $55A545C0 to the byte-reversed value.
	eor r2,r0,r0,ror#16		@byte-reverse r0
	bic r2,r2,#0x00FF0000
	mov r0,r0,ror#8
	eor r0,r0,r2,lsr#8
	msr cpsr_f,gb_flg
	ldr r2,=0x55A545C0
	adc r0,r0,r2
	eor r2,r0,r0,ror#16		@and back
	bic r2,r2,#0x00FF0000
	mov r0,r0,ror#8
	eor r0,r0,r2,lsr#8
	
	ldr r2,=0xBEBAFECA
	eor r0,r0,r2
	str r0,[r1]
	@value of A removed:
	eor r0,r0,r0,lsl#8
	eor r0,r0,r0,lsl#16
	movs gb_a,r0,lsl#24
	moveq gb_flg,#PSR_Z
	movne gb_flg,#0
	@mov gb_flg,#0
	add gb_pc,gb_pc,#2
	fetch (91 + 4) * 4

	.pushsection .iwram.3, "ax", %progbits	@(17% of the game's cycles while it was in ROM)
@----------------------------------------------------------------------------
_EB_dw3:@	Dragon Warrior 3 RNG
@----------------------------------------------------------------------------
	@seed = [C29D]
	ldr r12,=XGB_RAM
	ldr r0,[r12,#0x29C]
	mov r0,r0,lsr#8
	ldrb r2,[r12,#0x2A0]
	orr r0,r0,r2,lsl#24

	@seed = ((seed << 17) >> 15) + ((seed & 0xFF000000) << 1) + ((seed & 0xFF0000) + ((seed << 1) & 0xFF0000));

	@gb_a used as temp register
	mov gb_a,r0,lsl#1
	mov r1,r0,lsl#17
	and r2,gb_a,#0xFC000000
	add r1,r2,r1,lsr#15
	and r2,r0,#0x00FF0000
	add r1,r1,r2
	and r2,gb_a,#0x00FF0000
	add r0,r1,r2

	@seed += 0x1357 + (counter++)
	add r0,r0,#0x57
	add r0,r0,#0x1300
	ldrh r1,[r12,#0xFC]
	adds r0,r0,r1
	add r1,r1,#1
	strh r1,[r12,#0xFC]
	@set A register to (seed >> 16)
	mov gb_a,r0,lsl#8
	and gb_a,gb_a,#0xFF000000
	@todo: set zero based on highest byte of r0, and carry based on carry flag
	add gb_pc,gb_pc,#2
	fetch (154 * 4)
	.ltorg
	.popsection

_EB_popeye:	@Popeye (J) multiply at 0692 (hack_popeye): runs the loop natively a pass at a time,
	@with Satoru's cycle cost per pass, so interrupts come at the same instruction as
	@without the hack: a pass that would cross the line end starts as the GB code does
	@(ld a,($FFA4) here, the rest interpreted) and comes back to _EC_popeye at the loop
	@head (069A). Costs: setup 44, pass 160 (bit clear) or 228, the last pass 4 less
@----------------------------------------------------------------------------
	bic gb_de,gb_de,#0x00FF0000
	orr gb_de,gb_de,#0x00100000	@ld e,16
	subs r0,cycles,#44*CYCLE
	addmi gb_pc,gb_pc,#1		@the setup crosses the line end: interpret from 0694
	bmi 9f
	mov cycles,r0
	ldr r12,=XGB_HRAM-0xFF80+0xFFA4
	mov r0,#0
	strb r0,[r12,#8]		@($FFAD:$FFAC) = 0
	strb r0,[r12,#9]
	mov gb_a,#0				@sub a
	mov gb_flg,#PSR_Z|PSR_n
	ldr gb_hl,=0xFFAD0000
	add gb_pc,gb_pc,#0x069B-0x0693	@as if at the loop head, its opcode fetched
@----------------------------------------------------------------------------
_EC_popeye:	@Popeye (J) multiply loop head at 069A (ld a,($FFA4) there)
@----------------------------------------------------------------------------
	ldr r12,=XGB_HRAM-0xFF80+0xFFA4
	ldrb r0,[r12,#0]		@X = ($FFA5:$FFA4)
	ldrb r1,[r12,#1]
	orr r0,r0,r1,lsl#8
	ldrb r1,[r12,#4]		@Y = ($FFA9:$FFA8)
	ldrb r2,[r12,#5]
	orr r1,r1,r2,lsl#8
	ldrb r2,[r12,#8]		@sum = ($FFAD:$FFAC)
	ldrb r12,[r12,#9]
	orr r2,r2,r12,lsl#8
	mov lr,gb_de,lsr#16
	and lr,lr,#0xFF			@E passes to go
1:	tst r0,#1
	moveq r12,#160
	movne r12,#228
	cmp lr,#1
	subeq r12,r12,#4
	subs r12,cycles,r12,lsl#CYC_SHIFT
	bmi 8f					@this pass crosses the line end
	mov cycles,r12
	tst r0,#1
	moveq gb_a,#0			@ld a,($FFA4) \ and 1
	addne r2,r2,r1			@add/adc: ($FFAD:$FFAC) += Y, A = the high byte
	movne r2,r2,lsl#16
	movne r2,r2,lsr#16
	movne gb_a,r2,lsr#8
	movne gb_a,gb_a,lsl#24
	mov r0,r0,lsr#1			@srl/rr ($FFA5:$FFA4)
	mov gb_flg,#PSR_n		@dec e: n, h if E's low nibble was 0, z
	tst lr,#0x0F
	orreq gb_flg,gb_flg,#PSR_h
	tst r1,#0x8000			@sla/rl ($FFA9:$FFA8): C = bit 15
	orrne gb_flg,gb_flg,#PSR_C
	mov r1,r1,lsl#17
	mov r1,r1,lsr#16
	ldr gb_hl,=0xFFA90000
	subs lr,lr,#1
	orreq gb_flg,gb_flg,#PSR_Z
	bne 1b
	add gb_pc,gb_pc,#0x06BE-0x069B	@pop hl \ pop de \ ret
	mov r12,#0
	b 7f
8:	add gb_pc,gb_pc,#0x069C-0x069B	@ld a,($FFA4) as the GB code, then the rest of the pass
	mov gb_a,r0,lsl#24
	mov r12,#12
7:	stmfd sp!,{r12}
	ldr r12,=XGB_HRAM-0xFF80+0xFFA4
	strb r0,[r12,#0]
	mov r0,r0,lsr#8
	strb r0,[r12,#1]
	strb r1,[r12,#4]
	mov r1,r1,lsr#8
	strb r1,[r12,#5]
	strb r2,[r12,#8]
	mov r2,r2,lsr#8
	strb r2,[r12,#9]
	bic gb_de,gb_de,#0x00FF0000
	orr gb_de,gb_de,lr,lsl#16
	ldmfd sp!,{r12}
	subs cycles,cycles,r12,lsl#CYC_SHIFT
	ldrplb r0,[gb_pc],#1
	ldrpl pc,[gb_optbl,r0,lsl#2]
	ldr_ pc,nexttimeout
9:	fetch 8
	.ltorg

_EB_drymouth:
	@hack for drymouth
	add gb_pc,gb_pc,#0x11
	fetch 20*33*4
_D3_drymouth:
	@hack for drymouth
	@314A: divide bc by de, and stick result into bc and hl, de = modulo
	mov r0,gb_bc,lsr#16
	mov r1,gb_de,lsr#16
	@destroys r3
	blx_long __aeabi_idivmod
	mov gb_bc,r0,lsl#16
	mov gb_hl,r0,lsl#16
	mov gb_de,r1,lsl#16
	mov gb_a,#0
	mov gb_flg,#PSR_Z
	
	@eat a bunch of cycles
	ldr r0,=(707-14-4)*4*CYCLE
	sub cycles,cycles,r0
	
	@proceed to RET instruction
	b_long _C9

@----------------------------------------------------------------------------------------------------
_EC_bionic:     @Bionic Commando memcpy 
@----------------------------------------------------------------------------------------------------
@copy B bytes from HL to DE C times, add 0x20 to HL and DE between every iteration
	@get real addresses of HL and DE
	adr_ r2,memmap_tbl
	
	and r0,gb_de,#0xF0000000
	and r1,gb_hl,#0xF0000000
	ldr r0,[r2,r0,lsr#26]
	ldr r1,[r2,r1,lsr#26]
	add r0,r0,gb_de,lsr#16
	add r1,r1,gb_hl,lsr#16
	
	@if C is 1, copy B bytes
	mov r12,gb_bc,lsr#24
	mov r2,gb_bc,lsr#16
	and r2,r2,#0xFF
	cmp r2,#1
	beq .L_copy_b
	@otherwise, if B is 0x20, copy 0x20 * C bytes
	cmp r12,#0x20
	beq .L_copy_20c
	@otherwise copy B bytes C times, adding 0x20 each time
	stmfd sp!,{r3,r4,r5,r6}
	mov r3,r0
	mov r4,r1
	mov r5,r2
	mov r6,r12
	
@	mov r6,r1
@	mov r4,r0
@	mov r3,r2
@	mov r5,r2
0:	
	mov r2,r6
	bl_long memcpy
	add r3,r3,#0x20
	mov r0,r3
	add r4,r4,#0x20
	mov r1,r4
	subs r5,r5,#1
	bgt 0b
	ldmfd sp!,{r3,r4,r5,r6}
	b_long _C9
	
.L_copy_b:	
	mov r2,r12
	bl_long memcpy
	b_long _C9

.L_copy_20c:
	mov r2,r2,lsl#5
	bl_long memcpy
	b_long _C9
	
#if 0

	mov r11,r11
	@391B:
	@ldi a,(hl)
	@ld (de),a
	@inc de
	@deb b
	@ld a,b
	@or a
	@jr nz, 391B
	
	@B is always 32
	@DE is always in page C000
	@HL is always in page D000
	adr_ r2,memmap_tbl
	and r0,gb_de,#0xF0000000
	and r1,gb_hl,#0xF0000000

	cmp r0,#0xC0000000
	beq 0f
	mov r11,r11
	0:
	
	cmp r1,#0xD0000000
	beq 0f
	mov r11,r11
	0:

	ldr r0,[r2,r0,lsr#26]
	ldr r1,[r2,r1,lsr#26]
	add r0,r0,gb_de,lsr#16
	add r1,r1,gb_hl,lsr#16
	mov r2,gb_bc,lsr#24
	
	ands r12,r2,#3
	beq 0f
	mov r11,r11
	0:
	
	bl_long memcpy

	mov r2,gb_bc,lsr#24
	@advance hl, de, bc
	add gb_hl,gb_hl,r2,lsl#16
	add gb_de,gb_de,r2,lsl#16
	and gb_bc,gb_bc,#0x00FF0000
	
	@multiply b by 3
	add r2,r2,r2,lsl#1
	@consume cycles
	sub cycles,cycles,r2,lsl#(CYC_SHIFT + 2)    @r2 = iterations * 3, want CYCLE (16) * 4 * iterations * 3
	add gb_pc,gb_pc,#8-1
	
	
	fetch -8
#endif
	
	
	
	
.text

game_specific_hacks_reset:
	stmfd sp!,{r3-r9,r11,lr}
	ldr r10,=GLOBAL_PTR_BASE
	
	ldr r1,=halt_at_pc_cmp		@checkIRQDelayed: a HALT at PC counts as halted
	ldr r0,=0xE3520076		@cmp r2,#0x76
	str r0,[r1]
	ldr r0,=_D1			@POP DE, POP BC: not _D1h (lcd.s cgbp_frame_end)
	str r0,[r10,#0xD1*4]
	ldr r0,=_C1
	str r0,[r10,#0xC1*4]
	ldr r0,=_36
	str r0,[r10,#0x36*4]
	ldr r0,=_02			@nor _02h, _12h, _E2h
	str r0,[r10,#0x02*4]
	ldr r0,=_12
	str r0,[r10,#0x12*4]
	ldr r0,=_E2
	str r0,[r10,#0xE2*4]
	ldr r1,=d1h_from		@and no run of palette pairs known or seen
	mov r0,#0
	mov r2,#16
0:	str r0,[r1],#4
	subs r2,r2,#1
	bne 0b
	mov r0,#0
	ldr r1,=mode3_band_on		@mode3_sprites per 8-line band: off
	strb r0,[r1]
	ldr r1,=mode3_banded
	strb r0,[r1]
	ldr r1,=oaml0_on		@no tiles held for a sprite DMA at line 0 (lcd.s oaml0_hold)
	strb r0,[r1]
	strb r0,[r1,#1]
	ldr r1,=mode3_hook_a		@the line handlers: no mode3_band_hook
	ldr r2,=0xE1A00000		@mov r0,r0
	str r2,[r1]
	ldr r1,=mode3_hook_b
	str r2,[r1]
	strb_ r0,speedhack_mode
	strb_ r0,lcdhack
	ldr r1,=delay_apply1		@no hack_phase
	str_ r1,hack_vec1
	ldr r1,=delay_apply2
	str_ r1,hack_vec2

	bl update_lcdhack

	@set DMA MODE to 0
	mov r0,#0
	ldr r1,=_dmamode
	strb r0,[r1]
	strb_ r0,hdma_kind
	ldr r1,=game_flags
	strb r0,[r1]
	ldr r1,=ONT_STATE		@(fullscreen.s fs_w463)
	str r0,[r1]
	ldr r1,=WIN_STATE		@(lcd.s win_look, bd_look)
	str r0,[r1]
	str r0,[r1,#4]

	@ld a,(nnnn) and cp (hl) without the RAM wait check (hack_rampoll, hack_cphlpoll)
	ldr r1,=_FA
	str r1,[r10,#0xFA*4]
	ldr r1,=_BE
	str r1,[r10,#0xBE*4]
	ldr r1,=_F9			@ld sp,hl (hack_pushram)
	str r1,[r10,#0xF9*4]

	@clear wayforward hacks
	ldr r12,=wayforward_hack_bytes
	ldr r1,=_xx
	mov r2,#10
0:
	ldrb r0,[r12],#1
	str r1,[r10,r0,lsl#2]
	subs r2,r2,#1
	bgt 0b
	@the illegal opcodes hang (_lockup, gbz80.s): the ten bytes above and $FD, which no hack takes
	ldr r1,=_lockup
	ldr r12,=wayforward_hack_bytes
	mov r2,#10
9:	ldrb r0,[r12],#1
	str r1,[r10,r0,lsl#2]
	subs r2,r2,#1
	bgt 9b
	str r1,[r10,#0xFD*4]
	
	ldr r1,=_E8_cycles		@ADD SP,e (hack_ldhl)
	ldr r0,.L_add_sp_12
	str r0,[r1]
	ldr r0,.L_add_sp_16		@LD DE,nn and LD HL,nn (hack_ldnn)
	ldr r1,=_11_cycles
	str r0,[r1]
	ldr r1,=_21_cycles
	str r0,[r1]
	
	bl hack_get_game_number
hack_list:
	bmi hack_countwait
	adr r12,hack_table
	add lr,r12,r0,lsl#1
	ldrsh lr,[lr]
	add pc,r12,lr
hack_table:	@halfwords: how far each one is from here
	.hword wayforward_hacks-hack_table	@shantae
	.hword wayforward_hacks-hack_table	@wendy
	.hword wayforward_hacks-hack_table	@spooked
	.hword wayforward_hacks-hack_table	@betrayal
	.hword wayforward_hacks-hack_table	@zapped
	.hword hack_done-hack_table			@xtremesport
	.hword hack_dw3-hack_table			@dw 3
	.hword hack_drymouth-hack_table		@drymouth
	.hword hack_lcd-hack_table			@alice
	@.hword hack_lcd-hack_table			@wario land 2
	@.hword hack_lcd-hack_table			@scooby doo
	.hword hack_lcd_high-hack_table		@megaman x2
	.hword hack_balloon_far-hack_table		@balloon gb
	.hword hack_conker-hack_table		@conker
	@.hword hack_done-hack_table			@donkey kong land
	.hword hack_bionic-hack_table
	.hword hack_rampoll-hack_table		@die maus
	.hword hack_cphlpoll-hack_table		@evel knievel
	.hword hack_heroes-hack_table		@heroes of might and magic
	.hword hack_popeye-hack_table		@popeye (j)
	.hword hack_obiwan_e-hack_table		@star wars episode i - obi-wan's adventures (e)
	.hword hack_mode3_bands-hack_table		@pocket love 2
	.hword hack_dw3-hack_table			@dragon quest 3 (j): the same RNG code at the same addresses
	.hword hack_harobots-hack_table		@gb harobots (j)
	.hword hack_handsoftime-hack_table		@hands of time (ue)
	.hword hack_konami3-hack_table		@konami gb collection vol.3 (e)
	.hword hack_kokings-hack_table		@knockout kings (ue)
	.hword hack_doki-hack_table			@doki x doki sasete!! (j)
	.hword hack_doki-hack_table			@bouken! dondoko-tou (j)
	.hword hack_doki-hack_table			@sylvanian families 3 (j)
	.hword hack_bmmax-hack_table		@bomberman max: ain version (j)
	.hword hack_bmmax-hack_table		@blue champion (u)
	.hword hack_bmmax-hack_table		@hikari no yuusha (j)
	.hword hack_bmmax-hack_table		@red challenger (u)
	.hword hack_bmmax-hack_table		@yami no senshi (j)
	.hword hack_missile-hack_table		@missile command (e) (cgb)
	.hword hack_qix-hack_table			@qix adventure (e)
	.hword hack_gta-hack_table			@grand theft auto (e)
	.hword hack_andpoll-hack_table		@konami winter games (e)
	.hword hack_crndiv-hack_table		@cruis'n exotica (u)
	.hword hack_crndiv-hack_table		@david beckham soccer (e)
	.hword hack_elmo-hack_table			@elmo in grouchland (e)
	.hword hack_elmo-hack_table			@elmo in grouchland (u)
	.hword hack_flint-hack_table		@flintstones - burgertime in bedrock (e)
	.hword hack_flint-hack_table		@flintstones - burgertime in bedrock (u)
	.hword hack_cphlpoll-hack_table		@golden goal (g)
	.hword hack_cphlpoll-hack_table		@golden goal (e)
	.hword hack_ntnew-hack_table		@digimon 2 (unl)
	.hword hack_ntnew-hack_table		@digimon 4 (unl)
	.hword hack_chongwu-hack_table		@chong wu xiao jing ling (unl)
	.hword hack_nodelay-hack_table		@shengui diguo zhi emo cheng (unl)
	.hword hack_oaml0-hack_table		@lucky luke (gb, gbc e/u)
	.hword hack_oaml0-hack_table		@smurfs' nightmare (gb, gbc e/u)
	.hword hack_oaml0_cgb-hack_table		@bugs bunny & lola bunny - operation carrot patch / carrot crazy (gbc)
	.hword hack_objsnap-hack_table		@the smurfs 2 (gb)
	.hword hack_nogba_far-hack_table		@pocket music (e)
	.hword hack_nogba_far-hack_table		@chee-chai alien (j)
	.hword hack_qix-hack_table			@qix adventure (j)
	.hword hack_mode3_bands-hack_table		@tales of phantasia - narikiri dungeon (j)
	.hword hack_obiwan-hack_table		@star wars episode i - obi-wan's adventures (u)
	.hword hack_oamperm-hack_table		@castlevania ii - belmont's revenge (u)
	.hword hack_oamperm-hack_table		@dracula densetsu ii (j)
	.hword hack_oamperm-hack_table		@konami gb collection vol.4 (e)
	.hword hack_pcm-hack_table			@3d pocket pool (e)
	.hword hack_ldhl-hack_table			@mickey's speedway
	.hword hack_ldnn-hack_table			@star wars (e, u)
	.hword hack_ldnn-hack_table			@star wars (ue)
	.hword hack_toshinden-hack_table		@battle arena toshinden (e, u)
	.hword hack_toshinden-hack_table		@nettou toushinden (j)
	.hword hack_mode3_bands-hack_table		@puzzle bobble millennium (j)
	.hword hack_phase-hack_table		@boxxle (u, ue)
	.hword hack_phase-hack_table		@double dragon 3 (u)
	.hword hack_phase-hack_table		@ferrari - grand prix challenge (j)
	.hword hack_snaphdma-hack_table		@gold and glory - the road to el dorado (e, u)
	.hword hack_winlook-hack_table		@tetris dx
	.hword hack_winlook-hack_table		@pac-man - special color edition (u)
	.hword hack_winlook-hack_table		@pac-man - special colour edition (e)
	.hword hack_winlook-hack_table		@ms. pac-man - special color edition (u)
	.hword hack_winlook-hack_table		@ms. pac-man - special colour edition (e)
	.hword hack_winlook-hack_table		@croc (ue), croc - 25th anniversary edition
	.hword hack_noasdrawn-hack_table		@mortal kombat 3
	.hword hack_noasdrawn-hack_table		@battle crusher (j)
	.hword hack_above-hack_table		@the wild thornberrys - rambler (u)
	.hword hack_bandline-hack_table		@godzilla - the series - monster wars (u)
	.hword hack_bandline-hack_table		@godzilla - the series - monster wars (e)
	.hword hack_bandline-hack_table		@godzilla - the series (u)
	.hword hack_bandline-hack_table		@godzilla - the series (e)
	.hword hack_slugfest-hack_table		@ken griffey jr.'s slugfest (u)
	.hword hack_bandline-hack_table		@aladdin
	.hword hack_bandline-hack_table		@test drive cycles (u)
	.hword hack_bandline-hack_table		@nascar racers (u)
	.hword hack_bandline-hack_table		@gute zeiten schlechte zeiten quiz (g)
	.hword hack_nowait-hack_table		@nba jam 2001 (ue)
	.hword hack_spriteline-hack_table		@wedding peach - jamapii panic (j)
	.hword hack_nobehind_far-hack_table		@scooby-doo - classic creep capers
	.hword hack_nobehind60_far-hack_table		@tintin in tibet
	.hword hack_nobehind60_far-hack_table		@pocket smash out & race time (e), race time (e)
	.hword hack_mode3_bands-hack_table		@fifa 2000
	.hword hack_torn4_far-hack_table		@dance dance revolution gb 3 (j)
	.hword hack_torn4_far-hack_table		@dance dance revolution gb 2 (j)
	.hword hack_tornok_far-hack_table		@roger clemens' mvp baseball
	.hword hack_grinch_far-hack_table		@the grinch
	.hword hack_rugrats_far-hack_table		@les razmoket - voyages dans le temps (f)
	.hword hack_rugrats_far-hack_table		@rugrats - time travelers (ue)
	.hword hack_pushram-hack_table		@wizardry gaiden 3 (j)
	.hword hack_noblink-hack_table		@little nicky (u)
	.hword hack_noblink-hack_table		@nba hoopz (u)
	.hword hack_noblink-hack_table		@zelda - oracle of seasons (e), (u), fushigi no kinomi - daichi no shou (j)
	.hword hack_noblink-hack_table		@zelda - oracle of ages (e)
	.hword hack_noblink-hack_table		@zelda - oracle of ages (u)
	.hword hack_noblink-hack_table		@zelda no densetsu - fushigi no kinomi - jikuu no shou (j)
	.hword hack_nodelay2-hack_table		@airaki
	.hword hack_dmaread-hack_table		@super connard
	.hword hack_over4000-hack_table		@grub glide
	.hword hack_prism_far-hack_table	@pokemon prism (prism.s)
	
hack_game_names:
	.asciz "SHANTAE"
	.asciz "WENDY"
	.asciz "SPOOKED"
	.asciz "BETRAYAL"
	.asciz "ZAPPED"
	.asciz "XTREMESPORTBXGE"  @no hacks for this game
	.asciz "DW 3"			@RNG hack
	.asciz "DRYMOUTH"		@33D2: burns 20*33*4 cycles, add 0x11 to PC
	.asciz "ALICE"			@LCD scanline hack low
	@.asciz "CGBWARIOLAND2"	@LCD scanline hack low
	@.asciz "SCOOBY DOO"	@frequently spins on LCD stat, LCD scanline hack low
	.asciz "MEGAMANX2SEB2XE"   @0703: spins on LCD stat and scanline, LCD scanline hack high
	.asciz "BALLOON GB"	@JR Z hack (highram, and a / or a / cp), LCD scanline hack low
	.asciz "CONKER CGB"	@JR Z hack (ram, and a / or a / cp)
	@.asciz "DONKEYKONGLAND9"	@JR NZ hack cp (hl)
	.asciz "BIONIC-COMMAV4E"  @speed hack
	.asciz "DIE MAUS VEBVOD"	@waits for $C7E7 with ld a,(nnnn) / or a / jr z,-6
	.asciz "EVEL KNIEVLAEVP"	@waits for $FF96 to change with cp (hl) / jr z,-3
	.asciz "HEROES M&M"		@2C8D: waits for its interrupt counting passes nothing reads
	.asciz "POPEYE"			@0690: 16x16 multiply in HRAM with CB shifts on (hl)
	.asciz "STAR WARS EBOWP"	@01EF: its 30 fps loop needs a VBlank due as it reaches HALT taken first
	.asciz "POCKET LOVE 2"	@VRAM copy retrying in mode 2/3: mode 3 longer only on the bands with sprites
	.asciz "GBDQ3"		@Dragon Quest III (J): RNG hack as DW 3
	.asciz "HAROBOTS"		@02FF: main loop polls its VBlank flag at $C0A7 without HALT
	.asciz "HANDSOFTIMEBWCE"	@024B: main loop polls four flags without HALT
	.asciz "GB PACK 3"		@2132: frame wait with a bank switch and a call to bank $0F on every pass
	.asciz "KOKINGS    AXKE"	@2058: waits for LY 144 with a VBK write on every pass
	.asciz "DOKIDOKI"		@1809: waits for HRAM $FF94 to change, then for $FF93 to be 0
	.asciz "DONDOKO"		@19A4: the same wait ($FF9A, $FF99; hack_doki)
	.asciz "SYLVA3"			@1930
	.asciz "BMAX-PENTELBBPJ"	@frame wait that steps its random number on every pass (hack_bmmax)
	.asciz "B-MAX-BLUE"
	.asciz "B-MAXHIKARIA8BJ"
	.asciz "B-MAX-RED"
	.asciz "B-MAXYAMI"
	.asciz "MISSILE CMDALCP"	@3401: waits for bits of $C0C5 to clear with ld a,(nn) / and n / jr nz,-7 (hack_missile)
	.asciz "QIXADVENTURAQYP"	@1780: waits for the pointer at $C5D9 counting passes in $D009 (hack_qix)
	.asciz "GRAND THEFTAOAP"	@06CA: new keys; its menus call it in a loop without HALT (hack_gta)
	.asciz "WINTERGAMESA3HP"	@bank 5: waits for $C68A with ld hl,nn / ld a,(hl) / and n / jr nz,-8 (hack_andpoll)
	.asciz "CRN EXOTICABXOE"	@0921: 16-bit division, 13 % of the race's time (hack_crndiv)
	.asciz "DAVID BECKHBJ2P"	@3437: the same division
	.asciz "ELMO GROUCHAELP"	@08EE: task loop without HALT (hack_elmo)
	.asciz "ELMO IN GROAELE"
	.asciz "BGRTMBEDROKBFSP"	@2359: waits for its VBlank stirring its random number (hack_flint)
	.asciz "BTIMEBEDRCKBFSE"
	.asciz "GOLDEN GOALAAFD"	@0F52: waits for its interrupt to change ($CC7B) with cp (hl) / jr z,-3 (hack_cphlpoll)
	.asciz "GOLDEN GOALAAFX"
	.asciz "DIGIMON 2     "	@NT "new" mapper: 8KB ROM banks (hack_ntnew)
	.asciz "DIGIMON 4     "
	.asciz "DIGIMON"		@Chong Wu Xiao Jing Ling: its mapper check at the start (hack_chongwu)
	.asciz "EMO  -by WS    "	@Shengui Diguo Zhi Emo Cheng: sums bank 0, so no delay loop patch (hack_nodelay)
	.asciz "LUCKY LUKE"		@hero's tiles at lines 127-140, its OAM at line 0 of the next frame (hack_oaml0)
	.asciz "THE SMURFS 3"		@the same engine: hero's tiles at lines 120-143 (GBC: HBlank DMA from line 126), OAM at line 0
	.asciz "BUGS BUNNY"		@the same engine (GBC only: Crazy Castle (U) for the GB has this title too)
	.asciz "SMURFS2"		@hero's tiles from line 128 (sprites off) to line 144 or 150: taken at the switch (hack_objsnap)
	.asciz "POCKET MUSIBP9P"	@"only for Game Boy Color" on a GBA: not told it runs on one (hack_nogba)
	.asciz "C-ALIEN"		@Chee-Chai Alien (J): the same
	.asciz "QIXADVENTURAQSJ"	@Qix Adventure (J): the same wait at 1780 as (E) (hack_qix)
	.asciz "TOPNARIKIRIAN6J"	@0E26: copies 6 bytes to VRAM in mode 0, checks STAT after them and repeats: needs the lines without sprites (hack_mode3_bands)
	.asciz "STAR WARS EBOWE"	@Obi-Wan's Adventures (U) (hack_obiwan)
	.asciz "CASTLEVANIA2 BE"	@Castlevania II - Belmont's Revenge (U) (hack_oamperm)
	.asciz "DRACURA2"		@Dracula Densetsu II (J): the same game
	.asciz "GB PACK 4"		@Konami GB Collection Vol.4 (E): Belmont's Revenge is in it
	.asciz "3DPOCKTPOOLBVPP"	@3C9D: refills channel 3's wave RAM for its samples 480 times a second (hack_pcm)
	.asciz "MIKSPEEDWAYBSNE"	@its logos write 40 palette bytes for every line in a loop timed to the cycle (hack_ldhl)
	.asciz "STAR WARS"		@(the one of 1992, no other has just that) waits for line 0 (hack_ldnn)
	.asciz "STAR WARS-NOA"
	.asciz "BA.TOSHINDEN"		@asks for four SGB pads twice in some frames, with interrupts off (hack_toshinden)
	.asciz "NETTOU TOSHINDE"
	.asciz "PUZ BUB MILBP5J"	@its title writes 32 palette bytes a line, and has 8 sprites on a few lines (hack_mode3_bands)
	.asciz "BOXXLE"			@they run ahead of the GB when their wait loops begin anew in every line (hack_phase)
	.asciz "DOUBLE DRAGON 3"
	.asciz "FERRARI G-PRIX"
	.asciz "EL DORADO"		@its hero's tiles by HBlank DMA from its status bar on, the sprites off (hack_snaphdma)
	.asciz "TETRIS DX"		@sprites behind the BG show on a window from the middle of the lines (lcd.s win_look)
	.asciz "PAC-MAN SCEAACE"
	.asciz "PAC-MAN"		@(the Game Boy's one, too: no GBC game, win_look does not look)
	.asciz "MSPACMANSCEAQCE"
	.asciz "MS PAC-MAN"
	.asciz "CROC"
	.asciz "MORTAL KOMBAT 3"
	.asciz "BATTLE CRUSHER "
	.asciz "THORNBERRYSBWTE"
	.asciz "GODZILLA-TSBGDE"		@moves sprites down the screen while it is drawn (fullscreen.s fs_bandline)
	.asciz "GODZILLA-TSBGDP"
	.asciz "GODZILLA:TSAZIE"
	.asciz "GODZILLA:TSAZIP"
	.asciz "CGBSLUGFESTAYAE"		@Ken Griffey Jr.'s Slugfest: its title
	.asciz "ALADDIN"
	.asciz "TD CYCLES"
	.asciz "NASCAR RACEBNRE"
	.asciz "GZSZQUIZ"
	.asciz "NBAJAM2001"		@fullscreen.s fs_lateask, fs_w40win
	.asciz "WPGB"			@lcd.s FF40_W_rare
	.asciz "SCOOBY DOO"		@fullscreen.s fs_behind, and the next two
	.asciz "TINTIN IN TBT6P"
	.asciz "04"
	.asciz "FIFA 2000"		@2EFE: waits for mode 0 between two looks at STAT, 15 cycles a pass, and it came 150 after the start of every line
	.asciz "DDR GB3"		@fullscreen.s fs_ontime: less time to wait for the display
	.asciz "DDR GB2"
	.asciz "CLEMENS BASEBAL"	@fullscreen.s fs_ontjudge: drawn as they come
	.asciz "THE GRINCH"		@tiles in front of its sprites, and a window on the right of every line (hack_grinch)
	.asciz "LESRAZMOKETBRTF"	@fullscreen.s fs_w463
	.asciz "RUGRATS TWOAVME"
	.asciz "WIZARDRY SOD"		@clears its cartridge RAM with push hl (hack_pushram)
	.asciz "LITTLENICKYBLNE"	@to the last but four: no blinking sprite is added (hack_noblink)
	.asciz "NBA HOOPZ"
	.asciz "ZELDA DIN"		@fsblink.c fs_blinkcovered
	.asciz "ZELDA NAYRUAZ8P"
	.asciz "ZELDA NAYRUAZ8E"
	.asciz "ZELDA NAYRUAZ8J"
	.asciz "AIRAKI1     "	@adds up its own ROM at the start: nothing is replaced in bank 0 (hack_nodelay2)
	.asciz "SUPERCONNARD"		@the same (hack_dmaread)
	.asciz "MAIN"			@Grub Glide (hack_over4000)
	.asciz "PM_PRISM"
	.byte 0
	.align 2
hack_dmaread:	@Super Connard: while its sprite DMA runs it reads work RAM (0402 ld a,($DF00) / cp $A0 / jr nz), which
	@the CPU cannot on the GB, and stops with a message if it gets the byte. Satoru's DMA is done at once: the
	@jr nz (0407) becomes a jr, as it goes on the GB, and a free byte (3FA2-3FFF are 0) takes what that changes
	@in the sum of its ROM
	ldr_ r1,memmap_tbl+0
	add r1,r1,#0x400
	ldrh r0,[r1,#6]
	mov r2,r0,lsr#8
	cmp r2,#0x20
	subeq r0,r0,#0x0800
	streqh r0,[r1,#6]
	addeq r1,r1,#0x3BC0
	moveq r0,#0x0008
	streqh r0,[r1]
	b hack_nodelay2
hack_over4000:	@Grub Glide runs on from $3FFF into the second bank, for 700 bytes. Behind the copy of the first in VRAM
	@are only 512 bytes of it (cache.c CRAP_AMOUNT), then come the sprite tiles. Its first instruction there that
	@does not begin in the first bank (4002) becomes $FD, which sees where it is and goes on in the second bank
	@itself (gbz80.s _lockup, jr_wrapped)
	ldr_ r1,memmap_tbl+0
	add r1,r1,#0x4000
	ldr r0,[r1]
	ldr r2,0f
	cmp r0,r2
	moveq r0,r0,lsr#16
	addeq r0,r0,#0xFD-0x11
	streqh r0,[r1,#2]
	b hack_countwait
0:	.word 0x96111280
hack_prism_far:	b hack_prism
hack_balloon_far:	b hack_balloon
hack_nogba_far:	b hack_nogba
hack_nobehind_far:	b hack_nobehind
hack_nobehind60_far:	b hack_nobehind60
hack_torn4_far:	b hack_torn4
hack_tornok_far:	b hack_tornok
hack_grinch_far:	b hack_grinch
hack_rugrats_far:	b hack_rugrats
	.org hack_list+0x70C		@(so what follows stays where it was)
hack_pcm:	@3D Pocket Pool plays 4-bit samples of the ROM through channel 3: its timer interrupt, every 2 ms, mutes
	@the sound, stops the channel, writes 16 bytes of wave RAM and starts it again. That hums at 480 Hz, and
	@here the writes do not come at their time either: the emulator runs ahead of the GBA's sound and then
	@waits for the VBlank. pcm.c plays the sample from the ROM on its own; the driver keeps its state and its
	@time, but both of its copies (3C25 the start, 3C9D the interrupt) become $D3, which leaves the sound
	@registers alone. That also takes 8 x 100 instructions a frame off the CPU.
	@Only where the ROM is in the cart (multiboot has it in EWRAM and can move it)
#if PERF_PROFILE
	b hack_done			@(it has timer 1)
#endif
	ldr_ r4,memmap_tbl+0
	ldr r0,=0x3C25
	add r4,r4,r0
	adr r12,.L_pcm_bytes
	mov r1,#0
0:	ldrb r0,[r4,r1]			@"ldh a,($AC) / ldh ($25),a / xor a / ldh (n),a": n is not looked at
	ldrb r2,[r12,r1]
	cmp r0,r2
	addeq r3,r4,#0x78
	ldreqb r0,[r3,r1]
	cmpeq r0,r2
	bne hack_done
	add r1,r1,#1
	cmp r1,#6
	bne 0b
	ldr_ r0,rombase
	cmp r0,#0x08000000
	blo hack_done
	ldr r1,=0x3C25
	mov r0,#0xD3
	bl _pokevram
	ldr r1,=0x3C9D
	mov r0,#0xD3
	bl _pokevram
	ldr r1,=_D3_pcm
	str r1,[r10,#0xD3*4]
	ldr r1,=PCM_STATE
	mov r0,#0
	str r0,[r1,#12]
	b hack_done
.L_pcm_bytes:
	.byte 0xF0,0xAC,0xE0,0x25,0xAF,0xE0
	.align 2
	.macro pcm_byte at		@two samples, the high one first, through the driver's volume table: r14 from bit \at on
	ldrb r0,[r1],#1
	ldrb r0,[r12,r0]
	ldrb r2,[r3,r0,lsr#4]
	orr lr,lr,r2,lsl#\at
	and r0,r0,#15
	ldrb r0,[r3,r0]
	orr lr,lr,r0,lsl#\at+8
	.endm
pcm_irq:	@lcd.s irqhandler: the interrupts that are not the display's (r0), of them timer 1's: the FIFO has taken 16 samples of
	@pcm.c's, here are the next ones (as its pcm_fill). The VBlank's interrupt can come in here, and a VCOUNT one in that: the
	@stack has to hold them all, so nothing goes there from here (in C it was 48 bytes)
	tst r0,#0x10
	ldrne r12,=REG_BASE+REG_TM0D+4	@timer 1
	ldrne r1,[r12]
	tstne r1,#0x800000
	bxeq lr
	ldr r3,=PCM_STATE+16		@pcm.c pcm_state_t: level; -16 src, -12 vol, -8 left
	ldrsh r0,[r3,#-8]
	cmn r0,#16			@the driver takes its time from the timer, a line or so off: the last bytes play to their end
	ble 0f
	cmp r0,#48
	ble 1f
	ldr r1,=XGB_RAM-0xC000+0xCEFC	@the driver's: a sample plays. 0 also when the game stops it
	ldrb r1,[r1]
	cmp r1,#0
	bne 1f
0:	mov r1,#0			@pcm_stop
	str r1,[r12]
	str r1,[r12,#-4]		@timer 0
	mov r1,#0x0800
	orr r1,r1,#2
	strh r1,[r12,#REG_SGCNT_H-REG_TM0D-4]
	bx lr
1:	ldr r1,[r3,#-16]
	ldr r12,[r3,#-12]
	.irp n,0,2,4,6
	ldrsh r0,[r3,#-8]
	mov lr,#0
	cmp r0,#\n
	ble 2f				@(none left: silence)
	pcm_byte 0
	pcm_byte 16
2:	mov r0,#REG_BASE
	str lr,[r0,#REG_FIFO_A_L]
	.endr
	str r1,[r3,#-16]
	ldrh r0,[r3,#-8]
	sub r0,r0,#8
	strh r0,[r3,#-8]
	b_long irq0
_D3_pcm:	@the "ldh a,($AC)" at the head of the two copies (hack_pcm). The cycles of what is left out go by as
	@they did, those of one line at a time, so that interrupts between them come when they did
	ldr r2,=PCM_STATE
	ldrh r1,[r2,#14]		@cycles still to go by
	cmp r1,#0
	bne 1f
	ldrb r0,[gb_pc,#5]
	cmp r0,#0x1A
	beq 0f
	@the start: HL = the sample, D = the page of its volume table, (CEF5) = its bytes less 8, (FFAB) = 256 -
	@its timer ticks per 8 bytes
	mov r0,gb_hl,lsr#16
	strh r0,[r2,#10]
	mov r0,gb_hl,lsr#28
	adr_ r1,memmap_tbl
	ldr r0,[r1,r0,lsl#2]
	add r0,r0,gb_hl,lsr#16
	ldr_ r1,memmap_tbl+0
	mov r2,gb_de,lsr#24
	add r1,r1,r2,lsl#8
	ldr r12,=XGB_RAM-0xC000+0xCEF5
	ldrb r2,[r12]
	ldrb r12,[r12,#1]
	add r2,r2,r12,lsl#8
	str gb_flg,[sp,#-4]!
	adr_ r12,xgb_hram-0x80
	ldrb r3,[r12,#0xAB]
	blx_long pcm_start
	ldr gb_flg,[sp],#4
	ldr r2,=PCM_STATE
	ldr r1,=784			@3C25-3C4E
	b 1f
0:	ldrb r0,[r2,#12]		@pcm.c has the sample, still or no more
	cmp r0,#0
	beq 2f				@(a state loaded in the middle of one: the game's own way)
	@The driver takes TIMA / 8 more bytes than 8 off its count, for the time its interrupt is late. Here that
	@may come up to a line before the overflow: TIMA is $FF then, and 31 bytes too many ended a sample early
	ldrh r0,[r2,#10]
	mov r1,gb_hl,lsr#16		@its source now
	strh r1,[r2,#10]
	sub r0,r1,r0
	sub r0,r0,#8
	sub r1,r0,#28
	cmp r1,#3
	bhi 0f
	ldr r12,=XGB_RAM-0xC000+0xCEF5
	ldrb r1,[r12]
	add r0,r0,r1
	strb r0,[r12]
	ldrb r1,[r12,#1]
	add r1,r1,r0,lsr#8
	strb r1,[r12,#1]
0:
	ldr r1,=636			@3C9D-3D03
1:	mov r0,cycles,asr#CYC_SHIFT
	cmp r1,r0
	bhi 3f
	mov r0,#0			@all of it
	strh r0,[r2,#14]
	sub cycles,cycles,r1,lsl#CYC_SHIFT
	ldrb r0,[gb_pc,#5]
	cmp r0,#0x1A
	addeq gb_pc,gb_pc,#0x3D04-0x3C9E
	addne gb_pc,gb_pc,#0x3C4F-0x3C26
	fetch 0
3:	add r0,r0,#4			@up to the end of the line, then this again
	subs r1,r1,r0
	movle r1,#1
	strh r1,[r2,#14]
	sub cycles,cycles,r0,lsl#CYC_SHIFT
	sub gb_pc,gb_pc,#1
	fetch 0
2:	adr_ r1,xgb_hram-0x80
	ldrb r0,[r1,#0xAC]
	mov gb_a,r0,lsl#24
	add gb_pc,gb_pc,#1
	fetch 12
	.ltorg

hack_noopl:	@no rows per OBJ palette and line (lcd.s opl_ocps): the game selects OBJ palettes in
	@the lines every frame and its picture is the same without them
	ldr r1,=oaml0_on
	ldrb r0,[r1]
	orr r0,r0,#4
	strb r0,[r1]
	b hack_done

hack_noblink:	@fullscreen.s fs_enterx, by the first letter: Zelda - Oracle of Seasons and Ages, or fsblink.c adds no sprites: Little Nicky
	mov r0,#0xC0	@loads other tiles for them before the next picture is drawn, NBA Hoopz had some of its players added in parts
	b 1f

	.pushsection .text,1	@(to hack_nobehind60, only run when a game is loaded: behind all the rest, which stays where it was)
hack_nogba:	@a GBC game that shows "only for Game Boy Color" on a GBA (as on the hardware; the GB mode
	@menu's "Sign in as GBA" is Yes on a GBA): it is not told so (gbamode_now)
	ldr r1,=oaml0_on
	ldrb r0,[r1]
	orr r0,r0,#8
	strb r0,[r1]
	b hack_done

gbamode_now:	@cpu_reset: r0 = 1 if the game is told it runs on a GBA (B = 1 at the start). r1 = ?. No flags
	ldrb_ r0,gbamode
	ldr r1,=oaml0_on
	ldrb r1,[r1]
	and r1,r1,#8
	bic r0,r0,r1,lsr#3
	bx lr

hack_nobehind:	@Scooby-Doo, The Flintstones (hack_flint): slower in full screen with the wait of fs_behind, and no better to look at
	mov r0,#3
	b 1f
hack_torn4:	@Dance Dance Revolution GB 2 and 3: with 16 lines for every frame it lost a tenth of those it shows, and halves of its arrows
	mov r0,#8
	b 1f
hack_tornok:	@Roger Clemens' MVP Baseball: its frames are hardly ever torn, but shown less evenly if they wait for the display
	mov r0,#0x20
	b 1f
hack_balloon:	@Balloon Fight GB: as the next ones, and no loop hacks
	mov r0,#1
	ldr r1,=game_flags
	strb r0,[r1]
	b hack_done
hack_rugrats:	@Rugrats - Time Travelers, Les Razmoket - Voyages dans le Temps: fullscreen.s fs_w463
	mov r0,#0x40
	b 1f
hack_grinch:	@lcd.s wp_obj: sprites on tiles with priority go behind the BG
	mov r0,#0x10
	b 1f
hack_nobehind60:	@Tintin in Tibet, Pocket Smash Out & Race Time: at a fixed rate of 60 only
	mov r0,#1
1:	ldr r1,=game_flags
	strb r0,[r1]
	b hack_countwait		@(as a game that is not in the list)
	.ltorg
	.popsection

hack_pushram:	@Wizardry Gaiden 3: gbz80.s _F9ram
	ldr r1,=_F9ram
	str r1,[r10,#0xF9*4]
	b hack_countwait		@(as a game that is not in the list)

hack_above:	@The Wild Thornberrys - Rambler: lcd.s ob_above. Others gained nothing by it, and Halloween Racer was 1 % slower
	mov r0,#0x10
	b 0f
hack_spriteline:	@Wedding Peach: lcd.s FF40_W_rare, fullscreen.s fs_w40t
	mov r0,#0x80
	b 0f
hack_nowait:	@NBA Jam 2001: fullscreen.s fs_lateask, fs_w40win
	mov r0,#0x40
	b 0f
hack_slugfest:	@Ken Griffey Jr.'s Slugfest: lcd.s objl_batch_W, fullscreen.s fs_oam_mark; and hack_bandline
	ldr r1,=game_flags
	mov r0,#4
	strb r0,[r1]
hack_bandline:	@Godzilla and others: fullscreen.s fs_bandline. It is no use to the others, and NBA Jam 2001 lost sprites by it
	mov r0,#0x20
	b 0f
hack_noasdrawn:	@Mortal Kombat 3, Battle Crusher: fullscreen.s fs_asdrawn
	mov r0,#8
	b 0f
hack_winlook:	@lcd.s win_look: BG2 is only the window's
	mov r0,#4
	b 0f
hack_snaphdma:	@Gold and Glory: io.s start_hdma puts the tiles written so far away for this frame (tiles_snap)
	mov r0,#1
0:	strb_ r0,hdma_kind
	b hack_countwait		@(as a game that is not in the list)

hack_phase:	@The wait loops' passes that come back within the line are done at once, and the rest of the line is run: the
	@CPU is where it would be on the GB as the line ends (phase_apply1). With the whole line gone (gbz80.s
	@speedhack_apply) the loop begins anew in every line, and when the VBlank comes between its read of the flag and
	@its branch, the game loses one more line behind it. These ran out of step with the GB by that: Boxxle's demo,
	@Double Dragon 3. It costs some 100 cycles a line of the wait, more than Logical has to spare: only for games that need it
	ldr r1,=phase_apply1
	str_ r1,hack_vec1
	ldr r1,=phase_apply2
	str_ r1,hack_vec2
	b hack_countwait		@(as a game that is not in the list)

hack_toshinden:	@Battle Arena Toshinden: more reads of FF00 in a frame (io.s JOY_POLL_SGB)
	mov r0,#0x80
	b 0f
hack_oamperm:	@Castlevania II - Belmont's Revenge: the sprites are in another OAM order in every frame;
	@full screen draws lines again only for other sprites (fs_oamperm)
	mov r0,#0x40
0:	ldr r1,=oaml0_on
	strb r0,[r1]
	b hack_countwait		@(as a game that is not in the list)

hack_ldhl:	@Mickey's Speedway: ld rr,nn is charged 16 cycles, 4 too many. Its logos' loop runs one
	@ld hl,$FF69 a line, right after its write to BCPS: that write gives the 4 back (FF68_W_ldhl).
	@And 15 add sp,e, which are charged 12 cycles, 4 too few
	ldr r1,=io_write_tbl
	ldr r0,=FF68_W_ldhl
	str r0,[r1,#0x68*4]
	ldr r1,=_E8_cycles
	ldr r0,.L_add_sp_16
	str r0,[r1]
	b hack_done
hack_ldnn:	@Star Wars: ld de,nn and ld hl,nn at their 12 cycles, not 16. Its VBlank interrupt was a line too long with
	@16 (lcd.s ff44_want_eq_0_or_1_handler)
	ldr r0,.L_add_sp_12
	ldr r1,=_11_cycles
	str r0,[r1]
	ldr r1,=_21_cycles
	str r0,[r1]
	b hack_countwait		@(as a game that is not in the list)
.L_add_sp_12:
	subs cycles,cycles,#12*CYCLE
.L_add_sp_16:
	subs cycles,cycles,#16*CYCLE

hack_objsnap:	@The Smurfs 2: the tiles go to the screen as they are when the game switches the
	@sprites off (lcd.s FF40_W_rare)
	ldr r1,=oaml0_on
	mov r0,#2
	strb r0,[r1]
	b hack_done

hack_get_game_number:
	ldr_ r1,memmap_tbl+0
	add r1,r1,#0x134
	adrl r12,hack_game_names
	
	mov r0,#0	@list entry number
	
hggn_trygame:
	mov r2,#0	@character index
0:
	ldrb r3,[r1,r2]
	ldrb r4,[r12,r2]
	cmp r3,r4
	bne hggn_nomatch
	cmp r3,#0
	beq hggn_match
	add r2,r2,#1
	cmp r2,#15
	blt 0b
hggn_match:
	movs r0,r0
	bx lr
hggn_nomatch:
0:
	ldrb r4,[r12,r2]
	add r2,r2,#1
	cmp r4,#0
	bne 0b
1:
	add r12,r12,r2
	ldrb r4,[r12]
	cmp r4,#0
	beq hggn_nomatch_done
	add r0,r0,#1
	b hggn_trygame
	
hggn_nomatch_done:
	mvns r0,#0
	bx lr

hack_lcd_high:
	mov r0,#3
	b 0f

hack_lcd:
	mov r0,#1
0:
	strb_ r0,lcdhack
	bl update_lcdhack
	b hack_done
	

hack_dw3:
	mov r0,#0xEB
	ldr r1,=0x01FD
	bl _pokevram
	ldr r1,=_EB_dw3
	str r1,[r10,r0,lsl#2]
	
	b hack_done

hack_harobots:	@02E9: ld a,($D879) \ or a \ jr z,02FF \ (a one-shot task, bank $17) \ 02FF: ld a,($C0A7) \
	@or a \ or a \ jr z,02E9. No HALT: the loop spins until VBlank sets $C0A7 (317 passes a frame).
	@The second or a becomes $EB: it ends the line while Z is set (the jr z after it is taken)
	ldr_ r2,memmap_tbl+0
	ldr r1,=0x02FF
	add r2,r2,r1
	ldrb r0,[r2]
	ldrb r1,[r2,#3]
	cmp r0,#0xFA
	cmpeq r1,#0xB7
	ldreqb r0,[r2,#4]
	cmpeq r0,#0xB7
	ldreqb r0,[r2,#5]
	cmpeq r0,#0x28
	bne hack_done
	mov r0,#0xEB
	ldr r1,=0x0303
	bl _pokevram
	ldr r1,=_EB_harobots
	str r1,[r10,r0,lsl#2]
	b hack_done
_EB_harobots:	@or a again: A and the flags are those of the or a before it
	tst gb_flg,#PSR_Z
	andne cycles,cycles,#CYC_MASK
	fetch 4

hack_handsoftime:	@024B: ld a,($C79D) \ or a \ jr z,0274 \ (task) \ 0274: ld a,($C79F) \ or a \ jp z,0307 \
	@... 0307: ld a,($C794) \ or a \ jp nz,042B \ ld a,($C5BE) \ or a \ jp z,024B. No HALT: 826 passes
	@a frame. The last or a (0311) becomes $EB: with all four flags clear it ends the line
	ldr_ r2,memmap_tbl+0
	ldr r1,=0x030E
	add r2,r2,r1
	ldrb r0,[r2]
	ldrb r1,[r2,#3]
	cmp r0,#0xFA
	cmpeq r1,#0xB7
	ldreqb r0,[r2,#4]
	cmpeq r0,#0xCA
	ldreqb r0,[r2,#5]
	cmpeq r0,#0x4B
	bne hack_done
	mov r0,#0xEB
	ldr r1,=0x0311
	bl _pokevram
	ldr r1,=_EB_handsoftime
	str r1,[r10,r0,lsl#2]
	b hack_done
hack_konami3:	@2132: call 2141 \ ld a,($D819) \ or a \ jr z,2132. 2141 switches to bank $0F, calls 6A02
	@and switches back; 6A02 returns at once while $D825 is 0. So with $D819 and $D825 both 0 a
	@pass changes nothing (two bank switches each time) and takes 224 cycles. The or a (2138)
	@becomes $EB, which skips the passes that end within the line, exactly as they would run
	ldr_ r2,memmap_tbl+0
	ldr r1,=0x2132
	add r2,r2,r1
	adr r3,.L_konami3_bytes
	mov r1,#0
0:	ldrb r0,[r3,r1]
	ldrb r12,[r2,r1]
	cmp r0,r12
	bne hack_done
	add r1,r1,#1
	cmp r1,#9
	blo 0b
	mov r0,#0xEB
	ldr r1,=0x2138
	bl _pokevram
	ldr r1,=_EB_konami3
	str r1,[r10,r0,lsl#2]
	ldr_ r2,memmap_tbl+0		@0202: ldh a,($B3) \ cp $FF \ jr nz,020F \ (xor a \ ldh ($B3),a \ ld hl,$0C15
	ldr r1,=0x0202			@\ rst $10) \ 020F: ld a,($C20F) \ and a \ jr z,0202, the wait of its menus: with
	add r2,r2,r1			@($B3) not $FF and ($C20F) 0 a pass (64 cycles) changes nothing. The and a (0212) becomes $D3
	adr r3,.L_konami3_bytes2
	mov r1,#0
0:	ldrb r0,[r3,r1]
	ldrb r12,[r2,r1]
	cmp r0,r12
	bne hack_done
	add r1,r1,#1
	cmp r1,#20
	blo 0b
	mov r0,#0xD3
	ldr r1,=0x0212
	bl _pokevram
	ldr r1,=_D3_konami3
	str r1,[r10,r0,lsl#2]
	b hack_done
.L_konami3_bytes2:
	.byte 0xF0,0xB3,0xFE,0xFF,0x20,0x07,0xAF,0xE0,0xB3,0x21,0x15,0x0C,0xD7,0xFA,0x0F,0xC2,0xA7,0x28,0xED,0xF3
	.align 2
.L_konami3_bytes:
	.byte 0xCD,0x41,0x21,0xFA,0x19,0xD8,0xB7,0x28,0xF7
	.align 2
_EB_konami3:	@or a; with A = ($D819) = 0 and ($D825) = 0 the passes that end within the line are skipped
	opOR gb_a,0
	tst gb_flg,#PSR_Z
	beq 1f
	ldr_ r1,memmap_tbl+0xD*4
	ldr r2,=0xD825
	ldrb r0,[r1,r2]
	cmp r0,#0
	bne 1f
	mov r1,cycles,asr#4		@whole passes of 224 cycles that end within the line: x*292/65536 <= x/224
	mov r0,#292
	mul r1,r0,r1
	movs r1,r1,lsr#16
	rsbne r0,r1,r1,lsl#3		@7*passes
	subne cycles,cycles,r0,lsl#9	@224*16 = 7*512
1:	fetch 4
_D3_konami3:	@and a; with A = ($C20F) = 0 and ($B3) not $FF the passes that end within the line are skipped
	opAND gb_a,0
	tst gb_flg,#PSR_Z
	beq 1f
	adr_ r1,xgb_hram-0x80
	ldrb r0,[r1,#0xB3]
	cmp r0,#0xFF
	beq 1f
	mov r1,cycles,asr#10		@whole passes of 64 cycles that end within the line
	sub cycles,cycles,r1,lsl#10
1:	fetch 4

hack_kokings:	@2058: ld a,1 / ldh ($4F),a / ld a,($C0DF) / ld c,a / ld hl,$C0E8 / cp 0 / jr z,202D /
	@ldh a,($44) / cp $90 / jr c,2058: waits for line 144, writing VBK on every pass, so the LY
	@wait hacks (FF44_analyze_code) don't take it. The ldh a,($44) (2067) becomes $EB
	ldr_ r2,memmap_tbl+0
	ldr r1,=0x2058
	add r2,r2,r1
	adr r3,.L_kokings_bytes
	mov r1,#0
0:	ldrb r0,[r3,r1]
	ldrb r12,[r2,r1]
	cmp r0,r12
	bne hack_done
	add r1,r1,#1
	cmp r1,#21
	blo 0b
	mov r0,#0xEB
	ldr r1,=0x2067
	bl _pokevram
	ldr r1,=_EB_kokings
	str r1,[r10,r0,lsl#2]
	b hack_done
.L_kokings_bytes:
	.byte 0x3E,0x01,0xE0,0x4F,0xFA,0xDF,0xC0,0x4F,0x21,0xE8,0xC0,0xFE,0x00,0x28,0xC6,0xF0,0x44,0xFE,0x90,0x38,0xEB
	.align 2
_EB_kokings:	@ldh a,($44) of the wait: with ($C0DF) not 0, lines before $8F end at once (line $8F runs
	@normally, as in ff44_want_ge); then the ldh a,($44) itself
	ldr_ r1,memmap_tbl+0xC*4
	ldr r2,=0xC0DF
	ldrb r0,[r1,r2]
	cmp r0,#0
	beq 1f
	ldrb_ r0,scanline
	cmp r0,#0x8F
	andlo cycles,cycles,#CYC_MASK
1:	ldr pc,[gb_optbl,#0xF0*4]

_EB_handsoftime:
	opOR gb_a,0
	tst gb_flg,#PSR_Z
	beq 1f
	ldr r1,=XGB_RAM-0xC000+0xC700
	ldrb r0,[r1,#0x9D]
	ldrb r2,[r1,#0x9F]
	orr r0,r0,r2
	ldrb r2,[r1,#0x94]
	orrs r0,r0,r2
	andeq cycles,cycles,#CYC_MASK
1:	fetch 4

hack_gta:	@Grand Theft Auto (E): 06CA: push bc / push hl / ldh a,($91) / ld hl,$FFBB / ld c,a / xor (hl) /
	@and b / ld b,a / xor (hl) / ld (hl),a / ld a,b / and c / pop hl / pop bc / ret gives the keys of B
	@newly pressed. Its menus (bank $DE, 522F) call it in a loop until one is, without HALT: 85 % of
	@the time there (80 % of full speed). The and c (06D8) becomes $EB: with no new key the line
	@ends (_EB_gta); the callers that ask once a frame lose the rest of one line
	ldr_ r2,memmap_tbl+0
	ldr r1,=0x06CA
	add r2,r2,r1
	adr r3,.L_gta_bytes
	mov r1,#0
0:	ldrb r0,[r3,r1]
	ldrb r12,[r2,r1]
	cmp r0,r12
	bne hack_done
	add r1,r1,#1
	cmp r1,#18
	blo 0b
	mov r0,#0xEB
	ldr r1,=0x06D8
	bl _pokevram
	ldr r1,=_EB_gta
	str r1,[r10,#0xEB*4]
	b hack_done
.L_gta_bytes:
	.byte 0xC5,0xE5,0xF0,0x91,0x21,0xBB,0xFF,0x4F,0xAE,0xA0,0x47,0xAE,0x77,0x78,0xA1,0xE1,0xC1,0xC9
	.align 2
_EB_gta:	@and c of the new keys routine (hack_gta)
	opAND gb_bc,8
	andeq cycles,cycles,#CYC_MASK
	fetch 4
hack_flint:	@The Flintstones - Burgertime in Bedrock (E, U): 2359: call 022D / ld a,($C1AA) / cp 1 /
	@jp c,2359 waits for its VBlank handler to count $C1AA, stirring its random number on every
	@pass (022D: x = x*17 + $5C93, low byte at $DFFF, high at $C0A2): half of the game's time
	@(76 % of full speed). The call becomes $EB (_EB_flint)
	ldr r1,=game_flags		@(hack_nobehind)
	mov r0,#3
	strb r0,[r1]
	ldr_ r2,memmap_tbl+0
	ldr r1,=0x2359
	add r2,r2,r1
	adr r3,.L_flint_bytes
	mov r1,#0
0:	ldrb r0,[r3,r1]
	ldrb r12,[r2,r1]
	cmp r0,r12
	bne hack_done
	add r1,r1,#1
	cmp r1,#11
	blo 0b
	ldr_ r2,memmap_tbl+0
	add r2,r2,#0x22C
	ldrb r0,[r2,#1]
	ldrb r1,[r2,#10]
	cmp r0,#0xFA
	cmpeq r1,#0xCB
	bne hack_done
	mov r0,#0xEB
	ldr r1,=0x2359
	bl _pokevram
	ldr r1,=_EB_flint
	str r1,[r10,#0xEB*4]
	b hack_done
.L_flint_bytes:
	.byte 0xCD,0x2D,0x02,0xFA,0xAA,0xC1,0xFE,0x01,0xDA,0x59,0x23
	.align 2
_EB_flint:	@the call of hack_flint. While ($C1AA) is 0 only an interrupt ends the loop: the passes that
	@end within the line, 264 cycles each, are done at once (the random number that many times
	@on; A, DE, HL and the flags as the last pass leaves them). The pass across the line's end,
	@and the one that leaves the loop, run as they are (the call itself)
	ldr_ r2,memmap_tbl+0x0C*4
	ldr r0,=0xC1AA
	ldrb r0,[r2,r0]
	cmp r0,#0
	bne 9f
	movs r1,cycles,asr#CYC_SHIFT
	ble 9f
	mov r0,#248			@passes: x*248/65536 <= x/264
	mul r1,r0,r1
	movs r1,r1,lsr#16
	beq 9f
	add r0,r1,r1,lsl#5		@264 = 8*33
	sub cycles,cycles,r0,lsl#(CYC_SHIFT+3)
	ldr r0,=0xC0A2
	ldrb r12,[r2,r0]
	ldr_ lr,memmap_tbl+0x0D*4
	ldr r0,=0xDFFF
	ldrb r0,[lr,r0]
	orr r0,r0,r12,lsl#8
	ldr r12,=0x5C93
1:	add gb_hl,r0,r0,lsl#4		@HL = x*17
	add r0,gb_hl,r12
	mov r0,r0,lsl#16
	mov r0,r0,lsr#16
	subs r1,r1,#1
	bne 1b
	mov gb_hl,gb_hl,lsl#16
	ldr r1,=0xDFFF
	strb r0,[lr,r1]
	mov r12,r0,lsr#8
	ldr r1,=0xC0A2
	strb r12,[r2,r1]
	and r1,r0,#0xFF			@D = the low byte, E = the high byte
	orr r1,r12,r1,lsl#8
	mov gb_de,r1,lsl#16
	mov gb_a,#0			@ld a,($C1AA) / cp 1
	mov gb_flg,#PSR_n|PSR_C|PSR_h
	sub gb_pc,gb_pc,#1
	fetch 0
9:	ldr pc,[r10,#0xCD*4]
	.ltorg
hack_elmo:	@Elmo in Grouchland (E, U): 08EE: ld a,($D9E2) / and a / jr nz,0902 / ... / 0902: call 0941 /
	@jr 08EE, with 0941: ldh a,($92) / and a / ret nz / ... Its task loop spins so, without HALT,
	@while both are not 0, until an interrupt clears one (77 % of the game's time; 70-88 % of
	@full speed). The jr at 0905 becomes $EB (_EB_elmo)
	ldr_ r2,memmap_tbl+0
	ldr r1,=0x08EE
	add r2,r2,r1
	adr r3,.L_elmo_bytes
	mov r1,#0
0:	ldrb r0,[r3,r1]
	ldrb r12,[r2,r1]
	cmp r0,r12
	bne hack_done
	add r1,r1,#1
	cmp r1,#25
	blo 0b
	mov r0,#0xEB
	ldr r1,=0x0905
	bl _pokevram
	ldr r1,=_EB_elmo
	str r1,[r10,#0xEB*4]
	b hack_done
.L_elmo_bytes:
	.byte 0xFA,0xE2,0xD9,0xA7,0x20,0x0E,0xFA,0xE1,0xD9,0xEA,0xE0,0xD9,0xCD,0x54,0x09,0x3E,0xFF,0xEA,0xE2,0xD9
	.byte 0xCD,0x41,0x09,0x18,0xE7
	.align 2
_EB_elmo:	@the jr 08EE of hack_elmo: with ($D9E2) and ($FF92) both not 0 the next pass comes back
	@here and only an interrupt changes that: the line ends
	sub gb_pc,gb_pc,#0x18
	ldr_ r2,memmap_tbl+0x0D*4
	ldr r0,=0xD9E2
	ldrb r0,[r2,r0]
	adr_ r1,xgb_hram-0x80
	cmp r0,#0
	ldrneb r0,[r1,#0x92]
	cmpne r0,#0
	andne cycles,cycles,#CYC_MASK
	fetch 12
	.ltorg
hack_crndiv:	@Cruis'n Exotica (U) (0921), David Beckham Soccer (E) (3437): HL / DE -> DE, rest HL, 16 steps
	@in a row after the leading zeros (ld c,l / ld b,h / xor a / ld h,a / ld l,a / 16 x rl c, rl b,
	@jr c into the steps / jp end; a step: rl l / rl h / ld a,l / sub e / ld l,a / ld a,h / sbc d /
	@ld h,a / jr nc,+1 / add hl,de / ccf / rl c / rl b; end: ld d,b / ld e,c / ret). Cruis'n: 13 %
	@of the race's time. Its ld c,l becomes $EB (_EB_div)
	adr r5,.L_div_addrs
0:	ldr r4,[r5],#4
	cmp r4,#0
	beq hack_done
	ldr_ r2,memmap_tbl+0
	add r2,r2,r4
	adr r3,.L_div_bytes
	mov r1,#0
1:	ldrb r0,[r3,r1]
	ldrb r12,[r2,r1]
	cmp r0,r12
	bne 0b
	add r1,r1,#1
	cmp r1,#11
	blo 1b
	mov r0,#0xEB
	mov r1,r4
	bl _pokevram
	ldr r1,=_EB_div
	str r1,[r10,#0xEB*4]
	b hack_done
.L_div_addrs:
	.word 0x0921,0x3437,0
.L_div_bytes:
	.byte 0x4D,0x44,0xAF,0x67,0x6F,0xCB,0x11,0xCB,0x10,0x38,0x6B
	.align 2
_EB_div:	@the division of hack_crndiv, step by step as the routine does it (the rest is 16 bits: a
	@divisor above $8000 loses bits as there), with its cycles; A, BC, HL and the flags as it leaves
	@them, then on at its end (ld d,b / ld e,c / ret)
	mov gb_bc,gb_hl,lsr#16
	mov gb_bc,gb_bc,lsl#16
	mov r1,gb_de,lsr#16
	mov r1,r1,lsl#16
	mov gb_hl,#0
	mov gb_a,#0			@(here: A)
	mov gb_flg,#0			@(here: the carry)
	mov r2,#20
	mov r12,#16
0:	movs gb_bc,gb_bc,lsl#1		@leading zeros
	add r2,r2,#24
	bcs 2f
	cmp r12,#15			@(jr c twice, then jp c: 4 more)
	addlo r2,r2,#4
	subs r12,r12,#1
	bne 0b
	add r2,r2,#16
	b 5f
2:	add r2,r2,#4
	cmp r12,#15
	addlo r2,r2,#4
	mov gb_flg,#1
3:	mov gb_hl,gb_hl,lsl#1		@17 - rotations so far steps
	orr gb_hl,gb_hl,gb_flg,lsl#16
	subs r0,gb_hl,r1
	mov gb_a,r0,lsr#24
	movcs gb_hl,r0
	addcs r2,r2,#72
	addcc r2,r2,#76
	movcs r0,#0x10000
	movcc r0,#0
	movs gb_bc,gb_bc,lsl#1
	orr gb_bc,gb_bc,r0
	movcs gb_flg,#1
	movcc gb_flg,#0
	subs r12,r12,#1
	bne 3b
5:	mov gb_a,gb_a,lsl#24
	cmp gb_flg,#0
	movne gb_flg,#PSR_C
	tst gb_bc,#0xFF000000
	orreq gb_flg,gb_flg,#PSR_Z
	add gb_pc,gb_pc,#0x194
	add gb_pc,gb_pc,#1
	sub cycles,cycles,r2,lsl#CYC_SHIFT
	fetch 0
	.ltorg
hack_andpoll:	@and n with the wait check (_E6_poll): for games that wait in "ld hl,nn / ld a,(hl) / and n /
	@jr nz,-8" in a bank that cannot be patched (Konami Winter Games (E): $C68A, bank 5 at 44C1,
	@451F, 45F9, 464F; 63 % of its time in its event intros, 89 % of full speed)
	ldr r1,=_E6_poll
	str r1,[r10,#0xE6*4]
	b hack_done
_E6_poll:	@and n; followed by jr nz,-8 after ld a,(hl), with the result not 0: only an interrupt can
	@change (hl), the line ends
	ldrb r0,[gb_pc],#1
	mov gb_flg,#PSR_h
	ands gb_a,gb_a,r0,lsl#24
	orreq gb_flg,gb_flg,#PSR_Z
	beq 1f
	ldrb r0,[gb_pc]
	ldrb r1,[gb_pc,#1]
	cmp r0,#0x20
	cmpeq r1,#0xF8
	ldreqb r0,[gb_pc,#-3]
	cmpeq r0,#0x7E
	andeq cycles,cycles,#CYC_MASK
1:	fetch 8
	.ltorg
hack_qix:	@Qix Adventure (E): 1780: ld hl,$D009 / ld a,(hl) / inc a / ld (hl),a / ld hl,$C5D9 / ld a,(hl+) /
	@ld h,(hl) / ld l,a / ld a,l / or h / jr z,1780. Its main loop waits so for its interrupt to
	@set the pointer at $C5D9, counting the passes in $D009; no HALT, half of the game's time
	@(73 % of full speed in its menus and levels). The or h (178D) becomes $EB (_EB_qix)
	ldr_ r2,memmap_tbl+0
	ldr r1,=0x1780
	add r2,r2,r1
	adr r3,.L_qix_bytes
	mov r1,#0
0:	ldrb r0,[r3,r1]
	ldrb r12,[r2,r1]
	cmp r0,r12
	bne hack_done
	add r1,r1,#1
	cmp r1,#16
	blo 0b
	mov r0,#0xEB
	ldr r1,=0x178D
	bl _pokevram
	ldr r1,=_EB_qix
	str r1,[r10,#0xEB*4]
	b hack_done
.L_qix_bytes:
	.byte 0x21,0x09,0xD0,0x7E,0x3C,0x77,0x21,0xD9,0xC5,0x2A,0x66,0x6F,0x7D,0xB4,0x28,0xF0
	.align 2
_EB_qix:	@or h of the Qix Adventure wait (hack_qix). While the result is 0 nothing but an interrupt
	@can end the loop: the passes that end within the line, 84 cycles each, are done at once,
	@($D009) gets their number added; the pass across the line's end runs as it is
	and r0,gb_hl,#0xFF000000
	opOR r0,0
	bne 1f
	movs r1,cycles,asr#CYC_SHIFT
	ble 1f
	ldr r0,=780			@passes: x*780/65536 <= x/84
	mul r1,r0,r1
	movs r1,r1,lsr#16
	beq 1f
	ldr_ r2,memmap_tbl+0x0D*4
	ldr r0,=0xD009
	ldrb r12,[r2,r0]
	add r12,r12,r1
	strb r12,[r2,r0]
	add r0,r1,r1,lsl#2		@84*passes = 4*(21*passes)
	add r0,r0,r1,lsl#4
	sub cycles,cycles,r0,lsl#(CYC_SHIFT+2)
1:	fetch 4
	.ltorg
hack_drymouth:
	mov r0,#0xEB
	ldr r1,=0x33D2
	bl _pokevram
	ldr r1,=_EB_drymouth
	str r1,[r10,r0,lsl#2]
	
	mov r0,#0xD3
	ldr r1,=0x314A
	bl _pokevram
	ldr r1,=_D3_drymouth
	str r1,[r10,r0,lsl#2]
	
	b hack_done

hack_bionic:
@	mov r0,#0xEC
@	ldr r1,=0x391B
@	bl _pokevram
@	ldr r1,=_EC_memcpy
@	str r1,[r10,r0,lsl#2]
	mov r0,#0xEC
	ldr r1,=0x390E
	bl _pokevram
	ldr r1,=_EC_bionic
	str r1,[r10,r0,lsl#2]

	@patch the delay loop code - speedhack finder finds something else instead and it's slow
	adr r1,0f
	ldr_ r0,memmap_tbl+0
	mov r2,#0x10
	bl_long memcpy
	ldr_ r0,memmap_tbl+0
	add r0,r0,#0x0300
	add r0,r0,#0x00D8
	mov r1,#0x03
	str r1,[r0]
	ldr r1,[r0,#-4]
	bic r1,#0xFF000000
	orr r1,#0xCD000000
	str r1,[r0,#-4]
	ldr r1,[r0,#4]
	bic r1,#0x000000FF
	str r1,[r0,#4]
	b hack_done
0:
	.byte 0xC3,0x13,0x38,0xFA,0x4A,0xC1,0xA7,0x20,0x05,0xFB,0x76,0x00,0x18,0xF5,0xC9,0x00

hack_rampoll:	@ld a,(nnnn) with the RAM wait check (_FA_poll, io.s): only for games that need it,
	@as it costs every ld a,(nnnn) a few cycles (Freestyle Scooter 3.5 points with it everywhere)
	ldr r1,=_FA_poll
	str r1,[r10,#0xFA*4]
	b hack_done

hack_chongwu:	@Chong Wu Xiao Jing Ling (Unl): 01E0 sets its mapper ($7003 = $60, bank $20), expects $5D at
	@$41C3 and jumps into the middle of other code if it reads anything else (jp nz,$0780 at 01F2):
	@never a picture. Nothing else in the ROM uses that register and what it does is not known (as
	@MBC5, mGBA included, the byte is $69): the jump becomes three nops
	ldr_ r2,memmap_tbl+0
	add r2,r2,#0x1E0
	ldrb r0,[r2,#1]			@ld hl,$7003
	ldrb r1,[r2,#3]
	cmp r0,#0x21
	cmpeq r1,#0x70
	ldreqb r0,[r2,#0x12]		@jp nz,$0780
	ldreqb r1,[r2,#0x14]
	cmpeq r0,#0xC2
	cmpeq r1,#0x07
	bne hack_done
	mov r4,#2
0:	mov r0,#0
	ldr r1,=0x1F2
	add r1,r1,r4
	bl _pokevram
	subs r4,r4,#1
	bpl 0b
	b hack_done

hack_ntnew:	@NT "new" carts: their mapper's write handlers over MBC5's (mappers.s nt_W0)
	ldr r1,=nt_W0
	str_ r1,writemem_tbl
	str_ r1,writemem_tbl+4
	ldr r1,=nt_W1
	str_ r1,writemem_tbl+8
	str_ r1,writemem_tbl+12
	b hack_done

hack_nodelay:	@Shengui Diguo Zhi Emo Cheng (Unl): sums $0200-$3FFF at the start (bank $1C:4D0C, to $D7D7)
	@and clears its RAM after the intro when the sum is not $87D1 (bank $34:4AC7), which left the
	@screen white: hack_delay had put $F4 over the two dec bc at 13B1 and 13B9. $F4 gets a handler
	@of its own here, so hack_delay leaves the ROM alone. Three other games carry the same title
	@(Castlevania EMO Demo, Pian Wai Zhang Huang Jin Tai Yang, Yong Zhe Dou E Long VIII): they
	@have their loops elsewhere and keep the patch. Both ways go on as a game without an entry
	@(hack_countwait), as before. hack_delayloops and hack_cntwait know the game by this handler and
	@replace nothing either (a $FC over the jr nz at $0CEE gave tile rubbish for the title)
	ldr_ r1,memmap_tbl+0
	add r1,r1,#0x1300
	ldrb r0,[r1,#0xB1]
	ldrb r2,[r1,#0xB9]
	cmp r0,#0x0B
	cmpeq r2,#0x0B
	bne hack_countwait
hack_nodelay2:	@Airaki: adds up its whole ROM at the start, "CHECKSUM ERROR" with a byte replaced
	adr r1,_F4_nodelay
	str r1,[r10,#0xF4*4]
	b hack_countwait
_F4_nodelay:
	ldr pc,0f
0:	.word _lockup
hack_cphlpoll:	@cp (hl) with the wait check (_BE_poll, io.s)
	ldr r1,=_BE_poll
	str r1,[r10,#0xBE*4]
	b hack_done

hack_doki:	@push hl / ld hl,$FFnn / ld a,(hl) / cp (hl) / jr z,-3 / ld hl,$FFmm / ld a,(hl) / or a /
	@jr nz,-4 in bank 0 (Doki x Doki 1809, Dondoko-tou 19A4, Sylvanian Families 3 1930): waits for
	@its interrupt to change $FFnn, then to clear $FFmm. cp (hl) becomes $D3, cp (hl) with the wait
	@check (_BE_poll), as does the cp (hl) of the same $FFnn wait that follows (push af / push hl /
	@ld hl,$FFnn ...); the $FFmm wait is left to the wait finder. Hamster Club, Sylvania Family 2
	@and Shounen Soccer have the same code but run 1-3% slower with it
	ldr_ r2,memmap_tbl+0
	add r2,r2,#0x100
	adr r3,.L_doki_bytes
0:	mov r1,#0
1:	ldrb r0,[r3,r1]
	cmp r0,#0			@0: any byte
	ldrneb r12,[r2,r1]
	cmpne r0,r12
	bne 2f
	add r1,r1,#1
	cmp r1,#15
	blo 1b
	b 3f
2:	add r2,r2,#1
	ldr_ r0,memmap_tbl+0
	sub r0,r2,r0
	cmp r0,#0x3F00
	blo 0b
	b hack_done
3:	ldr_ r0,memmap_tbl+0
	sub r3,r2,r0			@GB address of the loop
	mov r0,#0xD3
	add r1,r3,#5
	bl _pokevram
	ldr r1,=_BE_poll
	str r1,[r10,#0xD3*4]
	ldr_ r2,memmap_tbl+0
	add r2,r2,r3
	ldrb r12,[r2,#2]		@nn
	mov r1,#15
4:	add r0,r2,r1			@F5 E5 21 nn FF 7E BE 28
	ldrb r0,[r0,#3]
	cmp r0,r12
	addeq r0,r2,r1
	ldreqb r0,[r0,#2]
	cmpeq r0,#0x21
	addeq r0,r2,r1
	ldreqb r0,[r0,#6]
	cmpeq r0,#0xBE
	addeq r0,r2,r1
	ldreqb r0,[r0,#7]
	cmpeq r0,#0x28
	beq 5f
	add r1,r1,#1
	cmp r1,#0x28
	blo 4b
	b hack_done
5:	add r1,r1,r3
	add r1,r1,#6
	mov r0,#0xD3
	bl _pokevram
	b hack_done
hack_missile:	@Missile Command (E) (CGB): "L: ld a,($C0C5) / and n / jr nz,L" (0326, 05A2, 3401, 3412...),
	@waits for its interrupt to clear a bit; no HALT, half of the game's time between levels (88 %
	@of full speed there). Each and n of these loops in bank 0 becomes $EB (_EB_andwait), the one
	@of the wait for bit 3 to be set $D3 (_D3_andwait)
	ldr_ r4,memmap_tbl+0
	add r5,r4,#0x4000
	sub r5,r5,#16
	add r4,r4,#0x150
0:	ldrb r0,[r4],#1
	cmp r0,#0xFA
	bne 1f
	ldrb r0,[r4]
	ldrb r1,[r4,#1]
	cmp r0,#0xC5
	cmpeq r1,#0xC0
	ldreqb r0,[r4,#2]
	cmpeq r0,#0xE6
	bne 1f
	ldrb r0,[r4,#4]
	ldrb r1,[r4,#5]
	cmp r0,#0x20			@jr nz,L
	cmpeq r1,#0xF9
	moveq r0,#0xEB
	beq 2f
	cmp r0,#0x28			@3408: jr z,33EF, where ld a,($C0C5) / and 4 / jr 3408 is all there is:
	cmpeq r1,#0xE0			@the wait for bit 3 to be set (half of the time between levels)
	bne 1f
	mov r0,#0xD3
2:	ldr_ r2,memmap_tbl+0
	sub r1,r4,r2
	add r1,r1,#2
	bl _pokevram
	ldr r1,=_EB_andwait
	str r1,[r10,#0xEB*4]
	ldr r1,=_D3_andwait
	str r1,[r10,#0xD3*4]
1:	cmp r4,r5
	blo 0b
	b hack_done
_D3_andwait:	@and n of the wait for a bit to be set (hack_missile): the line ends while the result is 0
	ldrb r0,[gb_pc],#1
	mov gb_flg,#PSR_h
	ands gb_a,gb_a,r0,lsl#24
	orreq gb_flg,gb_flg,#PSR_Z
	andeq cycles,cycles,#CYC_MASK
	fetch 8
_EB_andwait:	@and n of "L: ld a,(nn) / and n / jr nz,L" (hack_missile): while the result is not 0
	@nothing but an interrupt can change it: the line ends
	ldrb r0,[gb_pc],#1
	mov gb_flg,#PSR_h
	ands gb_a,gb_a,r0,lsl#24
	orreq gb_flg,gb_flg,#PSR_Z
	andne cycles,cycles,#CYC_MASK
	fetch 8
	.ltorg
hack_bmmax:	@Bomberman Max (5 versions): its frame wait L: call rng / ld a,($FF88) / and a / jr z,L
	@steps its random number on every pass, 232 cycles (rng: push af/hl/bc, ($C1D3) += ($C1D6) + 7
	@+ C + D + E, pop, ret): 360 passes a frame, 20 % of the game's time. Found by its bytes in
	@bank 0 (its place differs per version); the and a becomes $EB (_EB_bmmax)
	ldr_ r4,memmap_tbl+0
	add r5,r4,#0x4000
	sub r5,r5,#16
	add r4,r4,#0x150
0:	ldrb r0,[r4],#1
	cmp r0,#0xCD
	bne 1f
	adr r2,.L_bmmax_loop
	mov r1,#2
2:	ldrb r0,[r2,r1]
	ldrb r3,[r4,r1]
	cmp r0,r3
	bne 1f
	add r1,r1,#1
	cmp r1,#8
	blo 2b
	ldrb r0,[r4]			@the rng routine, also in bank 0
	ldrb r1,[r4,#1]
	orr r0,r0,r1,lsl#8
	cmp r0,#0x3F00
	bhs 1f
	ldr_ r2,memmap_tbl+0
	add r2,r2,r0
	adr r3,.L_bmmax_rng
	mov r1,#0
3:	ldrb r0,[r3,r1]
	ldrb r12,[r2,r1]
	cmp r0,r12
	bne 1f
	add r1,r1,#1
	cmp r1,#23
	blo 3b
	ldr_ r2,memmap_tbl+0
	sub r1,r4,r2
	add r1,r1,#5			@the and a
	mov r0,#0xEB
	bl _pokevram
	ldr r1,=_EB_bmmax
	str r1,[r10,r0,lsl#2]
	b hack_done
1:	cmp r4,r5
	blo 0b
	b hack_done
.L_bmmax_loop:	@after the CD: rng lo, hi (any), then these from byte 2 on
	.byte 0x00,0x00,0xFA,0x88,0xFF,0xA7,0x28,0xF7
.L_bmmax_rng:
	.byte 0xF5,0xE5,0xC5,0xFA,0xD3,0xC1,0x47,0xFA,0xD6,0xC1,0xC6,0x07,0x80,0x81,0x82,0x83
	.byte 0xEA,0xD3,0xC1,0xC1,0xE1,0xF1,0xC9
	.align 2
_EB_bmmax:	@and a of the Bomberman Max frame wait (hack_bmmax). While A ($FF88) is 0 nothing but the
	@line's end can end the loop: the passes that end within the line are done at once, each
	@adding ($C1D6) + 7 + C + D + E to ($C1D3) as the rng does. Then the and a itself
	opAND gb_a,0
	bne 1f
	mov r1,cycles,asr#4
	cmp r1,#232
	blt 1f
	ldr r0,=282			@passes: x*282/65536 <= x/232
	mul r1,r0,r1
	movs r1,r1,lsr#16
	beq 1f
	ldr r2,=XGB_RAM-0xC000+0xC100
	ldrb r0,[r2,#0xD6]
	add r0,r0,#7
	add r0,r0,gb_bc,lsr#16		@C (low byte)
	add r0,r0,gb_de,lsr#16		@E
	add r0,r0,gb_de,lsr#24		@D
	mul r0,r1,r0
	ldrb r12,[r2,#0xD3]
	add r12,r12,r0
	strb r12,[r2,#0xD3]
	mov r0,#232
	mul r0,r1,r0
	sub cycles,cycles,r0,lsl#4
1:	fetch 4
	.ltorg
.L_doki_bytes:
	.byte 0xE5,0x21,0,0xFF,0x7E,0xBE,0x28,0xFD,0x21,0,0xFF,0x7E,0xB7,0x20,0xFC
	.align 2

hack_heroes:	@2C8D: ld a,($C50D) \ or a \ jr z,+9 \ ...($C507)>=($C506) exits \ 2C9C: ld hl,$C509 \
	@16-bit inc of $C509 (written only) \ jr 2C8D. Its interrupt sets $C50D and counts $C507:
	@2C9C becomes halt \ jr 2C8D, which waits as the GB did
	ldr_ r2,memmap_tbl+0
	ldr r1,=0x2C9C
	add r2,r2,r1
	ldrb r0,[r2]
	ldrb r1,[r2,#1]
	cmp r0,#0x21
	cmpeq r1,#0x09
	ldreqb r0,[r2,#2]
	cmpeq r0,#0xC5
	bne hack_done
	mov r0,#0x76			@halt
	ldr r1,=0x2C9C
	bl _pokevram
	mov r0,#0x18			@jr 2C8D
	ldr r1,=0x2C9D
	bl _pokevram
	mov r0,#0xEE
	ldr r1,=0x2C9E
	bl _pokevram
	b hack_done

hack_mode3_bands:	@mode3_sprites per 8-line band (lcd.s mode3_count_bands; Pocket Love 2)
	ldr r1,=mode3_band_on
	mov r0,#1
	strb r0,[r1]
	ldr r1,=mode3_hook_a		@the line handlers call mode3_band_hook
	bl 0f
	ldr r1,=mode3_hook_b
	bl 0f
	b hack_done
0:	ldr r2,=mode3_band_hook	@bl mode3_band_hook at r1
	sub r2,r2,r1
	sub r2,r2,#8
	mov r2,r2,lsl#6
	mov r2,r2,lsr#8
	orr r2,r2,#0xEB000000
	str r2,[r1]
	bx lr

hack_oaml0:	@Lucky Luke: the tiles written in a frame wait for the sprite DMA at line 0 of the next
	@(lcd.s oaml0_hold)
	ldr r1,=oaml0_on
	mov r0,#1
	strb r0,[r1]
	b hack_done

hack_oaml0_cgb:	@hack_oaml0 for a GBC game only (CGB flag at $0143)
	ldr_ r1,memmap_tbl+0
	ldrb r0,[r1,#0x143]
	tst r0,#0x80
	bne hack_oaml0
	b hack_done

hack_obiwan_e:	@(E): the HALT flag too
	mov r0,#48
	ldr r1,=oaml0_on
	strb r0,[r1]
	b hack_halt_flag
hack_obiwan:	@Star Wars Episode I - Obi-Wan's Adventures writes the hero's OBJ palette anew on nearly
	@every line he stands on, never in the vblank, and is slower than real time:
	@bit 4: full screen does not wait for the vblank when behind (fs_behind)
	@bit 5: palette 0 has its rows also when he stands across line 75 (lcd.s opl_frame_end)
	mov r0,#48
	ldr r1,=oaml0_on
	strb r0,[r1]
	b hack_countwait		@(as a game that is not in the list)

hack_halt_flag:	@only the HALT flag counts as halted in checkIRQDelayed (Star Wars Episode I)
	ldr r1,=halt_at_pc_cmp
	ldr r0,=0xE3520C01		@cmp r2,#0x100: never
	str r0,[r1]
	b hack_done

hack_popeye:	@0690: push de \ push hl \ ld e,16 \ ($FFAC)=0 \ 16 times: if ($FFA4)&1: ($FFAC)+=($FFA8)
	@\ srl/rr ($FFA5/A4) \ sla/rl ($FFA8/A9) \ dec e \ pop hl \ pop de \ ret: 58% of Popeye's time
	ldr_ r2,memmap_tbl+0
	add r2,r2,#0x0600
	add r2,r2,#0x0092
	adr r12,.L_popeye_bytes
	mov r1,#0
0:	ldrb r0,[r2,r1]
	ldrb r3,[r12,r1]
	cmp r0,r3
	bne hack_done
	add r1,r1,#1
	cmp r1,#44
	bne 0b
	mov r0,#0xEB
	ldr r1,=0x0692
	bl _pokevram
	ldr r1,=_EB_popeye
	str r1,[r10,r0,lsl#2]
	mov r0,#0xEC
	ldr r1,=0x069A
	bl _pokevram
	ldr r1,=_EC_popeye
	str r1,[r10,r0,lsl#2]
	b hack_done
.L_popeye_bytes:	@0692-06BD
	.byte 0x1E,0x10,0x21,0xAC,0xFF,0x97,0x22,0x77,0xF0,0xA4,0xE6,0x01,0x28,0x0B,0x21,0xAC
	.byte 0xFF,0xF0,0xA8,0x86,0x22,0xF0,0xA9,0x8E,0x77,0x21,0xA5,0xFF,0xCB,0x3E,0x2B,0xCB
	.byte 0x1E,0x21,0xA8,0xFF,0xCB,0x26,0x23,0xCB,0x16,0x1D,0x20,0xDC
	.align 2

hack_conker:
	@enable RAM address mode for speed hacks
	ldrb_ r0,speedhack_mode
	orr r0,r0,#1
	strb_ r0,speedhack_mode
	b hack_done


wayforward_hacks:
	mov r11,r0
	cmp r0,#0
	@patch _F4 code, either 7E for shantae, or 7B for all other games
	moveq r1,#0x7E
	movne r1,#0x7B
	ldr r2,=wf_f4_add
	strb r1,[r2]
	@patch _FC code, either 04 for zapped, or 05 for all other games
	cmp r0,#4
	mov r1,#4
	movne r1,#5
	ldr r2,=wf_fc_byte
	strb r1,[r2]
	
	
	ldr r12,=wayforward_misc_addresses
	add r12,r12,r0,lsl#2
	ldrh r1,[r12],#2
	ldr r2,=dmaBaseAddress
	str r1,[r2]
	ldrh r1,[r12],#2
	ldr r2,=XGB_RAM - 0xC000
	add r1,r1,r2
	ldr r2,=wf_rng_addr
	str r1,[r2]

	@set DMA MODE to 2 (Wayforward, shantae, etc...)
	mov r1,#2
	ldr r2,=_dmamode
	strb r1,[r2]
	strb_ r1,hdma_kind
	
	adr r3,wayforward_hack_bytes
	adr r4,wayforward_hack_instructions
	adr r5,wayforward_hack_addresses
	mov r1,#20
	mla r5,r0,r1,r5
	
	mov r6,#10
0:
	ldrb r0,[r3],#1
	ldr r1,[r4],#4
	@store to instruction table
	str r1,[r10,r0,lsl#2]
	ldrh r1,[r5],#2
	movs r1,r1
	blne _pokevram
	subs r6,r6,#1
	bgt 0b
	
	cmp r11,#4
	@different RNG for zapped
	ldreq r1,=_EB_2
	streq r1,[r10,#0xEB*4]

hack_countwait:	@a game without an entry above: the wait loop that Heroes of Might and Magic has too
	@(hack_heroes), found by its bytes in bank 0:
	@  L: ld hl,limit / ld a,(count) / cp (hl) / jr nc,exit / ld hl,passes / ld a,(hl+) /
	@     ld h,(hl) / ld l,a / inc hl / ld a,l / ld (passes),a / ld a,h / ld (passes+1),a / jr L
	@  exit: xor a / ld (count),a / ld (passes),a / ld (passes+1),a
	@It counts its passes, in a word nothing else reads, until its interrupt has counted to the
	@limit: 340,000 cycles a frame in Barbie - Ocean Discovery (6 languages) and wherever Harry
	@Potter 1 and 2, Caterpillar Construction Zone, Ironman - X-O Manowar and Super Return of the
	@Jedi wait. "ld hl,passes" becomes halt / jr L, which waits as the GB did
	ldr_ r4,memmap_tbl+0
	add r5,r4,#0x4000
	sub r5,r5,#32
	add r4,r4,#0x150
0:	ldrb r1,[r4],#1			@(the byte stays in r1 for all three checks)
	cmp r1,#0x21			@ld hl,nn / ld a,(nn)
	ldreqb r0,[r4,#2]
	cmpeq r0,#0xFA
	beq 2f
	cmp r1,#0xFA			@ld a,(nn): hack_addwait or hack_cntwait, below
	beq 8f
	cmp r1,#0x34			@inc (hl): hack_incwait or hack_incloop, below
	beq 9f
1:	cmp r4,r5
	blo 0b
	b hack_done
9:	ldrb r0,[r4]
	cmp r0,#0xFA			@inc (hl) / ld a,(nn)
	beq 6f
	@hack_incloop: the loop without an end "L: inc (hl) / jr L", which counts in a byte of RAM while
	@the game's interrupt routines do the work: Tokimeki Memorial Pocket (both) and Xin Tiao Hui Yi
	@spend 56 % of their intro's time there. Its jr becomes $DB (_DB_incloop), which does the passes
	@of a line at once, unless a game's own hack has taken $DB. Not in a game that sums its bank 0
	@(hack_nodelay). The search goes on
	cmp r0,#0x18
	ldreqb r0,[r4,#1]
	cmpeq r0,#0xFD
	bne 1b
	ldr r0,[r10,#0xF4*4]
	ldr r1,=_F4_nodelay
	cmp r0,r1
	beq 1b
	ldr r0,[r10,#0xDB*4]
	ldr r1,=_lockup
	cmp r0,r1
	ldrne r1,=_DB_incloop
	cmpne r0,r1
	bne 1b
	ldr_ r2,memmap_tbl+0
	sub r1,r4,r2
	mov r0,#0xDB
	bl _pokevram
	ldr r1,=_DB_incloop
	str r1,[r10,#0xDB*4]
	b 1b
8:	ldrb r0,[r4,#2]
	cmp r0,#0xC6			@ld a,(nn) / add a,n
	beq 5f
	cmp r0,#0x3C			@ld a,(nn) / inc a
	beq 7f
	b 1b
2:	adr r2,.L_countwait_bytes	@the other bytes: (place from the first ld hl, byte)
	bl 3f
	bne 1b
	b 4f
3:	ldrb r0,[r2],#1			@-> eq: the bytes at r4-1 are those of the list r2
	ldrb r1,[r2],#1
	cmp r0,#0xFF
	bxeq lr
	add r0,r4,r0
	ldrb r0,[r0,#-1]
	cmp r0,r1
	beq 3b
	bx lr
5:	@hack_addwait: a loop that waits for its interrupt to set a byte of HRAM and adds a constant
	@to a byte of RAM on every pass, 18 M-cycles each:
	@  L: ld a,(nn) / add a,n / ld (nn),a / ldh a,(m) / cp k / jr c,L
	@Adventures of the Smurfs stirs its random number so wherever it waits for a frame: 86 % of
	@its time. The ld a,(nn) becomes _EB_addwait, which does the passes of the line at once
	adr r2,.L_addwait_bytes
	bl 3b
	bne 1b
	ldrb r0,[r4]			@the same nn twice, in $C000-$CFFF; m in HRAM
	ldrb r1,[r4,#5]
	cmp r0,r1
	ldreqb r0,[r4,#1]
	ldreqb r1,[r4,#6]
	cmpeq r0,r1
	bne 1b
	and r0,r0,#0xF0
	cmp r0,#0xC0
	bne 1b
	ldrb r0,[r4,#8]
	cmp r0,#0x80
	blo 1b
	ldr_ r2,memmap_tbl+0
	sub r1,r4,r2
	sub r1,r1,#1
	mov r0,#0xEB
	bl _pokevram
	ldr r1,=_EB_addwait
	str r1,[r10,#0xEB*4]
	b hack_done
4:	ldrb r0,[r4,#9]			@the same word in ld hl,passes and ld (passes),a
	ldrb r1,[r4,#17]
	cmp r0,r1
	ldreqb r0,[r4,#10]
	ldreqb r1,[r4,#18]
	cmpeq r0,r1
	bne 1b
	ldr_ r2,memmap_tbl+0
	sub r6,r4,r2
	add r6,r6,#8			@ld hl,passes
	mov r0,#0x76			@halt
	mov r1,r6
	bl _pokevram
	mov r0,#0x18			@jr L
	add r1,r6,#1
	bl _pokevram
	mov r0,#0xF4
	add r1,r6,#2
	bl _pokevram
	b hack_done
6:	@hack_incwait: a loop that counts its passes in a byte of RAM until its interrupt sets another,
	@11 M-cycles each:  L: inc (hl) / ld a,(nn) / or a / jr z,L
	@Blade, Azarashi Sentai Inazuma, Cardcaptor Sakura - Tomoe Shougakkou Daiundou, Ojarumaru and
	@the Nakayoshi series (12 ROMs) wait so for every frame: about 70 % of their time. The inc (hl)
	@becomes _EB_incwait, which does the passes of the line at once
	adr r2,.L_incwait_bytes
	bl 3b
	bne 1b
	ldrb r0,[r4,#2]			@nn in $C000-$CFFF
	and r0,r0,#0xF0
	cmp r0,#0xC0
	bne 1b
	ldr_ r2,memmap_tbl+0
	sub r1,r4,r2
	sub r1,r1,#1
	mov r0,#0xEB
	bl _pokevram
	ldr r1,=_EB_incwait
	str r1,[r10,#0xEB*4]
	b hack_done
7:	@hack_cntwait: a loop that counts its passes in a byte of RAM until its interrupt sets a byte of
	@HRAM, 16 M-cycles each:  L: ld a,(nn) / inc a / ld (nn),a / ldh a,(m) / and a / jr z,L  (or a too)
	@Shin Megami Tensei Trading Card - Card Summoner waits so for every frame, 48 % of its instructions,
	@and runs at 83 % there; Power Rangers - Lightspeed Rescue 65 %. The ld a,(nn) becomes $E4
	@(_E4_cntwait), which does the passes of the line at once. Not in a game that sums its bank 0
	@(hack_nodelay)
	ldr r0,[r10,#0xF4*4]
	ldr r2,=_F4_nodelay
	cmp r0,r2
	beq 1b
	adr r2,.L_cntwait_bytes
	bl 3b
	bne 1b
	ldrb r0,[r4,#8]
	cmp r0,#0xA7
	cmpne r0,#0xB7
	bne 1b
	ldrb r0,[r4]			@the same nn twice
	ldrb r1,[r4,#4]
	cmp r0,r1
	ldreqb r0,[r4,#1]
	ldreqb r1,[r4,#5]
	cmpeq r0,r1
	bne 1b
	and r0,r0,#0xF0			@in $C000-$CFFF
	cmp r0,#0xC0
	bne 1b
	ldrb r0,[r4,#7]			@m in HRAM
	cmp r0,#0x80
	blo 1b
	cmp r0,#0xFF
	beq 1b
	ldr_ r2,memmap_tbl+0
	sub r1,r4,r2
	sub r1,r1,#1
	mov r0,#0xE4
	bl _pokevram
	ldr r1,=_E4_cntwait
	str r1,[r10,#0xE4*4]
	b hack_done
.L_cntwait_bytes:
	.byte 3,0x3C, 4,0xEA, 7,0xF0, 10,0x28, 11,0xF4, 0xFF,0xFF
.L_incwait_bytes:
	.byte 1,0xFA, 4,0xB7, 5,0x28, 6,0xF9, 0xFF,0xFF
	.align 2
.L_addwait_bytes:
	.byte 5,0xEA, 8,0xF0, 10,0xFE, 12,0x38, 13,0xF2, 0xFF,0xFF
.L_countwait_bytes:
	.byte 6,0xBE, 7,0x30, 8,0x11, 9,0x21, 12,0x2A, 13,0x66, 14,0x6F, 15,0x23, 16,0x7D, 17,0xEA
	.byte 20,0x7C, 21,0xEA, 24,0x18, 25,0xE6, 0xFF,0xFF
	.align 2
hack_done:
	b hack_mul16
hack_unsupported_game:
	b hack_palruns			@(at the end of this file)
	nop
	.ltorg
_EB_addwait:	@ld a,(nn) at the head of "ld a,(nn) / add a,n / ld (nn),a / ldh a,(m) / cp k / jr c,-14"
	@(hack_addwait). While (m) < k nothing but the line's end can end the loop, so the passes
	@that end within the line, 72 cycles each, are done at once: (nn) gets n times their number.
	@Then the ld a,(nn) itself: the pass across the line's end is run as it is
	ldrb r0,[gb_pc,#8]
	adr_ r1,xgb_hram-0x80
	ldrb r0,[r1,r0]
	ldrb r1,[gb_pc,#10]
	cmp r0,r1
	bhs 1f
	mov r1,cycles,asr#4
	cmp r1,#72
	blt 1f
	mov r2,#227			@passes: x*227/16384 <= x/72
	mul r1,r2,r1
	mov r1,r1,lsr#14
	ldrb r0,[gb_pc]
	ldrb r2,[gb_pc,#1]
	orr r0,r0,r2,lsl#8
	ldr r2,=XGB_RAM-0xC000
	add r12,r2,r0
	ldrb r0,[gb_pc,#3]
	mul r0,r1,r0
	ldrb r2,[r12]
	add r2,r2,r0
	strb r2,[r12]
	add r0,r1,r1,lsl#3
	sub cycles,cycles,r0,lsl#7
1:	ldrb r0,[gb_pc],#1
	ldrb r2,[gb_pc],#1
	orr r0,r0,r2,lsl#8
	ldr r2,=XGB_RAM-0xC000
	ldrb r0,[r2,r0]
	mov gb_a,r0,lsl#24
	fetch 16
	
wayforward_hack_bytes:
	.byte 0xFC,0xEB,0xEC,0xED,0xE3,0xE4,0xDB,0xDD,0xD3,0xF4
	.byte 0,0
wayforward_hack_instructions:
	.word  _FC, _EB, _EC, _ED_wf, _E3, _E4, _DB, _DD, _D3, _F4
wayforward_hack_addresses:
	@      call    rng     memcpy  ai_1    ai_2    ai_3    ai_4    ai_5    ai_6    ai_7
	@shantae
	.short 0x0540, 0x0855, 0x1E33, 0x1314, 0x131E, 0x1334, 0x1342, 0x1362, 0x1378, 0x1383
	@wendy
	.short 0x0540, 0x089C, 0x1E2E, 0x1373, 0x137D, 0x1393, 0x13A1, 0x13C1, 0x13D7, 0x13E2
	@spooked
	.short 0x0540, 0x089C, 0x1E2E, 0x1373, 0x137D, 0x1393, 0x13A1, 0x13C1, 0x13D7, 0x13E2
	@betrayal
	.short 0x0540, 0x084B, 0x1C70, 0x11D2, 0x11DC, 0x11F2, 0x1200, 0x1220, 0x1236, 0x1241
	@zapped  (different RNG)
	.short 0x0440, 0x0822, 0x1E07, 0x13C8, 0x13D2, 0x13E8, 0x0000, 0x1413, 0x1429, 0x1434
	
wayforward_misc_addresses:
	@shantae
	.short 0xC4C0, 0xC381
	@wendy
	.short 0xC4C0, 0xC378
	@spooked
	.short 0xC4C0, 0xC378
	@betrayal
	.short 0xC3C0, 0xC276
	@zapped
	.short 0xC460, 0xC274
	
_EB_incwait:	@inc (hl) at the head of "inc (hl) / ld a,(nn) / or a / jr z,-7" (hack_incwait). While (nn)
	@is 0 nothing but the line's end can end the loop, so the passes that start within the line, 44
	@cycles each, are done at once: (hl) gets their number added, the last of them runs across the
	@line's end, and the CPU is left at the loop's head as the jr z leaves it (A = 0, Z set).
	@HL and nn must be in $C000-$CFFF, else it is a plain inc (hl)
	ldrb r0,[gb_pc,#1]
	ldrb r1,[gb_pc,#2]
	orr r0,r0,r1,lsl#8
	mov r1,gb_hl,lsr#28
	cmp r1,#0xC
	moveq r1,r0,lsr#12
	cmpeq r1,#0xC
	bne 1f
	ldr r2,=XGB_RAM-0xC000
	ldrb r1,[r2,r0]
	cmp r1,#0
	bne 1f
	mov r1,cycles,asr#4
	ldr r0,=1489			@passes: x*1489/65536 <= x/44
	mul r1,r0,r1
	mov r1,r1,lsr#16
	add r1,r1,#1			@and the one that runs across the line's end
	add r2,r2,gb_hl,lsr#16
	ldrb r0,[r2]
	add r0,r0,r1
	strb r0,[r2]
	add r0,r1,r1,lsl#1		@44*passes = 4*(11*passes)
	add r0,r0,r1,lsl#3
	sub cycles,cycles,r0,lsl#6
	sub gb_pc,gb_pc,#1		@at the loop's head again
	mov gb_a,#0
	mov gb_flg,#PSR_Z
	fetch 0				@to the line's end (or here once more, where 1489/65536 fell short)
1:	ldr pc,[gb_optbl,#0x34*4]
	.ltorg
_E4_cntwait:	@ld a,(nn) at the head of "L: ld a,(nn) / inc a / ld (nn),a / ldh a,(m) / and a / jr z,L"
	@(hack_cntwait). While (m) is 0 nothing but the line's end can end the loop, so the passes that end
	@within the line, 64 cycles each, are done at once: (nn) gets their number, the flags are those of
	@the and a (or a) of a pass. Then the ld a,(nn) itself: the pass across the line's end is run as it
	@is, so interrupts come at the same instruction
	ldrb r0,[gb_pc,#7]
	adr_ r1,xgb_hram-0x80
	ldrb r0,[r1,r0]
	cmp r0,#0
	bne 1f
	movs r1,cycles,asr#(CYC_SHIFT+6)	@whole passes left in the line
	ble 1f
	ldrb r0,[gb_pc]
	ldrb r2,[gb_pc,#1]
	orr r0,r0,r2,lsl#8
	ldr r2,=XGB_RAM-0xC000
	ldrb r12,[r2,r0]
	add r12,r12,r1
	strb r12,[r2,r0]
	sub cycles,cycles,r1,lsl#(CYC_SHIFT+6)
	ldrb r0,[gb_pc,#8]
	cmp r0,#0xA7
	moveq gb_flg,#PSR_Z+PSR_h
	movne gb_flg,#PSR_Z
1:	ldr pc,[gb_optbl,#0xFA*4]
	.ltorg
_pokevram:
	ldr_ r2,memmap_tbl+0
	add r1,r2,r1
	tst r1,#1
	bic r1,r1,#1
	ldrh r2,[r1]
	bne _pokevram_notaligned
	bic r2,r2,#0xFF
	orr r2,r2,r0
	strh r2,[r1]
	bx lr
_pokevram_notaligned:
	bic r2,r2,#0xFF00
	orr r2,r2,r0,lsl#8
	strh r2,[r1]
	bx lr
	.align 2
hack_mul16:	@every game (from hack_done): the 16x16 multiply loop "L: sla e / rl d / jr nc,+1 / add hl,bc / add hl,hl /
	@dec a / jr nz,L" in bank 0 (165 ROMs: Microsoft Puzzle Collection, Puzzled, Logical, Flintstones,
	@ATV Racing...): its sla e becomes $ED (_ED_mul16), unless the game's own hack has taken $ED (the
	@WayForward games, _ED_wf). Searched 4 bytes at a time for a $CB
	ldr_ r4,memmap_tbl+0
	add r5,r4,#0x4000
	sub r5,r5,#16
	add r4,r4,#0x100
	adr r6,.L_mul16_bytes
	ldr r7,=0xCBCBCBCB
	ldr r8,=0x01010101
	mov r9,r8,lsl#7			@0x80808080
	ldr r11,=0xB8B8B8B8		@(hack_vramchk, the same pass)
	ldr r12,=0x0B0B0B0B		@(hack_delay, the same pass; kept at [sp] for hack_vramchk)
	str r12,[sp,#-4]!
0:	ldr r0,[r4],#4			@four bytes at a time: any $CB among them?
	eor r0,r0,r7
	sub r1,r0,r8
	bic r1,r1,r0
	tst r1,r9
	beq 3f
	sub r3,r4,#4
4:	ldrb r0,[r3]
	cmp r0,#0xCB
	bne 2f
	mov r1,#1
1:	ldrb r0,[r3,r1]
	ldrb r2,[r6,r1]
	cmp r0,r2
	bne 2f
	add r1,r1,#1
	cmp r1,#11
	blo 1b
	ldr r0,[r10,#0xED*4]
	ldr r1,=_lockup
	ldr r2,=_ED_mul16
	cmp r0,r1
	cmpne r0,r2
	bne 2f
	ldr_ r2,memmap_tbl+0
	sub r1,r3,r2
	mov r0,#0xED
	bl _pokevram
	ldr r1,=_ED_mul16
	str r1,[r10,#0xED*4]
2:	add r3,r3,#1
	cmp r3,r4
	blo 4b
3:	ldr r0,[r4,#-4]			@any $0B among them? (hack_delay; r0, r12 kept)
	eor r2,r0,r12
	sub r1,r2,r8
	bic r1,r1,r2
	tst r1,r9
	blne hack_delay
					@any $B8 among them? (hack_vramchk)
	eor r0,r0,r11
	sub r1,r0,r8
	bic r1,r1,r0
	tst r1,r9
	blne hack_vramchk
	cmp r4,r5
	blo 0b
	add sp,sp,#4
	b hack_delayloops
.L_mul16_bytes:
	.byte 0xCB,0x23,0xCB,0x12,0x30,0x01,0x09,0x29,0x3D,0x20,0xF5
	.align 2
hack_delay:	@every game (from hack_mul16, the four bytes before r4): the delay loop "L: dec bc / ld a,b /
	@or c / jr nz,L" (or ld a,c / or b) in bank 0, in about one ROM in eight (R-Type DX waits
	@10000 passes at a time between its screens and ran at 83 % there): its dec bc becomes $F4
	@(_F4_delay), unless a game's own hack has taken $F4. r1-r3 = ?
	stmfd sp!,{r0,r12,lr}
	ldr r0,[r10,#0xF4*4]
	ldr r1,=_lockup
	ldr r2,=_F4_delay
	cmp r0,r1
	cmpne r0,r2
	ldmnefd sp!,{r0,r12,pc}
	sub r3,r4,#4
1:	ldrb r0,[r3]
	cmp r0,#0x0B
	bne 2f
	ldrb r0,[r3,#1]
	ldrb r1,[r3,#2]
	cmp r0,#0x78
	cmpeq r1,#0xB1
	beq 3f
	cmp r0,#0x79
	cmpeq r1,#0xB0
	bne 2f
3:	ldrb r0,[r3,#3]
	ldrb r1,[r3,#4]
	cmp r0,#0x20
	cmpeq r1,#0xFB
	bne 2f
	ldr_ r2,memmap_tbl+0
	sub r1,r3,r2
	mov r0,#0xF4
	bl _pokevram
	ldr r1,=_F4_delay
	str r1,[r10,#0xF4*4]
2:	add r3,r3,#1
	cmp r3,r4
	blo 1b
	ldmfd sp!,{r0,r12,pc}
_F4_delay:	@the dec bc at the head of "L: dec bc / ld a,b / or c / jr nz,L" (hack_delay): the passes
	@that end within the line at once; 28 cycles a pass, 4 less for the last
	movs r0,gb_bc,lsr#16		@passes to go (0: 65536)
	moveq r0,#0x10000
	movs r1,cycles,asr#CYC_SHIFT	@cycles left in the line
	movmi r1,#0
	ldr r2,=2340			@k = left/28 (rounded down), 1 <= k <= passes
	mul r1,r2,r1
	mov r1,r1,lsr#16
	cmp r1,r0
	movhi r1,r0
	cmp r1,#0
	beq 7f
	rsb r2,r1,r1,lsl#3		@28k
	sub cycles,cycles,r2,lsl#(CYC_SHIFT+2)
	subs r0,r0,r1
	mov r2,gb_bc,lsl#16
	mov r2,r2,lsr#16
	orr gb_bc,r2,r0,lsl#16
	orr r1,r0,r0,lsr#8		@A = B | C
	mov gb_a,r1,lsl#24
	movne gb_flg,#0			@passes left: back to L at the next line
	subne gb_pc,gb_pc,#1
	moveq gb_flg,#PSR_Z		@out of the loop: or gave Z, the jr was not taken
	addeq gb_pc,gb_pc,#4
	addeq cycles,cycles,#4*CYCLE
	fetch 0
7:	sub gb_bc,gb_bc,#0x10000	@the pass across the line's end is run as it is (its dec bc here,
	fetch 8				@the rest interpreted), so interrupts come at the same instruction
	.ltorg
hack_delayloops:	@every game (from hack_mul16, when its pass is through): the loops in bank 0 that only count a
	@register down to pass time,
	@  L: [nop ...] dec r / jr nz,L		after "ld r,n" or before "ret" (so that data is not taken for one)
	@Where the count is loaded right in front of the loop and is small (fewer than 32 passes of dec r /
	@jr nz alone, 24 with nops or with jp nz, 16 with dec rr), the loop stays: the handlers run in ROM
	@and take as long as a good number of passes.
	@  L: [nop ...] dec rr / ld a,r / or r / jr nz,L	(or "ld a,high / or a": the high byte alone)
	@  L: [jr +0 ...] dec r / jp nz,L		after "ld r,n" or before "ret" as well
	@and the loop without an end "L: ld a,n / ld hl,nn / add a,(hl) / ld (hl),a / jr L" (its jr becomes $E3,
	@_E3_addloop).
	@Games wait so between Super Game Boy packets (nop x 3 / dec de ...: Mario's Picross 2 spends 55 % of
	@its instructions there while it sends), in sound and serial routines, and where they have no timer
	@to wait on (To-Heart Columns: 65 % in the jp nz form). The jr nz becomes $FC (_FC_delay), the jp nz
	@$EC (_EC_delay), each unless a game's own hack has taken the opcode; those do the passes of a line at
	@once. hack_delay's loops ($F4 at their head) are not met here: their dec bc is gone.
	@Searched 4 bytes at a time for a $20, a $C2 or a $86. r4 = bank 0's copy, r6 = the word after the one
	@looked at, r5 = end, r9 = the byte after the one looked at, r8 = bit 0: $FC is taken, bit 1: $EC, bit 2: $E3
	ldr r0,[r10,#0xF4*4]		@a game that sums its bank 0 (hack_nodelay): nothing is replaced there
	ldr r1,=_F4_nodelay
	cmp r0,r1
	beq hack_unsupported_game
	ldr_ r4,memmap_tbl+0
	add r5,r4,#0x4000
	sub r5,r5,#4			@(up to 2 bytes behind the branch are read
	add r6,r4,#24			@and up to 22 before it)
	ldr r7,=_lockup
	ldr r0,[r10,#0xFC*4]
	ldr r1,[r10,#0xEC*4]
	mov r8,#0
	cmp r0,r7
	orrne r8,r8,#1
	cmp r1,r7
	orrne r8,r8,#2
	ldr r0,[r10,#0xE3*4]
	cmp r0,r7
	orrne r8,r8,#4
	ldr r7,=0xC2C2C2C2
	ldr r11,=0x01010101
	ldr r12,=0x86868686
0:	ldr r0,[r6],#4
	eor r1,r0,r11,lsl#5		@any $20 among them?
	sub r2,r1,r11
	bic r2,r2,r1
	tst r2,r11,lsl#7
	bne 10f
	eor r1,r0,r7			@any $C2?
	sub r2,r1,r11
	bic r2,r2,r1
	tst r2,r11,lsl#7
	bne 10f
	eor r1,r0,r12			@any $86?
	sub r2,r1,r11
	bic r2,r2,r1
	tst r2,r11,lsl#7
	bne 10f
11:	cmp r6,r5
	blo 0b
	b hack_unsupported_game
10:	sub r9,r6,#4
12:	ldrb r0,[r9],#1
	cmp r0,#0x20
	beq 2f
	cmp r0,#0xC2
	beq 5f
	cmp r0,#0x86
	beq 14f
1:	cmp r9,r6
	blo 12b
	ldr r12,=0x86868686		@(the checks use r12)
	b 11b
2:	tst r8,#1			@jr nz: r3 = its place, r0 = the loop's length with it, lr = the loop's head
	bne 1b
	ldrsb r0,[r9]
	rsb r0,r0,#0
	cmp r0,#3
	blt 1b
	cmp r0,#20
	bgt 1b
	sub r3,r9,#1
	sub lr,r3,r0
	add lr,lr,#2
	ldrb r1,[r3,#-1]		@the instruction before it
	and r2,r1,#0xC7
	cmp r2,#0x05
	bne 3f
	cmp r1,#0x35			@dec r (not dec (hl)): ld r,n in front of the loop, or ret behind it
	beq 1b
	ldrb r2,[lr,#-2]
	add r12,r1,#1
	cmp r2,r12
	ldrneb r2,[r3,#2]
	cmpne r2,#0xC9
	bne 1b
	ldrb r2,[lr,#-2]		@a count known from the ld r,n: fewer than 32 passes of dec r / jr nz alone, or
	cmp r2,r12			@24 with nops, are done sooner as they are (with HBlank interrupts on, when
	bne 15f				@_FC_delay runs twice as often)
	ldrb r2,[lr,#-1]
	sub r2,r2,#1
	cmp r0,#3
	moveq r12,#31
	movne r12,#23
	cmp r2,r12
	blo 1b
15:	@not the sprite DMA wait "write to $FF46 / ld a,n / dec a / jr nz,-3 / ret": FF46_W runs it at once
	@(FF46_dma_wait) wherever the game has copied it, and its template stays as the cartridge has it
	cmp r1,#0x3D
	cmpeq r0,#3
	ldreqb r2,[r3,#-3]
	cmpeq r2,#0x3E
	ldreqb r2,[r3,#2]
	cmpeq r2,#0xC9
	bne 13f
	ldrb r2,[r3,#-4]
	cmp r2,#0xE2			@ldh (c),a
	beq 1b
	ldrb r12,[r3,#-5]
	cmp r2,#0x46			@ldh ($46),a
	cmpeq r12,#0xE0
	beq 1b
	ldrb r2,[r3,#-6]
	cmp r2,#0xEA			@ld ($FF46),a
	cmpeq r12,#0x46
	ldreqb r2,[r3,#-4]
	cmpeq r2,#0xFF
	beq 1b
13:	sub r2,r3,#1			@(the nops end here)
	b 4f
3:	cmp r0,#5			@dec rr / ld a,r / or r
	blt 1b
	ldrb r2,[r3,#-3]
	and r12,r2,#0xCF
	cmp r12,#0x0B
	bne 1b
	mov r2,r2,lsr#4			@0: bc, 1: de, 2: hl
	cmp r2,#3
	bhs 1b
	ldrb r12,[r3,#-2]
	sub r12,r12,#0x78
	sub r12,r12,r2,lsl#1		@ld a,r: 0 = the pair's high byte, 1 = its low byte
	cmp r12,#1
	bhi 1b
	add r2,r2,r2
	add r2,r2,#0xB1
	sub r2,r2,r12			@or with the other byte
	cmp r1,r2
	beq 6f
	cmp r1,#0xB7			@or with a: after the high byte only
	cmpeq r12,#0
	bne 1b
6:	ldrb r2,[r3,#-3]		@a count known from ld rr,nn in front of the loop: fewer than 16 passes stay
	sub r2,r2,#0x0A
	ldrb r12,[lr,#-3]
	cmp r2,r12
	bne 16f
	ldrb r2,[lr,#-2]
	ldrb r12,[lr,#-1]
	orr r2,r2,r12,lsl#8
	cmp r1,#0xB7			@(the high byte alone is tested: $FF passes less)
	subeq r2,r2,#0xFF
	sub r2,r2,#1
	cmp r2,#15
	blo 1b
16:	sub r2,r3,#3
4:	cmp lr,r2			@nothing but nops in front of the dec
	bhs 7f
	ldrb r12,[lr],#1
	cmp r12,#0
	beq 4b
	b 1b
7:	mov r0,#0xFC
	sub r1,r3,r4
	bl _pokevram
	ldr r1,=_FC_delay
	str r1,[r10,#0xFC*4]
	b 1b
5:	tst r8,#2			@jp nz: to 1, 3 ... 17 bytes before itself, dec r the last of them
	bne 1b
	sub r3,r9,#1
	ldrb r0,[r9]
	ldrb r1,[r9,#1]
	orr r0,r0,r1,lsl#8
	sub r1,r3,r4
	sub r0,r1,r0
	cmp r0,#1
	blt 1b
	cmp r0,#17
	bgt 1b
	tst r0,#1
	beq 1b
	ldrb r1,[r3,#-1]
	and r2,r1,#0xC7
	cmp r2,#0x05
	bne 1b
	cmp r1,#0x35
	beq 1b
	sub lr,r3,r0
	ldrb r2,[lr,#-2]		@a count known from ld r,n in front of the loop: fewer than 24 passes stay
	add r12,r1,#1
	cmp r2,r12
	bne 18f
	ldrb r2,[lr,#-1]
	sub r2,r2,#1
	cmp r2,#23
	blo 1b
	b 17f
18:	ldrb r2,[r3,#3]			@no ld r,n there: ret behind the loop, as for jr nz. Without either
	cmp r2,#0xC9			@an operand was taken for a loop: Arthur's Absolutely Fun Day! has
	bne 1b				@ld ($C205),a / ld a,$15 at $153D (EA 05 C2 3E 15), which reads as
17:	sub r2,r3,#1			@dec b / jp nz,$153E from its second byte on: it then wrote to $EC05,
					@its STAT handler's address stayed wrong and the game stood still
8:	cmp lr,r2			@nothing but jr +0 in front of the dec
	bhs 9f
	ldrb r12,[lr],#1
	cmp r12,#0x18
	ldreqb r12,[lr],#1
	cmpeq r12,#0
	beq 8b
	b 1b
9:	mov r0,#0xEC
	sub r1,r3,r4
	bl _pokevram
	ldr r1,=_EC_delay
	str r1,[r10,#0xEC*4]
	b 1b
14:	tst r8,#4			@add a,(hl): L: ld a,n / ld hl,nn / add a,(hl) / ld (hl),a / jr L, nn in $C000-$DFFF
	bne 1b
	sub r3,r9,#1
	ldrb r0,[r3,#-5]
	ldrb r1,[r3,#-3]
	cmp r0,#0x3E
	cmpeq r1,#0x21
	ldreqb r0,[r3,#1]
	cmpeq r0,#0x77
	ldreqb r0,[r3,#2]
	cmpeq r0,#0x18
	ldreqb r0,[r3,#3]
	cmpeq r0,#0xF7
	bne 1b
	ldrb r0,[r3,#-1]
	and r0,r0,#0xE0
	cmp r0,#0xC0
	bne 1b
	mov r0,#0xE3
	sub r1,r3,r4
	add r1,r1,#2
	bl _pokevram
	ldr r1,=_E3_addloop
	str r1,[r10,#0xE3*4]
	b 1b
	.ltorg
_DB_incloop:	@the jr of "L: inc (hl) / jr L" (hack_countwait's hack_incloop). The loop's next passes that end
	@within the line are done at once where HL is in work RAM: (HL) counts up by their number, the flags
	@are those of the last inc, 20 cycles each are gone (as they are counted here: inc (hl) 12, jr 8).
	@The pass across the line's end is run as it is, so interrupts come at the same instruction
	mov r0,cycles,asr#CYC_SHIFT
	subs r0,r0,#8			@cycles left in the line after this jr
	ble 1f
	ldr r1,=3276			@whole passes in them (one less at times)
	mul r0,r1,r0
	movs lr,r0,lsr#16
	beq 1f
	mov addy,gb_hl,lsr#16
	sub r1,addy,#0xC000
	cmp r1,#0x2000
	bhs 1f
	cmp r1,#0x1000
	addlo r2,globalptr,#xgb_ram	@$C000-$CFFF is always xgb_ram, $D000-$DFFF the bank (as _FA)
	addlo r2,r2,r1
	ldrhs r2,[globalptr,#memmap_tbl+52]
	addhs r2,r2,addy
	ldrb r0,[r2]
	add r0,r0,lr
	sub r0,r0,#1			@what the last of the passes counts up
	opINC8b
	strb r0,[r2]
	add r0,lr,lr,lsl#2
	sub cycles,cycles,r0,lsl#(CYC_SHIFT+2)
1:	ldrsb r0,[gb_pc],#1
	add gb_pc,gb_pc,r0
	fetch 8
	.ltorg
_E3_addloop:	@the jr of "L: ld a,n / ld hl,nn / add a,(hl) / ld (hl),a / jr L" (hack_delayloops): a loop without
	@an end, which stirs a byte of RAM while the game's interrupt routines do the work (Pocket Mahjong and
	@nine more games of its maker: half of their instructions and more). The loop's next passes that end
	@within the line are done at once: (nn) gets n times their number, A and the flags are those of the
	@last add, 48 cycles each are gone (as they are counted here: ld a,n 8, ld hl,nn 16, add 8, ld 8, jr
	@8). The pass across the line's end is run as it is
	mov r0,cycles,asr#CYC_SHIFT
	subs r0,r0,#8			@cycles left in the line after this jr
	ble 1f
	ldr r1,=1365			@whole passes in them (one less at times)
	mul r0,r1,r0
	movs lr,r0,lsr#16
	beq 1f
	ldrb addy,[gb_pc,#-5]
	ldrb r0,[gb_pc,#-4]
	orr addy,addy,r0,lsl#8		@nn
	sub r1,addy,#0xC000
	cmp r1,#0x2000
	bhs 1f
	cmp r1,#0x1000
	addlo r2,globalptr,#xgb_ram	@$C000-$CFFF is always xgb_ram, $D000-$DFFF the bank (as _FA)
	addlo r2,r2,r1
	ldrhs r2,[globalptr,#memmap_tbl+52]
	addhs r2,r2,addy
	ldrb r0,[gb_pc,#-7]		@n
	ldrb r1,[r2]
	sub r12,lr,#1
	mla r1,r12,r0,r1		@what the last of the passes adds to
	mov gb_a,r1,lsl#24
	opADD r0,24
	mov r0,gb_a,lsr#24
	strb r0,[r2]
	add r0,lr,lr,lsl#1
	sub cycles,cycles,r0,lsl#(CYC_SHIFT+4)
1:	ldrsb r0,[gb_pc],#1
	add gb_pc,gb_pc,r0
	fetch 8
	.ltorg
phase_apply2:	@hack_phase: as phase_apply1, for the second hack, counted on its own (as speedhack_apply2)
	ldrb_ r1,phase_pass2
	cmp r1,#0
	beq delay_apply2
	ldr_ r2,speedhack_uses2
	add r2,r2,#1
	str_ r2,speedhack_uses2
	b 0f
phase_apply1:	@hack_phase: from gbz80.s speedhack_check (speedhack_b1): a branch back to the first hack's loop was taken, a
	@wait loop, or a delay loop (phase_pass1 0). r1,r2 = ?
	ldrb_ r1,phase_pass1
	cmp r1,#0
	beq delay_apply1
	mov r2,#1
	strb_ r2,quickhackused
0:	ldr r2,=delay_recip		@whole passes = cycles / a pass (the reciprocal rounded up: exact for up to 912 cycles)
	add r2,r2,r1,lsl#1
	ldrh r2,[r2]
	add r2,r2,#1
	mul r2,cycles,r2
	mov r2,r2,lsr#(18+CYC_SHIFT)
	mul r0,r2,r1
	sub cycles,cycles,r0,lsl#(CYC_SHIFT+2)
	bx lr
delay_apply2:	@from gbz80.s speedhack_check (speedhack_b2): a jr nz back to the second hack's loop was taken,
	@and that is a delay loop in a ROM bank (speedhack.c find_delay). Counted as speedhack_apply2 counts,
	ldr_ r1,speedhack_uses2
	add r1,r1,#1
	str_ r1,speedhack_uses2
	b 0f
delay_apply1:	@the first hack's (speedhack_b1), as speedhack_apply notes its use.
	mov r1,#1
	strb_ r1,quickhackused
0:	@Then as _FC_delay behind its ldrsb: gb_pc = the loop's head, r0 = the jr's offset
	sub gb_pc,gb_pc,r0
	ldrb r1,[gb_pc,#-2]
	cmp r1,#0x20			@(another kind of branch to the same place is not the loop's)
	addne gb_pc,gb_pc,r0
	bxne lr
	ldrb r1,[gb_pc,#-3]
	ldr r12,=fc_kind
	ldr pc,[r12,r1,lsl#2]
	.ltorg
_FC_delay:	@the jr nz at the end of a delay loop (hack_delayloops). Taken, the loop's next passes that end
	@within the line are done at once: the register counted down by their number (A and the flags as
	@the last of them leaves them), their cycles gone. What is left is the jr itself, so the pass
	@across the line's end is run as it is and interrupts come at the same instruction as without this.
	@A pass takes len + 1 M-cycles with dec r (len: the loop's bytes with the jr), len + 2 with dec rr.
	@This runs in ROM, where an instruction takes three times as long as in IWRAM, and it runs once or
	@twice a line (twice more where HBlank interrupts split the line): the byte in front of the jr picks
	@a piece of code of its own for each register, with nothing in it that the register does not need
	tst gb_flg,#PSR_Z
	ldrsb r0,[gb_pc],#1
	bne 0f
	ldrb r1,[gb_pc,#-3]		@dec r, or the or r behind dec rr / ld a,r
	adr r12,fc_kind
	ldr pc,[r12,r1,lsl#2]
0:	fetch 8
fc_kind:	@by the byte in front of the jr. Anything but dec r and or r: this $FC is no loop's (a game that
	@runs into data), and it hangs as an instruction that is none does
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc8r_b,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc8r_c,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc8r_d,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc8r_e,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc8r_h,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc8r_l,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc8r_a,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc16_bc,fc16_bc,fc16_de,fc16_de,fc16_hl,fc16_hl,fc_lock,fc16_high
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
	.word fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock,fc_lock
delay_recip:	@65536 / M-cycles, rounded down (right behind fc_kind: fc_passes)
	.hword 0,0,0,0
	.irp m,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
	.hword 65536/\m
	.endr
fc_lock:	@gb_pc behind the jr: _lockup wants it behind the opcode
	sub gb_pc,gb_pc,#1
	ldr pc,=_lockup
fc_jr:	@the jr itself
	ldrsb r0,[gb_pc,#-1]
	add gb_pc,gb_pc,r0
	fetch 12
	.macro fc_passes branch=12,out=fc_jr	@r0 = M-cycles a pass, r12 = fc_kind -> lr = whole passes in the cycles left
	mov lr,cycles,asr#CYC_SHIFT	@behind this branch (one less at times); to \out if none. r12 = ?
	sub lr,lr,#\branch
	cmp lr,r0,lsl#2
	blt \out
	add r12,r12,#delay_recip-fc_kind
	add r12,r12,r0,lsl#1
	ldrh r12,[r12]
	mov lr,lr,lsr#2
	mul lr,r12,lr
	movs lr,lr,lsr#16
	beq \out
	.endm
	.macro fc8 reg,shift,jp=0	@dec r: the register's byte at bit 24 or 16. jp: for _EC_delay (r0 = 2j there)
	.if \jp
	add r0,r0,#5
	fc_passes 16,ec_jp
	.else
	rsb r0,r0,#1
	fc_passes
	.endif
	.if \shift == 24
	mov r1,\reg,lsr#24
	sub r1,r1,#1
	and r1,r1,#0xFF			@passes that can be left out (0 counts as 256)
	cmp lr,r1
	movhi lr,r1
	sub \reg,\reg,lr,lsl#24
	mov r1,\reg,lsr#24
	.else
	mov r1,\reg,lsr#16
	and r1,r1,#0xFF
	sub r12,r1,#1
	and r12,r12,#0xFF
	cmp lr,r12
	movhi lr,r12
	sub r1,r1,lr
	and r1,r1,#0xFF
	bic \reg,\reg,#0x00FF0000
	orr \reg,\reg,r1,lsl#16
	.endif
	.if \jp
	b ec8_h
	.else
	b fc8_h
	.endif
	.endm
	.macro fc16 reg,high	@dec rr / ld a,r / or r; high: or a, the pair's high byte alone ends the loop
	rsb r0,r0,#2
	fc_passes
	mov r1,\reg,lsr#16
	.if \high
	subs r1,r1,#0x100		@passes that can be left out: $100 is the last value in the loop
	.else
	subs r1,r1,#1
	.endif
	ble fc_jr
	cmp lr,r1
	movhi lr,r1
	sub \reg,\reg,lr,lsl#16
	.if \high
	mov r1,\reg,lsr#24		@A as ld a,r / or r leaves it (the flags are those of an or that gave no
	mov gb_a,r1,lsl#24		@zero already)
	.else
	mov r1,\reg,lsr#16
	orr r1,r1,r1,lsl#8
	and r1,r1,#0xFF00
	mov gb_a,r1,lsl#16
	.endif
	b fc_charge
	.endm
fc8r_b:	fc8 gb_bc,24
fc8r_c:	fc8 gb_bc,16
fc8r_d:	fc8 gb_de,24
fc8r_e:	fc8 gb_de,16
fc8r_h:	fc8 gb_hl,24
fc8r_l:	fc8 gb_hl,16
fc8r_a:	fc8 gb_a,24
fc16_bc:	fc16 gb_bc,0
fc16_de:	fc16 gb_de,0
fc16_hl:	fc16 gb_hl,0
fc16_high:	@the pair from the ld a,r in front of the or a (78, 7A, 7C)
	ldrb r1,[gb_pc,#-4]
	cmp r1,#0x78
	beq 1f
	cmp r1,#0x7A
	beq 2f
	cmp r1,#0x7C
	bne fc_lock
	fc16 gb_hl,1
1:	fc16 gb_bc,1
2:	fc16 gb_de,1
fc8_h:	@h as the last dec left out gives it (n is set, Z clear, C stays: as they are). r1 = the new value
	and r1,r1,#0x0F
	cmp r1,#0x0F
	bic gb_flg,gb_flg,#PSR_h
	orreq gb_flg,gb_flg,#PSR_h
fc_charge:	@lr passes of r0 M-cycles, then the jr
	mul r1,lr,r0
	sub cycles,cycles,r1,lsl#(CYC_SHIFT+2)
	ldrsb r0,[gb_pc,#-1]
	add gb_pc,gb_pc,r0
	fetch 12
	.ltorg
_EC_delay:	@the jp nz at the end of a delay loop "L: [jr +0 ...] dec r / jp nz,L" (hack_delayloops), as
	@_FC_delay. A pass with j jr takes 2j + 5 M-cycles as they are counted here (_18 takes 2 for a jr,
	@the jp nz 4). In a copy of the loop in RAM it is a plain jp nz (to the ROM's loop)
	tst gb_flg,#PSR_Z
	addne gb_pc,gb_pc,#2
	bne 0f
	ldrb r0,[gb_pc]
	ldrb r1,[gb_pc,#1]
	orr r0,r0,r1,lsl#8
	ldr_ r1,lastbank
	sub r1,gb_pc,r1			@this jp's address + 1
	sub r0,r1,r0
	sub r0,r0,#2			@2j: the bytes from the loop's head to the dec r
	cmp r0,#16
	bhi 2f
	tst r0,#1
	bne 2f
	ldrb r1,[gb_pc,#-2]		@the dec r picks the code for its register (ec_kind)
	ldr r12,=fc_kind		@(fc_passes finds delay_recip by it)
	sub r1,r1,#5
	tst r1,#0xC7
	bne 2f
	adr lr,ec_kind
	ldr pc,[lr,r1,lsr#1]
0:	fetch 12
2:	ldr_ r1,lastbank		@no such loop in front of it. In RAM this is the copy of one, whose jp goes to the
	sub r1,gb_pc,r1			@loop in ROM; in ROM nothing has put it there, and it hangs (_lockup)
	cmp r1,#0x8000
	ldrlo pc,=_lockup
ec_jp:	ldr pc,=_C3			@the jp itself
ec_kind:
	.word ec8r_b,ec8r_c,ec8r_d,ec8r_e,ec8r_h,ec8r_l,2b,ec8r_a
ec8r_b:	fc8 gb_bc,24,1
ec8r_c:	fc8 gb_bc,16,1
ec8r_d:	fc8 gb_de,24,1
ec8r_e:	fc8 gb_de,16,1
ec8r_h:	fc8 gb_hl,24,1
ec8r_l:	fc8 gb_hl,16,1
ec8r_a:	fc8 gb_a,24,1
ec8_h:	and r1,r1,#0x0F
	cmp r1,#0x0F
	bic gb_flg,gb_flg,#PSR_h
	orreq gb_flg,gb_flg,#PSR_h
	mul r1,lr,r0
	sub cycles,cycles,r1,lsl#(CYC_SHIFT+2)
	ldr pc,=_C3
	.ltorg
hack_vramchk:	@every game (from hack_mul16, the four bytes before r4): a VRAM write in HBlank checked by
	@"ld a,(nn) / cp b / jr z|nc,ok / ldh a,($41) / and 3 / cp 2 / jr nz,-8" (b = LY or LY-1, (nn) =
	@the LY saved before the write) and redone after the next mode 2 when the check fails: 4x4 World
	@Trophy, Test Drive 6 and Off-Road 3, Tiger Woods 2000, Cyber Tiger, RoboCop vs The Terminator,
	@Shaq Fu, Star Trek 25th Anniversary... It needs LY to have moved on when it reads it, which
	@happens on the GB only on lines where sprites or SCX make mode 3 longer; with Satoru's fixed
	@mode 3 the check fails on every line and the game repeats the write for good (4x4 World
	@Trophy: black screen before a race). Satoru's VRAM writes always land: the jr becomes a jr
	@that is always taken. r3, r0-r2, r12 = ?
	sub r3,r4,#4
1:	ldrb r0,[r3]
	cmp r0,#0xB8			@cp b
	bne 2f
	ldrb r0,[r3,#-3]
	cmp r0,#0xFA			@ld a,(nn)
	ldreqb r0,[r3,#1]
	cmpeq r0,#0x28			@jr z
	cmpne r0,#0x30			@jr nc (Cyber Tiger)
	bne 2f
	mov r12,#0
4:	add r0,r3,r12
	ldrb r0,[r0,#3]
	adr r2,.L_vramchk_bytes
	ldrb r2,[r2,r12]
	cmp r0,r2
	bne 2f
	add r12,r12,#1
	cmp r12,#8
	blo 4b
	ldr_ r2,memmap_tbl+0
	sub r1,r3,r2
	add r1,r1,#1
	mov r0,#0x18			@jr
	str lr,[sp,#-4]!
	bl _pokevram
	ldr lr,[sp],#4
2:	add r3,r3,#1
	cmp r3,r4
	blo 1b
	ldr r12,[sp]			@hack_mul16's $0B pattern (its loop keeps it in r12)
	bx lr
.L_vramchk_bytes:
	.byte 0xF0,0x41,0xE6,0x03,0xFE,0x02,0x20,0xF8
	.align 2
_ED_mul16:	@the sla e at the head of "L: sla e / rl d / jr nc,+1 / add hl,bc / add hl,hl / dec a / jr nz,L"
	@(hack_done): the passes that end within the line are done at once, k at a time (k <= 16):
	@T = the top k bits of DE, HL = (HL<<k) + 2*T*BC, DE <<= k, A -= k; 52 cycles a pass, 4 more
	@for each 1 bit of T, 4 less for the last pass. The pass across the line's end is run as it is
	@(its sla e here, the rest interpreted), so interrupts come at the same instruction
	movs r4,gb_a,lsr#24		@passes to go (0: 256)
	moveq r4,#256
	mov lr,cycles,asr#CYC_SHIFT	@cycles left in the line
1:	cmp r4,#0
	beq 8f
	mov r0,#73
	mul r0,lr,r0
	mov r0,r0,lsr#12		@k <= cycles/56
	cmp r0,r4
	movhi r0,r4
	cmp r0,#16
	movhi r0,#16
	cmp r0,#0
	moveq r0,#1
	rsb r1,r0,#32
	mov r1,gb_de,lsr r1		@T
	ldr r12,=0x5555
	and r2,r12,r1,lsr#1		@popcount(T)
	sub r2,r1,r2
	ldr r12,=0x3333
	and r3,r2,r12
	and r2,r12,r2,lsr#2
	add r2,r2,r3
	add r2,r2,r2,lsr#4
	ldr r12,=0x0F0F
	and r2,r2,r12
	add r2,r2,r2,lsr#8
	and r2,r2,#0x1F
	mov r2,r2,lsl#2
	mov r3,#52
	mla r2,r0,r3,r2			@cost
	cmp r0,r4
	subeq r2,r2,#4
	cmp r2,lr
	bhi 7f
	sub lr,lr,r2
	sub cycles,cycles,r2,lsl#CYC_SHIFT
	sub r4,r4,r0
	mov r12,gb_bc,lsr#16		@top halves only: the low halves of the GB registers are not always 0
	mul r12,r1,r12			@T*BC
	mov r12,r12,lsl#16
	add r3,r0,#15
	mov r2,gb_hl,lsr#16
	add r12,r12,r2,lsl r3		@HL before the last add hl,hl
	mov r2,gb_hl,lsl#16
	mov r2,r2,lsr#16
	orr gb_hl,r2,r12,lsl#1
	mov r2,gb_de,lsl#16
	mov r2,r2,lsr#16
	mov gb_de,gb_de,lsr#16
	mov gb_de,gb_de,lsl#16
	orr gb_de,r2,gb_de,lsl r0
	b 1b
8:	mov gb_a,#0				@out of the loop: dec a gave Z, n; C from the last add hl,hl
	mov gb_flg,#PSR_Z|PSR_n
	tst r12,#0x80000000
	orrne gb_flg,gb_flg,#PSR_C
	add gb_pc,gb_pc,#0x0A
	fetch 0
7:	mov gb_a,r4,lsl#24		@sla e, then on at rl d
	and r0,gb_de,#0x00FF0000
	movs r0,r0,lsl#9
	mrs gb_flg,cpsr
	and gb_flg,gb_flg,#PSR_Z|PSR_C
	bic gb_de,gb_de,#0x00FF0000
	orr gb_de,gb_de,r0,lsr#8
	add gb_pc,gb_pc,#1
	fetch 8
	.ltorg
hack_palruns:	@every game, last: does bank 0 have a run of 12 or more "ld a,(hl+) / ld (bc),a" right behind
	@"ld bc,$FF69", of "ld a,(hl+) / ld (de),a" right behind "ld de,$FF69", or of "ld a,(hl+) /
	@ld (c),a" right behind a wait on STAT: a line's colours (Mary-Kate & Ashley - Crush Course, Bear
	@in the Big Blue House, Puzzle Bobble Millennium)? Such games get lcd.s' _02h, _12h or _E2h
	@while their BG palettes change mid-frame (pr_flags, d1h_put); the others keep the plain
	@instructions, which they may run often (Pokemon Crystal has such a run of ld (c),a too, for
	@its VBlank, and 150 other ld (c),a a frame: +2.8 % in its intro with _E2h). A run of 24 bytes
	@holds one of every four words of bank 0: r4 = its copy, read 16 bytes at a time, r8 = pr_flags
	ldr_ r4,memmap_tbl+0
	add r5,r4,#0x4000
	mov r8,#0
	ldr r6,=0xE22AE22A
	ldr r7,=0x122A122A
	mov r9,r6,ror#8
	mov r11,r7,ror#8
10:	ldr r3,=0x022A022A
	mov lr,r3,ror#8
	b 1f
0:	ldr r0,[r4],#16
	cmp r0,r6
	cmpne r0,r9
	beq 2f
	cmp r0,r7
	cmpne r0,r11
	beq 3f
	cmp r0,r3
	cmpne r0,lr
	beq 4f
1:	cmp r4,r5
	blo 0b
	strb_ r8,pr_flags
	ldmfd sp!,{r3-r9,r11,lr}
	bx lr
2:	mov r12,#2			@ld (c),a
	b 5f
3:	mov r12,#1			@ld (de),a
	b 5f
4:	mov r12,#4			@ld (bc),a
5:	sub r1,r4,#16
	ldrb r2,[r1]
	cmp r2,#0x2A
	addne r1,r1,#1			@r1 = a unit of the run, r2 = its second byte
	ldrb r2,[r1,#1]
6:	ldrb r0,[r1,#-2]		@back to its first unit
	cmp r0,#0x2A
	ldreqb r0,[r1,#-1]
	cmpeq r0,r2
	subeq r1,r1,#2
	beq 6b
	mov r0,r1
	mov lr,#12			@12 units
7:	ldrb r3,[r0],#1
	cmp r3,#0x2A
	ldreqb r3,[r0],#1
	cmpeq r3,r2
	bne 10b
	subs lr,lr,#1
	bne 7b
	cmp r12,#2
	beq 9f
	ldrb r0,[r1,#-3]		@ld de,$FF69 or ld bc,$FF69 in front
	cmp r12,#1
	moveq r3,#0x11
	movne r3,#0x01
	cmp r0,r3
	ldreqb r0,[r1,#-2]
	cmpeq r0,#0x69
	ldreqb r0,[r1,#-1]
	cmpeq r0,#0xFF
	bne 10b
8:	orr r8,r8,r12
	b 10b
9:	ldrb r0,[r1,#-5]		@a wait on STAT in front: ldh a,($41) / and r / jr nz,
	cmp r0,#0xF0
	ldreqb r0,[r1,#-4]
	cmpeq r0,#0x41
	beq 8b
	ldrb r0,[r1,#-6]		@or and n
	cmp r0,#0xF0
	ldreqb r0,[r1,#-5]
	cmpeq r0,#0x41
	beq 8b
	b 10b
	.ltorg


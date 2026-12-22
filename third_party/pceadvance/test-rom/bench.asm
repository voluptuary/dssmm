; PCEAdvance CPU throughput benchmark HuCARD program.
;
; Minimal bank-0 program for measuring PCEAdvance plugin adaptation
; performance (see ../ADAPTATION.md): no display setup (VDC CR stays
; 0, chrfinish idle), just a tight loop executing a broad mix of
; HuC6280 opcodes — immediate/zp/abs/indexed/indirect loads and
; stores, ALU ops, shifts, branches, subroutines, stack ops — with
; a RAM checksum accumulated in zp $10 so optimization regressions
; that change emulation results are visible in checksummed state.
;
; Written for this repository (GPL-2.0-or-later, see test-roms/).
; Assembled with pceas (see make_bench.py). Memory map mirrors
; smoke.asm: code in bank 0 at $E000, RAM window at $2000 (MPR1),
; vectors at $FFF6.

        .bank   0
        .org    $e010
reset:
        sei
        csh
        cld
        ldx     #$ff
        txs
        txa
        tam     #0              ; MPR0 = $FF (I/O)
        lda     #$f8
        tam     #1              ; MPR1 = $F8 (RAM at $2000)
        lda     #$00
        tam     #2
        lda     #$01
        tam     #3
        lda     #$02
        tam     #4
        lda     #$03
        tam     #5
        lda     #$04
        tam     #6
        stz     $2000
        tii     $2000,$2001,$1fff
        ; seed data / pointers in zp ($20-$3F are zp accumulators,
        ; accessed via the RAM mirror at $0000-$1FFF? zp in PCE is
        ; the RAM page at $0000; emulator maps zp accesses to
        ; PCE_RAM low page, same as smoke's $2020 variables are abs)
        lda     #$34
        sta     $2010
        lda     #$12
        sta     $2011
        lda     #$56
        sta     $2012
        lda     #$78
        sta     $2013
        lda     #$00
        sta     $2014
        lda     #$80
        sta     $2015
        ; zp pointer at $30/$31 -> $2030 (indirect indexed source)
        lda     #$30
        sta     $30
        lda     #$20
        sta     $31
        ; zp pointer at $32/$33 -> $2040
        lda     #$40
        sta     $32
        lda     #$20
        sta     $33
        stz     $10             ; checksum

bench_loop:
        ; --- immediate loads / ALU ---
        lda     #$5a
        ldx     #$a5
        ldy     #$3c
        clc
        adc     #$11
        sec
        sbc     #$22
        and     #$0f
        ora     #$f0
        eor     #$99
        cmp     #$42
        cpx     #$43
        cpy     #$44
        ; --- zp loads/stores/ALU (zp $20-$27 in RAM low page) ---
        sta     $20
        lda     $20
        adc     $20
        sbc     $20
        inc     $20
        dec     $20
        asl     $20
        lsr     $20
        rol     $20
        ror     $20
        bit     $20
        ; --- abs loads/stores/ALU ($2000 RAM window) ---
        lda     $2010
        sta     $2016
        adc     $2011
        sbc     $2012
        inc     $2011
        dec     $2012
        asl     $2010
        lsr     $2011
        rol     $2012
        ror     $2013
        cmp     $2014
        ; --- abs,X / abs,Y ---
        ldx     #$04
        lda     $2010,x
        sta     $2020,x
        ldy     #$02
        lda     $2010,y
        sta     $2030,y
        ; --- (zp,X) and (zp),Y ---
        ldx     #$03
        lda     [$30,x]
        sta     [$30,x]
        ldy     #$05
        lda     [$32],y
        sta     [$32],y
        ; --- register ops ---
        tax
        tay
        txa
        tya
        inx
        iny
        dex
        dey
        ; --- accumulator shifts ---
        asl     a
        lsr     a
        rol     a
        ror     a
        ; --- stack ops ---
        pha
        lda     #$77
        pla
        php
        plp
        ; --- flag ops ---
        clc
        sec
        cli
        sei
        cld
        sed
        cld
        ; --- branches (both ways over iterations) ---
        lda     $2010
        beq     br1
        lda     #$01
br1:
        cmp     #$ff
        bne     br2
        lda     #$02
br2:
        bcc     br3
        lda     #$03
br3:
        bcs     br4
        lda     #$04
br4:
        bmi     br5
        lda     #$05
br5:
        bpl     br6
        lda     #$06
br6:
        ; --- backward loop: indexed copy $2100,x -> $2200,x ---
        ldx     #$1f
copy_loop:
        lda     $2100,x
        sta     $2200,x
        dex
        bpl     copy_loop
        ; --- VDC VRAM data writes (MAWR + data port loop) ---
        st0     #0
        lda     #$00
        sta     $0002
        lda     #$08
        sta     $0003
        st0     #2
        ldx     #$20
vram_loop:
        txa
        sta     $0002
        lda     #$5a
        sta     $0003
        dex
        bpl     vram_loop
        ; --- VDC DMA transfer (16 words VRAM $0900 -> $0A00) ---
        st0     #16
        lda     #$00
        sta     $0002
        lda     #$09
        sta     $0003
        st0     #17
        lda     #$00
        sta     $0002
        lda     #$0a
        sta     $0003
        st0     #19
        stz     $0002
        stz     $0003
        st0     #18
        lda     #$0f
        sta     $0002
        stz     $0003
        ; --- subroutine ---
        jsr     sub1
        ; --- indirect jump through RAM pointer ---
        jmp     [indptr]
ind_ret:
        ; --- accumulate checksum ---
        lda     $2010
        eor     $10
        sta     $10
        lda     $2011
        eor     $10
        sta     $10
        lda     $2012
        eor     $10
        adc     $10
        sta     $10
        nop
        nop
        nop
        jmp     bench_loop

sub1:
        lda     #$c3
        asl     a
        rol     $2013
        pha
        lda     $2014
        pla
        rts

        .org    $e100           ; trampoline target area (bank 0)
ind_tramp:
        jmp     ind_ret

irqstub:
        rti

        .org    $e200
indptr:
        .dw     ind_tramp

        .org    $fff6
        .dw     irqstub         ; IRQ2 (BRK/external)
        .dw     irqstub         ; IRQ1 (VDC)
        .dw     irqstub         ; TIMER
        .dw     irqstub         ; NMI
        .dw     reset           ; RESET

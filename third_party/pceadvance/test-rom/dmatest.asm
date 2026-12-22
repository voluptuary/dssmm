; PCEAdvance VDC DMA differential test HuCARD program.
;
; Uploads a 16-word pattern at VRAM $0900 via the data port, runs a
; decrement-mode VDC DMA ($0910 -> $0A10, len 16, DMACR=$0C), then
; reads back VRAM $0A00..$0A07 via MARR (priming the read latch
; with a dummy reg3 read first) into RAM $2030-$203F for host
; comparison between emulator builds. $2011 = $66 when done.
;
; Written for this repository (GPL-2.0-or-later, see test-roms/).
; Assembled with pceas (see make_dmatest.py).

        .bank   0
        .org    $e010
reset:
        sei
        csh
        cld
        ldx     #$ff
        txs
        txa
        tam     #0
        lda     #$f8
        tam     #1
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

        ; upload words $A000+i at VRAM $0900
        st0     #0
        stz     $0002
        lda     #$09
        sta     $0003
        st0     #2
        ldx     #$00
dmaup:
        txa
        sta     $0002
        lda     #$a0
        sta     $0003
        inx
        cpx     #$10
        bne     dmaup

        ; DMACR (reg15) = $0C (src dec + dst dec, no IRQ)
        st0     #15
        lda     #$0c
        sta     $0002
        stz     $0003
        ; DMA src (reg16) = $0910
        st0     #16
        lda     #$10
        sta     $0002
        lda     #$09
        sta     $0003
        ; DMA dst (reg17) = $0A10
        st0     #17
        lda     #$10
        sta     $0002
        lda     #$0a
        sta     $0003
        ; DMA len (reg18) = 16 (lo $0F, hi trigger)
        st0     #18
        lda     #$0f
        sta     $0002
        stz     $0003

        ; read back $0A00..$0A07 via MARR (reg1), priming latch
        st0     #1
        stz     $0002
        lda     #$0a
        sta     $0003
        st0     #3
        lda     $0003           ; prime latch (discard)
        ldx     #$00
rdloop:
        lda     $0002
        sta     $2030,x
        inx
        lda     $0003
        sta     $2030,x
        inx
        cpx     #$08
        bne     rdloop
        lda     #$66
        sta     $2011

live:
        inc     $2013
        bne     live
        inc     $2014
        bra     live

irqstub:
        rti

        .org    $fff6
        .dw     irqstub
        .dw     irqstub
        .dw     irqstub
        .dw     irqstub
        .dw     reset

; PCEAdvance smoke-test HuCARD program (sprite variant: one static
; 16x16 sprite enabled for OBJ tile-cache menu-exit testing).
;
; Minimal bank-0 program for testing PCEAdvance (and this repository's
; PogoShell plugin adaptation of it): sets up VCE/VDC, uploads a font,
; draws text lines, then scrolls with the joypad (D-pad) and cycles
; the background colour with Button I.
;
; Written for this repository (GPL-2.0-or-later, see test-roms/).
; Assembled with pceas (see make_smoke.py). Memory map: code runs in
; bank 0 at $E000 (the HuCARD reset mapping), vectors at $FFF6.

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

        ; VCE: dotclock select (soft bit)
        lda     #$04
        sta     $0400

        ; Palette: index 0..15 (GRB 9-bit words: B bits0-2, R bits3-5, G bits6-8)
        stz     $0402
        stz     $0403
        ldx     #0
pal_loop:
        lda     pal_data,x
        sta     $0404
        lda     pal_data+1,x
        sta     $0405
        inx
        inx
        cpx     #32
        bne     pal_loop

        ; VDC register table (reg, lo, hi triplets, $FF terminator)
        ldx     #0
vdc_loop:
        lda     vdc_table,x
        cmp     #$ff
        beq     vdc_done
        sta     $0000
        inx
        lda     vdc_table,x
        sta     $0002
        inx
        lda     vdc_table,x
        sta     $0003
        inx
        bra     vdc_loop
vdc_done:

        ; Upload font tiles to VRAM word $0800 (tile 256 = ' ')
        st0     #0
        lda     #$00
        sta     $0002
        lda     #$10
        sta     $0003
        st0     #2
        lda     #<font_data
        sta     $2020
        lda     #>font_data
        sta     $2021
        lda     #$00
        sta     $2022
        lda     #$04
        sta     $2023
        jsr     upload_loop

        ; Upload tilemap to VRAM word $0000
        st0     #0
        stz     $0002
        stz     $0003
        st0     #2
        lda     #<tilemap_data
        sta     $2020
        lda     #>tilemap_data
        sta     $2021
        lda     #$00
        sta     $2022
        lda     #$08
        sta     $2023
        jsr     upload_loop

        ; Upload SATB (one static 16x16 sprite + terminator) to VRAM word $7000
        st0     #0
        lda     #$00
        sta     $0002
        lda     #$70
        sta     $0003
        st0     #2
        lda     #<satb_data
        sta     $2020
        lda     #>satb_data
        sta     $2021
        lda     #$08
        sta     $2022
        lda     #$00
        sta     $2023
        jsr     upload_loop

        ; Point SATB DMA source at $7000 (reg $13) and arm repeat
        ; SATB transfer every frame (reg $0F bit4)
        st0     #$13
        lda     #$00
        sta     $0002
        lda     #$70
        sta     $0003
        st0     #$0f
        lda     #$10
        sta     $0002

        ; Enable background + sprite display (CR bits 7+6), no IRQs
        st0     #5
        lda     #$c0
        sta     $0002
        stz     $0003

        stz     $2024           ; scrollx
        stz     $2025           ; scrolly
        stz     $2027           ; prev joy
        stz     $2028           ; bg color index

main_loop:
        jsr     readjoy
        lda     $2026
        and     #$80
        beq     no_left
        dec     $2024
no_left:
        lda     $2026
        and     #$20
        beq     no_right
        inc     $2024
no_right:
        lda     $2026
        and     #$10
        beq     no_up
        dec     $2025
no_up:
        lda     $2026
        and     #$40
        beq     no_down
        inc     $2025
no_down:
        st0     #7
        lda     $2024
        sta     $0002
        st0     #8
        lda     $2025
        sta     $0002
        ; Button I edge: cycle background colour
        lda     $2026
        and     #$01
        beq     no_btn
        lda     $2027
        and     #$01
        bne     no_btn
        inc     $2028
        lda     $2028
        and     #$03
        sta     $2028
        asl     a
        tax
        stz     $0402
        stz     $0403
        lda     bg_colors,x
        sta     $0404
        lda     bg_colors+1,x
        sta     $0405
no_btn:
        lda     $2026
        sta     $2027
        ldx     #$ff
delay_loop:
        dex
        bne     delay_loop
        jmp     main_loop

; Indirect indexed needs [] in pceas: (...) falls through to absolute,Y.
upload_loop:
        ldy     #0
up_loop:
        lda     [$20],y
        sta     $0002
        iny
        lda     [$20],y
        sta     $0003
        iny
        bne     up_no_wrap
        inc     $2021
up_no_wrap:
        lda     $2022
        sec
        sbc     #$01
        sta     $2022
        lda     $2023
        sbc     #$00
        sta     $2023
        lda     $2022
        ora     $2023
        bne     up_loop
        rts

readjoy:
        ; Reset the multitap pad select to pad 1 first: the $1000
        ; write transition 1 -> 3 resets the counter (without it,
        ; every poll's 0 -> 1 transition advances the select and
        ; the routine ends up reading empty pads 2-5 forever).
        lda     #$01
        sta     $1000
        lda     #$03
        sta     $1000
        jsr     joydelay
        lda     #$01
        sta     $1000
        jsr     joydelay
        lda     $1000
        asl     a
        asl     a
        asl     a
        asl     a
        sta     $2026
        lda     #$00
        sta     $1000
        jsr     joydelay
        lda     $1000
        and     #$0f
        ora     $2026
        eor     #$ff
        sta     $2026
        rts

joydelay:
        ldx     #3
jd_loop:
        dex
        bne     jd_loop
        rts

irqstub:
        rti

pal_data:
        .dw     $000,$1ff,$038,$1c0,$007,$1f8,$1c7,$03f
        .dw     $000,$000,$000,$000,$000,$000,$000,$000

satb_data:
        .dw     164,132,$052,$000
        .dw     0,0,0,0

bg_colors:
        .dw     $000,$007,$038,$1c0

vdc_table:
        .db     5,$00,$00
        .db     6,$00,$00
        .db     7,$00,$00
        .db     8,$00,$00
        .db     9,$10,$00
        .db     10,$02,$02
        .db     11,$1f,$04
        .db     12,$02,$17
        .db     13,$df,$00
        .db     14,$0c,$00
        .db     15,$10,$00
        .db     19,$00,$7f
        .db     $ff

font_data:
        .incbin "font.bin"

tilemap_data:
        .incbin "tilemap.bin"

        .org    $fff6
        .dw     irqstub         ; IRQ2 (BRK/external)
        .dw     irqstub         ; IRQ1 (VDC)
        .dw     irqstub         ; TIMER
        .dw     irqstub         ; NMI
        .dw     reset           ; RESET

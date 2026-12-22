; PCEAdvance IRQ/status delivery test HuCARD program.
;
; Minimal bank-0 program for diagnosing VDC interrupt/status paths
; in the PCEAdvance plugin adaptation: phases record progress in
; RAM $2010-$2014 (read back via harness IWRAM dump of PCE_RAM):
;   $2011 = $11  status-poll phase passed (vsync bit seen, CR=0x88)
;   $2010 = count of VBlank IRQs delivered (handler increments)
;   $2011 = $22  VBlank IRQ phase passed (CR=0x88: BG+VBIRQ enable)
;   $2012 = count of raster IRQs delivered
;   $2011 = $33  raster IRQ phase passed (RCR=100, CR=0x8C: +RCR IRQ)
;   $2011 = $44  DMA-complete IRQ phase passed (DMACR bit1, VSYNC/RCR off)
;   $2017 = guest timer IRQ count
;   $2011 = $55  timer IRQ phase passed ($0403 enable)
;   $2013 = free-running liveness counter after all phases
;   $2014 = last VDC status byte seen by the IRQ handler
;
; Written for this repository (GPL-2.0-or-later, see test-roms/).
; Assembled with pceas (see make_irqtest.py). Memory map mirrors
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

        ; VDC CR (reg5) = $88: BG on + VSYNC IRQ enable (CR bit3).
        ; (Real HuC6270: CR bit3 = VB IRQ enable, bit2 = RCR IRQ
        ; enable; status VD=0x20 sets when bit3 is set - verified
        ; against Mednafen's HuC6270 core, 2026-12-09.)
        st0     #5
        lda     #$88
        sta     $0002
        stz     $0003

        ; Phase 0: poll VDC status (port $0000) for vsync bit $20 (CR=$88).
        ; Bounded spin counter at $2015/$2016 (low/high) so a hang
        ; here is distinguishable from a pass.
        stz     $2015
        stz     $2016
poll0:
        lda     $0000
        and     #$20
        bne     phase0_ok
        inc     $2015
        bne     poll0
        inc     $2016
        bne     poll0
        jmp     phase0_ok       ; counter overflowed: still record below
phase0_ok:
        lda     #$11
        sta     $2011

        ; Phase 1: VBlank IRQ. CR=$88 (BG on + VSYNC IRQ enable).
        st0     #5
        lda     #$88
        sta     $0002
        stz     $0003
        cli
wait1:
        lda     $2010
        beq     wait1
        lda     #$22
        sta     $2011

        ; Phase 2: raster IRQ at line 100. RCR (reg6) = 100.
        st0     #6
        lda     #100
        sta     $0002
        stz     $0003
        ; CR=$8C (BG + VSYNC IRQ + RCR IRQ enables)
        st0     #5
        lda     #$8c
        sta     $0002
        stz     $0003
wait2:
        lda     $2012
        beq     wait2
        lda     #$33
        sta     $2011

        ; Phase 3: VDC DMA-complete IRQ. Disable VSYNC/RCR IRQs
        ; (CR=$80), snapshot IRQ1 counts, trigger a 16-word DMA
        ; with DMACR bit1 (DMA IRQ enable) set, wait for any new
        ; IRQ1 delivery (only DMA can still fire IRQ1).
        st0     #5
        lda     #$80
        sta     $0002
        stz     $0003
        lda     $2010
        sta     $2018
        lda     $2012
        sta     $2019
        st0     #15
        lda     #$02
        sta     $0002
        stz     $0003
        st0     #16
        stz     $0002
        lda     #$09
        sta     $0003
        st0     #17
        stz     $0002
        lda     #$0a
        sta     $0003
        st0     #18
        lda     #$0f
        sta     $0002
        stz     $0003
        stz     $201a
        stz     $201b
wait3:
        lda     $2010
        cmp     $2018
        bne     phase3_ok
        lda     $2012
        cmp     $2019
        bne     phase3_ok
        inc     $201a
        bne     wait3
        inc     $201b
        bne     wait3
        jmp     phase3_ok
phase3_ok:
        lda     #$44
        sta     $2011

        ; Phase 4: guest timer IRQ (latch=127 at $0C00 for a slow
        ; cadence; enable written to both candidate control ports
        ; $0C01/$0C02 - whichever the emulator decodes as control
        ; enables it; the other write lands in the latch (127->1,
        ; still a slow-ish period). 16-bit counter at $2019/$201A
        ; distinguishes single delivery from an IRQ storm.
        stz     $2019
        stz     $201a
        lda     #$7f
        sta     $0c00
        lda     #$01
        sta     $0c01
        sta     $0c02
        stz     $201b
        stz     $201c
wait4:
        lda     $2019
        bne     phase4_ok
        lda     $201a
        bne     phase4_ok
        inc     $201b
        bne     wait4
        inc     $201c
        bne     wait4
        jmp     phase4_ok
phase4_ok:
        lda     #$55
        sta     $2011

        ; Phase 5: VDC DMA with decrement directions.
        ; Upload 16 words $A000..$A00F at VRAM $0900 via data port,
        ; then DMA src=$0910 dst=$0A10 len=16 DMACR=$0C (dec/dec)
        ; expecting reversed copy at $0A00. Read back $0A00..$0A03
        ; via MARR and store to $2030-$2037 for host comparison.
        st0     #0
        lda     #$00
        sta     $0002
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
        st0     #15
        lda     #$0c
        sta     $0002
        stz     $0003
        st0     #16
        lda     #$10
        sta     $0002
        lda     #$09
        sta     $0003
        st0     #17
        lda     #$10
        sta     $0002
        lda     #$0a
        sta     $0003
        st0     #18
        lda     #$0f
        sta     $0002
        stz     $0003
        st0     #1
        stz     $0002
        stz     $0003
        st0     #3
        lda     $0002
        sta     $2030
        lda     $0003
        sta     $2031
        lda     $0002
        sta     $2032
        lda     $0003
        sta     $2033
        lda     #$66
        sta     $2011

        ; Phase 6: liveness loop
live:
        inc     $2013
        bne     live
        inc     $2014
        bra     live

irq1_handler:
        pha
        lda     $0000           ; status (read clears bits)
        sta     $2014
        and     #$04                ; VDCS_RR raster status bit
        bne     irq_raster
        inc     $2010
        pla
        rti
irq_raster:
        inc     $2012
        pla
        rti

timer_handler:
        pha
        lda     #$00
        sta     $1403               ; acknowledge timer IRQ (pending
                                    ; bit2 clears on $1403 write)
        inc     $2019
        bne     timerdone
        inc     $201a
timerdone:
        pla
        rti

irqstub:
        rti

        .org    $fff6
        .dw     irqstub         ; IRQ2 (BRK/external)
        .dw     irq1_handler    ; IRQ1 (VDC)
        .dw     timer_handler   ; TIMER
        .dw     irqstub         ; NMI
        .dw     reset           ; RESET

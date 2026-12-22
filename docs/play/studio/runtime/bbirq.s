; bbirq.s - the breadbin Studio runtime's frame interrupt & raster split engine.
;
; C64 Trick: VIC-II $D012 Raster Interrupt Splits (classic C64 demoscene &
; arcade technique; documented on C64-Wiki & Codebase64). By chaining $D012
; raster IRQs down the screen, the CPU switches $D021 (background) and $D020
; (border) mid-frame in ~28 cycles per split — enabling multi-band sunset
; skies (Coast, Brawler) and crisp HUD bars on stock C64 hardware.
;
; Race-free arming: bb_splits_on(n) sets _bb_split_i = n under SEI so the
; next line-250 frame IRQ cleanly resets _bb_split_i = 0 and arms split 0.
;
; At raster line 250 (bottom border, 50 Hz PAL): increments bb_frames and
; runs the SID music player (bbsound.s). The KERNAL's 60 Hz timer IRQ is off.
; The KERNAL's IRQ entry ($FF48) pushes A, X and Y and jumps through $0314.

        .export _bb_irq_on, _bb_frames, _bb_busy_line, _bb_busy_late
        .export _bb_split_line, _bb_split_bg, _bb_split_bd
        .export _bb_split_mc1, _bb_split_mc2, _bb_split_mode, _bb_split_n, _bb_split_i
        .import bbs_play, bbs_init

        .segment "BSS"
_bb_frames:
        .res 2                  ; bb_frames (bb.h), counted by the interrupt
_bb_busy_line:
        .res 2                  ; raster line when bb_frame() was reached
_bb_busy_late:
        .res 1                  ; count of missed PAL frames
_bb_split_line:
        .res 20                 ; raster lines (50 + cy * 8) for splits 0..19
_bb_split_bg:
        .res 20                 ; $D021 background colour per split
_bb_split_bd:
        .res 20                 ; $D020 border colour per split
_bb_split_mc1:
        .res 20                 ; $D022 multicolour 1 ($FF = leave unchanged)
_bb_split_mc2:
        .res 20                 ; $D023 multicolour 2
_bb_split_mode:
        .res 20                 ; $D016 per split: hires text ($08) or multicolour ($18), or bb_split_x()'s
_bb_split_n:
        .res 1                  ; active split count (0..20)
_bb_split_i:
        .res 1                  ; current split index inside the frame

        .segment "CODE"

; void bb_irq_on(void): start the frame interrupt (bb_init calls it).
_bb_irq_on:
        sei
        lda #0
        sta _bb_split_n
        sta _bb_split_i
        lda #$7f
        sta $dc0d               ; CIA 1: no timer interrupts
        lda $dc0d               ; ...and none still pending
        lda #<irq
        sta $0314
        lda #>irq
        sta $0315
        lda #250                ; the bottom border
        sta $d012
        lda $d011
        and #$7f                ; raster line bit 8 clear
        sta $d011
        lda #$01
        sta $d01a               ; VIC: raster interrupts on
        sta $d019               ; acknowledge any old one
        lda #$ff
        jsr bbs_init
        cli
        rts

irq:    lda #$01
        sta $d019               ; acknowledge the raster interrupt
        lda _bb_split_n
        beq @frame              ; no splits active: always the line-250 frame IRQ
        ldx _bb_split_i
        cpx _bb_split_n
        bcs @frame              ; past last split: this is the line-250 frame IRQ
        ; Raster colour split: switch background, border, and optional multicolours
        lda _bb_split_bg,x
        sta $d021
        lda _bb_split_bd,x
        sta $d020
        lda _bb_split_mode,x
        sta $d016
        lda _bb_split_mc1,x
        bmi @nomc
        sta $d022
        lda _bb_split_mc2,x
        sta $d023
@nomc:  inx
        stx _bb_split_i
        cpx _bb_split_n
        bcc @next
        lda #250                ; done with splits this frame -> arm line 250
        sta $d012
        jmp @done
@next:  lda _bb_split_line,x
        sta $d012
        jmp @done
@frame: inc _bb_frames
        bne @play
        inc _bb_frames+1
@play:  jsr bbs_play
        lda _bb_split_n
        beq @done
        lda #0
        sta _bb_split_i
        lda _bb_split_line
        sta $d012               ; arm first raster split for the next frame
@done:  pla                     ; Y, X, A, as the KERNAL pushed them
        tay
        pla
        tax
        pla
        rti

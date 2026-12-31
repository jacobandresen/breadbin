; bbirq.s - the Breadbin Studio runtime's frame interrupt & raster split engine.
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
        .export _bb_spr_done, done_on, spr_xy, spr_msb, spr_on, spr_dh, spr_mc, spr_dw, spr_col, spr_ptr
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
spr_xy: .res 16                 ; the sprites as the game set them (bb_spr): $D000 on,
spr_msb: .res 1                 ; $D010
spr_on: .res 1                  ; $D015
spr_dh: .res 1                  ; $D017
spr_mc: .res 1                  ; $D01C
spr_dw: .res 1                  ; $D01D
spr_col: .res 8                 ; $D027 on
spr_ptr: .res 8                 ; the pointers, at the end of the screen
SPR_REGS = * - spr_xy
done_xy: .res SPR_REGS          ; the same, of the last whole drawing (_bb_spr_done)
done_msb = done_xy + (spr_msb - spr_xy)
done_on  = done_xy + (spr_on - spr_xy)
done_dh  = done_xy + (spr_dh - spr_xy)
done_mc  = done_xy + (spr_mc - spr_xy)
done_dw  = done_xy + (spr_dw - spr_xy)
done_col = done_xy + (spr_col - spr_xy)
done_ptr = done_xy + (spr_ptr - spr_xy)
ready:  .res 1                  ; there is one to show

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

; void bb_spr_done(void): the drawing is done, show its sprites (bb_frame calls it). They are copied, as a game that is
; late goes straight on to its next drawing: the interrupt must not find that one half done. (Some 500 cycles.)
_bb_spr_done:
        lda #0
        sta ready               ; no copying while they change
        ldx #SPR_REGS-1
@keep:  lda spr_xy,x
        sta done_xy,x
        dex
        bpl @keep
        inc ready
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
        lda #250                ; done with splits this frame -> arm line 250
        cpx _bb_split_n
        bcs @arm
        lda _bb_split_line,x
@arm:   sta $d012
        cmp $d012               ; gone by, as the drawing held the interrupts back: at once, or a frame is lost
        bcc irq
        beq irq
        jmp @done
@frame: inc _bb_frames
        bne @sprites
        inc _bb_frames+1
; C64 Trick: shadow registers (classic; on Codebase64). A drawing that is
; done goes to the VIC here, below the picture, in some 400 cycles; one that
; the game is still busy with waits for the next frame.
@sprites:
        lda ready
        beq @play
        lda #0
        sta ready
        ldx #7
@copy:  lda done_xy,x
        sta $d000,x
        lda done_xy+8,x
        sta $d008,x
        lda done_col,x
        sta $d027,x
        lda done_ptr,x
        sta $c3f8,x
        dex
        bpl @copy
        lda done_msb
        sta $d010
        lda done_dh
        sta $d017
        lda done_mc
        sta $d01c
        lda done_dw
        sta $d01d
        lda done_on
        sta $d015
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

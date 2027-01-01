; bboverlap.s - do two boxes overlap (see bb.h). Linked only into a game that calls it.

        .export _bb_overlap, _bb_hits, _bb_hits_n
        .import _bb_frames, addysp
        .importzp c_sp, tmp1, tmp2, tmp3, tmp4

        .segment "BSS"
_bb_hits:
        .res 128
_bb_hits_n:
        .res 1

        .segment "CODE"

; unsigned char __fastcall__ bb_overlap(int ax, int ay, unsigned char aw, unsigned char ah,
;                                       int bx, int by, unsigned char bw, unsigned char bh)
; Stack: bw +0, by +1/2, bx +3/4, ah +5, aw +6, ay +7/8, ax +9/10; bh in A.
; True when ax < bx+bw, bx < ax+aw, ay < by+bh and by < ay+ah.
;
; Each call's two boxes are kept first, for the Studio's boxes overlay (the
; ▢ button over the C64), which draws the boxes the game really tests, not
; the sprites' pictures: a ring of 8 slots of 16 bytes in bb_hits, bb_hits_n
; the next slot. A slot is the 11 bytes of arguments as they lie on the C
; stack (bw, by, bx, ah, aw, ay, ax, as above), then bh, then the low byte of
; bb_frames, so the overlay can leave out boxes from long ago. About 150
; cycles a call; X is free here (the test below only uses A, Y and tmp1-4).
_bb_overlap:
        sta tmp4                ; bh
        lda _bb_hits_n          ; the slot's offset: n * 16 (n < 8: no carry out)
        asl
        asl
        asl
        asl
        tax
        ldy #0
@keep:  lda (c_sp),y            ; the 11 argument bytes, as they are
        sta _bb_hits,x
        inx
        iny
        cpy #11
        bne @keep
        lda tmp4                ; then bh
        sta _bb_hits,x
        lda _bb_frames          ; then the frame (low byte)
        sta _bb_hits+1,x
        lda _bb_hits_n          ; the next slot, round the ring
        clc
        adc #1
        and #7
        sta _bb_hits_n
        ; by + bh - ay > 0 ?
        ldy #1
        lda (c_sp),y
        clc
        adc tmp4
        sta tmp1
        iny
        lda (c_sp),y
        adc #0
        sta tmp2
        ldy #7
        lda tmp1
        sec
        sbc (c_sp),y
        sta tmp1
        iny
        lda tmp2
        sbc (c_sp),y
        jsr positive
        bcc @no
        ; ay + ah - by > 0 ?
        ldy #5
        lda (c_sp),y              ; ah
        ldy #7
        clc
        adc (c_sp),y
        sta tmp1
        iny
        lda (c_sp),y
        adc #0
        sta tmp2
        ldy #1
        lda tmp1
        sec
        sbc (c_sp),y
        sta tmp1
        iny
        lda tmp2
        sbc (c_sp),y
        jsr positive
        bcc @no
        ; bx + bw - ax > 0 ?
        ldy #0
        lda (c_sp),y              ; bw
        ldy #3
        clc
        adc (c_sp),y
        sta tmp1
        iny
        lda (c_sp),y
        adc #0
        sta tmp2
        ldy #9
        lda tmp1
        sec
        sbc (c_sp),y
        sta tmp1
        iny
        lda tmp2
        sbc (c_sp),y
        jsr positive
        bcc @no
        ; ax + aw - bx > 0 ?
        ldy #6
        lda (c_sp),y              ; aw
        ldy #9
        clc
        adc (c_sp),y
        sta tmp1
        iny
        lda (c_sp),y
        adc #0
        sta tmp2
        ldy #3
        lda tmp1
        sec
        sbc (c_sp),y
        sta tmp1
        iny
        lda tmp2
        sbc (c_sp),y
        jsr positive
        bcc @no
        lda #1
        .byte $2c               ; BIT abs: skips the LDA #0
@no:    lda #0
        ldx #0
        ldy #11
        jmp addysp

; Carry set if the 16-bit value (A = high byte, tmp1 = low byte) is > 0.
positive:
        bmi @neg
        bne @pos
        lda tmp1
        beq @neg
@pos:   sec
        rts
@neg:   clc
        rts

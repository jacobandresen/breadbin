; bbflags.s - the flags of the tile under a pixel, for a project that asks (see bb.h). In gen/ only then, as the table of
; every tile's flags in assets.c is: 300 bytes that no game without flags has to carry.

        .export _bb_flags_at
        .import _bb_tile_flags, rowlo, rowhi, addysp
        .importzp c_sp, ptr1

SCREEN  = $c000

        .segment "CODE"

; unsigned char __fastcall__ bb_flags_at(int x, int y)
; Stack: x at +0/1; y in A/X.
_bb_flags_at:
        cpx #0
        bne @out                ; y < 0 or y >= 256
        cmp #200
        bcs @out
        lsr                     ; the row
        lsr
        lsr
        tax
        ldy #1
        lda (c_sp),y              ; x, high byte
        beq @x
        cmp #1
        bne @out                ; x < 0 or x >= 512
        dey
        lda (c_sp),y
        cmp #64
        bcs @out                ; x >= 320
        lsr                     ; 256..319: columns 32..39
        lsr
        lsr
        ora #32
        bne @col
@x:     dey
        lda (c_sp),y
        lsr
        lsr
        lsr
@col:   clc
        adc rowlo,x
        sta ptr1
        lda rowhi,x
        adc #>SCREEN
        sta ptr1+1
        ldy #0
        lda (ptr1),y            ; the tile there
        tay
        lda _bb_tile_flags,y
        ldx #0
        ldy #2
        jmp addysp
@out:   lda #0
        ldx #0
        ldy #2
        jmp addysp

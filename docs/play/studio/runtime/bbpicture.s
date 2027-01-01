; bbpicture.s - the sprites "loaded while playing": bb_picture() unpacks one, bb_spr_turn() mirrors it in the sprites'
; memory. In gen/ for a project that calls bb_picture(), else empty.

        .export _bb_picture, _bb_picture_rows, _bb_picture_edge, _bb_spr_turn
        .import _bb_picture_trees, _bb_picture_left, _bb_picture_right
        .import __PICTURES_LOAD__, __PICTURES_RUN__, __PICTURES_SIZE__
        .import image, ram, rom
        .import popa, popax
        .importzp tmp1, tmp2, tmp3, tmp4, ptr1, ptr2, ptr3

; Pictures that were loaded where the variables go (bb.cfg) move into the RAM under the KERNAL, at the very start.
        .segment "PICTURES"
        .constructor lift
        .segment "ONCE"
lift:   lda #<__PICTURES_LOAD__
        ldx #>__PICTURES_LOAD__
        sta ptr1
        stx ptr1+1
        lda #<__PICTURES_RUN__
        ldx #>__PICTURES_RUN__
        sta ptr2
        stx ptr2+1
        ldy #0
        ldx #>(__PICTURES_SIZE__+255)
        beq @none
@byte:  lda (ptr1),y
        sta (ptr2),y            ; (the RAM, whatever ROM is over it)
        iny
        bne @byte
        inc ptr1+1
        inc ptr2+1
        dex
        bne @byte
@none:  rts

bits = ptr2                     ; bb_picture: the bits left of the last byte, right behind ptr1, where the next one is

        .segment "CODE"

; void __fastcall__ bb_picture(BBPicture *from, unsigned char multi)
; Packed by assets/sprites.js (packPictures says how). Some 25 cycles a bit, and an image of a figure is about 200.
LEAF = 240
_bb_picture:
        cmp #1                  ; its trees: the outlines' or the others'
        lda #0
        bcc @kind
        lda #24
@kind:  sta tmp2
        jsr popax
        sta ptr3
        stx ptr3+1
        ldy #2
@from:  lda (ptr3),y
        sta ptr1,y
        dey
        bpl @from
        ldx #0
        txa
@line:  clc                     ; which of 3 bytes are not as above, by which were not the line before
        adc tmp2
        tay
        jsr symbol
        pha
        ora #8                  ; (behind the third: the line is done)
        sta tmp3
@byte:  lsr tmp3
        beq @done
        lda _bb_picture_rows-3,x
        bcc @put
        lsr
        lsr
        lsr
        lsr
        jsr half
        asl
        asl
        asl
        asl
        sta tmp4
        lda _bb_picture_rows-3,x
        and #15
        jsr half
        ora tmp4
@put:   sta _bb_picture_rows,x
        inx
        bne @byte               ; (always)
@done:  pla
        cpx #63
        bne @line
        ldy #2
@to:    lda ptr1,y
        sta (ptr3),y
        dey
        bpl @to
        rts

; The half byte that comes next, where A is above it.
half:   clc
        adc #8
        adc tmp2
        tay
; The symbol that comes next, by the tree of place Y. (Keeps X.)
symbol: lda _bb_picture_trees,y
@node:  cmp #LEAF
        bcs @leaf
        tay
        asl bits
        bne @bit
        sty tmp1                ; the next byte, and a 1 behind its bits
        ldy #0
        jsr ram
        lda (ptr1),y
        jsr rom
        ldy tmp1
        inc ptr1
        bne :+
        inc ptr1+1
:       sec
        rol
        sta bits
@bit:   bcs @one
        lda _bb_picture_left,y
        bcc @node               ; (always)
@one:   lda _bb_picture_right,y
        bcs @node               ; (always)
@leaf:  sbc #LEAF
        rts

; void __fastcall__ bb_picture_edge(unsigned char *ink)
; Some 6,000 cycles.
_bb_picture_edge:
        sta ptr1
        stx ptr1+1
        ldx #62                 ; both bits of every pixel that is there
@pair:  lda _bb_picture_rows,x
        lsr
        and #$55
        ora _bb_picture_rows,x
        sta tmp1
        asl
        and #$aa
        ora tmp1
        sta _bb_picture_rows,x
        dex
        bpl @pair
        inx
        ldy #0
@row:   lda _bb_picture_rows,x  ; the line a pixel to the right,
        lsr
        sta tmp1
        lda _bb_picture_rows+1,x
        ror
        sta tmp2
        lda _bb_picture_rows+2,x
        ror
        sta tmp3
        lda _bb_picture_rows+2,x ; and to the left
        asl
        ora tmp3
        sta tmp3
        lda _bb_picture_rows+1,x
        rol
        ora tmp2
        sta tmp2
        lda _bb_picture_rows,x
        rol
        ora tmp1
        jsr @byte
        lda tmp2
        jsr @byte
        lda tmp3
        jsr @byte
        cpx #63
        bne @row
        rts
@byte:  ora _bb_picture_rows-3,x ; the lines above and below
        ora _bb_picture_rows+3,x
        ora _bb_picture_rows,x  ; but not where it is itself
        eor _bb_picture_rows,x
        ora (ptr1),y
        sta (ptr1),y
        inx
        iny
        rts

; void __fastcall__ bb_spr_turn(unsigned char to, unsigned char from, const unsigned char *mirror)
; The three addresses are put into the loop itself. 1,700 cycles, with interrupts off for 60 at a time.
_bb_spr_turn:
        sta m1+1
        sta m2+1
        sta m3+1
        stx m1+2
        stx m2+2
        stx m3+2
        jsr popa
        jsr image
        lda ptr2
        ldx ptr2+1
        sta ptr1
        stx ptr1+1
        sta f1+1                ; (images begin at 64s, so + 1 and + 2 carry nothing)
        stx f1+2
        stx f2+2
        stx f3+2
        tay
        iny
        sty f2+1
        iny
        sty f3+1
        jsr popa
        jsr image
        ldy ptr2
        ldx ptr2+1
        sty t1+1
        stx t1+2
        stx t2+2
        stx t3+2
        iny
        sty t2+1
        iny
        sty t3+1
        ldy #63                 ; its colour (see bb_spr)
        jsr ram
        lda (ptr1),y
        sta (ptr2),y
        jsr rom

        .segment "DATA"         ; (it changes)
loop:   ldx #60
next:   jsr ram
f1:     ldy $ffff,x
m1:     lda $ffff,y
        pha
f2:     ldy $ffff,x
m2:     lda $ffff,y
t2:     sta $ffff,x
f3:     ldy $ffff,x
m3:     lda $ffff,y
t1:     sta $ffff,x
        pla
t3:     sta $ffff,x
        jsr rom
        dex
        dex
        dex
        bpl next
        rts
        .segment "CODE"
        jmp loop

        .segment "BSS"
        .res 3                  ; (0: above the picture)
_bb_picture_rows:
        .res 63
        .res 3                  ; (0: below it)

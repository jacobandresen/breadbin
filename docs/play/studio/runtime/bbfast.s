; bbfast.s - the Breadbin Studio runtime's calls that a game makes many
; times a frame, in assembly (see bb.h for what each does). In C, cc65 spends
; hundreds of cycles on a call's arguments alone; Bubbler, with six monsters,
; ran at a third of the frame rate until these moved here.
;
; cc65's calling convention, for these __fastcall__ functions: the last
; argument arrives in A (char) or A/X (int, low byte in A); the others are on
; cc65's own stack, pushed left to right, so the second-to-last is at (c_sp).
; A char takes one byte there, an int two. The function removes them before
; it returns (addysp), and returns a char in A with X = 0.
;
; Scratch: cc65's zero-page temporaries tmp1-tmp4 and ptr1, which any
; runtime routine may use. The music interrupt uses only $FB/$FC.

        .export _bb_spr, _bb_spr_hide, _bb_spr_all_hide, _bb_spr_color, _bb_spr_size, _bb_spr_load
        .export image, ram, rom         ; (for bbpicture.s)
        .export _bb_tile, _bb_set_tile, _bb_set_tile_col, _bb_tile_color_at
        .export _bb_unpack, _bb_room_colors
        .export rowlo, rowhi            ; (for bbflags.s and bbscroll.s)
        .import _bb_sprite_color, _bb_sprite_multi, _bb_sprite_count, _bb_tile_color
        .import addysp, popa, popax
        .import done_on, spr_xy, spr_msb, spr_on, spr_dh, spr_mc, spr_dw, spr_col, spr_ptr
        .importzp c_sp, tmp1, tmp2, tmp3, tmp4, ptr1, ptr2, ptr3, ptr4

SCREEN  = $c000
COLOR   = $d800
VIC     = $d000

        .segment "RODATA"
bitof:  .byte $01, $02, $04, $08, $10, $20, $40, $80
notbit: .byte $fe, $fd, $fb, $f7, $ef, $df, $bf, $7f
; row * 40, for the 25 rows
rowlo:  .repeat 25, r
        .byte <(r * 40)
        .endrepeat
rowhi:  .repeat 25, r
        .byte >(r * 40)
        .endrepeat

        .segment "DATA"
mlook:  lda $ffff,x             ; bb_spr_load puts its mirror table here
        rts

        .segment "CODE"

; The sprites are set in memory (spr_xy and on, in bbirq.s); the frame interrupt gives them to the VIC below the
; picture, so none is ever cut in two, however late the game draws.
;
; void __fastcall__ bb_spr(unsigned char n, unsigned char img, int x, int y)
; Stack: x at (c_sp)+0/1, img at +2, n at +3; y in A/X.
_bb_spr:
        clc                     ; y + 50: the VIC's line for the screen's top
        adc #50
        sta tmp3
        txa
        adc #0
        bne @far                ; below the screen (or far above it)
        lda tmp3
        cmp #30
        bcc @far                ; above the top border
        cmp #250
        bcc @yok                ; (250 and on: below the bottom border)
@far:   jmp @off                ; (a branch can't reach that far)
@yok:   ldy #0                  ; x + 24: the VIC's column for the screen's left
        lda (c_sp),y
        clc
        adc #24
        sta tmp1
        iny
        lda (c_sp),y
        adc #0
        sta tmp2
        bmi @off                ; left of the screen
        beq @x0
        cmp #2
        bcs @off
        lda tmp1                ; 256..367 shows
        cmp #<368
        bcs @off
        bcc @show
@x0:    lda tmp1
        beq @off                ; x = 0: hidden at the very left
@show:  ldy #3
        lda (c_sp),y              ; n
        tax
        dey
        lda (c_sp),y              ; img
        tay
        clc
        adc #$40                ; images from $D000: pointer ($D000 - $C000) / 64 + img
        sta spr_ptr,x
        cpy _bb_sprite_count
        bcs @loaded
        lda _bb_sprite_color,y
        sta spr_col,x
        lda _bb_sprite_multi,y
        jmp @multi
@loaded:
        tya
        jsr image               ; one of bb_spr_load's keeps them behind its rows
        stx tmp4
        ldy #63
        lda $01
        tax
        and #$f8
        ora #$04                ; (as ram: below, but without a call: interrupts wait for 13 cycles instead of 50)
        sei
        sta $01
        lda (ptr2),y
        stx $01
        cli
        ldx tmp4
        sta spr_col,x
        and #$80
@multi: ldy #<(spr_mc-spr_msb)
        jsr sprbit
        txa
        asl
        tay
        lda tmp1
        sta spr_xy,y            ; x, low 8 bits
        lda tmp3
        sta spr_xy+1,y          ; y
        lda tmp2                ; x bit 8
        ldy #0
        jsr sprbit
        lda spr_on
        ora bitof,x
        sta spr_on             ; on
        ldy #4
        jmp addysp
@off:   ldy #3
        lda (c_sp),y
        tax
        lda spr_on
        and notbit,x
        sta spr_on
        ldy #4
        jmp addysp

; Sprite X's bit in the register Y after spr_msb: 1 if A is not 0.
sprbit: cmp #1                  ; carry: set it
        lda bitof,x
        bcc @clear
        ora spr_msb,y
        bne @store              ; (always)
@clear: eor #$ff
        and spr_msb,y
@store: sta spr_msb,y
        rts

; void __fastcall__ bb_spr_hide(unsigned char n)
_bb_spr_hide:
        tax
        lda spr_on
        and notbit,x
        sta spr_on
        rts

; void bb_spr_all_hide(void)
_bb_spr_all_hide:
        lda #0
        sta spr_on
        sta done_on
        sta VIC+$15             ; at once: what comes next may take a while (a new room)
        rts

; void __fastcall__ bb_spr_color(unsigned char n, unsigned char color)
_bb_spr_color:
        pha
        jsr popa                ; n
        tax
        pla
        sta spr_col,x
        rts

; ptr2: where sprite image A is. (Keeps X.)
image:  pha
        lsr
        lsr
        clc
        adc #$d0                ; $D000 + A * 64
        sta ptr2+1
        pla
        lsr
        ror
        ror
        and #$c0
        sta ptr2
        rts

; The images are in the RAM under the I/O chips and the KERNAL: in between these two it is there to read and write, and
; no interrupt comes. Short enough (some 40 cycles) not to upset the raster splits. Both keep A, X and Y.
ram:    pha
        lda $01
        sta port
        and #$f8
        ora #$04
        sei
        sta $01
        pla
        rts
rom:    pha
        lda port
        sta $01
        cli
        pla
        rts

; void __fastcall__ bb_spr_load(unsigned char img, const unsigned char *rows, const unsigned char *mirror,
;                                   unsigned char color)
; Stack: mirror at +0/1, rows at +2/3, img at +4; color in A.
_bb_spr_load:
        pha
        ldy #0
        lda (c_sp),y
        sta mlook+1
        iny
        lda (c_sp),y
        sta mlook+2
        sta tmp4                ; 0: as it is
        iny
        lda (c_sp),y
        sta ptr1
        iny
        lda (c_sp),y
        sta ptr1+1
        iny
        lda (c_sp),y
        tax
        jsr image
        pla
        cpx _bb_sprite_count
        bcs @own
        sta _bb_sprite_color,x
@own:   ldy #63                 ; (see bb_spr)
        jsr ram
        sta (ptr2),y
        jsr rom
        ldy #0
@line:  lda (ptr1),y
        sta tmp1
        iny
        lda (ptr1),y
        sta tmp2
        iny
        lda (ptr1),y
        sta tmp3
        lda tmp4
        beq @store
        ldx tmp1                ; the line from right to left
        jsr mlook
        pha
        ldx tmp2
        jsr mlook
        sta tmp2
        ldx tmp3
        jsr mlook
        sta tmp1
        pla
        sta tmp3
@store: dey
        dey
        jsr ram
        lda tmp1
        sta (ptr2),y
        iny
        lda tmp2
        sta (ptr2),y
        iny
        lda tmp3
        sta (ptr2),y
        jsr rom
        iny
        cpy #63
        bne @line
        ldy #5
        jmp addysp

; void __fastcall__ bb_spr_size(unsigned char n, unsigned char dw, unsigned char dh)
; Stack: dw at +0, n at +1; dh in A.
_bb_spr_size:
        sta tmp1                ; dh
        ldy #1
        lda (c_sp),y            ; n
        tax
        dey
        lda (c_sp),y            ; dw
        ldy #<(spr_dw-spr_msb)
        jsr sprbit
        lda tmp1                ; dh
        ldy #<(spr_dh-spr_msb)
        jsr sprbit
        ldy #2
        jmp addysp

; Point ptr1 at screen cell (tmp1, A) = (cx, cy); carry set if off the screen.
cell:   cmp #25
        bcs @off
        tax
        lda tmp1
        cmp #40
        bcs @off
        adc rowlo,x             ; carry is clear
        sta ptr1
        lda rowhi,x
        adc #>SCREEN
        sta ptr1+1
        clc
@off:   rts

; unsigned char __fastcall__ bb_tile(unsigned char cx, unsigned char cy)
_bb_tile:
        pha
        jsr popa
        sta tmp1
        pla
        jsr cell
        bcs @none
        ldy #0
        lda (ptr1),y
        ldx #0
        rts
@none:  lda #0
        tax
        rts

; void __fastcall__ bb_set_tile(unsigned char cx, unsigned char cy, unsigned char t)
; Stack: cy at +0, cx at +1; t in A.
_bb_set_tile:
        sta tmp2
        ldy #1
        lda (c_sp),y
        sta tmp1
        dey
        lda (c_sp),y
        jsr cell
        bcs @done
        ldy #0
        lda tmp2
        sta (ptr1),y            ; the tile
        lda ptr1+1              ; and its colour, at the same place in colour RAM
        clc
        adc #>(COLOR - SCREEN)
        sta ptr1+1
        ldx tmp2
        lda _bb_tile_color,x
        sta (ptr1),y
@done:  ldy #2
        jmp addysp

; void __fastcall__ bb_set_tile_col(unsigned char cx, unsigned char cy, unsigned char t, unsigned char color)
; Stack: t at +0, cy at +1, cx at +2; color in A.
_bb_set_tile_col:
        sta tmp3                ; color
        ldy #2
        lda (c_sp),y            ; cx
        sta tmp1
        dey
        lda (c_sp),y            ; cy
        pha
        dey
        lda (c_sp),y            ; t
        sta tmp2
        pla
        jsr cell
        bcs @done
        ldy #0
        lda tmp2
        sta (ptr1),y
        lda ptr1+1
        clc
        adc #>(COLOR - SCREEN)
        sta ptr1+1
        lda tmp3
        sta (ptr1),y
@done:  ldy #3
        jmp addysp

; void __fastcall__ bb_tile_color_at(unsigned char cx, unsigned char cy, unsigned char color)
; Stack: cy at +0, cx at +1; color in A.
_bb_tile_color_at:
        sta tmp2                ; color
        ldy #1
        lda (c_sp),y            ; cx
        sta tmp1
        dey
        lda (c_sp),y            ; cy
        jsr cell
        bcs @done
        lda ptr1+1
        clc
        adc #>(COLOR - SCREEN)
        sta ptr1+1
        ldy #0
        lda tmp2
        sta (ptr1),y
@done:  ldy #2
        jmp addysp

; void __fastcall__ bb_unpack(unsigned char *to, const unsigned char *from,
;                              unsigned int size)
; Unpacks $FF <count> <byte> runs (a count is 1..255), $FF 0 <distance> <count>
; copies of what is that far back, and plain bytes until `size` bytes are written. A game starts with this: its characters and its
; sprites, 6 KB in some, took up to a second in C.
; ptr1: to, ptr2: from, ptr3: where to stop, ptr4: what to copy.
_bb_unpack:
        sta ptr3
        stx ptr3+1
        jsr popax
        sta ptr2
        stx ptr2+1
        jsr popax
        sta ptr1
        stx ptr1+1
        clc                     ; the end: to + size
        adc ptr3
        sta ptr3
        txa
        adc ptr3+1
        sta ptr3+1
@next:  lda ptr1                ; there yet?
        cmp ptr3
        lda ptr1+1
        sbc ptr3+1
        bcs @done
        jsr @byte
        cmp #$ff
        beq @run
        sta (ptr1),y            ; a plain byte (Y = 0)
        inc ptr1
        bne @next
        inc ptr1+1
        bne @next               ; (always)
@copy:  jsr @byte               ; from so far back
        sta tmp2
        lda ptr1
        sec
        sbc tmp2
        sta ptr4
        lda ptr1+1
        sbc #0
        sta ptr4+1
        jsr @byte               ; so many (Y = 0)
        sta tmp1
@again: lda (ptr4),y
        sta (ptr1),y
        iny
        cpy tmp1
        bne @again
        beq @on                 ; (always)
@run:   jsr @byte
        tax
        beq @copy
        stx tmp1                ; how many
        jsr @byte
        ldy tmp1                ; from the last to the first
@fill:  dey
        sta (ptr1),y
        bne @fill
@on:    lda ptr1
        clc
        adc tmp1
        sta ptr1
        bcc @next
        inc ptr1+1
        bne @next               ; (always)
@byte:  ldy #0                  ; the next byte of `from` in A, and Y = 0
        lda (ptr2),y
        inc ptr2
        bne @done
        inc ptr2+1
@done:  rts

; void bb_room_colors(void)
; Gives every cell of the screen its tile's own colour: 1000 cells, in four
; parts at once (the last one overlaps the third).
_bb_room_colors:
        ldx #0
@cell:  ldy SCREEN,x
        lda _bb_tile_color,y
        sta COLOR,x
        ldy SCREEN+$100,x
        lda _bb_tile_color,y
        sta COLOR+$100,x
        ldy SCREEN+$200,x
        lda _bb_tile_color,y
        sta COLOR+$200,x
        ldy SCREEN+$2e8,x
        lda _bb_tile_color,y
        sta COLOR+$2e8,x
        inx
        bne @cell
        rts

        .segment "BSS"
port:   .res 1                  ; $01 as it was

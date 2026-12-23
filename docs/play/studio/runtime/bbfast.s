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
        .export _bb_overlap, _bb_hits, _bb_hits_n
        .export _bb_flags_at, _bb_tile, _bb_set_tile, _bb_set_tile_col, _bb_tile_color_at
        .export _bb_unpack, _bb_room_colors
        .export _bb_scroll_down, _bb_char_scroll_down, _bb_char_scroll_left, _bb_sin, _bb_cos, _bb_sinr
        .import _bb_sprite_color, _bb_sprite_multi, _bb_tile_flags, _bb_tile_color
        .import addysp, popa, popax
        .import _bb_frames
        .import done_on, spr_xy, spr_msb, spr_on, spr_dh, spr_mc, spr_dw, spr_col, spr_ptr
        .importzp c_sp, tmp1, tmp2, tmp3, tmp4, ptr1, ptr2, ptr3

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

; 256-entry sine table: round(127 * sin(2 * pi * i / 256)) as signed bytes.
sintab: .byte   0,   3,   6,   9,  12,  16,  19,  22,  25,  28,  31,  34,  37,  40,  43,  46
        .byte  49,  51,  54,  57,  60,  63,  65,  68,  71,  73,  76,  78,  81,  83,  85,  88
        .byte  90,  92,  94,  96,  98, 100, 102, 104, 106, 107, 109, 111, 112, 113, 115, 116
        .byte 117, 118, 120, 121, 122, 122, 123, 124, 125, 125, 126, 126, 126, 127, 127, 127
        .byte 127, 127, 127, 127, 126, 126, 126, 125, 125, 124, 123, 122, 122, 121, 120, 118
        .byte 117, 116, 115, 113, 112, 111, 109, 107, 106, 104, 102, 100,  98,  96,  94,  92
        .byte  90,  88,  85,  83,  81,  78,  76,  73,  71,  68,  65,  63,  60,  57,  54,  51
        .byte  49,  46,  43,  40,  37,  34,  31,  28,  25,  22,  19,  16,  12,   9,   6,   3
        .byte   0, 253, 250, 247, 244, 240, 237, 234, 231, 228, 225, 222, 219, 216, 213, 210
        .byte 207, 205, 202, 199, 196, 193, 191, 188, 185, 183, 180, 178, 175, 173, 171, 168
        .byte 166, 164, 162, 160, 158, 156, 154, 152, 150, 149, 147, 145, 144, 143, 141, 140
        .byte 139, 138, 136, 135, 134, 134, 133, 132, 131, 131, 130, 130, 130, 129, 129, 129
        .byte 129, 129, 129, 129, 130, 130, 130, 131, 131, 132, 133, 134, 134, 135, 136, 138
        .byte 139, 140, 141, 143, 144, 145, 147, 149, 150, 152, 154, 156, 158, 160, 162, 164
        .byte 166, 168, 171, 173, 175, 178, 180, 183, 185, 188, 191, 193, 196, 199, 202, 205
        .byte 207, 210, 213, 216, 219, 222, 225, 228, 231, 234, 237, 240, 244, 247, 250, 253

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
        sta tmp4
        clc
        adc #$40                ; images from $D000: pointer ($D000 - $C000) / 64 + img
        sta spr_ptr,x
        ldy tmp4
        lda _bb_sprite_color,y
        sta spr_col,x
        lda _bb_sprite_multi,y
        ldy #<(spr_mc-spr_msb)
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

; void __fastcall__ bb_spr_load(unsigned char img, const unsigned char *rows, const unsigned char *mirror,
;                                   unsigned char color)
; Stack: mirror at +0/1, rows at +2/3, img at +4; color in A.
; The images are in the RAM under the I/O chips, so each line's 3 bytes are read first and stored with the I/O out
; and interrupts off: short enough (some 50 cycles) not to upset the raster splits.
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
        lda (c_sp),y            ; $D000 + img * 64
        tax
        pla
        sta _bb_sprite_color,x
        txa
        lsr
        lsr
        ora #$d0
        sta ptr2+1
        txa
        lsr
        ror
        ror
        and #$c0
        sta ptr2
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
        sei
        lda $01
        pha
        and #$f8
        ora #$04                ; RAM everywhere
        sta $01
        lda tmp1
        sta (ptr2),y
        iny
        lda tmp2
        sta (ptr2),y
        iny
        lda tmp3
        sta (ptr2),y
        pla
        sta $01
        cli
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

; unsigned char __fastcall__ bb_overlap(int ax, int ay, unsigned char aw, unsigned char ah,
;                                       int bx, int by, unsigned char bw, unsigned char bh)
; Stack: bw +0, by +1/2, bx +3/4, ah +5, aw +6, ay +7/8, ax +9/10; bh in A.
; True when ax < bx+bw, bx < ax+aw, ay < by+bh and by < ay+ah.
;
; Each call's two boxes are kept first, for the Studio's hitbox overlay (the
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
; Unpacks $FF <count> <byte> runs (a count is 1..255) and plain bytes until
; `size` bytes are written. A game starts with this: its characters and its
; sprites, 6 KB in some, took up to a second in C.
; ptr1: to, ptr2: from, ptr3: where to stop.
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
@run:   jsr @byte
        sta tmp1                ; how many
        jsr @byte
        ldy tmp1                ; from the last to the first
@fill:  dey
        sta (ptr1),y
        bne @fill
        lda ptr1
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

; void __fastcall__ bb_scroll_down(unsigned char top, unsigned char bot)
; Copies tile and colour rows r -> r+1 for r = bot-1 down to top (0..24).
;
; C64 Trick: Self-Modifying Code (SMC) — classic 6502 demoscene optimization
; (documented on Codebase64 & C64-Wiki). Patching the absolute operand bytes
; of LDA/STA directly in RAM uses `LDA abs,X` (4 cycles) + `STA abs,X` (5 cycles)
; instead of indirect `(zp),Y` (5+6 cycles) and eliminates zero-page pointer
; updates inside the 40-column inner loop (~30% faster on a 1 MHz 6502).
; Stack: top at +0; bot in A.
_bb_scroll_down:
        cmp #25
        bcc @ok
        lda #24
@ok:    sta tmp2                ; dst row (bot down to top+1)
        ldy #0
        lda (c_sp),y            ; top
        sta tmp1
@row:   ldx tmp2
        cpx tmp1
        beq @done
        bcc @done
        ; patch dst = SCREEN + row[x]
        lda rowlo,x
        sta @st_s+1
        sta @st_c+1
        lda rowhi,x
        clc
        adc #>SCREEN
        sta @st_s+2
        adc #>(COLOR - SCREEN)
        sta @st_c+2
        dex
        stx tmp2
        ; patch src = SCREEN + row[x-1]
        lda rowlo,x
        sta @ld_s+1
        sta @ld_c+1
        lda rowhi,x
        clc
        adc #>SCREEN
        sta @ld_s+2
        adc #>(COLOR - SCREEN)
        sta @ld_c+2
        ldx #39
@cp:
@ld_s:  lda SCREEN,x            ; self-modified address
@st_s:  sta SCREEN,x            ; self-modified address
@ld_c:  lda COLOR,x             ; self-modified address
@st_c:  sta COLOR,x             ; self-modified address
        dex
        bpl @cp
        jmp @row
@done:  ldy #1
        jmp addysp

; Point ptr1 at tile A's 8 bytes in CHARSET ($C800 + A * 8).
charptr:
        ldx #0
        stx ptr1+1
        asl                     ; * 2
        rol ptr1+1
        asl                     ; * 4
        rol ptr1+1
        asl                     ; * 8
        rol ptr1+1
        sta ptr1
        lda ptr1+1
        clc
        adc #$c8
        sta ptr1+1
        rts

; void __fastcall__ bb_char_scroll_down(unsigned char t)
; C64 Trick: Charset Animation (classic C64 game technique used in Defender,
; Uridium, and 1980s scrollers; documented on C64-Wiki & Codebase64).
; Rotates the 8 pixel rows of tile `t` directly in Charset RAM ($C800 + t*8)
; in ~65 cycles — animating every copy of that tile across all 1,000 screen
; cells simultaneously with zero Screen RAM writes.
_bb_char_scroll_down:
        jsr charptr
        ldy #7
        lda (ptr1),y
        sta tmp1                ; save bottom row
@loop:  dey
        lda (ptr1),y
        iny
        sta (ptr1),y
        dey
        bne @loop
        lda tmp1
        sta (ptr1),y            ; wrap bottom row to top (Y=0)
        rts

; void __fastcall__ bb_char_scroll_left(unsigned char t)
; C64 Trick: Charset Animation (horizontal 1-bit pixel barrel roll in-place).
; Rotates all 8 rows of tile `t` in Charset RAM ($C800 + t*8) left by 1 pixel
; (~90 cycles) for smooth ocean ripples and scrolling textures.
_bb_char_scroll_left:
        jsr charptr
        ldy #7
@loop:  lda (ptr1),y
        asl
        adc #0                  ; carry bit 7 wraps into bit 0
        sta (ptr1),y
        dey
        bpl @loop
        rts

; signed char __fastcall__ bb_cos(unsigned char a)
; signed char __fastcall__ bb_sin(unsigned char a)
; C64 Trick: Lookup-Table (LUT) Trigonometry — classic 6502 optimization
; (C64-Wiki / Codebase64). A single 256-byte table indexed by angle 0..255
; computes sin(a) or cos(a) = sin(a + 64) in 16 cycles with zero multiplies
; or floating-point math.
_bb_cos:
        clc
        adc #64
_bb_sin:
        tax
        lda sintab,x
        ldx #0
        cmp #$80
        bcc @pos
        dex                     ; sign-extend negative byte into X ($FF)
@pos:   rts

; int __fastcall__ bb_sinr(unsigned char a, unsigned char r)
; r * sin(a), with sin(a) from -1 to 1: |sintab[a]| * r, 8 x 8 bits by shift and add, then / 128 and the sign back.
; About 220 cycles; in C, cc65 takes 900 for it. Orbit places 8 sprites a frame round its rim with this.
; Stack: a at +0; r in A.
_bb_sinr:
        sta tmp1                ; r
        jsr popa
        tax
        lda sintab,x
        sta tmp2                ; the sign, for the end
        bpl :+
        eor #$ff                ; |sin|
        clc
        adc #1
:       sta tmp3
        lda #0                  ; A:tmp3 becomes the product, high:low
        ldx #8
        lsr tmp3
@bit:   bcc :+
        clc
        adc tmp1
:       ror a
        ror tmp3
        dex
        bne @bit
        asl tmp3                ; / 128 is * 2 and the high byte (at most 253)
        rol a
        ldx tmp2
        bmi @neg
        ldx #0
        rts
@neg:   eor #$ff
        ldx #$ff
        clc
        adc #1
        bne :+
        inx                     ; -0 is 0
:       rts

; The hitbox overlay's ring (see bb_overlap): 8 slots of 16 bytes, and the next slot.
        .segment "BSS"
_bb_hits:
        .res 128
_bb_hits_n:
        .res 1

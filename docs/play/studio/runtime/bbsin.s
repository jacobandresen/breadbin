; bbsin.s - sine and cosine (see bb.h). Linked only into a game that calls them, or draws pixels (bbdraw.s).

        .export _bb_sin, _bb_cos, _bb_sinr
        .import popa
        .importzp tmp1, tmp2, tmp3

        .segment "RODATA"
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

        .segment "CODE"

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

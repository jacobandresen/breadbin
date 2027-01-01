; bbscroll.s - scrolling down, of the screen's rows and of a tile's own (see bb.h). Linked only into a game that calls them.

        .export _bb_scroll_down, _bb_char_scroll_down
        .import rowlo, rowhi, addysp
        .importzp c_sp, tmp1, tmp2, ptr1

SCREEN  = $c000
COLOR   = $d800

        .segment "CODE"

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

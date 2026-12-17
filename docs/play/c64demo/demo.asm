; demo.a - breadbin's C64 Demo: a real C64 program around a SID tune, built
; for each tune by build.js (which picks every address below so the demo
; never touches the tune's memory) and run in vc64web, the music on the
; emulator's own SID.
;
; Symbols from build.js:
;   CODE     where this code goes          ZP       20 zero-page bytes the tune never uses
;                                          ZP2      12 more, wherever they fit (a tune
;                                                   may leave no 32 together)
;   SCREEN   the screen (1 KB)             CHARSET  the font (2 KB)
;   SPRITES  16 sprite shapes (1 KB)       VICBANK  the 16 KB bank the VIC sees (0-3)
;   INIT, PLAY, SONG   the tune's routines and the song (from 0)
;   PERIOD   cycles between play calls; MULTI = 1 when that's not one per
;            frame (CIA-timed and multispeed tunes): play runs from an NMI
;   PLAYLINES  raster lines the slowest play call takes (from the analysis)
;   BEAT_PERIOD, BEAT_PHASE  the tune's beat in frames (build.js tempo())
;   HAVE_PIX  1 when the pictures fit: BITMAP (8 KB in the VIC's bank: the
;            multicolour bitmap), PIX_CPH and PIX_ZONER (the packed pictures,
;            tools/c64demo/pics.mjs), MEME (which caption Zoner3d gets)
;   HAVE_VOX  1 when the flyover's world fits too (PIX_VOX): its code only then
; Data from build.js: notes.asm (when each voice starts a note), text.asm (the
; scroller's text, screen codes, $ff at the end).

        !cpu 6510

; ── zero page ────────────────────────────────────────────────────────────
frame   = ZP            ; frames since the start (16 bits)
notep   = ZP + 2        ; the next note event (pointer)
notewait = ZP + 4       ; frames until it
textp   = ZP + 5        ; the scroller's next letter (pointer)
xscroll = ZP + 7        ; the scroller's fine scroll (7..0)
vu      = ZP + 8        ; three VU heights (0..15)
flash   = ZP + 11       ; the border flash, fading (index into flashramp)
barpos  = ZP + 12       ; the raster bars' phase
tmp     = ZP + 13
tmp2    = ZP + 14
ptr     = ZP + 15       ; (2 bytes)
beatwait = ZP + 17      ; frames to the next beat
beats   = ZP + 18       ; beats so far (the bar and phrase are its low bits)
part    = ZP + 19       ; the part on screen (0 .. PARTS - 1)
tick    = ZP2 + 0       ; set by the top IRQ each frame: the main loop's cue
newpart = ZP2 + 1       ; set on a cut: the main loop sets the new part up
phase   = ZP2 + 2       ; 4 phases for the parts' sine waves
ycur    = ZP2 + 6
mptr    = ZP2 + 7       ; (2 bytes) the main loop's own pointer and scratch: an
mtmp    = ZP2 + 9       ; interrupt can come at any time and uses ptr, tmp, tmp2
mtmp2   = ZP2 + 10
barson  = ZP2 + 11       ; the raster bars run (coltab) in this part

SPRITE_COUNT = 16       ; the shapes sprites.js makes
TEXT_D018 = ((SCREEN & $3fff) / $400) << 4 | ((CHARSET & $3fff) / $800) << 1

; ── where things are on the screen ───────────────────────────────────────
ROW_TITLE  = 3
ROW_AUTHOR = 5
ROW_VU_TOP = 9          ; the VU columns: rows 9..20
VU_ROWS    = 12
VU_COL     = 16         ; the first column of voice 1's VU (two wide, a gap of one)
ROW_SCROLL = 23
LINE_SCROLL = 51 + ROW_SCROLL * 8 - 3   ; just above the scroller's row
LINE_PLAY  = 251        ; below the screen: play runs in the lower border
LINE_BARS  = 51 + 7 * 8                 ; the raster bars start under the author
BAR_LINES  = 96

        * = $0200               ; (the output's own count: low, so the flyover's code after the
                                ; demo's never runs it past $ffff; the code itself at CODE)
!pseudopc CODE {
entry   sei
        cld
        ldx #$ff
        txs
        lda #$35                ; RAM, I/O; no ROMs
        sta $01
        lda #$7f                ; no CIA interrupts (the KERNAL's timer is not ours)
        sta $dc0d
        sta $dd0d
        lda $dc0d
        lda $dd0d
        lda #0
        sta $d01a
        sta $d015               ; no sprites yet
        sta $d020
        sta $d021
        lda #$0b                ; screen off while we set up
        sta $d011

        ; the font: the character ROM's first 2 KB (upper case and graphics)
        lda #$33                ; character ROM visible at $D000
        sta $01
        ldx #0
-       !for i, 0, 7 {
        lda $d000 + i * 256,x
        sta CHARSET + i * 256,x
        }
        inx
        bne -
        lda #$35
        sta $01
        ; breadbin's own characters over 27-31 (unused by the texts): hill
        ; slopes, a snowflake, a star
        ldx #5 * 8 - 1
-       lda mychars,x
        sta CHARSET + 27 * 8,x
        dex
        bpl -
        ; and 64-71: a star one pixel wide at each of the 8 positions in a
        ; character, for stars that move a pixel at a time
        ldx #63
-       lda #0
        sta CHARSET + 64 * 8,x
        dex
        bpl -
        ldx #7
-       lda starbits,x
        sta mtmp
        txa
        asl
        asl
        asl
        tay
        lda mtmp
        sta CHARSET + 64 * 8 + 3,y
        dex
        bpl -
        ; (the sprite shapes, sprites.js, the loader put where the VIC finds them)

        ; the VIC's bank ($DD00 bits 0-1, inverted) and where it looks in it
        lda #3
        sta $dd02
        lda #3 - VICBANK
        sta $dd00
        lda #TEXT_D018
        sta $d018

        ; a clear screen, the colour RAM dark grey
        ldx #0
-       lda #$20
        sta SCREEN,x
        sta SCREEN + $100,x
        sta SCREEN + $200,x
        sta SCREEN + $2e8,x
        lda #11
        sta $d800,x
        sta $d900,x
        sta $da00,x
        sta $dae8,x
        inx
        bne -

        jsr draw_titles

        ; the scroller and the notes from the start
        lda #<scrolltext
        sta textp
        lda #>scrolltext
        sta textp + 1
        lda #7
        sta xscroll
        lda #<notes
        sta notep
        lda #>notes
        sta notep + 1
        ldy #0
        lda (notep),y
        lsr
        lsr
        lsr
        sta notewait
        lda #0
        sta frame
        sta frame + 1
        sta vu
        sta vu + 1
        sta vu + 2
        sta flash
        sta barpos
        sta beats
        sta tick
        lda order
        sta part
        lda #1                  ; part 0 sets itself up first thing
        sta newpart
        lda #BEAT_PHASE + 1
        sta beatwait

!if HAVE_C {
        jsr CSCENES             ; the C runtime: its variables zeroed, its stack (cstart.s)
}

        ; the tune
        lda #SONG
        tax
        tay
        jsr INIT
        lda #$35                ; (in case init changed the banks)
        sta $01
        lda #$7f                ; init may start the KERNAL's CIA interrupt: not ours
        sta $dc0d
        lda $dc0d

        ; interrupts: raster IRQs through $FFFE, the tune's timer through $FFFA
        lda #<irq_top
        sta $fffe
        lda #>irq_top
        sta $ffff
        lda #<nmi
        sta $fffa
        lda #>nmi
        sta $fffb
        lda #$1b                ; screen on, 25 rows, raster line bit 8 = 0
        sta $d011
        lda #20
        sta $d012
        lda #1
        sta $d01a
        lsr $d019
!if MULTI {
        ; play at the tune's own rate: CIA 2 timer A, an NMI every PERIOD cycles
        lda #<(PERIOD - 1)
        sta $dd04
        lda #>(PERIOD - 1)
        sta $dd05
        lda #$81
        sta $dd0d
        lda #$11                ; continuous, force load, start
        sta $dd0e
}
        cli

; the main loop: once a frame (when the top IRQ says so), the part's own
; work, which takes too long for an interrupt; on a cut, the new part's set-up
main    lda tick
        beq main
        cmp #2                  ; frames the part's work missed (for the tests: missed)
        bcc +
        inc missed
+       lda #0
        sta tick
        lda newpart
        beq +
        lda #0
        sta newpart
        ldx part
        lda part_init_lo,x
        sta .init + 1
        lda part_init_hi,x
        sta .init + 2
.init   jsr $ffff               ; (the address is set above)
+       ldx part
        lda part_frame_lo,x
        sta .frame + 1
        lda part_frame_hi,x
        sta .frame + 2
.frame  jsr $ffff
        jmp main

; ── the parts: set-up and per-frame work ─────────────────────────────────
; (parts 5 on are in C: scenes.c, through cstart.s's jump table at CSCENES)
PARTS = 16
part_init_lo  !byte <bars_init, <plasma_init, <unicorn_init, <space_init, <big_init, <stampede_init, <bridge_init, <flight_init, <dycp_init, <carousel_init, <spaceuni_init, <kefrens_init, <hurdles_init, <cph_init, <zoner_init, <vox_init
part_init_hi  !byte >bars_init, >plasma_init, >unicorn_init, >space_init, >big_init, >stampede_init, >bridge_init, >flight_init, >dycp_init, >carousel_init, >spaceuni_init, >kefrens_init, >hurdles_init, >cph_init, >zoner_init, >vox_init
part_frame_lo !byte <nothing, <plasma_frame, <unicorn_frame, <space_frame, <big_frame, <(CSCENES + 6), <(CSCENES + 12), <(CSCENES + 18), <dycp_frame, <(CSCENES + 24), <(CSCENES + 30), <kefrens_frame, <(CSCENES + 36), <cph_frame, <zoner_frame, <vox_frame
part_frame_hi !byte >nothing, >plasma_frame, >unicorn_frame, >space_frame, >big_frame, >(CSCENES + 6), >(CSCENES + 12), >(CSCENES + 18), >dycp_frame, >(CSCENES + 24), >(CSCENES + 30), >kefrens_frame, >(CSCENES + 36), >cph_frame, >zoner_frame, >vox_frame

; Part 5, the unicorn stampede (scenes.c): the middle cleared and the raster
; colours on here, the rest in C
; Part 12, the hurdle race (scenes.c): the raster loop as the middle's
; smooth scroll (barson = 2: coltab holds $d016 a line, as in the tech-tech)
hurdles_init
        jsr part_reset
        lda #2
        sta barson
        jmp CSCENES + 33

stampede_init
        jsr part_reset
        lda #1
        sta barson
        jmp CSCENES + 3

; Part 6, the rainbow bridge (scenes.c): a night sky, no raster colours
bridge_init
        jsr part_reset
        jmp CSCENES + 9

; Part 10, unicorns in space (scenes.c, with deep space's stars from here)
spaceuni_init
        jsr part_reset
        jmp CSCENES + 27

; Part 9, the unicorn carousel (scenes.c): a night sky, no raster colours
carousel_init
        jsr part_reset
        jmp CSCENES + 21

; Part 7, the rainbow flight (scenes.c): a night sky, no raster colours
flight_init
        jsr part_reset
        jmp CSCENES + 15

MID_TOP  = 7            ; the rows the parts own: 7 to 21
MID_ROWS = 15

; the middle rows cleared to spaces (part 0 draws its VUs on them)
clear_mid
        ldx #0
--      lda midrow_lo,x
        sta mptr
        lda midrow_hi,x
        sta mptr + 1
        lda #$20
        ldy #39
-       sta (mptr),y
        dey
        bpl -
        inx
        cpx #MID_ROWS
        bne --
        rts

; every part starts from here: the middle cleared, no sprites, no raster colours
part_reset
        lda #1                  ; one phrase, unless the part says more
        sta partlen
!if HAVE_PIX {
        jsr pix_restore         ; (after a picture or the BASIC screen: the text screen back)
}
        lda #0
        sta $d015
        sta barson
        ldx #BAR_LINES - 1      ; (coltab cleared: the flyover keeps its byte column there, vbyte)
-       sta coltab,x
        dex
        bpl -
        jmp clear_mid

bars_init
        jsr part_reset
        lda #1
        sta barson
        jmp vu_colours_ram
nothing rts

; Part 1, a plasma in the colour RAM (after the plasmas of every demo
; since 1990): the middle rows full of solid blocks, each cell's colour
; the sum of two sine waves across and two down, moving each frame and
; kicked forward on the beat.
; Part 11, Kefrens bars (the Amiga classic, by the character): each of the
; 15 middle rows draws one shaded bar, three columns, into a row buffer
; (xbuf, the plasma's) that is never cleared on the way down, so each row
; shows its own bar over all the ones above it: a twisting staircase. The
; bars follow a sine that runs on faster on the beat; colours from the
; tune's palette ramp (plasmacol), edges a shade darker (kdark).
kefrens_init
        jsr part_reset
        jmp solid_rows

kefrens_frame
        lda flash               ; (the beat's flash: faster)
        lsr
        sec
        adc kphase
        sta kphase
        dec kphase2             ; (the second wave the other way, slowly)
        lda #0                  ; the buffer starts black each frame
        ldx #39
-       sta xbuf,x
        dex
        bpl -
        ldx #0
.krow   txa                     ; this row's bar: column 4..34 from two sines,
        asl                     ; a small step a row (a staircase, not a chart)
        asl
        asl                     ; (row * 8)
        adc kphase
        tay
        lda sine,y
        lsr
        lsr
        lsr
        lsr
        sta mtmp
        txa
        asl
        adc kphase2             ; (row * 2 + a slow phase the other way)
        tay
        lda sine,y
        lsr
        lsr
        lsr
        lsr
        sec
        adc mtmp
        adc #3
        sta mtmp
        txa                     ; its colour: down the ramp by row and time
        asl
        asl
        asl
        adc frame
        tay
        lda plasmacol,y
        bne +                   ; (black in the ramp: dark grey, not a hole)
        lda #11
+       tay
        stx mtmp2
        ldx mtmp
        sta xbuf + 1,x          ; bright in the middle ...
        lda kdark,y
        sta xbuf,x              ; ... darker either side
        sta xbuf + 2,x
        ldx mtmp2
        lda midrow_lo,x         ; the buffer so far into this row's colours
        sta mptr
        lda midrow_hi,x
        clc
        adc #>($d800 - SCREEN)
        sta mptr + 1
        ldy #39
-       lda xbuf,y
        sta (mptr),y
        dey
        bpl -
        inx
        cpx #MID_ROWS
        bne .krow
        rts

; each colour a shade darker; the darkest (blue, brown, dark grey) keep
; their own, so no bar loses its edges to black
kdark   !byte 0, 15, 9, 12, 2, 11, 6, 8, 9, 9, 2, 11, 11, 5, 6, 12
kphase  !byte 0
kphase2 !byte 0

plasma_init
        jsr part_reset
solid_rows                      ; (the middle rows solid blocks: Kefrens too)
        ldx #0
--      lda midrow_lo,x
        sta mptr
        lda midrow_hi,x
        sta mptr + 1
        lda #$a0                ; a solid block
        ldy #39
-       sta (mptr),y
        dey
        bpl -
        inx
        cpx #MID_ROWS
        bne --
        rts

plasma_frame
!if MULTI {
        ; a multispeed tune's plays (NMIs, several a frame) leave too little
        ; time for all 600 cells: then the work is split over two frames, the
        ; waves and the top 8 rows on even frames, the other 7 on odd ones
        lda frame
        and #1
        beq +
        lda #MID_ROWS
        sta prow_end
        ldx #8
        jmp .prow
+       lda #8
        sta prow_end
}
        ; the waves move: two across, two down, at their own speeds
        lda phase
        clc
        adc #3
        sta phase
        lda phase + 1
        sec
        sbc #2
        sta phase + 1
        lda phase + 2
        clc
        adc #1
        sta phase + 2
        lda phase + 3
        clc
        adc #4
        sta phase + 3
        lda flash               ; on the beat they jump ahead
        cmp #5
        bne +
        lda phase
        adc #24
        sta phase
        ; a row of the sum across (xbuf), once a frame
+       ldx #39
        ldy phase
-       lda sine,y              ; (a sine of 0..63: four add up to at most 252)
        lsr
        lsr
        sta mtmp
        tya
        clc
        adc #7                  ; the first wave's step per column
        tay
        txa
        asl
        asl                     ; (x * 4 for the second wave, through phase + 1)
        adc phase + 1
        sty mtmp2
        tay
        lda sine,y              ; (a sine of 0..63: four add up to at most 252)
        lsr
        lsr
        clc
        adc mtmp
        sta xbuf,x
        ldy mtmp2
        dex
        bpl -
        ; each row: the sum down, added to xbuf, through the colour table
        ldx #0
.prow   txa
        asl
        asl
        asl                     ; (row * 8)
        adc phase + 2
        tay
        lda sine,y              ; (a sine of 0..63: four add up to at most 252)
        lsr
        lsr
        sta ycur
        txa
        asl
        asl                     ; (row * 4)
        adc phase + 3
        tay
        lda sine,y              ; (a sine of 0..63: four add up to at most 252)
        lsr
        lsr
        clc
        adc ycur
        sta ycur
        lda midrow_lo,x         ; this row's colour RAM, into the store below
        sta .pst + 1
        lda midrow_hi,x
        clc
        adc #>($d800 - SCREEN)
        sta .pst + 2
        lda #<plasmacol         ; the row's sum down folded into the table's
        clc                     ; address (ycur + xbuf stays under 253: no
        adc ycur                ; wrap), so the loop below is a load, a load
        sta .pcol + 1           ; and a store a cell: 600 cells a frame
        lda #>plasmacol
        adc #0
        sta .pcol + 2
        stx mtmp
        ldx #39
-       ldy xbuf,x
.pcol   lda $ffff,y             ; (plasmacol + this row's ycur, set above)
.pst    sta $ffff,x             ; (the row's address is set above)
        dex
        bpl -
        ldx mtmp
        inx
!if MULTI {
        cpx prow_end            ; (the half this frame draws)
} else {
        cpx #MID_ROWS
}
        bne .prow
        rts

; Part 2, the unicorn sled (after the browser demo's Unicorn sled): two
; unicorns with rainbow manes walk across a snowy night, each hauling a sled
; of servers whose LEDs blink with the music; they step and bob on the beat.
; Sprites, all double size: per team a white body, the mane and horn over it
; (coloured through a rainbow) and the sled (multicolour); sprite 6 the moon.
; Behind: an aurora in the raster colours, stars, falling snow, the black
; hills against the glow of the horizon.
SPR_BASE = (SPRITES & $3fff) / 64
SPR_BODY = SPR_BASE             ; + the step (0 or 1)
SPR_MANE = SPR_BASE + 2
SPR_SLED = SPR_BASE + 4
SPR_MOON = SPR_BASE + 5
SPR_SLED_B = SPR_BASE + 11      ; the sled, its LEDs blinking the other way
UNI_Y    = 170                  ; the teams' top line (their hooves on the snow, row 19)
LAP      = 504                  ; sprite X positions go round in 504 (the PAL wrap)
ROW_HILLS = 16
ROW_SNOW = 19
NSTARS   = 18
NFLAKES  = 10

unicorn_init
        jsr part_reset
        lda #1
        sta barson
        ; the hills (rows 16-18, blue) and the snow (rows 19-21, white and grey)
        ldx #39
-       lda hills_top,x
        sta SCREEN + ROW_HILLS * 40,x
        lda hills_mid,x
        sta SCREEN + (ROW_HILLS + 1) * 40,x
        lda #$a0
        sta SCREEN + (ROW_HILLS + 2) * 40,x
        sta SCREEN + ROW_SNOW * 40,x
        sta SCREEN + (ROW_SNOW + 1) * 40,x
        sta SCREEN + (ROW_SNOW + 2) * 40,x
        lda #0                  ; the hills black, against the glow of the horizon
        sta $d800 + (ROW_HILLS * 40),x
        sta $d800 + ((ROW_HILLS + 1) * 40),x
        sta $d800 + ((ROW_HILLS + 2) * 40),x
        lda #1
        sta $d800 + (ROW_SNOW * 40),x
        lda #15
        sta $d800 + ((ROW_SNOW + 1) * 40),x
        lda #12
        sta $d800 + ((ROW_SNOW + 2) * 40),x
        dex
        bpl -
        ; what they're doing, in the snow's last row (grey on black)
        ldx #39
-       lda haul_text,x
        sta SCREEN + (ROW_SNOW + 2) * 40,x
        dex
        bpl -
        ; the stars
        ldx #NSTARS - 1
-       lda star_lo,x
        sta mptr
        lda star_hi,x
        sta mptr + 1
        ldy #0
        lda #31                 ; (a star: breadbin's character 31)
        sta (mptr),y
        dex
        bpl -
        ; the snowflakes start spread over the sky
        ldx #NFLAKES - 1
-       txa
        and #7
        clc
        adc #MID_TOP
        sta flake_row,x
        lda flake_cols,x
        sta flake_col,x
        dex
        bpl -
        lda #UNI_Y
        sta uni_y
        jsr uni_sprites
        lda #$7f
        sta $d015
        rts

; the unicorn sled's sprites: all double size, the sleds multicolour (the
; unicorns' part and the big scroller's)
uni_sprites
        lda #$7f
        sta $d017
        sta $d01d
        lda #%00100100
        sta $d01c
        lda #0
        sta $d01b               ; (in front of the characters)
        lda #11                 ; the racks' frames dark grey, the LEDs green to begin
        sta $d025
        lda #5
        sta $d026
        lda #1
        sta $d027               ; the bodies white
        sta $d02a
        lda #15
        sta $d029               ; the faceplates, traces and runners light grey
        sta $d02c
        lda #15
        sta $d02d               ; the moon
        lda #SPR_SLED
        sta SCREEN + $3f8 + 2
        sta SCREEN + $3f8 + 5
        lda #SPR_MOON
        sta SCREEN + $3f8 + 6
        lda #<292               ; the moon, top right
        sta $d00c
        lda #56
        sta $d00d
        lda #%01000000
        sta $d010
        rts

unicorn_frame
        jsr walk
        ; team 0 at upos, team 1 half a lap on
        lda upos
        sta mtmp
        lda upos + 1
        sta mtmp2
        ldy #0
        jsr team
        jmp unicorn_frame2

; walk on: one pixel a frame round the lap
walk    inc upos
        bne +
        inc upos + 1
+       lda upos
        cmp #<LAP
        lda upos + 1
        sbc #>LAP
        bcc +
        lda #0
        sta upos
        sta upos + 1
+       rts

unicorn_frame2
        lda upos
        clc
        adc #<(LAP / 2)
        sta mtmp
        lda upos + 1
        adc #>(LAP / 2)
        sta mtmp2
        jsr wrap
        ldy #3
        jsr team
        ; the LEDs: a new colour on each beat
        lda flash
        cmp #3
        bcc +
        lda beats
        and #7
        tax
        lda ledcolours,x
        sta $d026
+       jsr twinkle
        lda frame
        and #7
        bne +
        jsr snowfall
+       jmp aurora

; the team whose body is sprite Y (mane Y + 1, sled Y + 2), its unicorn at
; X = mtmp/mtmp2
team    sty ycur                ; (scratch: ycur is free in this part)
        jsr put_x               ; the body
        iny
        jsr put_x               ; the mane, over it
        ; the step: the legs swap on the beat (the two teams out of step)
        tya
        lsr
        lsr                     ; (team 0: 0, team 1: 1)
        clc
        adc beats
        and #1
        tax
        clc
        adc #SPR_BODY
        ldy ycur
        sta SCREEN + $3f8,y
        txa
        clc
        adc #SPR_MANE
        sta SCREEN + $3f8 + 1,y
        ; the mane through the rainbow, a step every 4 frames
        lda frame
        lsr
        lsr
        clc
        adc ycur
        and #7
        tax
        lda rainbow6,x
        sta $d028,y
        ; bob on the beat (the flash fades from 5): up a pixel or few
        lda uni_y
        sec
        sbc flash
        pha
        tya
        asl
        tax
        pla
        sta $d001,x
        sta $d003,x
        lda uni_y               ; the sled: its runners on the hooves' line (its
        sec                     ; last row, the unicorn's 16th: 5 rows, 10 lines)
        sbc #10
        sta $d005,x
        ; the sled close behind: the traces' ends (its right edge) under the
        ; unicorn's chest
        lda mtmp
        sec
        sbc #34
        sta mtmp
        lda mtmp2
        sbc #0
        sta mtmp2
        bpl +
        lda mtmp
        clc
        adc #<LAP
        sta mtmp
        lda mtmp2
        adc #>LAP
        sta mtmp2
+       iny                     ; (the sled: the body + 2)
        iny
        lda frame               ; its LEDs blink: the other shape every 8 frames
        lsr
        lsr
        lsr
        and #1
        tax
        lda sledshape,x
        sta SCREEN + $3f8,y
        jmp put_x

sledshape !byte SPR_SLED, SPR_SLED_B
haul_text !scr " unicorns hauling servers to the cloud  "

; mtmp/mtmp2 (a 9-bit X) into sprite Y's position
put_x   tya
        asl
        tax
        lda mtmp
        sta $d000,x
        lda $d010
        and notmask,y
        ldx mtmp2
        beq +
        ora bitmask,y
+       sta $d010
        rts

; mtmp/mtmp2 back into the lap (0 .. LAP - 1)
wrap    lda mtmp
        cmp #<LAP
        lda mtmp2
        sbc #>LAP
        bcc +
        sta mtmp2
        lda mtmp
        sec
        sbc #<LAP
        sta mtmp
+       rts

; the stars twinkle: each through a few greys, out of step
twinkle ldx #NSTARS - 1
-       lda star_lo,x
        sta mptr
        lda star_hi,x
        clc
        adc #>($d800 - SCREEN)
        sta mptr + 1
        txa
        asl
        asl
        adc frame
        lsr
        lsr
        and #7
        tay
        lda twinkles,y
        ldy #0
        sta (mptr),y
        dex
        bpl -
        rts

; the snow: each flake a row down (out of the sky at the hills: back to the top)
snowfall
        ldx #NFLAKES - 1
.flake  jsr flake_at
        lda #$20                ; off where it was
        sta (mptr),y
        inc flake_row,x
        lda flake_row,x
        cmp #ROW_HILLS
        bcc +
        lda #MID_TOP
        sta flake_row,x
        lda flake_col,x         ; and somewhere else across
        clc
        adc #13
        cmp #40
        bcc ++
        sbc #40
++      sta flake_col,x
+       jsr flake_at
        lda #30                 ; (a snowflake: breadbin's character 30)
        sta (mptr),y
        lda mptr + 1
        clc
        adc #>($d800 - SCREEN)
        sta mptr + 1
        lda #1
        sta (mptr),y
        dex
        bpl .flake
        rts

; mptr = flake X's row, Y = its column
flake_at
        ldy flake_row,x
        lda rowstart_lo,y
        sta mptr
        lda rowstart_hi,y
        sta mptr + 1
        ldy flake_col,x
        rts

; the sky in the raster colours: black to dark blue, an aurora's ribbon of
; purple, cyan and green swaying through it
aurora  ldx #BAR_LINES - 1
-       lda skygrad,x
        sta coltab,x
        dex
        bpl -
        lda frame
        asl
        tax
        lda sine,x              ; the ribbon's top: lines 8 to 39
        lsr
        lsr
        lsr
        clc
        adc #8
        tax
        ldy #0
-       lda aurora_cols,y
        sta coltab,x
        inx
        iny
        cpy #AURORA_H
        bne -
        rts

upos    !word 0
uni_y   !byte UNI_Y             ; the teams' top line (the big scroller's lower)
flake_row !fill NFLAKES, 0
flake_col !fill NFLAKES, 0
flake_cols !byte 3, 31, 17, 8, 25, 36, 12, 21, 1, 29
bitmask !byte 1, 2, 4, 8, 16, 32, 64, 128
notmask !byte $fe, $fd, $fb, $f7, $ef, $df, $bf, $7f
rainbow6 !byte 2, 8, 7, 5, 14, 4, 6, 4    ; (eight: the index is masked)
ledcolours !byte 5, 5, 13, 2, 5, 13, 5, 2
twinkles !byte 1, 15, 12, 11, 12, 15, 1, 1
; the hills: their tops (light blue) and the row under them, slopes at the edges
hills_top
        !byte 32, 27, 160, 160, 28, 32, 32, 27, 160, 28, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32
        !byte 27, 32, 32, 32, 27, 160, 160, 160, 28, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32
hills_mid
        !byte 160, 160, 160, 160, 160, 160, 160, 160, 160, 160, 160, 28, 32, 32, 32, 32, 32, 27, 160, 160
        !byte 160, 160, 160, 160, 160, 160, 160, 160, 160, 28, 32, 32, 32, 32, 32, 27, 160, 160, 160, 160
skygrad
        !byte 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6
        !byte 0, 6, 0, 6, 0, 6, 0, 6, 0, 6, 0, 6, 0, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 14
        !byte 6, 14, 6, 14, 6, 14, 6, 14, 6, 14, 6, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14
AURORA_H = 14
aurora_cols !byte 4, 0, 4, 4, 14, 4, 3, 3, 13, 5, 5, 13, 5, 0
rowstart_lo !for r, 0, 24 { !byte <(SCREEN + r * 40) }
rowstart_hi !for r, 0, 24 { !byte >(SCREEN + r * 40) }
star_lo !for i, 0, NSTARS - 1 { !byte <(SCREEN + (MID_TOP + (i * 5) % 8) * 40 + (i * 17 + 3) % 40) }
star_hi !for i, 0, NSTARS - 1 { !byte >(SCREEN + (MID_TOP + (i * 5) % 8) * 40 + (i * 17 + 3) % 40) }
; breadbin's characters 27-31: slope up, slope down, (spare), snowflake, star
mychars !byte %00000001, %00000011, %00000111, %00001111, %00011111, %00111111, %01111111, %11111111
        !byte %10000000, %11000000, %11100000, %11110000, %11111000, %11111100, %11111110, %11111111
        !byte 0, 0, 0, 0, 0, 0, 0, 0
        !byte %00010000, %01010100, %00111000, %11101110, %00111000, %01010100, %00010000, 0
        !byte 0, 0, 0, %00010000, 0, 0, 0, 0

; Part 3, deep space: stars in three layers (the far ones slow and dim, the
; near ones fast and white), a pixel at a time through characters 64-71, and
; eight balls (sprites) flying round on Lissajous curves, kicked on the beat.
SPR_BALL = SPR_BASE + 6
NSTARROWS = 15                  ; a star in each of the middle rows ...
space_init
        jsr part_reset
        jsr stars_init
        jmp balls_init

; the starfield (deep space's, the unicorns in space's too: scenes.c calls
; these through STARS_INIT and STARS_FRAME)
stars_init
        ldx #NSTARROWS * 2 - 1  ; ... and a second, half a screen on
-       txa
        asl
        asl
        asl
        asl
        asl                     ; (x * 37: spread them out)
        clc
        adc starx_seed,x
        sta starx,x
        lda #0
        sta starhi,x
        dex
        bpl -
        rts

balls_init
        lda #$ff
        sta $d015
        lda #0
        sta $d017
        sta $d01d
        sta $d010
        lda #$ff
        sta $d01c               ; the balls multicolour: shaded
        lda #11
        sta $d025
        lda #1
        sta $d026
        ldx #7
-       lda #SPR_BALL
        sta SCREEN + $3f8,x
        lda ballcolours,x
        sta $d027,x
        dex
        bpl -
        rts

space_frame
        jsr stars_frame
        jmp balls_frame

stars_frame
        ; the stars: off where they were, on where they are now
        ldx #NSTARROWS * 2 - 1
.star   txa                     ; (the row: x mod NSTARROWS)
        cmp #NSTARROWS
        bcc +
        sbc #NSTARROWS
+       tay
        sty mtmp2
        lda midrow_lo,y
        sta mptr
        lda midrow_hi,y
        sta mptr + 1
        jsr star_col
        lda #$20
        sta (mptr),y
        ; move: the layer by the row (rows 0, 3, 6 .. far; 1, 4 .. mid; 2, 5 .. near)
        ldy mtmp2
        lda starx,x
        sec
        sbc layerspeed,y
        sta starx,x
        lda starhi,x
        sbc #0
        bpl +
        lda #<319               ; off the left: in again at the right
        sta starx,x
        lda #1
+       sta starhi,x
        jsr star_col
        lda starx,x
        and #7
        clc
        adc #64                 ; the character with the star at that pixel
        sta (mptr),y
        lda mptr + 1            ; its colour by the layer
        pha
        clc
        adc #>($d800 - SCREEN)
        sta mptr + 1
        sty mtmp
        ldy mtmp2
        lda layercolour,y
        ldy mtmp
        sta (mptr),y
        pla
        sta mptr + 1
        dex
        bpl .star
        rts

balls_frame
        ; the balls: x and y from two sines each, each ball further along
        lda frame
        sta mtmp
        lda flash               ; the beat throws them ahead
        lsr
        clc
        adc ballkick
        sta ballkick
        ldx #7
.ball   txa                     ; each ball 10 frames behind the one before: a snake
        asl
        sta mtmp2
        asl
        asl
        adc mtmp2               ; (x * 10)
        sta mtmp2
        eor #$ff
        sec
        adc mtmp                ; (frame - x * 10)
        clc
        adc ballkick
        sta ycur                ; (the ball's own time)
        tay
        lda sine,y              ; x: 40..295
        sta mtmp2
        txa
        asl
        tay                     ; (y: the register index, x * 2)
        lda mtmp2
        clc
        adc #40
        sta $d000,y
        lda $d010
        and notmask,x
        bcc +
        ora bitmask,x
+       sta $d010
        lda ycur
        asl                     ; (y goes round at twice the speed: a figure of eight)
        tay
        lda sine,y              ; y: 100 + sine * 3/8, 100..195
        lsr
        lsr
        sta mtmp2
        lsr
        adc mtmp2
        adc #100
        pha
        txa
        asl
        tay
        pla
        sta $d001,y
        dex
        bpl .ball
        rts

; Y = the column of star X (its x / 8, 0..39)
star_col
        lda starhi,x
        lsr
        lda starx,x
        ror
        lsr
        lsr
        tay
        rts

starx   !fill NSTARROWS * 2, 0
starhi  !fill NSTARROWS * 2, 0
ballkick !byte 0
starx_seed !for i, 0, NSTARROWS * 2 - 1 { !byte (i * 73 + 11) & 255 }
layerspeed !for r, 0, NSTARROWS - 1 { !byte 1 + (r % 3) }
layercolour !byte 11, 12, 1, 11, 12, 1, 11, 12, 1, 11, 12, 1, 11, 12, 1
starbits !byte $80, $40, $20, $10, $08, $04, $02, $01
ballcolours !byte 2, 8, 7, 5, 3, 14, 4, 10

; Part 4, the big scroller: the tune's title and composer in letters 8
; characters high, each pixel of the font a solid block, sliding left a
; column every other frame; the rows cycle through a rainbow, and the beat
; lights the letters white. Under them a unicorn trots by with its sled.
; The letters ripple sideways too: a tech-tech, the raster loop setting
; each line's fine scroll from a sine wave (barson = 2).
BIG_TOP = 9
big_init
        jsr part_reset
        lda #2                  ; the raster loop as a tech-tech (irq_bars)
        sta barson
        ; a unicorn and its sled trot along under the letters
        lda #184
        sta uni_y
        jsr uni_sprites
        lda #%00000111
        sta $d015
        lda #<bigtext
        sta bigp
        lda #>bigtext
        sta bigp + 1
        lda #0
        sta bigbit
        rts

big_frame
        ; the tech-tech's wave: each line's fine scroll (0-7) from the sine,
        ; running on faster while the beat's flash lasts
        lda flash
        lsr
        sec                     ; (+1: always moving)
        adc wobble_phase
        sta wobble_phase
        tay
        ldx #0
-       lda sine,y
        lsr
        lsr
        lsr
        lsr
        lsr                     ; (0..7)
        ora #$c8                ; (40 columns, as everywhere)
        sta coltab,x
        tya
        clc
        adc #5                  ; (the wave's step a line)
        tay
        inx
        cpx #BAR_LINES
        bne -
        jsr walk
        lda upos
        sta mtmp
        lda upos + 1
        sta mtmp2
        ldy #0
        jsr team
        lda frame
        and #1
        beq +
        jmp .colours
+
        ; every row a column to the left
        !for r, 0, 7 {
        ldx #0
-       lda SCREEN + (BIG_TOP + r) * 40 + 1,x
        sta SCREEN + (BIG_TOP + r) * 40,x
        inx
        cpx #39
        bne -
        }
        ; the new column: the letter's font bits, column bigbit
        lda bigp
        sta mptr
        lda bigp + 1
        sta mptr + 1
        ldy #0
        lda (mptr),y
        cmp #$ff                ; the end: round again
        bne +
        lda #<bigtext
        sta bigp
        sta mptr
        lda #>bigtext
        sta bigp + 1
        sta mptr + 1
        lda (mptr),y
+       sta mtmp                ; the letter's font: CHARSET + letter * 8
        lda #0
        sta mptr + 1
        lda mtmp
        asl
        rol mptr + 1
        asl
        rol mptr + 1
        asl
        rol mptr + 1
        clc
        adc #<CHARSET
        sta mptr
        lda mptr + 1
        adc #>CHARSET
        sta mptr + 1
        ldx bigbit
        lda starbits,x          ; (the column's bit: $80 >> column)
        sta mtmp2
        !for r, 0, 7 {
        ldy #r
        lda (mptr),y
        and mtmp2
        beq +
        lda #$a0
        !byte $2c               ; (skip the space)
+       lda #$20
        sta SCREEN + (BIG_TOP + r) * 40 + 39
        }
        inc bigbit
        lda bigbit
        cmp #8
        bne .colours
        lda #0
        sta bigbit
        inc bigp
        bne .colours
        inc bigp + 1
.colours
        ; each row its colour, the rainbow moving down; white on the beat
        lda frame
        lsr
        lsr
        sta mtmp2
        ldx #7
-       txa                     ; (a step of the rainbow a row, moving every 4 frames)
        asl
        sec
        sbc mtmp2
        and #15
        tay
        lda bigrainbow,y
        ldy flash
        cpy #4
        bcc +
        lda #1
+       sta mtmp
        lda bigrow_lo,x
        sta mptr
        lda bigrow_hi,x
        sta mptr + 1
        lda mtmp
        ldy #39
--      sta (mptr),y
        dey
        bpl --
        dex
        bpl -
        rts

bigp    !word 0
wobble_phase !byte 0
bigbit  !byte 0
bigrainbow !byte 2, 2, 8, 8, 7, 7, 5, 5, 3, 3, 14, 14, 4, 4, 10, 10
bigrow_lo !for r, 0, 7 { !byte <($d800 + (BIG_TOP + r) * 40) }
bigrow_hi !for r, 0, 7 { !byte >($d800 + (BIG_TOP + r) * 40) }

; Part 8, the DYCP scroller ("different Y character positions"): the
; tune's title and composer bob along a sine wave, each letter at its own
; height. Each of the 40 columns is two characters tall (176 + 2 x over
; 177 + 2 x: the charset's last 640 bytes, reversed glyphs nothing else
; uses), one strip of 16 bytes; a frame clears the strips and draws each
; column's letter into its strip at its height (0-8). The letters step a
; column on every 2 frames; the wave runs on smoothly over them.
DYCP_ROW = 12
STRIPS   = CHARSET + 176 * 8
dycp_init
        jsr part_reset
        ldx #39
-       txa                     ; the two rows: each column its own pair of characters
        asl
        clc                     ; (an add: 2 x and 176 share bits, an ora would merge them)
        adc #176
        sta SCREEN + DYCP_ROW * 40,x
        ora #1
        sta SCREEN + (DYCP_ROW + 1) * 40,x
        lda #$20                ; the letters start blank
        sta dycp_chars,x
        dex
        bpl -
        lda #<bigtext
        sta dycp_p
        lda #>bigtext
        sta dycp_p + 1
        lda #40                 ; the row full of letters from the start
        sta mtmp
-       jsr dycp_step
        dec mtmp
        bne -
        rts

dycp_frame
        ; every 2 frames, the letters a column left, the next one in at the right
        lda frame
        and #1
        bne .dclear
        jsr dycp_step
        jmp .dclear

; the letters a column left, the text's next one in at the right
dycp_step
        ldx #0
-       lda dycp_chars + 1,x
        sta dycp_chars,x
        inx
        cpx #39
        bne -
        lda dycp_p
        sta mptr
        lda dycp_p + 1
        sta mptr + 1
        ldy #0
        lda (mptr),y
        cmp #$ff                ; the end: round again
        bne +
        lda #<bigtext
        sta dycp_p
        sta mptr
        lda #>bigtext
        sta dycp_p + 1
        sta mptr + 1
        lda (mptr),y
+       sta dycp_chars + 39
        inc dycp_p
        bne +
        inc dycp_p + 1
+       rts

.dclear ; first the beam below the two rows: the clearing and drawing take
        ; most of a frame, and the VIC showing the strips half drawn (the
        ; first try: only the right columns, drawn first, ever showed) tears
-       lda $d011
        bmi +                   ; (lines 256 on: below them)
        lda $d012
        cmp #51 + (DYCP_ROW + 2) * 8
        bcc -
+       ; the strips cleared (640 bytes: three runs of 256 that overlap)
        lda #0
        tax
-       sta STRIPS,x
        sta STRIPS + 256,x
        sta STRIPS + 384,x
        inx
        bne -
        ; each column: its letter's 8 bytes into its strip, at its height
        ldx #39
.dcol   lda dycp_chars,x        ; the letter's glyph: CHARSET + letter * 8
        sta mtmp
        lda #0
        asl mtmp
        rol
        asl mtmp
        rol
        asl mtmp
        rol
        adc #>CHARSET           ; (the carry is clear: the rol's top bit was 0)
        sta mptr + 1
        lda mtmp
        sta mptr
        ; the height: the wave at this column, 0-8
        txa
        asl
        asl
        asl                     ; (x * 8: a wave across the 40 columns)
        adc frame               ; (... running on)
        adc frame
        tay
        lda sine,y
        lsr
        lsr
        lsr
        lsr
        lsr                     ; (0..7)
        clc
        adc strip_lo,x          ; the strip, from the height down
        sta .dst + 1
        lda strip_hi,x
        adc #0
        sta .dst + 2
        ldy #7
-       lda (mptr),y
.dst    sta $ffff,y             ; (the strip + the height, set above)
        dey
        bpl -
        dex
        bpl .dcol
        ; the colours: a rainbow running along the two rows
        lda frame
        lsr
        lsr
        sta mtmp2
        ldx #39
-       txa
        clc
        adc mtmp2
        and #15
        tay
        lda bigrainbow,y
        sta $d800 + DYCP_ROW * 40,x
        sta $d800 + (DYCP_ROW + 1) * 40,x
        dex
        bpl -
        rts

dycp_p  !word 0
dycp_chars !fill 40, $20
strip_lo !for x, 0, 39 { !byte <(STRIPS + x * 16) }
strip_hi !for x, 0, 39 { !byte >(STRIPS + x * 16) }


; ── the pictures: Copenhagen and Zoner3d ──────────────────────────────────
; Multicolour bitmaps (tools/c64demo/pics.mjs: painted, or from breadbin's
; own assets), packed. The bitmap's top 23 rows show the picture; the
; screen's colours there come from the picture too; the scroller's rows stay
; text (irq_pix switches back). pixtab: each line's background.
!if HAVE_PIX {
!zone pictures {
PIX_D018 = ((SCREEN & $3fff) / $400) << 4 | ((BITMAP & $3fff) / $2000) << 3
PIX_IRQ_LINE = 46               ; irq_pix starts above the screen's first line (51)
PIX_LAST = 51 + 183             ; the picture's last line (23 rows)
PIX_ROWS = 23
SPR_PIX  = ((CHARSET & $3fff) + 176 * 8) / 64   ; the pictures' sprites, over the DYCP's characters
SPR_SHADE = SPR_BASE + 12       ; Zoner3d's shades, two halves
SPR_GULL = SPR_BASE + 14        ; a gull, wings up and down

pixon   !byte 0                 ; 1: the picture shows (irq_top, irq_pix)
pixline !byte PIX_IRQ_LINE      ; where irq_pix starts (lower: no background changes, the voxels)
dirty   !byte 0                 ; 1: the text screen needs putting back (pix_restore)
pt      !word 0                 ; frames since the part began
pstate  !byte 0                 ; where the part is in its story
pixtab  !fill 184, 0            ; each picture line's background

; Unpack one stream of a picture (tools/c64demo/pics.mjs pack) from mptr to
; the address in A (low) and Y (high); mptr ends past the stream. A token t:
; below $7f, t + 1 bytes as they are; $7f, the end; from $80, (t & $7f) + 3
; bytes copied from (the next two bytes) back. Copies go through the
; addresses in the code itself (no zero page: the tune's).
unpack  sta .dst + 1
        sty .dst + 2
        ldy #0
.next   lda (mptr),y
        inc mptr
        bne +
        inc mptr + 1
+       cmp #$7f
        beq .end
        bcs .match
        tax                     ; t + 1 bytes as they are
        inx
-       lda (mptr),y
        inc mptr
        bne +
        inc mptr + 1
+       jsr .put
        dex
        bne -
        beq .next
.match  and #$7f
        clc
        adc #3
        tax
        lda .dst + 1            ; from = here - the offset
        sec
        sbc (mptr),y
        sta .from + 1
        iny
        lda .dst + 2
        sbc (mptr),y
        sta .from + 2
        dey
        lda mptr
        clc
        adc #2
        sta mptr
        bcc .from
        inc mptr + 1
.from   lda $ffff
        inc .from + 1
        bne +
        inc .from + 2
+       jsr .put
        dex
        bne .from
        beq .next
.put
.dst    sta $ffff
        inc .dst + 1
        bne +
        inc .dst + 2
+
.end    rts

; a whole picture from (A low, Y high): the bitmap, the screen, the colour
; RAM and the lines' backgrounds, in that order (the picture shows as the
; screen and colours arrive, top to bottom)
unpack_pic
        sta mptr
        sty mptr + 1
        lda #<BITMAP
        ldy #>BITMAP
        jsr unpack
; (the rest of a picture from mptr: the colours and the lines' backgrounds)
unpack_colours
        lda #<SCREEN
        ldy #>SCREEN
        jsr unpack
        lda #<$d800
        ldy #>$d800
        jsr unpack
        lda #<pixtab
        ldy #>pixtab
        jmp unpack

; the picture's rows of the screen and colour RAM black, every line's
; background black: a black picture, whatever the bitmap holds
pix_dark
        lda #0
        tax
-       sta SCREEN,x
        sta SCREEN + $100,x
        sta SCREEN + $200,x
        sta $d800,x
        sta $d900,x
        sta $da00,x
        inx
        bne -
-       sta SCREEN + $300,x
        sta $db00,x
        inx
        cpx #PIX_ROWS * 40 - $300
        bne -
        ldx #0
-       sta pixtab,x
        inx
        cpx #184
        bne -
        rts

; the picture on: bitmap mode from the next frame (irq_top)
pix_on  lda #<irq_pix
        sta pixvec
        lda #>irq_pix
        sta pixvec + 1
        lda #$3b
        sta d011v
        lda #PIX_IRQ_LINE
        sta pixline
        lda #1
        sta pixon
        sta dirty
        rts

; after a picture (or the BASIC screen): the text screen as the demo began
; (cleared, the titles, the colours), the sprites' settings back to plain
pix_restore
        lda dirty
        beq +
        lda #0
        sta dirty
        sta pixon
        sta border
        sta $d017
        sta $d01d
        sta $d01c
        sta $d01b
        lda #$0b                ; blank while the screen is put back
        sta d011v
        lda #$ff
        sta flashmask
        ldx #0
-       lda #$20
        sta SCREEN,x
        sta SCREEN + $100,x
        sta SCREEN + $200,x
        sta SCREEN + $300 - 8,x ; (to row 22's end and a little over: the scroller's row is put back below)
        lda #11
        sta $d800,x
        sta $d900,x
        sta $da00,x
        sta $db00 - 8,x
        inx
        bne -
        jsr draw_titles         ; (and the scroller's colours, which the line above went over)
        lda #$1b
        sta d011v
+       rts

; the pictures' sprites (sprites.js: the shades, the gull) where the VIC
; sees them: over the DYCP's characters 176 on, which no picture uses
pix_sprites
        ldx #0
-       lda SPRITES + 12 * 64,x
        sta CHARSET + 176 * 8,x
        inx
        bne -
        rts
SPR_P_SHADE = SPR_PIX           ; (copied: the shades' two halves, then the gull's two wings)
SPR_P_GULL = SPR_PIX + 2

; part time: pt counts the part's frames
tick_pt inc pt
        bne +
        inc pt + 1
+       rts

; put the text at (mptr), $ff ended, on the screen at (A low, Y high)
putstr  sta .ps + 1
        sty .ps + 2
        ldy #0
-       lda (mptr),y
        cmp #$ff
        beq +
.ps     sta $ffff,y
        iny
        bne -
+       rts

; Part 13: Copenhagen. A C64 just switched on: the READY prompt, the
; cursor blinking, LOAD"COPENHAGEN",8,1 typed in, SEARCHING, LOADING with
; the border's loader stripes (the picture unpacks meanwhile, the screen
; blank, as loaders do), then the picture: Nyhavn at sunset, gulls over the
; harbour and the low sun glinting on the water. Two phrases long.
CPH_TYPE_ROW = 6
cph_init
        jsr part_reset
        lda #2
        sta partlen
        lda #0
        sta flashmask           ; (the BASIC screen's border stays light blue)
        sta pstate
        sta pt
        sta pt + 1
        lda #1
        sta dirty
        lda #14
        sta border
        lda #6
        sta $d021
        ; the screen's rows 0-22 blank, light blue letters
        ldx #0
-       lda #$20
        sta SCREEN,x
        sta SCREEN + $100,x
        sta SCREEN + $200,x
        lda #14
        sta $d800,x
        sta $d900,x
        sta $da00,x
        inx
        bne -
-       lda #$20
        sta SCREEN + $300,x
        lda #14
        sta $db00,x
        inx
        cpx #PIX_ROWS * 40 - $300
        bne -
        lda #<basic1
        sta mptr
        lda #>basic1
        sta mptr + 1
        lda #<(SCREEN + 1 * 40 + 4)
        ldy #>(SCREEN + 1 * 40 + 4)
        jsr putstr
        lda #<basic2
        sta mptr
        lda #>basic2
        sta mptr + 1
        lda #<(SCREEN + 3 * 40 + 1)
        ldy #>(SCREEN + 3 * 40 + 1)
        jsr putstr
        lda #<ready
        sta mptr
        lda #>ready
        sta mptr + 1
        lda #<(SCREEN + 5 * 40)
        ldy #>(SCREEN + 5 * 40)
        jmp putstr

cph_frame
        jsr tick_pt
        lda pstate
        asl
        tax
        lda cph_states,x
        sta .go + 1
        lda cph_states + 1,x
        sta .go + 2
.go     jmp $ffff
cph_states !word cph_ready, cph_type, cph_search, cph_load, cph_run, cph_show

; the cursor blinks where the typing is (a reversed space, every 16 frames)
cursor  lda pt
        and #16
        beq +
        lda #$a0
        !byte $2c
+       lda #$20
        ldx typed
        sta SCREEN + CPH_TYPE_ROW * 40,x
        rts

; READY. and the cursor, a second
cph_ready
        jsr cursor
        lda pt
        cmp #40
        bne +
        inc pstate
        lda #0
        sta typed
        sta pt
+       rts

; LOAD"COPENHAGEN",8,1 typed a letter every 3 frames
cph_type
        lda pt
        cmp #3
        bcc cursor
        lda #0
        sta pt
        ldx typed
        lda loadcmd,x
        cmp #$ff
        beq +
        sta SCREEN + CPH_TYPE_ROW * 40,x
        inc typed
        jmp cursor
+       lda #$20                ; RETURN: no cursor; SEARCHING FOR COPENHAGEN
        sta SCREEN + CPH_TYPE_ROW * 40,x
        lda #<searching
        sta mptr
        lda #>searching
        sta mptr + 1
        lda #<(SCREEN + (CPH_TYPE_ROW + 2) * 40)
        ldy #>(SCREEN + (CPH_TYPE_ROW + 2) * 40)
        jsr putstr
        inc pstate
        rts

; a moment's search, then LOADING: the screen blank, the picture unpacked
cph_search
        lda pt
        cmp #35
        bne +
        lda #<loading
        sta mptr
        lda #>loading
        sta mptr + 1
        lda #<(SCREEN + (CPH_TYPE_ROW + 3) * 40)
        ldy #>(SCREEN + (CPH_TYPE_ROW + 3) * 40)
        jsr putstr
+       lda pt
        cmp #50
        bne +
        lda #$0b                ; the screen off, as a loader has it
        sta d011v
        lda #0
        sta pt
        inc pstate
        lda #<PIX_CPH           ; the bitmap only (the text screen stays for READY and RUN;
        sta mptr                ; the colours come after RUN)
        lda #>PIX_CPH
        sta mptr + 1
        lda #<BITMAP
        ldy #>BITMAP
        jsr unpack
        lda mptr
        sta picp
        lda mptr + 1
        sta picp + 1
+       rts

; the loader's stripes: the border a new colour every few lines, as fast as
; a turbo loader's, until the next frame (the main loop's whole time)
cph_load
        lda pt
        cmp #60
        beq .shown
        ldx stripe
--      lda sine,x
        and #15
        sta $d020
        lda sine + 64,x
        and #31
        tay
-       dey
        bne -
        inx
        lda tick
        beq --
        stx stripe
        rts
.shown  lda #$1b                ; loaded: READY. again, and RUN typed
        sta d011v
        lda #14
        sta border
        lda #<ready
        sta mptr
        lda #>ready
        sta mptr + 1
        lda #<(SCREEN + (CPH_TYPE_ROW + 4) * 40)
        ldy #>(SCREEN + (CPH_TYPE_ROW + 4) * 40)
        jsr putstr
        lda #0
        sta pt
        sta typed
        inc pstate
        rts

; RUN typed under READY., then the picture: its colours unpacked behind a
; blank screen (a few frames), the border black, the gulls out
RUN_ROW = CPH_TYPE_ROW + 5
cph_run
        lda pt
        cmp #24
        bcc +
        lda pt
        and #7
        bne +
        ldx typed
        cpx #3
        beq .run
        lda runcmd,x
        sta SCREEN + RUN_ROW * 40,x
        inc typed
+       lda pt                  ; the cursor after what's typed
        and #16
        beq +
        lda #$a0
        !byte $2c
+       lda #$20
        ldx typed
        sta SCREEN + RUN_ROW * 40,x
        rts
.run    lda pt
        cmp #24 + 8 * 3 + 16
        bcs +
        rts
+
        lda #$0b
        sta d011v
        lda picp
        sta mptr
        lda picp + 1
        sta mptr + 1
        jsr unpack_colours
        lda #0
        sta border
        lda #$ff
        sta flashmask
        jsr pix_sprites
        lda #0
        sta $d01c               ; (hires gulls)
        sta $d017
        sta $d01d
        lda #1
        sta $d027
        lda #15
        sta $d028
        lda #3
        sta $d015
        inc pstate
        jmp pix_on

; the picture: the gulls glide over, flapping; the harbour's lines glint
cph_show
        ; gull 0 crosses in 20 seconds (x: pt / 4), gull 1 slower (pt / 8 + 100)
        lda pt + 1
        sta mtmp
        lda pt
        lsr mtmp
        ror
        lsr mtmp
        ror
        sta $d000
        lda mtmp
        and #1
        sta mtmp2
        lsr mtmp
        ror
        clc
        adc #100
        sta $d002
        lda mtmp
        adc #0
        and #1
        asl
        ora mtmp2
        sta $d010
        ldx pt                  ; gliding up and down a little
        lda sine,x
        lsr
        lsr
        lsr
        lsr
        clc
        adc #64
        sta $d001
        txa
        asl
        tax
        lda sine,x
        lsr
        lsr
        lsr
        lsr
        clc
        adc #84
        sta $d003
        lda pt                  ; the wings: up and down every 8 frames, the two out of step
        lsr
        lsr
        lsr
        and #1
        clc
        adc #SPR_P_GULL
        sta SCREEN + $3f8
        eor #1
        sta SCREEN + $3f9
        ; the water: a line whose background is the harbour's blue (6)
        ; flickers to light blue (14) where a moving sine is near its top
        ldx #WATER_TOP
-       lda pixtab,x
        cmp #6
        beq +
        cmp #14
        bne ++
+       txa
        asl
        asl
        asl
        adc pt
        adc pt
        tay
        lda sine,y
        cmp #236
        lda #6
        bcc +
        lda #14
+       sta pixtab,x
++      inx
        cpx #184
        bne -
        rts
WATER_TOP = 120                 ; (the painting's harbour starts at line 121)

stripe  !byte 0
typed   !byte 0
picp    !word 0                 ; where the picture's colours start (unpacked after RUN)
runcmd  !scr "run"
basic1  !scr "**** breadbin 64 basic v2 ****", $ff
basic2  !scr "64k ram system  38911 basic bytes free", $ff
ready   !scr "ready.", $ff
loadcmd !scr "load", 34, "copenhagen", 34, ",8,1", $ff
searching !scr "searching for copenhagen", $ff
loading !scr "loading", $ff

; Part 14: Zoner3d, the meme. breadbin's author's portrait (their Mastodon
; avatar, put in breadbin at their request) builds up top to bottom between
; copper bars; their name in big outlined letters; on the beat, pixel
; shades drop onto their glasses; then a meme's two captions. Two phrases.
SHADE_X = 138                   ; the shades on the glasses (pics.mjs PORTRAIT: the eyes at
SHADE_Y = 115                   ; the photo's 25,31 of 96)
zoner_init
        jsr part_reset
        lda #2
        sta partlen
        lda #0
        sta pstate
        sta pt
        sta pt + 1
        sta vy
        jsr pix_dark
        jsr pix_on
        lda #<PIX_ZONER
        ldy #>PIX_ZONER
        jsr unpack_pic
        ; the caption rows (0-1, 21-22): 01 black (the outline), 11 white (the letters)
        ldx #79
-       lda #0
        sta SCREEN,x
        sta SCREEN + 21 * 40,x
        lda #1
        sta $d800,x
        sta $d800 + 21 * 40,x
        dex
        bpl -
        ; the shades: two multicolour halves, double width, black with a white glint
        jsr pix_sprites
        lda #3
        sta $d01c
        sta $d01d
        lda #0
        sta $d017
        sta $d027
        sta $d028
        lda #1
        sta $d025
        lda #SPR_P_SHADE
        sta SCREEN + $3f8
        lda #SPR_P_SHADE + 1
        sta SCREEN + $3f9
        lda #<SHADE_X
        sta $d000
        lda #<(SHADE_X + 48)
        sta $d002
        lda #((SHADE_X >> 8) & 1) | (((SHADE_X + 48) >> 8) & 1) << 1
        sta $d010
        lda #0                  ; (above the screen: hidden by the border)
        sta $d001
        sta $d003
        sta shadey
        lda #3
        sta $d015
        ; the name first
        lda #<name_z
        ldx #>name_z
        ldy #0
        jmp caption

zoner_frame
        jsr tick_pt
        jsr copper
        lda pstate
        bne .drop
        lda pt                  ; the shades fall on the third beat
        cmp #BEAT_PERIOD * 3
        bcc .rts
        inc pstate
        lda pstate
.drop   cmp #1
        bne .meme
        inc vy                  ; falling faster each frame
        lda shadey
        clc
        adc vy
        cmp #SHADE_Y
        bcc +
        lda #5                  ; on: a flash
        sta flash
        inc pstate
        lda #SHADE_Y
+       sta shadey
        sta $d001
        sta $d003
.rts    rts
.meme   ldx #SHADE_Y            ; on: a nod on every beat (two lines down for four frames)
        lda beatwait
        cmp #BEAT_PERIOD - 3
        bcc +
        ldx #SHADE_Y + 2
+       stx $d001
        stx $d003
        lda pstate
        cmp #2
        bne .rts
        lda pt                  ; (the name up 4.5 seconds, as the browser's)
        cmp #225
        bcc .rts
        inc pstate
        ldy #0                  ; the band cleared, the meme's two captions
        jsr clear_band
        ldy #21
        jsr clear_band
        lda #MEME * 2
        asl
        tax
        lda memes,x
        pha
        lda memes + 1,x
        tax
        pla
        ldy #0
        jsr caption
        lda #MEME * 2 + 1
        asl
        tax
        lda memes,x
        pha
        lda memes + 1,x
        tax
        pla
        ldy #21
        jmp caption

; three copper bars behind: pixtab cleared, each bar a 16-line gradient
; from the tune's palette (bargrad), on a sine, kicked on by the beat
copper  lda #0
        ldx #183
-       sta pixtab,x
        dex
        cpx #$ff
        bne -
        lda #3                  ; (four bars, a quarter of the sine apart)
        sta mtmp
--      lda mtmp
        asl
        asl
        asl
        asl
        asl
        asl
        clc
        adc pt
        adc pt
        tax
        lda sine,x
        lsr
        clc
        adc #12
        tax                     ; the bar's first line
        lda mtmp
        asl
        asl
        asl
        asl
        tay                     ; its gradient
        lda #16
        sta mtmp2
-       lda bargrad,y
        sta pixtab,x
        inx
        iny
        dec mtmp2
        bne -
        dec mtmp
        bpl --
        rts

; a caption band (rows Y, Y + 1) of the bitmap cleared: 640 bytes
clear_band
        lda bitrow_lo,y
        sta .c1 + 1
        sta .c2 + 1
        sta .c3 + 1
        lda bitrow_hi,y
        sta .c1 + 2
        clc
        adc #1
        sta .c2 + 2
        adc #1
        sta .c3 + 2
        lda #0
        tax
.c1     sta $ffff,x
.c2     sta $ffff,x
        cpx #128
        bcs +
.c3     sta $ffff,x
+       inx
        bne .c1
        rts

; A caption: the text at (A low, X high), $ff ended, centred in big letters
; on the bitmap's rows Y and Y + 1: each of the font's pixels one
; multicolour pixel wide and two lines high, white (11), outlined in black
; (01) where the letter is not but a neighbour is; elsewhere 00, so the
; copper bars show through.
caption sta mptr
        stx mptr + 1
        sty crow
        ldy #0
-       lda (mptr),y
        cmp #$ff
        beq +
        iny
        bne -
+       sty mtmp                ; the length; the first column: 20 - the length (two a letter)
        lda #20
        sec
        sbc mtmp
        sta ccol
        lda #0
        sta cidx
.letter ldy cidx
        lda (mptr),y
        cmp #$ff
        bne +
        rts
+       sta .font + 1           ; the letter's 8 rows into gbuf + 1 (gbuf, gbuf + 9: empty)
        lda #0
        asl .font + 1
        rol
        asl .font + 1
        rol
        asl .font + 1
        rol
        adc #>CHARSET
        sta .font + 2
        ldx #7
.font   lda $ffff,x
        sta gbuf + 1,x
        dex
        bpl .font
        ; the outline: where the letter is not but a neighbour (up, down,
        ; sideways, corners) is
        ldx #8
-       lda gbuf - 1,x
        ora gbuf,x
        ora gbuf + 1,x
        sta mtmp2
        asl
        ora mtmp2
        sta mtmp
        lda mtmp2
        lsr
        ora mtmp
        sta mtmp
        lda gbuf,x
        eor #$ff
        and mtmp
        sta obuf,x
        dex
        bne -
        ldy crow                ; the upper cells: glyph rows 0-3
        ldx #0
        jsr .cells
        ldy crow                ; the lower: 4-7
        iny
        ldx #4
        jsr .cells
        inc ccol
        inc ccol
        inc cidx
        jmp .letter

; two cells side by side at row Y, column ccol: glyph rows X to X + 3, two
; lines each; the left cell the glyph's left half, the right its right
.cells  stx grow
        ldx ccol
        lda bitrow_lo,y
        clc
        adc colx8_lo,x
        sta .o1 + 1
        sta .o2 + 1
        lda bitrow_hi,y
        adc colx8_hi,x
        sta .o1 + 2
        sta .o2 + 2
        lda .o1 + 1             ; the right cell: 8 bytes on
        clc
        adc #8
        sta .o3 + 1
        sta .o4 + 1
        lda .o1 + 2
        adc #0
        sta .o3 + 2
        sta .o4 + 2
        ldy #0
.line   ldx grow
        lda gbuf + 1,x          ; the left half: the high nibbles
        lsr
        lsr
        lsr
        lsr
        sta mtmp2
        lda obuf + 1,x
        lsr
        lsr
        lsr
        lsr
        tax
        lda black01,x
        ldx mtmp2
        ora white11,x
.o1     sta $ffff,y
        iny
.o2     sta $ffff,y
        ldx grow                ; the right half: the low nibbles, 8 bytes on
        lda gbuf + 1,x
        and #15
        sta mtmp2
        lda obuf + 1,x
        and #15
        tax
        lda black01,x
        ldx mtmp2
        ora white11,x
        dey
.o3     sta $ffff,y
        iny
.o4     sta $ffff,y
        iny
        inc grow
        cpy #8
        bne .line
        rts


!if HAVE_VOX = 0 {              ; (the flyover's code: at the end, with its world, when its world is in)
vox_init = bars_init            ; (no flyover: never in the order)
vox_frame = nothing
}

crow    !byte 0
ccol    !byte 0
cidx    !byte 0
grow    !byte 0
vy      !byte 0
shadey  !byte 0
gbuf    !fill 10, 0
obuf    !fill 10, 0
white11 !for n, 0, 15 { !byte ((n >> 3) & 1) * $c0 | ((n >> 2) & 1) * $30 | ((n >> 1) & 1) * $0c | (n & 1) * $03 }
black01 !for n, 0, 15 { !byte ((n >> 3) & 1) * $40 | ((n >> 2) & 1) * $10 | ((n >> 1) & 1) * $04 | (n & 1) * $01 }
bitrow_lo !for r, 0, PIX_ROWS - 1 { !byte <(BITMAP + r * 320) }
bitrow_hi !for r, 0, PIX_ROWS - 1 { !byte >(BITMAP + r * 320) }
colx8_lo !for c, 0, 39 { !byte <(c * 8) }
colx8_hi !for c, 0, 39 { !byte >(c * 8) }
name_z  !scr "zoner3d", $ff
memes   !word m0a, m0b, m1a, m1b, m2a, m2b, m3a, m3b, m4a, m4b
m0a     !scr "one does not simply", $ff
m0b     !scr "leave demo mode", $ff
m1a     !scr "much sid", $ff
m1b     !scr "very demo. wow", $ff
m2a     !scr "keep calm", $ff
m2b     !scr "and poke 53280,0", $ff
m3a     !scr "i can has", $ff
m3b     !scr "moar rasters?", $ff
m4a     !scr "not sure if 6581", $ff
m4b     !scr "or 8580", $ff
}
} else {
cph_init = bars_init            ; (no room for the pictures: never in the order)
zoner_init = bars_init
cph_frame = nothing
zoner_frame = nothing
vox_init = bars_init
vox_frame = nothing
}

; ── interrupts ───────────────────────────────────────────────────────────

; the top of the frame: count it, step the notes, the VUs and the colours
irq_top pha
        txa
        pha
        tya
        pha
        inc frame
        bne +
        inc frame + 1
+       dec beatwait            ; the beat: the border flashes, brighter on the bar's first
        bne .nobeat
        lda #BEAT_PERIOD
        sta beatwait
        inc beats
        lda beats
        and #31                 ; a phrase (8 bars of 4) ends: cut to the next part
        bne .nocut
        dec partlen             ; (unless the part asked for more than one phrase)
        bne .nocut
        ldx orderi              ; the next part in this tune's order (build.js order)
        inx
        lda order,x
        bpl +
        ldx #0                  ; (the end: round again)
        lda order
+       stx orderi
        sta part
        lda #1
        sta newpart
.nocut  lda beats
        and #3
        beq .bar1
        lda #3
        !byte $2c               ; (BIT abs: skips the next LDA)
.bar1   lda #5
        and flashmask           ; (0: no flashes, the BASIC screen's border stays put)
        sta flash
.nobeat jsr step_notes
        lda part
        bne +
        jsr step_vu             ; (part 0: the VUs and the bars)
        jsr make_bars
+       inc barpos
        inc tick                ; (a frame for the main loop; more than one: it fell behind)
        ldx flash               ; the border: a flash fading, else the part's own colour
        beq +
        lda flashramp,x
        dec flash
        jmp ++
+       lda border
++      sta $d020
        lda d011v               ; the screen's mode: text, blank or bitmap (the parts set d011v)
        sta $d011
!if HAVE_PIX {
        lda pixon
        beq +
        ; a picture: multicolour bitmap mode down to the scroller (irq_pix
        ; changes the background each line, then back to text for the scroller)
        lda #PIX_D018
        sta $d018
        lda #$d8                ; multicolour, 40 columns
        sta $d016
        lda pixline
        sta $d012
        lda pixvec              ; (irq_pix, or irq_split: the background only where it changes)
        sta $fffe
        lda pixvec + 1
        sta $ffff
        lda #0
        sta splitk
        jmp ++
+
}
        lda #LINE_BARS
        sta $d012
        lda #<irq_bars
        sta $fffe
        lda #>irq_bars
        sta $ffff
++      lsr $d019
        pla
        tay
        pla
        tax
        pla
nmi_rti rti

; raster bars behind the middle of the screen: a colour per line, the
; background changed as each line begins
irq_bars pha
        txa
        pha
        tya
        pha
        lda barson              ; the parts with raster colours (bars, the unicorns' sky)
        beq .nobars
        cmp #2                  ; (2: the big scroller's tech-tech, below)
        beq .wobble
        ; each line's colour by the line itself, not by counting lines: an NMI
        ; (a multispeed tune's play) that holds the loop up for a while only
        ; leaves those lines in the colour before, the bars stay where they are
        ; The next line's colour is loaded before the wait, so the store comes
        ; a few cycles into the new line: before the VIC's 40-character fetch
        ; on a bad line stops the CPU (cycle 12), and before the screen's
        ; left edge (cycle 16) shows the change: clean edges without a stable
        ; raster.
--      lda $d012               ; A: this line
        tay
        ldx coltab - LINE_BARS + 1,y ; X: the next line's colour
-       cmp $d012               ; wait for the next line
        beq -
        stx $d021
        cpy #LINE_BARS + BAR_LINES - 2
        bcc --
        ldy $d012               ; black again from the next line's start, not
-       cpy $d012               ; partway along the last (that drew a black
        beq -                   ; line under the stampede's sunset)
        lda #0
        sta $d021
        jmp .nobars
        ; the tech-tech: the same loop, coltab holding each line's fine
        ; horizontal scroll ($d016) instead of a colour: the big letters
        ; ripple sideways, a line at a time
.wobble
--      lda $d012
        tay
        ldx coltab - LINE_BARS + 1,y
-       cmp $d012
        beq -
        stx $d016
        cpy #LINE_BARS + BAR_LINES - 2
        bcc --
        ldy $d012
-       cpy $d012
        beq -
        lda #$c8                ; (back to no scroll, 40 columns)
        sta $d016
.nobars lda #LINE_SCROLL
        sta $d012
        lda #<irq_scroll
        sta $fffe
        lda #>irq_scroll
        sta $ffff
        lsr $d019
        pla
        tay
        pla
        tax
        pla
        rti

; the scroller's row: its fine scroll, then on to play
irq_scroll pha
        lda xscroll
        ora #$c0                ; 38 columns (the edges hide the letters coming and going)
        sta $d016
        lda #LINE_PLAY
        sta $d012
        lda #<irq_play
        sta $fffe
        lda #>irq_play
        sta $ffff
        lsr $d019
        pla
        rti

; below the screen: the scroll back to rest, the scroller moved, and play
irq_play pha
        txa
        pha
        tya
        pha
        lda #$c8
        sta $d016
        jsr scroll
!if MULTI = 0 {
        jsr PLAY
        lda #$35
        sta $01
}
        lda #20
        sta $d012
        lda #<irq_top
        sta $fffe
        lda #>irq_top
        sta $ffff
        lsr $d019
        pla
        tay
        pla
        tax
        pla
        rti

!if HAVE_PIX {
; a picture's lines: the background ($D021, colour 00 of the multicolour
; bitmap) a new colour each line from pixtab (the sky's gradient, the
; copper bars behind Zoner3d), as irq_bars does: the next line's colour
; loaded before the wait, stored just after the line begins. Then, at the
; scroller's row, back to text (an NMI holding the loop up leaves its lines
; in the colour before: the picture stays where it is)
irq_pix pha
        txa
        pha
        tya
        pha
--      lda $d012               ; A: this line
        tay
        ldx pixtab - 50,y       ; X: the next line's colour (pixtab[0]: line 51)
-       cmp $d012
        beq -
        stx $d021
        cpy #PIX_LAST - 2
        bcc --
        ; the picture's last line: an invalid mode (bitmap and extended
        ; colour together show black), so the text's pointers and scroll can
        ; change unseen; then text from the scroller's row, one store on time
        ldy $d012
-       cpy $d012
        beq -
        lda #$7b
        sta $d011
        lda #TEXT_D018
        sta $d018
        lda xscroll             ; (irq_scroll's work: the scroller's fine scroll)
        ora #$c0
        sta $d016
        lda #0
        sta $d021
        lda #$1b
        ldy $d012
-       cpy $d012
        beq -
        sta $d011
        lda #LINE_PLAY
        sta $d012
        lda #<irq_play
        sta $fffe
        lda #>irq_play
        sta $ffff
        lsr $d019
        pla
        tay
        pla
        tax
        pla
        rti

; the background only where it changes (the flyover: a dozen changes, not a
; wait on each of 184 lines): splitline lists the lines before each change
; (0: the end), splitcol the colours; close ones are waited for here, the
; rest get an interrupt of their own; after the last, irq_pix for the
; picture's last lines (back to text)
irq_split
        pha
        txa
        pha
        tya
        pha
        ldy splitk
.sp     ldx splitline,y
        lda splitcol,y
-       cpx $d012               ; (on the line after it)
        bcs -
        sta $d021
        iny
        ldx splitline,y
        beq .spend
        txa
        sec
        sbc $d012
        cmp #3                  ; two lines away or less (or past): here
        bcc .sp
        cmp #$80
        bcs .sp
        stx $d012
        sty splitk
        jmp .spout
.spend  lda #PIX_LAST - 3
        sta $d012
        lda #<irq_pix
        sta $fffe
        lda #>irq_pix
        sta $ffff
.spout  lsr $d019
        pla
        tay
        pla
        tax
        pla
        rti
splitk  !byte 0
splitline !fill 48, 0
splitcol !fill 48, 0
pixvec  !word irq_pix
}

; the tune's timer (CIA-timed and multispeed tunes)
nmi
!if MULTI {
        pha
        txa
        pha
        tya
        pha
        lda $01
        pha
        lda #$35
        sta $01
        lda $dd0d               ; acknowledge
        lda $d021               ; the lines play takes show black, not a stretched bar
        pha
        lda #0
        sta $d021
        jsr PLAY
        lda #$35
        sta $01
        pla
        sta $d021
        pla
        sta $01
        pla
        tay
        pla
        tax
        pla
}
        rti

; ── the parts ────────────────────────────────────────────────────────────

; the note events: on each, kick the VU of every voice that started a note.
; notewait counts the frames down to the next event (0: this frame)
step_notes
        lda notewait
        beq +
        dec notewait
        beq +
        rts
+       ldy #0
        lda (notep),y
        beq .end                ; the end of the table: stop
        and #7
        sta tmp
        ldx #0
-       lsr tmp
        bcc +
        lda #VU_ROWS
        sta vu,x
+       inx
        cpx #3
        bne -
        inc notep
        bne +
        inc notep + 1
+       lda (notep),y
        lsr
        lsr
        lsr
        sta notewait
        beq step_notes          ; (a second event in this frame)
.end    rts

; the VU columns: each falls a row every other frame, and is drawn as
; solid blocks from the bottom up (a row lights when the height reaches it)
step_vu lda frame
        and #1
        bne .draw
        ldx #2
-       lda vu,x
        beq +
        dec vu,x
+       dex
        bpl -
.draw   ldx #0                  ; x: the row from the top
.row    lda vurow_lo,x
        sta ptr
        lda vurow_hi,x
        sta ptr + 1
        txa                     ; tmp = VU_ROWS - row: lit when vu >= tmp
        eor #$ff
        sec
        adc #VU_ROWS
        sta tmp
        !for v, 0, 2 {
        lda #$20
        ldy vu + v
        cpy tmp
        bcc +
        lda #$a0                ; a solid block (reversed space)
+       ldy #VU_COL + v * 3
        sta (ptr),y
        iny
        sta (ptr),y
        }
        inx
        cpx #VU_ROWS
        bne .row
        rts

; copper bars: BARS bars of BAR_H lines, each a gradient of its own colour,
; swinging on sine waves out of phase; drawn into coltab (a colour per
; line) back to front, so the later ones pass in front of the earlier
BARS  = 5
BAR_H = 15
make_bars
        lda #0
        ldx #BAR_LINES - 1
-       sta coltab,x
        dex
        bpl -
        lda #BARS - 1
        sta tmp
.bar    lda tmp                 ; this bar's phase: barpos * 2 + bar * 22
        asl
        sta tmp2
        asl
        asl
        asl
        clc
        adc tmp2                ; bar * 18
        adc tmp2                ; bar * 20
        adc tmp2                ; bar * 22
        sta tmp2
        lda barpos
        asl
        clc
        adc tmp2
        tax
        lda sine,x              ; the top line of the bar: sine * 5/16, 0..79
        lsr
        lsr
        sta ptr                 ; (ptr: scratch until it is set below)
        lsr
        lsr
        adc ptr
        tax
        lda tmp                 ; the gradient of bar n starts at n * 16
        asl
        asl
        asl
        asl
        tay
        lda #BAR_H
        sta ptr
-       lda bargrad,y
        sta coltab,x
        inx
        iny
        dec ptr
        bne -
        dec tmp
        bpl .bar
        rts

; the scroller: a pixel a frame; at the end of a letter, the row moves left
; a character and the next letter comes in on the right
scroll  dec xscroll
        bpl .done
        lda #7
        sta xscroll
        ldx #0
-       lda SCREEN + ROW_SCROLL * 40 + 1,x
        sta SCREEN + ROW_SCROLL * 40,x
        inx
        cpx #39
        bne -
        ldy #0
        lda (textp),y
        cmp #$ff
        bne +
        lda #<scrolltext
        sta textp
        lda #>scrolltext
        sta textp + 1
        lda (textp),y
+       sta SCREEN + ROW_SCROLL * 40 + 39
        inc textp
        bne .done
        inc textp + 1
.done   rts

; the title (the tune) in white and the author in light grey, centred by
; build.js; the scroller's row fades in and out at its edges; the VU
; columns' colour RAM green to yellow to red from the bottom
draw_titles
        ldx #39
-       lda title,x
        sta SCREEN + ROW_TITLE * 40,x
        lda author,x
        sta SCREEN + ROW_AUTHOR * 40,x
        lda #1
        sta $d800 + ROW_TITLE * 40,x
        lda #15
        sta $d800 + ROW_AUTHOR * 40,x
        lda scroll_colours,x
        sta $d800 + ROW_SCROLL * 40,x
        dex
        bpl -
vu_colours_ram
        ldx #VU_ROWS - 1
--      lda vurow_lo,x
        sta ptr
        lda vurow_hi,x
        clc
        adc #>($d800 - SCREEN)
        sta ptr + 1
        lda vu_colours,x
        ldy #VU_COL
-       sta (ptr),y
        iny
        cpy #VU_COL + 8
        bne -
        dex
        bpl --
        rts

; ── tables ───────────────────────────────────────────────────────────────
flashramp
        !byte 0, 11, 12, 15, 1, 1
; each bar's gradient: dark, bright, white in the middle, back to dark
coltab  !fill BAR_LINES, 0
xbuf    !fill 40, 0
midrow_lo
        !for r, 0, MID_ROWS - 1 { !byte <(SCREEN + (MID_TOP + r) * 40) }
midrow_hi
        !for r, 0, MID_ROWS - 1 { !byte >(SCREEN + (MID_TOP + r) * 40) }
; the plasma's colours by the wave sum (plasmacol) and the raster bars'
; gradients (bargrad): in palette.asm, made by build.js from the tune's own
; palette (rainbow, fire, ocean, emerald or purple haze)
scroll_colours
        !byte 11, 12, 15, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1
        !byte 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 15, 12, 11
vurow_lo
        !for r, 0, VU_ROWS - 1 { !byte <(SCREEN + (ROW_VU_TOP + r) * 40) }
vurow_hi
        !for r, 0, VU_ROWS - 1 { !byte >(SCREEN + (ROW_VU_TOP + r) * 40) }
vu_colours
        !byte 2, 2, 10, 8, 7, 7, 7, 13, 13, 5, 5, 5
        !align 255, 0
sine    !for i, 0, 255 { !byte 128 + 127 * sin(float(i) / 128 * 3.14159265) }

notes = NOTES                   ; the tune's note events (build.js noteEvents), a block of their own
        !source "bigtext.asm"
        !source "order.asm"
        !source "palette.asm"
orderi  !byte 0                 ; where the demo is in order
prow_end !byte 0                ; (the plasma's last row + 1 this frame, multispeed tunes)
missed  !byte 0                 ; times the main loop fell a frame or more behind
partlen !byte 1                 ; phrases the part has left (irq_top cuts when none)
flashmask !byte $ff             ; 0: no border flashes on the beat
border  !byte 0                 ; the border's colour between flashes
d011v   !byte $1b               ; $D011 each frame: $1b text, $0b blank, $3b bitmap
        !source "text.asm"
vox_code_at                     ; (the flyover's code from here: build.js cuts it off)
}


; ── the flyover's code, with its world ───────────────────────────────────
; Only part 15 runs it, so it goes in a run of its own (build.js: VOX_CODE,
; wherever a gap fits it), not in the demo's own run: its
; bytes are the end of this output (from vox_code_at), which build.js cuts off
; and links there; the demo's run stays small enough to share a gap with the
; C scenes (a tune between them: two gaps).
!if HAVE_VOX {
!pseudopc VOX_CODE {
!zone vox {
; Part 15: Copenhagen from the air (after the browser demo's voxel flyover):
; a landscape in the multicolour bitmap's own resolution, 160 pixels across,
; a pixel two lines high, below the sky (a real picture, the sun and the
; clouds: at infinity, it never moves as the camera flies on). The JS
; reference, step for step, with the world and the tables:
; tools/c64demo/vox.mjs.
;
; Each of the 160 columns: 17 depths from near to far, each a cell of the
; map (its material and height) projected to a row (proj); drawn up from the
; last row drawn when it shows above it, in its material's two codes
; (checkered by column and row; far away fogged to 00) into the column's
; buffer; the sky (00) above the last. Every fourth column the four buffers
; go into the bitmap, a byte a row (each row two lines).
;
; The colours never change: every cell of a row of cells has the same three
; (01 roofs, 10 grass, 11 stone: hazier far away) and each line its own
; background (00: the sky above the horizon, the sea below it, darkening
; towards the camera), all from the picture (unpack_pic).
;
; The depths run as 18 copies of one block of code (vox_block), each with
; its own numbers in its operands: x (8.8, on by its step each column), its
; map row (each picture), its projection and fog tables (once).
VOX_MW    = 256                       ; (a map row a page: x wraps by itself)
VOX_MH    = 16                        ; (a cell a whole step deep: the row, (camy + dz) / 512)
VOX_D     = 17                        ; (18: 10% slower, the far depths sample every pixel)
VOX_NEAR  = 16                          ; the nearest depths: one sample a byte, whole bytes drawn
VOX_RR    = 72                        ; (72: the sky's picture 5 cells, ny1's clouds; the scene 8 lines lower)
VOX_TOP   = PIX_ROWS * 8 - 2 * VOX_RR   ; 40: the first line drawn
VOX_MAP   = PIX_VOX
VOX_PROJ  = PIX_VOX + VOX_MW * VOX_MH
VOX_FOG   = VOX_PROJ + VOX_D * 32      ; (proj: 32 heights a depth)
VOX_DZ    = VOX_FOG + VOX_D * 16       ; 8.8: low bytes, then high (fog: 8 materials a depth, twice)
                                       ; (fog: a byte a depth and material: its codes, even | odd << 2;
                                       ; twice: the far half of a cell its variant, ridges and waves)
VOX_DX    = VOX_DZ + VOX_D * 2
VOX_LEFT  = VOX_DX + VOX_D * 2
VOX_TEXN  = 72                        ; the textures' strips (vtspan): a byte a row, 4 of them
VOX_TEX   = VOX_LEFT + VOX_D * 2
VOX_MASTX = 6                         ; (the masts' strip: a marker, vmastspan; its rows: the rigging's)
VOX_RIGT  = 160                       ; (its offset: vtexl's 7th)
VOX_RIG   = 20                        ; (the rigging: the stays reach the deck 20 pixels off; vox.mjs RIG)
VOX_MASTCELL = 1 << 5 | 28            ; (a mast's map byte: 'quay', 28 high; vox.mjs MASTCELL)
VOX_HULL  = 4                         ; (the hulls' strip, under a mast's deck)
VOX_TEXC  = 8                         ; the strips: Nyhavn's fronts (yellow, red, white, blue; each
                                        ; topped by its roof), the ships' hulls (a white rail on black),
                                        ; the crowd under the awnings, the masts (a pixel wide), the
                                        ; white boats and cabins (portholes)
VOX_PIC   = VOX_TEX + 209                ; (the strips packed: vtexl)
vymin     = mtmp                       ; (zero page: the hot ones)
vmm       = mtmp2

; one depth: x on, its map cell, its row; drawn when above the last
!macro vox_block .span {          ; (.span: vspan, or vspanf for the far ones)
.xl     lda #0                  ; x (8.8), this column's
        clc
.dxl    adc #0                  ; + the step: the next column's
        sta .xl + 1
.xh     ldy #0                  ; (the map 256 wide: x's high byte is the cell)
        tya
.dxh    adc #0
        sta .xh + 1
.row    lda $ffff,y             ; the map's cell: material (3 bits), height (5)
        sta vmm
        and #31
        tay
.proj   lda $ffff,y             ; the row it shows at
        cmp vymin
        bcs .next
        sta vnrow
        lda vmm                 ; its two codes (by material)
        lsr
        lsr
        lsr
        lsr
        lsr
        tay
.fog0   lda $ffff,y              ; ($80 | a strip: a textured material, near: X $c0 | it, vspan's to see)
        ora vsub16              ; in this column's place in the byte: the even
        tax                     ; rows' value, and the odd rows' as the difference
        lda vpair0,x
        sta vv0
        lda vpairt,x
        sta vtog + 1
        jsr .span
.next
        !if .xl + VB_XL != .xl + 1 or .dxl + 1 != .xl + VB_DXL or .xh + 1 != .xl + VB_XH or .dxh + 1 != .xl + VB_DXH or .row + 1 != .xl + VB_ROW or .proj + 1 != .xl + VB_PROJ or .fog0 + 1 != .xl + VB_FOG0 { !error "vox_block: the operands moved" }
}
VB_XL = 1                       ; (the operands' offsets in a block: checked in vox_block)
VB_DXL = 4
VB_XH = 9
VB_DXH = 12
VB_ROW = 17
VB_PROJ = 25
VB_FOG0 = 43

vox_init
        jsr part_reset
        lda #2
        sta partlen
        lda #0
        sta pt
        sta pt + 1
        jsr pix_dark
        lda #<VOX_PIC
        ldy #>VOX_PIC
        jsr unpack_pic
        lda #$0b                ; (blank: the first picture is drawn before it shows)
        sta d011v
        ; the backgrounds' changes (pixtab: line 51 on), for irq_split
        ldx #0
        ldy #0
        lda #$ff
        sta vtmp
-       lda pixtab,x
        cmp vtmp
        beq +
        sta vtmp
        sta splitcol,y
        txa
        clc
        adc #50                 ; (the line before)
        sta splitline,y
        iny
        cpy #47
        beq ++
+       inx
        cpx #PIX_LAST - 3 - 50
        bne -
++      lda #0
        sta splitline,y
        lda frame
        sta vlast
        ; each block's constants: its step, its projection (its fog: each picture)
        ldx #0
.vinit  jsr vblock              ; mptr: block X
        lda VOX_DX,x            ; its step: a column's (near: a byte's, 4)
        sta vtmp
        lda VOX_DX + VOX_D,x
        cpx #VOX_NEAR
        bcs +
        asl vtmp
        rol
        asl vtmp
        rol
+       ldy #VB_DXH
        sta (mptr),y
        lda vtmp
        ldy #VB_DXL
        sta (mptr),y
        lda #0                  ; proj: VOX_PROJ + X * 32
        sta vtmp
        txa
        ldy #5
-       asl
        rol vtmp
        dey
        bne -
        clc
        adc #<VOX_PROJ
        ldy #VB_PROJ
        sta (mptr),y
        lda vtmp
        adc #>VOX_PROJ
        iny
        sta (mptr),y
        inx
        cpx #VOX_D
        bne .vinit
        ; the first picture whole before the screen comes on (not wiped in over
        ; the empty sea), then the picture on, the background splits with it
        jsr vox_frame
        jsr pix_on
        lda splitline
        sta pixline
        lda #<irq_split
        sta pixvec
        lda #>irq_split
        sta pixvec + 1
        rts

; mptr: block X's address (vblocks + X * the block's size, + 1 past the
; near chain's rts)
vblock  lda #<vblocks
        sta mptr
        lda #>vblocks
        sta mptr + 1
        cpx #VOX_NEAR
        bcc +
        inc mptr
        bne +
        inc mptr + 1
+       txa
        beq +
        tay
-       lda mptr
        clc
        adc #VB_SIZE
        sta mptr
        bcc ++
        inc mptr + 1
++      dey
        bne -
+       rts

vox_frame
        ; the camera: on vox_speed / 256 of a cell a frame (camy = pt * vox_speed,
        ; 8.8; the Hack tab's Tuning slider). No sway: Nyhavn's scene needs the distance fixed
        lda #0
        sta vcamx
        sta vcamx + 1
                                ; (no camy: the camera at a fixed distance, so each near depth
                                ; sees one row of the world: the textures and palettes rely on it)
        lda vox_speed           ; Nyhavn, as the photo: the camera across the canal from the row,
        sta vtmp                ; gliding along it: camx = pt * vox_speed (the map 256 wide: it wraps)
        ldx #8
-       asl vcamx               ; (shift and add: pt * vox_speed, its low 16 bits)
        rol vcamx + 1
        asl vtmp
        bcc +
        lda vcamx
        clc
        adc pt
        sta vcamx
        lda vcamx + 1
        adc pt + 1
        sta vcamx + 1
+       dex
        bne -
        ; each block: its map row (camy + its distance), x at the left edge
        ldx #0
.vdepth jsr vblock
        lda VOX_DZ,x            ; (camy 0: the distance alone)
        sta vfrac               ; (its half: bit 7, the variant)
        lda VOX_DZ + VOX_D,x
        lsr                     ; (a row two of camy's steps deep: the half it's in, the variant)
        ror vfrac
        and #VOX_MH - 1         ; row * 256: a row a page
        clc
        adc #>VOX_MAP
        ldy #VB_ROW + 1
        sta (mptr),y
        lda #<VOX_MAP
        dey
        sta (mptr),y
        lda vcamx               ; x at the left edge (near: the first byte's middle, + 2 columns)
        sec
        sbc VOX_LEFT,x
        sta vtmp
        lda vcamx + 1
        sbc VOX_LEFT + VOX_D,x
        cpx #VOX_NEAR
        bcs +
        pha
        lda VOX_DX,x
        asl
        sta vtmp2
        lda VOX_DX + VOX_D,x
        rol
        sta vtmp3
        lda vtmp
        clc
        adc vtmp2
        sta vtmp
        pla
        adc vtmp3
+       ldy #VB_XH
        sta (mptr),y
        lda vtmp
        ldy #VB_XL
        sta (mptr),y
        lda #0                  ; its fog: VOX_FOG + X * 8 (the far half of a cell: + VOX_D * 8)
        sta vtmp3
        txa
        asl
        asl
        asl
        rol vtmp3
        clc
        adc #<VOX_FOG
        sta vtmp2
        lda vtmp3
        adc #>VOX_FOG
        sta vtmp3
        lda vfrac
        bpl +
        lda vtmp2
        clc
        adc #<(VOX_D * 8)
        sta vtmp2
        lda vtmp3
        adc #>(VOX_D * 8)
        sta vtmp3
+       lda vtmp2
        ldy #VB_FOG0
        sta (mptr),y
        lda vtmp3
        iny
        sta (mptr),y
        inx
        cpx #VOX_D
        beq +
        jmp .vdepth
+       ; Nyhavn's masts on the screen (depth 2 sees the ships' row: a sample a byte, the
        ; byte's middle): their pixels (the byte's pixel 1), for the rigging (vrig)
        ; (depth 2's block holds them, set up above: its map row's page, x at the left edge
        ; (the first byte's middle), the step a byte)
VB2 = vblocks + 2 * VB_SIZE
        lda VB2 + VB_ROW + 1
        sta vmrow + 2
        lda VB2 + VB_XL
        sta vtmp
        lda VB2 + VB_XH
        sta vtmp2
        lda VB2 + VB_DXL
        sta vtmp3
        lda VB2 + VB_DXH
        sta vmstep
        lda #0
        sta vmn
        sta vbc
-       ldx vtmp2               ; the sample: the map's byte at x
vmrow   lda VOX_MAP,x
        cmp #VOX_MASTCELL
        bne +
        lda vbc                 ; a mast: its pixel, bc * 4 + 1
        asl
        asl
        ora #1
        ldx vmn
        sta vmx,x
        inc vmn
+       lda vtmp
        clc
        adc vtmp3
        sta vtmp
        lda vtmp2
        adc vmstep
        sta vtmp2
        inc vbc
        lda vbc
        cmp #40
        bne -
        ; the byte columns
        lda #0
        sta vbc
.vbcol  lda #VOX_RR             ; the near depths: once, whole bytes (vbyte)
        sta vymin
        lda #64
        sta vsub16
        jsr vnear
        lda vymin
        sta vynear
        ldx #0                  ; then each column: the far depths, the sky
.vsub   stx vsubn
        lda vynear
        sta vymin
        txa
        asl
        asl
        asl
        asl
        sta vsub16
        cpx #0                  ; the first column stores, the others or into it
        bne +
        lda #<vspan
        ldy #>vspan
        bne ++
+       lda #<vspano
        ldy #>vspano
++      sta vspanf + 1
        sty vspanf + 2
        jsr vfar
        lda vsubn               ; the sky above (00): the first column's (the others: 0, ored)
        bne +
        ldy vymin
        beq +
        lda #0
-       dey
        sta vbyte,y
        bne -
+       ldx vsubn
        inx
        cpx #4
        bne .vsub
        jsr vrig                ; (the rigging near a mast: over what's behind)
        jsr vmastor             ; (a mast in this byte: its pixel over what's behind)
        jsr vcomb
        inc vbc
        lda vbc
        cmp #40
        beq vox_done
        jmp .vbcol
vox_done                        ; (a picture drawn: tools/c64demo/verify.mjs stops here)
        ; time goes on by the frames the drawing took
        lda frame
        sec
        sbc vlast
        clc
        adc pt
        sta pt
        bcc +
        inc pt + 1
+       lda frame
        sta vlast
        rts

; the depths' blocks: the near ones (vnear), then the far (vfar)
vblocks
vnear   !for d, 1, VOX_NEAR { +vox_block vspan }
        rts
vfar    !for d, 1, VOX_D - VOX_NEAR { +vox_block vspanf }
        rts
VB_SIZE = (vfar - 1 - vnear) / VOX_NEAR

; the far depths' spans: the first column's stored (vspan), the other three's
; ored in (vspano), their codes in their own bits; two rows a turn
vspanf  jmp vspan
vspano  ldy vymin
        dey
        tya
        lsr                     ; (an odd row: the other first; the column's parity is in vpair0)
        lda vv0
        bcc +
        eor vtog + 1
+       sta vva                 ; this row's
        eor vtog + 1
        sta vvb                 ; and the one above's
-       lda vbyte,y
        ora vva
        sta vbyte,y
        cpy vnrow
        beq +
        dey
        lda vbyte,y
        ora vvb
        sta vbyte,y
        cpy vnrow
        beq +
        dey
        jmp -
+       lda vnrow
        sta vymin
        rts

; rows vnrow .. vymin - 1 of the column in vbyte: vv0 and the other (vv0 eor
; the operand of vtog), checkered by row and column
vspan   cpx #$c0                ; (X $c0 | a strip: the near depths' textured walls; the pair
        bcs vtspan              ; read for it, past vpair0's, unused: a test here, not in each block)
        ldy vymin
        lda vymin               ; (X: the rows to fill, counted down: a row 14 cycles, not 18)
        sec
        sbc vnrow
        tax
        dey
        tya
        lsr                     ; (an odd row: the other first; the column's parity is in vpair0)
        lda vv0
        bcc vspan_a
        eor vtog + 1            ; (the toggle: vtog's operand, the block's)
vspan_a sta vbyte,y
        dey
vtog    eor #0                  ; (the toggle in the loop: an immediate, 2 cycles)
        dex
        bne vspan_a
+       lda vnrow
        sta vymin
        rts

; a textured span (the near depths' walls, roofs, copper, stone): rows vnrow ..
; vymin - 1 of vbyte from strip A & 7, its row 0 at the span's top (vnrow): the
; source entered at strip - vnrow, so Y indexes both. A row 4 + 5 + 2 + 2 + 3 cycles
vtspan  txa
        and #15                 ; (Nyhavn: 9 strips, the fronts' four, hulls, crowd, masts, boats, ripples)
        cmp #VOX_MASTX
        beq vmastspan
vtspan_t
        tax
        lda vtexl,x
        sec
        sbc vnrow
        sta vtsrc + 1
        lda vtexh,x
        sbc #0
        sta vtsrc + 2
        lda vymin               ; X: the rows, counted down
        sec
        sbc vnrow
        tax
        ldy vymin
        dey
vtsrc   lda $ffff,y
        sta vbyte,y
        dey
        dex
        bne vtsrc
        lda vnrow
        sta vymin
        rts
; the strips packed, each as long as its longest span (vox.mjs's TEXLEN: 32 28 24 32 20 24 21 20 8;
; it checks no span is longer; verify.mjs compares the pictures)
; Nyhavn's masts (strip VOX_MASTX: a marker, no rows of its own): see-through above the
; deck, so the houses behind are drawn there, and the mast's pixel is ored into the byte
; once it is done (vmastor, before vcomb); below the deck, the hull (the hulls' strip).
; The deck: depth 2's height 1 (the masts are on the ships' row, which only depth 2 sees)
vmastspan
        lda VOX_PROJ + 2 * 32 + 1
        sta vmast               ; (the mast down to here: the byte's rows 0 .. vmast - 1)
        cmp vymin
        bcs +                   ; (the deck hidden: nothing to draw)
        sta vnrow
        lda #VOX_HULL
        bne vtspan_t
+       rts
vmastor ldy vmast               ; pixel 1 (01) down to the deck; a yard over pixels 0-2, rows 9-10
        beq ++
-       dey
        lda vbyte,y
        and #$cf
        ora #$10
        sta vbyte,y
        tya
        bne -
        ldy #10                 ; (the yard)
-       lda vbyte,y
        and #$03
        ora #$54
        sta vbyte,y
        dey
        cpy #8
        bne -
        lda #0
        sta vmast
++      rts
vmast   !byte 0
; the rigging: each of this byte's pixels, VOX_RIG or fewer from a mast's: the rows
; from the stay's at d - 1 to its at d (the masts' strip holds them: 0 at the top, the
; deck at VOX_RIG), ored in as 01
vrig    ldx vmn
        beq .vrr
        dex
.vrm    lda vbc                 ; (this mast out of reach of the whole byte: skip it; |bc * 4 - mast|,
        asl                     ; its pixels at most 3 nearer)
        asl
        sec
        sbc vmx,x
        bcs +
        eor #$ff
        adc #1
+       cmp #VOX_RIG + 4
        bcs .vrk
        lda #3
        sta vrsub
.vrs    lda vbc
        asl
        asl
        ora vrsub
        sec
        sbc vmx,x
        bcs +                   ; (|px - mast|)
        eor #$ff
        adc #1
+       beq .vrn
        cmp #VOX_RIG + 1
        bcs .vrn
        tay
        lda VOX_TEX + VOX_RIGT,y
        sta vrend
        lda VOX_TEX + VOX_RIGT - 1,y
        tay
        cpy vrend
        bcs .vrn
        stx vrx
        ldx vrsub
-       lda vbyte,y
        and vrmask,x
        ora vrval,x
        sta vbyte,y
        iny
        cpy vrend
        bcc -
        ldx vrx
.vrn    dec vrsub
        bpl .vrs
.vrk    dex
        bpl .vrm
.vrr    rts
vrmask  !byte $3f, $cf, $f3, $fc
vrval   !byte $40, $10, $04, $01
vrsub   = vfrac                 ; (free once the depths are set up)
vrend   !byte 0
vrx     !byte 0
vmn     !byte 0
vmstep  !byte 0
vmx     = xbuf                  ; (the masts' pixels: the plasma's row buffer, idle in the flyover)
vtexl   !byte <(VOX_TEX + 0), <(VOX_TEX + 32), <(VOX_TEX + 60), <(VOX_TEX + 84), <(VOX_TEX + 116), <(VOX_TEX + 136), <(VOX_TEX + 160), <(VOX_TEX + 181), <(VOX_TEX + 201)
vtexh   !byte >(VOX_TEX + 0), >(VOX_TEX + 32), >(VOX_TEX + 60), >(VOX_TEX + 84), >(VOX_TEX + 116), >(VOX_TEX + 136), >(VOX_TEX + 160), >(VOX_TEX + 181), >(VOX_TEX + 201)

; a byte column's 72 rows (vbc): the four buffers' codes together, each row
; two lines; down the column a cell (8 lines, 4 rows) at a time
vcomb   lda vbc                 ; columns 0-31: unrolled, absolute,x (X: the column * 8):
        cmp #32                 ; a row 14 cycles (the pointer loop's: 24)
        bcc +
        jmp .vslow
+       asl
        asl
        asl
        tax
        !for r, 0, VOX_RR - 1 {
        lda vbyte + r
        sta BITMAP + (VOX_TOP / 8 + (r >> 2)) * 320 + (r & 3) * 2,x
        sta BITMAP + (VOX_TOP / 8 + (r >> 2)) * 320 + (r & 3) * 2 + 1,x
        }
        rts
.vslow  asl                     ; columns 32-39 (past a page: X can't reach): the pointer
        asl                     ; the first cell: the bitmap + VOX_TOP / 8 rows + the column
        asl
        sta mptr
        lda #0
        rol                     ; (columns 32-39: past the first page)
        sta mptr + 1
        lda mptr
        clc
        adc #<(BITMAP + VOX_TOP / 8 * 320)
        sta mptr
        lda mptr + 1
        adc #>(BITMAP + VOX_TOP / 8 * 320)
        sta mptr + 1
        ; vbyte to the bitmap, each row to its 2 lines: unrolled (a row: 20 cycles,
        ; not 32), a cell (4 rows) at a time, the pointer 320 on between them
        ; (two cells a turn, unrolled: small enough for the tunes with little room)
        ldx #0
.vcp    !for c, 0, 1 {
        ldy #0
        !for j, 0, 3 {
        lda vbyte + c * 4 + j,x
        sta (mptr),y
        iny
        sta (mptr),y
        !if j < 3 { iny }
        }
        lda mptr
        clc
        adc #<320
        sta mptr
        lda mptr + 1
        adc #>320
        sta mptr + 1
        }
        txa
        clc
        adc #8
        tax
        cpx #VOX_RR
        bcc .vcp
        rts
!if VOX_RR % 8 != 0 { !error "vcomb: the rows two cells at a time" }

; for each column in the byte (0-3) and pair of codes (even | odd << 2): the
; even rows' value in place, and its difference from the odd rows'
; (and, after them, the whole byte's: the columns alternate)
vpair0  !for s, 0, 3 { !for p, 0, 15 { !byte ((p & 3) * (1 - (s & 1)) + (p >> 2) * (s & 1)) << (6 - 2 * s) } }   ; (odd columns: their even rows take the odd code)
        !for p, 0, 15 { !byte ((p & 3) << 6) | ((p >> 2) << 4) | ((p & 3) << 2) | (p >> 2) }
vpairt  !for s, 0, 3 { !for p, 0, 15 { !byte ((p & 3) xor (p >> 2)) << (6 - 2 * s) } }
        !for p, 0, 15 { !byte (((p & 3) xor (p >> 2)) * $55) }
vbyte   = coltab                ; the byte column's rows (near: whole bytes; far: the columns ored):
                                ; the raster bars' table, idle in the flyover (part_reset clears it after)
!if VOX_RR > BAR_LINES { !error "vbyte: coltab too short" }
vva     !byte 0
vvb     !byte 0
vcamx   !word 0
vbc     !byte 0
vsub16  !byte 0
vnrow   !byte 0
vv0     !byte 0
vtmp    !byte 0
vtmp2   !byte 0
vtmp3   !byte 0
vynear  !byte 0
vfrac   !byte 0
vox_speed !byte 16              ; the camera's speed: 256ths of a cell a frame (a knob)
vsubn   !byte 0
vlast   !byte 0
}
}
}

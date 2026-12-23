; gen/music.s - written by the Breadbin Studio from assets/music.json.
; Edit the music in the MUSIC editor: this file is made again on every build.
        .export bbs_ins_wave, bbs_ins_ad, bbs_ins_sr, bbs_ins_pw, bbs_ins_pwm
        .export bbs_ins_vib, bbs_ins_arp, bbs_ins_slide, bbs_ins_flags
        .export bbs_pat_lo, bbs_pat_hi, bbs_song_lo, bbs_song_hi, bbs_song_count
        .segment "RODATA"
bbs_ins_wave:
        .byte $20, $40, $80, $10, $40, $10, $10, $20, $20, $80
bbs_ins_ad:
        .byte $06, $05, $09, $08, $06, $06, $2a, $0a, $09, $02
bbs_ins_sr:
        .byte $02, $03, $06, $54, $65, $00, $84, $46, $63, $02
bbs_ins_pw:
        .byte $08, $04, $08, $08, $04, $08, $08, $08, $08, $08
bbs_ins_pwm:
        .byte $00, $00, $00, $00, $03, $00, $00, $00, $00, $00
bbs_ins_vib:
        .byte $00, $00, $00, $06, $00, $00, $05, $07, $03, $00
bbs_ins_arp:
        .byte $00, $00, $00, $00, $47, $00, $00, $00, $00, $00
bbs_ins_slide:
        .byte $00, $e4, $00, $00, $00, $d8, $18, $e0, $00, $00
bbs_ins_flags:
        .byte $00, $00, $00, $00, $00, $01, $00, $00, $00, $00
bbs_pat_lo:
        .lobytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21, pat22, pat23, pat24, pat25, pat26, pat27, pat28, pat29, pat30, pat31, pat32
bbs_pat_hi:
        .hibytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21, pat22, pat23, pat24, pat25, pat26, pat27, pat28, pat29, pat30, pat31, pat32
bbs_song_count:
        .byte 3
bbs_song_lo:
        .lobytes song0, song1, song2
bbs_song_hi:
        .hibytes song0, song1, song2
pat0:   ; step 1
        .byte $01, $04, $60, $1c, $80, $ff, $80
pat1:   ; step 2
        .byte $01, $04, $60, $1a, $80, $ff, $80
pat2:   ; step 3
        .byte $01, $04, $60, $18, $80, $ff, $80
pat3:   ; step 4
        .byte $01, $04, $60, $17, $80, $ff, $80
pat4:   ; shoot
        .byte $01, $05, $61, $48, $81, $ff, $80
pat5:   ; boom
        .byte $02, $06, $62, $30, $82, $ff, $80
pat6:   ; ufo
        .byte $02, $05, $63, $43, $48, $43, $ff, $80
pat7:   ; clear
        .byte $03, $06, $64, $3c, $40, $43, $48, $ff, $80
pat8:   ; charge
        .byte $03, $06, $66, $2d, $34, $39, $40, $ff, $80
pat9:   ; beam
        .byte $02, $06, $67, $45, $3e, $39, $34, $ff, $80
pat10:   ; invasion lead 1
        .byte $0c, $20, $68, $40, $81, $43, $42, $80, $40, $80, $3b, $82, $ff, $ff, $3e, $40
        .byte $41, $81, $40, $3e, $80, $3c, $80, $3b, $82, $ff, $77, $02
pat11:   ; invasion bass 1
        .byte $0c, $20, $60, $1c, $1c, $23, $1c, $1c, $1c, $23, $1c, $23, $23, $2a, $23, $75
        .byte $05, $1d, $1d, $24, $1d, $75, $05, $23, $23, $2a, $23, $75, $05
pat12:   ; invasion drums 1
        .byte $0c, $20, $65, $24, $69, $54, $62, $3c, $69, $54, $65, $24, $69, $54, $62, $3c
        .byte $7a, $09, $3c
pat13:   ; invasion lead 2
        .byte $0c, $20, $68, $40, $81, $43, $47, $80, $45, $43, $42, $80, $40, $80, $3f, $80
        .byte $3b, $80, $3c, $80, $3e, $80, $3f, $80, $42, $80, $40, $82, $ff, $77, $02
pat14:   ; invasion bass 2
        .byte $0c, $20, $60, $1c, $1c, $23, $1c, $1c, $1c, $23, $1c, $23, $23, $2a, $23, $75
        .byte $05, $21, $21, $28, $21, $23, $23, $2a, $23, $1c, $1c, $23, $1c, $75, $05
pat15:   ; invasion lead 3
        .byte $0c, $20, $68, $47, $81, $45, $43, $80, $42, $80, $40, $82, $3b, $80, $ff, $ff
        .byte $45, $81, $43, $41, $80, $40, $80, $3e, $82, $ff, $77, $02
pat16:   ; invasion bass 3
        .byte $0c, $20, $60, $1f, $1f, $26, $1f, $26, $26, $2d, $26, $1c, $1c, $23, $1c, $75
        .byte $05, $1d, $1d, $24, $1d, $75, $05, $1f, $1f, $26, $1f, $75, $05
pat17:   ; invasion lead 4
        .byte $0c, $20, $68, $40, $80, $43, $80, $47, $80, $4c, $80, $4b, $81, $47, $45, $80
        .byte $42, $80, $43, $80, $42, $80, $3f, $80, $3b, $80, $40, $82, $ff, $77, $02
pat18:   ; invasion bass 4
        .byte $0c, $20, $60, $1c, $1c, $23, $1c, $1c, $1c, $23, $1c, $23, $23, $2a, $23, $75
        .byte $05, $24, $24, $2b, $24, $23, $23, $2a, $23, $1c, $1c, $23, $1c, $75, $05
pat19:   ; occupation lead 1
        .byte $0b, $20, $68, $3e, $81, $41, $40, $80, $3e, $80, $39, $82, $ff, $ff, $3c, $3e
        .byte $43, $81, $41, $40, $80, $3e, $80, $40, $82, $ff, $77, $02
pat20:   ; occupation bass 1
        .byte $0b, $20, $60, $26, $26, $2d, $26, $26, $26, $2d, $26, $21, $21, $28, $21, $75
        .byte $05, $1f, $1f, $26, $1f, $75, $05, $21, $21, $28, $21, $75, $05
pat21:   ; occupation drums 1
        .byte $0b, $20, $65, $24, $69, $54, $62, $3c, $69, $54, $65, $24, $69, $54, $62, $3c
        .byte $7a, $09, $3c
pat22:   ; occupation lead 2
        .byte $0b, $20, $68, $3e, $81, $41, $45, $80, $43, $41, $40, $80, $3e, $80, $3c, $80
        .byte $39, $80, $3b, $80, $3c, $80, $3e, $80, $40, $80, $3e, $82, $ff, $77, $02
pat23:   ; occupation bass 2
        .byte $0b, $20, $60, $26, $26, $2d, $26, $26, $26, $2d, $26, $24, $24, $2b, $24, $21
        .byte $21, $28, $21, $1f, $1f, $26, $1f, $21, $21, $28, $21, $26, $26, $2d, $26, $75
        .byte $05
pat24:   ; occupation lead 3
        .byte $0b, $20, $68, $45, $81, $43, $41, $80, $40, $80, $3e, $82, $39, $80, $ff, $ff
        .byte $47, $81, $45, $43, $80, $41, $80, $40, $82, $ff, $77, $02
pat25:   ; occupation bass 3
        .byte $0b, $20, $60, $1d, $1d, $24, $1d, $1d, $1d, $24, $1d, $26, $26, $2d, $26, $75
        .byte $05, $1f, $1f, $26, $1f, $75, $05, $1c, $1c, $23, $1c, $75, $05
pat26:   ; occupation lead 4
        .byte $0b, $20, $68, $3e, $80, $41, $80, $45, $80, $4a, $80, $48, $81, $45, $43, $80
        .byte $40, $80, $41, $80, $40, $80, $3e, $80, $3c, $80, $3e, $82, $ff, $77, $02
pat27:   ; occupation bass 4
        .byte $0b, $20, $60, $26, $26, $2d, $26, $26, $26, $2d, $26, $24, $24, $2b, $24, $75
        .byte $05, $1f, $1f, $26, $1f, $21, $21, $28, $21, $26, $26, $2d, $26, $75, $05
pat28:   ; mothership lead 1
        .byte $09, $20, $68, $39, $80, $3c, $39, $40, $80, $3f, $40, $41, $80, $40, $3e, $3c
        .byte $80, $3b, $80, $39, $80, $3c, $39, $40, $80, $43, $80, $41, $80, $40, $80, $3f
        .byte $80, $ff, $ff
pat29:   ; mothership bass 1
        .byte $09, $20, $60, $21, $21, $2d, $21, $21, $21, $2d, $21, $1d, $1d, $29, $1d, $1c
        .byte $1c, $28, $1c, $21, $21, $2d, $21, $75, $05, $1d, $1d, $29, $1d, $1c, $1c, $28
        .byte $1c
pat30:   ; mothership drums 1
        .byte $09, $20, $65, $24, $69, $54, $62, $3c, $65, $24, $24, $69, $54, $62, $3c, $69
        .byte $54, $65, $24, $69, $54, $62, $3c, $65, $24, $24, $69, $54, $62, $3c, $76, $10
        .byte $3c
pat31:   ; mothership lead 2
        .byte $09, $20, $68, $45, $80, $44, $45, $48, $80, $45, $80, $41, $80, $40, $3e, $40
        .byte $80, $3b, $80, $3c, $80, $3e, $80, $3f, $80, $40, $80, $39, $82, $ff, $77, $02
pat32:   ; mothership bass 2
        .byte $09, $20, $60, $21, $21, $2d, $21, $21, $21, $2d, $21, $26, $26, $32, $26, $1c
        .byte $1c, $28, $1c, $1d, $1d, $29, $1d, $1c, $1c, $28, $1c, $21, $21, $2d, $21, $75
        .byte $05
song0:  ; invasion
        .byte $04, $00, $0a, $0b, $0c, $0d, $0e, $0c, $0f, $10, $0c, $11, $12, $0c
song1:  ; occupation
        .byte $04, $00, $13, $14, $15, $16, $17, $15, $18, $19, $15, $1a, $1b, $15
song2:  ; mothership
        .byte $02, $00, $1c, $1d, $1e, $1f, $20, $1e

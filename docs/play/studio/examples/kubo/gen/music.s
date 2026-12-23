; gen/music.s - written by the Breadbin Studio from assets/music.json.
; Edit the music in the MUSIC editor: this file is made again on every build.
        .export bbs_ins_wave, bbs_ins_ad, bbs_ins_sr, bbs_ins_pw, bbs_ins_pwm
        .export bbs_ins_vib, bbs_ins_arp, bbs_ins_slide, bbs_ins_flags
        .export bbs_pat_lo, bbs_pat_hi, bbs_song_lo, bbs_song_hi, bbs_song_count
        .segment "RODATA"
bbs_ins_wave:
        .byte $10, $40, $10, $40, $80, $20, $10, $80
bbs_ins_ad:
        .byte $07, $06, $06, $06, $08, $0a, $07, $03
bbs_ins_sr:
        .byte $23, $22, $03, $55, $05, $04, $00, $02
bbs_ins_pw:
        .byte $08, $05, $08, $04, $08, $08, $08, $08
bbs_ins_pwm:
        .byte $00, $00, $00, $03, $00, $00, $00, $00
bbs_ins_vib:
        .byte $02, $00, $00, $00, $00, $00, $00, $00
bbs_ins_arp:
        .byte $00, $00, $00, $47, $00, $00, $00, $00
bbs_ins_slide:
        .byte $00, $00, $1c, $00, $00, $e6, $d8, $00
bbs_ins_flags:
        .byte $00, $00, $00, $00, $00, $00, $01, $00
bbs_pat_lo:
        .lobytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21, pat22, pat23, pat24, pat25, pat26
bbs_pat_hi:
        .hibytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21, pat22, pat23, pat24, pat25, pat26
bbs_song_count:
        .byte 4
bbs_song_lo:
        .lobytes song0, song1, song2, song3
bbs_song_hi:
        .hibytes song0, song1, song2, song3
pat0:   ; hop
        .byte $01, $04, $62, $30, $80, $ff, $80
pat1:   ; light
        .byte $01, $04, $63, $3c, $43, $ff, $80
pat2:   ; stomp
        .byte $02, $05, $64, $24, $81, $ff, $80
pat3:   ; fall
        .byte $02, $0d, $65, $3c, $89, $ff, $80
pat4:   ; clear
        .byte $03, $06, $63, $3c, $40, $43, $48, $ff, $80
pat5:   ; light 2
        .byte $01, $04, $63, $3e, $45, $ff, $80
pat6:   ; light 3
        .byte $01, $04, $63, $40, $47, $ff, $80
pat7:   ; light 4
        .byte $01, $04, $63, $43, $4a, $ff, $80
pat8:   ; twinkle lead 1
        .byte $0f, $20, $60, $40, $80, $43, $80, $48, $80, $43, $40, $41, $80, $40, $3e, $3c
        .byte $81, $ff, $3e, $80, $41, $80, $45, $80, $43, $41, $40, $80, $3e, $80, $43, $81
        .byte $ff
pat9:   ; twinkle bass 1
        .byte $0f, $20, $61, $24, $ff, $ff, $ff, $24, $ff, $ff, $ff, $1d, $ff, $ff, $ff, $24
        .byte $ff, $ff, $ff, $26, $ff, $ff, $ff, $75, $05, $1f, $ff, $ff, $ff, $75, $05
pat10:   ; twinkle lead 2
        .byte $0f, $20, $60, $40, $80, $43, $80, $48, $80, $4a, $48, $45, $80, $43, $41, $40
        .byte $81, $ff, $41, $80, $40, $3e, $40, $80, $43, $80, $3c, $82, $ff, $77, $02
pat11:   ; twinkle bass 2
        .byte $0f, $20, $61, $24, $ff, $ff, $ff, $24, $ff, $ff, $ff, $1d, $ff, $ff, $ff, $21
        .byte $ff, $ff, $ff, $26, $ff, $ff, $ff, $1f, $ff, $ff, $ff, $24, $ff, $ff, $ff, $75
        .byte $05
pat12:   ; hopscotch lead 1
        .byte $0c, $20, $60, $3c, $40, $80, $3e, $41, $80, $40, $43, $41, $80, $40, $80, $3e
        .byte $80, $ff, $ff, $3e, $41, $80, $40, $43, $80, $41, $45, $43, $80, $41, $80, $40
        .byte $80, $ff, $ff
pat13:   ; hopscotch bass 1
        .byte $0c, $20, $61, $24, $ff, $2b, $ff, $24, $ff, $2b, $ff, $26, $ff, $2d, $ff, $1f
        .byte $ff, $26, $ff, $26, $ff, $2d, $ff, $75, $05, $1f, $ff, $26, $ff, $24, $ff, $2b
        .byte $ff
pat14:   ; hopscotch drums 1
        .byte $0c, $20, $66, $24, $67, $54, $80, $54, $3c, $54, $80, $54, $66, $24, $67, $54
        .byte $80, $54, $3c, $54, $76, $0b, $3c, $3c
pat15:   ; hopscotch lead 2
        .byte $0c, $20, $60, $3c, $40, $80, $3e, $41, $80, $40, $43, $45, $80, $43, $41, $40
        .byte $80, $3e, $80, $41, $40, $3e, $3c, $3e, $80, $3b, $80, $3c, $82, $ff, $77, $02
pat16:   ; hopscotch bass 2
        .byte $0c, $20, $61, $24, $ff, $2b, $ff, $24, $ff, $2b, $ff, $1d, $ff, $24, $ff, $24
        .byte $ff, $2b, $ff, $26, $ff, $2d, $ff, $1f, $ff, $26, $ff, $24, $ff, $2b, $ff, $75
        .byte $05
pat17:   ; nightlight lead 1
        .byte $0b, $20, $60, $39, $3c, $80, $3b, $3e, $80, $3c, $40, $3e, $80, $3c, $80, $3b
        .byte $80, $39, $ff, $3c, $40, $80, $3e, $41, $80, $40, $43, $41, $40, $3e, $3c, $3b
        .byte $80, $ff, $ff
pat18:   ; nightlight bass 1
        .byte $0b, $20, $61, $21, $ff, $28, $2d, $21, $ff, $28, $2d, $26, $ff, $2d, $32, $1c
        .byte $ff, $23, $28, $1d, $ff, $24, $29, $75, $05, $26, $ff, $2d, $32, $1c, $ff, $23
        .byte $28
pat19:   ; nightlight drums 1
        .byte $0b, $20, $66, $24, $67, $54, $3c, $54, $66, $24, $67, $54, $3c, $7a, $07, $3c
pat20:   ; nightlight lead 2
        .byte $0b, $20, $60, $39, $3c, $80, $3b, $3e, $80, $3c, $40, $43, $80, $41, $40, $3e
        .byte $80, $3c, $80, $3e, $3c, $3b, $39, $3b, $80, $38, $80, $39, $82, $ff, $77, $02
pat21:   ; nightlight bass 2
        .byte $0b, $20, $61, $21, $ff, $28, $2d, $21, $ff, $28, $2d, $24, $ff, $2b, $30, $1f
        .byte $ff, $26, $2b, $26, $ff, $2d, $32, $1c, $ff, $23, $28, $21, $ff, $28, $2d, $75
        .byte $05
pat22:   ; circuit lead 1
        .byte $0a, $20, $60, $3c, $40, $43, $40, $3e, $41, $45, $41, $40, $43, $48, $43, $41
        .byte $80, $ff, $ff, $3e, $41, $45, $41, $40, $43, $47, $43, $41, $40, $3e, $3c, $3b
        .byte $80, $ff, $ff
pat23:   ; circuit bass 1
        .byte $0a, $20, $61, $24, $30, $24, $30, $78, $03, $1d, $29, $1d, $29, $26, $32, $26
        .byte $32, $1f, $2b, $1f, $2b, $75, $09
pat24:   ; circuit drums 1
        .byte $0a, $20, $66, $24, $67, $54, $3c, $54, $66, $24, $67, $54, $3c, $7a, $07, $3c
pat25:   ; circuit lead 2
        .byte $0a, $20, $60, $3c, $40, $43, $40, $3e, $41, $45, $41, $43, $45, $48, $80, $47
        .byte $45, $43, $80, $41, $40, $3e, $40, $3e, $3c, $3b, $3e, $3c, $82, $ff, $77, $02
pat26:   ; circuit bass 2
        .byte $0a, $20, $61, $24, $30, $24, $30, $78, $03, $1f, $2b, $1f, $2b, $1d, $29, $1d
        .byte $29, $1f, $2b, $1f, $2b, $24, $30, $77, $03
song0:  ; twinkle
        .byte $02, $00, $08, $09, $ff, $0a, $0b, $ff
song1:  ; hopscotch
        .byte $02, $00, $0c, $0d, $0e, $0f, $10, $0e
song2:  ; nightlight
        .byte $02, $00, $11, $12, $13, $14, $15, $13
song3:  ; circuit
        .byte $02, $00, $16, $17, $18, $19, $1a, $18

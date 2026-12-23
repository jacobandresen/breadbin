; gen/music.s - written by the Breadbin Studio from assets/music.json.
; Edit the music in the MUSIC editor: this file is made again on every build.
        .export bbs_ins_wave, bbs_ins_ad, bbs_ins_sr, bbs_ins_pw, bbs_ins_pwm
        .export bbs_ins_vib, bbs_ins_arp, bbs_ins_slide, bbs_ins_flags
        .export bbs_pat_lo, bbs_pat_hi, bbs_song_lo, bbs_song_hi, bbs_song_count
        .segment "RODATA"
bbs_ins_wave:
        .byte $10, $40, $80, $10, $20, $10, $10, $20, $80
bbs_ins_ad:
        .byte $06, $05, $0a, $06, $07, $06, $09, $06, $03
bbs_ins_sr:
        .byte $02, $02, $06, $55, $04, $00, $66, $32, $03
bbs_ins_pw:
        .byte $08, $04, $08, $08, $08, $08, $08, $08, $08
bbs_ins_pwm:
        .byte $00, $00, $00, $00, $00, $00, $00, $00, $00
bbs_ins_vib:
        .byte $00, $00, $00, $02, $06, $00, $02, $00, $00
bbs_ins_arp:
        .byte $00, $00, $00, $47, $00, $00, $00, $00, $00
bbs_ins_slide:
        .byte $f4, $e0, $00, $00, $1c, $d8, $00, $00, $00
bbs_ins_flags:
        .byte $00, $00, $00, $00, $00, $01, $00, $00, $00
bbs_pat_lo:
        .lobytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21, pat22, pat23, pat24, pat25, pat26, pat27, pat28
bbs_pat_hi:
        .hibytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21, pat22, pat23, pat24, pat25, pat26, pat27, pat28
bbs_song_count:
        .byte 3
bbs_song_lo:
        .lobytes song0, song1, song2
bbs_song_hi:
        .hibytes song0, song1, song2
pat0:   ; beat a
        .byte $01, $04, $60, $1d, $80, $ff, $80
pat1:   ; beat b
        .byte $01, $04, $60, $1c, $80, $ff, $80
pat2:   ; fire
        .byte $01, $04, $61, $48, $80, $ff, $80
pat3:   ; boom
        .byte $02, $06, $62, $30, $82, $ff, $80
pat4:   ; crystal
        .byte $02, $06, $63, $40, $43, $47, $4c, $ff, $80
pat5:   ; warp
        .byte $02, $05, $64, $30, $81, $ff, $80
pat6:   ; drift lead 1
        .byte $10, $20, $66, $40, $81, $47, $46, $80, $44, $80, $42, $82, $ff, $ff, $40, $42
        .byte $44, $81, $46, $47, $80, $4b, $80, $49, $82, $ff, $77, $02
pat7:   ; drift bass 1
        .byte $10, $20, $67, $1c, $ff, $23, $ff, $1c, $ff, $23, $ff, $1e, $ff, $25, $ff, $75
        .byte $05, $20, $ff, $27, $ff, $23, $ff, $2a, $ff, $19, $ff, $20, $ff, $75, $05
pat8:   ; drift drums 1
        .byte $10, $20, $65, $24, $68, $54, $80, $54, $3c, $54, $80, $54, $65, $24, $68, $54
        .byte $80, $54, $3c, $54, $76, $0b, $3c, $3c
pat9:   ; drift lead 2
        .byte $10, $20, $66, $40, $81, $47, $46, $80, $44, $80, $42, $80, $44, $80, $46, $80
        .byte $47, $80, $49, $80, $47, $80, $46, $80, $42, $80, $40, $82, $ff, $77, $02
pat10:   ; drift bass 2
        .byte $10, $20, $67, $1c, $ff, $23, $ff, $1c, $ff, $23, $ff, $1e, $ff, $25, $ff, $75
        .byte $05, $19, $ff, $20, $ff, $1e, $ff, $25, $ff, $1c, $ff, $23, $ff, $75, $05
pat11:   ; drift lead 3
        .byte $10, $20, $66, $4c, $81, $4b, $47, $82, $49, $80, $47, $80, $46, $80, $ff, $ff
        .byte $44, $81, $46, $47, $80, $49, $80, $4b, $82, $ff, $77, $02
pat12:   ; drift bass 3
        .byte $10, $20, $67, $1c, $ff, $23, $ff, $23, $ff, $2a, $ff, $19, $ff, $20, $ff, $1e
        .byte $ff, $25, $ff, $20, $ff, $27, $ff, $19, $ff, $20, $ff, $23, $ff, $2a, $ff, $75
        .byte $05
pat13:   ; drift lead 4
        .byte $10, $20, $66, $4c, $80, $4b, $80, $47, $80, $44, $80, $46, $81, $44, $42, $82
        .byte $44, $80, $42, $80, $3f, $80, $3b, $80, $40, $82, $ff, $77, $02
pat14:   ; drift bass 4
        .byte $10, $20, $67, $1c, $ff, $23, $ff, $20, $ff, $27, $ff, $1e, $ff, $25, $ff, $75
        .byte $05, $20, $ff, $27, $ff, $23, $ff, $2a, $ff, $1c, $ff, $23, $ff, $75, $05
pat15:   ; bloom lead 1
        .byte $0d, $20, $66, $40, $80, $44, $47, $4c, $80, $4b, $80, $49, $80, $47, $80, $46
        .byte $80, $42, $80, $44, $80, $47, $49, $4b, $80, $49, $80, $47, $82, $ff, $ff, $46
        .byte $47
pat16:   ; bloom bass 1
        .byte $0d, $20, $67, $1c, $23, $28, $23, $1c, $23, $28, $23, $1e, $25, $2a, $25, $75
        .byte $05, $20, $27, $2c, $27, $23, $2a, $2f, $2a, $76, $05
pat17:   ; bloom drums 1
        .byte $0d, $20, $65, $24, $68, $54, $3c, $54, $65, $24, $68, $54, $3c, $7a, $07, $3c
pat18:   ; bloom lead 2
        .byte $0d, $20, $66, $40, $80, $44, $47, $4c, $80, $4b, $80, $49, $80, $4b, $80, $4c
        .byte $80, $49, $80, $46, $80, $47, $80, $46, $80, $42, $80, $40, $82, $ff, $77, $02
pat19:   ; bloom bass 2
        .byte $0d, $20, $67, $1c, $23, $28, $23, $1c, $23, $28, $23, $19, $20, $25, $20, $75
        .byte $05, $1e, $25, $2a, $25, $75, $05, $1c, $23, $28, $23, $75, $05
pat20:   ; bloom lead 3
        .byte $0d, $20, $66, $4c, $80, $4b, $49, $47, $80, $44, $80, $46, $80, $47, $80, $49
        .byte $80, $ff, $ff, $4b, $80, $49, $47, $44, $80, $42, $80, $47, $82, $ff, $ff, $49
        .byte $4b
pat21:   ; bloom bass 3
        .byte $0d, $20, $67, $1c, $23, $28, $23, $20, $27, $2c, $27, $1e, $25, $2a, $25, $75
        .byte $05, $20, $27, $2c, $27, $19, $20, $25, $20, $23, $2a, $2f, $2a, $75, $05
pat22:   ; bloom lead 4
        .byte $0d, $20, $66, $4c, $80, $47, $80, $44, $80, $47, $80, $49, $80, $46, $80, $42
        .byte $80, $46, $80, $44, $80, $46, $80, $47, $80, $42, $80, $40, $82, $ff, $77, $02
pat23:   ; bloom bass 4
        .byte $0d, $20, $67, $1c, $23, $28, $23, $1c, $23, $28, $23, $1e, $25, $2a, $25, $75
        .byte $05, $19, $20, $25, $20, $1e, $25, $2a, $25, $1c, $23, $28, $23, $75, $05
pat24:   ; storm lead 1
        .byte $0b, $20, $66, $40, $47, $44, $47, $40, $47, $46, $47, $42, $49, $46, $49, $42
        .byte $49, $47, $49, $44, $4b, $47, $4b, $44, $4b, $49, $4b, $4c, $80, $4b, $80, $49
        .byte $80, $47, $80
pat25:   ; storm bass 1
        .byte $0b, $20, $67, $1c, $28, $1c, $28, $76, $03, $1e, $2a, $77, $03, $20, $2c, $77
        .byte $03, $19, $25, $19, $25, $23, $2f, $23, $2f
pat26:   ; storm drums 1
        .byte $0b, $20, $65, $24, $68, $54, $3c, $65, $24, $24, $68, $54, $3c, $54, $65, $24
        .byte $68, $54, $3c, $65, $24, $24, $68, $54, $3c, $76, $0d, $3c
pat27:   ; storm lead 2
        .byte $0b, $20, $66, $40, $47, $44, $47, $40, $47, $46, $47, $42, $49, $46, $49, $42
        .byte $49, $47, $49, $49, $80, $47, $80, $46, $80, $42, $80, $40, $82, $ff, $77, $02
pat28:   ; storm bass 2
        .byte $0b, $20, $67, $1c, $28, $1c, $28, $76, $03, $1e, $2a, $77, $03, $19, $25, $19
        .byte $25, $1e, $2a, $1e, $2a, $1c, $28, $77, $03
song0:  ; drift
        .byte $04, $00, $06, $07, $08, $09, $0a, $08, $0b, $0c, $08, $0d, $0e, $08
song1:  ; bloom
        .byte $04, $00, $0f, $10, $11, $12, $13, $11, $14, $15, $11, $16, $17, $11
song2:  ; storm
        .byte $02, $00, $18, $19, $1a, $1b, $1c, $1a

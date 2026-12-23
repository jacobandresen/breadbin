; gen/music.s - written by the Breadbin Studio from assets/music.json.
; Edit the music in the MUSIC editor: this file is made again on every build.
        .export bbs_ins_wave, bbs_ins_ad, bbs_ins_sr, bbs_ins_pw, bbs_ins_pwm
        .export bbs_ins_vib, bbs_ins_arp, bbs_ins_slide, bbs_ins_flags
        .export bbs_pat_lo, bbs_pat_hi, bbs_song_lo, bbs_song_hi, bbs_song_count
        .segment "RODATA"
bbs_ins_wave:
        .byte $10, $40, $10, $80, $40, $20
bbs_ins_ad:
        .byte $08, $06, $06, $02, $06, $09
bbs_ins_sr:
        .byte $64, $23, $00, $02, $55, $04
bbs_ins_pw:
        .byte $08, $05, $08, $08, $04, $08
bbs_ins_pwm:
        .byte $00, $01, $00, $00, $03, $00
bbs_ins_vib:
        .byte $03, $00, $00, $00, $00, $00
bbs_ins_arp:
        .byte $00, $00, $00, $00, $47, $00
bbs_ins_slide:
        .byte $00, $00, $da, $00, $00, $e8
bbs_ins_flags:
        .byte $00, $00, $01, $00, $00, $00
bbs_pat_lo:
        .lobytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21, pat22, pat23, pat24, pat25, pat26, pat27, pat28, pat29, pat30, pat31, pat32, pat33
bbs_pat_hi:
        .hibytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21, pat22, pat23, pat24, pat25, pat26, pat27, pat28, pat29, pat30, pat31, pat32, pat33
bbs_song_count:
        .byte 6
bbs_song_lo:
        .lobytes song0, song1, song2, song3, song4, song5
bbs_song_hi:
        .hibytes song0, song1, song2, song3, song4, song5
pat0:   ; eat
        .byte $01, $04, $64, $3c, $43, $ff, $80
pat1:   ; mouse
        .byte $02, $06, $64, $40, $43, $47, $4c, $ff, $80
pat2:   ; snip
        .byte $01, $05, $63, $48, $80, $43, $ff, $80
pat3:   ; level
        .byte $03, $06, $64, $3c, $40, $43, $48, $ff, $80
pat4:   ; ouch
        .byte $02, $0d, $65, $72, $22, $30, $89, $ff, $80
pat5:   ; meadow lead 1
        .byte $0d, $20, $60, $3c, $80, $40, $43, $41, $80, $40, $3e, $3c, $80, $3e, $40, $3e
        .byte $81, $ff, $3c, $80, $40, $43, $45, $80, $43, $41, $40, $3e, $3c, $3e, $3c, $81
        .byte $ff
pat6:   ; meadow bass 1
        .byte $0d, $20, $61, $24, $ff, $ff, $ff, $24, $ff, $ff, $ff, $75, $05, $1f, $ff, $ff
        .byte $ff, $1d, $ff, $ff, $ff, $75, $05, $1f, $ff, $ff, $ff, $24, $ff, $ff, $ff
pat7:   ; meadow lead 2
        .byte $0d, $20, $60, $43, $80, $41, $40, $41, $80, $40, $3e, $40, $80, $3e, $3c, $3e
        .byte $81, $ff, $3c, $80, $40, $43, $45, $80, $47, $48, $43, $80, $3e, $40, $3c, $81
        .byte $ff
pat8:   ; meadow bass 2
        .byte $0d, $20, $61, $24, $ff, $ff, $ff, $24, $ff, $ff, $ff, $1d, $ff, $ff, $ff, $1f
        .byte $ff, $ff, $ff, $1d, $ff, $ff, $ff, $75, $05, $1f, $ff, $ff, $ff, $24, $ff, $ff
        .byte $ff
pat9:   ; stroll lead 1
        .byte $0d, $20, $60, $37, $3c, $80, $3c, $3e, $40, $80, $3c, $3e, $80, $3c, $80, $39
        .byte $80, $37, $ff, $37, $3c, $80, $3c, $3e, $40, $80, $43, $41, $80, $40, $80, $3e
        .byte $81, $ff
pat10:   ; stroll bass 1
        .byte $0d, $20, $61, $24, $ff, $2b, $ff, $24, $ff, $2b, $ff, $1d, $ff, $24, $ff, $24
        .byte $ff, $2b, $ff, $76, $05, $1f, $ff, $26, $ff, $75, $05
pat11:   ; stroll drums 1
        .byte $0d, $20, $62, $24, $63, $54, $80, $54, $3c, $54, $80, $54, $62, $24, $63, $54
        .byte $80, $54, $3c, $54, $76, $0b, $3c, $3c
pat12:   ; stroll lead 2
        .byte $0d, $20, $60, $37, $3c, $80, $3c, $3e, $40, $80, $3c, $3e, $80, $3c, $80, $39
        .byte $80, $37, $80, $39, $80, $3c, $80, $3e, $80, $40, $3e, $3c, $82, $ff, $77, $02
pat13:   ; stroll bass 2
        .byte $0d, $20, $61, $24, $ff, $2b, $ff, $24, $ff, $2b, $ff, $1d, $ff, $24, $ff, $75
        .byte $09, $1f, $ff, $26, $ff, $24, $ff, $2b, $ff, $75, $05
pat14:   ; burrow lead 1
        .byte $0c, $20, $60, $39, $80, $3c, $39, $40, $80, $3e, $3c, $3b, $80, $3e, $3b, $40
        .byte $81, $ff, $39, $80, $3c, $39, $40, $80, $43, $41, $40, $3e, $3c, $3b, $39, $81
        .byte $ff
pat15:   ; burrow bass 1
        .byte $0c, $20, $61, $21, $ff, $28, $ff, $21, $ff, $28, $ff, $1c, $ff, $23, $ff, $75
        .byte $05, $21, $ff, $28, $ff, $75, $05, $1c, $ff, $23, $ff, $21, $ff, $28, $ff
pat16:   ; burrow drums 1
        .byte $0c, $20, $62, $24, $63, $54, $3c, $54, $62, $24, $63, $54, $3c, $7a, $07, $3c
pat17:   ; burrow lead 2
        .byte $0c, $20, $60, $39, $80, $3c, $39, $40, $80, $3e, $3c, $3b, $80, $3e, $3b, $40
        .byte $81, $ff, $41, $40, $3e, $3c, $3b, $3c, $3e, $80, $39, $82, $ff, $77, $02
pat18:   ; burrow bass 2
        .byte $0c, $20, $61, $21, $ff, $28, $ff, $21, $ff, $28, $ff, $1c, $ff, $23, $ff, $75
        .byte $05, $26, $ff, $2d, $ff, $1c, $ff, $23, $ff, $21, $ff, $28, $ff, $75, $05
pat19:   ; picnic lead 1
        .byte $0b, $20, $60, $3c, $80, $40, $3e, $3c, $80, $43, $80, $41, $80, $40, $3e, $40
        .byte $81, $ff, $3e, $80, $41, $40, $3e, $80, $45, $80, $43, $80, $41, $40, $41, $81
        .byte $ff
pat20:   ; picnic bass 1
        .byte $0b, $20, $61, $24, $2b, $24, $2b, $76, $03, $1d, $24, $1d, $24, $24, $2b, $24
        .byte $2b, $26, $2d, $77, $03, $1f, $26, $77, $03
pat21:   ; picnic drums 1
        .byte $0b, $20, $62, $24, $63, $54, $3c, $54, $62, $24, $63, $54, $3c, $7a, $07, $3c
pat22:   ; picnic lead 2
        .byte $0b, $20, $60, $40, $80, $43, $41, $40, $80, $48, $80, $47, $80, $45, $43, $45
        .byte $80, $43, $80, $41, $40, $3e, $40, $3c, $80, $3b, $80, $3c, $82, $ff, $77, $02
pat23:   ; picnic bass 2
        .byte $0b, $20, $61, $24, $2b, $24, $2b, $76, $03, $21, $28, $21, $28, $1f, $26, $1f
        .byte $26, $1d, $24, $1d, $24, $1f, $26, $1f, $26, $24, $2b, $77, $03
pat24:   ; scamper lead 1
        .byte $09, $20, $60, $39, $3c, $40, $3c, $39, $3c, $40, $43, $41, $40, $3e, $3c, $3e
        .byte $81, $ff, $39, $3c, $40, $3c, $39, $3c, $40, $45, $43, $41, $40, $3e, $40, $81
        .byte $ff
pat25:   ; scamper bass 1
        .byte $09, $20, $61, $21, $ff, $28, $ff, $21, $ff, $28, $ff, $26, $ff, $2d, $ff, $1f
        .byte $ff, $26, $ff, $21, $ff, $28, $ff, $75, $05, $1c, $ff, $23, $ff, $75, $05
pat26:   ; scamper drums 1
        .byte $09, $20, $62, $24, $63, $54, $3c, $54, $62, $24, $63, $54, $3c, $7a, $07, $3c
pat27:   ; scamper lead 2
        .byte $09, $20, $60, $3c, $40, $43, $40, $3c, $40, $43, $48, $47, $45, $43, $41, $43
        .byte $81, $ff, $41, $40, $3e, $3c, $3b, $3c, $3e, $3b, $39, $82, $ff, $77, $02
pat28:   ; scamper bass 2
        .byte $09, $20, $61, $24, $ff, $2b, $ff, $24, $ff, $2b, $ff, $1f, $ff, $26, $ff, $75
        .byte $05, $26, $ff, $2d, $ff, $1c, $ff, $23, $ff, $21, $ff, $28, $ff, $75, $05
pat29:   ; finale lead 1
        .byte $0a, $20, $60, $43, $80, $40, $80, $43, $80, $40, $80, $41, $40, $3e, $40, $41
        .byte $80, $3e, $80, $76, $05, $40, $3e, $3c, $3e, $40, $81, $ff
pat30:   ; finale bass 1
        .byte $0a, $20, $61, $24, $30, $24, $30, $76, $03, $1f, $2b, $7b, $03, $24, $30, $77
        .byte $03
pat31:   ; finale drums 1
        .byte $0a, $20, $62, $24, $63, $54, $3c, $54, $62, $24, $63, $54, $3c, $7a, $07, $3c
pat32:   ; finale lead 2
        .byte $0a, $20, $60, $43, $80, $40, $80, $43, $80, $48, $80, $47, $45, $43, $45, $47
        .byte $80, $43, $80, $45, $43, $41, $40, $3e, $40, $41, $3e, $3c, $82, $ff, $77, $02
pat33:   ; finale bass 2
        .byte $0a, $20, $61, $24, $30, $24, $30, $76, $03, $1f, $2b, $77, $03, $1d, $29, $1d
        .byte $29, $1f, $2b, $1f, $2b, $24, $30, $77, $03
song0:  ; meadow
        .byte $02, $00, $05, $06, $ff, $07, $08, $ff
song1:  ; stroll
        .byte $02, $00, $09, $0a, $0b, $0c, $0d, $0b
song2:  ; burrow
        .byte $02, $00, $0e, $0f, $10, $11, $12, $10
song3:  ; picnic
        .byte $02, $00, $13, $14, $15, $16, $17, $15
song4:  ; scamper
        .byte $02, $00, $18, $19, $1a, $1b, $1c, $1a
song5:  ; finale
        .byte $02, $00, $1d, $1e, $1f, $20, $21, $1f

; gen/music.s - written by the Breadbin Studio from assets/music.json.
; Edit the music in the MUSIC editor: this file is made again on every build.
        .export bbs_ins_wave, bbs_ins_ad, bbs_ins_sr, bbs_ins_pw, bbs_ins_pwm
        .export bbs_ins_vib, bbs_ins_arp, bbs_ins_slide, bbs_ins_flags
        .export bbs_pat_lo, bbs_pat_hi, bbs_song_lo, bbs_song_hi, bbs_song_count
        .segment "RODATA"
bbs_ins_wave:
        .byte $20, $40, $10, $80, $10, $80
bbs_ins_ad:
        .byte $07, $06, $07, $06, $06, $0a
bbs_ins_sr:
        .byte $43, $22, $00, $04, $55, $06
bbs_ins_pw:
        .byte $06, $04, $08, $08, $08, $08
bbs_ins_pwm:
        .byte $02, $00, $00, $00, $00, $00
bbs_ins_vib:
        .byte $02, $00, $00, $00, $00, $00
bbs_ins_arp:
        .byte $00, $00, $00, $00, $47, $00
bbs_ins_slide:
        .byte $00, $00, $d8, $00, $00, $00
bbs_ins_flags:
        .byte $00, $00, $01, $00, $00, $00
bbs_pat_lo:
        .lobytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21
bbs_pat_hi:
        .hibytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21
bbs_song_count:
        .byte 2
bbs_song_lo:
        .lobytes song0, song1
bbs_song_hi:
        .hibytes song0, song1
pat0:   ; gap
        .byte $02, $05, $64, $40, $43, $47, $ff, $80
pat1:   ; crash
        .byte $02, $06, $65, $30, $82, $ff, $80
pat2:   ; win
        .byte $03, $06, $64, $39, $3c, $40, $45, $ff, $80
pat3:   ; coil lead 1
        .byte $10, $20, $60, $39, $80, $3c, $80, $3e, $80, $3c, $80, $39, $82, $37, $80, $ff
        .byte $ff, $3c, $80, $3e, $80, $40, $80, $3e, $80, $3c, $82, $ff, $ff, $39, $80
pat4:   ; coil bass 1
        .byte $10, $20, $61, $21, $ff, $28, $ff, $21, $ff, $28, $ff, $75, $05, $1f, $ff, $26
        .byte $ff, $24, $ff, $2b, $ff, $75, $05, $1f, $ff, $26, $ff, $75, $05
pat5:   ; coil drums 1
        .byte $10, $20, $62, $24, $82, $63, $3c, $82, $62, $24, $82, $63, $3c, $76, $07, $80
        .byte $3c, $3c
pat6:   ; coil lead 2
        .byte $10, $20, $60, $40, $80, $3e, $80, $3c, $80, $3e, $80, $40, $82, $43, $80, $ff
        .byte $ff, $40, $80, $3e, $80, $3c, $80, $39, $80, $37, $82, $ff, $77, $02
pat7:   ; coil bass 2
        .byte $10, $20, $61, $21, $ff, $28, $ff, $21, $ff, $28, $ff, $1d, $ff, $24, $ff, $75
        .byte $05, $26, $ff, $2d, $ff, $1c, $ff, $23, $ff, $21, $ff, $28, $ff, $75, $05
pat8:   ; coil lead 3
        .byte $10, $20, $60, $45, $80, $43, $80, $40, $80, $43, $80, $45, $82, $48, $80, $ff
        .byte $ff, $48, $80, $45, $80, $43, $80, $40, $80, $43, $82, $ff, $ff, $40, $80
pat9:   ; coil bass 3
        .byte $10, $20, $61, $1d, $ff, $24, $ff, $1d, $ff, $24, $ff, $24, $ff, $2b, $ff, $75
        .byte $05, $21, $ff, $28, $ff, $75, $05, $1c, $ff, $23, $ff, $75, $05
pat10:   ; coil lead 4
        .byte $10, $20, $60, $3e, $80, $40, $80, $43, $80, $45, $80, $43, $82, $40, $80, $ff
        .byte $ff, $3e, $80, $3c, $80, $39, $75, $05, $82, $ff, $77, $02
pat11:   ; coil bass 4
        .byte $10, $20, $61, $1d, $ff, $24, $ff, $1d, $ff, $24, $ff, $1f, $ff, $26, $ff, $75
        .byte $05, $26, $ff, $2d, $ff, $1c, $ff, $23, $ff, $21, $ff, $28, $ff, $75, $05
pat12:   ; hunt lead 1
        .byte $0b, $20, $60, $39, $3c, $3e, $3c, $39, $3c, $3e, $40, $43, $80, $3e, $80, $3c
        .byte $80, $3e, $80, $40, $3e, $3c, $3e, $40, $43, $45, $80, $43, $82, $ff, $40, $3e
        .byte $3c
pat13:   ; hunt bass 1
        .byte $0b, $20, $61, $21, $2d, $21, $2d, $78, $03, $1f, $2b, $1f, $2b, $24, $30, $77
        .byte $03, $1f, $2b, $77, $03
pat14:   ; hunt drums 1
        .byte $0b, $20, $62, $24, $80, $63, $3c, $80, $62, $24, $80, $63, $3c, $7a, $07, $3c
pat15:   ; hunt lead 2
        .byte $0b, $20, $60, $39, $3c, $3e, $40, $43, $40, $3e, $3c, $39, $80, $37, $80, $39
        .byte $80, $3c, $80, $3e, $40, $43, $45, $48, $80, $45, $80, $43, $82, $ff, $77, $02
pat16:   ; hunt bass 2
        .byte $0b, $20, $61, $21, $2d, $21, $2d, $76, $03, $1d, $29, $77, $03, $26, $32, $26
        .byte $32, $1c, $28, $1c, $28, $21, $2d, $77, $03
pat17:   ; hunt lead 3
        .byte $0b, $20, $60, $45, $43, $40, $43, $45, $48, $45, $80, $43, $80, $40, $80, $3e
        .byte $80, $3c, $80, $3e, $40, $3e, $3c, $39, $3c, $3e, $80, $40, $82, $ff, $43, $45
        .byte $80
pat18:   ; hunt bass 3
        .byte $0b, $20, $61, $1d, $29, $1d, $29, $76, $03, $24, $30, $77, $03, $21, $2d, $77
        .byte $03, $1c, $28, $77, $03
pat19:   ; hunt lead 4
        .byte $0b, $20, $60, $48, $80, $45, $80, $43, $80, $45, $80, $40, $80, $3e, $80, $3c
        .byte $80, $ff, $ff, $3e, $3c, $39, $3c, $3e, $40, $43, $80, $39, $82, $ff, $77, $02
pat20:   ; hunt bass 4
        .byte $0b, $20, $61, $1d, $29, $1d, $29, $76, $03, $1f, $2b, $77, $03, $26, $32, $26
        .byte $32, $1c, $28, $1c, $28, $21, $2d, $77, $03
pat21:   ; egg
        .byte $02, $06, $64, $3c, $43, $48, $4c, $ff, $80
song0:  ; coil
        .byte $04, $00, $03, $04, $05, $06, $07, $05, $08, $09, $05, $0a, $0b, $05
song1:  ; hunt
        .byte $04, $00, $0c, $0d, $0e, $0f, $10, $0e, $11, $12, $0e, $13, $14, $0e

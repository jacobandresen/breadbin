; gen/music.s - written by the Breadbin Studio from assets/music.json.
; Edit the music in the MUSIC editor: this file is made again on every build.
        .export bbs_ins_wave, bbs_ins_ad, bbs_ins_sr, bbs_ins_pw, bbs_ins_pwm
        .export bbs_ins_vib, bbs_ins_arp, bbs_ins_slide, bbs_ins_flags
        .export bbs_pat_lo, bbs_pat_hi, bbs_song_lo, bbs_song_hi, bbs_song_count
        .segment "RODATA"
bbs_ins_wave:
        .byte $20, $40, $10, $80, $80, $80, $10, $20, $20, $20, $40, $40, $80, $80
bbs_ins_ad:
        .byte $08, $06, $07, $06, $04, $0b, $06, $09, $05, $18, $89, $89, $0a, $02
bbs_ins_sr:
        .byte $74, $42, $00, $04, $02, $27, $55, $64, $02, $84, $68, $68, $09, $01
bbs_ins_pw:
        .byte $06, $04, $08, $08, $08, $08, $08, $08, $08, $08, $06, $06, $08, $08
bbs_ins_pwm:
        .byte $02, $01, $00, $00, $00, $00, $00, $00, $00, $00, $02, $02, $00, $00
bbs_ins_vib:
        .byte $02, $00, $00, $00, $00, $00, $02, $00, $00, $00, $00, $00, $00, $00
bbs_ins_arp:
        .byte $00, $00, $00, $00, $00, $00, $47, $7c, $7c, $c0, $37, $47, $00, $00
bbs_ins_slide:
        .byte $00, $00, $d8, $00, $f4, $ec, $00, $00, $00, $00, $00, $00, $00, $00
bbs_ins_flags:
        .byte $00, $00, $01, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00
bbs_pat_lo:
        .lobytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21, pat22, pat23, pat24, pat25, pat26, pat27, pat28, pat29, pat30, pat31, pat32, pat33, pat34, pat35, pat36, pat37, pat38, pat39, pat40, pat41, pat42, pat43, pat44, pat45, pat46, pat47, pat48, pat49, pat50, pat51, pat52, pat53, pat54, pat55, pat56, pat57, pat58, pat59, pat60, pat61, pat62, pat63, pat64, pat65, pat66, pat67, pat68, pat69, pat70, pat71, pat72, pat73
bbs_pat_hi:
        .hibytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21, pat22, pat23, pat24, pat25, pat26, pat27, pat28, pat29, pat30, pat31, pat32, pat33, pat34, pat35, pat36, pat37, pat38, pat39, pat40, pat41, pat42, pat43, pat44, pat45, pat46, pat47, pat48, pat49, pat50, pat51, pat52, pat53, pat54, pat55, pat56, pat57, pat58, pat59, pat60, pat61, pat62, pat63, pat64, pat65, pat66, pat67, pat68, pat69, pat70, pat71, pat72, pat73
bbs_song_count:
        .byte 2
bbs_song_lo:
        .lobytes song0, song1
bbs_song_hi:
        .hibytes song0, song1
pat0:   ; gun
        .byte $01, $04, $64, $48, $43, $ff, $80
pat1:   ; boom
        .byte $02, $06, $65, $24, $1f, $81, $ff, $80
pat2:   ; laser
        .byte $03, $08, $61, $15, $16, $15, $16, $17, $18, $ff, $80
pat3:   ; pickup
        .byte $02, $06, $66, $40, $43, $47, $4c, $ff, $80
pat4:   ; anthem lead 1
        .byte $05, $10, $6a, $32, $8e
pat5:   ; anthem lead 2
        .byte $05, $10, $8f
pat6:   ; anthem bass 2
        .byte $05, $10, $61, $1a, $80, $1a, $80, $7a, $03
pat7:   ; anthem drums 3
        .byte $05, $10, $6c, $48, $80, $6d, $54, $80, $63, $3c, $80, $6d, $54, $80, $62, $24
        .byte $80, $6d, $54, $80, $63, $3c, $80, $6d, $54, $80
pat8:   ; anthem lead 4
        .byte $05, $10, $85, $6a, $32, $80, $ff, $84, $32, $80
pat9:   ; anthem drums 4
        .byte $05, $10, $62, $24, $80, $6d, $54, $80, $63, $3c, $80, $6d, $54, $80, $62, $24
        .byte $80, $24, $80, $63, $3c, $80, $6d, $54, $80
pat10:   ; anthem lead 5
        .byte $05, $10, $6b, $3a, $8e
pat11:   ; anthem bass 5
        .byte $05, $10, $61, $22, $80, $22, $80, $7a, $03
pat12:   ; anthem drums 5
        .byte $05, $10, $62, $24, $80, $6d, $54, $80, $63, $3c, $80, $6d, $54, $80, $75, $0d
pat13:   ; anthem lead 6
        .byte $05, $10, $85, $6b, $3a, $80, $ff, $84, $3a, $80
pat14:   ; anthem lead 7
        .byte $05, $10, $6b, $3c, $8e
pat15:   ; anthem bass 7
        .byte $05, $10, $61, $24, $80, $24, $80, $7a, $03
pat16:   ; anthem lead 8
        .byte $05, $10, $85, $6b, $3c, $80, $ff, $84, $3c, $80
pat17:   ; anthem lead 11
        .byte $05, $10, $69, $32, $80, $35, $80, $39, $84, $ff, $80, $37, $80, $39, $80
pat18:   ; anthem bass 11
        .byte $05, $10, $67, $29, $80, $61, $1d, $80, $1d, $80, $67, $29, $80, $61, $1d, $80
        .byte $75, $09
pat19:   ; anthem lead 12
        .byte $05, $10, $69, $3c, $84, $39, $80, $37, $82, $35, $82
pat20:   ; anthem lead 13
        .byte $05, $10, $69, $3a, $84, $39, $80, $37, $82, $35, $80, $37, $80
pat21:   ; anthem bass 13
        .byte $05, $10, $67, $30, $80, $61, $24, $80, $24, $80, $67, $30, $80, $61, $24, $80
        .byte $75, $09
pat22:   ; anthem lead 14
        .byte $05, $10, $69, $39, $86, $37, $80, $35, $80, $3e, $82
pat23:   ; anthem bass 15
        .byte $05, $10, $67, $2e, $80, $61, $22, $80, $22, $80, $67, $2e, $80, $61, $22, $80
        .byte $75, $09
pat24:   ; anthem bass 17
        .byte $05, $10, $67, $2d, $80, $61, $21, $80, $21, $80, $67, $2d, $80, $61, $21, $80
        .byte $75, $09
pat25:   ; anthem drums 18
        .byte $05, $10, $62, $24, $80, $6d, $54, $80, $54, $80, $54, $80, $63, $3c, $3c, $7a
        .byte $02
pat26:   ; raid lead 1
        .byte $05, $10, $67, $1c, $8e
pat27:   ; raid bass 1
        .byte $05, $10, $61, $1c, $8e
pat28:   ; raid drums 1
        .byte $05, $10, $87, $63, $3c, $3c, $7a, $02
pat29:   ; raid lead 2
        .byte $05, $10, $68, $1c, $80, $1c, $1c, $1c, $80, $1c, $1c, $75, $05, $67, $1f, $80
        .byte $21, $80
pat30:   ; raid bass 2
        .byte $05, $10, $61, $1c, $81, $ff, $1c, $81, $ff, $75, $04, $1f, $80, $21, $80
pat31:   ; raid drums 2
        .byte $05, $10, $62, $24, $80, $6d, $54, $80, $63, $3c, $80, $62, $24, $80, $24, $80
        .byte $6d, $54, $80, $63, $3c, $80, $62, $24, $80
pat32:   ; raid lead 3
        .byte $05, $10, $68, $1c, $80, $1c, $1c, $1c, $80, $1c, $1c, $67, $23, $80, $21, $80
        .byte $ff, $80, $1c, $80
pat33:   ; raid bass 3
        .byte $05, $10, $61, $1c, $81, $ff, $1c, $81, $ff, $23, $80, $21, $80, $1f, $80, $1c
        .byte $80
pat34:   ; raid drums 9
        .byte $05, $10, $62, $24, $86, $63, $3c, $3c, $7a, $02
pat35:   ; raid lead 10
        .byte $05, $10, $60, $3b, $8a, $ff, $82
pat36:   ; raid bass 10
        .byte $05, $10, $67, $1c, $80, $1c, $80, $7a, $03
pat37:   ; raid drums 10
        .byte $05, $10, $6c, $48, $80, $6d, $54, $80, $63, $3c, $80, $62, $24, $80, $24, $80
        .byte $6d, $54, $80, $63, $3c, $80, $62, $24, $80
pat38:   ; raid lead 11
        .byte $05, $10, $60, $3c, $8a, $ff, $82
pat39:   ; raid bass 11
        .byte $05, $10, $67, $24, $80, $24, $80, $7a, $03
pat40:   ; raid lead 12
        .byte $05, $10, $60, $3e, $8a, $ff, $82
pat41:   ; raid bass 12
        .byte $05, $10, $67, $1f, $80, $1f, $80, $7a, $03
pat42:   ; raid bass 13
        .byte $05, $10, $67, $26, $80, $26, $80, $7a, $03
pat43:   ; raid lead 14
        .byte $05, $10, $60, $39, $80, $3b, $80, $3e, $8a
pat44:   ; raid bass 14
        .byte $05, $10, $68, $1c, $80, $1c, $1c, $1c, $80, $1c, $1c, $76, $05
pat45:   ; raid drums 14
        .byte $05, $10, $6c, $48, $6d, $54, $54, $54, $63, $3c, $6d, $54, $62, $24, $6d, $54
        .byte $75, $05, $54, $54, $63, $3c, $6d, $54, $62, $24, $6d, $54
pat46:   ; raid lead 15
        .byte $05, $10, $60, $40, $80, $3e, $80, $3b, $80, $39, $80, $37, $80, $34, $84
pat47:   ; raid drums 15
        .byte $05, $10, $62, $24, $6d, $54, $54, $54, $63, $3c, $6d, $54, $62, $24, $6d, $54
        .byte $75, $0f
pat48:   ; raid lead 16
        .byte $05, $10, $60, $3b, $81, $3e, $81, $40, $88
pat49:   ; raid lead 17
        .byte $05, $10, $60, $3e, $81, $3b, $81, $39, $81, $3b, $85
pat50:   ; raid lead 18
        .byte $05, $10, $60, $34, $37, $39, $3b, $3e, $40, $37, $39, $86, $ff
pat51:   ; raid lead 19
        .byte $05, $10, $60, $40, $80, $40, $80, $37, $80, $40, $80, $3e, $80, $3b, $84
pat52:   ; raid bass 19
        .byte $05, $10, $68, $24, $80, $24, $24, $24, $80, $24, $24, $76, $05
pat53:   ; raid lead 20
        .byte $05, $10, $60, $3b, $8e
pat54:   ; raid bass 20
        .byte $05, $10, $68, $1f, $80, $1f, $1f, $1f, $80, $1f, $1f, $76, $05
pat55:   ; raid lead 21
        .byte $05, $10, $60, $39, $80, $37, $80, $40, $82, $40, $72, $20, $80, $7a, $04
pat56:   ; raid bass 21
        .byte $05, $10, $68, $26, $80, $26, $26, $26, $80, $26, $26, $76, $05
pat57:   ; thrash lead 1
        .byte $04, $10, $67, $1a, $8e
pat58:   ; thrash bass 1
        .byte $04, $10, $61, $1a, $8e
pat59:   ; thrash drums 1
        .byte $04, $10, $87, $63, $3c, $3c, $7a, $02
pat60:   ; thrash lead 2
        .byte $04, $10, $68, $1a, $1a, $7a, $02, $67, $1d, $80, $68, $1a, $67, $24, $68, $1a
        .byte $67, $1b, $68, $1a, $1a
pat61:   ; thrash bass 2
        .byte $04, $10, $61, $1a, $80, $1a, $80, $7a, $03
pat62:   ; thrash drums 2
        .byte $04, $10, $6c, $48, $6d, $54, $62, $24, $6d, $54, $63, $3c, $6d, $54, $62, $24
        .byte $6d, $54, $76, $05, $63, $3c, $6d, $54, $62, $24, $6d, $54
pat63:   ; thrash drums 3
        .byte $04, $10, $62, $24, $6d, $54, $62, $24, $6d, $54, $63, $3c, $6d, $54, $62, $24
        .byte $6d, $54, $75, $11
pat64:   ; thrash lead 7
        .byte $04, $10, $67, $1a, $82, $ff, $8a
pat65:   ; thrash bass 7
        .byte $04, $10, $61, $1a, $82, $ff, $8a
pat66:   ; thrash drums 7
        .byte $04, $10, $62, $24, $82, $24, $82, $63, $3c, $3c, $7a, $02
pat67:   ; thrash lead 8
        .byte $04, $10, $60, $39, $80, $3c, $80, $3e, $88, $ff, $80
pat68:   ; thrash lead 9
        .byte $04, $10, $60, $3e, $3c, $39, $37, $35, $32, $35, $80, $32, $86
pat69:   ; thrash lead 10
        .byte $04, $10, $60, $39, $80, $3e, $80, $35, $88, $ff, $80
pat70:   ; thrash lead 11
        .byte $04, $10, $60, $3e, $35, $3e, $35, $39, $35, $3e, $39, $80, $3e, $85
pat71:   ; thrash lead 12
        .byte $04, $10, $60, $39, $84, $3e, $88
pat72:   ; thrash lead 13
        .byte $04, $10, $60, $3e, $39, $35, $3e, $72, $20, $80, $7f, $04
pat73:   ; medal
        .byte $03, $08, $66, $43, $48, $4c, $4f, $80, $4c, $4f, $ff
song0:  ; anthem
        .byte $12, $00, $04, $ff, $ff, $05, $06, $ff, $04, $06, $07, $08, $06, $09, $0a, $0b
        .byte $0c, $0d, $0b, $09, $0e, $0f, $0c, $10, $0f, $09, $04, $06, $0c, $08, $06, $09
        .byte $11, $12, $07, $13, $12, $09, $14, $15, $0c, $16, $15, $09, $05, $17, $0c, $05
        .byte $17, $09, $05, $18, $0c, $05, $18, $19
song1:  ; raid
        .byte $29, $00, $1a, $1b, $1c, $1d, $1e, $1f, $20, $21, $1f, $1d, $1e, $1f, $20, $21
        .byte $1f, $1d, $1e, $1f, $20, $21, $1f, $1d, $1e, $1f, $20, $21, $22, $23, $24, $25
        .byte $26, $27, $1f, $28, $29, $1f, $23, $2a, $22, $2b, $2c, $2d, $2e, $2c, $2f, $30
        .byte $2c, $2f, $31, $2c, $2f, $32, $2c, $2f, $33, $34, $2f, $35, $36, $2f, $37, $38
        .byte $22, $23, $24, $25, $26, $27, $1f, $28, $29, $1f, $23, $2a, $22, $39, $3a, $3b
        .byte $3c, $3d, $3e, $3c, $3d, $3f, $3c, $3d, $3f, $3c, $3d, $3f, $3c, $3d, $3f, $40
        .byte $41, $42, $43, $3c, $3e, $44, $3c, $3f, $45, $3c, $3f, $46, $3c, $3f, $47, $3c
        .byte $3f, $48, $3c, $42, $3c, $3d, $3e, $3c, $3d, $3f, $40, $41, $42

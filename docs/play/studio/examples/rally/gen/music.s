; gen/music.s - written by the Breadbin Studio from assets/music.json.
; Edit the music in the MUSIC editor: this file is made again on every build.
        .export bbs_ins_wave, bbs_ins_ad, bbs_ins_sr, bbs_ins_pw, bbs_ins_pwm
        .export bbs_ins_vib, bbs_ins_arp, bbs_ins_slide, bbs_ins_flags
        .export bbs_pat_lo, bbs_pat_hi, bbs_song_lo, bbs_song_hi, bbs_song_count
        .segment "RODATA"
bbs_ins_wave:
        .byte $20, $40, $10, $80, $80, $40, $10, $20, $40, $40, $80
bbs_ins_ad:
        .byte $08, $06, $07, $06, $02, $05, $06, $08, $07, $1a, $06
bbs_ins_sr:
        .byte $54, $22, $00, $05, $02, $03, $66, $54, $44, $76, $04
bbs_ins_pw:
        .byte $06, $04, $08, $08, $08, $08, $08, $06, $05, $04, $08
bbs_ins_pwm:
        .byte $02, $00, $00, $00, $00, $00, $00, $02, $03, $01, $00
bbs_ins_vib:
        .byte $02, $00, $00, $00, $00, $00, $02, $00, $00, $00, $00
bbs_ins_arp:
        .byte $00, $00, $00, $00, $00, $00, $47, $c0, $00, $00, $00
bbs_ins_slide:
        .byte $00, $00, $d6, $00, $00, $00, $00, $00, $00, $00, $00
bbs_ins_flags:
        .byte $00, $00, $01, $00, $00, $00, $00, $00, $00, $00, $00
bbs_pat_lo:
        .lobytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21, pat22, pat23, pat24, pat25, pat26, pat27, pat28, pat29, pat30, pat31, pat32, pat33, pat34, pat35, pat36
bbs_pat_hi:
        .hibytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21, pat22, pat23, pat24, pat25, pat26, pat27, pat28, pat29, pat30, pat31, pat32, pat33, pat34, pat35, pat36
bbs_song_count:
        .byte 1
bbs_song_lo:
        .lobytes song0
bbs_song_hi:
        .hibytes song0
pat0:   ; hit l
        .byte $01, $04, $65, $3c, $80, $ff, $80
pat1:   ; hit r
        .byte $01, $04, $65, $43, $80, $ff, $80
pat2:   ; wall
        .byte $01, $04, $65, $34, $80, $ff, $80
pat3:   ; point
        .byte $03, $05, $66, $37, $3b, $40, $ff, $80
pat4:   ; win
        .byte $04, $07, $66, $40, $43, $47, $4c, $80, $ff, $80
pat5:   ; rally lead 1
        .byte $06, $10, $60, $34, $81, $ff, $37, $81, $ff, $3b, $81, $ff, $37, $81, $ff
pat6:   ; rally bass 1
        .byte $06, $10, $61, $1c, $1c, $80, $1c, $1c, $1c, $80, $1c, $76, $05
pat7:   ; rally drums 1
        .byte $06, $10, $62, $24, $64, $54, $80, $54, $63, $3c, $64, $54, $80, $54, $75, $0d
pat8:   ; rally bass 3
        .byte $06, $10, $61, $21, $21, $80, $21, $21, $21, $80, $21, $76, $05
pat9:   ; rally lead 4
        .byte $06, $10, $60, $3e, $81, $ff, $42, $81, $ff, $3e, $81, $ff, $3b, $81, $ff
pat10:   ; rally drums 8
        .byte $06, $10, $62, $24, $64, $54, $54, $54, $63, $3c, $64, $54, $54, $54, $75, $0d
pat11:   ; rally lead 9
        .byte $06, $10, $67, $34, $81, $ff, $37, $81, $ff, $3b, $81, $ff, $37, $81, $ff
pat12:   ; rally drums 9
        .byte $06, $10, $62, $24, $64, $54, $80, $54, $63, $3c, $64, $54, $54, $54, $62, $24
        .byte $64, $54, $80, $54, $63, $3c, $64, $54, $80, $54
pat13:   ; rally lead 12
        .byte $06, $10, $67, $3e, $81, $ff, $42, $81, $ff, $3e, $81, $ff, $3b, $81, $ff
pat14:   ; turbo lead 1
        .byte $05, $10, $85, $68, $3c, $3e, $40, $80, $ff, $84
pat15:   ; turbo bass 1
        .byte $05, $10, $61, $18, $80, $18, $81, $18, $80, $18, $80, $75, $07
pat16:   ; turbo drums 1
        .byte $05, $10, $62, $24, $64, $54, $80, $54, $63, $3c, $64, $54, $80, $54, $75, $0d
pat17:   ; turbo bass 3
        .byte $05, $10, $61, $15, $80, $15, $81, $15, $80, $15, $80, $75, $07
pat18:   ; night lead 1
        .byte $07, $10, $86, $68, $3e, $83, $ff, $82
pat19:   ; night bass 1
        .byte $07, $10, $69, $1a, $8a, $ff, $82
pat20:   ; night drums 1
        .byte $07, $10, $62, $24, $80, $64, $54, $82, $54, $80, $62, $24, $80, $64, $54, $80
        .byte $63, $3c, $80, $64, $54, $80
pat21:   ; night lead 2
        .byte $07, $10, $86, $68, $3b, $83, $ff, $82
pat22:   ; night bass 2
        .byte $07, $10, $69, $16, $8a, $ff, $82
pat23:   ; night lead 3
        .byte $07, $10, $86, $68, $41, $83, $ff, $82
pat24:   ; night bass 3
        .byte $07, $10, $69, $1d, $8a, $ff, $82
pat25:   ; night lead 4
        .byte $07, $10, $86, $68, $3c, $83, $ff, $82
pat26:   ; night bass 4
        .byte $07, $10, $69, $18, $8a, $ff, $82
pat27:   ; photo lead 1
        .byte $05, $10, $87, $60, $3e, $41, $45, $41, $80, $ff, $81
pat28:   ; photo bass 1
        .byte $05, $10, $69, $1a, $81, $ff, $1a, $81, $ff, $76, $04
pat29:   ; photo drums 1
        .byte $05, $10, $62, $24, $6a, $54, $80, $54, $63, $3c, $6a, $54, $80, $54, $75, $0d
pat30:   ; photo bass 3
        .byte $05, $10, $69, $21, $81, $ff, $21, $81, $ff, $76, $04
pat31:   ; photo lead 17
        .byte $05, $10, $67, $24, $71, $18, $80, $79, $04, $80, $60, $3e, $41, $45, $41, $80
        .byte $ff, $81
pat32:   ; photo lead 18
        .byte $05, $10, $67, $30, $71, $18, $80, $79, $04, $80, $60, $3e, $41, $45, $41, $80
        .byte $ff, $81
pat33:   ; pit lead 1
        .byte $06, $10, $88, $68, $3e, $41, $43, $80, $ff, $81
pat34:   ; pit bass 1
        .byte $06, $10, $81, $61, $1f, $81, $1f, $80, $26, $81, $1f, $81, $26, $81
pat35:   ; pit lead 2
        .byte $06, $10, $88, $68, $40, $3e, $3b, $80, $ff, $81
pat36:   ; pit drums 4
        .byte $06, $10, $62, $24, $64, $54, $80, $54, $63, $3c, $64, $54, $80, $54, $62, $24
        .byte $64, $54, $6a, $54, $64, $54, $63, $3c, $64, $54, $80, $54
song0:  ; loops
        .byte $4e, $00, $05, $06, $07, $05, $06, $07, $05, $08, $07, $09, $08, $07, $05, $06
        .byte $07, $05, $06, $07, $05, $08, $07, $09, $08, $0a, $0b, $06, $0c, $0b, $06, $0c
        .byte $0b, $08, $0c, $0d, $08, $0c, $0b, $06, $0c, $0b, $06, $0c, $0b, $08, $0c, $0d
        .byte $08, $0c, $0e, $0f, $10, $0e, $0f, $10, $0e, $11, $10, $0e, $11, $10, $0e, $0f
        .byte $10, $0e, $0f, $10, $0e, $11, $10, $0e, $11, $10, $0e, $0f, $10, $0e, $0f, $10
        .byte $0e, $11, $10, $0e, $11, $10, $0e, $0f, $10, $0e, $0f, $10, $0e, $11, $10, $0e
        .byte $11, $10, $12, $13, $14, $15, $16, $14, $17, $18, $14, $19, $1a, $14, $12, $13
        .byte $14, $15, $16, $14, $17, $18, $14, $19, $1a, $14, $12, $13, $14, $15, $16, $14
        .byte $17, $18, $14, $19, $1a, $14, $1b, $1c, $1d, $ff, $1c, $1d, $1b, $1e, $1d, $ff
        .byte $1e, $1d, $1b, $1c, $1d, $ff, $1c, $1d, $1b, $1e, $1d, $ff, $1e, $1d, $1b, $1c
        .byte $1d, $ff, $1c, $1d, $1b, $1e, $1d, $ff, $1e, $1d, $1b, $1c, $1d, $ff, $1c, $1d
        .byte $1b, $1e, $1d, $ff, $1e, $1d, $1f, $1c, $1d, $20, $1c, $1d, $21, $22, $07, $23
        .byte $22, $07, $21, $22, $07, $23, $22, $24, $21, $22, $07, $23, $22, $07, $21, $22
        .byte $07, $23, $22, $24, $21, $22, $07, $23, $22, $07, $21, $22, $07, $23, $22, $24
        .byte $21, $22, $07, $23, $22, $07, $21, $22, $07, $23, $22, $24

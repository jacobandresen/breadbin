; gen/music.s - written by the Breadbin Studio from assets/music.json.
; Edit the music in the MUSIC editor: this file is made again on every build.
        .export bbs_ins_wave, bbs_ins_ad, bbs_ins_sr, bbs_ins_pw, bbs_ins_pwm
        .export bbs_ins_vib, bbs_ins_arp, bbs_ins_slide, bbs_ins_flags
        .export bbs_pat_lo, bbs_pat_hi, bbs_song_lo, bbs_song_hi, bbs_song_count
        .segment "RODATA"
bbs_ins_wave:
        .byte $10, $20, $10, $80, $40, $80, $20, $80, $80, $10, $40
bbs_ins_ad:
        .byte $26, $06, $07, $02, $04, $09, $0a, $06, $05, $08, $05
bbs_ins_sr:
        .byte $a6, $32, $00, $02, $02, $05, $66, $05, $04, $02, $21
bbs_ins_pw:
        .byte $04, $08, $08, $08, $04, $08, $08, $08, $08, $08, $01
bbs_ins_pwm:
        .byte $00, $00, $00, $00, $00, $00, $00, $00, $00, $00, $06
bbs_ins_vib:
        .byte $01, $00, $00, $00, $00, $00, $06, $00, $00, $00, $00
bbs_ins_arp:
        .byte $c0, $00, $00, $00, $00, $00, $47, $00, $00, $00, $00
bbs_ins_slide:
        .byte $00, $00, $d8, $00, $e4, $00, $ee, $00, $00, $fa, $00
bbs_ins_flags:
        .byte $00, $00, $01, $00, $00, $00, $00, $00, $00, $01, $00
bbs_pat_lo:
        .lobytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21, pat22, pat23, pat24, pat25, pat26, pat27, pat28, pat29, pat30, pat31, pat32, pat33, pat34, pat35, pat36, pat37, pat38, pat39, pat40, pat41, pat42, pat43, pat44, pat45, pat46, pat47, pat48, pat49, pat50, pat51, pat52, pat53, pat54, pat55, pat56, pat57, pat58, pat59, pat60, pat61, pat62, pat63, pat64, pat65, pat66, pat67, pat68, pat69, pat70, pat71, pat72, pat73, pat74, pat75, pat76, pat77, pat78, pat79, pat80, pat81, pat82, pat83, pat84, pat85, pat86, pat87, pat88, pat89, pat90, pat91, pat92, pat93, pat94, pat95, pat96
bbs_pat_hi:
        .hibytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21, pat22, pat23, pat24, pat25, pat26, pat27, pat28, pat29, pat30, pat31, pat32, pat33, pat34, pat35, pat36, pat37, pat38, pat39, pat40, pat41, pat42, pat43, pat44, pat45, pat46, pat47, pat48, pat49, pat50, pat51, pat52, pat53, pat54, pat55, pat56, pat57, pat58, pat59, pat60, pat61, pat62, pat63, pat64, pat65, pat66, pat67, pat68, pat69, pat70, pat71, pat72, pat73, pat74, pat75, pat76, pat77, pat78, pat79, pat80, pat81, pat82, pat83, pat84, pat85, pat86, pat87, pat88, pat89, pat90, pat91, pat92, pat93, pat94, pat95, pat96
bbs_song_count:
        .byte 10
bbs_song_lo:
        .lobytes song0, song1, song2, song3, song4, song5, song6, song7, song8, song9
bbs_song_hi:
        .hibytes song0, song1, song2, song3, song4, song5, song6, song7, song8, song9
pat0:   ; pew
        .byte $01, $04, $64, $4c, $80, $ff, $80
pat1:   ; boom
        .byte $02, $05, $65, $30, $81, $ff, $80
pat2:   ; cannon
        .byte $02, $06, $66, $3e, $82, $ff, $80
pat3:   ; shed lead 1
        .byte $12, $20, $60, $37, $80, $3c, $80, $3b, $80, $37, $80, $39, $80, $3c, $80, $37
        .byte $81, $ff, $35, $80, $39, $80, $3c, $80, $39, $80, $37, $80, $34, $80, $32, $81
        .byte $ff
pat4:   ; shed bass 1
        .byte $12, $20, $61, $24, $ff, $2b, $ff, $1c, $ff, $23, $ff, $1d, $ff, $24, $ff, $24
        .byte $ff, $2b, $ff, $1d, $ff, $24, $ff, $75, $05, $24, $ff, $2b, $ff, $1f, $ff, $26
        .byte $ff
pat5:   ; shed lead 2
        .byte $12, $20, $60, $37, $80, $3c, $80, $3e, $80, $40, $80, $41, $80, $40, $3e, $3c
        .byte $81, $ff, $39, $80, $3c, $80, $3b, $80, $37, $80, $3c, $84, $ff, $ff
pat6:   ; shed bass 2
        .byte $12, $20, $61, $24, $ff, $2b, $ff, $1f, $ff, $26, $ff, $1d, $ff, $24, $ff, $21
        .byte $ff, $28, $ff, $1d, $ff, $24, $ff, $1f, $ff, $26, $ff, $24, $ff, $2b, $ff, $75
        .byte $05
pat7:   ; lamps lead 1
        .byte $06, $10, $85, $69, $1c, $84, $1c, $80, $23, $80
pat8:   ; lamps bass 1
        .byte $06, $10, $6a, $28, $80, $34, $28, $80, $28, $2f, $80, $28, $34, $80, $28, $80
        .byte $2f, $34, $80
pat9:   ; lamps drums 1
        .byte $06, $10, $62, $24, $80, $68, $54, $80, $77, $07
pat10:   ; lamps bass 3
        .byte $06, $10, $6a, $24, $80, $30, $24, $80, $24, $2b, $80, $24, $30, $80, $24, $80
        .byte $2b, $30, $80
pat11:   ; lamps lead 4
        .byte $06, $10, $85, $69, $1c, $82, $23, $80, $1c, $80, $23, $28
pat12:   ; lamps bass 4
        .byte $06, $10, $6a, $26, $80, $32, $26, $80, $26, $2d, $80, $26, $32, $80, $26, $80
        .byte $2d, $32, $80
pat13:   ; lamps drums 4
        .byte $06, $10, $62, $24, $80, $68, $54, $80, $76, $07, $67, $30, $80, $62, $24, $68
        .byte $54
pat14:   ; lamps lead 5
        .byte $06, $10, $60, $3b, $86, $ff, $86
pat15:   ; lamps lead 6
        .byte $06, $10, $60, $40, $86, $ff, $86
pat16:   ; lamps lead 7
        .byte $06, $10, $ff, $86, $60, $3b, $86
pat17:   ; lamps lead 8
        .byte $06, $10, $ff, $86, $60, $37, $86
pat18:   ; gravel lead 1
        .byte $06, $10, $69, $21, $81, $28, $81, $21, $80, $28, $81, $21, $81, $2d, $80
pat19:   ; gravel bass 1
        .byte $06, $10, $6a, $2d, $2d, $80, $39, $2d, $80, $2d, $2d, $80, $39, $2d, $80, $34
        .byte $80, $39, $80
pat20:   ; gravel drums 1
        .byte $06, $10, $62, $24, $80, $63, $54, $80, $67, $30, $80, $63, $54, $80, $75, $0d
pat21:   ; gravel bass 2
        .byte $06, $10, $6a, $29, $29, $80, $35, $29, $80, $29, $29, $80, $35, $29, $80, $30
        .byte $80, $35, $80
pat22:   ; gravel bass 3
        .byte $06, $10, $6a, $24, $24, $80, $30, $24, $80, $24, $24, $80, $30, $24, $80, $2b
        .byte $80, $30, $80
pat23:   ; gravel lead 4
        .byte $06, $10, $69, $21, $81, $28, $81, $21, $80, $28, $80, $2d, $2d, $28, $80, $21
        .byte $80
pat24:   ; gravel bass 4
        .byte $06, $10, $6a, $2b, $2b, $80, $37, $2b, $80, $2b, $2b, $80, $37, $2b, $80, $32
        .byte $80, $37, $80
pat25:   ; gravel drums 4
        .byte $06, $10, $62, $24, $80, $63, $54, $80, $67, $30, $80, $63, $54, $80, $62, $24
        .byte $80, $24, $80, $67, $30, $80, $63, $54, $80
pat26:   ; gravel lead 5
        .byte $06, $10, $60, $39, $86, $ff, $86
pat27:   ; gravel lead 6
        .byte $06, $10, $60, $3e, $86, $ff, $86
pat28:   ; gravel lead 7
        .byte $06, $10, $ff, $86, $60, $41, $86
pat29:   ; gravel lead 8
        .byte $06, $10, $ff, $86, $60, $3c, $86
pat30:   ; gates lead 1
        .byte $06, $10, $69, $21, $81, $21, $81, $76, $03, $28, $80, $28, $80
pat31:   ; gates bass 1
        .byte $06, $10, $80, $6a, $2d, $39, $80, $2d, $2d, $80, $39, $80, $2d, $75, $04, $34
        .byte $80, $39
pat32:   ; gates bass 3
        .byte $06, $10, $80, $6a, $29, $35, $80, $29, $29, $80, $35, $80, $29, $75, $04, $30
        .byte $80, $35
pat33:   ; gates lead 4
        .byte $06, $10, $69, $21, $81, $21, $81, $76, $03, $28, $80, $2d, $80
pat34:   ; gates bass 4
        .byte $06, $10, $80, $6a, $2b, $37, $80, $2b, $2b, $80, $37, $80, $2b, $75, $04, $32
        .byte $80, $37
pat35:   ; gates drums 4
        .byte $06, $10, $62, $24, $80, $63, $54, $80, $67, $30, $80, $63, $54, $80, $62, $24
        .byte $80, $63, $54, $80, $67, $30, $80, $62, $24, $24
pat36:   ; gates lead 8
        .byte $06, $10, $ff, $86, $60, $39, $86
pat37:   ; lake lead 1
        .byte $06, $10, $83, $69, $2b, $86, $24, $82
pat38:   ; lake bass 1
        .byte $06, $10, $6a, $24, $81, $2b, $81, $30, $81, $2b, $81, $24, $80, $30, $80
pat39:   ; lake drums 1
        .byte $06, $10, $62, $24, $80, $63, $54, $80, $62, $24, $80, $76, $07, $68, $54, $80
pat40:   ; lake bass 2
        .byte $06, $10, $6a, $2b, $81, $32, $81, $37, $81, $32, $81, $2b, $80, $37, $80
pat41:   ; lake bass 3
        .byte $06, $10, $6a, $2d, $81, $34, $81, $39, $81, $34, $81, $2d, $80, $39, $80
pat42:   ; lake lead 4
        .byte $06, $10, $83, $69, $2b, $84, $30, $80, $24, $82
pat43:   ; lake bass 4
        .byte $06, $10, $6a, $28, $81, $2f, $81, $34, $81, $2f, $81, $28, $80, $34, $80
pat44:   ; lake drums 4
        .byte $06, $10, $62, $24, $80, $63, $54, $80, $62, $24, $80, $76, $07, $68, $54, $62
        .byte $24
pat45:   ; lake lead 6
        .byte $06, $10, $60, $43, $86, $ff, $86
pat46:   ; lake lead 7
        .byte $06, $10, $ff, $86, $60, $3e, $86
pat47:   ; lake lead 8
        .byte $06, $10, $ff, $8e
pat48:   ; narrows lead 1
        .byte $06, $10, $69, $1c, $80, $1c, $23, $81, $1c, $80, $1c, $80, $1c, $23, $81, $28
        .byte $80
pat49:   ; narrows bass 1
        .byte $06, $10, $6a, $28, $28, $34, $28, $80, $28, $75, $06, $34, $28, $28, $2f, $34
pat50:   ; narrows bass 2
        .byte $06, $10, $6a, $29, $29, $35, $29, $80, $29, $75, $06, $35, $29, $29, $30, $35
pat51:   ; narrows lead 4
        .byte $06, $10, $69, $1c, $80, $1c, $23, $81, $1c, $80, $1c, $80, $1c, $23, $23, $80
        .byte $28, $28
pat52:   ; narrows bass 4
        .byte $06, $10, $6a, $26, $26, $32, $26, $80, $26, $75, $06, $32, $26, $26, $2d, $32
pat53:   ; narrows drums 4
        .byte $06, $10, $62, $24, $80, $63, $54, $80, $67, $30, $80, $63, $54, $80, $62, $24
        .byte $80, $24, $80, $67, $30, $63, $54, $62, $24, $63, $54
pat54:   ; narrows lead 5
        .byte $06, $10, $60, $34, $86, $ff, $86
pat55:   ; narrows lead 6
        .byte $06, $10, $60, $35, $86, $ff, $86
pat56:   ; narrows lead 7
        .byte $06, $10, $ff, $86, $60, $35, $86
pat57:   ; dust lead 1
        .byte $06, $10, $81, $69, $1c, $81, $23, $83, $28, $81, $1c, $81
pat58:   ; dust bass 1
        .byte $06, $10, $6a, $28, $82, $34, $80, $28, $81, $28, $81, $2f, $80, $34, $80
pat59:   ; dust drums 1
        .byte $06, $10, $62, $24, $80, $63, $54, $80, $67, $30, $80, $62, $24, $80, $63, $54
        .byte $80, $62, $24, $80, $67, $30, $80, $63, $54, $80
pat60:   ; dust bass 3
        .byte $06, $10, $6a, $2d, $82, $39, $80, $2d, $81, $2d, $81, $34, $80, $39, $80
pat61:   ; dust lead 4
        .byte $06, $10, $81, $69, $1c, $81, $23, $83, $28, $81, $1c, $23, $28
pat62:   ; dust bass 4
        .byte $06, $10, $6a, $23, $82, $2f, $80, $23, $81, $23, $81, $2a, $80, $2f, $80
pat63:   ; dust drums 4
        .byte $06, $10, $62, $24, $80, $63, $54, $80, $67, $30, $80, $62, $24, $80, $63, $54
        .byte $80, $62, $24, $80, $67, $30, $80, $68, $54, $62, $24
pat64:   ; dust lead 6
        .byte $06, $10, $87, $ff, $86
pat65:   ; dust lead 7
        .byte $06, $10, $ff, $86, $60, $43, $86
pat66:   ; dust lead 8
        .byte $06, $10, $ff, $86, $60, $42, $86
pat67:   ; round lead 1
        .byte $06, $10, $69, $1c, $80, $23, $80, $28, $80, $23, $80, $1c, $80, $23, $80, $28
        .byte $80, $23, $80
pat68:   ; round bass 1
        .byte $06, $10, $6a, $28, $34, $80, $28, $34, $77, $04, $2f, $34
pat69:   ; round drums 1
        .byte $06, $10, $62, $24, $80, $68, $54, $80, $67, $30, $80, $68, $54, $80, $75, $0d
pat70:   ; round bass 2
        .byte $06, $10, $6a, $2d, $39, $80, $2d, $39, $77, $04, $34, $39
pat71:   ; round bass 3
        .byte $06, $10, $6a, $26, $32, $80, $26, $32, $77, $04, $2d, $32
pat72:   ; round lead 4
        .byte $06, $10, $69, $1c, $80, $23, $80, $28, $80, $23, $80, $1c, $80, $23, $80, $28
        .byte $28, $23, $23
pat73:   ; round bass 4
        .byte $06, $10, $6a, $2b, $37, $80, $2b, $37, $77, $04, $32, $37
pat74:   ; round drums 4
        .byte $06, $10, $62, $24, $80, $68, $54, $80, $67, $30, $80, $68, $54, $80, $62, $24
        .byte $80, $68, $54, $80, $67, $30, $80, $62, $24, $24
pat75:   ; round lead 8
        .byte $06, $10, $ff, $86, $60, $45, $86
pat76:   ; homeward lead 1
        .byte $06, $10, $81, $69, $26, $82, $26, $82, $26, $80, $1f, $80, $2b, $80
pat77:   ; homeward bass 1
        .byte $06, $10, $6a, $2b, $80, $37, $80, $32, $37, $80, $2b, $80, $37, $2b, $80, $32
        .byte $80, $37, $2b
pat78:   ; homeward bass 2
        .byte $06, $10, $6a, $28, $80, $34, $80, $2f, $34, $80, $28, $80, $34, $28, $80, $2f
        .byte $80, $34, $28
pat79:   ; homeward bass 3
        .byte $06, $10, $6a, $24, $80, $30, $80, $2b, $30, $80, $24, $80, $30, $24, $80, $2b
        .byte $80, $30, $24
pat80:   ; homeward lead 4
        .byte $06, $10, $81, $69, $26, $82, $26, $82, $26, $80, $1f, $26, $2b, $2b
pat81:   ; homeward bass 4
        .byte $06, $10, $6a, $26, $80, $32, $80, $2d, $32, $80, $26, $80, $32, $26, $80, $2d
        .byte $80, $32, $26
pat82:   ; homeward drums 4
        .byte $06, $10, $62, $24, $80, $68, $54, $80, $67, $30, $80, $68, $54, $80, $62, $24
        .byte $80, $24, $80, $67, $30, $63, $54, $62, $24, $80
pat83:   ; homeward lead 7
        .byte $06, $10, $ff, $86, $60, $40, $86
pat84:   ; fair lead 1
        .byte $05, $10, $69, $30, $80, $24, $80, $30, $76, $05, $30, $24, $80
pat85:   ; fair bass 1
        .byte $05, $10, $6a, $24, $80, $30, $30, $80, $30, $24, $80, $30, $80, $24, $30, $80
        .byte $30, $2b, $30
pat86:   ; fair drums 1
        .byte $05, $10, $62, $24, $80, $63, $54, $80, $67, $30, $80, $63, $54, $80, $75, $0d
pat87:   ; fair bass 2
        .byte $05, $10, $6a, $29, $80, $35, $35, $80, $35, $29, $80, $35, $80, $29, $35, $80
        .byte $35, $30, $35
pat88:   ; fair bass 3
        .byte $05, $10, $6a, $2b, $80, $37, $37, $80, $37, $2b, $80, $37, $80, $2b, $37, $80
        .byte $37, $32, $37
pat89:   ; fair lead 4
        .byte $05, $10, $69, $30, $80, $24, $80, $30, $80, $24, $80, $30, $30, $24, $75, $05
        .byte $24
pat90:   ; fair drums 4
        .byte $05, $10, $62, $24, $80, $63, $54, $80, $67, $30, $80, $63, $54, $80, $62, $24
        .byte $80, $63, $54, $80, $67, $30, $80, $30, $80
pat91:   ; fair lead 5
        .byte $05, $10, $60, $37, $86, $ff, $86
pat92:   ; fair lead 6
        .byte $05, $10, $60, $3c, $86, $ff, $86
pat93:   ; fair lead 7
        .byte $05, $10, $ff, $86, $60, $39, $86
pat94:   ; fair lead 8
        .byte $05, $10, $ff, $86, $60, $41, $86
pat95:   ; star
        .byte $02, $06, $60, $54, $51, $4d, $4a, $ff, $80
pat96:   ; caught
        .byte $02, $06, $60, $48, $4c, $4f, $54, $ff, $80
song0:  ; shed
        .byte $02, $00, $03, $04, $ff, $05, $06, $ff
song1:  ; lamps
        .byte $08, $00, $07, $08, $09, $07, $08, $09, $07, $0a, $09, $0b, $0c, $0d, $0e, $08
        .byte $09, $0f, $08, $09, $10, $0a, $09, $11, $0c, $0d
song2:  ; gravel
        .byte $08, $00, $12, $13, $14, $12, $15, $14, $12, $16, $14, $17, $18, $19, $1a, $13
        .byte $14, $1b, $15, $14, $1c, $16, $14, $1d, $18, $19
song3:  ; gates
        .byte $08, $00, $1e, $1f, $14, $1e, $1f, $14, $1e, $20, $14, $21, $22, $23, $0f, $1f
        .byte $14, $1b, $1f, $14, $1d, $20, $14, $24, $22, $23
song4:  ; lake
        .byte $08, $00, $25, $26, $27, $25, $28, $27, $25, $29, $27, $2a, $2b, $2c, $0f, $26
        .byte $27, $2d, $28, $27, $2e, $29, $27, $2f, $2b, $2c
song5:  ; narrows
        .byte $08, $00, $30, $31, $14, $30, $32, $14, $30, $31, $14, $33, $34, $35, $36, $31
        .byte $14, $37, $32, $14, $38, $31, $14, $24, $34, $35
song6:  ; dust
        .byte $08, $00, $39, $3a, $3b, $39, $3a, $3b, $39, $3c, $3b, $3d, $3e, $3f, $0e, $3a
        .byte $3b, $40, $3a, $3b, $41, $3c, $3b, $42, $3e, $3f
song7:  ; round
        .byte $08, $00, $43, $44, $45, $43, $46, $45, $43, $47, $45, $48, $49, $4a, $0e, $44
        .byte $45, $2d, $46, $45, $1d, $47, $45, $4b, $49, $4a
song8:  ; homeward
        .byte $08, $00, $4c, $4d, $45, $4c, $4e, $45, $4c, $4f, $45, $50, $51, $52, $1b, $4d
        .byte $45, $0e, $4e, $45, $53, $4f, $45, $2e, $51, $52
song9:  ; fair
        .byte $08, $00, $54, $55, $56, $54, $57, $56, $54, $58, $56, $59, $55, $5a, $5b, $55
        .byte $56, $5c, $57, $56, $5d, $58, $56, $5e, $55, $5a

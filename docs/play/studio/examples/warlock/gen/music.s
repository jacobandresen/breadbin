; gen/music.s - written by the Breadbin Studio from assets/music.json.
; Edit the music in the MUSIC editor: this file is made again on every build.
        .export bbs_ins_wave, bbs_ins_ad, bbs_ins_sr, bbs_ins_pw, bbs_ins_pwm
        .export bbs_ins_vib, bbs_ins_arp, bbs_ins_slide, bbs_ins_flags
        .export bbs_pat_lo, bbs_pat_hi, bbs_song_lo, bbs_song_hi, bbs_song_count
        .segment "RODATA"
bbs_ins_wave:
        .byte $20, $20, $40, $10, $80, $10, $40, $10, $10, $10, $80, $10
bbs_ins_ad:
        .byte $39, $07, $05, $08, $09, $09, $28, $99, $99, $09, $05, $0b
bbs_ins_sr:
        .byte $76, $23, $02, $66, $05, $06, $85, $99, $99, $04, $03, $0a
bbs_ins_pw:
        .byte $08, $08, $04, $08, $08, $08, $05, $08, $08, $08, $08, $08
bbs_ins_pwm:
        .byte $00, $00, $00, $00, $00, $00, $01, $00, $00, $00, $00, $00
bbs_ins_vib:
        .byte $03, $00, $00, $04, $00, $00, $02, $00, $00, $00, $00, $00
bbs_ins_arp:
        .byte $00, $00, $00, $37, $00, $00, $00, $37, $47, $00, $00, $cf
bbs_ins_slide:
        .byte $00, $00, $e2, $0c, $00, $00, $00, $00, $00, $f6, $00, $00
bbs_ins_flags:
        .byte $00, $00, $00, $00, $00, $00, $00, $00, $00, $01, $00, $01
bbs_pat_lo:
        .lobytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21, pat22, pat23, pat24, pat25, pat26, pat27, pat28, pat29, pat30, pat31, pat32, pat33, pat34, pat35, pat36, pat37, pat38, pat39, pat40, pat41, pat42, pat43, pat44, pat45, pat46, pat47, pat48, pat49, pat50, pat51, pat52, pat53, pat54, pat55, pat56, pat57, pat58, pat59, pat60, pat61, pat62, pat63, pat64, pat65, pat66, pat67, pat68, pat69, pat70, pat71, pat72, pat73, pat74, pat75, pat76, pat77, pat78, pat79, pat80, pat81, pat82, pat83, pat84, pat85, pat86, pat87, pat88, pat89, pat90, pat91, pat92, pat93, pat94, pat95, pat96, pat97, pat98, pat99, pat100
bbs_pat_hi:
        .hibytes pat0, pat1, pat2, pat3, pat4, pat5, pat6, pat7, pat8, pat9, pat10, pat11, pat12, pat13, pat14, pat15, pat16, pat17, pat18, pat19, pat20, pat21, pat22, pat23, pat24, pat25, pat26, pat27, pat28, pat29, pat30, pat31, pat32, pat33, pat34, pat35, pat36, pat37, pat38, pat39, pat40, pat41, pat42, pat43, pat44, pat45, pat46, pat47, pat48, pat49, pat50, pat51, pat52, pat53, pat54, pat55, pat56, pat57, pat58, pat59, pat60, pat61, pat62, pat63, pat64, pat65, pat66, pat67, pat68, pat69, pat70, pat71, pat72, pat73, pat74, pat75, pat76, pat77, pat78, pat79, pat80, pat81, pat82, pat83, pat84, pat85, pat86, pat87, pat88, pat89, pat90, pat91, pat92, pat93, pat94, pat95, pat96, pat97, pat98, pat99, pat100
bbs_song_count:
        .byte 4
bbs_song_lo:
        .lobytes song0, song1, song2, song3
bbs_song_hi:
        .hibytes song0, song1, song2, song3
pat0:   ; bolt
        .byte $01, $04, $62, $4c, $80, $ff, $80
pat1:   ; reveal
        .byte $02, $06, $63, $3e, $41, $45, $4a, $ff, $80
pat2:   ; boom
        .byte $02, $05, $64, $30, $81, $ff, $80
pat3:   ; rune
        .byte $02, $05, $63, $45, $4a, $4d, $ff, $80
pat4:   ; theme lead 1
        .byte $0f, $08, $66, $26, $80, $2d, $80, $2d, $81, $2b
pat5:   ; theme bass 1
        .byte $0a, $0c, $65, $26, $2d, $32, $35, $32, $2d, $26, $2d, $32, $35, $32, $2d
pat6:   ; theme drums 1
        .byte $0a, $0c, $6b, $26, $84, $69, $1f, $84
pat7:   ; theme lead 2
        .byte $0f, $08, $66, $29, $82, $2e, $82
pat8:   ; theme bass 2
        .byte $0a, $0c, $65, $22, $29, $2e, $32, $2e, $29, $22, $29, $2e, $32, $2e, $29
pat9:   ; theme drums 2
        .byte $0a, $0c, $69, $1a, $84, $1f, $84
pat10:   ; theme lead 3
        .byte $0f, $08, $66, $2d, $81, $2b, $29, $80, $28, $80
pat11:   ; theme bass 3
        .byte $0a, $0c, $65, $24, $2b, $30, $34, $30, $2b, $24, $2b, $30, $34, $30, $2b
pat12:   ; theme lead 4
        .byte $0f, $08, $66, $2d, $86
pat13:   ; theme bass 4
        .byte $0a, $0c, $65, $21, $28, $2d, $31, $2d, $28, $21, $28, $2d, $31, $2d, $28
pat14:   ; theme drums 4
        .byte $0a, $0c, $69, $1a, $84, $1f, $81, $1f, $1f, $1f
pat15:   ; theme lead 5
        .byte $0f, $08, $66, $26, $80, $2d, $80, $32, $81, $30
pat16:   ; theme lead 6
        .byte $0f, $08, $66, $2e, $82, $32, $82
pat17:   ; theme lead 7
        .byte $0f, $08, $66, $30, $80, $2e, $80, $2d, $80, $2b, $80
pat18:   ; theme bass 7
        .byte $0a, $0c, $65, $1f, $26, $2b, $2e, $2b, $26, $1f, $26, $2b, $2e, $2b, $26
pat19:   ; theme lead 8
        .byte $0f, $08, $66, $2d, $82, $31, $82
pat20:   ; theme lead 9
        .byte $0f, $08, $66, $3e, $82, $41, $82
pat21:   ; theme lead 10
        .byte $0f, $08, $66, $40, $81, $3e, $3c, $82
pat22:   ; theme bass 10
        .byte $0a, $0c, $65, $1d, $24, $29, $2d, $29, $24, $1d, $24, $29, $2d, $29, $24
pat23:   ; theme drums 10
        .byte $0a, $0c, $69, $1a, $81, $6a, $3c, $81, $69, $1f, $81, $6a, $3c, $81
pat24:   ; theme lead 11
        .byte $0f, $08, $66, $3a, $80, $3c, $80, $3e, $80, $43, $80
pat25:   ; theme lead 12
        .byte $0f, $08, $66, $41, $82, $40, $82
pat26:   ; theme drums 12
        .byte $0a, $0c, $69, $1a, $81, $6a, $3c, $81, $69, $1f, $81, $1f, $1f, $1f
pat27:   ; theme lead 13
        .byte $0f, $08, $66, $3e, $80, $45, $80, $45, $81, $43
pat28:   ; theme lead 14
        .byte $0f, $08, $66, $41, $82, $46, $82
pat29:   ; theme lead 15
        .byte $0f, $08, $66, $45, $81, $43, $41, $80, $40, $80
pat30:   ; theme lead 16
        .byte $0f, $08, $66, $3e, $86
pat31:   ; theme lead 17
        .byte $0f, $08, $66, $32, $86
pat32:   ; theme bass 17
        .byte $1e, $04, $65, $26, $2d, $27, $2d
pat33:   ; theme drums 17
        .byte $0a, $0c, $6b, $26, $8a
pat34:   ; theme lead 18
        .byte $0f, $08, $66, $33, $86
pat35:   ; theme drums 18
        .byte $0a, $0c, $69, $1a, $8a
pat36:   ; theme lead 20
        .byte $0f, $08, $66, $30, $86
pat37:   ; theme lead 21
        .byte $0f, $08, $66, $32, $82, $33, $82
pat38:   ; theme lead 22
        .byte $0f, $08, $66, $35, $86
pat39:   ; theme drums 24
        .byte $0a, $0c, $69, $1a, $1f, $1a, $1f, $78, $03
pat40:   ; dungeon lead 1
        .byte $13, $0c, $67, $26, $85, $65, $32, $39, $3e, $41, $80
pat41:   ; dungeon bass 1
        .byte $13, $0c, $61, $1a, $21, $26, $1d, $21, $1a, $1a, $21, $26, $1d, $21, $1a
pat42:   ; dungeon drums 1
        .byte $13, $0c, $6b, $26, $84, $69, $1a, $82, $1f, $80
pat43:   ; dungeon drums 2
        .byte $13, $0c, $69, $1a, $84, $1a, $82, $1f, $1f
pat44:   ; dungeon lead 3
        .byte $13, $0c, $68, $22, $85, $65, $2e, $35, $3a, $3d, $80
pat45:   ; dungeon bass 3
        .byte $13, $0c, $61, $16, $1d, $22, $19, $1d, $16, $16, $1d, $22, $19, $1d, $16
pat46:   ; dungeon drums 3
        .byte $13, $0c, $69, $1a, $84, $1a, $82, $1f, $80
pat47:   ; dungeon lead 5
        .byte $13, $0c, $67, $1f, $85, $65, $2b, $32, $37, $3a, $80
pat48:   ; dungeon bass 5
        .byte $13, $0c, $61, $13, $1a, $1f, $16, $1a, $13, $13, $1a, $1f, $16, $1a, $13
pat49:   ; dungeon lead 6
        .byte $13, $0c, $68, $21, $85, $65, $2d, $34, $39, $3c, $80
pat50:   ; dungeon bass 6
        .byte $13, $0c, $61, $15, $1c, $21, $18, $1c, $15, $15, $1c, $21, $18, $1c, $15
pat51:   ; dungeon lead 8
        .byte $13, $0c, $68, $24, $85, $65, $30, $37, $3c, $3f, $80
pat52:   ; dungeon bass 8
        .byte $13, $0c, $61, $18, $1f, $24, $1b, $1f, $18, $18, $1f, $24, $1b, $1f, $18
pat53:   ; dungeon lead 9
        .byte $13, $0c, $60, $32, $81, $39, $81, $39, $82, $37, $80
pat54:   ; dungeon lead 10
        .byte $13, $0c, $60, $35, $84, $3a, $84
pat55:   ; dungeon lead 11
        .byte $13, $0c, $60, $39, $82, $37, $80, $35, $81, $34, $81
pat56:   ; dungeon lead 12
        .byte $13, $0c, $60, $32, $8a
pat57:   ; dungeon lead 13
        .byte $13, $0c, $67, $1f, $8a
pat58:   ; dungeon lead 14
        .byte $13, $0c, $68, $21, $8a
pat59:   ; dungeon lead 15
        .byte $13, $0c, $67, $26, $8a
pat60:   ; dungeon lead 16
        .byte $13, $0c, $68, $24, $8a
pat61:   ; tower lead 1
        .byte $06, $10, $60, $3e, $8e
pat62:   ; tower bass 1
        .byte $06, $10, $61, $1a, $1a, $26, $1a, $21, $1a, $26, $1a, $1a, $1a, $26, $1a, $1d
        .byte $1a, $21, $26
pat63:   ; tower drums 1
        .byte $06, $10, $69, $1a, $82, $6a, $3c, $80, $69, $1f, $80, $1a, $82, $6a, $3c, $82
pat64:   ; tower lead 2
        .byte $06, $10, $60, $3d, $86, $3e, $86
pat65:   ; tower lead 3
        .byte $06, $10, $60, $41, $8e
pat66:   ; tower bass 3
        .byte $06, $10, $61, $16, $16, $22, $16, $1d, $16, $22, $16, $16, $16, $22, $16, $19
        .byte $16, $1d, $22
pat67:   ; tower lead 4
        .byte $06, $10, $60, $40, $8e
pat68:   ; tower bass 4
        .byte $06, $10, $61, $18, $18, $24, $18, $1f, $18, $24, $18, $18, $18, $24, $18, $1b
        .byte $18, $1f, $24
pat69:   ; tower drums 4
        .byte $06, $10, $69, $1a, $82, $6a, $3c, $80, $69, $1f, $80, $1a, $82, $1f, $77, $02
pat70:   ; tower lead 5
        .byte $06, $10, $60, $3e, $86, $3c, $86
pat71:   ; tower lead 6
        .byte $06, $10, $60, $3a, $8e
pat72:   ; tower lead 7
        .byte $06, $10, $60, $39, $8e
pat73:   ; tower bass 7
        .byte $06, $10, $61, $1d, $1d, $29, $1d, $24, $1d, $29, $1d, $1d, $1d, $29, $1d, $20
        .byte $1d, $24, $29
pat74:   ; tower lead 8
        .byte $06, $10, $8f
pat75:   ; tower bass 8
        .byte $06, $10, $61, $1c, $1c, $28, $1c, $23, $1c, $28, $1c, $1c, $1c, $28, $1c, $1f
        .byte $1c, $23, $28
pat76:   ; tower lead 10
        .byte $06, $10, $60, $41, $86, $43, $86
pat77:   ; tower lead 11
        .byte $06, $10, $60, $45, $8e
pat78:   ; tower lead 12
        .byte $06, $10, $60, $46, $8e
pat79:   ; tower lead 13
        .byte $06, $10, $60, $45, $86, $41, $86
pat80:   ; tower bass 13
        .byte $06, $10, $61, $13, $13, $1f, $13, $1a, $13, $1f, $13, $13, $13, $1f, $13, $16
        .byte $13, $1a, $1f
pat81:   ; tower bass 14
        .byte $06, $10, $61, $15, $15, $21, $15, $1c, $15, $21, $15, $15, $15, $21, $15, $18
        .byte $15, $1c, $21
pat82:   ; tower bass 16
        .byte $06, $10, $61, $19, $19, $25, $19, $20, $19, $25, $19, $19, $19, $25, $19, $1c
        .byte $19, $20, $25
pat83:   ; depths lead 1
        .byte $0a, $0c, $60, $26, $8a
pat84:   ; depths bass 1
        .byte $0a, $0c, $61, $1a, $1a, $1b, $1a, $1a, $21, $1a, $1b, $1a, $26, $21, $1b
pat85:   ; depths drums 1
        .byte $0a, $0c, $6b, $26, $81, $6a, $3c, $82, $69, $1f, $80, $6a, $3c, $80, $3c
pat86:   ; depths lead 2
        .byte $0a, $0c, $60, $2d, $8a
pat87:   ; depths drums 2
        .byte $0a, $0c, $69, $1a, $81, $6a, $3c, $82, $69, $1f, $80, $6a, $3c, $80, $3c
pat88:   ; depths bass 3
        .byte $0a, $0c, $61, $1b, $1b, $1c, $1b, $1b, $22, $1b, $1c, $1b, $27, $22, $1c
pat89:   ; depths lead 4
        .byte $0a, $0c, $85, $60, $2b, $84
pat90:   ; depths lead 5
        .byte $0a, $0c, $60, $29, $8a
pat91:   ; depths lead 6
        .byte $0a, $0c, $8b
pat92:   ; depths lead 7
        .byte $0a, $0c, $60, $2e, $8a
pat93:   ; depths bass 7
        .byte $0a, $0c, $61, $18, $18, $19, $18, $18, $1f, $18, $19, $18, $24, $1f, $19
pat94:   ; depths bass 8
        .byte $0a, $0c, $61, $16, $16, $17, $16, $16, $1d, $16, $17, $16, $22, $1d, $17
pat95:   ; depths lead 12
        .byte $0a, $0c, $60, $28, $8a
pat96:   ; depths lead 13
        .byte $0a, $0c, $60, $27, $8a
pat97:   ; depths bass 13
        .byte $0a, $0c, $61, $1d, $1d, $1e, $1d, $1d, $24, $1d, $1e, $1d, $29, $24, $1e
pat98:   ; depths bass 15
        .byte $0a, $0c, $61, $19, $19, $1a, $19, $19, $20, $19, $1a, $19, $25, $20, $1a
pat99:   ; light
        .byte $03, $05, $65, $45, $4a, $80, $ff, $80
pat100:   ; open
        .byte $04, $0b, $65, $32, $39, $3e, $40, $42, $45, $4a, $81, $ff, $80
song0:  ; theme
        .byte $18, $00, $04, $05, $06, $07, $08, $09, $0a, $0b, $09, $0c, $0d, $0e, $0f, $05
        .byte $09, $10, $08, $09, $11, $12, $09, $13, $0d, $0e, $14, $08, $06, $15, $16, $17
        .byte $18, $12, $17, $19, $0d, $1a, $1b, $05, $17, $1c, $08, $17, $1d, $0d, $17, $1e
        .byte $05, $1a, $1f, $20, $21, $22, $20, $23, $1f, $20, $21, $24, $20, $23, $25, $20
        .byte $21, $26, $20, $23, $22, $20, $21, $1f, $20, $27
song1:  ; dungeon
        .byte $10, $00, $28, $29, $2a, $28, $29, $2b, $2c, $2d, $2e, $2c, $2d, $2b, $2f, $30
        .byte $2a, $31, $32, $2b, $28, $29, $2e, $33, $34, $2b, $35, $29, $2a, $36, $29, $2b
        .byte $37, $2d, $2e, $38, $2d, $2b, $39, $30, $2a, $3a, $32, $2b, $3b, $29, $2e, $3c
        .byte $34, $2b
song2:  ; tower
        .byte $10, $00, $3d, $3e, $3f, $40, $3e, $3f, $41, $42, $3f, $43, $44, $45, $46, $3e
        .byte $3f, $47, $3e, $3f, $48, $49, $3f, $4a, $4b, $45, $3d, $3e, $3f, $4c, $3e, $3f
        .byte $4d, $42, $3f, $4e, $44, $45, $4f, $50, $3f, $43, $51, $3f, $3d, $3e, $3f, $4a
        .byte $52, $45
song3:  ; depths
        .byte $10, $00, $53, $54, $55, $56, $54, $57, $56, $58, $57, $59, $54, $57, $5a, $54
        .byte $57, $5b, $54, $57, $5c, $5d, $57, $5b, $5e, $57, $56, $54, $55, $59, $54, $57
        .byte $5a, $58, $57, $5f, $54, $57, $60, $61, $57, $5b, $58, $57, $53, $62, $57, $5b
        .byte $54, $57

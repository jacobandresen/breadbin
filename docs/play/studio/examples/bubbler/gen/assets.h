/* gen/assets.h - written by the Breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* assets/sprites.json: sprite images, for bb_spr() */
#define SPR_BUB_STAND            0
#define SPR_BUB_STAND_FLIP       1
#define SPR_BUB_WALK             2
#define SPR_BUB_WALK_FLIP        3
#define SPR_BUB_JUMP             4
#define SPR_BUB_JUMP_FLIP        5
#define SPR_BUB_BLOW             6
#define SPR_BUB_BLOW_FLIP        7
#define SPR_BARE_STAND           8
#define SPR_BARE_STAND_FLIP      9
#define SPR_BARE_WALK            10
#define SPR_BARE_WALK_FLIP       11
#define SPR_BARE_JUMP            12
#define SPR_BARE_JUMP_FLIP       13
#define SPR_BARE_BLOW            14
#define SPR_BARE_BLOW_FLIP       15
#define SPR_BUB_HURT             16
#define SPR_BUB_HURT_FLIP        17
#define SPR_BUBBLE               18
#define SPR_BUBBLE_POP           19
#define SPR_OWL                  20
#define SPR_OWL_STEP             21
#define SPR_BUNNY                22
#define SPR_BUNNY_FLIP           23
#define SPR_GHOST                24
#define SPR_GHOST_FLIP           25
#define SPR_TRAPPED              26
#define SPR_TRAPPED_WOBBLE       27
#define SPR_TRAPPED_BUNNY        28
#define SPR_TRAPPED_BUNNY_WOBBLE 29
#define SPR_TRAPPED_GHOST        30
#define SPR_TRAPPED_GHOST_WOBBLE 31
#define SPR_BONBON               32
#define SPR_LOLLIPOP             33
#define SPR_DONUT                34
#define SPR_CUPCAKE              35
#define SPR_POINTS               36
#define SPR_LETTER_B             37
#define SPR_LETTER_L             38
#define SPR_LETTER_I             39
#define SPR_LETTER_P             40
#define SPR_COUNT                41

/* assets/tiles.json: tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_WALL                    64
#define TILE_WALL_R                  65
#define TILE_DUSK                    66
#define TILE_DUSK_2                  67
#define TILE_DUSK_3                  68
#define TILE_DUSK_4                  69
#define TILE_HUSH                    70
#define TILE_HUFF                    71
#define TILE_COIN                    76
#define TILE_HEART                   77
#define TILE_TITLE_BUBBLE            78
#define TILE_LOGO                    95
#define TILE_EMPTY                   100
#define TILE_LEFT                    102
#define TILE_PLATFORM                104
#define TILE_RIGHT                   106
#define TILE_SLOPE_DOWN_TO_THE_LEFT  108
#define TILE_SLOPE_DOWN_TO_THE_RIGHT 110
#define TILE_SLOPE_FOOT              112
#define TILE_SLOPE_FOOT_2            114
#define TILE_TRAPDOOR                116
#define TILE_TRAP_OPEN               118
#define TILE_PINS                    120
#define TILE_PINS_WARN               122
#define TILE_PINS_UP                 124
#define TILE_WATERFALL_S_TOP         126
#define TILE_WATERFALL               128

/* assets/tiles.json: tile flags, for bb_fget() and bb_flags_at() */
#define FLAG_SOLID 0x01
#define FLAG_WALL  0x02
#define FLAG_FLAG2 0x04
#define FLAG_FLAG3 0x08
#define FLAG_FLAG4 0x10
#define FLAG_FLAG5 0x20
#define FLAG_FLAG6 0x40
#define FLAG_FLAG7 0x80

/* assets/map.json: rooms, for bb_room() */
#define ROOM_TITLE    0
#define ROOM_ROUND_1  1
#define ROOM_ROUND_2  2
#define ROOM_ROUND_3  3
#define ROOM_ROUND_4  4
#define ROOM_ROUND_5  5
#define ROOM_ROUND_6  6
#define ROOM_ROUND_7  7
#define ROOM_ROUND_8  8
#define ROOM_ROUND_9  9
#define ROOM_ROUND_10 10
#define ROOM_ROUND_11 11
#define ROOM_ROUND_12 12
#define ROOM_ROUND_13 13
#define ROOM_ROUND_14 14
#define ROOM_COUNT    15

/* assets/map.json: the rooms' own values, by room */
extern const unsigned char room_walls[15];
extern const unsigned char room_sky[15];
extern const unsigned char room_horizon[15];
extern const unsigned char room_ledges[15];
extern const unsigned char room_tune[15];

/* assets/music.json: songs, for bb_music() */
#define SONG_THEME    0
#define SONG_BOUNCE   1
#define SONG_CASCADE  2
#define SONG_SLIDE    3
#define SONG_CLEVER   4
#define SONG_TECHNO   5
#define SONG_CAROUSEL 6
#define SONG_TIPTOE   7

/* assets/music.json: patterns, for bb_sfx() */
#define SFX_JUMP            0
#define SFX_BLOW            1
#define SFX_CATCH           2
#define SFX_POP             3
#define SFX_YUM             4
#define SFX_OUCH            5
#define SFX_CLEAR           6
#define SFX_THEME_LEAD_1    7
#define SFX_THEME_BASS_1    8
#define SFX_THEME_DRUMS_1   9
#define SFX_THEME_LEAD_2    10
#define SFX_THEME_BASS_2    11
#define SFX_THEME_LEAD_3    12
#define SFX_THEME_BASS_3    13
#define SFX_THEME_LEAD_4    14
#define SFX_THEME_BASS_4    15
#define SFX_BOUNCE_LEAD_1   16
#define SFX_BOUNCE_BASS_1   17
#define SFX_BOUNCE_DRUMS_1  18
#define SFX_BOUNCE_LEAD_2   19
#define SFX_BOUNCE_BASS_2   20
#define SFX_BOUNCE_LEAD_3   21
#define SFX_BOUNCE_BASS_3   22
#define SFX_BOUNCE_LEAD_4   23
#define SFX_BOUNCE_BASS_4   24
#define SFX_CASCADE_LEAD_1  25
#define SFX_CASCADE_BASS_1  26
#define SFX_CASCADE_DRUMS_1 27
#define SFX_CASCADE_LEAD_2  28
#define SFX_CASCADE_BASS_2  29
#define SFX_CASCADE_LEAD_3  30
#define SFX_CASCADE_BASS_3  31
#define SFX_CASCADE_LEAD_4  32
#define SFX_CASCADE_BASS_4  33
#define SFX_SLIDE_LEAD_1    34
#define SFX_SLIDE_BASS_1    35
#define SFX_SLIDE_DRUMS_1   36
#define SFX_SLIDE_LEAD_2    37
#define SFX_SLIDE_BASS_2    38
#define SFX_SLIDE_LEAD_3    39
#define SFX_SLIDE_BASS_3    40
#define SFX_SLIDE_LEAD_4    41
#define SFX_SLIDE_BASS_4    42
#define SFX_CLEVER_LEAD_1   43
#define SFX_CLEVER_BASS_1   44
#define SFX_CLEVER_DRUMS_1  45
#define SFX_CLEVER_LEAD_2   46
#define SFX_CLEVER_BASS_2   47
#define SFX_CLEVER_LEAD_3   48
#define SFX_CLEVER_BASS_3   49
#define SFX_CLEVER_LEAD_4   50
#define SFX_CLEVER_BASS_4   51
#define SFX_TECHNO_LEAD_1   52
#define SFX_TECHNO_BASS_1   53
#define SFX_TECHNO_DRUMS_1  54
#define SFX_TECHNO_LEAD_2   55
#define SFX_TECHNO_BASS_2   56
#define SFX_TECHNO_LEAD_3   57
#define SFX_TECHNO_BASS_3   58
#define SFX_TECHNO_LEAD_4   59
#define SFX_TECHNO_BASS_4   60
#define SFX_THEME_DRUMS_2   61
#define SFX_BOUNCE_DRUMS_2  62
#define SFX_SLIDE_DRUMS_2   63
#define SFX_CAROUSEL_BASS_1 64
#define SFX_CAROUSEL_BASS_2 65
#define SFX_CAROUSEL_BASS_3 66
#define SFX_CAROUSEL_BASS_4 67
#define SFX_CAROUSEL_BASS_5 68
#define SFX_CAROUSEL_BASS_6 69
#define SFX_CAROUSEL_BASS_7 70
#define SFX_CAROUSEL_DRUMS  71
#define SFX_CAROUSEL_LEAD_1 72
#define SFX_CAROUSEL_LEAD_2 73
#define SFX_CAROUSEL_LEAD_3 74
#define SFX_CAROUSEL_LEAD_4 75
#define SFX_CAROUSEL_LEAD_5 76
#define SFX_CAROUSEL_LEAD_6 77
#define SFX_CAROUSEL_LEAD_7 78
#define SFX_CAROUSEL_LEAD_8 79
#define SFX_TIPTOE_BASS_1   80
#define SFX_TIPTOE_BASS_2   81
#define SFX_TIPTOE_BASS_3   82
#define SFX_TIPTOE_BASS_4   83
#define SFX_TIPTOE_DRUMS_1  84
#define SFX_TIPTOE_DRUMS_2  85
#define SFX_TIPTOE_LEAD_1   86
#define SFX_TIPTOE_LEAD_2   87
#define SFX_TIPTOE_LEAD_3   88
#define SFX_TIPTOE_LEAD_4   89
#define SFX_LETTER          90
#define SFX_WORD            91
#define SFX_WHISPER         92
#define SFX_WHISTLE         93

#endif /* ASSETS_H */

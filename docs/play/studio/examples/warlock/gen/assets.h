/* gen/assets.h - written by the Breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* assets/sprites.json: sprite images, for bb_spr() */
#define SPR_WIZARD                       0
#define SPR_WIZARD_UNDER                 1
#define SPR_WIZARD_STEP                  2
#define SPR_WIZARD_STEP_UNDER            3
#define SPR_WIZARD_UP                    4
#define SPR_WIZARD_UP_UNDER              5
#define SPR_WIZARD_UP_STEP               6
#define SPR_WIZARD_UP_STEP_UNDER         7
#define SPR_WIZARD_CAST                  8
#define SPR_WIZARD_CAST_UNDER            9
#define SPR_WIZARD_RIGHT                 10
#define SPR_WIZARD_RIGHT_FLIP            11
#define SPR_WIZARD_RIGHT_UNDER           12
#define SPR_WIZARD_RIGHT_UNDER_FLIP      13
#define SPR_WIZARD_RIGHT_STEP            14
#define SPR_WIZARD_RIGHT_STEP_FLIP       15
#define SPR_WIZARD_RIGHT_STEP_UNDER      16
#define SPR_WIZARD_RIGHT_STEP_UNDER_FLIP 17
#define SPR_WIZARD_RIGHT_CAST            18
#define SPR_WIZARD_RIGHT_CAST_FLIP       19
#define SPR_WIZARD_RIGHT_CAST_UNDER      20
#define SPR_WIZARD_RIGHT_CAST_UNDER_FLIP 21
#define SPR_IMP                          22
#define SPR_IMP_UNDER                    23
#define SPR_IMP_FLAP                     24
#define SPR_IMP_FLAP_UNDER               25
#define SPR_WRAITH                       26
#define SPR_WRAITH_UNDER                 27
#define SPR_WRAITH_DRIFT                 28
#define SPR_WRAITH_DRIFT_UNDER           29
#define SPR_HOUND                        30
#define SPR_HOUND_FLIP                   31
#define SPR_HOUND_UNDER                  32
#define SPR_HOUND_UNDER_FLIP             33
#define SPR_HOUND_RUN                    34
#define SPR_HOUND_RUN_FLIP               35
#define SPR_HOUND_RUN_UNDER              36
#define SPR_HOUND_RUN_UNDER_FLIP         37
#define SPR_HOUND_LEAP                   38
#define SPR_HOUND_LEAP_FLIP              39
#define SPR_HOUND_LEAP_UNDER             40
#define SPR_HOUND_LEAP_UNDER_FLIP        41
#define SPR_GARGOYLE                     42
#define SPR_GARGOYLE_UNDER               43
#define SPR_GARGOYLE_SPREAD              44
#define SPR_GARGOYLE_SPREAD_UNDER        45
#define SPR_WARLOCK                      46
#define SPR_WARLOCK_UNDER                47
#define SPR_WARLOCK_CAST                 48
#define SPR_WARLOCK_CAST_UNDER           49
#define SPR_WHELP                        50
#define SPR_WHELP_FLIP                   51
#define SPR_WHELP_UNDER                  52
#define SPR_WHELP_UNDER_FLIP             53
#define SPR_WHELP_FLAP                   54
#define SPR_WHELP_FLAP_FLIP              55
#define SPR_WHELP_FLAP_UNDER             56
#define SPR_WHELP_FLAP_UNDER_FLIP        57
#define SPR_BOLT                         58
#define SPR_BOLT_TURNED                  59
#define SPR_BURST                        60
#define SPR_BURST_2                      61
#define SPR_BURST_3                      62
#define SPR_POINTS                       63
#define SPR_COUNT                        64

/* assets/tiles.json: tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_LOGO            95
#define TILE_FLOOR           96
#define TILE_DARK_FLOOR      112
#define TILE_LEDGE_LEFT      128
#define TILE_LEDGE_RIGHT     132
#define TILE_BRICKS          136
#define TILE_DARK_BRICKS     138
#define TILE_TORCH           140
#define TILE_BANNER          141
#define TILE_BANNER_END      142
#define TILE_CANDLES         144
#define TILE_CURSED          148
#define TILE_LIT             152
#define TILE_WAY_SHUT        156
#define TILE_WAY_DOWN        160
#define TILE_GATE            164
#define TILE_CIRCLE          168
#define TILE_FLASK           172
#define TILE_BONES           176
#define TILE_SKULL           178
#define TILE_EDGE            186
#define TILE_FRAME_TOP_LEFT  188
#define TILE_FRAME_TOP       189
#define TILE_FRAME_TOP_RIGHT 190
#define TILE_FRAME_LEFT      191
#define TILE_FRAME_RIGHT     192
#define TILE_FRAME_LOW_LEFT  193
#define TILE_FRAME_LOW       194
#define TILE_FRAME_LOW_RIGHT 195
#define TILE_HAT             196
#define TILE_IMP             198
#define TILE_SLAB            199
#define TILE_HEART           200
#define TILE_COIN            201
#define TILE_ORB             202
#define TILE_MAP_WALL        203
#define TILE_MAP_STONE       204
#define TILE_MAP_WAY_DOWN    205
#define TILE_MAP_GATE        206
#define TILE_MAP_CIRCLE      207

/* assets/tiles.json: tile flags, for bb_fget() and bb_flags_at() */
#define FLAG_SOLID 0x01
#define FLAG_FLAG1 0x02
#define FLAG_FLAG2 0x04
#define FLAG_FLAG3 0x08
#define FLAG_FLAG4 0x10
#define FLAG_FLAG5 0x20
#define FLAG_FLAG6 0x40
#define FLAG_FLAG7 0x80

/* assets/map.json: rooms, for bb_room() */
#define ROOM_TITLE             0
#define ROOM_THE_UNDERCROFT    1
#define ROOM_THE_BONE_CRYPT    2
#define ROOM_THE_KENNELS       3
#define ROOM_THE_HALL_OF_GATES 4
#define ROOM_GARGOYLE_GALLERY  5
#define ROOM_WARLOCKS_SANCTUM  6
#define ROOM_COUNT             7

/* assets/map.json: the rooms' own values, by room */
extern const char *const room_name[7];
extern const char *const room_name_below[7];
extern const char *const room_says[7];
extern const char *const room_says_below[7];

/* assets/music.json: songs, for bb_music() */
#define SONG_THEME   0
#define SONG_DUNGEON 1
#define SONG_TOWER   2
#define SONG_DEPTHS  3

/* assets/music.json: patterns, for bb_sfx() */
#define SFX_BOLT            0
#define SFX_REVEAL          1
#define SFX_BOOM            2
#define SFX_RUNE            3
#define SFX_THEME_LEAD_1    4
#define SFX_THEME_BASS_1    5
#define SFX_THEME_DRUMS_1   6
#define SFX_THEME_LEAD_2    7
#define SFX_THEME_BASS_2    8
#define SFX_THEME_DRUMS_2   9
#define SFX_THEME_LEAD_3    10
#define SFX_THEME_BASS_3    11
#define SFX_THEME_LEAD_4    12
#define SFX_THEME_BASS_4    13
#define SFX_THEME_DRUMS_4   14
#define SFX_THEME_LEAD_5    15
#define SFX_THEME_LEAD_6    16
#define SFX_THEME_LEAD_7    17
#define SFX_THEME_BASS_7    18
#define SFX_THEME_LEAD_8    19
#define SFX_THEME_LEAD_9    20
#define SFX_THEME_LEAD_10   21
#define SFX_THEME_BASS_10   22
#define SFX_THEME_DRUMS_10  23
#define SFX_THEME_LEAD_11   24
#define SFX_THEME_LEAD_12   25
#define SFX_THEME_DRUMS_12  26
#define SFX_THEME_LEAD_13   27
#define SFX_THEME_LEAD_14   28
#define SFX_THEME_LEAD_15   29
#define SFX_THEME_LEAD_16   30
#define SFX_THEME_LEAD_17   31
#define SFX_THEME_BASS_17   32
#define SFX_THEME_DRUMS_17  33
#define SFX_THEME_LEAD_18   34
#define SFX_THEME_DRUMS_18  35
#define SFX_THEME_LEAD_20   36
#define SFX_THEME_LEAD_21   37
#define SFX_THEME_LEAD_22   38
#define SFX_THEME_DRUMS_24  39
#define SFX_DUNGEON_LEAD_1  40
#define SFX_DUNGEON_BASS_1  41
#define SFX_DUNGEON_DRUMS_1 42
#define SFX_DUNGEON_DRUMS_2 43
#define SFX_DUNGEON_LEAD_3  44
#define SFX_DUNGEON_BASS_3  45
#define SFX_DUNGEON_DRUMS_3 46
#define SFX_DUNGEON_LEAD_5  47
#define SFX_DUNGEON_BASS_5  48
#define SFX_DUNGEON_LEAD_6  49
#define SFX_DUNGEON_BASS_6  50
#define SFX_DUNGEON_LEAD_8  51
#define SFX_DUNGEON_BASS_8  52
#define SFX_DUNGEON_LEAD_9  53
#define SFX_DUNGEON_LEAD_10 54
#define SFX_DUNGEON_LEAD_11 55
#define SFX_DUNGEON_LEAD_12 56
#define SFX_DUNGEON_LEAD_13 57
#define SFX_DUNGEON_LEAD_14 58
#define SFX_DUNGEON_LEAD_15 59
#define SFX_DUNGEON_LEAD_16 60
#define SFX_TOWER_LEAD_1    61
#define SFX_TOWER_BASS_1    62
#define SFX_TOWER_DRUMS_1   63
#define SFX_TOWER_LEAD_2    64
#define SFX_TOWER_LEAD_3    65
#define SFX_TOWER_BASS_3    66
#define SFX_TOWER_LEAD_4    67
#define SFX_TOWER_BASS_4    68
#define SFX_TOWER_DRUMS_4   69
#define SFX_TOWER_LEAD_5    70
#define SFX_TOWER_LEAD_6    71
#define SFX_TOWER_LEAD_7    72
#define SFX_TOWER_BASS_7    73
#define SFX_TOWER_LEAD_8    74
#define SFX_TOWER_BASS_8    75
#define SFX_TOWER_LEAD_10   76
#define SFX_TOWER_LEAD_11   77
#define SFX_TOWER_LEAD_12   78
#define SFX_TOWER_LEAD_13   79
#define SFX_TOWER_BASS_13   80
#define SFX_TOWER_BASS_14   81
#define SFX_TOWER_BASS_16   82
#define SFX_DEPTHS_LEAD_1   83
#define SFX_DEPTHS_BASS_1   84
#define SFX_DEPTHS_DRUMS_1  85
#define SFX_DEPTHS_LEAD_2   86
#define SFX_DEPTHS_DRUMS_2  87
#define SFX_DEPTHS_BASS_3   88
#define SFX_DEPTHS_LEAD_4   89
#define SFX_DEPTHS_LEAD_5   90
#define SFX_DEPTHS_LEAD_6   91
#define SFX_DEPTHS_LEAD_7   92
#define SFX_DEPTHS_BASS_7   93
#define SFX_DEPTHS_BASS_8   94
#define SFX_DEPTHS_LEAD_12  95
#define SFX_DEPTHS_LEAD_13  96
#define SFX_DEPTHS_BASS_13  97
#define SFX_DEPTHS_BASS_15  98

#endif /* ASSETS_H */

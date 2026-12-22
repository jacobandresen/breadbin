/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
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
#define SPR_COUNT                        63

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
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

/* tile flags, for bb_fget() and bb_flags_at() */
#define FLAG_SOLID 0x01
#define FLAG_FLAG1 0x02
#define FLAG_FLAG2 0x04
#define FLAG_FLAG3 0x08
#define FLAG_FLAG4 0x10
#define FLAG_FLAG5 0x20
#define FLAG_FLAG6 0x40
#define FLAG_FLAG7 0x80

/* rooms, for bb_room() */
#define ROOM_TITLE 0
#define ROOM_COUNT 1

/* songs, for bb_music() */
#define SONG_CRYPT 0
#define SONG_WHELP 1

/* patterns, for bb_sfx() */
#define SFX_CRYPT_LEAD   0
#define SFX_CRYPT_BASS   1
#define SFX_BOLT         2
#define SFX_REVEAL       3
#define SFX_BOOM         4
#define SFX_RUNE         5
#define SFX_CRYPT_PULSE  6
#define SFX_CRYPT_LEAD_B 7
#define SFX_CRYPT_BASS_B 8
#define SFX_WHELP_LEAD   9
#define SFX_WHELP_BASS   10
#define SFX_WHELP_DRUMS  11

#endif /* ASSETS_H */

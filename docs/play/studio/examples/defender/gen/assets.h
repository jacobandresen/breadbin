/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
#define SPR_CANNON 0
#define SPR_LASER  1
#define SPR_BOMB   2
#define SPR_SAUCER 3
#define SPR_DIVER  4
#define SPR_MOTHER 5
#define SPR_RAY    6
#define SPR_COUNT  7

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_SQUID_A_L  64
#define TILE_SQUID_A_R  65
#define TILE_SQUID_B_L  66
#define TILE_SQUID_B_R  67
#define TILE_CRAB_A_L   68
#define TILE_CRAB_A_R   69
#define TILE_CRAB_B_L   70
#define TILE_CRAB_B_R   71
#define TILE_OCTO_A_L   72
#define TILE_OCTO_A_R   73
#define TILE_OCTO_B_L   74
#define TILE_OCTO_B_R   75
#define TILE_SHIELD_3   76
#define TILE_SHIELD_2   77
#define TILE_SHIELD_1   78
#define TILE_GROUND     79
#define TILE_CITY_A     80
#define TILE_CITY_B     81
#define TILE_CITY_TOP   82
#define TILE_STAR       83
#define TILE_MOON_1     84
#define TILE_MOON_2     85
#define TILE_MOON_3     86
#define TILE_MOON_4     87
#define TILE_SKY_DITHER 88
#define TILE_COIN       89
#define TILE_HEART      90
#define TILE_SHIELD_TL  91
#define TILE_SHIELD_TM  92
#define TILE_SHIELD_TR  93
#define TILE_SHIELD_BL  94
#define TILE_SHIELD_BR  95
#define TILE_LOGO       111

/* tile flags, for bb_fget() and bb_flags_at() */
#define FLAG_SOLID  0x01
#define FLAG_ALIEN  0x02
#define FLAG_SHIELD 0x04
#define FLAG_FLAG3  0x08
#define FLAG_FLAG4  0x10
#define FLAG_FLAG5  0x20
#define FLAG_FLAG6  0x40
#define FLAG_FLAG7  0x80

/* rooms, for bb_room() */
#define ROOM_TITLE 0
#define ROOM_STAGE 1
#define ROOM_COUNT 2

/* songs, for bb_music() */
#define SONG_TITLE 0
#define SONG_BOSS  1

/* patterns, for bb_sfx() */
#define SFX_STEP_1       0
#define SFX_STEP_2       1
#define SFX_STEP_3       2
#define SFX_STEP_4       3
#define SFX_SHOOT        4
#define SFX_BOOM         5
#define SFX_UFO          6
#define SFX_CLEAR        7
#define SFX_TITLE_LEAD   8
#define SFX_TITLE_BASS   9
#define SFX_TITLE_DRUMS  10
#define SFX_TITLE_LEAD_B 11
#define SFX_TITLE_BASS_B 12
#define SFX_CHARGE       13
#define SFX_BEAM         14
#define SFX_BOSS_LEAD    15
#define SFX_BOSS_BASS    16
#define SFX_BOSS_DRUMS   17

#endif /* ASSETS_H */

/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
#define SPR_BAT_L       0
#define SPR_BAT_M       1
#define SPR_BAT_R       2
#define SPR_BALL        3
#define SPR_BALL_TURNED 4
#define SPR_PICKUP_W    5
#define SPR_PICKUP_N    6
#define SPR_PICKUP_S    7
#define SPR_PICKUP_M    8
#define SPR_PICKUP_F    9
#define SPR_PICKUP_L    10
#define SPR_COUNT       11

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_BRICK        64
#define TILE_BRICK_MIDDLE 65
#define TILE_BRICK_RIGHT  66
#define TILE_CRUMB        67
#define TILE_CRUMB_SMALL  68
#define TILE_STEEL        69
#define TILE_STEEL_RIGHT  70
#define TILE_CRACKED      71
#define TILE_BOMB         72
#define TILE_BOMB_RIGHT   73
#define TILE_LINE         91
#define TILE_COIN         92
#define TILE_HEART        93
#define TILE_FLOOR_0      96
#define TILE_FLOOR_1      97
#define TILE_FLOOR_2      98
#define TILE_FLOOR_3      99
#define TILE_FLOOR_4      100
#define TILE_FLOOR_5      101
#define TILE_FLOOR_6      102
#define TILE_FLOOR_7      103
#define TILE_FLOOR_8      104
#define TILE_FLOOR_9      105
#define TILE_FLOOR_10     106
#define TILE_FLOOR_11     107
#define TILE_FLOOR_12     108
#define TILE_LOGO         175

/* tile flags, for bb_fget() and bb_flags_at() */
#define FLAG_SOLID 0x01
#define FLAG_BRICK 0x02
#define FLAG_STEEL 0x04
#define FLAG_FLAG3 0x08
#define FLAG_FLAG4 0x10
#define FLAG_FLAG5 0x20
#define FLAG_FLAG6 0x40
#define FLAG_FLAG7 0x80

/* rooms, for bb_room() */
#define ROOM_COURT 0
#define ROOM_TITLE 1
#define ROOM_COUNT 2

/* songs, for bb_music() */
#define SONG_MARCH  0
#define SONG_POP    1
#define SONG_GROOVE 2

/* patterns, for bb_sfx() */
#define SFX_MARCH_LEAD   0
#define SFX_MARCH_BASS   1
#define SFX_MARCH_DRUMS  2
#define SFX_BAT          3
#define SFX_BRICK        4
#define SFX_STEEL        5
#define SFX_BOMB         6
#define SFX_PICKUP       7
#define SFX_LOST         8
#define SFX_CLEAR        9
#define SFX_MARCH_LEAD_B 10
#define SFX_MARCH_BASS_B 11
#define SFX_POP_LEAD     12
#define SFX_POP_BASS     13
#define SFX_GROOVE_LEAD  14
#define SFX_GROOVE_BASS  15

#endif /* ASSETS_H */

/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
#define SPR_BUB_STAND       0
#define SPR_BUB_STAND_FLIP  1
#define SPR_BUB_WALK        2
#define SPR_BUB_WALK_FLIP   3
#define SPR_BUB_JUMP        4
#define SPR_BUB_JUMP_FLIP   5
#define SPR_BUB_BLOW        6
#define SPR_BUB_BLOW_FLIP   7
#define SPR_BUB_HURT        8
#define SPR_BUB_HURT_FLIP   9
#define SPR_BUBBLE          10
#define SPR_BUBBLE_POP      11
#define SPR_ROBOT           12
#define SPR_ROBOT_FLIP      13
#define SPR_ROBOT_STEP      14
#define SPR_ROBOT_STEP_FLIP 15
#define SPR_BUNNY           16
#define SPR_BUNNY_FLIP      17
#define SPR_GHOST           18
#define SPR_GHOST_FLIP      19
#define SPR_TRAPPED         20
#define SPR_TRAPPED_WOBBLE  21
#define SPR_CHERRY          22
#define SPR_COUNT           23

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_WALL_A       64
#define TILE_BLOCK_A      65
#define TILE_WALL_B       66
#define TILE_BLOCK_B      67
#define TILE_WALL_C       68
#define TILE_BLOCK_C      69
#define TILE_WALL_D       70
#define TILE_BLOCK_D      71
#define TILE_SPAWN_PLAYER 72
#define TILE_SPAWN_ROBOT  73
#define TILE_SPAWN_BUNNY  74
#define TILE_SPAWN_GHOST  75
#define TILE_COIN         76
#define TILE_HEART        77
#define TILE_BOKEH        78
#define TILE_LOGO         95

/* tile flags, for bb_fget() and bb_flags_at() */
#define FLAG_SOLID 0x01
#define FLAG_WALL  0x02
#define FLAG_FLAG2 0x04
#define FLAG_FLAG3 0x08
#define FLAG_FLAG4 0x10
#define FLAG_FLAG5 0x20
#define FLAG_FLAG6 0x40
#define FLAG_FLAG7 0x80

/* rooms, for bb_room() */
#define ROOM_TITLE   0
#define ROOM_ROUND_1 1
#define ROOM_ROUND_2 2
#define ROOM_ROUND_3 3
#define ROOM_ROUND_4 4
#define ROOM_ROUND_5 5
#define ROOM_ROUND_6 6
#define ROOM_ROUND_7 7
#define ROOM_ROUND_8 8
#define ROOM_COUNT   9

/* songs, for bb_music() */
#define SONG_THEME 0
#define SONG_HURRY 1

/* patterns, for bb_sfx() */
#define SFX_THEME_LEAD_1 0
#define SFX_THEME_LEAD_2 1
#define SFX_THEME_LEAD_3 2
#define SFX_THEME_LEAD_4 3
#define SFX_THEME_BASS_1 4
#define SFX_THEME_BASS_2 5
#define SFX_THEME_BASS_3 6
#define SFX_THEME_BASS_4 7
#define SFX_THEME_DRUMS  8
#define SFX_JUMP         9
#define SFX_BLOW         10
#define SFX_CATCH        11
#define SFX_POP          12
#define SFX_YUM          13
#define SFX_OUCH         14
#define SFX_CLEAR        15
#define SFX_HURRY_LEAD   16
#define SFX_HURRY_BASS   17
#define SFX_HURRY_DRUMS  18

#endif /* ASSETS_H */

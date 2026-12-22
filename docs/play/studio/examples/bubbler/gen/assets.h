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
#define SPR_BARE_STAND      8
#define SPR_BARE_STAND_FLIP 9
#define SPR_BARE_WALK       10
#define SPR_BARE_WALK_FLIP  11
#define SPR_BARE_JUMP       12
#define SPR_BARE_JUMP_FLIP  13
#define SPR_BARE_BLOW       14
#define SPR_BARE_BLOW_FLIP  15
#define SPR_BUB_HURT        16
#define SPR_BUB_HURT_FLIP   17
#define SPR_BUBBLE          18
#define SPR_BUBBLE_POP      19
#define SPR_OWL             20
#define SPR_OWL_STEP        21
#define SPR_BUNNY           22
#define SPR_BUNNY_FLIP      23
#define SPR_GHOST           24
#define SPR_GHOST_FLIP      25
#define SPR_TRAPPED         26
#define SPR_TRAPPED_WOBBLE  27
#define SPR_CHERRY          28
#define SPR_COUNT           29

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_WALL         64
#define TILE_WALL_R       65
#define TILE_DUSK         66
#define TILE_DUSK_2       67
#define TILE_DUSK_3       68
#define TILE_DUSK_4       69
#define TILE_COIN         76
#define TILE_HEART        77
#define TILE_TITLE_BUBBLE 78
#define TILE_LOGO         95
#define TILE_EMPTY        100
#define TILE_LEFT         102
#define TILE_MIDDLE       104
#define TILE_RIGHT        106
#define TILE_SLOPE        108
#define TILE_SLOPE_2      110
#define TILE_SLOPE_FOOT   112
#define TILE_SLOPE_FOOT_2 114
#define TILE_TRAP         116
#define TILE_TRAP_OPEN    118
#define TILE_PINS         120
#define TILE_PINS_WARN    122
#define TILE_PINS_UP      124
#define TILE_SPRING       126
#define TILE_WATER        128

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
#define ROOM_TITLE 0
#define ROOM_COUNT 1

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

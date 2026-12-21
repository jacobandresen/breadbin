/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
#define SPR_STAND          0
#define SPR_STAND_FLIP     1
#define SPR_PUNCH          2
#define SPR_PUNCH_FLIP     3
#define SPR_KICK           4
#define SPR_KICK_FLIP      5
#define SPR_CROUCH         6
#define SPR_CROUCH_FLIP    7
#define SPR_GUARD          8
#define SPR_GUARD_FLIP     9
#define SPR_HURT           10
#define SPR_HURT_FLIP      11
#define SPR_FIREBALL       12
#define SPR_BARREL         13
#define SPR_SPARK          14
#define SPR_STAND_HI       15
#define SPR_STAND_HI_FLIP  16
#define SPR_PUNCH_HI       17
#define SPR_PUNCH_HI_FLIP  18
#define SPR_KICK_HI        19
#define SPR_KICK_HI_FLIP   20
#define SPR_CROUCH_HI      21
#define SPR_CROUCH_HI_FLIP 22
#define SPR_GUARD_HI       23
#define SPR_GUARD_HI_FLIP  24
#define SPR_HURT_HI        25
#define SPR_HURT_HI_FLIP   26
#define SPR_COUNT          27

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_FLOOR        64
#define TILE_CRANE        65
#define TILE_HP           66
#define TILE_HP_EMPTY     67
#define TILE_SUN          68
#define TILE_CROWD        69
#define TILE_SUN_CORNER_1 70
#define TILE_SUN_CORNER_2 71
#define TILE_SUN_CORNER_3 72
#define TILE_SUN_CORNER_4 73
#define TILE_WAREHOUSE    74
#define TILE_CROWD_LO     75
#define TILE_RAIL         76
#define TILE_COIN         77
#define TILE_LOGO         95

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
#define ROOM_ARENA 1
#define ROOM_COUNT 2

/* songs, for bb_music() */
#define SONG_FIGHT  0
#define SONG_DOJO   1
#define SONG_TEMPLE 2

/* patterns, for bb_sfx() */
#define SFX_FIGHT_LEAD   0
#define SFX_FIGHT_BASS   1
#define SFX_FIGHT_DRUMS  2
#define SFX_HIT          3
#define SFX_BLOCK        4
#define SFX_SPEC         5
#define SFX_KO           6
#define SFX_FIGHT_LEAD_B 7
#define SFX_FIGHT_BASS_B 8
#define SFX_DOJO_LEAD    9
#define SFX_DOJO_BASS    10
#define SFX_TEMPLE_LEAD  11
#define SFX_TEMPLE_BASS  12

#endif /* ASSETS_H */

/* gen/assets.h - written by the Breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* assets/sprites.json: sprite images, for bb_spr() */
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
#define SPR_POINTS      11
#define SPR_COUNT       12

/* assets/tiles.json: tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_BRICK              64
#define TILE_BRICK_MIDDLE       65
#define TILE_BRICK_RIGHT        66
#define TILE_CRUMB              67
#define TILE_CRUMB_SMALL        68
#define TILE_STEEL              69
#define TILE_STEEL_RIGHT        70
#define TILE_CRACKED            71
#define TILE_BOMB               72
#define TILE_BOMB_RIGHT         73
#define TILE_BELL               74
#define TILE_BELL_RIGHT         75
#define TILE_LINE               91
#define TILE_COIN               92
#define TILE_HEART              93
#define TILE_FLOOR_0            96
#define TILE_FLOOR_1            97
#define TILE_FLOOR_2            98
#define TILE_FLOOR_3            99
#define TILE_FLOOR_8            104
#define TILE_FLOOR_9            105
#define TILE_FLOOR_10           106
#define TILE_LIGHT              107
#define TILE_LIGHT_JOINT        108
#define TILE_BRIGHT_LIGHT       109
#define TILE_BRIGHT_LIGHT_JOINT 110
#define TILE_LOGO               175

/* assets/tiles.json: tile flags, for bb_fget() and bb_flags_at() */
#define FLAG_SOLID 0x01
#define FLAG_BRICK 0x02
#define FLAG_STEEL 0x04
#define FLAG_FLAG3 0x08
#define FLAG_FLAG4 0x10
#define FLAG_FLAG5 0x20
#define FLAG_FLAG6 0x40
#define FLAG_FLAG7 0x80

/* assets/map.json: rooms, for bb_room() */
#define ROOM_COURT 0
#define ROOM_TITLE 1
#define ROOM_COUNT 2

/* assets/music.json: songs, for bb_music() */
#define SONG_BOUNCE   0
#define SONG_REBOUND  1
#define SONG_RICOCHET 2

/* assets/music.json: patterns, for bb_sfx() */
#define SFX_BAT             0
#define SFX_BRICK           1
#define SFX_STEEL           2
#define SFX_BOMB            3
#define SFX_PICKUP          4
#define SFX_LOST            5
#define SFX_CLEAR           6
#define SFX_BOUNCE_LEAD_1   7
#define SFX_BOUNCE_BASS_1   8
#define SFX_BOUNCE_DRUMS_1  9
#define SFX_BOUNCE_LEAD_2   10
#define SFX_BOUNCE_BASS_2   11
#define SFX_BOUNCE_LEAD_3   12
#define SFX_BOUNCE_BASS_3   13
#define SFX_BOUNCE_LEAD_4   14
#define SFX_BOUNCE_BASS_4   15
#define SFX_REBOUND_LEAD_1  16
#define SFX_REBOUND_BASS_1  17
#define SFX_REBOUND_DRUMS_1 18
#define SFX_REBOUND_LEAD_2  19
#define SFX_REBOUND_BASS_2  20
#define SFX_REBOUND_LEAD_3  21
#define SFX_REBOUND_BASS_3  22
#define SFX_REBOUND_LEAD_4  23
#define SFX_REBOUND_BASS_4  24
#define SFX_RICOCHET_LEAD_1 25
#define SFX_RICOCHET_BASS_1 26
#define SFX_RICOCHET_LEAD_2 27
#define SFX_RICOCHET_BASS_2 28
#define SFX_RICOCHET_LEAD_3 29
#define SFX_RICOCHET_BASS_3 30
#define SFX_RICOCHET_LEAD_4 31
#define SFX_RICOCHET_BASS_4 32
#define SFX_BELL            33

#endif /* ASSETS_H */

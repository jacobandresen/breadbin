/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
#define SPR_MOUSE  0
#define SPR_SHEARS 1
#define SPR_COUNT  2

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_HEDGE   64
#define TILE_ROCK    65
#define TILE_HEAD    66
#define TILE_BODY    67
#define TILE_APPLE   68
#define TILE_GRASS   69
#define TILE_FLOWER  70
#define TILE_COIN    71
#define TILE_HEART   72
#define TILE_TUFT    73
#define TILE_SHADE   74
#define TILE_SUNEDGE 75
#define TILE_LOGO    95

/* tile flags, for bb_fget() and bb_flags_at() */
#define FLAG_SOLID 0x01
#define FLAG_WALL  0x02
#define FLAG_BODY  0x04
#define FLAG_FOOD  0x08
#define FLAG_FLAG4 0x10
#define FLAG_FLAG5 0x20
#define FLAG_FLAG6 0x40
#define FLAG_FLAG7 0x80

/* rooms, for bb_room() */
#define ROOM_TITLE  0
#define ROOM_MEADOW 1
#define ROOM_COUNT  2

/* songs, for bb_music() */
#define SONG_STROLL 0
#define SONG_BOUNCE 1
#define SONG_GROOVE 2
#define SONG_SPRINT 3

/* patterns, for bb_sfx() */
#define SFX_STROLL_LEAD   0
#define SFX_STROLL_BASS   1
#define SFX_STROLL_DRUMS  2
#define SFX_EAT           3
#define SFX_MOUSE         4
#define SFX_SNIP          5
#define SFX_LEVEL         6
#define SFX_OUCH          7
#define SFX_STROLL_LEAD_B 8
#define SFX_STROLL_BASS_B 9
#define SFX_BOUNCE_LEAD   10
#define SFX_BOUNCE_BASS   11
#define SFX_GROOVE_LEAD   12
#define SFX_GROOVE_BASS   13
#define SFX_SPRINT_LEAD   14
#define SFX_SPRINT_BASS   15

#endif /* ASSETS_H */

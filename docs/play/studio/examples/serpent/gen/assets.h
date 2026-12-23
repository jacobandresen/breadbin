/* gen/assets.h - written by the Breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* assets/sprites.json: sprite images, for bb_spr() */
#define SPR_HEAD_UP        0
#define SPR_HEAD_RIGHT     1
#define SPR_HEAD_DOWN      2
#define SPR_HEAD_LEFT      3
#define SPR_LINK           4
#define SPR_APPLE          5
#define SPR_MOUSE          6
#define SPR_SHEARS         7
#define SPR_OWL            8
#define SPR_OWL_BLINK      9
#define SPR_BUTTERFLY      10
#define SPR_BUTTERFLY_SHUT 11
#define SPR_FIREFLIES      12
#define SPR_POINTS         13
#define SPR_PLATE          14
#define SPR_PLATE_2        15
#define SPR_PLATE_3        16
#define SPR_COUNT          17

/* assets/tiles.json: tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_ROCK       65
#define TILE_HEAD       66
#define TILE_BODY       67
#define TILE_APPLE      68
#define TILE_SUN        69
#define TILE_FLOWER     70
#define TILE_COIN       71
#define TILE_HEART      72
#define TILE_BLADES     73
#define TILE_SHADE      74
#define TILE_SUN_THIN   75
#define TILE_POPPY      76
#define TILE_PUFF       77
#define TILE_LOGO       95
#define TILE_HEDGE      100
#define TILE_HEDGE_SIDE 106
#define TILE_BODY_V     110
#define TILE_TURN       111
#define TILE_TAIL       115

/* assets/tiles.json: tile flags, for bb_fget() and bb_flags_at() */
#define FLAG_SOLID 0x01
#define FLAG_WALL  0x02
#define FLAG_BODY  0x04
#define FLAG_FOOD  0x08
#define FLAG_FLAG4 0x10
#define FLAG_FLAG5 0x20
#define FLAG_FLAG6 0x40
#define FLAG_FLAG7 0x80

/* assets/map.json: rooms, for bb_room() */
#define ROOM_TITLE   0
#define ROOM_MEADOW  1
#define ROOM_ROCKS_1 2
#define ROOM_ROCKS_2 3
#define ROOM_ROCKS_3 4
#define ROOM_ROCKS_4 5
#define ROOM_ROCKS_5 6
#define ROOM_COUNT   7

/* assets/music.json: songs, for bb_music() */
#define SONG_MEADOW  0
#define SONG_STROLL  1
#define SONG_BURROW  2
#define SONG_PICNIC  3
#define SONG_SCAMPER 4
#define SONG_FINALE  5

/* assets/music.json: patterns, for bb_sfx() */
#define SFX_EAT             0
#define SFX_MOUSE           1
#define SFX_SNIP            2
#define SFX_LEVEL           3
#define SFX_OUCH            4
#define SFX_MEADOW_LEAD_1   5
#define SFX_MEADOW_BASS_1   6
#define SFX_MEADOW_LEAD_2   7
#define SFX_MEADOW_BASS_2   8
#define SFX_STROLL_LEAD_1   9
#define SFX_STROLL_BASS_1   10
#define SFX_STROLL_DRUMS_1  11
#define SFX_STROLL_LEAD_2   12
#define SFX_STROLL_BASS_2   13
#define SFX_BURROW_LEAD_1   14
#define SFX_BURROW_BASS_1   15
#define SFX_BURROW_DRUMS_1  16
#define SFX_BURROW_LEAD_2   17
#define SFX_BURROW_BASS_2   18
#define SFX_PICNIC_LEAD_1   19
#define SFX_PICNIC_BASS_1   20
#define SFX_PICNIC_DRUMS_1  21
#define SFX_PICNIC_LEAD_2   22
#define SFX_PICNIC_BASS_2   23
#define SFX_SCAMPER_LEAD_1  24
#define SFX_SCAMPER_BASS_1  25
#define SFX_SCAMPER_DRUMS_1 26
#define SFX_SCAMPER_LEAD_2  27
#define SFX_SCAMPER_BASS_2  28
#define SFX_FINALE_LEAD_1   29
#define SFX_FINALE_BASS_1   30
#define SFX_FINALE_DRUMS_1  31
#define SFX_FINALE_LEAD_2   32
#define SFX_FINALE_BASS_2   33

#endif /* ASSETS_H */

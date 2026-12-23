/* gen/assets.h - written by the Breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* assets/sprites.json: sprite images, for bb_spr() */
#define SPR_SHIP_0  0
#define SPR_SHIP_1  1
#define SPR_SHIP_2  2
#define SPR_SHIP_3  3
#define SPR_SHIP_4  4
#define SPR_SHIP_5  5
#define SPR_SHIP_6  6
#define SPR_SHIP_7  7
#define SPR_SHIP_8  8
#define SPR_SHIP_9  9
#define SPR_SHIP_10 10
#define SPR_SHIP_11 11
#define SPR_SHIP_12 12
#define SPR_SHIP_13 13
#define SPR_SHIP_14 14
#define SPR_SHIP_15 15
#define SPR_SHOT    16
#define SPR_ESHOT   17
#define SPR_SAUCER  18
#define SPR_CRYSTAL 19
#define SPR_POINTS  20
#define SPR_COUNT   21

/* assets/tiles.json: tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_RULE         64
#define TILE_COIN         65
#define TILE_HEART        66
#define TILE_LOGO         95
#define TILE_ROCK         112
#define TILE_ROCK_2       117
#define TILE_FLOWER       122
#define TILE_MID_ROCK     160
#define TILE_MID_FLOWER   163
#define TILE_SMALL_ROCK   166
#define TILE_SMALL_FLOWER 168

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
#define ROOM_TITLE 0
#define ROOM_COUNT 1

/* assets/music.json: songs, for bb_music() */
#define SONG_DRIFT 0
#define SONG_BLOOM 1
#define SONG_STORM 2

/* assets/music.json: patterns, for bb_sfx() */
#define SFX_BEAT_A        0
#define SFX_BEAT_B        1
#define SFX_FIRE          2
#define SFX_BOOM          3
#define SFX_CRYSTAL       4
#define SFX_WARP          5
#define SFX_DRIFT_LEAD_1  6
#define SFX_DRIFT_BASS_1  7
#define SFX_DRIFT_DRUMS_1 8
#define SFX_DRIFT_LEAD_2  9
#define SFX_DRIFT_BASS_2  10
#define SFX_DRIFT_LEAD_3  11
#define SFX_DRIFT_BASS_3  12
#define SFX_DRIFT_LEAD_4  13
#define SFX_DRIFT_BASS_4  14
#define SFX_BLOOM_LEAD_1  15
#define SFX_BLOOM_BASS_1  16
#define SFX_BLOOM_DRUMS_1 17
#define SFX_BLOOM_LEAD_2  18
#define SFX_BLOOM_BASS_2  19
#define SFX_BLOOM_LEAD_3  20
#define SFX_BLOOM_BASS_3  21
#define SFX_BLOOM_LEAD_4  22
#define SFX_BLOOM_BASS_4  23
#define SFX_STORM_LEAD_1  24
#define SFX_STORM_BASS_1  25
#define SFX_STORM_DRUMS_1 26
#define SFX_STORM_LEAD_2  27
#define SFX_STORM_BASS_2  28

#endif /* ASSETS_H */

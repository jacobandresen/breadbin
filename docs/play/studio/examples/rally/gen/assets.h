/* gen/assets.h - written by the Breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* assets/sprites.json: sprite images, for bb_spr() */
#define SPR_PAD_L 0
#define SPR_PAD_R 1
#define SPR_BALL  2
#define SPR_HALO  3
#define SPR_HIT   4
#define SPR_COUNT 5

/* assets/tiles.json: tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_RAIL 64
#define TILE_LOGO 111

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
#define ROOM_COURT 1
#define ROOM_COUNT 2

/* assets/music.json: songs, for bb_music() */
#define SONG_LOOPS 0

/* assets/music.json: patterns, for bb_sfx() */
#define SFX_HIT_L         0
#define SFX_HIT_R         1
#define SFX_WALL          2
#define SFX_POINT         3
#define SFX_WIN           4
#define SFX_RALLY_LEAD_1  5
#define SFX_RALLY_BASS_1  6
#define SFX_RALLY_DRUMS_1 7
#define SFX_RALLY_BASS_3  8
#define SFX_RALLY_LEAD_4  9
#define SFX_RALLY_DRUMS_8 10
#define SFX_RALLY_LEAD_9  11
#define SFX_RALLY_DRUMS_9 12
#define SFX_RALLY_LEAD_12 13
#define SFX_TURBO_LEAD_1  14
#define SFX_TURBO_BASS_1  15
#define SFX_TURBO_DRUMS_1 16
#define SFX_TURBO_BASS_3  17
#define SFX_NIGHT_LEAD_1  18
#define SFX_NIGHT_BASS_1  19
#define SFX_NIGHT_DRUMS_1 20
#define SFX_NIGHT_LEAD_2  21
#define SFX_NIGHT_BASS_2  22
#define SFX_NIGHT_LEAD_3  23
#define SFX_NIGHT_BASS_3  24
#define SFX_NIGHT_LEAD_4  25
#define SFX_NIGHT_BASS_4  26
#define SFX_PHOTO_LEAD_1  27
#define SFX_PHOTO_BASS_1  28
#define SFX_PHOTO_DRUMS_1 29
#define SFX_PHOTO_BASS_3  30
#define SFX_PHOTO_LEAD_17 31
#define SFX_PHOTO_LEAD_18 32
#define SFX_PIT_LEAD_1    33
#define SFX_PIT_BASS_1    34
#define SFX_PIT_LEAD_2    35
#define SFX_PIT_DRUMS_4   36

#endif /* ASSETS_H */

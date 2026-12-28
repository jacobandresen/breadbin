/* gen/assets.h - written by the Breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* assets/sprites.json: sprite images, for bb_spr() */
#define SPR_HEAD   0
#define SPR_YOU    1
#define SPR_POINTS 2
#define SPR_EGG    3
#define SPR_COUNT  4

/* assets/tiles.json: tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_BAR        64
#define TILE_COIN       65
#define TILE_HEART      66
#define TILE_WOOD_LEFT  67
#define TILE_WOOD_RIGHT 68
#define TILE_LOGO       95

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
#define SONG_COIL 0
#define SONG_HUNT 1

/* assets/music.json: patterns, for bb_sfx() */
#define SFX_GAP          0
#define SFX_CRASH        1
#define SFX_WIN          2
#define SFX_COIL_LEAD_1  3
#define SFX_COIL_BASS_1  4
#define SFX_COIL_DRUMS_1 5
#define SFX_COIL_LEAD_2  6
#define SFX_COIL_BASS_2  7
#define SFX_COIL_LEAD_3  8
#define SFX_COIL_BASS_3  9
#define SFX_COIL_LEAD_4  10
#define SFX_COIL_BASS_4  11
#define SFX_HUNT_LEAD_1  12
#define SFX_HUNT_BASS_1  13
#define SFX_HUNT_DRUMS_1 14
#define SFX_HUNT_LEAD_2  15
#define SFX_HUNT_BASS_2  16
#define SFX_HUNT_LEAD_3  17
#define SFX_HUNT_BASS_3  18
#define SFX_HUNT_LEAD_4  19
#define SFX_HUNT_BASS_4  20
#define SFX_EGG          21

#endif /* ASSETS_H */

/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
#define SPR_ROADSTER    0
#define SPR_ROADSTER_HI 1
#define SPR_TRAFFIC     2
#define SPR_PALM        3
#define SPR_COUNT       4

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_ROAD      64
#define TILE_STRIPE    65
#define TILE_CURB_R    66
#define TILE_SAND      67
#define TILE_SEA       68
#define TILE_HILL      69
#define TILE_CLOUD     70
#define TILE_CLOUD_L   71
#define TILE_CLOUD_R   72
#define TILE_CLOUD_TOP 73
#define TILE_HOUSE     74
#define TILE_RIDGE     75
#define TILE_ROAD_ALT  76
#define TILE_COIN      77
#define TILE_LOGO      95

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
#define ROOM_DRIVE 1
#define ROOM_COUNT 2

/* songs, for bb_music() */
#define SONG_CALYPSO 0
#define SONG_SURF    1
#define SONG_BOSSA   2

/* patterns, for bb_sfx() */
#define SFX_CAL_LEAD    0
#define SFX_CAL_BASS    1
#define SFX_SURF_LEAD   2
#define SFX_SURF_BASS   3
#define SFX_BOS_LEAD    4
#define SFX_BOS_BASS    5
#define SFX_COAST_DRUMS 6
#define SFX_BOOST       7
#define SFX_BUMP        8
#define SFX_CAL_LEAD_B  9
#define SFX_SURF_LEAD_B 10
#define SFX_BOS_LEAD_B  11

#endif /* ASSETS_H */

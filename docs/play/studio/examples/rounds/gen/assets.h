/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
#define SPR_BIKE    0
#define SPR_BIKE_HI 1
#define SPR_PAPER   2
#define SPR_CAR     3
#define SPR_BUNDLE  4
#define SPR_COUNT   5

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_HOUSE     64
#define TILE_SUB_DOOR  65
#define TILE_DONE_DOOR 66
#define TILE_DOOR      67
#define TILE_CURB      68
#define TILE_DASH      69
#define TILE_WIN       70
#define TILE_TREE      71
#define TILE_OCHRE     72
#define TILE_KERB_L    73
#define TILE_KERB_R    74
#define TILE_LANE_L    75
#define TILE_LANE_R    76
#define TILE_ZEBRA     77
#define TILE_CROSSING  78
#define TILE_ASPHALT   79
#define TILE_COIN      80
#define TILE_HEART     81
#define TILE_LAWN      82
#define TILE_CREAM     83
#define TILE_LOGO      99

/* tile flags, for bb_fget() and bb_flags_at() */
#define FLAG_SOLID 0x01
#define FLAG_SUB   0x02
#define FLAG_DOOR  0x04
#define FLAG_FLAG3 0x08
#define FLAG_FLAG4 0x10
#define FLAG_FLAG5 0x20
#define FLAG_FLAG6 0x40
#define FLAG_FLAG7 0x80

/* rooms, for bb_room() */
#define ROOM_TITLE  0
#define ROOM_STREET 1
#define ROOM_COUNT  2

/* songs, for bb_music() */
#define SONG_DAWN   0
#define SONG_RUSH   1
#define SONG_SUNDAY 2

/* patterns, for bb_sfx() */
#define SFX_DAWN_LEAD   0
#define SFX_DAWN_BASS   1
#define SFX_THROW       2
#define SFX_DELIVER     3
#define SFX_CRASH       4
#define SFX_DAWN_SHAKER 5
#define SFX_DAWN_LEAD_B 6
#define SFX_DAWN_BASS_B 7
#define SFX_RUSH_LEAD   8
#define SFX_RUSH_BASS   9
#define SFX_SUNDAY_LEAD 10
#define SFX_SUNDAY_BASS 11

#endif /* ASSETS_H */

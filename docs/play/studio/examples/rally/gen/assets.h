/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
#define SPR_PAD_L 0
#define SPR_PAD_R 1
#define SPR_BALL  2
#define SPR_HALO  3
#define SPR_HIT   4
#define SPR_COUNT 5

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_RAIL     64
#define TILE_NET      65
#define TILE_RING_2_0 66
#define TILE_RING_3_0 67
#define TILE_RING_4_0 68
#define TILE_RING_1_1 69
#define TILE_RING_2_1 70
#define TILE_RING_4_1 71
#define TILE_RING_5_1 72
#define TILE_RING_0_2 73
#define TILE_RING_1_2 74
#define TILE_RING_5_2 75
#define TILE_RING_6_2 76
#define TILE_RING_0_3 77
#define TILE_RING_6_3 78
#define TILE_RING_0_4 79
#define TILE_RING_1_4 80
#define TILE_RING_5_4 81
#define TILE_RING_6_4 82
#define TILE_RING_1_5 83
#define TILE_RING_2_5 84
#define TILE_RING_4_5 85
#define TILE_RING_5_5 86
#define TILE_RING_6_5 87
#define TILE_RING_2_6 88
#define TILE_RING_3_6 89
#define TILE_RING_4_6 90
#define TILE_RING_5_6 91
#define TILE_GLOW_FAR 94
#define TILE_GLOW     95
#define TILE_LOGO     111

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
#define ROOM_COURT 1
#define ROOM_COUNT 2

/* songs, for bb_music() */
#define SONG_THEME 0
#define SONG_MATCH 1

/* patterns, for bb_sfx() */
#define SFX_RALLY_LEAD   0
#define SFX_RALLY_BASS   1
#define SFX_RALLY_DRUMS  2
#define SFX_HIT_L        3
#define SFX_HIT_R        4
#define SFX_WALL         5
#define SFX_POINT        6
#define SFX_WIN          7
#define SFX_RALLY_LEAD_B 8
#define SFX_RALLY_BASS_B 9
#define SFX_MATCH_LEAD   10
#define SFX_MATCH_BASS   11
#define SFX_MATCH_DRUMS  12

#endif /* ASSETS_H */

/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
#define SPR_BIKE         0
#define SPR_BIKE_HI      1
#define SPR_PAPER        2
#define SPR_PAPER_2      3
#define SPR_AUTO         4
#define SPR_ACROSS       5
#define SPR_BUS          6
#define SPR_CYCLIST      7
#define SPR_CYCLIST_DOWN 8
#define SPR_DOG          9
#define SPR_SPRAY        10
#define SPR_SPRAY_2      11
#define SPR_WALKER       12
#define SPR_PUDDLE       13
#define SPR_PIGEONS      14
#define SPR_STALL        15
#define SPR_TABLE        16
#define SPR_BOAT         17
#define SPR_COUNT        18

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_WINDOW     64
#define TILE_PARTY_WALL 66
#define TILE_WALL       67
#define TILE_ROOF       80
#define TILE_DOOR       81
#define TILE_SUB_DOOR   82
#define TILE_DONE_DOOR  83
#define TILE_GLOW       84
#define TILE_LOVE       85
#define TILE_LETTERBOX  86
#define TILE_BIN        87
#define TILE_PAVE       88
#define TILE_FENCE      89
#define TILE_AWNING     90
#define TILE_LAWN       91
#define TILE_BUSH       92
#define TILE_WATER      93
#define TILE_RIPPLE     94
#define TILE_DASH       95
#define TILE_SIDE_DASH  96
#define TILE_ZEBRA      97
#define TILE_CROSSING   98
#define TILE_BIKE_MARK  99
#define TILE_KERB       100
#define TILE_LANE       102
#define TILE_TREE       104
#define TILE_TREE_FOOT  106
#define TILE_RAILING    108
#define TILE_COIN       110
#define TILE_HEART      111
#define TILE_PAPERS     112
#define TILE_HOMES      113
#define TILE_WAY        114
#define TILE_HERE       115
#define TILE_LOGO       131

/* tile flags, for bb_fget() and bb_flags_at() */
#define FLAG_SOLID  0x01
#define FLAG_LADDER 0x02
#define FLAG_HURT   0x04
#define FLAG_PICKUP 0x08
#define FLAG_FLAG4  0x10
#define FLAG_FLAG5  0x20
#define FLAG_FLAG6  0x40
#define FLAG_FLAG7  0x80

/* rooms, for bb_room() */
#define ROOM_TITLE 0
#define ROOM_COUNT 1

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

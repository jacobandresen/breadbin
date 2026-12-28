/* gen/assets.h - written by the Breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* assets/sprites.json: sprite images, for bb_spr() */
#define SPR_SHIP_0    0
#define SPR_SHIP_1    1
#define SPR_SHIP_2    2
#define SPR_SHIP_3    3
#define SPR_SHIP_4    4
#define SPR_SHIP_5    5
#define SPR_SHIP_6    6
#define SPR_SHIP_7    7
#define SPR_SHIP_8    8
#define SPR_SHIP_9    9
#define SPR_SHIP_10   10
#define SPR_SHIP_11   11
#define SPR_SHIP_12   12
#define SPR_SHIP_13   13
#define SPR_SHIP_14   14
#define SPR_SHIP_15   15
#define SPR_FOE_FAR   16
#define SPR_FOE_MID   17
#define SPR_FOE_NEAR  18
#define SPR_ROCK_FAR  19
#define SPR_ROCK_MID  20
#define SPR_ROCK_NEAR 21
#define SPR_BOOM_1    22
#define SPR_BOOM_2    23
#define SPR_BOOM_3    24
#define SPR_BOLT      25
#define SPR_SHOT      26
#define SPR_POINTS    27
#define SPR_FRIEND    28
#define SPR_STAR_FAR  29
#define SPR_STAR_NEAR 30
#define SPR_COUNT     31

/* assets/tiles.json: tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_RULE               64
#define TILE_COIN               65
#define TILE_HEART              66
#define TILE_FRIEND             67
#define TILE_GAUGE              68
#define TILE_MAP_SPIRAL         73
#define TILE_MAP_LOOP           74
#define TILE_MAP_EIGHT          75
#define TILE_MAP_EDGE           76
#define TILE_LOGO               95
#define TILE_STAR               96
#define TILE_STAR_DIM           97
#define TILE_DARK               98
#define TILE_HEDGE_1            99
#define TILE_HEDGE_2            100
#define TILE_HEDGE_3            101
#define TILE_CROWN_TOP_LEFT     102
#define TILE_CROWN_TOP          103
#define TILE_CROWN_TOP_RIGHT    104
#define TILE_CROWN_FOOT_LEFT    105
#define TILE_CROWN_FOOT         106
#define TILE_CROWN_FOOT_RIGHT   107
#define TILE_TRUNK              108
#define TILE_ROOF_LEFT_LOW      109
#define TILE_ROOF_LEFT_HIGH     110
#define TILE_ROOF_RIGHT_HIGH    111
#define TILE_ROOF_RIGHT_LOW     112
#define TILE_PLANK              113
#define TILE_WINDOW_1           114
#define TILE_WINDOW_2           115
#define TILE_WINDOW_3           116
#define TILE_WINDOW_4           117
#define TILE_WINDOW_5           118
#define TILE_WINDOW_6           119
#define TILE_DOOR_LEFT          120
#define TILE_DOOR_RIGHT         121
#define TILE_CORD_1             122
#define TILE_CORD_2             123
#define TILE_CORD_3             124
#define TILE_CORD_4             125
#define TILE_LAMP_YELLOW        126
#define TILE_LAMP_RED           127
#define TILE_LAMP_GREEN         128
#define TILE_LAMP_BLUE          129
#define TILE_LIGHT_ON_THE_GRASS 130
#define TILE_GRASS              131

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
#define ROOM_TITLE  0
#define ROOM_STOP_1 1
#define ROOM_STOP_2 2
#define ROOM_STOP_3 3
#define ROOM_STOP_4 4
#define ROOM_STOP_5 5
#define ROOM_STOP_6 6
#define ROOM_STOP_7 7
#define ROOM_STOP_8 8
#define ROOM_HOME   9
#define ROOM_COUNT  10

/* assets/map.json: the rooms' own values, by room */
extern const char *const room_title[10];
extern const unsigned char room_planet[10];
extern const char *const room_hint[10];
extern const char *const room_asks[10];
extern const unsigned char room_first[10];
extern const unsigned char room_next[10];
extern const unsigned char room_third[10];
extern const unsigned int room_rocks[10];
extern const unsigned int room_gates[10];
extern const unsigned char room_mirror[10];
extern const unsigned char room_narrow[10];
extern const unsigned char room_dust[10];
extern const unsigned char room_wish[10];
extern const unsigned char room_wish_count[10];
extern const unsigned char room_gift[10];

/* assets/music.json: songs, for bb_music() */
#define SONG_SHED     0
#define SONG_LAMPS    1
#define SONG_GRAVEL   2
#define SONG_GATES    3
#define SONG_LAKE     4
#define SONG_NARROWS  5
#define SONG_DUST     6
#define SONG_ROUND    7
#define SONG_HOMEWARD 8
#define SONG_FAIR     9

/* assets/music.json: patterns, for bb_sfx() */
#define SFX_PEW              0
#define SFX_BOOM             1
#define SFX_CANNON           2
#define SFX_SHED_LEAD_1      3
#define SFX_SHED_BASS_1      4
#define SFX_SHED_LEAD_2      5
#define SFX_SHED_BASS_2      6
#define SFX_LAMPS_LEAD_1     7
#define SFX_LAMPS_BASS_1     8
#define SFX_LAMPS_DRUMS_1    9
#define SFX_LAMPS_BASS_3     10
#define SFX_LAMPS_LEAD_4     11
#define SFX_LAMPS_BASS_4     12
#define SFX_LAMPS_DRUMS_4    13
#define SFX_LAMPS_LEAD_5     14
#define SFX_LAMPS_LEAD_6     15
#define SFX_LAMPS_LEAD_7     16
#define SFX_LAMPS_LEAD_8     17
#define SFX_GRAVEL_LEAD_1    18
#define SFX_GRAVEL_BASS_1    19
#define SFX_GRAVEL_DRUMS_1   20
#define SFX_GRAVEL_BASS_2    21
#define SFX_GRAVEL_BASS_3    22
#define SFX_GRAVEL_LEAD_4    23
#define SFX_GRAVEL_BASS_4    24
#define SFX_GRAVEL_DRUMS_4   25
#define SFX_GRAVEL_LEAD_5    26
#define SFX_GRAVEL_LEAD_6    27
#define SFX_GRAVEL_LEAD_7    28
#define SFX_GRAVEL_LEAD_8    29
#define SFX_GATES_LEAD_1     30
#define SFX_GATES_BASS_1     31
#define SFX_GATES_BASS_3     32
#define SFX_GATES_LEAD_4     33
#define SFX_GATES_BASS_4     34
#define SFX_GATES_DRUMS_4    35
#define SFX_GATES_LEAD_8     36
#define SFX_LAKE_LEAD_1      37
#define SFX_LAKE_BASS_1      38
#define SFX_LAKE_DRUMS_1     39
#define SFX_LAKE_BASS_2      40
#define SFX_LAKE_BASS_3      41
#define SFX_LAKE_LEAD_4      42
#define SFX_LAKE_BASS_4      43
#define SFX_LAKE_DRUMS_4     44
#define SFX_LAKE_LEAD_6      45
#define SFX_LAKE_LEAD_7      46
#define SFX_LAKE_LEAD_8      47
#define SFX_NARROWS_LEAD_1   48
#define SFX_NARROWS_BASS_1   49
#define SFX_NARROWS_BASS_2   50
#define SFX_NARROWS_LEAD_4   51
#define SFX_NARROWS_BASS_4   52
#define SFX_NARROWS_DRUMS_4  53
#define SFX_NARROWS_LEAD_5   54
#define SFX_NARROWS_LEAD_6   55
#define SFX_NARROWS_LEAD_7   56
#define SFX_DUST_LEAD_1      57
#define SFX_DUST_BASS_1      58
#define SFX_DUST_DRUMS_1     59
#define SFX_DUST_BASS_3      60
#define SFX_DUST_LEAD_4      61
#define SFX_DUST_BASS_4      62
#define SFX_DUST_DRUMS_4     63
#define SFX_DUST_LEAD_6      64
#define SFX_DUST_LEAD_7      65
#define SFX_DUST_LEAD_8      66
#define SFX_ROUND_LEAD_1     67
#define SFX_ROUND_BASS_1     68
#define SFX_ROUND_DRUMS_1    69
#define SFX_ROUND_BASS_2     70
#define SFX_ROUND_BASS_3     71
#define SFX_ROUND_LEAD_4     72
#define SFX_ROUND_BASS_4     73
#define SFX_ROUND_DRUMS_4    74
#define SFX_ROUND_LEAD_8     75
#define SFX_HOMEWARD_LEAD_1  76
#define SFX_HOMEWARD_BASS_1  77
#define SFX_HOMEWARD_BASS_2  78
#define SFX_HOMEWARD_BASS_3  79
#define SFX_HOMEWARD_LEAD_4  80
#define SFX_HOMEWARD_BASS_4  81
#define SFX_HOMEWARD_DRUMS_4 82
#define SFX_HOMEWARD_LEAD_7  83
#define SFX_FAIR_LEAD_1      84
#define SFX_FAIR_BASS_1      85
#define SFX_FAIR_DRUMS_1     86
#define SFX_FAIR_BASS_2      87
#define SFX_FAIR_BASS_3      88
#define SFX_FAIR_LEAD_4      89
#define SFX_FAIR_DRUMS_4     90
#define SFX_FAIR_LEAD_5      91
#define SFX_FAIR_LEAD_6      92
#define SFX_FAIR_LEAD_7      93
#define SFX_FAIR_LEAD_8      94
#define SFX_STAR             95
#define SFX_CAUGHT           96

#endif /* ASSETS_H */

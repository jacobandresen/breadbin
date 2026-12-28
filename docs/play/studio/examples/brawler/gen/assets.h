/* gen/assets.h - written by the Breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* assets/sprites.json: sprite images, for bb_spr() */
#define SPR_P1_OVER         0
#define SPR_P1_OVER_2       1
#define SPR_P1_UNDER        2
#define SPR_P1_UNDER_2      3
#define SPR_P1B_OVER        4
#define SPR_P1B_OVER_2      5
#define SPR_P1B_UNDER       6
#define SPR_P1B_UNDER_2     7
#define SPR_P2_OVER         8
#define SPR_P2_OVER_2       9
#define SPR_P2_UNDER        10
#define SPR_P2_UNDER_2      11
#define SPR_P2B_OVER        12
#define SPR_P2B_OVER_2      13
#define SPR_P2B_UNDER       14
#define SPR_P2B_UNDER_2     15
#define SPR_FIREBALL        16
#define SPR_FIREBALL_FLIP   17
#define SPR_FIREBALL_2      18
#define SPR_FIREBALL_2_FLIP 19
#define SPR_STAR            20
#define SPR_STAR_2          21
#define SPR_BARREL          22
#define SPR_APPLE           23
#define SPR_CAR_BACK        24
#define SPR_CAR_MIDDLE      25
#define SPR_CAR_FRONT       26
#define SPR_COUNT           27

/* assets/sprites.json: pictures, for bb_spr_load(): bb_pictures[PIC_...] */
#define PIC_GI_STAND    0
#define PIC_GI_WALK     4
#define PIC_GI_CROUCH   8
#define PIC_GI_GUARD    12
#define PIC_GI_HURT     16
#define PIC_GI_DOWN     20
#define PIC_GI_PUNCH    24
#define PIC_GI_KICK     28
#define PIC_GI_UPPER    32
#define PIC_GI_SWEEP    36
#define PIC_GI_JUMP     40
#define PIC_BARE_STAND  44
#define PIC_BARE_WALK   48
#define PIC_BARE_CROUCH 52
#define PIC_BARE_GUARD  56
#define PIC_BARE_HURT   60
#define PIC_BARE_DOWN   64
#define PIC_BARE_PUNCH  68
#define PIC_BARE_KICK   72
#define PIC_BARE_UPPER  76
#define PIC_BARE_SWEEP  80
#define PIC_BARE_JUMP   84
#define PIC_SUIT_STAND  88
#define PIC_SUIT_WALK   92
#define PIC_SUIT_CROUCH 96
#define PIC_SUIT_GUARD  100
#define PIC_SUIT_HURT   104
#define PIC_SUIT_DOWN   108
#define PIC_SUIT_PUNCH  112
#define PIC_SUIT_KICK   116
#define PIC_SUIT_UPPER  120
#define PIC_SUIT_SWEEP  124
#define PIC_SUIT_JUMP   128
extern const unsigned char bb_pictures[132][63];

/* assets/tiles.json: tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_HP          64
#define TILE_HP_EMPTY    65
#define TILE_COIN        66
#define TILE_WON         67
#define TILE_TO_WIN      68
#define TILE_FACE        69
#define TILE_CLOCK_LEFT  77
#define TILE_CLOCK_RIGHT 78
#define TILE_ROOF        79
#define TILE_JET         80
#define TILE_LOGO        95
#define TILE_DIGIT       96
#define TILE_SOLID       236
#define TILE_SLOPE_UP    237
#define TILE_SLOPE_DOWN  238
#define TILE_WINDOWS     239
#define TILE_PALM_LEFT   240
#define TILE_PALM        241
#define TILE_PALM_RIGHT  242
#define TILE_TRUNK       243
#define TILE_EAVE_LEFT   244
#define TILE_EAVE_RIGHT  245
#define TILE_ARCH_LEFT   246
#define TILE_ARCH_RIGHT  247
#define TILE_BRICK       248
#define TILE_JET_WINDOW  249
#define TILE_JET_NOSE    250
#define TILE_JET_FIN     251

/* assets/tiles.json: tile flags, for bb_fget() and bb_flags_at() */
#define FLAG_SOLID 0x01
#define FLAG_FLAG1 0x02
#define FLAG_FLAG2 0x04
#define FLAG_FLAG3 0x08
#define FLAG_FLAG4 0x10
#define FLAG_FLAG5 0x20
#define FLAG_FLAG6 0x40
#define FLAG_FLAG7 0x80

/* assets/tiles.json: more tiles than the 256, for bb_tile_load(): bb_more_tiles[MORE_...], bb_more_color[MORE_...] */
#define MORE_FACE_RYUKA  0
#define MORE_FACE_BRUTUS 2
#define MORE_FACE_KESTRL 4
#define MORE_FACE_GIOTTO 6
#define MORE_FACE_WEBBER 8
#define MORE_FACE_GAMMA  10
#define MORE_FACE_ZENITH 12
#define MORE_FACE_JADE   14
#define MORE_FACE_REGENT 32
#define MORE_FACE_KITE   34
#define MORE_FACE_AURELA 36
#define MORE_FACE_MACK   38
#define MORE_FACE_DRAKE  40
#define MORE_FACE_LANCER 42
extern const unsigned char bb_more_tiles[64][8], bb_more_color[64];

/* assets/map.json: rooms, for bb_room() */
#define ROOM_ARENA      0
#define ROOM_THE_ISLAND 1
#define ROOM_THE_DOCKS  2
#define ROOM_AIR_BASE   3
#define ROOM_BATH_HOUSE 4
#define ROOM_ROOFTOP    5
#define ROOM_RIVER_VLG  6
#define ROOM_FORTRESS   7
#define ROOM_TEMPLE     8
#define ROOM_THE_STREET 9
#define ROOM_PAGODA     10
#define ROOM_COLOSSEUM  11
#define ROOM_COUNT      12

/* assets/map.json: the rooms' own values, by room */
extern const unsigned char room_sky_high[12];
extern const unsigned char room_sky_middle[12];
extern const unsigned char room_sky_low[12];
extern const unsigned char room_ground[12];
extern const unsigned char room_people[12];
extern const unsigned char room_top[12];
extern const unsigned char room_front[12];
extern const unsigned char room_hills[12];
extern const unsigned char room_tune[12];

/* assets/music.json: songs, for bb_music() */
#define SONG_DOCKS      0
#define SONG_AIR_BASE   1
#define SONG_BATH_HOUSE 2
#define SONG_ROOFTOP    3
#define SONG_VILLAGE    4
#define SONG_FORTRESS   5
#define SONG_TEMPLE     6
#define SONG_HOOD       7
#define SONG_PAGODA     8
#define SONG_COLOSSEUM  9
#define SONG_WALKOUT    10

/* assets/music.json: patterns, for bb_sfx() */
#define SFX_HIT                0
#define SFX_BLOCK              1
#define SFX_SPEC               2
#define SFX_KO                 3
#define SFX_DOCKS_1            4
#define SFX_DOCKS_BASS_1       5
#define SFX_RIM_5              6
#define SFX_DOCKS_2            7
#define SFX_DOCKS_BASS_2       8
#define SFX_AIR_BASE_1         9
#define SFX_AIR_BASE_BASS_1    10
#define SFX_MARCH_5            11
#define SFX_AIR_BASE_2         12
#define SFX_AIR_BASE_BASS_2    13
#define SFX_BATH_HOUSE_1       14
#define SFX_BATH_HOUSE_BASS_1  15
#define SFX_RIM_6              16
#define SFX_BATH_HOUSE_2       17
#define SFX_BATH_HOUSE_BASS_2  18
#define SFX_ROOFTOP_1          19
#define SFX_ROOFTOP_BASS_1     20
#define SFX_PUSH_5             21
#define SFX_ROOFTOP_2          22
#define SFX_ROOFTOP_BASS_2     23
#define SFX_VILLAGE_1          24
#define SFX_VILLAGE_BASS_1     25
#define SFX_VILLAGE_2          26
#define SFX_VILLAGE_BASS_2     27
#define SFX_FORTRESS_1         28
#define SFX_FORTRESS_BASS_1    29
#define SFX_CHIME_6            30
#define SFX_FORTRESS_2         31
#define SFX_FORTRESS_BASS_2    32
#define SFX_TEMPLE_1           33
#define SFX_TEMPLE_BASS_1      34
#define SFX_TEMPLE_2           35
#define SFX_TEMPLE_BASS_2      36
#define SFX_HOOD_1             37
#define SFX_HOOD_BASS_1        38
#define SFX_HIPHOP_8           39
#define SFX_HOOD_2             40
#define SFX_HOOD_BASS_2        41
#define SFX_PAGODA_1           42
#define SFX_PAGODA_BASS_1      43
#define SFX_FUNK_7             44
#define SFX_PAGODA_2           45
#define SFX_PAGODA_BASS_2      46
#define SFX_COLOSSEUM_1        47
#define SFX_COLOSSEUM_BASS_1   48
#define SFX_MARCH_8            49
#define SFX_COLOSSEUM_2        50
#define SFX_COLOSSEUM_BASS_2   51
#define SFX_WALKOUT_1          52
#define SFX_WALKOUT_BASS_38_38 53
#define SFX_WALKOUT_DRUMS      54
#define SFX_WALKOUT_BASS_36_41 55
#define SFX_WALKOUT_2          56

#endif /* ASSETS_H */

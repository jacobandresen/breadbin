/* gen/assets.h - written by the Breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* assets/sprites.json: sprite images, for bb_spr() */
#define SPR_FIREBALL        0
#define SPR_FIREBALL_TURNED 1
#define SPR_NUNCHAKU        2
#define SPR_NUNCHAKU_TURNED 3
#define SPR_STAR            4
#define SPR_STAR_2          5
#define SPR_BARREL          6
#define SPR_CAR_BACK        7
#define SPR_CAR_MIDDLE      8
#define SPR_CAR_FRONT       9
#define SPR_CAR_HALF        10
#define SPR_CAR_HALF_TURNED 11
#define SPR_COUNT           12

/* assets/sprites.json: pictures, for bb_picture(): bb_pictures[PIC_...] */
#define PIC_RYUKA_STAND_TOP       0
#define PIC_RYUKA_HURT_TOP        1
#define PIC_RYUKA_HIGH_KICK_TOP   2
#define PIC_BRUTUS_STAND_TOP      3
#define PIC_BRUTUS_HURT_TOP       4
#define PIC_BRUTUS_HIGH_KICK_TOP  5
#define PIC_KESTREL_STAND_TOP     6
#define PIC_KESTREL_HURT_TOP      7
#define PIC_KESTREL_HIGH_KICK_TOP 8
#define PIC_JADE_STAND_TOP        9
#define PIC_JADE_HURT_TOP         10
#define PIC_JADE_HIGH_KICK_TOP    11
#define PIC_REGENT_STAND_TOP      12
#define PIC_REGENT_HURT_TOP       13
#define PIC_REGENT_HIGH_KICK_TOP  14
#define PIC_KITE_STAND_TOP        15
#define PIC_KITE_HURT_TOP         16
#define PIC_KITE_HIGH_KICK_TOP    17
#define PIC_AURELIA_STAND_TOP     18
#define PIC_AURELIA_HURT_TOP      19
#define PIC_AURELIA_HIGH_KICK_TOP 20
#define PIC_MACK_STAND_TOP        21
#define PIC_MACK_HURT_TOP         22
#define PIC_MACK_HIGH_KICK_TOP    23
#define PIC_DRAKE_STAND_TOP       24
#define PIC_DRAKE_HURT_TOP        25
#define PIC_DRAKE_HIGH_KICK_TOP   26
#define PIC_LANCER_STAND_TOP      27
#define PIC_LANCER_HURT_TOP       28
#define PIC_LANCER_HIGH_KICK_TOP  29
extern const unsigned char *const bb_pictures[30];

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
#define TILE_HEADS       179
#define TILE_FAN         195
#define TILE_CONCRETE    215
#define TILE_COLUMN      217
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
#define TILE_APPLE       248
#define TILE_CRATES      252
#define TILE_POST        254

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
#define MORE_FACE_BRUTUS 4
#define MORE_FACE_KESTRL 8
#define MORE_FACE_JADE   12
#define MORE_FACE_REGENT 16
#define MORE_FACE_KITE   20
#define MORE_FACE_AURELA 24
#define MORE_FACE_MACK   28
#define MORE_FACE_DRAKE  32
#define MORE_FACE_LANCER 36
extern const unsigned char bb_more_tiles[40][8], bb_more_color[40];

/* assets/map.json: rooms, for bb_room() */
#define ROOM_ARENA      0
#define ROOM_THE_ISLAND 1
#define ROOM_THE_DOCKS  2
#define ROOM_AIR_BASE   3
#define ROOM_ROOFTOP    4
#define ROOM_TEMPLE     5
#define ROOM_THE_STREET 6
#define ROOM_PAGODA     7
#define ROOM_COLOSSEUM  8
#define ROOM_COUNT      9

/* assets/map.json: the rooms' own values, by room */
extern const unsigned char room_sky_high[9];
extern const unsigned char room_sky_middle[9];
extern const unsigned char room_sky_low[9];
extern const unsigned char room_ground[9];
extern const unsigned char room_people[9];
extern const unsigned char room_top[9];
extern const unsigned char room_front[9];
extern const unsigned char room_hills[9];
extern const unsigned char room_end[9];
extern const unsigned char room_tune[9];

/* assets/music.json: songs, for bb_music() */
#define SONG_DOCKS      0
#define SONG_THE_ISLAND 1
#define SONG_AIR_BASE   2
#define SONG_ROOFTOP    3
#define SONG_TEMPLE     4
#define SONG_HOOD       5
#define SONG_PAGODA     6
#define SONG_COLOSSEUM  7
#define SONG_WALKOUT    8

/* assets/music.json: patterns, for bb_sfx() */
#define SFX_HIT               0
#define SFX_BLOCK             1
#define SFX_SPEC              2
#define SFX_KO                3
#define SFX_GROAN             4
#define SFX_CRACK             5
#define SFX_CRASH             6
#define SFX_YELL              7
#define SFX_YELL_LOW          8
#define SFX_YELL_HIGH         9
#define SFX_SHRIEK            10
#define SFX_DOCKS_1           11
#define SFX_DOCKS_2           12
#define SFX_DOCKS_RIFF_1      13
#define SFX_DOCKS_RIFF_2      14
#define SFX_DOCKS_KIT         15
#define SFX_THE_ISLAND_1      16
#define SFX_THE_ISLAND_2      17
#define SFX_THE_ISLAND_RIFF_1 18
#define SFX_THE_ISLAND_RIFF_2 19
#define SFX_THE_ISLAND_DRUMS  20
#define SFX_THE_ISLAND_KIT    21
#define SFX_AIR_BASE_1        22
#define SFX_AIR_BASE_2        23
#define SFX_AIR_BASE_RIFF_1   24
#define SFX_AIR_BASE_RIFF_2   25
#define SFX_AIR_BASE_MARCH    26
#define SFX_AIR_BASE_KIT      27
#define SFX_ROOFTOP_1         28
#define SFX_ROOFTOP_2         29
#define SFX_ROOFTOP_RIFF_1    30
#define SFX_ROOFTOP_RIFF_2    31
#define SFX_ROOFTOP_KIT       32
#define SFX_TEMPLE_1          33
#define SFX_TEMPLE_2          34
#define SFX_TEMPLE_RIFF_1     35
#define SFX_TEMPLE_RIFF_2     36
#define SFX_TEMPLE_WOOD       37
#define SFX_TEMPLE_KIT        38
#define SFX_HOOD_1            39
#define SFX_HOOD_2            40
#define SFX_HOOD_RIFF_1       41
#define SFX_HOOD_RIFF_2       42
#define SFX_HOOD_KIT          43
#define SFX_HOOD_CUT          44
#define SFX_PAGODA_1          45
#define SFX_PAGODA_2          46
#define SFX_PAGODA_RIFF_1     47
#define SFX_PAGODA_RIFF_2     48
#define SFX_PAGODA_HANDS      49
#define SFX_PAGODA_KIT        50
#define SFX_COLOSSEUM_1       51
#define SFX_COLOSSEUM_2       52
#define SFX_COLOSSEUM_RIFF_1  53
#define SFX_COLOSSEUM_RIFF_2  54
#define SFX_COLOSSEUM_HORSE   55
#define SFX_COLOSSEUM_KIT     56
#define SFX_WALKOUT_1         57
#define SFX_WALKOUT_RIFF_1    58
#define SFX_WALKOUT_RIFF_2    59
#define SFX_WALKOUT_STAMP     60
#define SFX_WALKOUT_KIT       61
#define SFX_SILENCE_9         62
#define SFX_SWISH             63

#endif /* ASSETS_H */

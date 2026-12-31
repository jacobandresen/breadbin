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

/* assets/sprites.json: pictures, for bb_picture(): bb_pictures[PIC_...] */
#define PIC_GI_STAND       0
#define PIC_GI_WALK        1
#define PIC_GI_CROUCH      2
#define PIC_GI_GUARD       3
#define PIC_GI_HURT        4
#define PIC_GI_REEL        5
#define PIC_GI_FALL        6
#define PIC_GI_DOWN        7
#define PIC_GI_PUNCH       8
#define PIC_GI_HOOK        9
#define PIC_GI_UPPER       10
#define PIC_GI_CHAMBER     11
#define PIC_GI_KICK        12
#define PIC_GI_HIKICK      13
#define PIC_GI_SWEEP       14
#define PIC_GI_JUMP        15
#define PIC_GI_FLYKICK     16
#define PIC_GIANT_STAND    17
#define PIC_GIANT_WALK     18
#define PIC_GIANT_CROUCH   19
#define PIC_GIANT_GUARD    20
#define PIC_GIANT_HURT     21
#define PIC_GIANT_REEL     22
#define PIC_GIANT_FALL     23
#define PIC_GIANT_DOWN     24
#define PIC_GIANT_PUNCH    25
#define PIC_GIANT_HOOK     26
#define PIC_GIANT_UPPER    27
#define PIC_GIANT_CHAMBER  28
#define PIC_GIANT_KICK     29
#define PIC_GIANT_HIKICK   30
#define PIC_GIANT_SWEEP    31
#define PIC_GIANT_JUMP     32
#define PIC_GIANT_FLYKICK  33
#define PIC_RANGER_STAND   34
#define PIC_RANGER_WALK    35
#define PIC_RANGER_CROUCH  36
#define PIC_RANGER_GUARD   37
#define PIC_RANGER_HURT    38
#define PIC_RANGER_REEL    39
#define PIC_RANGER_FALL    40
#define PIC_RANGER_DOWN    41
#define PIC_RANGER_PUNCH   42
#define PIC_RANGER_HOOK    43
#define PIC_RANGER_UPPER   44
#define PIC_RANGER_CHAMBER 45
#define PIC_RANGER_KICK    46
#define PIC_RANGER_HIKICK  47
#define PIC_RANGER_SWEEP   48
#define PIC_RANGER_JUMP    49
#define PIC_RANGER_FLYKICK 50
#define PIC_SUIT_STAND     51
#define PIC_SUIT_WALK      52
#define PIC_SUIT_CROUCH    53
#define PIC_SUIT_GUARD     54
#define PIC_SUIT_HURT      55
#define PIC_SUIT_REEL      56
#define PIC_SUIT_FALL      57
#define PIC_SUIT_DOWN      58
#define PIC_SUIT_PUNCH     59
#define PIC_SUIT_HOOK      60
#define PIC_SUIT_UPPER     61
#define PIC_SUIT_CHAMBER   62
#define PIC_SUIT_KICK      63
#define PIC_SUIT_HIKICK    64
#define PIC_SUIT_SWEEP     65
#define PIC_SUIT_JUMP      66
#define PIC_SUIT_FLYKICK   67
#define PIC_LADY_STAND     68
#define PIC_LADY_WALK      69
#define PIC_LADY_CROUCH    70
#define PIC_LADY_GUARD     71
#define PIC_LADY_HURT      72
#define PIC_LADY_REEL      73
#define PIC_LADY_FALL      74
#define PIC_LADY_DOWN      75
#define PIC_LADY_PUNCH     76
#define PIC_LADY_HOOK      77
#define PIC_LADY_UPPER     78
#define PIC_LADY_CHAMBER   79
#define PIC_LADY_KICK      80
#define PIC_LADY_HIKICK    81
#define PIC_LADY_SWEEP     82
#define PIC_LADY_JUMP      83
#define PIC_LADY_FLYKICK   84
extern const unsigned char *const bb_pictures[85];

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
#define TILE_BRICK       248
#define TILE_JET_WINDOW  249
#define TILE_JET_NOSE    250
#define TILE_JET_FIN     251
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
#define MORE_FACE_BRUTUS 2
#define MORE_FACE_KESTRL 4
#define MORE_FACE_JADE   6
#define MORE_FACE_REGENT 8
#define MORE_FACE_KITE   10
#define MORE_FACE_AURELA 12
#define MORE_FACE_MACK   14
#define MORE_FACE_DRAKE  32
#define MORE_FACE_LANCER 34
extern const unsigned char bb_more_tiles[52][8], bb_more_color[52];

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

#endif /* ASSETS_H */

/* gen/assets.h - written by the Breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* assets/sprites.json: sprite images, for bb_spr() */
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
#define SPR_TANDEM       18
#define SPR_TANDEM_HI    19
#define SPR_COUNT        20

/* assets/tiles.json: tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_WINDOW               64
#define TILE_PARTY_WALL           66
#define TILE_WALL                 67
#define TILE_ROOF                 80
#define TILE_DOOR                 81
#define TILE_SUB_DOOR             82
#define TILE_DONE_DOOR            83
#define TILE_GLOW                 84
#define TILE_LOVE                 85
#define TILE_LETTERBOX            86
#define TILE_BIN                  87
#define TILE_PAVE                 88
#define TILE_FENCE                89
#define TILE_AWNING               90
#define TILE_LAWN                 91
#define TILE_BUSH                 92
#define TILE_WATER                93
#define TILE_RIPPLE               94
#define TILE_DASH                 95
#define TILE_SIDE_DASH            96
#define TILE_ZEBRA                97
#define TILE_CROSSING             98
#define TILE_BIKE_MARK            99
#define TILE_KERB                 100
#define TILE_LANE                 102
#define TILE_TREE                 104
#define TILE_TREE_FOOT            106
#define TILE_RAILING              108
#define TILE_COIN                 110
#define TILE_HEART                111
#define TILE_PAPERS               112
#define TILE_HOMES                113
#define TILE_WAY                  114
#define TILE_HERE                 115
#define TILE_LOGO                 131
#define TILE_LIGHT                132
#define TILE_WIRE_PAVE            133
#define TILE_WIRE                 134
#define TILE_LAMP                 135
#define TILE_PENNANT_PAVE         137
#define TILE_PENNANT              138
#define TILE_FLAG_UP              139
#define TILE_FLAG_UP_TIP          140
#define TILE_FLAG_DOWN            141
#define TILE_FLAG_DOWN_TIP        142
#define TILE_MAP_SUBSCRIBER       143
#define TILE_MAP_NEIGHBOUR        144
#define TILE_MAP_SUBSCRIBER_DRIVE 145
#define TILE_MAP_NEIGHBOUR_DRIVE  146
#define TILE_MAP_PARK             147
#define TILE_MAP_BAKERY           148
#define TILE_MAP_SIDE_STREET      149
#define TILE_MAP_BRIDGE           150
#define TILE_MAP_ROUND_TOWER      151
#define TILE_MAP_CORNER           152
#define TILE_MAP_CORNER_HOUSE     153
#define TILE_MAP_CHURCH           154
#define TILE_MAP_SQUARE           155
#define TILE_MAP_CAR              156
#define TILE_MAP_DOG              157
#define TILE_MAP_SPRINKLER        158
#define TILE_MAP_SKATER           159
#define TILE_MAP_VAN              160
#define TILE_MAP_PUDDLE           161
#define TILE_MAP_PIGEONS          162
#define TILE_MAP_CART             163
#define TILE_MAP_STALL            164
#define TILE_MAP_WALKER           165
#define TILE_MAP_CYCLIST          166
#define TILE_MAP_ONCOMING_CAR     167
#define TILE_MAP_ONCOMING_BUS     168
#define TILE_MAP_TOURIST          169
#define TILE_MAP_BUS_STOP         170

/* assets/tiles.json: tile flags, for bb_fget() and bb_flags_at() */
#define FLAG_SOLID  0x01
#define FLAG_LADDER 0x02
#define FLAG_HURT   0x04
#define FLAG_PICKUP 0x08
#define FLAG_FLAG4  0x10
#define FLAG_FLAG5  0x20
#define FLAG_FLAG6  0x40
#define FLAG_FLAG7  0x80

/* assets/map.json: rooms, for bb_room() */
#define ROOM_TITLE      0
#define ROOM_THE_STREET 1
#define ROOM_MONDAY     2
#define ROOM_TUESDAY    3
#define ROOM_WEDNESDAY  4
#define ROOM_THURSDAY   5
#define ROOM_FRIDAY     6
#define ROOM_SATURDAY   7
#define ROOM_SUNDAY     8
#define ROOM_COUNT      9

/* assets/map.json: the rooms' own values, by room */
extern const char *const room_name[9];
extern const char *const room_tell[9];
extern const unsigned char room_weather[9];

/* assets/music.json: songs, for bb_music() */
#define SONG_MORNING 0
#define SONG_RUSH    1
#define SONG_CANAL   2
#define SONG_GRUNGE  3
#define SONG_DISCO   4

/* assets/music.json: patterns, for bb_sfx() */
#define SFX_THROW           0
#define SFX_DELIVER         1
#define SFX_CRASH           2
#define SFX_RING            3
#define SFX_BARK            4
#define SFX_MORNING_LEAD_1  5
#define SFX_MORNING_BASS_1  6
#define SFX_MORNING_DRUMS_1 7
#define SFX_MORNING_LEAD_2  8
#define SFX_MORNING_BASS_2  9
#define SFX_MORNING_LEAD_3  10
#define SFX_MORNING_BASS_3  11
#define SFX_MORNING_LEAD_4  12
#define SFX_MORNING_BASS_4  13
#define SFX_RUSH_LEAD_1     14
#define SFX_RUSH_BASS_1     15
#define SFX_RUSH_DRUMS_1    16
#define SFX_RUSH_LEAD_2     17
#define SFX_RUSH_BASS_2     18
#define SFX_RUSH_LEAD_3     19
#define SFX_RUSH_BASS_3     20
#define SFX_RUSH_LEAD_4     21
#define SFX_RUSH_BASS_4     22
#define SFX_CANAL_LEAD_1    23
#define SFX_CANAL_BASS_1    24
#define SFX_CANAL_DRUMS_1   25
#define SFX_CANAL_LEAD_2    26
#define SFX_CANAL_BASS_2    27
#define SFX_CANAL_LEAD_3    28
#define SFX_CANAL_BASS_3    29
#define SFX_CANAL_LEAD_4    30
#define SFX_CANAL_BASS_4    31
#define SFX_GRUNGE_LEAD_1   32
#define SFX_GRUNGE_BASS_1   33
#define SFX_GRUNGE_DRUMS_1  34
#define SFX_GRUNGE_LEAD_2   35
#define SFX_GRUNGE_BASS_2   36
#define SFX_GRUNGE_LEAD_3   37
#define SFX_GRUNGE_BASS_3   38
#define SFX_GRUNGE_LEAD_4   39
#define SFX_GRUNGE_BASS_4   40
#define SFX_DISCO_LEAD_1    41
#define SFX_DISCO_BASS_1    42
#define SFX_DISCO_LEAD_2    43
#define SFX_DISCO_BASS_2    44
#define SFX_DISCO_LEAD_3    45
#define SFX_DISCO_BASS_3    46
#define SFX_DISCO_LEAD_4    47

#endif /* ASSETS_H */

/* gen/assets.h - written by the Breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* assets/sprites.json: sprite images, for bb_spr() */
#define SPR_CANNON      0
#define SPR_LASER       1
#define SPR_BOMB        2
#define SPR_SAUCER      3
#define SPR_DIVER_SQUID 4
#define SPR_DIVER_CRAB  5
#define SPR_DIVER_OCTO  6
#define SPR_MOTHER      7
#define SPR_RAY         8
#define SPR_BURST       9
#define SPR_POINTS      10
#define SPR_COUNT       11

/* assets/tiles.json: tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_SQUID      64
#define TILE_CRAB       76
#define TILE_OCTO       88
#define TILE_SHIELD_TOP 100
#define TILE_SHIELD_LOW 103
#define TILE_STAR       106
#define TILE_COIN       107
#define TILE_HEART      108
#define TILE_GROUND     109
#define TILE_SKY        110
#define TILE_LOGO       127
#define TILE_CITY       130
#define TILE_CITY_2     131
#define TILE_CITY_3     132
#define TILE_CITY_4     133
#define TILE_CITY_5     134
#define TILE_CITY_6     135
#define TILE_CITY_7     136
#define TILE_CITY_8     137
#define TILE_CITY_9     138
#define TILE_CITY_10    139
#define TILE_CITY_11    140
#define TILE_CITY_12    141
#define TILE_CITY_13    142
#define TILE_CITY_14    143
#define TILE_CITY_15    144
#define TILE_CITY_16    145
#define TILE_CITY_17    146
#define TILE_CITY_18    147
#define TILE_MOON       148
#define TILE_MOON_2     149
#define TILE_MOON_3     150
#define TILE_MOON_4     151
#define TILE_MOON_5     152
#define TILE_MOON_6     153
#define TILE_MOON_7     154
#define TILE_MOON_8     155
#define TILE_MOON_9     156
#define TILE_MOON_10    157
#define TILE_MOON_11    244
#define TILE_MOON_12    245
#define TILE_MOON_13    246
#define TILE_MOON_14    247
#define TILE_MOON_15    248
#define TILE_MOON_16    249
#define TILE_MOON_17    250
#define TILE_MOON_18    251
#define TILE_MOON_19    252
#define TILE_MOON_20    253
#define TILE_MOON_21    254

/* assets/tiles.json: tile flags, for bb_fget() and bb_flags_at() */
#define FLAG_SOLID  0x01
#define FLAG_ALIEN  0x02
#define FLAG_SHIELD 0x04
#define FLAG_FLAG3  0x08
#define FLAG_FLAG4  0x10
#define FLAG_FLAG5  0x20
#define FLAG_FLAG6  0x40
#define FLAG_FLAG7  0x80

/* assets/map.json: rooms, for bb_room() */
#define ROOM_TITLE 0
#define ROOM_STAGE 1
#define ROOM_COUNT 2

/* assets/music.json: songs, for bb_music() */
#define SONG_INVASION   0
#define SONG_OCCUPATION 1
#define SONG_MOTHERSHIP 2

/* assets/music.json: patterns, for bb_sfx() */
#define SFX_STEP_1             0
#define SFX_STEP_2             1
#define SFX_STEP_3             2
#define SFX_STEP_4             3
#define SFX_SHOOT              4
#define SFX_BOOM               5
#define SFX_UFO                6
#define SFX_CLEAR              7
#define SFX_CHARGE             8
#define SFX_BEAM               9
#define SFX_INVASION_LEAD_1    10
#define SFX_INVASION_BASS_1    11
#define SFX_INVASION_DRUMS_1   12
#define SFX_INVASION_LEAD_2    13
#define SFX_INVASION_BASS_2    14
#define SFX_INVASION_LEAD_3    15
#define SFX_INVASION_BASS_3    16
#define SFX_INVASION_LEAD_4    17
#define SFX_INVASION_BASS_4    18
#define SFX_OCCUPATION_LEAD_1  19
#define SFX_OCCUPATION_BASS_1  20
#define SFX_OCCUPATION_DRUMS_1 21
#define SFX_OCCUPATION_LEAD_2  22
#define SFX_OCCUPATION_BASS_2  23
#define SFX_OCCUPATION_LEAD_3  24
#define SFX_OCCUPATION_BASS_3  25
#define SFX_OCCUPATION_LEAD_4  26
#define SFX_OCCUPATION_BASS_4  27
#define SFX_MOTHERSHIP_LEAD_1  28
#define SFX_MOTHERSHIP_BASS_1  29
#define SFX_MOTHERSHIP_DRUMS_1 30
#define SFX_MOTHERSHIP_LEAD_2  31
#define SFX_MOTHERSHIP_BASS_2  32

#endif /* ASSETS_H */

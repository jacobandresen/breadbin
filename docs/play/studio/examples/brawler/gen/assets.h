/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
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
#define SPR_COUNT           24

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_HP       64
#define TILE_HP_EMPTY 65
#define TILE_COIN     66
#define TILE_WON      67
#define TILE_TO_WIN   68
#define TILE_FACE     69
#define TILE_LOGO     95
#define TILE_DIGIT    96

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
#define ROOM_ARENA 0
#define ROOM_TITLE 1
#define ROOM_COUNT 2

/* songs, for bb_music() */
#define SONG_FIGHT  0
#define SONG_DOJO   1
#define SONG_TEMPLE 2

/* patterns, for bb_sfx() */
#define SFX_FIGHT_LEAD   0
#define SFX_FIGHT_BASS   1
#define SFX_FIGHT_DRUMS  2
#define SFX_HIT          3
#define SFX_BLOCK        4
#define SFX_SPEC         5
#define SFX_KO           6
#define SFX_FIGHT_LEAD_B 7
#define SFX_FIGHT_BASS_B 8
#define SFX_DOJO_LEAD    9
#define SFX_DOJO_BASS    10
#define SFX_TEMPLE_LEAD  11
#define SFX_TEMPLE_BASS  12

#endif /* ASSETS_H */

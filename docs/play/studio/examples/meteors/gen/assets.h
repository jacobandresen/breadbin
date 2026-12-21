/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
#define SPR_SHIP_0  0
#define SPR_SHIP_1  1
#define SPR_SHIP_2  2
#define SPR_SHIP_3  3
#define SPR_SHIP_4  4
#define SPR_SHIP_5  5
#define SPR_SHIP_6  6
#define SPR_SHIP_7  7
#define SPR_SHIP_8  8
#define SPR_SHIP_9  9
#define SPR_SHIP_10 10
#define SPR_SHIP_11 11
#define SPR_SHIP_12 12
#define SPR_SHIP_13 13
#define SPR_SHIP_14 14
#define SPR_SHIP_15 15
#define SPR_SHOT    16
#define SPR_ESHOT   17
#define SPR_SAUCER  18
#define SPR_CRYSTAL 19
#define SPR_COUNT   20

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_RULE 64
#define TILE_LOGO 95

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
#define ROOM_COUNT 1

/* songs, for bb_music() */
#define SONG_SPACE 0
#define SONG_DRIFT 1
#define SONG_PULSE 2

/* patterns, for bb_sfx() */
#define SFX_BEAT_A      0
#define SFX_BEAT_B      1
#define SFX_FIRE        2
#define SFX_BOOM        3
#define SFX_CRYSTAL     4
#define SFX_WARP        5
#define SFX_SPACE_ARP   6
#define SFX_SPACE_PAD   7
#define SFX_SPACE_DRUMS 8
#define SFX_SPACE_ARP_B 9
#define SFX_SPACE_PAD_B 10
#define SFX_DRIFT_ARP   11
#define SFX_DRIFT_PAD   12
#define SFX_PULSE_ARP   13
#define SFX_PULSE_PAD   14

#endif /* ASSETS_H */

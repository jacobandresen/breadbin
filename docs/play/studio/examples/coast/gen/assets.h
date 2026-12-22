/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
#define SPR_BODY      0
#define SPR_BODY_R    1
#define SPR_CABIN     2
#define SPR_CABIN_R   3
#define SPR_TRIM      4
#define SPR_HATCH_8   5
#define SPR_HATCH_12  6
#define SPR_HATCH_18  7
#define SPR_HATCH_24  8
#define SPR_VAN_8     9
#define SPR_VAN_12    10
#define SPR_VAN_18    11
#define SPR_VAN_24    12
#define SPR_TRUCK_8   13
#define SPR_TRUCK_12  14
#define SPR_TRUCK_18  15
#define SPR_TRUCK_24  16
#define SPR_HOUSE_8   17
#define SPR_HOUSE_12  18
#define SPR_HOUSE_18  19
#define SPR_HOUSE_24  20
#define SPR_TREE_8    21
#define SPR_TREE_12   22
#define SPR_TREE_18   23
#define SPR_TREE_24   24
#define SPR_BOTTLE_8  25
#define SPR_BOTTLE_12 26
#define SPR_BOTTLE_18 27
#define SPR_BOTTLE_24 28
#define SPR_CARD_8    29
#define SPR_CARD_12   30
#define SPR_CARD_18   31
#define SPR_CARD_24   32
#define SPR_COUNT     33

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_LAND   64
#define TILE_COIN   65
#define TILE_BOTTLE 66
#define TILE_LOGO   82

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
#define ROOM_DRIVE 1
#define ROOM_COUNT 2

/* songs, for bb_music() */
#define SONG_CALYPSO 0
#define SONG_SURF    1
#define SONG_BOSSA   2

/* patterns, for bb_sfx() */
#define SFX_CAL_LEAD    0
#define SFX_CAL_BASS    1
#define SFX_SURF_LEAD   2
#define SFX_SURF_BASS   3
#define SFX_BOS_LEAD    4
#define SFX_BOS_BASS    5
#define SFX_COAST_DRUMS 6
#define SFX_BOOST       7
#define SFX_BUMP        8
#define SFX_CAL_LEAD_B  9
#define SFX_SURF_LEAD_B 10
#define SFX_BOS_LEAD_B  11

#endif /* ASSETS_H */

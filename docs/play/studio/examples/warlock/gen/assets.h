/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
#define SPR_WIZ_1  0
#define SPR_WIZ_2  1
#define SPR_WRAITH 2
#define SPR_HOUND  3
#define SPR_WHELP  4
#define SPR_BOLT   5
#define SPR_COUNT  6

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_WALL     64
#define TILE_RUNE     65
#define TILE_LIT_RUNE 66
#define TILE_COBBLE   67
#define TILE_TORCH    68
#define TILE_BANNER   69
#define TILE_LOGO     95

/* tile flags, for bb_fget() and bb_flags_at() */
#define FLAG_SOLID 0x01
#define FLAG_RUNE  0x02
#define FLAG_FLAG2 0x04
#define FLAG_FLAG3 0x08
#define FLAG_FLAG4 0x10
#define FLAG_FLAG5 0x20
#define FLAG_FLAG6 0x40
#define FLAG_FLAG7 0x80

/* rooms, for bb_room() */
#define ROOM_TITLE 0
#define ROOM_CHM_1 1
#define ROOM_CHM_2 2
#define ROOM_COUNT 3

/* songs, for bb_music() */
#define SONG_CRYPT 0
#define SONG_WHELP 1

/* patterns, for bb_sfx() */
#define SFX_CRYPT_LEAD   0
#define SFX_CRYPT_BASS   1
#define SFX_BOLT         2
#define SFX_REVEAL       3
#define SFX_BOOM         4
#define SFX_RUNE         5
#define SFX_CRYPT_PULSE  6
#define SFX_CRYPT_LEAD_B 7
#define SFX_CRYPT_BASS_B 8
#define SFX_WHELP_LEAD   9
#define SFX_WHELP_BASS   10
#define SFX_WHELP_DRUMS  11

#endif /* ASSETS_H */

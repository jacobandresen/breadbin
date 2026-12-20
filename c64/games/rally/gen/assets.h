/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
#define SPR_PAD_L 0
#define SPR_PAD_R 1
#define SPR_BALL 2
#define SPR_COUNT 3

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_RAIL 64
#define TILE_NET 65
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
#define ROOM_COURT 1
#define ROOM_COUNT 2

/* songs, for bb_music() */
#define SONG_THEME 0

/* patterns, for bb_sfx() */
#define SFX_RALLY_LEAD 0
#define SFX_RALLY_BASS 1
#define SFX_RALLY_DRUMS 2
#define SFX_HIT_L 3
#define SFX_HIT_R 4
#define SFX_WALL 5
#define SFX_POINT 6
#define SFX_WIN 7
#define SFX_RALLY_LEAD_B 8
#define SFX_RALLY_BASS_B 9

#endif

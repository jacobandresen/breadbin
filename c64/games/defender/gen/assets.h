/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
#define SPR_CANNON 0
#define SPR_LASER 1
#define SPR_BOMB 2
#define SPR_SAUCER 3
#define SPR_DIVER 4
#define SPR_MOTHER 5
#define SPR_RAY 6
#define SPR_COUNT 7

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_SQUID_A 64
#define TILE_SQUID_B 65
#define TILE_CRAB_A 66
#define TILE_CRAB_B 67
#define TILE_OCTO_A 68
#define TILE_OCTO_B 69
#define TILE_SHIELD_3 70
#define TILE_SHIELD_2 71
#define TILE_SHIELD_1 72
#define TILE_GROUND 73
#define TILE_CITY_A 74
#define TILE_CITY_B 75
#define TILE_MOON_1 76
#define TILE_STAR 77
#define TILE_MOON_2 78
#define TILE_MOON_3 79
#define TILE_LOGO 95
#define TILE_MOON_4 96

/* tile flags, for bb_fget() and bb_flags_at() */
#define FLAG_SOLID 0x01
#define FLAG_ALIEN 0x02
#define FLAG_SHIELD 0x04
#define FLAG_FLAG3 0x08
#define FLAG_FLAG4 0x10
#define FLAG_FLAG5 0x20
#define FLAG_FLAG6 0x40
#define FLAG_FLAG7 0x80

/* rooms, for bb_room() */
#define ROOM_TITLE 0
#define ROOM_STAGE 1
#define ROOM_COUNT 2

/* songs, for bb_music() */
#define SONG_TITLE 0

/* patterns, for bb_sfx() */
#define SFX_STEP_1 0
#define SFX_STEP_2 1
#define SFX_STEP_3 2
#define SFX_STEP_4 3
#define SFX_SHOOT 4
#define SFX_BOOM 5
#define SFX_UFO 6
#define SFX_CLEAR 7
#define SFX_TITLE_LEAD 8
#define SFX_TITLE_BASS 9
#define SFX_TITLE_DRUMS 10
#define SFX_TITLE_LEAD_B 11
#define SFX_TITLE_BASS_B 12

#endif

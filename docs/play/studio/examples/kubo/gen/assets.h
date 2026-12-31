/* gen/assets.h - written by the Breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* assets/sprites.json: sprite images, for bb_spr() */
#define SPR_KUBO    0
#define SPR_KUBO_2  1
#define SPR_SHADOW  2
#define SPR_DIE_1   3
#define SPR_DIE_2   4
#define SPR_DIE_3   5
#define SPR_DIE_4   6
#define SPR_DIE_5   7
#define SPR_DIMMER  8
#define SPR_GLITCH  9
#define SPR_COMET   10
#define SPR_STAR    11
#define SPR_LANDING 12
#define SPR_NOWHERE 13
#define SPR_WAY     14
#define SPR_POINTS  18
#define SPR_COUNT   19

/* assets/tiles.json: tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_STAR             64
#define TILE_STAR_2           65
#define TILE_GLOW             66
#define TILE_FRAME            67
#define TILE_BALLOON          77
#define TILE_BALLOON_R        78
#define TILE_BALLOON_STRING   79
#define TILE_BALLOON_END      80
#define TILE_COIN             81
#define TILE_HEART            82
#define TILE_BAR              83
#define TILE_LOGO             99
#define TILE_CUBE             100
#define TILE_MAP_CUBE         204
#define TILE_MAP_START        205
#define TILE_MAP_LAMP         206
#define TILE_MAP_CRACKED_CUBE 207
#define TILE_MAP_SWITCH       208
#define TILE_MAP_SPRING       209

/* assets/tiles.json: tile flags, for bb_fget() and bb_flags_at() */
#define FLAG_SOLID 0x01
#define FLAG_FLAG1 0x02
#define FLAG_FLAG2 0x04
#define FLAG_FLAG3 0x08
#define FLAG_FLAG4 0x10
#define FLAG_FLAG5 0x20
#define FLAG_FLAG6 0x40
#define FLAG_FLAG7 0x80

/* assets/map.json: rooms, for bb_room() */
#define ROOM_TITLE           0
#define ROOM_BOARD           1
#define ROOM_CLEAR           2
#define ROOM_FIRST_LIGHT     3
#define ROOM_LAMPLIGHT       4
#define ROOM_THIN_ICE        5
#define ROOM_NIGHT_SHIFT     6
#define ROOM_SPRINGTIME      7
#define ROOM_STARLIGHT       8
#define ROOM_MIXTAPE         9
#define ROOM_HOURGLASS       10
#define ROOM_CHECKERS        11
#define ROOM_TWIN_PEAKS      12
#define ROOM_BRIDGES         13
#define ROOM_LANTERNS        14
#define ROOM_STEPPING_STONES 15
#define ROOM_GRAND_STAIR     16
#define ROOM_COUNT           17

/* assets/map.json: the rooms' own values, by room */
extern const char *const room_name[17];
extern const char *const room_tip[17];
extern const unsigned char room_bonus[17];
extern const unsigned char room_die_first[17];
extern const unsigned char room_die_every[17];
extern const unsigned char room_shadow_first[17];
extern const unsigned char room_shadow_every[17];
extern const unsigned char room_moth_first[17];
extern const unsigned char room_moth_every[17];
extern const unsigned char room_glitch_first[17];
extern const unsigned char room_glitch_every[17];
extern const unsigned char room_comet_first[17];
extern const unsigned char room_comet_every[17];

/* assets/music.json: songs, for bb_music() */
#define SONG_TWINKLE    0
#define SONG_HOPSCOTCH  1
#define SONG_NIGHTLIGHT 2
#define SONG_CIRCUIT    3

/* assets/music.json: patterns, for bb_sfx() */
#define SFX_HOP                0
#define SFX_LIGHT              1
#define SFX_STOMP              2
#define SFX_FALL               3
#define SFX_CLEAR              4
#define SFX_LIGHT_2            5
#define SFX_LIGHT_3            6
#define SFX_LIGHT_4            7
#define SFX_TWINKLE_LEAD_1     8
#define SFX_TWINKLE_BASS_1     9
#define SFX_TWINKLE_LEAD_2     10
#define SFX_TWINKLE_BASS_2     11
#define SFX_HOPSCOTCH_LEAD_1   12
#define SFX_HOPSCOTCH_BASS_1   13
#define SFX_HOPSCOTCH_DRUMS_1  14
#define SFX_HOPSCOTCH_LEAD_2   15
#define SFX_HOPSCOTCH_BASS_2   16
#define SFX_NIGHTLIGHT_LEAD_1  17
#define SFX_NIGHTLIGHT_BASS_1  18
#define SFX_NIGHTLIGHT_DRUMS_1 19
#define SFX_NIGHTLIGHT_LEAD_2  20
#define SFX_NIGHTLIGHT_BASS_2  21
#define SFX_CIRCUIT_LEAD_1     22
#define SFX_CIRCUIT_BASS_1     23
#define SFX_CIRCUIT_DRUMS_1    24
#define SFX_CIRCUIT_LEAD_2     25
#define SFX_CIRCUIT_BASS_2     26

#endif /* ASSETS_H */

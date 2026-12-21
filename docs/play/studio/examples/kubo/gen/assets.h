/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
#define SPR_KUBO   0
#define SPR_KUBO_2 1
#define SPR_SHADOW 2
#define SPR_DIE    3
#define SPR_DIMMER 4
#define SPR_GLITCH 5
#define SPR_COMET  6
#define SPR_STAR   7
#define SPR_COUNT  8

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_TOP_L          64
#define TILE_TOP_M          65
#define TILE_TOP_R          66
#define TILE_SIDE_L         67
#define TILE_SIDE_R         68
#define TILE_CRACK          69
#define TILE_CRACK_2        70
#define TILE_LAMP           71
#define TILE_LAMP_R         72
#define TILE_SWITCH         73
#define TILE_SWITCH_R       74
#define TILE_SPRING         75
#define TILE_SPRING_R       76
#define TILE_BALLOON        77
#define TILE_BALLOON_R      78
#define TILE_BALLOON_STRING 79
#define TILE_BALLOON_END    80
#define TILE_COIN           81
#define TILE_HEART          82
#define TILE_LOGO           99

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
#define ROOM_BOARD 1
#define ROOM_COUNT 2

/* songs, for bb_music() */
#define SONG_HOP    0
#define SONG_TROPIC 1
#define SONG_FUNK   2

/* patterns, for bb_sfx() */
#define SFX_HOP_LEAD    0
#define SFX_HOP_BASS    1
#define SFX_HOP         2
#define SFX_LIGHT       3
#define SFX_STOMP       4
#define SFX_FALL        5
#define SFX_CLEAR       6
#define SFX_HOP_BEAT    7
#define SFX_HOP_LEAD_B  8
#define SFX_HOP_BASS_B  9
#define SFX_TROPIC_LEAD 10
#define SFX_TROPIC_BASS 11
#define SFX_FUNK_LEAD   12
#define SFX_FUNK_BASS   13
#define SFX_LIGHT_2     14
#define SFX_LIGHT_3     15
#define SFX_LIGHT_4     16

#endif /* ASSETS_H */

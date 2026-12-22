/* gen/assets.h - written by the breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* sprite images, for bb_spr() */
#define SPR_P38         0
#define SPR_WINGMAN     1
#define SPR_FOE         2
#define SPR_GIANT_LEFT  3
#define SPR_GIANT_RIGHT 4
#define SPR_SMOKE       5
#define SPR_SHOT        6
#define SPR_CRATE       7
#define SPR_COUNT       8

/* tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_SWELL        64
#define TILE_JUNGLE       65
#define TILE_SAND         66
#define TILE_DECK         67
#define TILE_SWELL_LEFT   68
#define TILE_SWELL_RIGHT  69
#define TILE_SPRAY        70
#define TILE_DECK_LINE    71
#define TILE_DECK_LEFT    72
#define TILE_DECK_RIGHT   73
#define TILE_HEART        74
#define TILE_BAR          75
#define TILE_BAR_EMPTY    76
#define TILE_COIN         79
#define TILE_LOGO         95
#define TILE_CLOUD        100
#define TILE_SMALL_CLOUD  148
#define TILE_ISLAND       169
#define TILE_SMALL_ISLAND 219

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
#define ROOM_SEA   1
#define ROOM_COUNT 2

/* songs, for bb_music() */
#define SONG_RAID 0
#define SONG_BOSS 1

/* patterns, for bb_sfx() */
#define SFX_RAID_LEAD   0
#define SFX_RAID_BASS   1
#define SFX_RAID_DRUMS  2
#define SFX_GUN         3
#define SFX_BOOM        4
#define SFX_PICKUP      5
#define SFX_RAID_LEAD_B 6
#define SFX_RAID_BASS_B 7
#define SFX_BOSS_LEAD   8
#define SFX_BOSS_BASS   9

#endif /* ASSETS_H */

/* gen/assets.h - written by the Breadbin Studio from the assets/ folder.
 * Change the assets in the Studio's editors: this file is made again on every build. */
#ifndef ASSETS_H
#define ASSETS_H

/* assets/sprites.json: sprite images, for bb_spr() */
#define SPR_FIGHTER_L2  0
#define SPR_FIGHTER_L1  1
#define SPR_FIGHTER     2
#define SPR_FIGHTER_R1  3
#define SPR_FIGHTER_R2  4
#define SPR_FOE_0       5
#define SPR_FOE_1       6
#define SPR_FOE_2       7
#define SPR_FOE_3       8
#define SPR_FOE_4       9
#define SPR_FOE_5       10
#define SPR_FOE_6       11
#define SPR_FOE_7       12
#define SPR_FOE_8       13
#define SPR_FOE_9       14
#define SPR_FOE_10      15
#define SPR_FOE_11      16
#define SPR_FOE_12      17
#define SPR_FOE_13      18
#define SPR_FOE_14      19
#define SPR_FOE_15      20
#define SPR_FOE_BANK_0  21
#define SPR_FOE_BANK_1  22
#define SPR_FOE_BANK_2  23
#define SPR_FOE_BANK_3  24
#define SPR_FOE_BANK_4  25
#define SPR_FOE_BANK_5  26
#define SPR_FOE_BANK_6  27
#define SPR_FOE_BANK_7  28
#define SPR_FOE_BANK_8  29
#define SPR_FOE_BANK_9  30
#define SPR_FOE_BANK_10 31
#define SPR_FOE_BANK_11 32
#define SPR_FOE_BANK_12 33
#define SPR_FOE_BANK_13 34
#define SPR_FOE_BANK_14 35
#define SPR_FOE_BANK_15 36
#define SPR_GIANT_LEFT  37
#define SPR_GIANT_RIGHT 38
#define SPR_SMOKE       39
#define SPR_SHOT        40
#define SPR_MOTOR       41
#define SPR_CRATE       42
#define SPR_ARROW       43
#define SPR_MEDAL       44
#define SPR_COUNT       45

/* assets/tiles.json: tiles (0..63 are the font, in screen-code order), for bb_set_tile() */
#define TILE_SWELL        64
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
#define TILE_AIM          77
#define TILE_RAY          78
#define TILE_COIN         79
#define TILE_LOGO         95
#define TILE_CLOUD        100
#define TILE_SMALL_CLOUD  148
#define TILE_ISLAND       169
#define TILE_SMALL_ISLAND 219
#define TILE_FLAK_GUN     237
#define TILE_CRATER       238
#define TILE_FIELD        240
#define TILE_HEDGE        244
#define TILE_STREET       245
#define TILE_ROOF         246
#define TILE_BOW_LEFT     248
#define TILE_BOW_RIGHT    249
#define TILE_DECK_SEAM    250
#define TILE_BRIDGE       251
#define TILE_MAP_GUN      253
#define TILE_MAP_LASER    254
#define TILE_MAP_HULL     255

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
#define ROOM_TITLE   0
#define ROOM_SEA     1
#define ROOM_LEVEL_1 2
#define ROOM_LEVEL_2 3
#define ROOM_LEVEL_3 4
#define ROOM_LEVEL_4 5
#define ROOM_LEVEL_5 6
#define ROOM_LEVEL_6 7
#define ROOM_LEVEL_7 8
#define ROOM_COUNT   9

/* assets/map.json: the rooms' own values, by room */
extern const char *const room_giant[9];
extern const unsigned int room_kills[9];
extern const unsigned int room_hits[9];
extern const unsigned char room_burst[9];
extern const unsigned char room_fans[9];
extern const unsigned char room_aims[9];
extern const unsigned char room_sweeps[9];
extern const unsigned char room_curtains[9];

/* assets/music.json: songs, for bb_music() */
#define SONG_ANTHEM 0
#define SONG_RAID   1

/* assets/music.json: patterns, for bb_sfx() */
#define SFX_GUN             0
#define SFX_BOOM            1
#define SFX_LASER           2
#define SFX_PICKUP          3
#define SFX_ANTHEM_LEAD_1   4
#define SFX_ANTHEM_LEAD_2   5
#define SFX_ANTHEM_BASS_2   6
#define SFX_ANTHEM_DRUMS_3  7
#define SFX_ANTHEM_LEAD_4   8
#define SFX_ANTHEM_DRUMS_4  9
#define SFX_ANTHEM_LEAD_5   10
#define SFX_ANTHEM_BASS_5   11
#define SFX_ANTHEM_DRUMS_5  12
#define SFX_ANTHEM_LEAD_6   13
#define SFX_ANTHEM_LEAD_7   14
#define SFX_ANTHEM_BASS_7   15
#define SFX_ANTHEM_LEAD_8   16
#define SFX_ANTHEM_LEAD_11  17
#define SFX_ANTHEM_BASS_11  18
#define SFX_ANTHEM_LEAD_12  19
#define SFX_ANTHEM_LEAD_13  20
#define SFX_ANTHEM_BASS_13  21
#define SFX_ANTHEM_LEAD_14  22
#define SFX_ANTHEM_BASS_15  23
#define SFX_ANTHEM_BASS_17  24
#define SFX_ANTHEM_DRUMS_18 25
#define SFX_RAID_LEAD_1     26
#define SFX_RAID_BASS_1     27
#define SFX_RAID_DRUMS_1    28
#define SFX_RAID_LEAD_2     29
#define SFX_RAID_BASS_2     30
#define SFX_RAID_DRUMS_2    31
#define SFX_RAID_LEAD_3     32
#define SFX_RAID_BASS_3     33
#define SFX_RAID_DRUMS_9    34
#define SFX_RAID_LEAD_10    35
#define SFX_RAID_BASS_10    36
#define SFX_RAID_DRUMS_10   37
#define SFX_RAID_LEAD_11    38
#define SFX_RAID_BASS_11    39
#define SFX_RAID_LEAD_12    40
#define SFX_RAID_BASS_12    41
#define SFX_RAID_BASS_13    42
#define SFX_RAID_LEAD_14    43
#define SFX_RAID_BASS_14    44
#define SFX_RAID_DRUMS_14   45
#define SFX_RAID_LEAD_15    46
#define SFX_RAID_DRUMS_15   47
#define SFX_RAID_LEAD_16    48
#define SFX_RAID_LEAD_17    49
#define SFX_RAID_LEAD_18    50
#define SFX_RAID_LEAD_19    51
#define SFX_RAID_BASS_19    52
#define SFX_RAID_LEAD_20    53
#define SFX_RAID_BASS_20    54
#define SFX_RAID_LEAD_21    55
#define SFX_RAID_BASS_21    56
#define SFX_THRASH_LEAD_1   57
#define SFX_THRASH_BASS_1   58
#define SFX_THRASH_DRUMS_1  59
#define SFX_THRASH_LEAD_2   60
#define SFX_THRASH_BASS_2   61
#define SFX_THRASH_DRUMS_2  62
#define SFX_THRASH_DRUMS_3  63
#define SFX_THRASH_LEAD_7   64
#define SFX_THRASH_BASS_7   65
#define SFX_THRASH_DRUMS_7  66
#define SFX_THRASH_LEAD_8   67
#define SFX_THRASH_LEAD_9   68
#define SFX_THRASH_LEAD_10  69
#define SFX_THRASH_LEAD_11  70
#define SFX_THRASH_LEAD_12  71
#define SFX_THRASH_LEAD_13  72
#define SFX_MEDAL           73

#endif /* ASSETS_H */

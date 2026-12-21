/* Raider - carrier-launched vertical fighter sweep (1P or 2P wingman).
 * Made with the breadbin Studio.
 *
 *   left/right  steer (double-tap to break)    up/down  throttle (don't stall!)
 *   fire        guns                           2P port 1: wingman (join any time!)
 *
 * Take off from the carrier, shoot down formations until the lone ace arrives,
 * then bring down the giant bomber at the end of each of the seven levels. */

#include "bb.h"
#include "assets.h"

/* Extended tile indices defined in assets.mjs (70..79) */
#define T_SEA_SWELL    70
#define T_SEA_BAND     71
#define T_SEA_SHADOW   72
#define T_ISLAND_SHORE 73
#define T_HEART        74
#define T_GAUGE_BAR    75
#define T_GAUGE_TOP    76
#define T_GAUGE_SIDE   77
#define T_GAUGE_EMPTY  78
#define T_COIN         79

#define SLOT_P1        0
#define SLOT_P2        1
#define SLOT_SHOT      2
#define SLOT_FOE0      3
#define SLOT_FOE1      4
#define SLOT_FOE2      5
#define SLOT_DROP      6
#define SLOT_BOSS      7

/* Logical sky coordinates: 0..4000 (square sky; 50 frames/sec). */
#define SKY       4000
#define STEER_SPD 40 /* 0.5 SKY/sec = 40 units/frame */
#define BREAK_SPD 40 /* 0.15 SKY over 15 frames = 600 units */
#define BREAK_DUR 15
#define BREAK_CD  200 /* 4.0 seconds */

/* Game states */
#define ST_TITLE    0
#define ST_TAKEOFF  1
#define ST_PLAY     2
#define ST_CONTINUE 3
#define ST_WON      4

/* Enemy plane kinds */
#define PK_NONE    0
#define PK_FIGHTER 1
#define PK_RAIDER  2
#define PK_ACE     3

/* Pickups / sea objects */
#define DR_NONE   0
#define DR_CRATE  1
#define DR_GUN    2
#define DR_REPAIR 3
#define DR_BOAT   4
#define DR_RAFT   5

/* Giant aiming mode bits */
#define BM_FAN     1
#define BM_AIM     2
#define BM_SWEEP   4
#define BM_CURTAIN 8

/* Turret kinds */
#define TK_NONE  0
#define TK_GUN   1
#define TK_LASER 2

/* Pool sizes */
#define MAX_PSHOTS  24
#define MAX_ESHOTS  20
#define MAX_PLANES  10
#define MAX_DROPS   8
#define MAX_ISLANDS 3
#define MAX_FLAK    8
#define MAX_TURRETS 12

#define BURN_DUR    50 /* 1.0 sec fall; first 60% (< 30) chains */
#define BURN_CHAIN  30

/* Per-gun-step tables (guns 1..5) */
static const unsigned char GUN_ROUNDS[5] = {2, 3, 5, 6, 8};
static const unsigned char GUN_CD[5] = {9, 9, 8, 7, 6};

/* Per-level tables (levels 1..7) */
static const unsigned int LVL_QUOTA[7] = {100, 125, 150, 175, 200, 225, 350};
static const unsigned int BOSS_HP[7] = {80, 130, 190, 260, 340, 430, 560};
static const unsigned char BOSS_BURST[7] = {2, 2, 3, 3, 4, 4, 5};
static const unsigned char BOSS_MODES[7] = {BM_FAN,
                                            BM_FAN,
                                            BM_FAN | BM_AIM,
                                            BM_FAN | BM_AIM | BM_SWEEP,
                                            BM_AIM | BM_SWEEP,
                                            BM_AIM | BM_SWEEP | BM_CURTAIN,
                                            BM_FAN | BM_AIM | BM_SWEEP |
                                              BM_CURTAIN};

/* Island size tables (0=small, 1=middle, 2=large) */
#ifdef BB_TEST
static const unsigned char ISL_GUNS[3] = {1, 2, 3};
#endif
static const unsigned char ISL_HP[3] = {26, 46, 74};
static const unsigned int ISL_PTS[3] = {150, 260, 420};

/* Giant turret layouts: packed (row, col, kind), 1-indexed (1..10, 1..21). */
static const unsigned char TURRET_OFF[8] = {0, 3, 8, 15, 23, 32, 43, 49};
static const unsigned char TURRET_DATA[49 * 3] = {
  /* Level 1: Donryu (3) */
  1, 11, TK_GUN, 6, 11, TK_GUN, 9, 11, TK_GUN,
  /* Level 2: Hiryu (5) */
  1, 11, TK_GUN, 5, 11, TK_GUN, 6, 5, TK_GUN, 6, 17, TK_GUN, 9, 11, TK_GUN,
  /* Level 3: Betty (7) */
  1, 11, TK_GUN, 4, 10, TK_GUN, 4, 12, TK_GUN, 6, 5, TK_GUN, 6, 17, TK_GUN, 7,
  11, TK_GUN, 9, 11, TK_GUN,
  /* Level 4: Renzan (8) */
  1, 11, TK_GUN, 5, 11, TK_GUN, 6, 4, TK_GUN, 6, 7, TK_GUN, 6, 15, TK_GUN, 6,
  18, TK_GUN, 7, 11, TK_GUN, 9, 11, TK_GUN,
  /* Level 5: Emily (9) */
  1, 11, TK_GUN, 5, 10, TK_GUN, 5, 12, TK_GUN, 7, 5, TK_GUN, 7, 8, TK_GUN, 7,
  11, TK_GUN, 7, 14, TK_GUN, 7, 17, TK_GUN, 9, 11, TK_GUN,
  /* Level 6: Shinzan (11) */
  1, 11, TK_GUN, 5, 11, TK_GUN, 6, 3, TK_GUN, 6, 5, TK_GUN, 6, 8, TK_GUN, 6, 11,
  TK_LASER, 6, 14, TK_GUN, 6, 17, TK_GUN, 6, 19, TK_GUN, 7, 11, TK_GUN, 9, 11,
  TK_GUN,
  /* Level 7: Fugaku (6) */
  1, 11, TK_GUN, 7, 5, TK_GUN, 7, 7, TK_LASER, 7, 15, TK_LASER, 7, 17, TK_GUN,
  10, 11, TK_GUN};

/* ── Game state ── */
static unsigned char state;
static unsigned char level;
static unsigned char lives, health, guns;
static unsigned int ammo;
static unsigned long score, best;
static unsigned int streak;
static unsigned int level_kills;
static unsigned char won;

/* Player 1 & Wingman (index 0 = P1, index 1 = P2) */
static int px[2], py[2];
static unsigned char two_player;
static unsigned char w_lives, w_health, w_guns;
static unsigned int w_respawn_t, w_hurt_t;
static unsigned int w_form_t, w_pay_t;
static unsigned char invuln_cheat; /* for testing / god mode */

/* Flight physics */
static int airspeed;            /* 1000 = 1.0 cruise */
static unsigned int stall_hold; /* frames holding back */
static unsigned char stalling;
static unsigned int stall_t;
static unsigned int cough_t;   /* frames until next engine cough */
static unsigned int cough_dur; /* remaining frames of active cough */
static unsigned int hurt_t, respawn_t;
static unsigned int takeoff_t; /* 0..1100; +2 normal, +5 holding fire */
static unsigned int cont_t;    /* 9s continue timer */
static unsigned char scroll_t;

/* Break maneuver */
static unsigned char break_t[2];
static signed char break_dir[2];
static unsigned int break_cd[2];
static unsigned char tap_dir[2];
static unsigned char tap_t[2];

/* Player fire */
static unsigned char fire_cd;
static int psx[MAX_PSHOTS], psy[MAX_PSHOTS];
static signed char psvx[MAX_PSHOTS];
static unsigned char pson[MAX_PSHOTS];

/* Enemy shots */
static int esx[MAX_ESHOTS], esy[MAX_ESHOTS];
static signed char esvx[MAX_ESHOTS], esvy[MAX_ESHOTS];
static unsigned char eson[MAX_ESHOTS];

/* Enemy planes */
static unsigned char pkind[MAX_PLANES]; /* 0=off, 1=fighter, 2=raider, 3=ace */
static int epx[MAX_PLANES], epy[MAX_PLANES];
static signed char epvx[MAX_PLANES], epvy[MAX_PLANES];
static unsigned char ephp[MAX_PLANES];
static unsigned char epform[MAX_PLANES]; /* formation slot id (1..4), 0=none */
static unsigned char
  epflags[MAX_PLANES]; /* bit0=burning, bit1=behind, bit2=duel, bit3=dodged */
static unsigned char epburn[MAX_PLANES]; /* burn frames elapsed (0..BURN_DUR) */
static unsigned char epchain[MAX_PLANES];  /* chain count */
static unsigned char epburst[MAX_PLANES];  /* rounds left in current burst */
static unsigned char epfire_t[MAX_PLANES]; /* frames until next shot */
static unsigned char form_orig[5];
static unsigned char form_alive[5];
static unsigned char next_form_id;

/* Pickups & sea targets */
static unsigned char drkind[MAX_DROPS];
static int drx[MAX_DROPS], dry[MAX_DROPS];

/* Islands */
static unsigned char islon[MAX_ISLANDS];
static unsigned char islsize[MAX_ISLANDS];
static int islx[MAX_ISLANDS], isly[MAX_ISLANDS];
static unsigned char islhp[MAX_ISLANDS];
static unsigned int islfire[MAX_ISLANDS];

/* Flak shells */
static unsigned char flakon[MAX_FLAK];
static int flakx[MAX_FLAK], flaky[MAX_FLAK];
static unsigned char flakt[MAX_FLAK];

/* Beam (level >= 3) */
static unsigned char beam_on;
static int beam_y8;              /* 0..32000 (SKY * 8) */
static unsigned char beam_delay; /* 75 frames before creeping */
static unsigned char beam_hp;    /* 3..10 */
static int beam_mx;              /* motor x */

/* Ace duel & Giant */
static unsigned char duel_on;
static unsigned int duel_t;
static unsigned int behind_ace_t;
static unsigned char giant_on;
static unsigned int giant_hp, giant_max_hp;
static unsigned int giant_enter_t;
static unsigned int giant_die_t;
static int giant_x, giant_y;
static signed char giant_vx;
static unsigned char giant_burst_rem;
static unsigned char giant_bursts_done;
static unsigned int giant_fire_t;
static unsigned int giant_reload_t;
static unsigned char giant_turrets;
static unsigned char t_row[MAX_TURRETS], t_col[MAX_TURRETS];
static unsigned char t_kind[MAX_TURRETS], t_hp[MAX_TURRETS];
static unsigned char t_lstate[MAX_TURRETS]; /* 0=idle, 1=charging, 2=burning */
static unsigned int t_ltimer[MAX_TURRETS];

/* Level 7 over land */
static unsigned int land_t;
static unsigned char over_land;
static unsigned char coast_guns;
static unsigned char coast_hp[16];

/* Spawn timers */
static unsigned int attack_t;
static unsigned int crate_t;
static unsigned int boat_t;
static unsigned int island_t;
static unsigned int raft_t;
static unsigned int beam_t;

/* Last-spawned attack metadata (useful for play & inspection) */
static unsigned char
  last_atk_type; /* 0=form, 1=behind_ace, 2=pincer, 3=behind_pair */
static unsigned char last_atk_size;

/* ── Helpers ── */

static int sky_to_sx(int x) {
  int sx = (x >> 4) + 35;
  if (sx < 8) sx = 8;
  if (sx > 296) sx = 296;
  return sx;
}

static int sky_to_sy(int y) {
  int sy = 12 + (((y >> 4) * 3) >> 2);
  if (sy < 8) sy = 8;
  if (sy > 188) sy = 188;
  return sy;
}

static unsigned char streak_mult(void) {
  unsigned int m = 1 + (streak / 5);
  if (m > 10) m = 10;
  return (unsigned char)m;
}

static unsigned char wingman_in_place(void) {
  int dx, dy;
  if (!two_player || !w_lives || w_respawn_t) return 0;
  dx = px[1] - px[0];
  if (dx < 0) dx = -dx;
  dy = py[1] - py[0];
  return (dx >= 150 && dx <= 700 && dy >= 50 && dy <= 500) ? 1 : 0;
}

static unsigned char wingman_mult(void) {
  if (!wingman_in_place()) return 1;
  return (w_form_t >= 500) ? 3 : 2;
}

static void add_score(unsigned int pts) {
  score += pts;
}

static void draw_gauges(void) {
  unsigned char i, am_bars, hp_bars, am_col, hp_col, c;
  unsigned int off;

  off = 22 * 40 + 29;
  for (i = 0; i < 11; ++i) {
    BB_SCREEN[off + i] = T_GAUGE_TOP;
    BB_COLOR[off + i] = BB_BLACK;
  }

  am_bars = (unsigned char)(((ammo + 56u) * 9u) >> 9);
  if (am_bars > 7) am_bars = 7;
  am_col = (ammo <= 50) ? BB_RED : BB_ORANGE;
  c = (ammo <= 50) ? BB_RED : BB_LIGHTGREY;
  off = 23 * 40 + 29;
  BB_SCREEN[off] = T_GAUGE_SIDE;
  BB_COLOR[off] = BB_BLACK;
  BB_SCREEN[off + 1] = 1;
  BB_COLOR[off + 1] = c; /* 'A' */
  BB_SCREEN[off + 2] = 13;
  BB_COLOR[off + 2] = c; /* 'M' */
  for (i = 0; i < 7; ++i) {
    BB_SCREEN[off + 3 + i] = (i < am_bars) ? T_GAUGE_BAR : T_GAUGE_EMPTY;
    BB_COLOR[off + 3 + i] = (i < am_bars) ? am_col : BB_BLACK;
  }
  BB_SCREEN[off + 10] = T_GAUGE_SIDE;
  BB_COLOR[off + 10] = BB_BLACK;

  hp_bars = (unsigned char)((health >= 5)   ? 7
                            : (health == 4) ? 6
                            : (health == 3) ? 5
                            : (health == 2) ? 3
                            : (health == 1) ? 2
                                            : 0);
  hp_col = (health <= 1) ? BB_RED : BB_LIGHTGREEN;
  c = (health <= 1) ? BB_RED : BB_LIGHTGREY;
  off = 24 * 40 + 29;
  BB_SCREEN[off] = T_GAUGE_SIDE;
  BB_COLOR[off] = BB_BLACK;
  BB_SCREEN[off + 1] = 8;
  BB_COLOR[off + 1] = c; /* 'H' */
  BB_SCREEN[off + 2] = 16;
  BB_COLOR[off + 2] = c; /* 'P' */
  for (i = 0; i < 7; ++i) {
    BB_SCREEN[off + 3 + i] = (i < hp_bars) ? T_GAUGE_BAR : T_GAUGE_EMPTY;
    BB_COLOR[off + 3 + i] = (i < hp_bars) ? hp_col : BB_BLACK;
  }
  BB_SCREEN[off + 10] = T_GAUGE_SIDE;
  BB_COLOR[off + 10] = BB_BLACK;
}

static void hud(void) {
  unsigned int sc10 = (unsigned int)(score / 10);
  unsigned char i, m = streak_mult();
  bb_set_tile_col(1, 0, T_COIN, BB_YELLOW);
  bb_num(3, 0, sc10, 5, BB_LIGHTGREY);
  bb_text(9, 0, "X", BB_YELLOW);
  if (m >= 10) {
    bb_num(10, 0, m, 2, BB_YELLOW);
  } else {
    bb_num(10, 0, m, 1, BB_YELLOW);
    bb_text(11, 0, " ", BB_BLACK);
  }
  bb_text(14, 0, "L", BB_GREY);
  bb_num(15, 0, level, 1, BB_LIGHTGREY);
  bb_text(17, 0, "G", BB_CYAN);
  bb_num(18, 0, guns, 1, BB_WHITE);
  if (giant_on) {
    bb_text(21, 0, "B", BB_RED);
    bb_num(22, 0, giant_hp, 3, BB_WHITE);
  } else {
    bb_text(21, 0, "    ", BB_BLACK);
  }
  for (i = 0; i < 3; ++i) {
    bb_set_tile_col((unsigned char)(35 + i), 0, T_HEART,
                    (i < lives) ? BB_RED : BB_DARKGREY);
  }
  draw_gauges();
}

/* ── Wait generators ── */

static unsigned int next_cough_wait(void) {
  return bb_rnd_range(22 * 50, 45 * 50);
}

static unsigned int next_crate_wait(void) {
  if (ammo < 100) return bb_rnd_range(5 * 50, 8 * 50);
  return bb_rnd_range(14 * 50, 22 * 50);
}

static unsigned int next_attack_wait(void) {
  unsigned int lo = 75 - 4 * (level - 1);
  unsigned int hi = 130 - 7 * (level - 1);
  return bb_rnd_range(lo, hi);
}

static unsigned int next_boat_wait(void) {
  return bb_rnd_range(4 * 50, 8 * 50);
}

static unsigned int next_island_wait(void) {
  return bb_rnd_range(24 * 50, 42 * 50);
}

static unsigned int next_raft_wait(void) {
  return bb_rnd_range(40 * 50, 60 * 50);
}

static unsigned int next_beam_wait(void) {
  return bb_rnd_range(75 * 50, 140 * 50);
}

/* ── Spawners ── */

static void clear_entities(void) {
  unsigned char i;
  for (i = 0; i < MAX_PSHOTS; ++i) pson[i] = 0;
  for (i = 0; i < MAX_ESHOTS; ++i) eson[i] = 0;
  for (i = 0; i < MAX_PLANES; ++i) pkind[i] = PK_NONE;
  for (i = 0; i < MAX_DROPS; ++i) drkind[i] = DR_NONE;
  for (i = 0; i < MAX_ISLANDS; ++i) islon[i] = 0;
  for (i = 0; i < MAX_FLAK; ++i) flakon[i] = 0;
  for (i = 0; i < 5; ++i) {
    form_orig[i] = 0;
    form_alive[i] = 0;
  }
  beam_on = 0;
  duel_on = 0;
  duel_t = 0;
  behind_ace_t = 0;
  giant_on = 0;
  giant_hp = 0;
  giant_die_t = 0;
  giant_turrets = 0;
}

static signed char alloc_plane(void) {
  unsigned char i;
  for (i = 0; i < MAX_PLANES; ++i) {
    if (!pkind[i]) return (signed char)i;
  }
  return -1;
}

static signed char spawn_plane(unsigned char kind, int x, int y, signed char vx,
                               signed char vy, unsigned char hp,
                               unsigned char fid, unsigned char flags) {
  signed char s = alloc_plane();
  if (s < 0) return -1;
  pkind[s] = kind;
  epx[s] = x;
  epy[s] = y;
  epvx[s] = vx;
  epvy[s] = vy;
  ephp[s] = hp;
  epform[s] = fid;
  epflags[s] = flags;
  epburn[s] = 0;
  epchain[s] = 1;
  epburst[s] = 0;
  epfire_t[s] = 25 + (bb_rnd() & 31);
  return s;
}

static void spawn_drop(unsigned char kind, int x, int y) {
  unsigned char i;
  for (i = 0; i < MAX_DROPS; ++i) {
    if (!drkind[i]) {
      drkind[i] = kind;
      drx[i] = x;
      dry[i] = y;
      return;
    }
  }
}

static void spawn_island(unsigned char sz, int x, int y) {
  unsigned char i;
  for (i = 0; i < MAX_ISLANDS; ++i) {
    if (!islon[i]) {
      islon[i] = 1;
      islsize[i] = sz;
      islx[i] = x;
      isly[i] = y;
      islhp[i] = ISL_HP[sz];
      islfire[i] = 40;
      return;
    }
  }
}

static void spawn_beam(void) {
  if (level < 3 || beam_on) return;
  beam_on = 1;
  beam_y8 = 0;
  beam_delay = 75;
  beam_hp = 3 + (bb_rnd() & 7);
  beam_mx = 800 + (int)(bb_rnd16() % 2400);
}

static void spawn_formation(unsigned char n, unsigned char kind) {
  unsigned char i, fid;
  int base_x;
  if (n < 2) n = 2;
  if (n > 5) n = 5;
  next_form_id = (next_form_id % 4) + 1;
  fid = next_form_id;
  form_orig[fid] = n;
  form_alive[fid] = 0;
  base_x = 600 + (int)(bb_rnd16() % 2000);
  for (i = 0; i < n; ++i) {
    if (spawn_plane(kind, base_x + (int)i * 220, 150 + (int)(i & 1) * 140, 0,
                    20, 1, fid, 0) >= 0) {
      ++form_alive[fid];
    }
  }
  form_orig[fid] = form_alive[fid];
}

static void spawn_attack(void) {
  unsigned char r = bb_rnd();
  unsigned char max_sz = (level == 1) ? 3 : (level == 2) ? 4 : 5;
  unsigned char sz, kind;
  if (level >= 3 && r < 40) {
    /* pincers */
    last_atk_type = 2;
    last_atk_size = 2;
    spawn_plane(PK_FIGHTER, 200, 400, 18, 16, 1, 0, 0);
    spawn_plane(PK_FIGHTER, SKY - 200, 400, -18, 16, 1, 0, 0);
  } else if (level >= 3 && r < 80) {
    /* pair from behind */
    last_atk_type = 3;
    last_atk_size = 2;
    spawn_plane(PK_RAIDER, 1200, SKY - 100, 0, -24, 1, 0, 0);
    spawn_plane(PK_RAIDER, 2800, SKY - 100, 0, -24, 1, 0, 0);
  } else if (level >= 2 && r < 115) {
    /* ace from behind */
    last_atk_type = 1;
    last_atk_size = 1;
    behind_ace_t = 75;
  } else {
    last_atk_type = 0;
    sz = 2 + (bb_rnd() % (max_sz - 1));
    last_atk_size = sz;
    kind = (bb_rnd() < 80) ? PK_RAIDER : PK_FIGHTER;
    spawn_formation(sz, kind);
  }
}

static void start_duel(void) {
  unsigned char hp;
  duel_on = 1;
  duel_t = 1250; /* 25 seconds max before giant arrives */
  hp = (unsigned char)(8 + 8 * guns);
  spawn_plane(PK_ACE, SKY / 2, 500, 16, 0, hp, 0, 4);
}

static unsigned char giant_burst_interval(void) {
  if (level == 7) {
    if (giant_hp * 2 <= giant_max_hp) return 12; /* ~0.235s */
    return 24;                                   /* ~0.47s */
  }
  return 28;
}

static void spawn_giant(void) {
  unsigned char i, off, cnt;
  duel_on = 0;
  giant_on = 1;
  bb_music(SONG_BOSS);
  giant_max_hp = BOSS_HP[level - 1];
  giant_hp = giant_max_hp;
  giant_enter_t = 200; /* 4.0 seconds entry */
  giant_die_t = 0;
  giant_x = SKY / 2;
  giant_y = 200;
  giant_vx = 12;
  giant_burst_rem = 0;
  giant_bursts_done = 0;
  giant_fire_t = giant_burst_interval();
  giant_reload_t = 0;

  off = TURRET_OFF[level - 1];
  cnt = TURRET_OFF[level] - off;
  giant_turrets = cnt;
  for (i = 0; i < cnt; ++i) {
    t_row[i] = TURRET_DATA[(off + i) * 3];
    t_col[i] = TURRET_DATA[(off + i) * 3 + 1];
    t_kind[i] = TURRET_DATA[(off + i) * 3 + 2];
    t_hp[i] = (t_kind[i] == TK_LASER) ? 30 : 16;
    t_lstate[i] = 0;
    t_ltimer[i] = 150;
  }
  bb_spr_size(SLOT_BOSS, 1, 1);
}

static void spawn_enemy_shot(int x, int y, signed char vx, signed char vy) {
  unsigned char i;
  for (i = 0; i < MAX_ESHOTS; ++i) {
    if (!eson[i]) {
      eson[i] = 1;
      esx[i] = x;
      esy[i] = y;
      esvx[i] = vx;
      esvy[i] = vy;
      return;
    }
  }
}

static unsigned char try_fire_flak(int gx, int gy) {
  int dx = px[0] - gx;
  int dy = py[0] - gy;
  unsigned char i;
  if (dx < 0) dx = -dx;
  if (dy < 0) dy = -dy;
  /* Hold fire if plane is close (< 0.3 SKY = 1200) */
  if (dx < 1200 && dy < 1200 && ((long)dx * dx + (long)dy * dy) < 1440000L)
    return 0;
  for (i = 0; i < MAX_FLAK; ++i) {
    if (!flakon[i]) {
      flakon[i] = 1;
      flakx[i] = px[0];
      flaky[i] = py[0];
      flakt[i] = 50; /* bursts after 1.0s where plane was */
      return 1;
    }
  }
  return 0;
}

/* ── Player damage, wingman, pickups ── */

static void start_level(unsigned char lv) {
  unsigned char i, n;
  level = lv;
  bb_spr_all_hide();
  bb_spr_size(SLOT_BOSS, 0, 0);
  bb_room(ROOM_SEA);
  bb_colors(BB_BLACK, BB_DARKGREY, BB_BLUE, BB_LIGHTBLUE);
  bb_split(0, 0, BB_BLACK, BB_BLACK);
  bb_split_mc(1, 1, BB_DARKGREY, BB_BLACK, BB_BLUE, BB_LIGHTBLUE);
  bb_splits_on(2);
  bb_music(SONG_RAID);

  clear_entities();
  state = ST_TAKEOFF;
  takeoff_t = 0;
  health = 5;
  ammo = 400;
  if (guns > 1) --guns;
  if (two_player && w_guns > 1) --w_guns;

  px[0] = SKY / 2;
  py[0] = 3200;
  px[1] = px[0] + 300;
  py[1] = py[0] + 200;
  airspeed = 1000;
  stall_hold = 0;
  stalling = 0;
  stall_t = 0;
  hurt_t = 0;
  respawn_t = 0;
  fire_cd = 0;
  break_t[0] = break_t[1] = 0;
  break_cd[0] = break_cd[1] = 0;
  tap_t[0] = tap_t[1] = 0;
  level_kills = 0;
  scroll_t = 4;

  cough_t = 25 * 50; /* first cough after 25s */
  cough_dur = 0;
  attack_t = next_attack_wait();
  crate_t = next_crate_wait();
  boat_t = next_boat_wait();
  island_t = next_island_wait();
  raft_t = next_raft_wait();
  beam_t = next_beam_wait();

  over_land = 0;
  coast_guns = 0;
  land_t = (level == 7) ? (25 * 50 + 25) : 0;

  /* Initial planes already there during take-off (5 on L1, 7 on L2, capped at 9) */
  n = (unsigned char)(3 + 2 * level);
  if (n > 9) n = 9;
  for (i = 0; i < n; ++i) {
    spawn_plane(PK_FIGHTER, 400 + (int)i * 380, 400 + (int)(i & 1) * 240, 0, 0,
                1, 0, 0);
  }
  hud();
}

static void join_wingman(void) {
  if (two_player) return;
  two_player = 1;
  w_lives = 3;
  w_health = 5;
  w_guns = guns;
  w_respawn_t = 0;
  w_hurt_t = 75;
  w_form_t = 0;
  w_pay_t = 0;
  px[1] = px[0] + 300;
  py[1] = py[0] + 200;
}

static void lose_life(void) {
  if (invuln_cheat) return;
  if (lives > 0) --lives;
  streak = 0;
  stalling = 0;
  stall_hold = 0;
  bb_split_mc(1, 1, BB_DARKGREY, BB_RED, BB_BLUE, BB_LIGHTBLUE);
  bb_sfx(SFX_BOOM);
  if (lives == 0) {
    state = ST_CONTINUE;
    cont_t = 9 * 50;
  } else {
    respawn_t = 80; /* 1.6s */
  }
  hud();
}

static void hit_player(unsigned char lethal) {
  if (invuln_cheat || respawn_t || state != ST_PLAY) return;
  if (hurt_t) return;
  /* Pair breaking together is invulnerable */
  if (two_player && break_t[0] && break_t[1]) return;

  streak = 0;
  if (lethal) {
    lose_life();
    return;
  }
  if (health > 1) {
    --health;
    if (guns > 2) --guns;
    hurt_t = 55; /* 1.1s */
    bb_split_mc(1, 1, BB_DARKGREY, BB_RED, BB_BLUE, BB_LIGHTBLUE);
    bb_sfx(SFX_BOOM);
    hud();
  } else {
    health = 0;
    lose_life();
  }
}

static void hit_wingman(unsigned char lethal) {
  if (!two_player || !w_lives || w_respawn_t || w_hurt_t) return;
  if (break_t[0] && break_t[1]) return;
  if (lethal || w_health <= 1) {
    --w_lives;
    w_health = 0;
    w_form_t = 0;
    if (w_lives > 0) w_respawn_t = 150; /* 3.0s */
    bb_sfx(SFX_BOOM);
  } else {
    --w_health;
    if (w_guns > 2) --w_guns;
    w_hurt_t = 55;
    bb_sfx(SFX_BOOM);
  }
}

static void collect_pickup(unsigned char kind) {
  unsigned char m;
  if (kind == DR_CRATE) {
    ammo += 150;
    if (ammo > 400) ammo = 400;
  } else if (kind == DR_GUN) {
    if (guns < 5) ++guns;
    if (two_player && w_guns < 5) ++w_guns;
    add_score((unsigned int)guns * 30);
  } else if (kind == DR_REPAIR) {
    health += 2;
    if (health > 5) health = 5;
  } else if (kind == DR_RAFT) {
    m = streak_mult();
    add_score((unsigned int)m * m * 150);
  }
  bb_sfx(SFX_PICKUP);
  hud();
}

static void kill_plane(unsigned char i, unsigned char from_chain,
                       unsigned char chain_cnt) {
  unsigned int pts;
  unsigned char k = pkind[i];
  unsigned char fid = epform[i];
  unsigned char fl = epflags[i];
  unsigned char mult = streak_mult();
  unsigned char wmult = wingman_mult();

  if (k == PK_FIGHTER)
    pts = 20;
  else if (k == PK_RAIDER)
    pts = 30;
  else
    pts = 50;

  pts = pts * level * mult * wmult;
  if (fl & 2) pts += 400;                       /* ace from behind */
  if (fl & 4) pts += 600 * (unsigned int)level; /* lone duel ace */
  if (from_chain) {
    unsigned char nc = (unsigned char)(chain_cnt + 1);
    pts += (unsigned int)nc * nc * 100;
    epchain[i] = nc;
  } else {
    epchain[i] = 1;
  }

  add_score(pts);
  ++streak;
  ++level_kills;

  /* Formation wipe bonus */
  if (fid && form_alive[fid]) {
    --form_alive[fid];
    if (form_alive[fid] == 0 && form_orig[fid] > 1) {
      add_score((unsigned int)form_orig[fid] * 50);
    }
  }

  /* Drops: ace always drops gun, other planes ~6% repair */
  if (k == PK_ACE) {
    spawn_drop(DR_GUN, epx[i], epy[i]);
  } else if (bb_rnd() < 15) {
    spawn_drop(DR_REPAIR, epx[i], epy[i]);
  }

  /* If duel ace killed, giant comes immediately */
  if (fl & 4) {
    pkind[i] = PK_NONE;
    duel_on = 0;
    spawn_giant();
    bb_sfx(SFX_BOOM);
    hud();
    return;
  }

  /* Turn into burning plane */
  epflags[i] = (unsigned char)((fl & ~6) | 1);
  epburn[i] = 0;
  epvx[i] = 0;
  epvy[i] = 28;
  bb_sfx(SFX_BOOM);
  hud();
}

static unsigned char hit_plane_by_shot(unsigned char i) {
  /* ~8% chance a round glances off (21/256 = 8.20%) */
  if (bb_rnd() < 21) return 0;
  if (ephp[i] > 1) {
    --ephp[i];
  } else {
    kill_plane(i, 0, 0);
  }
  return 1;
}

static void start_break(unsigned char p, signed char dir) {
  if (break_cd[p] || break_t[p]) return;
  break_t[p] = BREAK_DUR;
  break_dir[p] = dir;
  break_cd[p] = BREAK_CD;
}

static void fire_volley(void) {
  unsigned char n, i, spawned = 0;
  int spread;
  if (!ammo) return;
  --ammo;
  n = GUN_ROUNDS[guns - 1];
  fire_cd = GUN_CD[guns - 1];

  /* Aces see ~55% of bursts coming and dodge */
  for (i = 0; i < MAX_PLANES; ++i) {
    if (pkind[i] == PK_ACE && !(epflags[i] & 1)) {
      if (bb_rnd() < 141) {
        epflags[i] |= 8;
        epvx[i] = (epx[i] < SKY / 2) ? 35 : -35;
      } else {
        epflags[i] &= (unsigned char)~8;
      }
    }
  }

  for (i = 0; i < MAX_PSHOTS && spawned < n; ++i) {
    if (!pson[i]) {
      spread = ((int)spawned * 2 - (int)(n - 1)) * 30;
      pson[i] = 1;
      psx[i] = px[0] + spread;
      psy[i] = py[0] - 80;
      psvx[i] = (signed char)(spread / 20);
      ++spawned;
    }
  }
  bb_sfx(SFX_GUN);
  draw_gauges();
}

static void hit_giant_body(void) {
  if (!giant_on || giant_die_t) return;
  if (giant_hp > 1) {
    --giant_hp;
  } else {
    giant_hp = 0;
    add_score(500 * (unsigned int)level + (level == 7 ? 2000 : 0));
    if (level == 7) {
      won = 1;
      state = ST_WON;
    } else {
      giant_die_t = 100; /* 2.0s explosion before next level */
    }
    bb_sfx(SFX_BOOM);
    hud();
  }
}

#ifdef BB_TEST
static void hit_turret(unsigned char ti) {
  if (!giant_on || ti >= giant_turrets || !t_hp[ti]) return;
  --t_hp[ti];
  if (t_hp[ti] == 0) {
    add_score(t_kind[ti] == TK_LASER ? 900 : 300);
    t_lstate[ti] = 0;
    bb_sfx(SFX_BOOM);
    hud();
  }
}

static void hit_coast_gun(unsigned char gi) {
  if (!over_land || gi >= 16 || !coast_hp[gi]) return;
  --coast_hp[gi];
  if (coast_hp[gi] == 0) {
    if (coast_guns) --coast_guns;
    add_score(80 * (unsigned int)level);
    bb_sfx(SFX_BOOM);
    hud();
  }
}
#endif

static void hit_beam_motor(void) {
  if (!beam_on) return;
  if (beam_hp > 1) {
    --beam_hp;
  } else {
    beam_on = 0;
    add_score(300 * (unsigned int)level);
    bb_sfx(SFX_BOOM);
    hud();
  }
}

/* ── Ocean / Land background ── */

static void draw_top_sea(void) {
  static const unsigned char c_from[3] = {1, 0, 1}, c_wide[3] = {4, 7, 5};
  static const unsigned char i_from[3] = {1, 0, 1}, i_wide[3] = {4, 6, 4};
  static unsigned char rows, left, island;
  unsigned char x, end, cur, run, r, t;
  if (over_land) {
    for (x = 0; x < 40; ++x) {
      t = (bb_rnd() < 40) ? TILE_SAND : TILE_ISLAND;
      BB_SCREEN[40 + x] = t;
      BB_COLOR[40 + x] = bb_tile_color[t];
    }
    return;
  }
  cur = 32;
  run = 0;
  for (x = 0; x < 40; ++x) {
    if (!run) {
      r = bb_rnd();
      if (r < 85) {
        cur = 32;
        run = (unsigned char)(2 + (r & 1));
      } else if (r < 150) {
        cur = TILE_WAVE;
        run = (unsigned char)(2 + (r & 3));
      } else if (r < 200) {
        cur = T_SEA_BAND;
        run = (unsigned char)(3 + (r & 3));
      } else if (r < 232) {
        cur = T_SEA_SWELL;
        run = (unsigned char)(2 + (r & 1));
      } else {
        cur = T_SEA_SHADOW;
        run = (unsigned char)(2 + (r & 1));
      }
    }
    t = (state == ST_TAKEOFF && takeoff_t < 240 && x >= 15 && x <= 24)
          ? TILE_DECK
          : cur;
    BB_SCREEN[40 + x] = t;
    BB_COLOR[40 + x] = bb_tile_color[t];
    --run;
  }
  if (state == ST_TAKEOFF && takeoff_t < 240) return;

  if (!rows) {
    r = bb_rnd();
    if (r & 7) return;
    rows = 3;
    island = !(r & 24);
    left = (unsigned char)(1 + (r >> 4) + (bb_rnd() & 15));
    if (left > 31) left = 31;
  }
  --rows;
  if (island) {
    x = (unsigned char)(left + i_from[rows]);
    end = (unsigned char)(x + i_wide[rows] - 1);
    if (end >= 40) end = 39;
    if (rows == 0 || rows == 2) {
      while (x <= end) {
        BB_SCREEN[40 + x] = T_ISLAND_SHORE;
        BB_COLOR[40 + x] = bb_tile_color[T_ISLAND_SHORE];
        ++x;
      }
    } else {
      BB_SCREEN[40 + x] = T_ISLAND_SHORE;
      BB_COLOR[40 + x] = bb_tile_color[T_ISLAND_SHORE];
      BB_SCREEN[40 + end] = T_ISLAND_SHORE;
      BB_COLOR[40 + end] = bb_tile_color[T_ISLAND_SHORE];
      while (++x < end) {
        BB_SCREEN[40 + x] = TILE_ISLAND;
        BB_COLOR[40 + x] = bb_tile_color[TILE_ISLAND];
      }
    }
  } else {
    x = (unsigned char)(left + c_from[rows]);
    end = (unsigned char)(x + c_wide[rows] - 1);
    if (end >= 40) end = 39;
    BB_SCREEN[40 + x] = TILE_CLOUD;
    BB_COLOR[40 + x] = bb_tile_color[TILE_CLOUD];
    BB_SCREEN[40 + end] = TILE_CLOUD;
    BB_COLOR[40 + end] = bb_tile_color[TILE_CLOUD];
    while (++x < end) {
      BB_SCREEN[40 + x] = TILE_CLOUD_MIDDLE;
      BB_COLOR[40 + x] = bb_tile_color[TILE_CLOUD_MIDDLE];
    }
  }
}

/* ── Per-frame updates ── */

static void update_controls(void) {
  unsigned char p1_l, p1_r, p1_u, p1_d, p1_f;
  unsigned char p2_l, p2_r, p2_u, p2_d;

  if (!two_player && bb_btnp2(BB_FIRE)) join_wingman();

  p1_l = two_player ? bb_btn1(BB_LEFT) : bb_btn(BB_LEFT);
  p1_r = two_player ? bb_btn1(BB_RIGHT) : bb_btn(BB_RIGHT);
  p1_u = two_player ? bb_btn1(BB_UP) : bb_btn(BB_UP);
  p1_d = two_player ? bb_btn1(BB_DOWN) : bb_btn(BB_DOWN);
  p1_f = two_player ? bb_btn1(BB_FIRE) : bb_btn(BB_FIRE);

  /* Double-tap break detection for P1 */
  if (break_cd[0]) --break_cd[0];
  if (tap_t[0]) --tap_t[0];
  if (two_player ? bb_btnp1(BB_LEFT) : bb_btnp(BB_LEFT)) {
    if (tap_t[0] && tap_dir[0] == 1) {
      start_break(0, -1);
      tap_t[0] = 0;
    } else {
      tap_dir[0] = 1;
      tap_t[0] = 10;
    }
  }
  if (two_player ? bb_btnp1(BB_RIGHT) : bb_btnp(BB_RIGHT)) {
    if (tap_t[0] && tap_dir[0] == 2) {
      start_break(0, 1);
      tap_t[0] = 0;
    } else {
      tap_dir[0] = 2;
      tap_t[0] = 10;
    }
  }

  /* P1 movement & break */
  if (!respawn_t && !stalling) {
    if (break_t[0]) {
      px[0] += (int)break_dir[0] * BREAK_SPD;
      --break_t[0];
    } else {
      if (p1_l) px[0] -= STEER_SPD;
      if (p1_r) px[0] += STEER_SPD;
    }
    if (px[0] < 100) px[0] = 100;
    if (px[0] > SKY - 100) px[0] = SKY - 100;
  }

  /* Throttle, cough & stall */
  if (cough_dur) {
    --cough_dur;
    if (airspeed > 500) {
      airspeed -= 25;
      if (airspeed < 500) airspeed = 500;
    }
    stall_hold = 0;
    stalling = 0;
  } else if (!respawn_t) {
    if (stalling) {
      if (++stall_t >= 70) {
        lose_life();
      }
    } else if (p1_u) {
      airspeed += 18;
      if (airspeed > 1500) airspeed = 1500;
      stall_hold = 0;
    } else if (p1_d) {
      airspeed -= 18;
      if (airspeed < 500) airspeed = 500;
      if (++stall_hold >= 75) {
        stalling = 1;
        stall_t = 0;
      }
    } else {
      stall_hold = 0;
      if (airspeed > 1000) {
        airspeed -= 15;
        if (airspeed < 1000) airspeed = 1000;
      } else if (airspeed < 1000) {
        airspeed += 15;
        if (airspeed > 1000) airspeed = 1000;
      }
    }
  }

  /* P1 fire */
  if (fire_cd) --fire_cd;
  if (!respawn_t && !stalling && state == ST_PLAY && p1_f && !fire_cd) {
    fire_volley();
  }

  /* P2 wingman */
  if (two_player) {
    if (break_cd[1]) --break_cd[1];
    if (tap_t[1]) --tap_t[1];
    if (w_hurt_t) --w_hurt_t;
    if (w_respawn_t) {
      if (--w_respawn_t == 0 && w_lives > 0) {
        w_health = 5;
        w_hurt_t = 75;
        px[1] = px[0] + 300;
        py[1] = py[0] + 200;
      }
    } else if (w_lives > 0) {
      p2_l = bb_btn2(BB_LEFT);
      p2_r = bb_btn2(BB_RIGHT);
      p2_u = bb_btn2(BB_UP);
      p2_d = bb_btn2(BB_DOWN);
      if (bb_btnp2(BB_LEFT)) {
        if (tap_t[1] && tap_dir[1] == 1) {
          start_break(1, -1);
          tap_t[1] = 0;
        } else {
          tap_dir[1] = 1;
          tap_t[1] = 10;
        }
      }
      if (bb_btnp2(BB_RIGHT)) {
        if (tap_t[1] && tap_dir[1] == 2) {
          start_break(1, 1);
          tap_t[1] = 0;
        } else {
          tap_dir[1] = 2;
          tap_t[1] = 10;
        }
      }
      if (break_t[1]) {
        px[1] += (int)break_dir[1] * BREAK_SPD;
        --break_t[1];
      } else {
        if (p2_l) px[1] -= STEER_SPD;
        if (p2_r) px[1] += STEER_SPD;
        if (p2_u) py[1] -= 30;
        if (p2_d) py[1] += 30;
      }
      if (px[1] < 100) px[1] = 100;
      if (px[1] > SKY - 100) px[1] = SKY - 100;
      if (py[1] < 400) py[1] = 400;
      if (py[1] > SKY - 100) py[1] = SKY - 100;

      if (wingman_in_place()) {
        if (w_form_t < 600) ++w_form_t;
        if (++w_pay_t >= 100) {
          w_pay_t = 0;
          add_score(40);
          hud();
        }
      } else {
        w_form_t = 0;
        w_pay_t = 0;
      }
    }
  }
}

static void update_pshots(void) {
  unsigned char i, j;
  for (i = 0; i < MAX_PSHOTS; ++i) {
    if (!pson[i]) continue;
    psx[i] += psvx[i];
    psy[i] -= 100;
    if (psy[i] < 0 || psx[i] < 0 || psx[i] > SKY) {
      pson[i] = 0;
      continue;
    }
    /* Hit planes */
    for (j = 0; j < MAX_PLANES; ++j) {
      if (!pkind[j] || (epflags[j] & 1)) continue;
      if (psx[i] > epx[j] - 160 && psx[i] < epx[j] + 160 &&
          psy[i] > epy[j] - 160 && psy[i] < epy[j] + 160) {
        pson[i] = 0;
        hit_plane_by_shot(j);
        break;
      }
    }
    if (!pson[i]) continue;
    /* Hit boats */
    for (j = 0; j < MAX_DROPS; ++j) {
      if (drkind[j] != DR_BOAT) continue;
      if (psx[i] > drx[j] - 160 && psx[i] < drx[j] + 160 &&
          psy[i] > dry[j] - 160 && psy[i] < dry[j] + 160) {
        pson[i] = 0;
        drkind[j] = DR_NONE;
        add_score(40 * (unsigned int)level);
        bb_sfx(SFX_BOOM);
        hud();
        break;
      }
    }
    if (!pson[i]) continue;
    /* Hit islands */
    for (j = 0; j < MAX_ISLANDS; ++j) {
      if (!islon[j]) continue;
      if (psx[i] > islx[j] - 240 && psx[i] < islx[j] + 240 &&
          psy[i] > isly[j] - 240 && psy[i] < isly[j] + 240) {
        pson[i] = 0;
        if (islhp[j] > 1)
          --islhp[j];
        else {
          islon[j] = 0;
          add_score(ISL_PTS[islsize[j]]);
          bb_sfx(SFX_BOOM);
          hud();
        }
        break;
      }
    }
    if (!pson[i]) continue;
    /* Hit beam motor */
    if (beam_on) {
      int by = beam_y8 >> 3;
      if (psx[i] > beam_mx - 160 && psx[i] < beam_mx + 160 &&
          psy[i] > by - 160 && psy[i] < by + 160) {
        pson[i] = 0;
        hit_beam_motor();
        continue;
      }
    }
    /* Hit giant body */
    if (giant_on && !giant_die_t) {
      if (psx[i] > giant_x - 600 && psx[i] < giant_x + 600 &&
          psy[i] > giant_y - 300 && psy[i] < giant_y + 300) {
        pson[i] = 0;
        hit_giant_body();
      }
    }
  }
}

static void update_eshots(void) {
  unsigned char i;
  for (i = 0; i < MAX_ESHOTS; ++i) {
    if (!eson[i]) continue;
    esx[i] += esvx[i];
    esy[i] += esvy[i];
    if (esy[i] < 0 || esy[i] > SKY || esx[i] < 0 || esx[i] > SKY) {
      eson[i] = 0;
      continue;
    }
    if (!respawn_t && esx[i] > px[0] - 120 && esx[i] < px[0] + 120 &&
        esy[i] > py[0] - 120 && esy[i] < py[0] + 120) {
      eson[i] = 0;
      hit_player(0);
      continue;
    }
    if (two_player && w_lives && !w_respawn_t && esx[i] > px[1] - 120 &&
        esx[i] < px[1] + 120 && esy[i] > py[1] - 120 && esy[i] < py[1] + 120) {
      eson[i] = 0;
      hit_wingman(0);
    }
  }
}

static void update_planes(void) {
  unsigned char i, j;
  int dot;
  for (i = 0; i < MAX_PLANES; ++i) {
    if (!pkind[i]) continue;
    if (epflags[i] & 1) {
      /* Burning plane falling */
      epy[i] += epvy[i];
      if (epburn[i] < BURN_CHAIN) {
        for (j = 0; j < MAX_PLANES; ++j) {
          if (j == i || !pkind[j] || (epflags[j] & 1)) continue;
          if (epx[i] > epx[j] - 200 && epx[i] < epx[j] + 200 &&
              epy[i] > epy[j] - 200 && epy[i] < epy[j] + 200) {
            kill_plane(j, 1, epchain[i]);
          }
        }
      }
      if (++epburn[i] >= BURN_DUR) {
        pkind[i] = PK_NONE;
      }
      continue;
    }

    if (state == ST_TAKEOFF)
      continue; /* hold position & fire during take-off */

    epx[i] += epvx[i];
    epy[i] += epvy[i];
    if (epflags[i] & 4) {
      /* Duel ace bounces horizontally */
      if (epx[i] < 300 || epx[i] > SKY - 300) epvx[i] = -epvx[i];
    } else if (epy[i] < -200 || epy[i] > SKY + 200 || epx[i] < -200 ||
               epx[i] > SKY + 200) {
      if (epform[i] && form_alive[epform[i]]) {
        form_orig[epform[i]] = 0; /* escaped: no formation bonus */
        --form_alive[epform[i]];
      }
      pkind[i] = PK_NONE;
      continue;
    }

    /* Enemy firing: only when player is in front of plane */
    if (epburst[i]) {
      if (epfire_t[i]) --epfire_t[i];
      if (!epfire_t[i]) {
        spawn_enemy_shot(epx[i], epy[i], 0, 55);
        --epburst[i];
        epfire_t[i] = epburst[i] ? 2 : 45;
      }
    } else {
      if (epfire_t[i]) --epfire_t[i];
      if (!epfire_t[i]) {
        dot = ((px[0] - epx[i]) >> 4) * (int)epvx[i] +
              ((py[0] - epy[i]) >> 4) * (int)epvy[i];
        if (dot > 0) {
          epburst[i] = (unsigned char)(5 + level);
          epfire_t[i] = 0;
        } else {
          epfire_t[i] = 30;
        }
      }
    }

    /* Plane-player collision */
    if (!respawn_t && epx[i] > px[0] - 150 && epx[i] < px[0] + 150 &&
        epy[i] > py[0] - 150 && epy[i] < py[0] + 150) {
      pkind[i] = PK_NONE;
      hit_player(0);
    }
  }
}

static void update_giant(void) {
  unsigned char i, mode, shots;
  int tx, ty;
  if (!giant_on) return;

  if (giant_die_t) {
    if (--giant_die_t == 0) {
      giant_on = 0;
      start_level((unsigned char)(level + 1));
    }
    return;
  }

  if (giant_enter_t) {
    --giant_enter_t;
    if (giant_y < 900) giant_y += 4;
    return;
  }

  giant_x += giant_vx;
  if (giant_x < 800 || giant_x > SKY - 800) giant_vx = -giant_vx;

  /* Update lasers */
  for (i = 0; i < giant_turrets; ++i) {
    if (!t_hp[i] || t_kind[i] != TK_LASER) continue;
    if (t_lstate[i] == 0) {
      if (t_ltimer[i])
        --t_ltimer[i];
      else {
        t_lstate[i] = 1;
        t_ltimer[i] = 65;
      } /* 1.3s charge */
    } else if (t_lstate[i] == 1) {
      if (--t_ltimer[i] == 0) {
        t_lstate[i] = 2;
        t_ltimer[i] = 40;
      } /* 0.8s burn */
    } else if (t_lstate[i] == 2) {
      tx = giant_x + ((int)t_col[i] - 11) * 60;
      if (!respawn_t && px[0] > tx - 100 && px[0] < tx + 100 &&
          py[0] > giant_y) {
        hit_player(1); /* laser costs the whole plane */
      }
      if (--t_ltimer[i] == 0) {
        t_lstate[i] = 0;
        t_ltimer[i] = 150;
      }
    }
  }

  /* Giant gun bursts & reload */
  if (giant_reload_t) {
    --giant_reload_t;
    return;
  }
  if (giant_fire_t) {
    --giant_fire_t;
    return;
  }

  mode = BOSS_MODES[level - 1];
  shots = BOSS_BURST[level - 1];
  tx = giant_x;
  ty = giant_y + 200;
  for (i = 0; i < shots; ++i) {
    signed char vx =
      (mode & BM_FAN) ? (signed char)(((int)i * 2 - (int)(shots - 1)) * 10) : 0;
    spawn_enemy_shot(tx, ty, vx, 55);
  }
  if (++giant_bursts_done >= 5) {
    giant_bursts_done = 0;
    giant_reload_t = 130; /* 2.6s reload */
  } else {
    giant_fire_t = giant_burst_interval();
  }
}

static void update_world(void) {
  unsigned char i;

  /* Engine cough timer */
  if (cough_t) {
    if (--cough_t == 0) {
      cough_dur = 125; /* 2.5s */
      cough_t = next_cough_wait();
    }
  }

  /* Level 7 coast arrival */
  if (level == 7 && !over_land && land_t) {
    if (--land_t == 0) {
      over_land = 1;
      coast_guns = 16;
      for (i = 0; i < 16; ++i) coast_hp[i] = 4;
    }
  }

  /* Ace from behind warning countdown */
  if (behind_ace_t) {
    if (--behind_ace_t == 0) {
      spawn_plane(PK_ACE, SKY / 2, SKY - 100, 0, -24, 1, 0, 2);
    }
  }

  /* Duel trigger & timeout */
  if (!duel_on && !giant_on && level_kills >= LVL_QUOTA[level - 1]) {
    start_duel();
  }
  if (duel_on && duel_t) {
    if (--duel_t == 0) {
      for (i = 0; i < MAX_PLANES; ++i) {
        if (pkind[i] && (epflags[i] & 4)) pkind[i] = PK_NONE;
      }
      spawn_giant();
    }
  }

  /* Periodic spawners */
  if (!duel_on && (!giant_on || level >= 5)) {
    if (attack_t) {
      if (--attack_t == 0) {
        spawn_attack();
        attack_t = next_attack_wait();
      }
    }
  }
  if (crate_t) {
    if (--crate_t == 0) {
      spawn_drop(DR_CRATE, 400 + (int)(bb_rnd16() % 3200), 100);
      crate_t = next_crate_wait();
    }
  }
  if (!over_land) {
    if (boat_t) {
      if (--boat_t == 0) {
        spawn_drop(DR_BOAT, 400 + (int)(bb_rnd16() % 3200), 100);
        boat_t = next_boat_wait();
      }
    }
    if (island_t) {
      if (--island_t == 0) {
        spawn_island(bb_rnd() % 3, 600 + (int)(bb_rnd16() % 2800), 100);
        island_t = next_island_wait();
      }
    }
    if (raft_t) {
      if (--raft_t == 0) {
        spawn_drop(DR_RAFT, 400 + (int)(bb_rnd16() % 3200), 100);
        raft_t = next_raft_wait();
      }
    }
  }
  if (beam_t) {
    if (--beam_t == 0) {
      if (level >= 3) spawn_beam();
      beam_t = next_beam_wait();
    }
  }

  /* Update drops / boats / rafts */
  for (i = 0; i < MAX_DROPS; ++i) {
    if (!drkind[i]) continue;
    dry[i] += 18;
    if (dry[i] > SKY + 100) {
      drkind[i] = DR_NONE;
      continue;
    }
    if (drkind[i] != DR_BOAT && !respawn_t && drx[i] > px[0] - 200 &&
        drx[i] < px[0] + 200 && dry[i] > py[0] - 200 && dry[i] < py[0] + 200) {
      unsigned char k = drkind[i];
      drkind[i] = DR_NONE;
      collect_pickup(k);
    }
  }

  /* Update islands */
  for (i = 0; i < MAX_ISLANDS; ++i) {
    if (!islon[i]) continue;
    isly[i] += 10;
    if (isly[i] > SKY + 200) {
      islon[i] = 0;
      continue;
    }
    if (islfire[i])
      --islfire[i];
    else {
      try_fire_flak(islx[i], isly[i]);
      islfire[i] = 90;
    }
  }

  /* Update flak shells */
  for (i = 0; i < MAX_FLAK; ++i) {
    if (!flakon[i]) continue;
    if (--flakt[i] == 0) {
      flakon[i] = 0;
      if (!respawn_t && px[0] > flakx[i] - 250 && px[0] < flakx[i] + 250 &&
          py[0] > flaky[i] - 250 && py[0] < flaky[i] + 250) {
        hit_player(0);
      }
    }
  }

  /* Update beam */
  if (beam_on) {
    if (beam_delay) {
      --beam_delay;
    } else {
      beam_y8 += 21; /* 21 * 250 / 32000 = 0.1640625 SKY in 5s */
      if (beam_y8 >= 32000) {
        beam_on = 0;
      } else {
        int by = beam_y8 >> 3;
        if (!respawn_t && py[0] > by - 100 && py[0] < by + 100) {
          hit_player(0);
        }
      }
    }
  }
}

static void render_sprites(void) {
  unsigned char i, slot = 0;
  /* P1 */
  if (!respawn_t && (!hurt_t || (bb_frames & 2))) {
    bb_spr(SLOT_P1, SPR_P38, sky_to_sx(px[0]), sky_to_sy(py[0]));
  } else {
    bb_spr_hide(SLOT_P1);
  }
  /* P2 */
  if (two_player && w_lives && !w_respawn_t && (!w_hurt_t || (bb_frames & 2))) {
    bb_spr(SLOT_P2, SPR_WINGMAN, sky_to_sx(px[1]), sky_to_sy(py[1]));
  } else {
    bb_spr_hide(SLOT_P2);
  }
  /* Lead player shot */
  for (i = 0; i < MAX_PSHOTS; ++i) {
    if (pson[i]) {
      bb_spr(SLOT_SHOT, SPR_SHOT, sky_to_sx(psx[i]), sky_to_sy(psy[i]));
      break;
    }
  }
  if (i == MAX_PSHOTS) bb_spr_hide(SLOT_SHOT);
  /* Up to 3 enemy planes */
  for (i = 0; i < MAX_PLANES && slot < 3; ++i) {
    if (pkind[i]) {
      unsigned char s = (unsigned char)(SLOT_FOE0 + slot);
      bb_spr(s, SPR_FOE, sky_to_sx(epx[i]), sky_to_sy(epy[i]));
      if (epflags[i] & 1) {
        bb_spr_color(s, (bb_frames & 2) ? BB_YELLOW : BB_RED);
      } else if (pkind[i] == PK_ACE) {
        bb_spr_color(s, BB_YELLOW);
      } else if (pkind[i] == PK_RAIDER) {
        bb_spr_color(s, BB_RED);
      } else {
        bb_spr_color(s, BB_ORANGE);
      }
      ++slot;
    }
  }
  while (slot < 3) {
    bb_spr_hide((unsigned char)(SLOT_FOE0 + slot));
    ++slot;
  }
  /* Drop / boat / raft */
  for (i = 0; i < MAX_DROPS; ++i) {
    if (drkind[i]) {
      bb_spr(SLOT_DROP, SPR_CRATE, sky_to_sx(drx[i]), sky_to_sy(dry[i]));
      bb_spr_color(SLOT_DROP, drkind[i] == DR_CRATE ? BB_LIGHTGREEN
                              : drkind[i] == DR_GUN ? BB_CYAN
                                                    : BB_YELLOW);
      break;
    }
  }
  if (i == MAX_DROPS) bb_spr_hide(SLOT_DROP);
  /* Giant */
  if (giant_on) {
    bb_spr(SLOT_BOSS, SPR_BOSS, sky_to_sx(giant_x) - 16, sky_to_sy(giant_y));
  } else {
    bb_spr_hide(SLOT_BOSS);
  }
}

/* ── Title & Main Loop ── */

static void title(void) {
  state = ST_TITLE;
  bb_splits_clear();
  bb_colors(BB_BLACK, BB_DARKGREY, BB_BLUE, BB_LIGHTBLUE);
  bb_spr_all_hide();
  bb_spr_size(SLOT_BOSS, 0, 0);
  bb_room(ROOM_TITLE);
  bb_music(SONG_RAID);
  if (best) {
    bb_text(14, 20, "BEST", BB_YELLOW);
    bb_num(19, 20, (unsigned int)(best / 10), 5, BB_WHITE);
  }
  for (;;) {
    bb_frame();
    if (bb_btnp(BB_UP) || bb_btnp(BB_DOWN)) {
      two_player ^= 1;
      bb_sfx(SFX_GUN);
    }
    bb_text(12, 12, two_player ? "  1P SOLO    " : "> 1P SOLO    ",
            two_player ? BB_GREY : BB_LIGHTGREEN);
    bb_text(12, 14, two_player ? "> 2P WINGMAN " : "  2P WINGMAN ",
            two_player ? BB_LIGHTGREEN : BB_GREY);
    bb_text(14, 22, (bb_frames & 32) ? "PRESS  FIRE" : "           ", BB_WHITE);
    bb_spr(SLOT_P1, SPR_P38, 150, 74);
    if (bb_btnp(BB_FIRE)) break;
  }
}

int main(void) {
  unsigned char p1_f;
  bb_init();
  for (;;) {
    title();
    score = 0;
    lives = 3;
    guns = 1;
    streak = 0;
    won = 0;
    invuln_cheat = 0;
    if (two_player) {
      w_lives = 3;
      w_health = 5;
      w_guns = 1;
      w_respawn_t = 0;
      w_hurt_t = 0;
      w_form_t = 0;
      w_pay_t = 0;
    }
    start_level(1);

    while (state != ST_TITLE) {
      bb_frame();

      if (state == ST_WON) {
        bb_text(14, 11, "MISSION  WON", BB_YELLOW);
        if (bb_btnp(BB_FIRE)) state = ST_TITLE;
        continue;
      }

      if (state == ST_CONTINUE) {
        bb_text(14, 11, "CONTINUE?", BB_RED);
        bb_num(24, 11, (unsigned int)((cont_t + 49) / 50), 1, BB_WHITE);
        if (bb_btn(BB_FIRE)) {
          lives = 3;
          score = 0;
          guns = 1;
          health = 5;
          ammo = 400;
          streak = 0;
          respawn_t = 0;
          hurt_t = 75;
          state = ST_PLAY;
          hud();
        } else if (cont_t) {
          if (--cont_t == 0) {
            if (score > best) best = score;
            state = ST_TITLE;
          }
        }
        continue;
      }

      if (hurt_t == 47)
        bb_split_mc(1, 1, BB_DARKGREY, BB_BLACK, BB_BLUE, BB_LIGHTBLUE);
      if (hurt_t) --hurt_t;

      if (respawn_t) {
        if (--respawn_t == 0) {
          health = 5;
          ammo = 400;
          airspeed = 1000;
          stalling = 0;
          stall_hold = 0;
          hurt_t = 75; /* 1.5s safe */
          bb_split_mc(1, 1, BB_DARKGREY, BB_BLACK, BB_BLUE, BB_LIGHTBLUE);
          hud();
        }
      }

      /* Ocean animation & 3-phase split scroll (locked 50 fps at full throttle) */
      if ((bb_frames & 1) == 0) {
        bb_char_scroll_down(TILE_WAVE);
        bb_char_scroll_down(T_SEA_SWELL);
      }
      --scroll_t;
      if (scroll_t == 2) {
        bb_scroll_down(17, 24);
        draw_gauges();
      } else if (scroll_t == 1) {
        bb_scroll_down(9, 17);
      } else if (scroll_t == 0) {
        bb_scroll_down(1, 9);
        draw_top_sea();
        scroll_t = (airspeed >= 1200) ? 3 : (airspeed <= 800) ? 7 : 5;
      }

      if (state == ST_TAKEOFF) {
        if (!two_player && bb_btnp2(BB_FIRE)) join_wingman();
        p1_f = two_player ? bb_btn1(BB_FIRE) : bb_btn(BB_FIRE);
        takeoff_t += p1_f ? 5 : 2;
        if (takeoff_t >= 1100) {
          state = ST_PLAY;
        }
        render_sprites();
        continue;
      }

      update_controls();
      update_pshots();
      update_eshots();
      update_planes();
      update_giant();
      update_world();
      render_sprites();
    }

    if (score > best) best = score;
    bb_music(BB_STOP);
  }
}

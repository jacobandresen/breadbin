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

#include <string.h>

/* Sprites: player 1, player 2 and the shots have their own, unless there is no player 2; the giant takes the last two,
 * and what flies takes the others. Those left over show more of the shots. */
#define SLOT_P1    0
#define SLOT_P2    1
#define SLOT_SHOT  2
#define SLOT_FOE   3
#define SLOT_GIANT 6

/* The sky is 0..4000 both ways; all else is per frame, 50 a second. */
#define SKY       4000
#define STEER_SPD 40
#define BREAK_SPD 40
#define BREAK_DUR 15
#define BREAK_CD  200

/* Within r of each other. */
#define NEAR(a, b, r) ((unsigned int)((a) - (b) + (r)) < 2 * (r))

enum { ST_TITLE, ST_TAKEOFF, ST_PLAY, ST_CONTINUE, ST_WON };
enum { PK_NONE, PK_FIGHTER, PK_RAIDER, PK_ACE };
enum { DR_NONE, DR_CRATE, DR_GUN, DR_REPAIR, DR_BOAT, DR_RAFT };
enum { TK_GUN = 1, TK_LASER };

/* What a plane is up to (epflags). */
#define F_BURNS  1
#define F_BEHIND 2 /* came from behind */
#define F_DUEL   4 /* the lone ace */
#define F_DODGES 8

/* The ways a giant fires. */
#define BM_FAN      1
#define BM_AIM      2
#define BM_SWEEP    4
#define BM_CURTAIN  8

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

/* ---- game state ---- */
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

/* Which of the rounds, the enemy's rounds and the flak shells are in the air */
static unsigned char live[MAX_PSHOTS + MAX_ESHOTS + MAX_FLAK];
#define pson   live
#define eson   (live + MAX_PSHOTS)
#define flakon (live + MAX_PSHOTS + MAX_ESHOTS)

/* Player fire */
static unsigned char fire_cd;
static int psx[MAX_PSHOTS], psy[MAX_PSHOTS];
static signed char psvx[MAX_PSHOTS];

/* Enemy shots */
static int esx[MAX_ESHOTS], esy[MAX_ESHOTS];
static signed char esvx[MAX_ESHOTS], esvy[MAX_ESHOTS];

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
static unsigned char giant_bursts_done;
static unsigned int giant_fire_t;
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

#define STAMPS 3 /* the last is for the islands that fight */
static unsigned char on_kind[STAMPS], on_x[STAMPS], on_rows[STAMPS];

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

/* ---- helpers ---- */

/* Where that is on the screen, kept on it. */
static int sky_to_sx(int x) {
  if (x < -432) x = -432;
  if (x > 4176) x = 4176;
  return ((unsigned int)(x + 432) >> 4) + 8;
}

static int sky_to_sy(int y) {
  static unsigned char v;
  if (y < 0) y = 0;
  if (y > 3754) y = 3754;
  v = (unsigned int)y >> 4;
  return 12 + v - (v >> 2);
}

/* A timer that is not off (0) has just run out. */
static unsigned char due(unsigned int *t) {
  return *t && --*t == 0;
}

static unsigned char streak_mult(void) {
  return streak >= 45 ? 10 : 1 + streak / 5;
}

static unsigned char wingman_flies(void) {
  return two_player && w_lives && !w_respawn_t;
}

static unsigned char wingman_in_place(void) {
  int dx = bb_abs(px[1] - px[0]), dy = py[1] - py[0];
  return wingman_flies() && dx >= 150 && dx <= 700 && dy >= 50 && dy <= 500;
}

static unsigned char wingman_mult(void) {
  return !wingman_in_place() ? 1 : w_form_t >= 500 ? 3 : 2;
}

/* Rounds and health, over the sea at the bottom right. */
static void draw_gauges(void) {
  unsigned char i, n, y, color;
  static unsigned char *s, *k;
  n = ((ammo + 56u) * 9u) >> 9;
  color = ammo <= 50 ? BB_RED : BB_YELLOW;
  s = BB_SCREEN + 23 * 40 + 28;
  k = BB_COLOR + 23 * 40 + 28;
  for (y = 0; y < 2; ++y) {
    s[0] = y ? 8 : 1; /* AM and HP */
    s[1] = y ? 16 : 13;
    k[0] = k[1] = BB_WHITE;
    for (i = 0; i < 8; ++i) {
      s[2 + i] = i < n ? TILE_BAR : TILE_BAR_EMPTY;
      k[2 + i] = i < n ? color : BB_BLACK;
    }
    s += 40;
    k += 40;
    n = health >= 5 ? 8 : health * 2 - 1;
    if (!health) n = 0;
    color = health <= 1 ? BB_RED : BB_GREEN;
  }
}

static void hud(void) {
  unsigned char i, m = streak_mult();
  bb_set_tile_col(1, 0, TILE_COIN, BB_YELLOW);
  bb_score(3, 0, score / 10, 1, BB_WHITE);
  bb_text(9, 0, m > 1 ? "X  " : "   ", BB_YELLOW);
  if (m > 1) bb_num(10, 0, m, m > 9 ? 2 : 1, BB_YELLOW);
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
    bb_set_tile_col((unsigned char)(35 + i), 0, TILE_HEART,
                    (i < lives) ? BB_RED : BB_DARKGREY);
  }
  draw_gauges();
}

/* ---- wait generators ---- */

static unsigned int next_cough_wait(void) {
  return bb_rnd_range(22 * 50, 45 * 50);
}

static unsigned int next_crate_wait(void) {
  return ammo < 100 ? bb_rnd_range(5 * 50, 8 * 50)
                    : bb_rnd_range(14 * 50, 22 * 50);
}

static unsigned int next_attack_wait(void) {
  return bb_rnd_range(79 - 4 * level, 137 - 7 * level);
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

/* ---- spawners ---- */

static void clear_entities(void) {
  memset(live, 0, sizeof live);
  memset(pkind, PK_NONE, sizeof pkind);
  memset(drkind, DR_NONE, sizeof drkind);
  memset(islon, 0, sizeof islon);
  memset(form_alive, 0, sizeof form_alive);
  beam_on = duel_on = giant_on = giant_turrets = 0;
  duel_t = behind_ace_t = giant_hp = giant_die_t = 0;
}

static signed char spawn_plane(unsigned char kind, int x, int y, signed char vx,
                               signed char vy, unsigned char hp,
                               unsigned char fid, unsigned char flags) {
  unsigned char i;
  for (i = 0; i < MAX_PLANES; ++i) {
    if (pkind[i]) continue;
    pkind[i] = kind;
    epx[i] = x;
    epy[i] = y;
    epvx[i] = vx;
    epvy[i] = vy;
    ephp[i] = hp;
    epform[i] = fid;
    epflags[i] = flags;
    epburn[i] = epburst[i] = 0;
    epchain[i] = 1;
    epfire_t[i] = 25 + (bb_rnd() & 31);
    return i;
  }
  return -1;
}

static void spawn_drop(unsigned char kind, int x, int y) {
  unsigned char i;
  for (i = 0; i < MAX_DROPS; ++i) {
    if (drkind[i]) continue;
    drkind[i] = kind;
    drx[i] = x;
    dry[i] = y;
    return;
  }
}

/* Something comes in at the top. */
static void bring_drop(unsigned char kind) {
  spawn_drop(kind, 400 + bb_rnd16() % 3200, 100);
}

static void bring_island(unsigned char sz, int x);

static void spawn_island(unsigned char sz, int x, int y) {
  unsigned char i;
  for (i = 0; i < MAX_ISLANDS; ++i) {
    if (islon[i]) continue;
    islon[i] = 1;
    islsize[i] = sz;
    islx[i] = x;
    isly[i] = y;
    islhp[i] = ISL_HP[sz];
    islfire[i] = 40;
    bring_island(sz, x);
    return;
  }
}

static void spawn_beam(void) {
  if (level < 3 || beam_on) return;
  beam_on = 1;
  beam_y8 = 0;
  beam_delay = 75;
  beam_hp = 3 + (bb_rnd() & 7);
  beam_mx = 800 + bb_rnd16() % 2400;
}

static void spawn_formation(unsigned char n, unsigned char kind) {
  unsigned char i;
  int x = 600 + bb_rnd16() % 2000;
  next_form_id = next_form_id % 4 + 1;
  form_alive[next_form_id] = 0;
  for (i = 0; i < n; ++i, x += 220)
    if (spawn_plane(kind, x, i & 1 ? 290 : 150, 0, 20, 1, next_form_id, 0) >= 0)
      ++form_alive[next_form_id];
  form_orig[next_form_id] = form_alive[next_form_id];
}

static void spawn_attack(void) {
  unsigned char r = bb_rnd();
  last_atk_size = 2;
  if (level >= 3 && r < 40) { /* pincers */
    last_atk_type = 2;
    spawn_plane(PK_FIGHTER, 200, 400, 18, 16, 1, 0, 0);
    spawn_plane(PK_FIGHTER, SKY - 200, 400, -18, 16, 1, 0, 0);
  } else if (level >= 3 && r < 80) { /* a pair from behind */
    last_atk_type = 3;
    spawn_plane(PK_RAIDER, 1200, SKY - 100, 0, -24, 1, 0, 0);
    spawn_plane(PK_RAIDER, 2800, SKY - 100, 0, -24, 1, 0, 0);
  } else if (level >= 2 && r < 115) { /* an ace from behind */
    last_atk_type = last_atk_size = 1;
    behind_ace_t = 75;
  } else {
    last_atk_type = 0;
    last_atk_size += bb_rnd() % (level < 3 ? level + 1 : 4);
    spawn_formation(last_atk_size, bb_rnd() < 80 ? PK_RAIDER : PK_FIGHTER);
  }
}

static unsigned char giant_burst_interval(void) {
  return level < 7 ? 28 : giant_hp * 2 <= giant_max_hp ? 12 : 24;
}

static void size_giant(unsigned char big) {
  bb_spr_size(SLOT_GIANT, big, big);
  bb_spr_size(SLOT_GIANT + 1, big, big);
}

static void spawn_giant(void) {
  unsigned char i;
  const unsigned char *t = TURRET_DATA + TURRET_OFF[level - 1] * 3;
  duel_on = 0;
  giant_on = 1;
  bb_music(SONG_BOSS);
  giant_max_hp = giant_hp = BOSS_HP[level - 1];
  giant_enter_t = 200;
  giant_x = SKY / 2;
  giant_y = 200;
  giant_vx = 12;
  giant_bursts_done = 0;
  giant_fire_t = giant_burst_interval();
  giant_turrets = TURRET_OFF[level] - TURRET_OFF[level - 1];
  for (i = 0; i < giant_turrets; ++i) {
    t_row[i] = *t++;
    t_col[i] = *t++;
    t_kind[i] = *t++;
    t_hp[i] = t_kind[i] == TK_LASER ? 30 : 16;
    t_lstate[i] = 0;
    t_ltimer[i] = 150;
  }
  size_giant(1);
}

static void spawn_enemy_shot(int x, int y, signed char vx, signed char vy) {
  unsigned char i;
  for (i = 0; i < MAX_ESHOTS; ++i) {
    if (eson[i]) continue;
    eson[i] = 1;
    esx[i] = x;
    esy[i] = y;
    esvx[i] = vx;
    esvy[i] = vy;
    return;
  }
}

/* A flak gun shells the place where the plane is, unless it is near. */
static void try_fire_flak(int gx, int gy) {
  long dx = bb_abs(px[0] - gx), dy = bb_abs(py[0] - gy);
  unsigned char i;
  if (dx * dx + dy * dy < 1440000L) return;
  for (i = 0; i < MAX_FLAK; ++i) {
    if (flakon[i]) continue;
    flakon[i] = 1;
    flakx[i] = px[0];
    flaky[i] = py[0];
    flakt[i] = 50;
    return;
  }
}

/* ---- player damage, wingman, pickups ---- */

/* The sea; its dark parts turn red when a plane is hit. */
static void sea(unsigned char ink) {
  bb_split_mc(1, 1, BB_BLUE, ink, BB_BLACK, BB_LIGHTBLUE);
}

/* The player's plane as it leaves the carrier. */
static void refit(void) {
  health = 5;
  ammo = 400;
  airspeed = 1000;
  stall_hold = stalling = 0;
}

static void refit_wingman(void) {
  w_health = 5;
  w_respawn_t = w_form_t = w_pay_t = 0;
  w_hurt_t = 75;
  px[1] = px[0] + 300;
  py[1] = py[0] + 200;
}

static void start_level(unsigned char lv) {
  unsigned char i, n;
  level = lv;
  bb_spr_all_hide();
  size_giant(0);
  bb_room(ROOM_SEA);
  bb_colors(BB_BLACK, BB_BLUE, BB_BLACK, BB_LIGHTBLUE);
  bb_split_text(0, 0, BB_BLACK, BB_BLACK);
  sea(BB_BLACK);
  bb_splits_on(2);
  bb_music(SONG_RAID);

  clear_entities();
  state = ST_TAKEOFF;
  refit();
  if (guns > 1) --guns;
  if (w_guns > 1) --w_guns;
  px[0] = SKY / 2;
  py[0] = 3200;
  px[1] = px[0] + 300;
  py[1] = py[0] + 200;
  fire_cd = break_t[0] = break_t[1] = tap_t[0] = tap_t[1] = 0;
  over_land = coast_guns = 0;
  takeoff_t = hurt_t = respawn_t = break_cd[0] = break_cd[1] = 0;
  level_kills = cough_dur = 0;
  scroll_t = 5;
  memset(on_rows, 0, sizeof on_rows);

  cough_t = 25 * 50;
  land_t = level == 7 ? 25 * 50 + 25 : 0;
  attack_t = next_attack_wait();
  crate_t = next_crate_wait();
  boat_t = next_boat_wait();
  island_t = next_island_wait();
  raft_t = next_raft_wait();
  beam_t = next_beam_wait();

  n = level > 2 ? 9 : 3 + 2 * level; /* planes wait there already */
  for (i = 0; i < n; ++i)
    spawn_plane(PK_FIGHTER, 400 + i * 380, i & 1 ? 640 : 400, 0, 0, 1, 0, 0);
  hud();
}

static void join_wingman(void) {
  if (two_player) return;
  two_player = 1;
  w_lives = 3;
  w_guns = guns;
  refit_wingman();
}

static void lose_life(void) {
  if (invuln_cheat) return;
  --lives;
  health = 0;
  streak = stall_hold = stalling = 0;
  sea(BB_RED);
  bb_sfx(SFX_BOOM);
  if (lives) {
    respawn_t = 80;
  } else {
    state = ST_CONTINUE;
    cont_t = 9 * 50;
  }
  hud();
}

/* Two planes that break together cannot be hit. */
static unsigned char both_break(void) {
  return two_player && break_t[0] && break_t[1];
}

static void hit_player(unsigned char lethal) {
  if (invuln_cheat || respawn_t || hurt_t || state != ST_PLAY || both_break())
    return;
  streak = 0;
  if (lethal || health <= 1) {
    lose_life();
    return;
  }
  --health;
  if (guns > 2) --guns;
  hurt_t = 55;
  sea(BB_RED);
  bb_sfx(SFX_BOOM);
  hud();
}

static void hit_wingman(unsigned char lethal) {
  if (!wingman_flies() || w_hurt_t || both_break()) return;
  bb_sfx(SFX_BOOM);
  if (lethal || w_health <= 1) {
    w_health = w_form_t = 0;
    if (--w_lives) w_respawn_t = 150;
    return;
  }
  --w_health;
  if (w_guns > 2) --w_guns;
  w_hurt_t = 55;
}

static void collect_pickup(unsigned char kind) {
  unsigned char m = streak_mult();
  if (kind == DR_CRATE) {
    ammo = ammo > 250 ? 400 : ammo + 150;
  } else if (kind == DR_GUN) {
    if (guns < 5) ++guns;
    if (w_guns < 5) ++w_guns;
    score += guns * 30;
  } else if (kind == DR_REPAIR) {
    health = health > 3 ? 5 : health + 2;
  } else { /* a raft */
    score += m * m * 150;
  }
  bb_sfx(SFX_PICKUP);
  hud();
}

/* Something is shot to pieces. */
static void destroyed(unsigned int pts) {
  score += pts;
  bb_sfx(SFX_BOOM);
  hud();
}

/* A plane is shot down, or set on fire by one that burns: `chain` is how many
 * went before it then. */
static void kill_plane(unsigned char i, unsigned char chain) {
  static const unsigned char worth[4] = {0, 20, 30, 50};
  unsigned char kind = pkind[i], fid = epform[i], was = epflags[i];
  unsigned int pts = worth[kind] * level * streak_mult() * wingman_mult();

  if (was & F_BEHIND) pts += 400;
  if (was & F_DUEL) pts += 600 * level;
  epchain[i] = ++chain;
  if (chain > 1) pts += chain * chain * 100;
  ++streak;
  ++level_kills;
  if (fid && form_alive[fid] && --form_alive[fid] == 0 && form_orig[fid] > 1)
    pts += form_orig[fid] * 50; /* the whole formation */

  if (kind == PK_ACE)
    spawn_drop(DR_GUN, epx[i], epy[i]);
  else if (bb_rnd() < 15)
    spawn_drop(DR_REPAIR, epx[i], epy[i]);

  epflags[i] = F_BURNS;
  epburn[i] = 0;
  epvx[i] = 0;
  epvy[i] = 28;
  if (was & F_DUEL) {
    pkind[i] = PK_NONE;
    spawn_giant();
  }
  destroyed(pts);
}

/* One round in twelve glances off. */
static unsigned char hit_plane_by_shot(unsigned char i) {
  if (bb_rnd() < 21) return 0;
  if (ephp[i] > 1)
    --ephp[i];
  else
    kill_plane(i, 0);
  return 1;
}

static void start_break(unsigned char p, signed char dir) {
  if (break_cd[p] || break_t[p]) return;
  break_t[p] = BREAK_DUR;
  break_dir[p] = dir;
  break_cd[p] = BREAK_CD;
}

static void fire_volley(void) {
  unsigned char n, i;
  int spread;
  if (!ammo) return;
  --ammo;
  n = GUN_ROUNDS[guns - 1];
  fire_cd = GUN_CD[guns - 1];

  for (i = 0; i < MAX_PLANES; ++i) { /* aces see half of it coming */
    if (pkind[i] != PK_ACE || epflags[i] & F_BURNS) continue;
    epflags[i] &= ~F_DODGES;
    if (bb_rnd() >= 141) continue;
    epflags[i] |= F_DODGES;
    epvx[i] = epx[i] < SKY / 2 ? 35 : -35;
  }

  spread = (n - 1) * -30;
  for (i = 0; i < MAX_PSHOTS && n; ++i) {
    if (pson[i]) continue;
    pson[i] = 1;
    psx[i] = px[0] + spread;
    psy[i] = py[0] - 80;
    psvx[i] = spread / 20;
    spread += 60;
    --n;
  }
  bb_sfx(SFX_GUN);
  draw_gauges();
}

static void hit_giant_body(void) {
  if (giant_die_t || --giant_hp) return;
  if (level == 7) {
    won = 1;
    state = ST_WON;
    destroyed(5500);
  } else {
    giant_die_t = 100;
    destroyed(500 * level);
  }
}

static void hit_turret(unsigned char i) {
  if (--t_hp[i]) return;
  destroyed(t_kind[i] == TK_LASER ? 900 : 300);
}

/* Where a turret is above the sea: each column of the plan is 60 wide. */
static int turret_x(unsigned char i) {
  return giant_x + (t_col[i] - 11) * 60;
}

#ifdef BB_TEST
static void hit_coast_gun(unsigned char gi) {
  if (--coast_hp[gi]) return;
  --coast_guns;
  destroyed(80 * level);
}
#endif

static void hit_beam_motor(void) {
  if (--beam_hp) return;
  beam_on = 0;
  destroyed(300 * level);
}

/* ---- ocean / land background ---- */

/* What comes in at the top, a row at a time from its lowest: a run of tiles, row by row. */
enum { ST_CLOUD, ST_SMALL_CLOUD, ST_ISLAND, ST_SMALL_ISLAND };
static const unsigned char st_tile[4] = {TILE_CLOUD, TILE_SMALL_CLOUD,
                                         TILE_ISLAND, TILE_SMALL_ISLAND};
static const unsigned char st_wide[4] = {12, 7, 10, 6},
                           st_high[4] = {4, 3, 5, 3};
static void bring(unsigned char i, unsigned char kind, unsigned char x) {
  on_kind[i] = kind;
  on_x[i] = x;
  on_rows[i] = st_high[kind];
}

/* An island that fights, its middle over sky x. */
static void bring_island(unsigned char sz, int x) {
  bring(2, sz ? ST_ISLAND : ST_SMALL_ISLAND,
        (((x >> 4) + 47) >> 3) - (sz ? 5 : 3));
}

/* The next row is made here ahead of time, then copied to the screen. */
static unsigned char top_tiles[40], top_inks[40], top_made;

static void sea_tile(unsigned char x, unsigned char t) {
  if (x >= 40) return;
  top_tiles[x] = t;
  top_inks[x] = bb_tile_color[t];
}

static void make_top_row(void) {
  static unsigned char at[2] = {4, 24}; /* the dark swells drift about */
  static unsigned char i, x, n, t, r;
  top_made = 1;
  if (over_land) {
    for (x = 0; x < 40; ++x)
      sea_tile(x, bb_rnd() < 40 ? TILE_SAND : TILE_JUNGLE);
    return;
  }
  memset(top_tiles, 32, 40);
  for (i = 0; i < 2; ++i) {
    r = bb_rnd();
    x = at[i] + (r & 3) - (r >> 2 & 3); /* past the left is past the right */
    if (x >= 38 && x < 200) x = 0;
    at[i] = x;
    sea_tile(x, TILE_SWELL_LEFT);
    for (n = 3 + (r >> 5); n; --n) sea_tile(++x, TILE_SWELL);
    sea_tile(++x, TILE_SWELL_RIGHT);
  }
  sea_tile(bb_rnd() & 63, TILE_SPRAY);
  if (state == ST_TAKEOFF && takeoff_t < 240) { /* still over the carrier */
    sea_tile(14, TILE_DECK_LEFT);
    for (x = 15; x < 25; ++x) sea_tile(x, x == 20 ? TILE_DECK_LINE : TILE_DECK);
    sea_tile(25, TILE_DECK_RIGHT);
    return;
  }
  for (i = STAMPS; i--;) { /* clouds over islands */
    if (!on_rows[i]) {
      if (i == 2 || on_rows[2] || (r = bb_rnd()) & 7) continue;
      bring(i, r & 8 ? ST_CLOUD : ST_SMALL_CLOUD, bb_rnd() % 44 - 6);
    }
    r = on_kind[i];
    x = on_x[i];
    n = st_wide[r];
    t = st_tile[r] + --on_rows[i] * n;
    for (; n; --n) sea_tile(x++, t++);
  }
}

/* ---- per-frame updates ---- */

static unsigned char joy, fresh; /* player 1's stick, and what is new on it */

static void read_stick(void) {
  if (!two_player && bb_btnp2(BB_FIRE)) join_wingman();
  joy = two_player ? bb_joy1_now : bb_joy_now;
  fresh = two_player ? bb_joy1_now & ~bb_joy1_was : bb_joy_now & ~bb_joy_was;
}

/* Two taps the same way within 10 frames: the plane breaks. */
static void taps(unsigned char p, unsigned char now) {
  if (break_cd[p]) --break_cd[p];
  if (tap_t[p]) --tap_t[p];
  now &= BB_LEFT | BB_RIGHT;
  if (!now) return;
  if (tap_t[p] && tap_dir[p] == now) {
    start_break(p, now & BB_LEFT ? -1 : 1);
    tap_t[p] = 0;
  } else {
    tap_dir[p] = now;
    tap_t[p] = 10;
  }
}

static int within(int v, int low) {
  return v < low ? low : v > SKY - 100 ? SKY - 100 : v;
}

static void steer(unsigned char p, unsigned char stick) {
  int x = px[p];
  if (break_t[p]) {
    x += break_dir[p] * BREAK_SPD;
    --break_t[p];
  } else {
    if (stick & BB_LEFT) x -= STEER_SPD;
    if (stick & BB_RIGHT) x += STEER_SPD;
  }
  px[p] = within(x, 100);
}

/* The speed goes a step towards `want`. */
static void throttle(int want, unsigned char step) {
  if (bb_abs(airspeed - want) <= step)
    airspeed = want;
  else
    airspeed += airspeed < want ? step : -step;
}

static void update_wingman(void) {
  taps(1, bb_joy2_now & ~bb_joy2_was);
  if (w_hurt_t) --w_hurt_t;
  if (due(&w_respawn_t)) refit_wingman();
  if (!wingman_flies()) return;
  if (!break_t[1]) {
    if (bb_btn2(BB_UP)) py[1] -= 30;
    if (bb_btn2(BB_DOWN)) py[1] += 30;
    py[1] = within(py[1], 400);
  }
  steer(1, bb_joy2_now);
  if (!wingman_in_place()) {
    w_form_t = w_pay_t = 0;
    return;
  }
  if (w_form_t < 600) ++w_form_t;
  if (++w_pay_t < 100) return;
  w_pay_t = 0;
  score += 40;
  hud();
}

static void update_controls(void) {
  read_stick();
  taps(0, fresh);
  if (!respawn_t && !stalling) steer(0, joy);

  if (cough_dur) { /* the engine coughs: no throttle */
    --cough_dur;
    if (airspeed > 500) throttle(500, 25);
    stall_hold = stalling = 0;
  } else if (!respawn_t) {
    if (stalling) {
      if (++stall_t >= 70) lose_life();
    } else if (joy & BB_DOWN && !(joy & BB_UP)) {
      throttle(500, 18);
      if (++stall_hold >= 75) {
        stalling = 1;
        stall_t = 0;
      }
    } else {
      stall_hold = 0;
      if (joy & BB_UP)
        throttle(1500, 18);
      else
        throttle(1000, 15);
    }
  }

  if (fire_cd) --fire_cd;
  if (joy & BB_FIRE && !fire_cd && !respawn_t && !stalling) fire_volley();
  if (two_player) update_wingman();
}

static int x, y; /* where the round being moved is */

/* It hits something. */
static unsigned char round_hits(void) {
  static unsigned char j;
  for (j = 0; j < MAX_PLANES; ++j) {
    if (!pkind[j] || epflags[j] & F_BURNS || !NEAR(y, epy[j], 160) ||
        !NEAR(x, epx[j], 160))
      continue;
    hit_plane_by_shot(j);
    return 1;
  }
  for (j = 0; j < MAX_DROPS; ++j) {
    if (drkind[j] != DR_BOAT || !NEAR(y, dry[j], 160) || !NEAR(x, drx[j], 160))
      continue;
    drkind[j] = DR_NONE;
    destroyed(40 * level);
    return 1;
  }
  for (j = 0; j < MAX_ISLANDS; ++j) {
    if (!islon[j] || !NEAR(y, isly[j], 240) || !NEAR(x, islx[j], 240)) continue;
    if (--islhp[j] == 0) {
      islon[j] = 0;
      destroyed(ISL_PTS[islsize[j]]);
    }
    return 1;
  }
  if (beam_on && NEAR(x, beam_mx, 160) && NEAR(y, beam_y8 >> 3, 160)) {
    hit_beam_motor();
    return 1;
  }
  if (!giant_on || giant_die_t || !NEAR(y, giant_y, 300) ||
      !NEAR(x, giant_x, 600))
    return 0;
  for (j = giant_turrets; j--;) { /* the turrets shield what is behind them */
    if (!t_hp[j] || !NEAR(x, turret_x(j), 40)) continue;
    hit_turret(j);
    return 1;
  }
  hit_giant_body();
  return 1;
}

static void update_pshots(void) {
  static unsigned char i;
  for (i = 0; i < MAX_PSHOTS; ++i) {
    if (!pson[i]) continue;
    psx[i] = x = psx[i] + psvx[i];
    psy[i] = y = psy[i] - 100;
    if (y < 0 || x < 0 || x > SKY || round_hits()) pson[i] = 0;
  }
}

static void update_eshots(void) {
  static unsigned char i;
  for (i = 0; i < MAX_ESHOTS; ++i) {
    if (!eson[i]) continue;
    esx[i] = x = esx[i] + esvx[i];
    esy[i] = y = esy[i] + esvy[i];
    if (y < 0 || y > SKY || x < 0 || x > SKY) {
      eson[i] = 0;
    } else if (!respawn_t && NEAR(y, py[0], 120) && NEAR(x, px[0], 120)) {
      eson[i] = 0;
      hit_player(0);
    } else if (NEAR(y, py[1], 120) && NEAR(x, px[1], 120) && wingman_flies()) {
      eson[i] = 0;
      hit_wingman(0);
    }
  }
}

/* A burning plane falls, and for the first part of it sets others on fire. */
static void fall(unsigned char i) {
  unsigned char j;
  epy[i] += epvy[i];
  if (epburn[i] < BURN_CHAIN) {
    for (j = 0; j < MAX_PLANES; ++j) {
      if (pkind[j] && !(epflags[j] & F_BURNS) && NEAR(epx[i], epx[j], 200) &&
          NEAR(epy[i], epy[j], 200))
        kill_plane(j, epchain[i]);
    }
  }
  if (++epburn[i] >= BURN_DUR) pkind[i] = PK_NONE;
}

/* A plane fires bursts while the player is in front of it. */
static void fire_plane(unsigned char i) {
  if (epfire_t[i] && --epfire_t[i]) return;
  if (epburst[i]) {
    spawn_enemy_shot(epx[i], epy[i], 0, 55);
    epfire_t[i] = --epburst[i] ? 2 : 45;
  } else if (((px[0] - epx[i]) >> 4) * epvx[i] +
               ((py[0] - epy[i]) >> 4) * epvy[i] >
             0) {
    epburst[i] = 5 + level;
  } else {
    epfire_t[i] = 30;
  }
}

static void update_planes(void) {
  unsigned char i, fid;
  for (i = 0; i < MAX_PLANES; ++i) {
    if (!pkind[i]) continue;
    if (epflags[i] & F_BURNS) {
      fall(i);
      continue;
    }
    epx[i] += epvx[i];
    epy[i] += epvy[i];
    if (epflags[i] & F_DUEL) {
      if (epx[i] < 300 || epx[i] > SKY - 300) epvx[i] = -epvx[i];
    } else if (epy[i] < -200 || epy[i] > SKY + 200 || epx[i] < -200 ||
               epx[i] > SKY + 200) {
      fid = epform[i];
      if (fid && form_alive[fid]) {
        form_orig[fid] = 0; /* one got away: no bonus */
        --form_alive[fid];
      }
      pkind[i] = PK_NONE;
      continue;
    }
    fire_plane(i);
    if (!respawn_t && NEAR(epy[i], py[0], 150) && NEAR(epx[i], px[0], 150)) {
      pkind[i] = PK_NONE;
      hit_player(0);
    }
  }
}

/* A laser is idle for 3 s, charges for 1.3 s and burns for 0.8 s. */
static void update_laser(unsigned char i) {
  static const unsigned char lasts[3] = {150, 65, 40};
  if (t_lstate[i] == 2 && !respawn_t && py[0] > giant_y &&
      NEAR(px[0], turret_x(i), 100))
    hit_player(1);
  if (t_ltimer[i] && --t_ltimer[i]) return;
  t_lstate[i] = (t_lstate[i] + 1) % 3;
  t_ltimer[i] = lasts[t_lstate[i]];
}

/* The giant fires in each of its ways in turn. */
static void fire_giant(void) {
  static unsigned char mode = BM_FAN;
  unsigned char i, shots = BOSS_BURST[level - 1];
  signed char spread = 1 - shots;
  int x = giant_x, vx;
  do {
    mode = mode == BM_CURTAIN ? BM_FAN : mode << 1;
  } while (!(BOSS_MODES[level - 1] & mode));
  for (i = 0; i < shots; ++i, spread += 2) {
    vx = 0;
    if (mode == BM_FAN) vx = spread * 10;
    if (mode == BM_AIM) vx = (px[0] - x) / 50 + spread;
    if (mode == BM_SWEEP) vx = (giant_bursts_done - 2) * 20 + spread;
    if (mode == BM_CURTAIN) x = SKY / 2 + spread * 400;
    spawn_enemy_shot(x, giant_y + 200, vx, 55);
  }
}

static void update_giant(void) {
  unsigned char i;
  if (!giant_on) return;
  if (giant_die_t) {
    if (--giant_die_t == 0) start_level(level + 1);
    return;
  }
  if (giant_enter_t) {
    --giant_enter_t;
    if (giant_y < 900) giant_y += 4;
    return;
  }
  giant_x += giant_vx;
  if (giant_x < 800 || giant_x > SKY - 800) giant_vx = -giant_vx;
  for (i = 0; i < giant_turrets; ++i)
    if (t_hp[i] && t_kind[i] == TK_LASER) update_laser(i);

  if (giant_fire_t) {
    --giant_fire_t;
    return;
  }
  fire_giant();
  giant_fire_t = giant_burst_interval();
  if (++giant_bursts_done == 5) {
    giant_bursts_done = 0;
    giant_fire_t = 130; /* it reloads */
  }
}

static void update_world(void) {
  unsigned char i, kind;
  int y;

  if (due(&cough_t)) {
    cough_dur = 125;
    cough_t = next_cough_wait();
  }
  if (due(&land_t)) {
    over_land = 1;
    coast_guns = 16;
    memset(coast_hp, 4, sizeof coast_hp);
  }
  if (due(&behind_ace_t))
    spawn_plane(PK_ACE, SKY / 2, SKY - 100, 0, -24, 1, 0, F_BEHIND);

  if (!duel_on && !giant_on && level_kills >= LVL_QUOTA[level - 1]) {
    duel_on = 1;
    duel_t = 1250;
    spawn_plane(PK_ACE, SKY / 2, 500, 16, 0, 8 + 8 * guns, 0, F_DUEL);
  }
  if (duel_on && due(&duel_t)) {
    for (i = 0; i < MAX_PLANES; ++i)
      if (epflags[i] & F_DUEL) pkind[i] = PK_NONE;
    spawn_giant();
  }

  if (!duel_on && (!giant_on || level >= 5) && due(&attack_t)) {
    spawn_attack();
    attack_t = next_attack_wait();
  }
  if (due(&crate_t)) {
    bring_drop(DR_CRATE);
    crate_t = next_crate_wait();
  }
  if (!over_land) {
    if (due(&boat_t)) {
      bring_drop(DR_BOAT);
      boat_t = next_boat_wait();
    }
    if (due(&island_t)) {
      spawn_island(bb_rnd() % 3, 600 + bb_rnd16() % 2800, 100);
      island_t = next_island_wait();
    }
    if (due(&raft_t)) {
      bring_drop(DR_RAFT);
      raft_t = next_raft_wait();
    }
  }
  if (due(&beam_t)) {
    spawn_beam();
    beam_t = next_beam_wait();
  }

  for (i = 0; i < MAX_DROPS; ++i) {
    kind = drkind[i];
    if (!kind) continue;
    dry[i] += 18;
    if (dry[i] > SKY + 100) {
      drkind[i] = DR_NONE;
    } else if (kind != DR_BOAT && !respawn_t && NEAR(dry[i], py[0], 200) &&
               NEAR(drx[i], px[0], 200)) {
      drkind[i] = DR_NONE;
      collect_pickup(kind);
    }
  }
  for (i = 0; i < MAX_ISLANDS; ++i) {
    if (!islon[i]) continue;
    if (isly[i] > SKY + 200) {
      islon[i] = 0;
    } else if (due(&islfire[i])) {
      try_fire_flak(islx[i], isly[i]);
      islfire[i] = 90;
    }
  }
  for (i = 0; i < MAX_FLAK; ++i) {
    if (!flakon[i] || --flakt[i]) continue;
    flakon[i] = 0;
    if (NEAR(px[0], flakx[i], 250) && NEAR(py[0], flaky[i], 250)) hit_player(0);
  }
  if (!beam_on) return;
  if (beam_delay) {
    --beam_delay;
    return;
  }
  beam_y8 += 21; /* a sixth of the sky in 5 s */
  if (beam_y8 >= 32000) beam_on = 0;
  y = beam_y8 >> 3;
  if (NEAR(py[0], y, 100)) hit_player(0);
}

/* A sprite at a place in the sky. */
static void put(unsigned char slot, unsigned char image, int x, int y) {
  bb_spr(slot, image, sky_to_sx(x), sky_to_sy(y));
}

/* What flies too small for a sprite of its own each frame, both sides' shots and bursting flak, takes turns on the
 * sprites that are left: their own, and from slot on. */
static void show_shots(unsigned char slot, unsigned char last) {
  static unsigned char next, i, left, at;
  at = SLOT_SHOT;
  i = next;
  for (left = sizeof live; left && at < last; --left) {
    if (i == 0) i = sizeof live;
    if (!live[--i]) continue;
    if (i < MAX_PSHOTS) {
      put(at, SPR_SHOT, psx[i] + 128, psy[i]);
    } else if (i < MAX_PSHOTS + MAX_ESHOTS) {
      put(at, SPR_SHOT, esx[i - MAX_PSHOTS] + 128, esy[i - MAX_PSHOTS] + 170);
      bb_spr_color(at, BB_RED);
    } else {
      if (flakt[i - MAX_PSHOTS - MAX_ESHOTS] > 12) continue;
      put(at, SPR_SMOKE, flakx[i - MAX_PSHOTS - MAX_ESHOTS],
          flaky[i - MAX_PSHOTS - MAX_ESHOTS]);
    }
    at = at == SLOT_SHOT ? slot : at + 1;
  }
  next = i;
  if (at == SLOT_SHOT) {
    bb_spr_hide(at);
    at = slot;
  }
  while (at < last) bb_spr_hide(at++);
}

static unsigned char shots_next;

/* The ships move each frame; the rest and the shots take a frame each. */
static void render_sprites(void) {
  static unsigned char i, slot, last;
  static int x, y;
  if (!respawn_t && (!hurt_t || bb_frames & 2))
    put(SLOT_P1, SPR_P38, px[0], py[0]);
  else
    bb_spr_hide(SLOT_P1);
  if (wingman_flies() && (!w_hurt_t || bb_frames & 2))
    put(SLOT_P2, SPR_WINGMAN, px[1], py[1]);
  else
    bb_spr_hide(SLOT_P2);
  if (shots_next ^= 1) {
    show_shots(slot, last);
    return;
  }

  slot = SLOT_FOE;
  last = 8;
  if (giant_on) {
    last = SLOT_GIANT;
    x = sky_to_sx(giant_x) - 36;
    y = sky_to_sy(giant_y) - 16;
    bb_spr(SLOT_GIANT, SPR_GIANT_LEFT, x, y);
    bb_spr(SLOT_GIANT + 1, SPR_GIANT_RIGHT, x + 48, y);
  }
  for (i = 0; i < MAX_DROPS; ++i) {
    if (!drkind[i]) continue;
    put(slot, SPR_CRATE, drx[i], dry[i]);
    if (drkind[i] == DR_GUN)
      bb_spr_color(slot, BB_CYAN);
    else if (drkind[i] == DR_CRATE)
      bb_spr_color(slot, BB_LIGHTGREEN);
    ++slot;
    break;
  }
  for (i = 0; i < MAX_PLANES && slot < last; ++i) {
    if (!pkind[i]) continue;
    put(slot, SPR_FOE, epx[i], epy[i]);
    bb_spr_color(slot, epflags[i] & F_BURNS    ? i & 1 ? BB_YELLOW : BB_RED
                       : pkind[i] == PK_ACE    ? BB_YELLOW
                       : pkind[i] == PK_RAIDER ? BB_ORANGE
                                               : BB_GREEN);
    ++slot;
  }
}

/* ---- title & main loop ---- */

static void title(void) {
  state = ST_TITLE;
  bb_splits_clear();
  bb_colors(BB_BLACK, BB_BLUE, BB_BLACK, BB_LIGHTBLUE);
  bb_spr_all_hide();
  size_giant(0);
  bb_room(ROOM_TITLE);
  bb_music(SONG_RAID);
  if (best) {
    bb_text(14, 1, "BEST", BB_YELLOW);
    bb_num(19, 1, (unsigned int)(best / 10), 5, BB_WHITE);
  }
  for (;;) {
    bb_frame();
    if (bb_btnp(BB_UP) || bb_btnp(BB_DOWN)) {
      two_player ^= 1;
      bb_sfx(SFX_GUN);
    }
    bb_text(12, 11, two_player ? "  1P SOLO    " : "> 1P SOLO    ",
            two_player ? BB_CYAN : BB_YELLOW);
    bb_text(12, 13, two_player ? "> 2P WINGMAN " : "  2P WINGMAN ",
            two_player ? BB_YELLOW : BB_CYAN);
    bb_text(14, 17, (bb_frames & 32) ? "PRESS  FIRE" : "           ", BB_WHITE);
    bb_spr(SLOT_P1, SPR_P38, 236, 88);
    if (bb_btnp(BB_FIRE)) break;
  }
}

/* A game, or the rest of one that is continued. */
static void enlist(void) {
  score = 0;
  lives = 3;
  guns = 1;
  streak = 0;
  refit();
}

/* The sea moves a quarter a frame. */
static void move_sea(void) {
  unsigned char i;
  --scroll_t;
  if (scroll_t <= 4 && !top_made) make_top_row();
  if (scroll_t > 3) return;
  bb_scroll_down(scroll_t * 6 + 1, scroll_t == 3 ? 24 : scroll_t * 6 + 7);
  if (scroll_t == 3) draw_gauges();
  if (scroll_t) return;
  memcpy(BB_SCREEN + 40, top_tiles, 40);
  memcpy(BB_COLOR + 40, top_inks, 40);
  top_made = 0;
  for (i = 0; i < MAX_ISLANDS; ++i) isly[i] += 170; /* with the sea */
  scroll_t = airspeed >= 1200 ? 4 : airspeed <= 800 ? 7 : 5;
}

static void fly(void) {
  if (hurt_t == 47) sea(BB_BLACK);
  if (hurt_t) --hurt_t;
  if (due(&respawn_t)) {
    refit();
    hurt_t = 75;
    sea(BB_BLACK);
    hud();
  }
  move_sea();
  if (state == ST_TAKEOFF) {
    read_stick();
    takeoff_t += joy & BB_FIRE ? 5 : 2;
    if (takeoff_t >= 1100) {
      state = ST_PLAY;
      memset(epvy, 20, sizeof epvy); /* those that waited come */
    }
  } else {
    update_controls();
    update_pshots();
    update_eshots();
    update_planes();
    update_giant();
    update_world();
  }
  render_sprites();
}

static void offer_continue(void) {
  bb_text(14, 11, "CONTINUE?", BB_RED);
  bb_num(24, 11, (cont_t + 49) / 50, 1, BB_WHITE);
  if (bb_btn(BB_FIRE)) {
    enlist();
    hurt_t = 75;
    state = ST_PLAY;
    hud();
  } else if (due(&cont_t)) {
    state = ST_TITLE;
  }
}

int main(void) {
  bb_init();
  for (;;) {
    title();
    won = invuln_cheat = 0;
    enlist();
    if (two_player) {
      w_lives = 3;
      w_guns = 1;
      refit_wingman();
    }
    start_level(1);
    while (state != ST_TITLE) {
      bb_frame();
      if (state == ST_WON) {
        bb_text(14, 11, "MISSION  WON", BB_YELLOW);
        if (bb_btnp(BB_FIRE)) state = ST_TITLE;
      } else if (state == ST_CONTINUE) {
        offer_continue();
      } else {
        fly();
      }
      if (score > best) best = score;
    }
    bb_music(BB_STOP);
  }
}

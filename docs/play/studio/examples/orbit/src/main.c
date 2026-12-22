/* Orbit - fly the rim of a star tunnel firing inward (1P or 2P co-op).
 * Implements blip-spec/orbit.spec on C64 with breadbin runtime.
 *
 *   stick       fly to that place on the rim (8-way; hold at ship to orbit)
 *   fire        shoot inward (hold >1s when charged, or up+down, for cannon)
 *   2P co-op:   port 2 = Ship 1, port 1 = Ship 2 (press P2 fire to join)
 */

#include <string.h>
#include "bb.h"
#include "assets.h"

#define CX          160
#define CY          104
#define RIM_R       76

#define SLOT_P1     0
#define SLOT_P2     1
#define SLOT_SHOT   2
#define SLOT_FOE    3

#define MAX_SHOTS   4
#define MAX_CANNONS 2
#define MAX_FOES    32
#define MAX_BOLTS   8
#define MAX_HAZ     4
#define STARS       8

#define SHIP_SPD    668
#define CANNON_MAX  240
#define CANNON_MIN  80
#define GATE_HALF   4806u  /* ~0.88 hours in 0..65535 */
#define LANE_GAP    13200u /* >= 2.4 hours in 0..65535 */

enum {
  ST_TITLE,
  ST_PLAY,
  ST_WAVE_CLEAR,
  ST_STOP_INTRO,
  ST_BONUS,
  ST_FRIEND,
  ST_CONTINUE,
  ST_GAMEOVER,
  ST_HOME
};
enum { F_OFF, F_QUEUE, F_ENTER, F_SETTLED, F_GLOW, F_DIVE };
enum { H_OFF, H_ROCK, H_GATE };
enum { HS_WARN, HS_MOVE };
enum { PAT_S, PAT_L, PAT_E, PAT_D }; /* spiral, loop, eight, edge */

/* f_flags */
#define FF_BACK    1 /* flies its pattern the other way round */
#define FF_FIRED   2
#define FF_SHOOTER 4 /* the one of its swirl that shoots on the way in */

/* Stop tables (indexed 0..7 for stops 1..8) */
static const unsigned char stop_mirror[8] = {0, 0, 0, 1, 0, 0, 0, 1};
static const unsigned char stop_narrow[8] = {0, 0, 0, 0, 1, 0, 0, 0};
static const unsigned char stop_dust[8] = {0, 0, 0, 0, 0, 1, 0, 0};

/* Swirl spawn delays in frames (at 50 fps) */
static const unsigned int sw_first_f[8] = {97, 95, 94, 99, 93, 100, 91, 88};
static const unsigned int sw_gap12_f[8] = {145, 143, 141, 148,
                                           139, 150, 23,  22};
static const unsigned int sw_gap23_f[8] = {145, 143, 141, 148,
                                           139, 150, 250, 243};

/* Minimum rock/gate intervals in frames (max is min * 1.6); 0 if absent */
static const unsigned int rock_min_f[8] = {0, 158, 0, 263, 0, 225, 0, 263};
static const unsigned int gate_min_f[8] = {0, 0, 188, 0, 300, 0, 263, 225};

/* Friend call requirements & rewards per stop (0..7)
 * req_kind: 1=whole_swirls, 2=rock_hits<=, 3=gates_opened, 4=ships_lost==0, 5=full_cannons
 * rew_kind: 0=none, 1=shield, 2=double_shot, 3=full_cannon, 4=slower_wave */
static const unsigned char stop_req_kind[8] = {1, 2, 3, 4, 5, 1, 4, 3};
static const unsigned char stop_req_val[8] = {1, 5, 3, 0, 1, 3, 0, 3};
static const unsigned char stop_rew_kind[8] = {1, 2, 3, 4, 1, 2, 3, 0};

/* 8 stops x 3 waves x 4 swirls */
static const unsigned char swirl_map[8][3][4] = {
  {{PAT_S, PAT_L, PAT_S, PAT_E},
   {PAT_L, PAT_S, PAT_E, PAT_S},
   {PAT_S, PAT_E, PAT_S, PAT_L}},
  {{PAT_L, PAT_D, PAT_S, PAT_E},
   {PAT_D, PAT_S, PAT_E, PAT_L},
   {PAT_S, PAT_E, PAT_L, PAT_D}},
  {{PAT_S, PAT_E, PAT_D, PAT_L},
   {PAT_E, PAT_D, PAT_L, PAT_S},
   {PAT_D, PAT_L, PAT_S, PAT_E}},
  {{PAT_E, PAT_S, PAT_D, PAT_L},
   {PAT_S, PAT_D, PAT_L, PAT_E},
   {PAT_D, PAT_L, PAT_E, PAT_S}},
  {{PAT_S, PAT_L, PAT_E, PAT_S},
   {PAT_L, PAT_E, PAT_S, PAT_S},
   {PAT_E, PAT_S, PAT_S, PAT_L}},
  {{PAT_L, PAT_S, PAT_D, PAT_E},
   {PAT_S, PAT_D, PAT_E, PAT_L},
   {PAT_D, PAT_E, PAT_L, PAT_S}},
  {{PAT_S, PAT_E, PAT_L, PAT_D},
   {PAT_E, PAT_L, PAT_D, PAT_S},
   {PAT_L, PAT_D, PAT_S, PAT_E}},
  {{PAT_D, PAT_S, PAT_E, PAT_L},
   {PAT_S, PAT_E, PAT_L, PAT_D},
   {PAT_E, PAT_L, PAT_D, PAT_S}}};

/* Core game state */
static unsigned char gstate, in_bmp, two_player;
static unsigned char wave, lives, dbl_shot, shield;
static unsigned char swirl_streak, slow_wave, slow_active, used_continue;
static unsigned char cur_rim_r, rim_phase;
static unsigned long score, best, next_extra;
static unsigned int dead_t, invuln_t, state_t;

/* Per-stop call counters */
static unsigned char whole_swirls_got, rock_hits, gates_opened;
static unsigned char ships_lost_stop, full_cannons_fired;

/* Players */
static unsigned int p_ang[2];
static int p_vel[2];
static unsigned char p_last_dir[2], p_orbit[2], p_fire_cd[2], p_fire_hold[2];
static unsigned char p_cannon[2];

/* Shots */
static unsigned char sh_on[MAX_SHOTS];
static unsigned int sh_ang[MAX_SHOTS];
static int sh_r[MAX_SHOTS];

/* Cannon waves */
static unsigned char cn_on[MAX_CANNONS];
static unsigned int cn_ang[MAX_CANNONS], cn_sweep[MAX_CANNONS];
static int cn_r[MAX_CANNONS];

/* Foes */
static unsigned char f_st[MAX_FOES], f_swirl[MAX_FOES], f_pat[MAX_FOES],
  f_flags[MAX_FOES];
static unsigned char foe_cap; /* no foe from here on */
static unsigned int f_t[MAX_FOES], f_ang[MAX_FOES], f_home[MAX_FOES];
static int f_r[MAX_FOES];

/* Swirls */
static unsigned char sw_alive[4], sw_settled[4], sw_spawned;
static unsigned int sw_timer;

/* Bolts */
static unsigned char b_on[MAX_BOLTS];
static unsigned int b_ang[MAX_BOLTS];
static int b_r[MAX_BOLTS];

/* Rocks & Gates */
static unsigned char h_kind[MAX_HAZ], h_st[MAX_HAZ], h_posts[MAX_HAZ];
static unsigned int h_t[MAX_HAZ], h_ang[MAX_HAZ];
static int h_r[MAX_HAZ];
static unsigned int rock_t, gate_t;

/* Buoys */
static unsigned char by_on[3], by_phase, by_fired;
static unsigned int by_ang[3], by_timer;
static int by_r[3];

/* Dive & Retreat timers */
static unsigned int dive_t, retreat_t;

/* Bonus flight */
static unsigned char bn_flight, bn_cleared, bn_kills;
static unsigned int bn_t;

/* Stars & HUD dirty flag */
static unsigned char st_ang[STARS], st_rad[STARS], hud_dirty;
static int st_x[STARS], st_y[STARS];
static unsigned long hud_last_score;
static unsigned char hud_last_lives, hud_last_run, hud_last_can, hud_last_wave;

/* Two explosions: how long yet, and where on the screen */
#define BOOMS     2
#define BOOM_LONG 18
static unsigned char boom_t[BOOMS], boom_next;
static int boom_x[BOOMS], boom_y[BOOMS];

/* Tracked BB_FLIP line for cannon flash */
static unsigned char fl_on;
static int fl_x0, fl_y0;

/* ---- math helpers ---- */

static unsigned int ang_dist(unsigned int a, unsigned int b) {
  a -= b;
  return a > 32768u ? -a : a;
}

static unsigned char stop_idx(unsigned char w) {
  return (w - 1) / 3;
}

static unsigned int wave_pace(unsigned char w) {
  unsigned int p = 920 + ((w - 1) * 420 + 11) / 23;
  return slow_active ? (p * 3 + 2) / 4 : p;
}

static unsigned int wave_dive_frames(unsigned char w) {
  return 125 - ((w - 1) * 55 + 11) / 23;
}

static unsigned char wave_max_divers(unsigned char w) {
  return 1 + w / 12;
}

static unsigned char wave_max_bolts(unsigned char w) {
  return 2 + w * 5 / 24;
}

/* This wave's speeds, worked out once (32-bit divisions are slow). */
static unsigned int dive_spd, entry_dur, bolt_spd;
static unsigned char cached_wave, cached_slow;

static void refresh_wave_cache(void) {
  unsigned long p;
  if (wave == cached_wave && slow_active == cached_slow) return;
  p = wave_pace(wave);
  cached_wave = wave;
  cached_slow = slow_active;
  dive_spd = (unsigned int)((72 * p + 5000) / 10000);
  entry_dur = (unsigned int)(215000UL / p);
  bolt_spd = (unsigned int)((105 * p + 5000) / 10000);
}

static unsigned char current_run(void) {
  return swirl_streak < 1 ? 1 : swirl_streak > 4 ? 4 : swirl_streak;
}

static unsigned char rad_px(int r) {
  if (r <= 0) return 0;
  if (r > 1080) r = 1080;
  return ((unsigned int)r >> 2) * cur_rim_r >> 8;
}

static int rx_of(unsigned char a, unsigned char r) {
  return CX + bb_cosr(a, r);
}

static int ry_of(unsigned char a, unsigned char r) {
  return CY + bb_sinr(a, r);
}

static void add_score(unsigned int pts) {
  score += pts;
  while (score >= next_extra) {
    ++lives;
    next_extra += 50000UL;
  }
  hud_dirty = 1;
}

/* Something is shot to pieces. */
static void blast(unsigned int pts) {
  add_score(pts);
  bb_sfx(SFX_BOOM);
}

/* ---- hud & bitmap ---- */

static const unsigned char coin_bmp[8] = {0x00, 0x38, 0x7c, 0x74,
                                          0x74, 0x7c, 0x38, 0x00};
static const unsigned char heart_bmp[8] = {0x00, 0x6c, 0xfe, 0xfe,
                                           0x7c, 0x38, 0x10, 0x00};
static void draw_hud(void) {
  static const unsigned char bar[5][8] = {{0, 0, 0, 0, 0x55, 0, 0, 0},
                                          {0, 0xc0, 0xc0, 0xc0, 0xc0, 0, 0, 0},
                                          {0, 0xf0, 0xf0, 0xf0, 0xf0, 0, 0, 0},
                                          {0, 0xfc, 0xfc, 0xfc, 0xfc, 0, 0, 0},
                                          {0, 0xff, 0xff, 0xff, 0xff, 0, 0, 0}};
  unsigned char i, r = current_run(), c = p_cannon[0] / 10;
  hud_dirty = 0;
  bb_pen(BB_COPY);
  if (score != hud_last_score) {
    hud_last_score = score;
    bb_bscore(3, 0, score, 6);
  }
  if (r != hud_last_run) {
    hud_last_run = r;
    bb_btext(10, 0, r > 1 ? "X" : "  ");
    if (r > 1) bb_bnum(11, 0, r, 1);
  }
  if (lives != hud_last_lives) {
    hud_last_lives = lives;
    for (i = 0; i < 3; ++i) {
      if (i < lives)
        bb_blit(280 + i * 8, 0, heart_bmp, 1, 8);
      else
        bb_btext(35 + i, 0, " ");
    }
  }
  if (wave != hud_last_wave) {
    hud_last_wave = wave;
    i = wave < 25 ? 104 - wave * 4 : 0;
    bb_btext(36, 1, "   ");
    bb_bnum(i > 99 ? 36 : 37, 1, i, i > 99 ? 3 : i > 9 ? 2 : 1);
  }
  if (c != hud_last_can) { /* the charge: 6 cells of 4 steps */
    hud_last_can = c;
    for (i = 1; i < 7; ++i) {
      r = c > 4 ? 4 : c;
      bb_blit((int)i * 8, 184, bar[r], 1, 8);
      c -= r;
    }
  }
  bb_pen(BB_FLIP);
}

/* The tunnel, line by line: eight beams of plum from the middle, a glow about it, and black between. A beam's edge is
 * a line through the middle, so on the line dy from there it is at dy times the edge's slope. */
static unsigned char row[40];

/* Dot the pixels x0 to x1 of the line, left and right of the middle. */
static void dot(unsigned int x0, unsigned int x1, unsigned char dots) {
  unsigned char a, b, i;
  if (x0 > 159) return;
  if (x1 > 159) x1 = 159;
  a = (unsigned char)x0 >> 3;
  b = (unsigned char)x1 >> 3;
  for (i = a; i <= b; ++i) {
    unsigned char m = dots;
    if (i == a) m &= 0xff >> ((unsigned char)x0 & 7);
    if (i == b) m &= 0xff << (7 - ((unsigned char)x1 & 7));
    row[20 + i] |= m;
    m = (unsigned char)(m << 4) | (m >> 4); /* mirrored; the dots are even */
    m = (unsigned char)((m & 0x33) << 2) | ((m >> 2) & 0x33);
    row[19 - i] |= (unsigned char)((m & 0x55) << 1) | ((m >> 1) & 0x55);
  }
}

static void draw_tunnel(void) {
  unsigned char dy, dots;
  for (dy = 0; dy < 96; dy += 2) { /* above the middle it is as below */
    memset(row, 0, 40);
    dots = dy & 2 ? 0x88 : 0x22;
    dot(0, dy * 51u >> 8, dots);
    dot(dy * 171u >> 8, dy * 383u >> 8, dots);
    if (dy < 32) dot(dy * 1287u >> 8, 159, dots);
    if (dy < 26) dot(0, bb_isqrt(676u - (unsigned int)dy * dy), 0xaa);
    /* but for the way home, top right, and the cannon, bottom left */
    bb_blit(0, CY - dy, row, 20, 1);
    bb_blit(160, CY - dy, row + 20, dy > 80 ? 11 : 20, 1);
    dots = dy > 71 ? 9 : 0;
    bb_blit((int)dots << 3, CY + dy, row + dots, 20 - dots, 1);
    bb_blit(160, CY + dy, row + 20, 20, 1);
  }
}

static void init_tunnel(void) {
  static const unsigned char tick_ink[3] = {BB_CYAN, BB_ORANGE, BB_PINK};
  unsigned char i, a;
  int x, y;
  in_bmp = 1;
  fl_on = 0;
  bb_bitmap(BB_PURPLE, BB_BLACK);
  bb_split(0, 0, BB_BLACK, BB_BLACK);
  bb_split(1, 1, BB_BLACK, BB_BLACK);
  bb_splits_on(2);
  bb_ink(0, 0, 14, 1, BB_YELLOW, BB_BLACK);
  bb_ink(3, 0, 6, 1, BB_WHITE, BB_BLACK);
  bb_ink(14, 0, 16, 1, BB_LIGHTGREY, BB_BLACK);
  bb_ink(30, 0, 10, 1, BB_RED, BB_BLACK);
  if (stop_dust[stop_idx(wave)]) bb_ink(14, 8, 12, 11, BB_DARKGREY, BB_BLACK);
  bb_ink(17, 10, 6, 6, BB_RED, BB_BLACK);
  bb_ink(31, 1, 9, 1, BB_YELLOW, BB_BLACK);
  bb_ink(31, 2, 9, 1, BB_LIGHTGREY, BB_BLACK);
  bb_ink(1, 22, 7, 1, BB_LIGHTGREY, BB_BLACK);
  bb_ink(1, 23, 7, 1, BB_CYAN, BB_BLACK);
  bb_pen(BB_DRAW);
  draw_tunnel();
  bb_circle(CX, CY, 34);
  for (i = 0; i < 64; ++i) {
    bb_plot(rx_of((unsigned char)(i << 2), RIM_R + 8),
            ry_of((unsigned char)(i << 2), RIM_R + 8));
  }
  /* Bright dashes rush by outside the rim */
  for (i = 0; i < 24; ++i) {
    a = i * 11;
    x = rx_of(a, 100 + (i & 3) * 9);
    y = ry_of(a, 100 + (i & 3) * 9);
    if (y < 26 || y > 172 || x < 4 || x > 315) continue;
    bb_line(x, y, x + (bb_cos(a) >> 4), y + (bb_sin(a) >> 4));
    bb_ink(x >> 3, y >> 3, 1, 1, tick_ink[i % 3], BB_BLACK);
  }
  bb_pen(BB_FLIP);
  for (i = 0; i < STARS; ++i) {
    st_ang[i] = i * 25 + (bb_rnd() & 15);
    st_rad[i] = 8 + i * 7;
    st_x[i] = rx_of(st_ang[i], st_rad[i]);
    st_y[i] = ry_of(st_ang[i], st_rad[i]);
    bb_plot(st_x[i], st_y[i]);
  }
  bb_pen(BB_COPY);
  bb_blit(8, 0, coin_bmp, 1, 8);
  bb_btext(32, 2, "TO HOME");
  bb_btext(1, 22, "CANNON");
  hud_last_score = 0xffffffffUL;
  hud_last_lives = hud_last_run = hud_last_can = hud_last_wave = 0xff;
  draw_hud();
}

/* ---- entity helpers ---- */

static void clear_entities(void) {
  memset(sh_on, 0, sizeof sh_on);
  memset(cn_on, 0, sizeof cn_on);
  memset(f_st, F_OFF, sizeof f_st);
  foe_cap = 8;
  memset(b_on, 0, sizeof b_on);
  memset(h_kind, H_OFF, sizeof h_kind);
  memset(by_on, 0, sizeof by_on);
  memset(sw_alive, 0, sizeof sw_alive);
  memset(sw_settled, 0, sizeof sw_settled);
}

static unsigned char count_bolts(void) {
  unsigned char i, n = 0;
  for (i = 0; i < MAX_BOLTS; ++i)
    if (b_on[i]) ++n;
  return n;
}

static unsigned char count_buoys(void) {
  return by_on[0] + by_on[1] + by_on[2];
}

/* `mn` frames or up to 1.6 times that; 0 if none come. */
static unsigned int rand_interval(unsigned int mn) {
  return mn + (bb_rnd() * (mn * 3 / 5) >> 8);
}

static void reset_stop_counters(void) {
  whole_swirls_got = rock_hits = gates_opened = 0;
  ships_lost_stop = full_cannons_fired = 0;
}

static void start_wave(unsigned char w) {
  unsigned char s = stop_idx(w);
  wave = w;
  slow_active = slow_wave;
  slow_wave = 0;
  clear_entities();
  sw_spawned = by_phase = by_fired = rim_phase = 0;
  sw_timer = sw_first_f[s];
  dive_t = wave_dive_frames(w);
  retreat_t = 0;
  rock_t = rand_interval(rock_min_f[s]);
  gate_t = rand_interval(gate_min_f[s]);
  cur_rim_r = RIM_R;
  gstate = ST_PLAY;
  hud_dirty = 1;
  bb_music(s & 1);
}

static void spawn_bolt(unsigned int ang, int r) {
  unsigned char i;
  if (count_bolts() >= wave_max_bolts(wave)) return;
  for (i = 0; b_on[i]; ++i);
  b_on[i] = 1;
  b_ang[i] = ang;
  b_r[i] = r;
}

/* Somewhere on the rim that no rock or gate is near. */
static unsigned int pick_lane_ang(void) {
  unsigned char tries, i;
  unsigned int a;
  for (tries = 32; tries; --tries) {
    a = bb_rnd() << 8;
    for (i = 0; i < MAX_HAZ; ++i)
      if (h_kind[i] && ang_dist(a, h_ang[i]) < LANE_GAP) break;
    if (i == MAX_HAZ) break;
  }
  return a;
}

static unsigned char spawn_hazard(unsigned char kind, unsigned int ang,
                                  unsigned char warn) {
  unsigned char i;
  for (i = 0; i < MAX_HAZ; ++i) {
    if (h_kind[i]) continue;
    h_kind[i] = kind;
    h_st[i] = warn ? HS_WARN : HS_MOVE;
    h_posts[i] = 3;
    h_t[i] = 50;
    h_ang[i] = ang;
    h_r[i] = 0;
    break;
  }
  return i;
}

static void spawn_swirl_at(unsigned char sw_id, unsigned char pat,
                           unsigned char mirrored) {
  unsigned char i, k = 0;
  unsigned int base = bb_rnd() << 8;
  sw_alive[sw_id] = 8;
  sw_settled[sw_id] = 0;
  for (i = 0; i < MAX_FOES && k < 8; ++i) {
    if (f_st[i]) continue;
    f_st[i] = k ? F_QUEUE : F_ENTER;
    f_swirl[i] = sw_id;
    f_pat[i] = pat;
    f_flags[i] = mirrored && k & 1 ? FF_BACK : 0;
    if (k == 3) f_flags[i] |= FF_SHOOTER;
    f_t[i] = k * 6;
    f_home[i] = base + k * 8192u;
    f_ang[i] = pat == PAT_D ? p_ang[0] + 32768u : base;
    f_r[i] = pat == PAT_D ? 1024 : 40;
    if (i >= foe_cap) foe_cap = i + 1;
    ++k;
  }
}

static void spawn_next_swirl(void) {
  unsigned char s = stop_idx(wave);
  spawn_swirl_at(sw_spawned, swirl_map[s][(wave - 1) % 3][sw_spawned],
                 stop_mirror[s]);
  sw_timer = ++sw_spawned == 2 ? sw_gap23_f[s] : sw_gap12_f[s];
}

static void spawn_buoys(void) {
  unsigned char i;
  for (i = 0; i < 3; ++i) {
    by_on[i] = 1;
    by_ang[i] = p_ang[0] + (i - 1) * 6000;
    by_r[i] = 420;
  }
  by_phase = 2;
  by_timer = 360;
  by_fired = 0;
}

/* ---- player hurt & death ---- */

static void hurt_player(void) {
  if (dead_t || invuln_t || gstate != ST_PLAY) return;
  bb_sfx(SFX_BOOM);
  hud_dirty = 1;
  if (shield) {
    shield = 0;
    invuln_t = 58; /* to get clear */
    return;
  }
  ++ships_lost_stop;
  swirl_streak = dbl_shot = p_cannon[0] = p_cannon[1] = 0;
  dead_t = 72;
  if (--lives) return;
  gstate = ST_CONTINUE;
  state_t = 450;
  dead_t = 40; /* until fire counts */
  bb_btext(12, 11, "  CONTINUE?   ");
}

/* Hurt if this comes to the rim where the ship is. */
static void at_rim(unsigned int ang, unsigned int wide) {
  if (ang_dist(ang, p_ang[0]) <= wide) hurt_player();
}

/* ---- kill foe / buoy / gate / rock ---- */

static void boom(unsigned int ang, int r) {
  unsigned char rr = rad_px(r), a = ang >> 8;
  boom_next ^= 1;
  boom_t[boom_next] = BOOM_LONG;
  boom_x[boom_next] = rx_of(a, rr);
  boom_y[boom_next] = ry_of(a, rr);
}

static void charge(unsigned char p) {
  if (p_cannon[p] < CANNON_MAX) p_cannon[p] += 10;
}

static void kill_foe(unsigned char i) {
  unsigned char sw = f_swirl[i];
  boom(f_ang[i], f_r[i]);
  f_st[i] = F_OFF;
  if (gstate == ST_BONUS) {
    blast(100);
    if (++bn_kills < 8) return;
    add_score(++bn_cleared == 4 ? 6000 : 1000);
    return;
  }
  blast((f_r[i] < 342 ? 150 : f_r[i] < 683 ? 100 : 50) * current_run());
  charge(0);
  if (two_player) charge(1);

  if (!sw_alive[sw] || --sw_alive[sw] || sw_settled[sw]) return;
  ++swirl_streak; /* the whole swirl before it settled */
  ++whole_swirls_got;
  add_score(current_run() * 500);
}

static void kill_buoy(unsigned char i) {
  by_on[i] = 0;
  blast(count_buoys() ? 200 : 1000);
  if (i == 1) dbl_shot = 1;
}

/* A gate with a post gone is open (4). */
static void hit_gate_post(unsigned char i, unsigned char post) {
  h_posts[i] &= ~post;
  if (!(h_posts[i] & 4)) ++gates_opened;
  h_posts[i] |= 4;
  if (h_posts[i] == 4) h_kind[i] = H_OFF;
  blast(200);
}

/* ---- ship controls & firing ---- */

static void update_ship(unsigned char p, unsigned char j) {
  /* the way for each up, down, left and right: 0 is 3 o'clock, 2 is 6 */
  static const unsigned char ways[16] = {0, 6, 2, 0, 4, 5, 3, 4,
                                         0, 7, 1, 0, 0, 6, 2, 0};
  unsigned int target, dist;
  signed char dir;
  int v = p_vel[p];

  j &= BB_UP | BB_DOWN | BB_LEFT | BB_RIGHT;
  if ((j & (BB_UP | BB_DOWN)) == (BB_UP | BB_DOWN)) j &= ~(BB_UP | BB_DOWN);
  if (j && (j & (BB_LEFT | BB_RIGHT)) != (BB_LEFT | BB_RIGHT)) {
    target = ways[j] * 8192u;
    dist = ang_dist(target, p_ang[p]);
    if (j != p_last_dir[p]) p_orbit[p] = dist < 2048; /* there: go round */
    dir = 1;
    if (!p_orbit[p]) {
      if (dist <= SHIP_SPD) {
        p_ang[p] = target;
        v = dir = 0;
      } else if ((unsigned int)(target - p_ang[p]) > 32768u) {
        dir = -1;
      }
    }
    v += dir * 135;
    if (v > SHIP_SPD) v = SHIP_SPD;
    if (v < -SHIP_SPD) v = -SHIP_SPD;
  } else {
    p_orbit[p] = 0;
    v = v > 170 ? v - 170 : v < -170 ? v + 170 : 0;
  }
  p_vel[p] = v;
  p_ang[p] += v;
  p_last_dir[p] = j;
}

static void fire_shot(unsigned char p) {
  unsigned char i;
  for (i = 0; i < MAX_SHOTS; ++i) {
    if (sh_on[i]) continue;
    sh_on[i] = 1 + dbl_shot;
    sh_ang[i] = p_ang[p];
    sh_r[i] = 1024;
    p_fire_cd[p] = 6;
    bb_sfx(SFX_PEW);
    return;
  }
}

/* Up and down at once fires the cannon, and so does fire held for a second. */
static unsigned char wants_cannon(unsigned char p, unsigned char j) {
  return p_cannon[p] >= CANNON_MIN &&
         (p_fire_hold[p] == 50 || (j & (BB_UP | BB_DOWN)) == (BB_UP | BB_DOWN));
}

/* One wave for those that fire: two at once make a wider one. */
static void fire_cannon(unsigned char p0, unsigned char p1) {
  unsigned char p, c, full = 0, from = !p0;
  unsigned int sweep = 0;
  for (p = 0; p < 2; ++p) {
    if (!(p ? p1 : p0)) continue;
    c = p_cannon[p];
    if (c == CANNON_MAX) full = 1;
    sweep += 2048 + c * 22 + c * 3 / 4;
    p_cannon[p] = 0;
  }
  if (!sweep) return;
  full_cannons_fired += full;
  cn_on[from] = 1;
  cn_ang[from] = p_ang[from];
  cn_sweep[from] = sweep;
  cn_r[from] = 1024;
  bb_sfx(SFX_CANNON);
  hud_dirty = 1;
}

static void fly_ship(unsigned char p, unsigned char j) {
  update_ship(p, j);
  if (p_fire_cd[p]) --p_fire_cd[p];
  if (!(j & BB_FIRE)) {
    p_fire_hold[p] = 0;
    return;
  }
  if (!p_fire_cd[p]) fire_shot(p);
  if (p_fire_hold[p] < 255) ++p_fire_hold[p];
}

/* ---- bonus flight & friend calls ---- */

static void spawn_bonus_flight(void) {
  unsigned char i;
  unsigned int ang = bb_rnd() << 8;
  bn_kills = 0;
  bn_t = 120;
  for (i = 0; i < 8; ++i, ang += 4096) {
    f_st[i] = F_ENTER;
    f_ang[i] = ang;
    f_r[i] = 520;
  }
}

static void start_bonus(void) {
  clear_entities();
  gstate = ST_BONUS;
  bn_flight = bn_cleared = 0;
  spawn_bonus_flight();
  bb_btext(13, 2, "BONUS FLIGHT");
}

/* Did this stop go as the friend asks? */
static unsigned char pleased(unsigned char s) {
  unsigned char v = stop_req_val[s];
  switch (stop_req_kind[s]) {
  case 1:
    return whole_swirls_got >= v;
  case 2:
    return rock_hits <= v;
  case 3:
    return gates_opened >= v;
  case 4:
    return ships_lost_stop <= v;
  default:
    return full_cannons_fired >= v;
  }
}

static void finish_bonus_and_friend(void) {
  unsigned char s = stop_idx(wave), ok = pleased(s), gift = stop_rew_kind[s];
  clear_entities();
  if (ok) {
    add_score(2000);
    if (gift == 1) shield = 1;
    if (gift == 2) dbl_shot = 1;
    if (gift == 3) p_cannon[0] = CANNON_MAX;
    if (gift == 4) slow_wave = 1;
  }
  gstate = ST_FRIEND;
  state_t = 200;
  bb_btext(13, 2, ok ? "FRIEND HELPS" : "  NEXT STOP ");
}

static void update_bonus(void) {
  unsigned char i, left = 0;
  for (i = 0; i < 8; ++i) {
    if (!f_st[i]) continue;
    ++left;
    f_ang[i] += 380;
  }
  if (left && --bn_t) return;
  if (++bn_flight == 4)
    finish_bonus_and_friend();
  else
    spawn_bonus_flight();
}

/* ---- per-frame simulation ---- */

/* Within d of each other. */
#define NEAR(a, b, d) ((unsigned int)((a) - (b) + (d)) <= 2 * (d))

static unsigned int a; /* the shot's or cannon wave's place */
static int r;

static unsigned char shot_hits(unsigned int wide) {
  static unsigned char j;
  for (j = 0; j < foe_cap; ++j) {
    if (f_st[j] < F_ENTER || !NEAR(r, f_r[j], 50) ||
        ang_dist(a, f_ang[j]) > wide)
      continue;
    kill_foe(j);
    return 1;
  }
  for (j = 0; j < 3; ++j) {
    if (!by_on[j] || !NEAR(r, by_r[j], 50) || ang_dist(a, by_ang[j]) > 2400)
      continue;
    kill_buoy(j);
    return 1;
  }
  for (j = 0; j < MAX_HAZ; ++j) {
    if (!h_kind[j] || h_st[j] != HS_MOVE || !NEAR(r, h_r[j], 55)) continue;
    if (h_kind[j] == H_ROCK) {
      if (ang_dist(a, h_ang[j]) > 2600) continue;
      ++rock_hits;
      bb_sfx(SFX_PEW);
      return 1;
    }
    if (h_posts[j] & 1 && ang_dist(a, h_ang[j] - GATE_HALF) <= 2400) {
      hit_gate_post(j, 1);
      return 1;
    }
    if (h_posts[j] & 2 && ang_dist(a, h_ang[j] + GATE_HALF) <= 2400) {
      hit_gate_post(j, 2);
      return 1;
    }
  }
  return 0;
}

static void update_shots_and_cannons(void) {
  unsigned char i, j;
  unsigned int half;
  for (i = 0; i < MAX_SHOTS; ++i) {
    if (!sh_on[i]) continue;
    sh_r[i] = r = sh_r[i] - 29;
    a = sh_ang[i];
    if (r <= 0 || shot_hits(sh_on[i] == 2 ? 3200 : 2200)) sh_on[i] = 0;
  }
  for (i = 0; i < MAX_CANNONS; ++i) {
    if (!cn_on[i]) continue;
    cn_r[i] = r = cn_r[i] - 22;
    a = cn_ang[i];
    half = cn_sweep[i] >> 1;
    for (j = 0; j < foe_cap; ++j)
      if (f_st[j] >= F_ENTER && f_r[j] >= r && ang_dist(a, f_ang[j]) <= half)
        kill_foe(j);
    for (j = 0; j < MAX_BOLTS; ++j)
      if (b_on[j] && b_r[j] >= r && ang_dist(a, b_ang[j]) <= half) b_on[j] = 0;
    for (j = 0; j < MAX_HAZ; ++j) {
      if (h_kind[j] != H_ROCK || h_st[j] != HS_MOVE || h_r[j] < r ||
          ang_dist(a, h_ang[j]) > half)
        continue;
      h_kind[j] = H_OFF;
      blast(300);
    }
    if (r <= 0) cn_on[i] = 0;
  }
}

/* A foe shoots at the ship, once. */
static void foe_shoots(unsigned char i) {
  if (f_flags[i] & FF_FIRED) return;
  f_flags[i] |= FF_FIRED;
  spawn_bolt(p_ang[0], 350);
}

/* On its way in, in its swirl's pattern. */
static void enter(unsigned char i) {
  static unsigned int t;
  static int turn, depth;
  t = ++f_t[i];
  depth = f_r[i];
  switch (f_pat[i]) {
  case PAT_S:
    turn = 420;
    depth = 180 + 3 * (t < 110 ? t : t < entry_dur ? entry_dur - t : 0);
    break;
  case PAT_L:
    turn = 520;
    depth = t > 160 ? 200 : 520 - t * 2;
    break;
  case PAT_E:
    turn = t & 64 ? 480 : -480;
    depth = 360 + bb_sin((unsigned char)(t << 1)) * 2;
    break;
  default: /* in from outside the rim */
    turn = 260;
    if (depth > 200) depth -= 4;
  }
  f_r[i] = depth < 120 ? 120 : depth > 900 ? 900 : depth;
  if (f_flags[i] & FF_BACK) turn = -turn;
  f_ang[i] += turn;
  if (wave > 1 && f_flags[i] & FF_SHOOTER && t >= 95) foe_shoots(i);
  if (t < entry_dur) return;
  f_st[i] = F_SETTLED;
  f_r[i] = 180;
  f_ang[i] = f_home[i];
  swirl_streak = 0;
  sw_settled[f_swirl[i]] = 1;
  hud_dirty = 1;
}

static void dive(unsigned char i) {
  int depth = f_r[i] += dive_spd;
  f_ang[i] += bb_sin((unsigned char)(depth >> 2)) * 3;
  if (depth >= 350) foe_shoots(i);
  if (depth >= 960 && depth <= 1060) at_rim(f_ang[i], 2400);
  if (depth < 1080) return;
  f_st[i] = F_SETTLED;
  f_r[i] = 180;
}

static void update_foes(void) {
  static unsigned char i, active, settled, entering, diving;
  unsigned int wait;
  refresh_wave_cache();
  active = settled = entering = diving = 0;
  for (i = 0; i < foe_cap; ++i) {
    if (!f_st[i]) continue;
    ++active;
    switch (f_st[i]) {
    case F_QUEUE:
      ++entering;
      if (!f_t[i] || !--f_t[i]) f_st[i] = F_ENTER;
      break;
    case F_ENTER:
      ++entering;
      enter(i);
      break;
    case F_SETTLED:
      ++settled;
      f_ang[i] += 180;
      break;
    case F_GLOW:
      ++diving;
      f_ang[i] += 180;
      if (--f_t[i]) break;
      f_st[i] = F_DIVE;
      f_flags[i] &= ~FF_FIRED;
      break;
    default:
      ++diving;
      dive(i);
    }
  }

  if (settled && diving < wave_max_divers(wave) && (!dive_t || !--dive_t)) {
    wait = wave_dive_frames(wave);
    dive_t = sw_spawned < 4 || entering ? wait * 3 / 2
             : active <= 5              ? wait / 2
                                        : wait;
    for (i = 0; f_st[i] != F_SETTLED && i < MAX_FOES - 1; ++i);
    f_st[i] = F_GLOW;
    f_t[i] = 50;
  }

  if (sw_spawned < 4) return;
  if (!active) {
    gstate = wave % 3 ? ST_WAVE_CLEAR : ST_STOP_INTRO;
    state_t = wave % 3 ? 45 : 160;
  } else if (!entering) {
    if (!by_phase) { /* the buoys come */
      by_phase = 1;
      by_timer = 50;
    }
    if (++retreat_t >= 1000) { /* and those still here leave, one by one */
      retreat_t -= 90;
      for (i = 0; !f_st[i]; ++i);
      f_st[i] = F_OFF;
    }
  }
}

static void update_hazard(unsigned char i) {
  if (h_st[i] == HS_WARN) {
    if (--h_t[i] == 0) h_st[i] = HS_MOVE;
    return;
  }
  h_r[i] += 10; /* at the rim in 2 s */
  if (h_r[i] < 980) return;
  if (h_kind[i] == H_ROCK)
    at_rim(h_ang[i], 2600);
  else if (!(h_posts[i] & 4))
    at_rim(h_ang[i], GATE_HALF);
  h_kind[i] = H_OFF;
}

static void update_bolts_hazards_buoys(void) {
  unsigned char i, s = stop_idx(wave);
  for (i = 0; i < MAX_BOLTS; ++i) {
    if (!b_on[i]) continue;
    b_r[i] += bolt_spd;
    if (b_r[i] < 980) continue;
    at_rim(b_ang[i], 2400);
    b_on[i] = 0;
  }

  if (rock_t && --rock_t == 0) {
    spawn_hazard(H_ROCK, pick_lane_ang(), 1);
    rock_t = rand_interval(rock_min_f[s]);
  }
  if (gate_t && --gate_t == 0) {
    spawn_hazard(H_GATE, pick_lane_ang(), 1);
    gate_t = rand_interval(gate_min_f[s]);
  }
  for (i = 0; i < MAX_HAZ; ++i)
    if (h_kind[i]) update_hazard(i);

  if (by_phase == 1) {
    if (--by_timer == 0) spawn_buoys();
  } else if (by_phase == 2) {
    for (i = 0; i < 3; ++i) by_ang[i] += 120;
    if (!by_fired && by_timer <= 285 && count_buoys()) {
      by_fired = 1;
      spawn_bolt(p_ang[0], 400);
    }
    if (--by_timer == 0) {
      memset(by_on, 0, sizeof by_on);
      by_phase = 3;
    }
  }
}

/* ---- rendering ---- */

/* What the five sprites from SLOT_FOE on show: explosions first, then all else in turn, going on each frame where the
 * last one stopped, so that a crowd flickers but nothing stays unseen. */
#define FIXED (3 + MAX_BOLTS + 2 * MAX_HAZ)

/* The picture of a foe, a rock and the like: small far in, larger to the rim. */
static unsigned char by_depth(unsigned char image, unsigned char r) {
  return r < 26 ? image : r < 50 ? image + 1 : image + 2;
}

static void ship_sprite(unsigned char slot, unsigned int ang) {
  unsigned char a = ang >> 8;
  bb_spr(slot, SPR_SHIP_0 + ((unsigned char)(a + 8) >> 4),
         rx_of(a, cur_rim_r) - 12, ry_of(a, cur_rim_r) - 10);
}

static void show_others(void) {
  static unsigned char next;
  unsigned char slot = SLOT_FOE, all = FIXED + foe_cap, n, i, r, image, color,
                a;
  unsigned int ang;
  int depth;
  for (i = 0; i < BOOMS; ++i) {
    if (!boom_t[i]) continue;
    --boom_t[i];
    n = boom_t[i];
    bb_spr(slot,
           n > 11  ? SPR_BOOM_1
           : n > 5 ? SPR_BOOM_2
                   : SPR_BOOM_3,
           boom_x[i] - 24, boom_y[i] - 21);
    bb_spr_size(slot, 1, 1);
    ++slot;
  }
  for (n = 0; n < all && slot < 8; ++n) {
    i = next;
    if (++next >= all) next = 0;
    if (i < 3) {
      if (!by_on[i]) continue;
      ang = by_ang[i];
      depth = by_r[i];
      image = SPR_FOE_FAR;
      color = i == 1 ? BB_YELLOW : BB_CYAN;
    } else if ((i -= 3) < MAX_BOLTS) {
      if (!b_on[i]) continue;
      ang = b_ang[i];
      depth = b_r[i];
      image = SPR_BOLT;
      color = BB_PINK;
    } else if ((i -= MAX_BOLTS) < 2 * MAX_HAZ) {
      a = i & 1; /* a gate has two posts, a rock is one */
      i >>= 1;
      if (h_kind[i] == H_OFF || (h_st[i] == HS_WARN && bb_frames & 4)) continue;
      ang = h_ang[i];
      depth = h_r[i];
      image = SPR_ROCK_FAR;
      color = BB_LIGHTGREY;
      if (h_kind[i] == H_GATE) {
        if (!(h_posts[i] & (a + 1))) continue;
        ang = a ? ang + GATE_HALF : ang - GATE_HALF;
        color = BB_CYAN;
      } else if (a)
        continue;
    } else {
      i -= 2 * MAX_HAZ;
      if (f_st[i] == F_OFF || f_st[i] == F_QUEUE) continue;
      if (f_r[i] < 240 && stop_dust[stop_idx(wave)]) continue;
      ang = f_ang[i];
      depth = f_r[i];
      image = SPR_FOE_FAR;
      color = f_st[i] == F_GLOW ? BB_WHITE : BB_ORANGE;
    }
    r = rad_px(depth);
    a = ang >> 8;
    bb_spr(slot, image == SPR_BOLT ? image : by_depth(image, r),
           rx_of(a, r) - 12, ry_of(a, r) - 10);
    bb_spr_size(slot, 0, 0);
    bb_spr_color(slot, color);
    ++slot;
  }
  for (; slot < 8; ++slot) bb_spr_hide(slot);
}

/* The cannon's flash, from the ship to the middle: drawn, or drawn again to
 * take it away. */
static void flip_flash(void) {
  bb_line(fl_x0, fl_y0, CX, CY);
  fl_on ^= 1;
}

static void render_play(void) {
  unsigned char i, k, at, deep;
  if (fl_on) flip_flash();

  i = bb_frames & 7; /* a star each frame rushes on */
  bb_plot(st_x[i], st_y[i]);
  st_rad[i] += 7;
  if (st_rad[i] >= cur_rim_r) {
    st_rad[i] = 6;
    st_ang[i] = bb_rnd();
  }
  st_x[i] = rx_of(st_ang[i], st_rad[i]);
  st_y[i] = ry_of(st_ang[i], st_rad[i]);
  bb_plot(st_x[i], st_y[i]);

  if (stop_narrow[stop_idx(wave)]) /* the rim draws in and out */
    cur_rim_r = RIM_R - 9 - (bb_sin(++rim_phase) >> 4);

  if (dead_t || (invuln_t && bb_frames & 2)) {
    bb_spr_hide(SLOT_P1);
  } else {
    ship_sprite(SLOT_P1, p_ang[0]);
    if (shield) bb_spr_color(SLOT_P1, BB_CYAN);
  }
  if (two_player && !dead_t) {
    ship_sprite(SLOT_P2, p_ang[1]);
    bb_spr_color(SLOT_P2, BB_YELLOW);
  } else {
    bb_spr_hide(SLOT_P2);
  }

  /* The shots take turns on their sprite */
  for (k = 0; k < MAX_SHOTS; ++k) {
    i = (bb_frames + k) & (MAX_SHOTS - 1);
    if (!sh_on[i]) continue;
    deep = rad_px(sh_r[i]);
    at = sh_ang[i] >> 8;
    bb_spr(SLOT_SHOT, SPR_SHOT, rx_of(at, deep) - 2, ry_of(at, deep) - 2);
    break;
  }
  if (k == MAX_SHOTS) bb_spr_hide(SLOT_SHOT);

  if (cn_on[0]) {
    at = cn_ang[0] >> 8;
    fl_x0 = rx_of(at, cur_rim_r);
    fl_y0 = ry_of(at, cur_rim_r);
    flip_flash();
  }
  show_others();
  if (hud_dirty && (bb_frames & 3) == 0) draw_hud();
}

/* ---- new game / title ---- */

static void start_new_game(void) {
  score = 0;
  next_extra = 20000UL;
  lives = 3;
  dbl_shot = shield = swirl_streak = slow_wave = used_continue = 0;
  dead_t = invuln_t = 0;
  p_ang[0] = 16384; /* 6 o'clock */
  p_ang[1] = 49152u;
  p_vel[0] = p_vel[1] = 0;
  p_cannon[0] = p_cannon[1] = 0;
  reset_stop_counters();
  start_wave(1);
  init_tunnel();
}

static void run_title(void) {
  bb_splits_clear();
  bb_colors(BB_BLACK, BB_BLACK, BB_DARKGREY, BB_LIGHTGREY);
  bb_spr_all_hide();
  if (in_bmp) bb_textmode();
  in_bmp = 0;
  bb_room(ROOM_TITLE);
  bb_music(SONG_ORBIT);
  if (best) {
    bb_text(14, 20, "BEST", BB_YELLOW);
    bb_num32(19, 20, best, 6, BB_WHITE);
  }
  for (;;) {
    bb_frame();
    if (bb_btnp(BB_UP) || bb_btnp(BB_DOWN)) {
      two_player ^= 1;
      bb_sfx(SFX_PEW);
    }
    bb_text(13, 12, two_player ? "  1P SOLO  " : "> 1P SOLO  ",
            two_player ? BB_GREY : BB_LIGHTGREEN);
    bb_text(13, 14, two_player ? "> 2P CO-OP " : "  2P CO-OP ",
            two_player ? BB_LIGHTGREEN : BB_GREY);
    bb_text(14, 22, (bb_frames & 32) ? "PRESS  FIRE" : "           ", BB_WHITE);
    bb_spr(SLOT_P1, SPR_SHIP_0 + ((unsigned char)(bb_frames >> 2) & 15), 148,
           146);
    if (bb_btnp(BB_FIRE)) break;
  }
}

/* ---- main loop ---- */

static void play(void) {
  unsigned char j = two_player ? bb_joy1_now : bb_joy_now;
  if (!two_player && bb_btnp2(BB_FIRE)) {
    two_player = 1;
    p_ang[1] = 49152u;
    p_vel[1] = 0;
    p_cannon[1] = 0;
  }
  if (dead_t) {
    if (--dead_t == 0) invuln_t = 110;
  } else {
    if (invuln_t) --invuln_t;
    fly_ship(0, j);
    if (two_player) fly_ship(1, bb_joy2_now);
    fire_cannon(wants_cannon(0, j), two_player && wants_cannon(1, bb_joy2_now));
  }
  update_shots_and_cannons();
  if (gstate == ST_BONUS) {
    update_bonus();
    return;
  }
  if (sw_spawned < 4 && --sw_timer == 0) spawn_next_swirl();
  update_foes();
  update_bolts_hazards_buoys();
}

static void next_stop(void) {
  reset_stop_counters();
  start_wave(wave + 1);
  init_tunnel();
}

static void come_home(void) {
  if (!used_continue) add_score(20000);
  gstate = ST_HOME;
  bb_btext(12, 11, " HOME AT LAST!");
  draw_hud();
}

int main(void) {
  bb_init();
  for (;;) {
    run_title();
    start_new_game();
    while (gstate != ST_TITLE) {
      bb_frame();
      if (score > best) best = score;
      if (gstate < ST_CONTINUE) render_play();
      if (gstate == ST_PLAY || gstate == ST_BONUS) {
        play();
        continue;
      }
      if (state_t) --state_t;
      switch (gstate) {
      case ST_WAVE_CLEAR:
        if (!state_t) start_wave(wave + 1);
        break;
      case ST_STOP_INTRO:
        if (state_t) break;
        if (wave == 24)
          come_home();
        else
          start_bonus();
        break;
      case ST_FRIEND: /* half way home it waits */
        if (wave == 12 ? bb_btnp(BB_FIRE) : !state_t) next_stop();
        break;
      case ST_CONTINUE:
        if (dead_t) --dead_t;
        if (!dead_t && bb_btnp(BB_FIRE)) {
          lives = 3;
          score = 0;
          next_extra = 20000UL;
          used_continue = 1;
          invuln_t = 100;
          start_wave(wave);
          init_tunnel();
        } else if (!state_t) {
          gstate = ST_GAMEOVER;
          state_t = 75;
          bb_btext(12, 11, "  GAME  OVER  ");
        }
        break;
      case ST_GAMEOVER:
        if (!state_t && bb_btnp(BB_FIRE)) start_new_game();
        break;
      default:
        if (bb_btnp(BB_FIRE)) gstate = ST_TITLE;
      }
    }
  }
}

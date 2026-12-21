/* Orbit - fly the rim of a star tunnel firing inward (1P or 2P co-op).
 * Implements blip-spec/orbit.spec on C64 with breadbin runtime.
 *
 *   stick       fly to that place on the rim (8-way; hold at ship to orbit)
 *   fire        shoot inward (hold >1s when charged, or up+down, for cannon)
 *   2P co-op:   port 2 = Ship 1, port 1 = Ship 2 (press P2 fire to join)
 */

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

#define CANNON_MAX  240
#define CANNON_MIN  80
#define GATE_HALF   4806u  /* ~0.88 hours in 0..65535 */
#define LANE_GAP    13200u /* >= 2.4 hours in 0..65535 */

/* Game states */
#define ST_TITLE      0
#define ST_PLAY       1
#define ST_WAVE_CLEAR 2
#define ST_STOP_INTRO 3
#define ST_BONUS      4
#define ST_FRIEND     5
#define ST_CONTINUE   6
#define ST_GAMEOVER   7
#define ST_HOME       8

/* Foe states */
#define F_OFF     0
#define F_QUEUE   1
#define F_ENTER   2
#define F_SETTLED 3
#define F_GLOW    4
#define F_DIVE    5

/* Hazard kinds & states */
#define H_OFF   0
#define H_ROCK  1
#define H_GATE  2
#define HS_WARN 0
#define HS_MOVE 1

/* Swirl patterns: 0=spiral, 1=loop, 2=eight, 3=edge */
#define PAT_S 0
#define PAT_L 1
#define PAT_E 2
#define PAT_D 3

/* Stop tables (indexed 0..7 for stops 1..8) */
static const unsigned char stop_rocks[8] = {0, 1, 0, 1, 0, 1, 0, 1};
static const unsigned char stop_gates[8] = {0, 0, 1, 0, 1, 0, 1, 1};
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
  f_flags[MAX_FOES], foe_cap;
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
static unsigned char st_ang[STARS], st_rad[STARS], hud_dirty, spr_vis;
static int st_x[STARS], st_y[STARS];
static unsigned long hud_last_score;
static unsigned char hud_last_lives, hud_last_run, hud_last_can;

/* Tracked BB_FLIP line for cannon flash */
static unsigned char fl_on;
static int fl_x0, fl_y0;

/* ── math helpers ── */

static int ang_diff(unsigned int a, unsigned int b) {
  return (int)(unsigned int)(a - b);
}

static unsigned int ang_dist(unsigned int a, unsigned int b) {
  unsigned int d = (unsigned int)(a - b);
  return d > 32768u ? (unsigned int)(0u - d) : d;
}

static unsigned char stop_idx(unsigned char w) {
  return (unsigned char)((w - 1) / 3);
}

static unsigned int wave_pace(unsigned char w) {
  unsigned int p = 920u + ((unsigned int)(w - 1) * 420u + 11u) / 23u;
  if (slow_active) p = (p * 3u + 2u) / 4u;
  return p;
}

static unsigned int wave_dive_frames(unsigned char w) {
  return 125u - ((unsigned int)(w - 1) * 55u + 11u) / 23u;
}

static unsigned char wave_max_divers(unsigned char w) {
  return (unsigned char)(1 + w / 12);
}

static unsigned char wave_max_bolts(unsigned char w) {
  return (unsigned char)(2 + ((unsigned int)w * 5u) / 24u);
}

/* Cached per-wave speeds (avoids 32-bit divisions every frame on 6502) */
static unsigned int cur_dive_spd, cur_entry_dur, cur_bolt_spd;
static unsigned char cur_max_div, cur_max_bolts;
static unsigned char cached_wave, cached_slow;

static void refresh_wave_cache(void) {
  unsigned int p = wave_pace(wave);
  cached_wave = wave;
  cached_slow = slow_active;
  cur_dive_spd = (unsigned int)(((unsigned long)72u * p + 5000UL) / 10000UL);
  cur_entry_dur = (unsigned int)(215000UL / p);
  cur_bolt_spd = (unsigned int)(((unsigned long)105u * p + 5000UL) / 10000UL);
  if (cur_bolt_spd < 4u) cur_bolt_spd = 4u;
  cur_max_div = wave_max_divers(wave);
  cur_max_bolts = wave_max_bolts(wave);
}
static unsigned char current_run(void) {
  if (swirl_streak < 1) return 1;
  if (swirl_streak > 4) return 4;
  return swirl_streak;
}

static unsigned char rad_px(int r) {
  unsigned int rr;
  if (r <= 0) return 0;
  rr = (unsigned int)r;
  if (rr > 1080u) rr = 1080u;
  return (unsigned char)(((rr >> 2) * (unsigned int)cur_rim_r) >> 8);
}

static int rx_of(unsigned char a, unsigned char r) {
  return CX + (((int)bb_cos(a) * (int)r) >> 7);
}

static int ry_of(unsigned char a, unsigned char r) {
  return CY + (((int)bb_sin(a) * (int)r) >> 7);
}

static void add_score(unsigned int pts) {
  score += (unsigned long)pts;
  while (score >= next_extra) {
    ++lives;
    next_extra += 50000UL;
  }
  hud_dirty = 1;
}

/* ── HUD & bitmap ── */

static const unsigned char coin_bmp[8] = {0x00, 0x3c, 0x7e, 0x66,
                                          0x66, 0x7e, 0x3c, 0x00};
static const unsigned char heart_bmp[8] = {0x00, 0x66, 0xff, 0xff,
                                           0x7e, 0x3c, 0x18, 0x00};
static const unsigned char blank_bmp[8] = {0x00, 0x00, 0x00, 0x00,
                                           0x00, 0x00, 0x00, 0x00};

static void draw_hud_static(void) {
  unsigned int home = wave <= 24 ? (unsigned int)(100 - (wave - 1) * 4) : 0;
  bb_pen(BB_COPY);
  bb_blit(8, 0, coin_bmp, 1, 8);
  bb_btext(9, 0, "X");
  bb_bnum(36, 1, (unsigned long)home, 2);
  bb_btext(32, 2, "TO HOME");
  bb_btext(1, 23, "CANNON");
  bb_pen(BB_FLIP);
  hud_last_score = 0xffffffffUL;
  hud_last_lives = 0xff;
  hud_last_run = 0xff;
  hud_last_can = 0xff;
}

static void draw_hud(void) {
  unsigned char i, r = current_run(), c = (unsigned char)(p_cannon[0] / 10);
  hud_dirty = 0;
  bb_pen(BB_COPY);
  if (score != hud_last_score) {
    hud_last_score = score;
    bb_bnum(2, 0, score, 6);
  }
  if (r != hud_last_run) {
    hud_last_run = r;
    bb_bnum(10, 0, (unsigned long)r, 1);
  }
  if (lives != hud_last_lives) {
    hud_last_lives = lives;
    for (i = 0; i < 3; ++i)
      bb_blit((int)(35 + i) * 8, 0, i < lives ? heart_bmp : blank_bmp, 1, 8);
  }
  if (c != hud_last_can) {
    hud_last_can = c;
    bb_bnum(8, 23, (unsigned long)c, 2);
  }
  bb_pen(BB_FLIP);
}

static void init_tunnel(void) {
  static const unsigned int sq[21] = {0,   1,   4,   9,   16,  25,  36,
                                      49,  64,  81,  100, 121, 144, 169,
                                      196, 225, 256, 289, 324, 361, 400};
  unsigned char i, cx, cy, dx, dy, col, dusty;
  unsigned int d2, o;
  in_bmp = 1;
  fl_on = 0;
  dusty = stop_dust[stop_idx(wave)];
  bb_bitmap(BB_PURPLE, BB_BLACK);
  bb_split(0, 0, BB_BLACK, BB_BLACK);
  bb_split(1, 1, BB_BLACK, BB_BLACK);
  bb_splits_on(2);
  bb_ink(0, 0, 14, 1, BB_YELLOW, BB_BLACK);
  bb_ink(14, 0, 16, 1, BB_LIGHTGREY, BB_BLACK);
  bb_ink(30, 0, 10, 1, BB_RED, BB_BLACK);
  o = 40;
  for (cy = 1; cy < 25; ++cy) {
    dy = cy > 13 ? cy - 13 : 13 - cy;
    for (cx = 0; cx < 40; ++cx) {
      dx = cx > 20 ? cx - 20 : 20 - cx;
      d2 = sq[dx] + sq[dy];
      if (dusty && d2 < 28) {
        col = (BB_DARKGREY << 4) | BB_BLACK;
      } else {
        col = (BB_PURPLE << 4) | BB_BLACK;
      }
      BB_SCREEN[o++] = col;
    }
  }
  bb_ink(31, 1, 9, 2, BB_YELLOW, BB_BLACK);
  bb_ink(1, 23, 10, 2, BB_WHITE, BB_BLACK);
  bb_pen(BB_DRAW);
  /* Scanline-striped purple radial tunnel beams (matching dark-plum perspective tunnel) */
  for (cy = 1; cy < 25; ++cy) {
    dy = cy > 13 ? cy - 13 : 13 - cy;
    for (cx = 0; cx < 40; ++cx) {
      dx = cx > 20 ? cx - 20 : 20 - cx;
      d2 = sq[dx] + sq[dy];
      if (cy >= 1 && cy <= 2 && cx >= 31) continue;
      if (cy >= 23 && cx <= 11) continue;
      if (d2 < 18) {
        static const unsigned char hub[8] = {0xff, 0xaa, 0xff, 0x55,
                                             0xff, 0xaa, 0xff, 0x55};
        bb_blit((int)cx << 3, (int)cy << 3, hub, 1, 8);
      } else if (d2 < 32 || 4 * dy <= dx || 4 * dx <= dy ||
                 (4 * dy >= 3 * dx && 4 * dx >= 3 * dy)) {
        static const unsigned char stripe[8] = {0xff, 0x00, 0xaa, 0x00,
                                                0xff, 0x00, 0x55, 0x00};
        bb_blit((int)cx << 3, (int)cy << 3, stripe, 1, 8);
      }
    }
  }
  for (i = 0; i < 64; ++i) {
    bb_plot(rx_of((unsigned char)(i << 2), RIM_R + 4),
            ry_of((unsigned char)(i << 2), RIM_R + 4));
    if ((i & 1) == 0)
      bb_plot(rx_of((unsigned char)(i << 2), 40),
              ry_of((unsigned char)(i << 2), 40));
  }
  bb_pen(BB_FLIP);
  for (i = 0; i < STARS; ++i) {
    st_ang[i] = (unsigned char)(i * 25 + (bb_rnd() & 15));
    st_rad[i] = (unsigned char)(8 + i * 7);
    st_x[i] = rx_of(st_ang[i], st_rad[i]);
    st_y[i] = ry_of(st_ang[i], st_rad[i]);
    bb_plot(st_x[i], st_y[i]);
  }
  draw_hud_static();
  draw_hud();
}

/* ── entity helpers ── */

static void clear_entities(void) {
  unsigned char i;
  for (i = 0; i < MAX_SHOTS; ++i) sh_on[i] = 0;
  for (i = 0; i < MAX_CANNONS; ++i) cn_on[i] = 0;
  for (i = 0; i < MAX_FOES; ++i) f_st[i] = F_OFF;
  foe_cap = 0;
  for (i = 0; i < MAX_BOLTS; ++i) b_on[i] = 0;
  for (i = 0; i < MAX_HAZ; ++i) h_kind[i] = H_OFF;
  for (i = 0; i < 3; ++i) by_on[i] = 0;
  for (i = 0; i < 4; ++i) {
    sw_alive[i] = 0;
    sw_settled[i] = 0;
  }
}

#ifdef BB_TEST
static unsigned char count_foes(void) {
  unsigned char i, n = 0;
  for (i = 0; i < MAX_FOES; ++i)
    if (f_st[i] != F_OFF) ++n;
  return n;
}
#endif

#ifdef BB_TEST
static unsigned char count_diving(void) {
  unsigned char i, n = 0;
  for (i = 0; i < MAX_FOES; ++i)
    if (f_st[i] == F_DIVE || f_st[i] == F_GLOW) ++n;
  return n;
}
#endif

static unsigned char count_bolts(void) {
  unsigned char i, n = 0;
  for (i = 0; i < MAX_BOLTS; ++i)
    if (b_on[i]) ++n;
  return n;
}

static unsigned char count_buoys(void) {
  return (unsigned char)(by_on[0] + by_on[1] + by_on[2]);
}

static unsigned int rand_interval(unsigned int mn) {
  unsigned int span;
  if (!mn) return 0;
  span = (mn * 3u) / 5u;
  return mn + (((unsigned int)bb_rnd() * span) >> 8);
}

static void reset_stop_counters(void) {
  whole_swirls_got = 0;
  rock_hits = 0;
  gates_opened = 0;
  ships_lost_stop = 0;
  full_cannons_fired = 0;
}

static void start_wave(unsigned char w) {
  unsigned char s = stop_idx(w);
  wave = w;
  slow_active = slow_wave;
  slow_wave = 0;
  clear_entities();
  sw_spawned = 0;
  sw_timer = sw_first_f[s];
  by_phase = 0;
  by_timer = 0;
  by_fired = 0;
  dive_t = wave_dive_frames(w);
  retreat_t = 0;
  rock_t = rand_interval(rock_min_f[s]);
  gate_t = rand_interval(gate_min_f[s]);
  cur_rim_r = RIM_R;
  rim_phase = 0;
  gstate = ST_PLAY;
  hud_dirty = 1;
  refresh_wave_cache();
  bb_music((unsigned char)(s & 1));
}

static void spawn_bolt(unsigned int ang, int r) {
  unsigned char i;
  if (wave != cached_wave || slow_active != cached_slow) refresh_wave_cache();
  if (count_bolts() >= cur_max_bolts) return;
  for (i = 0; i < MAX_BOLTS; ++i) {
    if (!b_on[i]) {
      b_on[i] = 1;
      b_ang[i] = ang;
      b_r[i] = r;
      return;
    }
  }
}

static unsigned int pick_lane_ang(void) {
  unsigned char tries, i, ok;
  unsigned int a = 0;
  for (tries = 0; tries < 32; ++tries) {
    a = (unsigned int)bb_rnd() << 8;
    ok = 1;
    for (i = 0; i < MAX_HAZ; ++i) {
      if (h_kind[i] != H_OFF && ang_dist(a, h_ang[i]) < LANE_GAP) {
        ok = 0;
        break;
      }
    }
    if (ok) return a;
  }
  return a;
}

static unsigned char spawn_hazard(unsigned char kind, unsigned int ang,
                                  unsigned char warn) {
  unsigned char i;
  for (i = 0; i < MAX_HAZ; ++i) {
    if (h_kind[i] == H_OFF) {
      h_kind[i] = kind;
      h_st[i] = warn ? HS_WARN : HS_MOVE;
      h_posts[i] = (kind == H_GATE) ? 3 : 0;
      h_t[i] = warn ? 50u : 0u;
      h_ang[i] = ang;
      h_r[i] = 0;
      return i;
    }
  }
  return MAX_HAZ;
}

static void spawn_swirl_at(unsigned char sw_id, unsigned char pat,
                           unsigned char mirrored) {
  unsigned char i, k = 0;
  unsigned int base = (unsigned int)bb_rnd() << 8;
  sw_alive[sw_id] = 8;
  sw_settled[sw_id] = 0;
  for (i = 0; i < MAX_FOES && k < 8; ++i) {
    if (f_st[i] == F_OFF) {
      f_st[i] = (k == 0) ? F_ENTER : F_QUEUE;
      f_swirl[i] = sw_id;
      f_pat[i] = pat;
      f_flags[i] = (unsigned char)((mirrored && (k & 1)) ? 1 : 0);
      if (k == 3) f_flags[i] |= 4;   /* designated swirl shooter on wave >= 2 */
      f_t[i] = (unsigned int)k * 6u; /* 0.12s apart */
      f_home[i] = (unsigned int)(base + (unsigned int)k * 8192u);
      f_ang[i] = (pat == PAT_D) ? (unsigned int)(p_ang[0] + 32768u) : base;
      f_r[i] = (pat == PAT_D) ? 1024 : 40;
      if (i + 1 > foe_cap) foe_cap = (unsigned char)(i + 1);
      ++k;
    }
  }
}

static void spawn_next_swirl(void) {
  unsigned char s = stop_idx(wave);
  unsigned char w_in = (unsigned char)((wave - 1) % 3);
  unsigned char pat;
  if (sw_spawned >= 4) return;
  pat = swirl_map[s][w_in][sw_spawned];
  spawn_swirl_at(sw_spawned, pat, stop_mirror[s]);
  ++sw_spawned;
  if (sw_spawned == 1)
    sw_timer = sw_gap12_f[s];
  else if (sw_spawned == 2)
    sw_timer = sw_gap23_f[s];
  else if (sw_spawned == 3)
    sw_timer = sw_gap12_f[s];
  else
    sw_timer = 0;
}

static void spawn_buoys(void) {
  unsigned char i;
  for (i = 0; i < 3; ++i) {
    by_on[i] = 1;
    by_ang[i] = (unsigned int)(p_ang[0] + (unsigned int)((int)(i - 1) * 6000));
    by_r[i] = 420;
  }
  by_phase = 2;
  by_timer = 360u; /* 7.2s */
  by_fired = 0;
}

/* ── player hurt & death ── */

static void hurt_player(void) {
  if (dead_t || invuln_t || gstate != ST_PLAY) return;
  if (shield) {
    shield = 0;
    invuln_t = 58u; /* ~1.16s to get clear */
    bb_sfx(SFX_BOOM);
    hud_dirty = 1;
    return;
  }
  --lives;
  ++ships_lost_stop;
  swirl_streak = 0;
  dbl_shot = 0;
  p_cannon[0] = 0;
  p_cannon[1] = 0;
  bb_sfx(SFX_BOOM);
  hud_dirty = 1;
  if (lives == 0) {
    gstate = ST_CONTINUE;
    state_t = 450u; /* 9 seconds to continue */
    dead_t = 40u;   /* brief press lockout */
  } else {
    dead_t = 72u; /* 1.44s respawn */
  }
}

/* ── kill foe / buoy / gate / rock ── */

static void kill_foe(unsigned char i) {
  unsigned char sw = f_swirl[i];
  unsigned int pts;
  unsigned char mult;
  if (f_st[i] == F_OFF) return;
  if (gstate == ST_BONUS) {
    f_st[i] = F_OFF;
    add_score(100u);
    ++bn_kills;
    if (bn_kills == 8) {
      add_score(1000u);
      ++bn_cleared;
      if (bn_cleared == 4) add_score(5000u);
    }
    bb_sfx(SFX_BOOM);
    return;
  }
  /* Depth-based score */
  if (f_r[i] < 342)
    pts = 150u;
  else if (f_r[i] < 683)
    pts = 100u;
  else
    pts = 50u;
  mult = current_run();
  add_score(pts * (unsigned int)mult);

  /* Charge cannon (10 per foe, max 240) */
  if (p_cannon[0] <= CANNON_MAX - 10)
    p_cannon[0] += 10;
  else
    p_cannon[0] = CANNON_MAX;
  if (two_player) {
    if (p_cannon[1] <= CANNON_MAX - 10)
      p_cannon[1] += 10;
    else
      p_cannon[1] = CANNON_MAX;
  }

  f_st[i] = F_OFF;
  bb_sfx(SFX_BOOM);

  /* Check whole-swirl bonus */
  if (sw < 4 && sw_alive[sw] > 0) {
    --sw_alive[sw];
    if (sw_alive[sw] == 0 && !sw_settled[sw]) {
      unsigned char bmult;
      ++swirl_streak;
      ++whole_swirls_got;
      bmult = swirl_streak > 4 ? 4 : swirl_streak;
      add_score((unsigned int)bmult * 500u);
    }
  }
}

static void kill_buoy(unsigned char i) {
  unsigned char rem;
  if (!by_on[i]) return;
  by_on[i] = 0;
  rem = count_buoys();
  add_score(rem == 0 ? 1000u : 200u);
  if (i == 1) dbl_shot = 1;
  bb_sfx(SFX_BOOM);
  hud_dirty = 1;
}

static void hit_gate_post(unsigned char hi, unsigned char post_bit) {
  if (h_kind[hi] != H_GATE || !(h_posts[hi] & post_bit)) return;
  h_posts[hi] &= (unsigned char)~post_bit;
  add_score(200u);
  if (!(h_posts[hi] & 4)) {
    h_posts[hi] |= 4;
    ++gates_opened;
  }
  if ((h_posts[hi] & 3) == 0) {
    h_kind[hi] = H_OFF;
  }
  bb_sfx(SFX_BOOM);
}

/* ── ship controls & firing ── */

static unsigned char joy_target(unsigned char j, unsigned int *out) {
  unsigned char u = (j & BB_UP) != 0;
  unsigned char d = (j & BB_DOWN) != 0;
  unsigned char l = (j & BB_LEFT) != 0;
  unsigned char r = (j & BB_RIGHT) != 0;
  if (u && d) {
    u = 0;
    d = 0;
  }
  if (l && r) {
    l = 0;
    r = 0;
  }
  if (!u && !d && !l && !r) return 0;
  if (r && !u && !d)
    *out = 0u;
  else if (r && d)
    *out = 8192u;
  else if (d && !l)
    *out = 16384u;
  else if (d && l)
    *out = 24576u;
  else if (l && !u)
    *out = 32768u;
  else if (l && u)
    *out = 40960u;
  else if (u && !r)
    *out = 49152u;
  else
    *out = 57344u;
  return 1;
}

static void update_ship(unsigned char p, unsigned char j) {
  unsigned int target, dist;
  unsigned char dir = j & (BB_UP | BB_DOWN | BB_LEFT | BB_RIGHT);
  int diff;
  if ((dir & (BB_UP | BB_DOWN)) == (BB_UP | BB_DOWN))
    dir &= (unsigned char)~(BB_UP | BB_DOWN);
  if (joy_target(dir, &target)) {
    dist = ang_dist(target, p_ang[p]);
    if (dir != p_last_dir[p]) {
      p_orbit[p] = (dist < 2048u) ? 1 : 0;
    }
    if (p_orbit[p]) {
      p_vel[p] += 135;
      if (p_vel[p] > 668) p_vel[p] = 668;
      p_ang[p] = (unsigned int)(p_ang[p] + (unsigned int)p_vel[p]);
    } else {
      diff = ang_diff(target, p_ang[p]);
      if (dist <= 668u) {
        p_ang[p] = target;
        p_vel[p] = 0;
      } else if (diff > 0) {
        p_vel[p] += 135;
        if (p_vel[p] > 668) p_vel[p] = 668;
        p_ang[p] = (unsigned int)(p_ang[p] + (unsigned int)p_vel[p]);
      } else {
        p_vel[p] -= 135;
        if (p_vel[p] < -668) p_vel[p] = -668;
        p_ang[p] = (unsigned int)(p_ang[p] + (unsigned int)p_vel[p]);
      }
    }
  } else {
    p_orbit[p] = 0;
    if (p_vel[p] > 170)
      p_vel[p] -= 170;
    else if (p_vel[p] < -170)
      p_vel[p] += 170;
    else
      p_vel[p] = 0;
    p_ang[p] = (unsigned int)(p_ang[p] + (unsigned int)p_vel[p]);
  }
  p_last_dir[p] = dir;
}

static unsigned int cannon_sweep_of(unsigned char c) {
  return 2048u + (unsigned int)c * 22u + ((unsigned int)c * 3u) / 4u;
}

static void fire_shot(unsigned char p) {
  unsigned char i;
  for (i = 0; i < MAX_SHOTS; ++i) {
    if (!sh_on[i]) {
      sh_on[i] = dbl_shot ? 2 : 1;
      sh_ang[i] = p_ang[p];
      sh_r[i] = 1024;
      p_fire_cd[p] = 6;
      bb_sfx(SFX_PEW);
      return;
    }
  }
}

static void fire_cannon(unsigned char p0, unsigned char p1) {
  unsigned int sw0 = 0, sw1 = 0;
  unsigned char ok0 = p0 && p_cannon[0] >= CANNON_MIN;
  unsigned char ok1 = p1 && two_player && p_cannon[1] >= CANNON_MIN;
  if (!ok0 && !ok1) return;
  if (ok0 && ok1) {
    if (p_cannon[0] == CANNON_MAX || p_cannon[1] == CANNON_MAX)
      ++full_cannons_fired;
    sw0 = cannon_sweep_of(p_cannon[0]);
    sw1 = cannon_sweep_of(p_cannon[1]);
    p_cannon[0] = 0;
    p_cannon[1] = 0;
    cn_on[0] = 1;
    cn_ang[0] = p_ang[0];
    cn_sweep[0] = sw0 + sw1;
    cn_r[0] = 1024;
    cn_on[1] = 0;
  } else {
    unsigned char p = ok0 ? 0 : 1;
    if (p_cannon[p] == CANNON_MAX) ++full_cannons_fired;
    sw0 = cannon_sweep_of(p_cannon[p]);
    p_cannon[p] = 0;
    cn_on[p] = 1;
    cn_ang[p] = p_ang[p];
    cn_sweep[p] = sw0;
    cn_r[p] = 1024;
  }
  bb_sfx(SFX_CANNON);
  hud_dirty = 1;
}

/* ── bonus flight & friend calls ── */

static void spawn_bonus_flight(void) {
  unsigned char i;
  unsigned int base = (unsigned int)bb_rnd() << 8;
  bn_kills = 0;
  bn_t = 120u; /* 2.4s per flight */
  for (i = 0; i < 8; ++i) {
    f_st[i] = F_ENTER;
    f_swirl[i] = 4;
    f_pat[i] = PAT_S;
    f_flags[i] = 0;
    f_t[i] = 0;
    f_ang[i] = (unsigned int)(base + (unsigned int)i * 4096u);
    f_r[i] = 520;
  }
  if (foe_cap < 8) foe_cap = 8;
}

static void start_bonus(void) {
  clear_entities();
  gstate = ST_BONUS;
  bn_flight = 0;
  bn_cleared = 0;
  bn_kills = 0;
  spawn_bonus_flight();
  bb_btext(13, 2, "BONUS FLIGHT");
}

static void finish_bonus_and_friend(void) {
  unsigned char s = stop_idx(wave);
  unsigned char rk = stop_req_kind[s];
  unsigned char rv = stop_req_val[s];
  unsigned char ok = 0;
  clear_entities();
  if (rk == 1)
    ok = (whole_swirls_got >= rv);
  else if (rk == 2)
    ok = (rock_hits <= rv);
  else if (rk == 3)
    ok = (gates_opened >= rv);
  else if (rk == 4)
    ok = (ships_lost_stop <= rv);
  else if (rk == 5)
    ok = (full_cannons_fired >= rv);

  if (ok) {
    unsigned char rw = stop_rew_kind[s];
    add_score(2000u);
    if (rw == 1)
      shield = 1;
    else if (rw == 2)
      dbl_shot = 1;
    else if (rw == 3)
      p_cannon[0] = CANNON_MAX;
    else if (rw == 4)
      slow_wave = 1;
    hud_dirty = 1;
  }

  gstate = ST_FRIEND;
  /* Stop 4 (wave 12, half way home) waits for press; others auto-advance after 4s */
  state_t = (wave == 12) ? 0u : 200u;
  bb_btext(13, 2, ok ? "FRIEND HELPS" : "  NEXT STOP ");
}

/* ── per-frame simulation ── */

static void update_shots_and_cannons(void) {
  unsigned char i, j, fcap;
  int r;
  unsigned int half, a;
#ifdef BB_TEST
  foe_cap = MAX_FOES;
#endif
  fcap = foe_cap;
  /* Shots */
  for (i = 0; i < MAX_SHOTS; ++i) {
    if (!sh_on[i]) continue;
    sh_r[i] -= 29;
    if (sh_r[i] <= 0) {
      sh_on[i] = 0;
      continue;
    }
    a = sh_ang[i];
    r = sh_r[i];
    /* vs foes */
    for (j = 0; j < fcap; ++j) {
      if (f_st[j] == F_OFF || f_st[j] == F_QUEUE) continue;
      if (r - f_r[j] <= 50 && f_r[j] - r <= 50 &&
          ang_dist(a, f_ang[j]) <= (sh_on[i] == 2 ? 3200u : 2200u)) {
        kill_foe(j);
        sh_on[i] = 0;
        break;
      }
    }
    if (!sh_on[i]) continue;
    /* vs buoys */
    for (j = 0; j < 3; ++j) {
      if (!by_on[j]) continue;
      if (r - by_r[j] <= 50 && by_r[j] - r <= 50 &&
          ang_dist(a, by_ang[j]) <= 2400u) {
        kill_buoy(j);
        sh_on[i] = 0;
        break;
      }
    }
    if (!sh_on[i]) continue;
    /* vs rocks & gate posts */
    for (j = 0; j < MAX_HAZ; ++j) {
      if (h_kind[j] == H_OFF || h_st[j] != HS_MOVE) continue;
      if (r - h_r[j] > 55 || h_r[j] - r > 55) continue;
      if (h_kind[j] == H_ROCK) {
        if (ang_dist(a, h_ang[j]) <= 2600u) {
          ++rock_hits;
          sh_on[i] = 0;
          bb_sfx(SFX_PEW);
          break;
        }
      } else if (h_kind[j] == H_GATE) {
        unsigned int pl = (unsigned int)(h_ang[j] - GATE_HALF);
        unsigned int pr = (unsigned int)(h_ang[j] + GATE_HALF);
        if ((h_posts[j] & 1) && ang_dist(a, pl) <= 2400u) {
          hit_gate_post(j, 1);
          sh_on[i] = 0;
          break;
        }
        if ((h_posts[j] & 2) && ang_dist(a, pr) <= 2400u) {
          hit_gate_post(j, 2);
          sh_on[i] = 0;
          break;
        }
      }
    }
  }

  /* Cannons */
  for (i = 0; i < MAX_CANNONS; ++i) {
    if (!cn_on[i]) continue;
    cn_r[i] -= 22;
    half = cn_sweep[i] >> 1;
    a = cn_ang[i];
    r = cn_r[i];
    for (j = 0; j < fcap; ++j) {
      if (f_st[j] == F_OFF || f_st[j] == F_QUEUE) continue;
      if (f_r[j] >= r && ang_dist(a, f_ang[j]) <= half) kill_foe(j);
    }
    for (j = 0; j < MAX_BOLTS; ++j) {
      if (b_on[j] && b_r[j] >= r && ang_dist(a, b_ang[j]) <= half) b_on[j] = 0;
    }
    for (j = 0; j < MAX_HAZ; ++j) {
      if (h_kind[j] == H_ROCK && h_st[j] == HS_MOVE && h_r[j] >= r &&
          ang_dist(a, h_ang[j]) <= half) {
        h_kind[j] = H_OFF;
        add_score(300u);
        bb_sfx(SFX_BOOM);
      }
    }
    if (cn_r[i] <= 0) cn_on[i] = 0;
  }
}

static void update_foes(void) {
  unsigned char i, active = 0, settled = 0, entering = 0, diving = 0, fcap;
  unsigned int dive_spd, entry_dur;
  unsigned char max_div;
#ifdef BB_TEST
  foe_cap = MAX_FOES;
#endif
  fcap = foe_cap;
  if (wave != cached_wave || slow_active != cached_slow) refresh_wave_cache();
  dive_spd = cur_dive_spd;
  entry_dur = cur_entry_dur;
  max_div = cur_max_div;

  for (i = 0; i < fcap; ++i) {
    if (f_st[i] == F_OFF) continue;
    ++active;
    if (f_st[i] == F_QUEUE) {
      ++entering;
      if (f_t[i] > 0) --f_t[i];
      if (f_t[i] == 0) f_st[i] = F_ENTER;
    } else if (f_st[i] == F_ENTER) {
      int dir = (f_flags[i] & 1) ? -1 : 1;
      ++entering;
      ++f_t[i];
      if (f_pat[i] == PAT_S) {
        unsigned int rem =
          entry_dur > f_t[i] ? (unsigned int)(entry_dur - f_t[i]) : 0u;
        f_ang[i] = (unsigned int)(f_ang[i] + (unsigned int)(dir * 420));
        f_r[i] = 180 + (int)((f_t[i] < 110u ? f_t[i] : rem) * 3u);
      } else if (f_pat[i] == PAT_L) {
        f_ang[i] = (unsigned int)(f_ang[i] + (unsigned int)(dir * 520));
        f_r[i] = 520 - (int)(f_t[i] > 160u ? 320 : f_t[i] * 2u);
      } else if (f_pat[i] == PAT_E) {
        f_ang[i] =
          (unsigned int)(f_ang[i] +
                         (unsigned int)(dir * ((f_t[i] & 64u) ? 480 : -480)));
        f_r[i] = 360 + ((int)bb_sin((unsigned char)(f_t[i] << 1)) << 1);
      } else {
        /* PAT_D: edge comes in from outside the ring */
        f_ang[i] = (unsigned int)(f_ang[i] + (unsigned int)(dir * 260));
        if (f_r[i] > 200) f_r[i] -= 4;
      }
      if (f_r[i] < 120) f_r[i] = 120;
      if (f_r[i] > 900) f_r[i] = 900;

      /* From wave 2, swirl shoots once on its way in */
      if (wave >= 2 && (f_flags[i] & 4) && !(f_flags[i] & 2) && f_t[i] >= 95u) {
        f_flags[i] |= 2;
        spawn_bolt(p_ang[0], 350);
      }

      if (f_t[i] >= entry_dur) {
        f_st[i] = F_SETTLED;
        f_r[i] = 180;
        f_ang[i] = f_home[i];
        swirl_streak = 0;
        if (f_swirl[i] < 4) sw_settled[f_swirl[i]] = 1;
        hud_dirty = 1;
      }
    } else if (f_st[i] == F_SETTLED) {
      ++settled;
      f_ang[i] = (unsigned int)(f_ang[i] + 180u);
    } else if (f_st[i] == F_GLOW) {
      ++diving;
      f_ang[i] = (unsigned int)(f_ang[i] + 180u);
      if (f_t[i] > 0) --f_t[i];
      if (f_t[i] == 0) {
        f_st[i] = F_DIVE;
        f_flags[i] &= (unsigned char)~2;
      }
    } else if (f_st[i] == F_DIVE) {
      ++diving;
      f_r[i] += (int)dive_spd;
      f_ang[i] = (unsigned int)(f_ang[i] +
                                (unsigned int)((int)bb_sin(
                                                 (unsigned char)(f_r[i] >> 2)) *
                                               3));
      /* Diver fires once while still deep */
      if (!(f_flags[i] & 2) && f_r[i] >= 350) {
        f_flags[i] |= 2;
        spawn_bolt(p_ang[0], 350);
      }
      /* Collision with ship at rim */
      if (f_r[i] >= 960 && f_r[i] <= 1060 &&
          ang_dist(f_ang[i], p_ang[0]) <= 2400u) {
        hurt_player();
      }
      if (f_r[i] >= 1080) {
        f_st[i] = F_SETTLED;
        f_r[i] = 180;
      }
    }
  }

  /* Trigger dives */
  if (settled > 0 && diving < max_div) {
    if (dive_t > 0) --dive_t;
    if (dive_t == 0) {
      unsigned int base = wave_dive_frames(wave);
      if (sw_spawned < 4 || entering > 0)
        dive_t = (base * 3u) / 2u;
      else if (active <= 5)
        dive_t = base >> 1;
      else
        dive_t = base;
      for (i = 0; i < fcap; ++i) {
        if (f_st[i] == F_SETTLED) {
          f_st[i] = F_GLOW;
          f_t[i] = 50u; /* ~1s glow */
          break;
        }
      }
    }
  }

  /* Buoys after last swirl settles */
  if (sw_spawned >= 4 && entering == 0 && active > 0) {
    if (by_phase == 0) {
      by_phase = 1;
      by_timer = 50u; /* 1s delay */
    }
    /* Retreat leftover foes after 20s */
    ++retreat_t;
    if (retreat_t >= 1000u && ((retreat_t - 1000u) % 90u) == 0u) {
      for (i = 0; i < MAX_FOES; ++i) {
        if (f_st[i] != F_OFF) {
          f_st[i] = F_OFF;
          break;
        }
      }
    }
  }

  /* Check wave clear */
  if (sw_spawned >= 4 && active == 0) {
    if (wave == 24 || (wave % 3) == 0) {
      gstate = ST_STOP_INTRO;
      state_t = 160u; /* 3.2s before bonus flight or home */
    } else {
      gstate = ST_WAVE_CLEAR;
      state_t = 45u; /* 0.9s before next wave */
    }
  }
}

static void update_bolts_hazards_buoys(void) {
  unsigned char i;
  unsigned int bolt_spd;
  unsigned char s = stop_idx(wave);
  if (wave != cached_wave || slow_active != cached_slow) refresh_wave_cache();
  bolt_spd = cur_bolt_spd;

  /* Bolts */
  for (i = 0; i < MAX_BOLTS; ++i) {
    if (!b_on[i]) continue;
    b_r[i] += (int)bolt_spd;
    if (b_r[i] >= 980) {
      if (ang_dist(b_ang[i], p_ang[0]) <= 2400u) hurt_player();
      b_on[i] = 0;
    }
  }

  /* Spawn rocks & gates */
  if (stop_rocks[s] && rock_t > 0) {
    --rock_t;
    if (rock_t == 0) {
      spawn_hazard(H_ROCK, pick_lane_ang(), 1);
      rock_t = rand_interval(rock_min_f[s]);
    }
  }
  if (stop_gates[s] && gate_t > 0) {
    --gate_t;
    if (gate_t == 0) {
      spawn_hazard(H_GATE, pick_lane_ang(), 1);
      gate_t = rand_interval(gate_min_f[s]);
    }
  }

  /* Update rocks & gates */
  for (i = 0; i < MAX_HAZ; ++i) {
    if (h_kind[i] == H_OFF) continue;
    if (h_st[i] == HS_WARN) {
      if (h_t[i] > 0) --h_t[i];
      if (h_t[i] == 0) h_st[i] = HS_MOVE;
    } else {
      h_r[i] += 10; /* reaches rim (~980) in ~2s */
      if (h_r[i] >= 980) {
        if (h_kind[i] == H_ROCK) {
          if (ang_dist(h_ang[i], p_ang[0]) <= 2600u) hurt_player();
        } else if (h_kind[i] == H_GATE) {
          if (!(h_posts[i] & 4) && ang_dist(h_ang[i], p_ang[0]) <= GATE_HALF) {
            hurt_player();
          }
        }
        h_kind[i] = H_OFF;
      }
    }
  }

  /* Buoys */
  if (by_phase == 1) {
    if (by_timer > 0) --by_timer;
    if (by_timer == 0) spawn_buoys();
  } else if (by_phase == 2) {
    for (i = 0; i < 3; ++i) {
      if (by_on[i]) by_ang[i] = (unsigned int)(by_ang[i] + 120u);
    }
    if (!by_fired && by_timer <= 285u && count_buoys() > 0) {
      by_fired = 1;
      spawn_bolt(p_ang[0], 400);
    }
    if (by_timer > 0) --by_timer;
    if (by_timer == 0) {
      by_on[0] = by_on[1] = by_on[2] = 0;
      by_phase = 3;
    }
  }
}

/* ── rendering ── */

static void render_play(void) {
  unsigned char i, slot = SLOT_FOE, rr;
  int x, y;
  unsigned char dusty = stop_dust[stop_idx(wave)];

  /* Erase previous cannon line if any */
  if (fl_on) {
    bb_pen(BB_FLIP);
    bb_line(fl_x0, fl_y0, CX, CY);
    fl_on = 0;
  }

  /* Rush 3D starfield (1 star per frame for locked 50 fps) */
  bb_pen(BB_FLIP);
  i = (unsigned char)(bb_frames & 7);
  bb_plot(st_x[i], st_y[i]);
  st_rad[i] += 7;
  if (st_rad[i] >= cur_rim_r) {
    st_rad[i] = 6;
    st_ang[i] = bb_rnd();
  }
  st_x[i] = rx_of(st_ang[i], st_rad[i]);
  st_y[i] = ry_of(st_ang[i], st_rad[i]);
  bb_plot(st_x[i], st_y[i]);

  /* Stop 5: ring draws in */
  if (stop_narrow[stop_idx(wave)]) {
    ++rim_phase;
    cur_rim_r = (unsigned char)(RIM_R - 9 - (bb_sin(rim_phase) >> 4));
  } else {
    cur_rim_r = RIM_R;
  }

  /* Player 1 */
  if (dead_t || (invuln_t && (bb_frames & 2))) {
    if (spr_vis & (1u << SLOT_P1)) {
      bb_spr_hide(SLOT_P1);
      spr_vis &= (unsigned char)~(1u << SLOT_P1);
    }
  } else {
    x = rx_of((unsigned char)(p_ang[0] >> 8), cur_rim_r);
    y = ry_of((unsigned char)(p_ang[0] >> 8), cur_rim_r);
    bb_spr(SLOT_P1, SPR_SHIP_1, x - 6, y - 6);
    if (shield) bb_spr_color(SLOT_P1, BB_CYAN);
    spr_vis |= (unsigned char)(1u << SLOT_P1);
  }

  /* Player 2 */
  if (two_player && !dead_t) {
    x = rx_of((unsigned char)(p_ang[1] >> 8), cur_rim_r);
    y = ry_of((unsigned char)(p_ang[1] >> 8), cur_rim_r);
    bb_spr(SLOT_P2, SPR_SHIP_2, x - 6, y - 6);
    spr_vis |= (unsigned char)(1u << SLOT_P2);
  } else if (spr_vis & (1u << SLOT_P2)) {
    bb_spr_hide(SLOT_P2);
    spr_vis &= (unsigned char)~(1u << SLOT_P2);
  }

  /* First active shot on SLOT_SHOT */
  for (i = 0; i < MAX_SHOTS; ++i) {
    if (sh_on[i]) {
      rr = rad_px(sh_r[i]);
      x = rx_of((unsigned char)(sh_ang[i] >> 8), rr);
      y = ry_of((unsigned char)(sh_ang[i] >> 8), rr);
      bb_spr(SLOT_SHOT, SPR_SHOT, x - 2, y - 2);
      spr_vis |= (unsigned char)(1u << SLOT_SHOT);
      break;
    }
  }
  if (i == MAX_SHOTS && (spr_vis & (1u << SLOT_SHOT))) {
    bb_spr_hide(SLOT_SHOT);
    spr_vis &= (unsigned char)~(1u << SLOT_SHOT);
  }

  /* Cannon flash line */
  if (cn_on[0]) {
    fl_x0 = rx_of((unsigned char)(cn_ang[0] >> 8), cur_rim_r);
    fl_y0 = ry_of((unsigned char)(cn_ang[0] >> 8), cur_rim_r);
    bb_pen(BB_FLIP);
    bb_line(fl_x0, fl_y0, CX, CY);
    fl_on = 1;
  }

  /* Foes & buoys on remaining hardware sprite slots (3..7) */
  for (i = 0; i < 3 && slot < 8; ++i) {
    if (!by_on[i]) continue;
    rr = rad_px(by_r[i]);
    x = rx_of((unsigned char)(by_ang[i] >> 8), rr);
    y = ry_of((unsigned char)(by_ang[i] >> 8), rr);
    bb_spr(slot, SPR_FOE, x - 6, y - 6);
    bb_spr_color(slot, i == 1 ? BB_YELLOW : BB_CYAN);
    ++slot;
  }
  for (i = 0; i < foe_cap && slot < 8; ++i) {
    unsigned char idx = (unsigned char)(i + (bb_frames & 7));
    if (idx >= foe_cap) idx -= foe_cap;
    if (f_st[idx] == F_OFF || f_st[idx] == F_QUEUE) continue;
    if (dusty && f_r[idx] < 240) continue;
    rr = rad_px(f_r[idx]);
    x = rx_of((unsigned char)(f_ang[idx] >> 8), rr);
    y = ry_of((unsigned char)(f_ang[idx] >> 8), rr);
    bb_spr(slot, SPR_FOE, x - 6, y - 6);
    if (f_st[idx] == F_GLOW) bb_spr_color(slot, BB_WHITE);
    spr_vis |= (unsigned char)(1u << slot);
    ++slot;
  }
  while (slot < 8) {
    if (spr_vis & (1u << slot)) {
      bb_spr_hide(slot);
      spr_vis &= (unsigned char)~(1u << slot);
    }
    ++slot;
  }

  if (hud_dirty && (bb_frames & 3) == 0) draw_hud();
}

/* ── new game / title ── */

static void start_new_game(void) {
  score = 0;
  next_extra = 20000UL;
  lives = 3;
  dbl_shot = 0;
  shield = 0;
  swirl_streak = 0;
  slow_wave = 0;
  slow_active = 0;
  used_continue = 0;
  dead_t = 0;
  invuln_t = 0;
  p_ang[0] = 16384u; /* 6 o'clock */
  p_ang[1] = 49152u; /* 12 o'clock */
  p_vel[0] = p_vel[1] = 0;
  p_last_dir[0] = p_last_dir[1] = 0;
  p_orbit[0] = p_orbit[1] = 0;
  p_fire_cd[0] = p_fire_cd[1] = 0;
  p_fire_hold[0] = p_fire_hold[1] = 0;
  p_cannon[0] = p_cannon[1] = 0;
  reset_stop_counters();
  init_tunnel();
  start_wave(1);
}

static void run_title(void) {
  bb_splits_clear();
  bb_colors(BB_BLACK, BB_BLACK, BB_DARKGREY, BB_LIGHTGREY);
  bb_spr_all_hide();
  spr_vis = 0;
  if (in_bmp) {
    bb_textmode();
    in_bmp = 0;
  }
  bb_room(ROOM_TITLE);
  bb_music(SONG_ORBIT);
  if (best) {
    bb_text(14, 20, "BEST", BB_YELLOW);
    bb_num(19, 20, (unsigned int)(best > 65535UL ? 65535u : best), 5, BB_WHITE);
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
    bb_spr(SLOT_P1, SPR_SHIP_1, 154, 74);
    if (bb_btnp(BB_FIRE)) break;
  }
}

/* ── main loop ── */

int main(void) {
  unsigned char j1, j2, can1, can2;
  bb_init();
  for (;;) {
    gstate = ST_TITLE;
    run_title();
    start_new_game();

    while (gstate != ST_TITLE) {
      bb_frame();
      j1 = two_player ? bb_joy1_now : bb_joy_now;
      j2 = bb_joy2_now;

      /* Second pilot may join mid-game */
      if (!two_player && bb_btnp2(BB_FIRE) &&
          (gstate == ST_PLAY || gstate == ST_BONUS)) {
        two_player = 1;
        p_ang[1] = 49152u;
        p_vel[1] = 0;
        p_cannon[1] = 0;
      }

      if (gstate == ST_PLAY || gstate == ST_BONUS) {
        if (dead_t > 0) {
          --dead_t;
          if (dead_t == 0) invuln_t = 110u; /* ~2.2s safe after respawn */
        } else {
          if (invuln_t > 0) --invuln_t;
          update_ship(0, j1);
          if (two_player) update_ship(1, j2);

          /* Firing */
          if (p_fire_cd[0] > 0) --p_fire_cd[0];
          if ((j1 & BB_FIRE) && p_fire_cd[0] == 0) fire_shot(0);
          if (j1 & BB_FIRE) {
            if (p_fire_hold[0] < 255) ++p_fire_hold[0];
          } else {
            p_fire_hold[0] = 0;
          }
          if (two_player) {
            if (p_fire_cd[1] > 0) --p_fire_cd[1];
            if ((j2 & BB_FIRE) && p_fire_cd[1] == 0) fire_shot(1);
            if (j2 & BB_FIRE) {
              if (p_fire_hold[1] < 255) ++p_fire_hold[1];
            } else {
              p_fire_hold[1] = 0;
            }
          }

          /* Cannon trigger: UP+DOWN or hold fire >= 50f when charged */
          can1 = (((j1 & (BB_UP | BB_DOWN)) == (BB_UP | BB_DOWN)) ||
                  (p_fire_hold[0] == 50 && p_cannon[0] >= CANNON_MIN));
          can2 =
            two_player && (((j2 & (BB_UP | BB_DOWN)) == (BB_UP | BB_DOWN)) ||
                           (p_fire_hold[1] == 50 && p_cannon[1] >= CANNON_MIN));
          if (can1 || can2) fire_cannon(can1, can2);
        }

        update_shots_and_cannons();

        if (gstate == ST_PLAY) {
          /* Swirl spawner */
          if (sw_spawned < 4) {
            if (sw_timer > 0) --sw_timer;
            if (sw_timer == 0) spawn_next_swirl();
          }
          update_foes();
          update_bolts_hazards_buoys();
        } else {
          /* Bonus flight */
          unsigned char i, left = 0;
          for (i = 0; i < 8; ++i) {
            if (f_st[i] != F_OFF) {
              ++left;
              f_ang[i] = (unsigned int)(f_ang[i] + 380u);
            }
          }
          if (bn_t > 0) --bn_t;
          if (left == 0 || bn_t == 0) {
            ++bn_flight;
            if (bn_flight >= 4) {
              finish_bonus_and_friend();
            } else {
              spawn_bonus_flight();
            }
          }
        }
        render_play();
      } else if (gstate == ST_WAVE_CLEAR) {
        if (state_t > 0) --state_t;
        if (state_t == 0) start_wave((unsigned char)(wave + 1));
        render_play();
      } else if (gstate == ST_STOP_INTRO) {
        if (state_t > 0) --state_t;
        if (state_t == 0) {
          if (wave == 24) {
            if (!used_continue) add_score(20000u);
            if (score > best) best = score;
            gstate = ST_HOME;
            bb_btext(12, 11, " HOME AT LAST!");
            draw_hud();
          } else {
            start_bonus();
          }
        }
        render_play();
      } else if (gstate == ST_FRIEND) {
        if (wave == 12) {
          /* Half way home: wait for press */
          if (bb_btnp(BB_FIRE)) {
            reset_stop_counters();
            init_tunnel();
            start_wave(13);
          }
        } else {
          if (state_t > 0) --state_t;
          if (state_t == 0) {
            reset_stop_counters();
            init_tunnel();
            start_wave((unsigned char)(wave + 1));
          }
        }
        render_play();
      } else if (gstate == ST_CONTINUE) {
        bb_btext(12, 11, "  CONTINUE?   ");
        if (dead_t > 0) --dead_t;
        if (state_t > 0) --state_t;
        if (dead_t == 0 && bb_btnp(BB_FIRE)) {
          lives = 3;
          score = 0;
          next_extra = 20000UL;
          used_continue = 1;
          invuln_t = 100u;
          init_tunnel();
          start_wave(wave);
        } else if (state_t == 0) {
          if (score > best) best = score;
          gstate = ST_GAMEOVER;
          dead_t = 75u; /* 1.5s lockout before restart */
          bb_btext(12, 11, "  GAME  OVER  ");
        }
      } else if (gstate == ST_GAMEOVER) {
        if (dead_t > 0) --dead_t;
        if (dead_t == 0 && bb_btnp(BB_FIRE)) {
          start_new_game();
        }
      } else if (gstate == ST_HOME) {
        if (bb_btnp(BB_FIRE)) gstate = ST_TITLE;
      }
    }
  }
}

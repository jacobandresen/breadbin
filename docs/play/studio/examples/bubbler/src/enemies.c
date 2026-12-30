/* enemies.c - monsters and their moods, sweets, shots and the skull. */
#include "bubbler.h"
#include <string.h>

unsigned char ekind[MAX_ENEMIES], enemy_cap, sw_cnt, sh_cnt;
int ex[MAX_ENEMIES], ey[MAX_ENEMIES];
signed char edir[MAX_ENEMIES];
unsigned char eangry[MAX_ENEMIES];
static int evy[MAX_ENEMIES];
static signed char edy[MAX_ENEMIES];
static unsigned char eground[MAX_ENEMIES], emood[MAX_ENEMIES];
static unsigned char eact[MAX_ENEMIES], eteases[MAX_ENEMIES];
static unsigned int etime[MAX_ENEMIES], ethrow_cd[MAX_ENEMIES];
static unsigned char erest[MAX_ENEMIES];  /* until it is in the mood again */
static unsigned char eledge[MAX_ENEMIES]; /* until it minds a ledge again */

unsigned char sw_on[MAX_SWEETS], sw_tier[MAX_SWEETS];
int sw_x[MAX_SWEETS], sw_y[MAX_SWEETS];
static int sw_vy[MAX_SWEETS];
static unsigned int sw_time[MAX_SWEETS];

unsigned char sh_on[MAX_SHOTS];
int sh_x[MAX_SHOTS], sh_y[MAX_SHOTS];
static int sh_vx[MAX_SHOTS], sh_vy[MAX_SHOTS];
static unsigned char sh_time[MAX_SHOTS];

/* The letters of BLIP come in their order, one at a time, each in a bubble that
 * sinks to the floor and waits there. */
unsigned char let_on, letters, treat, let_rest;
int let_x, let_y;
static int let_home;

unsigned char skull_on;
int skull_x, skull_y;
static unsigned int skull_age, room_timer, party_t;

/* By kind, and by kind + 5 when it is angry. */
static unsigned char speed[10];

void enemies_clear(void) {
  static const unsigned char base[5] = {0, 25, 36, 26, 22};
  unsigned char j;
  for (j = 1; j < 5; ++j) {
    speed[j] = ((unsigned int)base[j] * round_pace(round_no) + 50) / 100;
    speed[j + 5] = (speed[j] * 4 + 1) / 3;
  }
  memset(ekind, E_NONE, sizeof ekind);
  memset(sw_on, 0, sizeof sw_on);
  memset(sh_on, SH_NONE, sizeof sh_on);
  enemy_cap = sw_cnt = sh_cnt = skull_on = let_on = treat = 0;
  room_timer = 0;
  party_t = 175;
}

/* Returns which one it is; MAX_ENEMIES if there are that many already. */
unsigned char enemy_add(unsigned char kind, int x, int y) {
  unsigned char i;
  for (i = 0; i < MAX_ENEMIES; ++i) {
    if (ekind[i]) continue;
    ekind[i] = kind;
    ex[i] = x;
    ey[i] = y;
    evy[i] = 0;
    edir[i] = x < ROOM_W * TILE / 2
                ? 1
                : -1; /* to the middle, not down to the dragon in its corner */
    edy[i] = bb_rnd() & 1 ? 1 : -1;
    eground[i] = 1;
    eangry[i] = eteases[i] = eledge[i] = 0;
    emood[i] = bb_rnd() % 5 < 2 ? MOOD_CHEEKY : MOOD_NONE;
    eact[i] = ACT_NORMAL;
    etime[i] = 0;
    ethrow_cd[i] = 120 + (bb_rnd() & 63);
    erest[i] = 12 + (bb_rnd() & 31);
    if (i >= enemy_cap) enemy_cap = i + 1;
    break;
  }
  return i;
}

/* Those in bubbles are not gone yet. */
unsigned char enemies_left(void) {
  unsigned char i;
  for (i = 0; i < enemy_cap; ++i)
    if (ekind[i]) return 1;
  for (i = 0; i < bub_cap; ++i)
    if (bstate[i] == B_CAUGHT) return 1;
  return 0;
}

static void do_act(unsigned char i, unsigned char act, unsigned char frames) {
  eact[i] = act;
  etime[i] = frames;
}

/* When one of them is caught, those that danced with it gasp. */
void enemy_caught(unsigned char i) {
  unsigned char j;
  ekind[i] = E_NONE;
  if (eact[i] != ACT_DANCE) return;
  for (j = 0; j < enemy_cap; ++j)
    if (ekind[j] && eact[j] == ACT_DANCE) do_act(j, ACT_GASP, GASP_FRAMES);
}

void sweet_add(int x, int y, unsigned char tier) {
  unsigned char i;
  for (i = 0; i < MAX_SWEETS; ++i) {
    if (sw_on[i]) continue;
    sw_on[i] = 1;
    sw_x[i] = x;
    sw_y[i] = y;
    sw_vy[i] = -60;
    sw_tier[i] = tier;
    sw_time[i] = 0;
    ++sw_cnt;
    return;
  }
}

/* From where the body at hand is. */
static void shot_add(unsigned char kind, int vx, int vy) {
  unsigned char i;
  for (i = 0; i < MAX_SHOTS; ++i) {
    if (sh_on[i]) continue;
    sh_on[i] = kind;
    sh_x[i] = bx_;
    sh_y[i] = by_;
    sh_vx[i] = vx;
    sh_vy[i] = vy;
    sh_time[i] = 0;
    ++sh_cnt;
    return;
  }
}

/* A shot that meets the body at hand is gone. */
unsigned char shot_stopped(void) {
  static unsigned char i;
  for (i = 0; i < MAX_SHOTS; ++i) {
    if (!sh_on[i] || !NEAR_TILE(by_, sh_y[i]) || !NEAR_TILE(bx_, sh_x[i]))
      continue;
    sh_on[i] = SH_NONE;
    --sh_cnt;
    return 1;
  }
  return 0;
}

static unsigned int away(unsigned char p) {
  return (unsigned int)bb_abs(px[p] - bx_) + bb_abs(py[p] - by_);
}

static unsigned char nearest_player(void) {
  if (!pactive[1]) return 0;
  return !pactive[0] || away(1) < away(0);
}

/* The way to dragon p at speed v, to a few percent */
static int aim_x, aim_y;
static void aim(unsigned char p, unsigned char v) {
  unsigned int w, h;
  aim_x = px[p] - bx_;
  aim_y = py[p] - by_;
  while ((w = bb_abs(aim_x)) + (h = bb_abs(aim_y)) > 160) {
    aim_x /= 2;
    aim_y /= 2;
  }
  w = w > h ? w + h * 3 / 8 : h + w * 3 / 8; /* how far, near enough */
  if (!w) return;
  aim_x = aim_x * v / (int)w;
  aim_y = aim_y * v / (int)w;
}

static unsigned char mi; /* the monster at hand */
static unsigned char spd, p;
static unsigned char turn; /* counts frames, not alike for all: what need not be
                              done each frame is done in turn */

static void rest(void) {
  do_act(mi, ACT_NORMAL, 0);
  erest[mi] = 30 + (bb_rnd() & 31);
  eteases[mi] = 0;
}

static void face(unsigned char to) {
  edir[mi] = (px[p] < bx_) == to ? -1 : 1;
}

static void tease(void) {
  ++eteases[mi];
  do_act(mi, ACT_TEASE, TEASE_FRAMES);
  face(1);
}

/* It stands still for a moment before it does something; then this is it. */
static void act_now(void) {
  unsigned char act = eact[mi];
  eact[mi] = ACT_NORMAL;
  etime[mi] = 0;
  if (act == ACT_CROUCH) {
    evy[mi] = jump;
    if (ekind[mi] == E_HOP) { /* mostly to the dragon, high if that is above */
      face(bb_rnd() < bb_by_ai(128, 192, 243));
      if (by_ - py[p] < TILE && bb_rnd() > 76) evy[mi] = -190;
    }
    eground[mi] = 0;
  } else if (act == ACT_WINDUP) {
    if (round_no >= 4) shot_add(SH_ROCK, edir[mi] > 0 ? 55 : -55, 0);
  } else { /* it gasped or teased */
    do_act(mi, ACT_FLEE, FLEE_FRAMES);
    face(0);
  }
}

/* Two that meet and have nothing better to do mostly stop to play, face to face: a chance to catch them both. */
static unsigned char plays(void) {
  static unsigned char j;
  for (j = 0; j < enemy_cap; ++j) {
    if (j == mi || !ekind[j] || ekind[j] == E_GHOST || eact[j] || erest[j] ||
        ey[j] != by_ || !eground[j] || bb_abs(ex[j] - bx_) >= 2 * TILE)
      continue;
    if (bb_rnd() > 166) { /* (they pass; about a second until they may again) */
      erest[mi] = erest[j] = 7;
      return 0;
    }
    edir[mi] = ex[j] < bx_ ? -1 : 1;
    edir[j] = -edir[mi];
    do_act(mi, ACT_PLAY, PLAY_FRAMES);
    do_act(j, ACT_PLAY, PLAY_FRAMES);
    return 1;
  }
  return 0;
}

/* A cheeky one teases a dragon that is not too near, up to three times; the
 * others doze off now and then when none is near; and any of them plays. Returns
 * whether it did. Asked every eighth frame. */
static unsigned char in_mood(void) {
  unsigned int dx;
  if (erest[mi]) {
    --erest[mi];
    return 0;
  }
  if (plays()) return 1;
  dx = bb_abs(px[p] - bx_);
  if (emood[mi] == MOOD_CHEEKY) {
    if (dx < 5 * TILE / 2 || dx > 8 * TILE ||
        bb_abs(py[p] - by_) > 5 * TILE / 3)
      return 0;
    tease();
    return 1;
  }
  if (dx < 9 * TILE || bb_rnd() > 4) return 0;
  do_act(mi, ACT_SLEEP, 200 + (bb_rnd() & 31));
  return 1;
}

/* Now and then a walker jumps up to the dragon above it, or turns to it; the
 * clever one jumps only where there is something to land on, or up a slope. */
static unsigned char leaps(unsigned char clever) {
  static unsigned char col, row, n;
  if (++etime[mi] < (eangry[mi] ? 75 : 100)) return 0;
  etime[mi] = bb_rnd() & 63;
  if (by_ - py[p] < TILE * 5 / 4) {
    if (!clever && bb_rnd() < bb_by_ai(13, 38, 154)) face(1);
    return 0;
  }
  if (!clever) {
    if (bb_abs(px[p] - bx_) > 6 * TILE || bb_rnd() > 180) return 0;
  } else {
    col = CELL(bx_ + TILE / 2);
    row = CELL(by_) + 1; /* what it stands on */
    if (room_grid[row][col] == C_PLAT) {
      for (n = 4; n; --n)
        if (--row < ROOM_H &&
            (SOLID(room_grid[row][col - 1]) || SOLID(room_grid[row][col]) ||
             SOLID(room_grid[row][col + 1])))
          break;
      if (!n) return 0;
    }
  }
  do_act(mi, ACT_CROUCH, CROUCH_FRAMES);
  return 1;
}

static void walk(void) {
  static signed char dir;
  dir = edir[mi];
  if (!(turn & 3) && eground[mi] && ekind[mi] != E_CLEVER) {
    if (eledge[mi]) {
      --eledge[mi];
    } else if (body_edge(dir)) { /* it turns back, or walks on and off it */
      eledge[mi] = 8;
      if (bb_rnd() < 140) edir[mi] = dir = -dir;
    }
  }
  if (body_push(dir > 0 ? spd : -spd)) edir[mi] = -dir;
}

static void ghost(void) {
  int d = (spd * 7 + 5) / 10;
  if (body_push(edir[mi] > 0 ? d : -d)) edir[mi] = -edir[mi];
  by_ += edy[mi] > 0 ? d : -d;
  if (by_ < TILE) {
    by_ = TILE;
    edy[mi] = 1;
  } else if (by_ > (ROOM_H - 2) * TILE) {
    by_ = (ROOM_H - 2) * TILE;
    edy[mi] = -1;
  }
  if (round_no >= 5 && eangry[mi] && !ethrow_cd[mi]) {
    aim(p, 42);
    shot_add(SH_SPARK, aim_x, aim_y);
    ethrow_cd[mi] = 180;
  }
}

static void hop(void) {
  if (!eground[mi]) {
    walk();
  } else if (++etime[mi] >= (eangry[mi] ? 20 : 40)) {
    do_act(mi, ACT_CROUCH, CROUCH_FRAMES);
  }
}

/* The clever ones jump over a bubble on its way to them. */
static void dodge(void) {
  static unsigned char b;
  if (!eground[mi]) return;
  for (b = 0; b < bub_cap; ++b) {
    if (bstate[b] != B_FLY || bb_abs(by[b] - by_) >= 2 * TILE) continue;
    if ((unsigned int)(bdir[b] > 0 ? bx_ - bx[b] : bx[b] - bx_) >= 5 * TILE)
      continue;
    bvy_ = jump;
    eground[mi] = 0;
    return;
  }
}

static void update_monster(void) {
  static unsigned char act, kind;
  p = pactive[1] ? nearest_player() : 0;
  turn = tick + mi;
  act = eact[mi];
  kind = ekind[mi];
  if (round_no >= 4 && ethrow_cd[mi]) --ethrow_cd[mi];
  switch (act) {
  case ACT_NORMAL:
    if (!(turn & 7) && kind != E_GHOST && eground[mi] && !eangry[mi] &&
        in_mood())
      return;
    spd = speed[eangry[mi] ? kind + 5 : kind];
    if (kind == E_GHOST) {
      ghost();
      ex[mi] = bx_;
      ey[mi] = by_;
      return;
    }
    if (kind == E_HOP) {
      hop();
      break;
    }
    if (eground[mi] && leaps(kind == E_CLEVER)) return;
    if (
      kind ==
      E_CLEVER) { /* It goes after the dragon; is that below, on to the end of the ledge and off it. */
      if (!eground[mi]) {
        eledge[mi] = 1;
      } else if (!(turn & 7) && (eledge[mi] || py[p] - by_ < TILE * 3 / 2)) {
        eledge[mi] = 0;
        if (bb_abs(px[p] - bx_) > TILE / 2) face(1);
      }
      dodge();
    } else if (round_no >= 4 && eground[mi] && !ethrow_cd[mi] &&
               bb_abs(py[p] - by_) < TILE * 5 / 8 &&
               bb_abs(px[p] - bx_) < TILE * 25 / 2) {
      face(1);
      do_act(mi, ACT_WINDUP, WINDUP_FRAMES);
      ethrow_cd[mi] = 180;
      return;
    }
    walk();
    break;
  case ACT_SLEEP:
    if (bb_abs(px[p] - bx_) < 4 * TILE && bb_abs(py[p] - by_) < 3 * TILE)
      do_act(mi, ACT_GASP, GASP_FRAMES);
    else if (!--etime[mi])
      rest();
    return;
  case ACT_FLEE:
    if ((eground[mi] && body_edge(edir[mi])) ||
        body_push(edir[mi] > 0 ? FLEE_SPD : -FLEE_SPD))
      etime[mi] = 1;
    if (--etime[mi]) break;
    if (eteases[mi] && eteases[mi] < 3 && !eangry[mi])
      tease();
    else
      rest();
    break;
  case ACT_DANCE:
  case ACT_PLAY:
    if (!--etime[mi])
      rest();
    else if (eground[mi])
      bvy_ = PARTY_HOP;
    break;
  default:
    if (!--etime[mi]) act_now();
    return;
  }
  body_fall();
  ex[mi] = bx_;
  if (eground[mi] && bground_ && !bslide_) return; /* the rest is as it was */
  ey[mi] = by_;
  evy[mi] = bvy_;
  eground[mi] = bground_;
}

/* Now and then, when at least three have nothing better to do, they dance. */
static void party(void) {
  unsigned char i, n, twice;
  party_t = 50;
  for (twice = n = 0; twice < 2; ++twice) {
    for (i = 0; i < enemy_cap; ++i) {
      if (!ekind[i] || ekind[i] == E_GHOST || eact[i] || eangry[i]) continue;
      if (twice)
        do_act(i, ACT_DANCE, DANCE_FRAMES);
      else
        ++n;
    }
    if (n < 3) return;
  }
  party_t = 900 + bb_rnd();
}

/* What hurts must be on the dragon, not beside it: within half a tile. (At a whole one, as for a sweet, standing still
 * cost four hearts in forty seconds.) */
static unsigned char hurts(void) {
  p = body_dragon();
  if (p == NOBODY || (unsigned int)(px[p] - bx_ + TILE / 2) > TILE ||
      (unsigned int)(py[p] - by_ + TILE / 2) > TILE)
    return 0;
  player_hit(p);
  return 1;
}

static void update_monsters(void) {
  if (++room_timer == angry_frames) memset(eangry, 1, sizeof eangry);
  if (!--party_t) party();
  for (mi = 0; mi < enemy_cap; ++mi) {
    if (!ekind[mi]) continue;
    bx_ = ex[mi];
    by_ = ey[mi];
    bvy_ = evy[mi];
    update_monster();
    hurts();
  }
}

static void update_sweets(void) {
  unsigned char i;
  for (i = 0; i < MAX_SWEETS; ++i) {
    if (!sw_on[i]) continue;
    bx_ = sw_x[i];
    by_ = sw_y[i];
    bvy_ = sw_vy[i];
    body_fall();
    sw_x[i] = bx_;
    sw_y[i] = by_;
    sw_vy[i] = bvy_;
    p = body_dragon();
    if (p != NOBODY) {
      phat[p] = 1;
      add_score(p, 25 << sw_tier[i]);
      show_points(sw_x[i], sw_y[i], 25 << sw_tier[i], BB_WHITE);
      bb_sfx(SFX_YUM);
    } else if (++sw_time[i] < SWEET_LIFE) {
      continue;
    }
    sw_on[i] = 0;
    --sw_cnt;
  }
}

/* The next letter, in the other half of the room. */
void letter_add(int from) {
  if (let_on) return;
  let_on = letters + 1;
  let_home = ((bb_rnd() & 7) + (from < 13 * TILE ? 14 : 3)) << TSHIFT;
  let_y = TILE;
  let_rest = 250;
  bb_sfx(SFX_LETTER);
}

/* All four: every monster turns into a sweet, and a heart for everyone. */
static void whole_word(void) {
  unsigned char i;
  letters = room_timer = 0;
  treat = 1;
  add_score(p, 1000);
  hearts_for_all();
  pinvul[0] = pinvul[1] = TREAT_INVUL;
  memset(sh_on, SH_NONE, sizeof sh_on);
  sh_cnt = skull_on = 0;
  for (i = 0; i < enemy_cap; ++i) {
    if (!ekind[i]) continue;
    ekind[i] = E_NONE;
    sweet_add(ex[i], ey[i], 2);
  }
  for (i = 0; i < bub_cap; ++i) {
    if (bstate[i] != B_CAUGHT) continue;
    bstate[i] = B_NONE;
    sweet_add(bx[i], by[i], 2);
  }
  bb_sfx(SFX_WORD);
}

static void update_letter(void) {
  if (let_y < LETTER_FLOOR) {
    let_y += 18; /* 12 s for all of the room */
  } else if (!--let_rest) {
    let_on = 0;
    return;
  }
  bx_ = let_x = let_home + bb_sin(tick) * 2;
  by_ = let_y;
  p = body_dragon();
  if (p == NOBODY) return;
  let_on = 0;
  ++letters;
  add_score(p, 200);
  show_points(let_x, let_y, letters == 4 ? 1200 : 200, BB_YELLOW);
  if (letters == 4)
    whole_word();
  else
    bb_sfx(SFX_YUM);
  draw_hud();
}

static void update_shots(void) {
  unsigned char i;
  for (i = 0; i < MAX_SHOTS; ++i) {
    if (!sh_on[i]) continue;
    bx_ = sh_x[i] += sh_vx[i];
    by_ = sh_y[i] += sh_vy[i];
    if (!hurts() && ++sh_time[i] < 250 && bx_ >= TILE && bx_ <= RIGHT &&
        (unsigned int)by_ < ROOM_H * TILE)
      continue;
    sh_on[i] = SH_NONE;
    --sh_cnt;
  }
}

static void skull_spawn(void) {
  skull_on = 1;
  skull_x = 13 * TILE;
  skull_y = 2 * TILE;
  skull_age = 0;
}

static int skull_speed(void) {
  return 20 + skull_age / 30;
}

/* It flies through everything at the dragon, faster all the time. */
static void update_skull(void) {
  int v;
  if (skull_age < 5400) ++skull_age;
  v = skull_speed();
  bx_ = skull_x;
  by_ = skull_y;
  p = nearest_player();
  if (away(p) > (unsigned int)v) {
    aim(p, v);
    skull_x += aim_x;
    skull_y += aim_y;
  }
  hurts();
}

void enemies_update(void) {
  update_monsters();
  if (sw_cnt) update_sweets();
  if (room_timer == LETTER_AT) letter_add(px[!pactive[0]]);
  if (let_on) update_letter();
  if (sh_cnt) update_shots();
  if (skull_on)
    update_skull();
  else if (room_timer >= skull_frames)
    skull_spawn();
  else if (room_timer == hurry_frames) {
    call_out("HURRY UP!");
    bb_music(SONG_HURRY);
  }
}

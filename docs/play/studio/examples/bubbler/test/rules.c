/* Bubbler's rules (blip-spec's bubbler) played on the C64 game. */
#include <math.h>
#include "spec.h"

#define main game_main
#define int  short
#include "rooms.c"
#include "body.c"
#include "gang.c"
#include "player.c"
#include "bubble.c"
#include "enemies.c"
#include "main.c"
#undef int
#undef main

/* Two seconds here, or less when the C64's eight sprites run out: every bubble there is can be seen. */
const char *const own_way = "An empty bubble lasts nine seconds";

#define TRIES 1000
#define TURN 2 /* frames: whatever they do, a monster does it every other one */

static int move_start_x;
static int jump_start_y, jump_min_y;
static int bub_ref_idx, bub_ref_x, bub_ref_y;
static int forced_calm, god;
static double fastest;

/* A frame, with what the rules ask about it. */
static void step_frame(void) {
  static short x[MAX_ENEMIES], y[MAX_ENEMIES];
  static unsigned char on[MAX_ENEMIES];
  double v;
  int i;
  memcpy(x, ex, sizeof x);
  memcpy(y, ey, sizeof y);
  memcpy(on, eground, sizeof on);
  if (god) pinvul[0] = 250;
  frames(1);
  if (py[0] < jump_min_y) jump_min_y = py[0];
  for (i = 0; i < MAX_ENEMIES; ++i) {
    v = ekind[i] == E_GHOST ? hypot(ex[i] - x[i], ey[i] - y[i])
        : (on[i] && eground[i]) || ekind[i] == E_HOP
          ? abs(ex[i] - x[i])
          : 0; /* (a leap goes faster) */
    if (ekind[i] && v / TURN > fastest) fastest = v / TURN;
  }
}

static void steps(double secs) {
  int n = (int)lround(secs * 50.0);
  while (n-- > 0) step_frame();
}

/* A bubble that floats, with a monster in it or none. */
static unsigned char bubble_spawn_float(int x, int y, unsigned char mon) {
  unsigned char i = bubble_blow(0);
  if (i == MAX_BUBBLES) return i;
  bstate[i] = mon ? B_CAUGHT : B_FLOAT;
  bx[i] = x;
  by[i] = y;
  bmon[i] = mon;
  return i;
}

/* A shot at x tiles from the first dragon. */
static void put_shot(unsigned char kind, double x, int vx) {
  bx_ = px[0] + (int)lround(x * TILE);
  by_ = py[0];
  shot_add(kind, vx, 0);
}

/* How far off the nearest monster is, loose or in a bubble; 1 is a room's width and height. */
static double nearest_monster(void) {
  int i, off, least = 50 * TILE;
  for (i = 0; i < MAX_ENEMIES; ++i)
    if (ekind[i] && (off = abs(ex[i] - px[0]) + abs(ey[i] - py[0])) < least)
      least = off;
  for (i = 0; i < MAX_BUBBLES; ++i)
    if (bstate[i] == B_CAUGHT &&
        (off = abs(bx[i] - px[0]) + abs(by[i] - py[0])) < least)
      least = off;
  return least / (50.0 * TILE);
}

/* The way the first dragon slides: it is on a slope of that kind. */
static int slid(void) {
  bx_ = px[0];
  by_ = py[0];
  bvy_ = pvy[0];
  body_fall();
  return bslide_;
}

/* It throws nothing and has no moods. */
static void calm(unsigned char i) {
  ethrow_cd[i] = 255;
  erest[i] = 255;
}

static void clear_for_test(void) {
  ready_t = 0;
  enemies_clear();
  bubbles_clear();
  room_had_monsters = 0;
  fastest = 0;
  forced_calm = 0;
  party_t = 60000u;
  stage = PLAN_NONE; /* and makes no plans */
  gang_t = 60000u;
}

static int doing(unsigned char act) {
  int i, n = 0;
  for (i = 0; i < MAX_ENEMIES; ++i) n += ekind[i] && eact[i] == act;
  return n;
}

/* One with this part in the plan; 0: with any. */
static int with_part(unsigned char part) {
  int i;
  for (i = 0; i < MAX_ENEMIES; ++i)
    if (ekind[i] && (part ? epart[i] == part : epart[i])) return i;
  broken("nobody has that part");
  return 0;
}

/* The first dragon stands in this cell of the monsters' map. */
static void stand(unsigned char cell) {
  px[0] = cell % WIDE * TILE;
  py[0] = (TOP + 4 * (cell / WIDE - 1) - 1) * TILE;
  pvy[0] = 0;
  pground[0] = 1;
}

/* The way to the dragon, worked out at once. */
static void find_dragon(void) {
  prey = 0;
  prey_cell = goal[DRAGON] = cell_of_body(px[0], py[0]);
  ai_map_clear(map);
  ai_map_goal(map, goal[DRAGON]);
  ai_map_flood(map, CELLS);
}

/* A dragon on a floor with three ways out, and walkers seven to fourteen steps off. */
static void friends_about(void) {
  int cell, ways, level = bb_ai_level, n = 0;
  clear_for_test();
  bb_ai_level = BB_SHARP;
  for (cell = CELLS - WIDE;; --cell) { /* the lowest floor is the longest */
    if (cell < WIDE) broken("no place with three ways out");
    if (!(shut[cell] & AI_FLOOR)) continue;
    goal[DRAGON] = cell;
    for (lure = 0, ways = 0, job = LEFT_OF; job <= OVER; ++job)
      ways += post() != 0;
    if (ways == 3) break;
  }
  bb_ai_level = level;
  stand(cell);
  find_dragon();
  for (cell = WIDE; cell < CELLS; ++cell) {
    if (!(shut[cell] & AI_FLOOR) || map->steps[cell] < 7 ||
        map->steps[cell] > 14 || n++ % 4)
      continue;
    calm(enemy_add(E_WALK, cell % WIDE * TILE,
                   (TOP + 4 * (cell / WIDE - 1) - 1) * TILE));
  }
}

/* On to the moment when they whisper about closing in, or about a lure. */
static void plan(unsigned char a_lure) {
  int n;
  for (n = 0; n < 5000; ++n) {
    if (!stage) gang_t = 1;
    lures = a_lure ? 255 : 0;
    step_frame();
    if (stage != PLAN_WHISPER) continue;
    if (lure == a_lure) return;
    gang_over(ACT_NORMAL);
    for (n = 0; n < MAX_ENEMIES; ++n) eact[n] = ACT_NORMAL;
  }
  broken("they do not make that plan");
}

static void until(unsigned char now) {
  int n;
  for (n = 0; stage != now; ++n) {
    if (n == 2000) broken("the plan does not get that far");
    step_frame();
  }
}

/* How many ways between two places of this room, of many, a monster does not find in half a minute. */
static int ways_lost(void) {
  int from, i, n, dragon, lost = 0;
  for (dragon = WIDE; dragon < CELLS; dragon += 7) {
    if (!(shut[dragon] & AI_FLOOR) ||
        room_grid[TOP + 4 * (dragon / WIDE - 1)][dragon % WIDE] == C_TRAP)
      continue; /* (nobody waits on a trapdoor) */
    for (from = WIDE; from < CELLS;) {
      clear_for_test();
      stand(dragon);
      find_dragon();
      for (n = 0; from < CELLS && n < MAX_ENEMIES; from += 3) {
        if (!(shut[from] & AI_FLOOR)) continue;
        if (map->steps[from] >= AI_FAR) {
          ++lost;
          continue;
        }
        i = enemy_add(E_WALK, from % WIDE * TILE,
                      (TOP + 4 * (from / WIDE - 1) - 1) * TILE);
        enlist(i, BEHIND);
        ++n;
      }
      stage = PLAN_RUSH;
      for (i = 0; i < 1500; ++i) {
        gang_t = room_timer = 1;
        stand(dragon);
        pinvul[0] = 250;
        frames(1);
      }
      for (i = 0; i < MAX_ENEMIES; ++i)
        lost += ekind[i] && steps_off(i, DRAGON) > 1;
    }
  }
  return lost;
}

void spec_start(void) {
  tap(1, BB_FIRE);
  if (gstate != ST_PLAY) frames(2);
  clear_for_test();
  move_start_x = px[0];
  jump_start_y = jump_min_y = py[0];
  bub_ref_idx = 0;
  bub_ref_x = px[0];
  bub_ref_y = py[0];
}

void spec_wait(double secs) {
  steps(secs);
}

/* Two walkers beside each other, in the mood for anything. */
static void two_meet(void) {
  int i;
  clear_for_test();
  for (i = 0; i < 2; ++i) {
    enemy_add(E_WALK, 5 * TILE + i * TILE * 3 / 2, 22 * TILE);
    calm(i);
    erest[i] = emood[i] = 0;
  }
}

/* Of many meetings, how many end in play: in a hundred. */
static double meetings(void) {
  int i, n = 0;
  for (i = 0; i < TRIES; ++i) {
    two_meet();
    frames(8);
    n += doing(ACT_PLAY) == 2;
  }
  return 100.0 * n / TRIES;
}

static unsigned char spawn_ahead(unsigned char kind, double tiles) {
  int x = px[0] + (int)lround(tiles * TILE);
  unsigned char idx;
  if (x > (ROOM_W - 2) * TILE) x = (ROOM_W - 2) * TILE;
  clear_for_test();
  idx = enemy_add(kind, x, py[0]);
  if (idx < MAX_ENEMIES) {
    edir[idx] = 1;
    calm(idx);
  }
  return idx;
}

/* How often a monster that goes away from the dragon turns to it when it makes up its mind, in a hundred. */
static double toward(unsigned char kind) {
  int i, turned = 0;
  p = 0;
  mi = spawn_ahead(kind, 8);
  bx_ = ex[mi];
  by_ = ey[mi];
  for (i = 0; i < TRIES; ++i) {
    edir[mi] = 1;
    etime[mi] = 250;
    eact[mi] = ACT_CROUCH;
    if (kind == E_HOP)
      act_now();
    else
      leaps();
    turned += edir[mi] < 0;
  }
  enemies_clear();
  return 100.0 * turned / TRIES;
}

int spec_given(const char *words, double v) {
  int r, c;
  unsigned char idx;

  if (IS("round")) {
    round_no = (unsigned char)v;
    start_round();
    ready_t = 0;
    jump_start_y = jump_min_y = py[0];
    move_start_x = px[0];
  } else if (IS("its toys are home")) {
    start_round();
    ready_t = 0;
    pinvul[0] = 0;
  } else if (IS("tile")) {
    clear_for_test();
    px[0] = (int)lround(v * TILE);
    move_start_x = px[0];
  } else if (IS("on a slope down to the right")) {
    clear_for_test();
    for (r = 0; r < ROOM_H; ++r) {
      for (c = 0; c < ROOM_W; ++c) {
        if (room_grid[r][c] == C_SLOPE_R) {
          px[0] = c << TSHIFT;
          py[0] = (r - 1) << TSHIFT;
          pvy[0] = 0;
          pground[0] = 1;
          return 1;
        }
      }
    }
    broken("no slope down to the right in this room");
  } else if (IS("on a trapdoor")) {
    clear_for_test();
    if (trap_count == 0) broken("no trapdoor in this room");
    px[0] = (int)trap_c0[0] << TSHIFT;
    py[0] = (int)(trap_row[0] - 1) << TSHIFT;
    pvy[0] = 0;
    pground[0] = 1;
  } else if (IS("pins just down")) {
    clear_for_test();
    pin_timer = 0;
  } else if (IS("walker ahead")) {
    spawn_ahead(E_WALK, v);
  } else if (IS("hopper ahead")) {
    idx = spawn_ahead(E_HOP, v);
    if (idx < MAX_ENEMIES) etime[idx] = 0;
  } else if (IS("ghost ahead")) {
    spawn_ahead(E_GHOST, v);
    forced_calm = 0;
  } else if (IS("calm ghost ahead")) {
    spawn_ahead(E_GHOST, v);
    forced_calm = 1;
  } else if (IS("clever ahead")) {
    spawn_ahead(E_CLEVER, v);
  } else if (IS("cheeky walker ahead")) {
    idx = spawn_ahead(E_WALK, v);
    if (idx < MAX_ENEMIES) {
      emood[idx] = MOOD_CHEEKY;
      erest[idx] = 0;
    }
  } else if (IS("sleeper ahead")) {
    idx = spawn_ahead(E_WALK, v);
    if (idx < MAX_ENEMIES) {
      do_act(idx, ACT_SLEEP, 250);
    }
  } else if (IS("clever on the ledge above")) {
    clear_for_test();
    enemy_add(E_CLEVER, 2 * TILE, 14 * TILE);
  } else if (IS("two about to meet")) {
    two_meet();
  } else if (IS("friends about")) {
    friends_about();
    god = 1;
  } else if (IS("flock")) {
    clear_for_test();
    idx = enemy_add(E_WALK, 10 * TILE, 22 * TILE);
    if (idx < MAX_ENEMIES) calm(idx);
    idx = enemy_add(E_WALK, 12 * TILE, 22 * TILE);
    if (idx < MAX_ENEMIES) calm(idx);
    idx = enemy_add(E_WALK, 14 * TILE, 22 * TILE);
    if (idx < MAX_ENEMIES) calm(idx);
  } else if (IS("floating bubble")) {
    clear_for_test();
    idx = bubble_spawn_float(10 * TILE, 18 * TILE, E_NONE);
    bub_ref_idx = idx;
    bub_ref_y = by[idx];
  } else if (IS("floating catch")) {
    clear_for_test();
    idx = bubble_spawn_float(10 * TILE, 18 * TILE, E_WALK);
    bub_ref_idx = idx;
    bub_ref_y = by[idx];
  } else if (IS("bubble near the ceiling")) {
    clear_for_test();
    /* (an empty one is gone before it is there) */
    idx = bubble_spawn_float(3 * TILE, 2 * TILE, E_WALK);
    bub_ref_idx = idx;
    bub_ref_y = by[idx];
  } else if (IS("bubble below")) {
    clear_for_test();
    px[0] = 5 * TILE;
    py[0] = 2 * TILE;
    pvy[0] = 0;
    pground[0] = 0;
    idx = bubble_spawn_float(5 * TILE, 4 * TILE + (TILE >> 1), E_NONE);
    bub_ref_idx = idx;
  } else if (IS("hat")) {
    phat[0] = (v != 0.0) ? 1 : 0;
  } else if (IS("sweet ahead")) {
    clear_for_test();
    sweet_add(px[0] + (int)lround(v * TILE), py[0], 1);
    sw_vy[0] = 0;
  } else if (IS("dragon cannot be hurt")) {
    god = 1;
  } else if (IS("rock coming")) {
    clear_for_test();
    put_shot(SH_ROCK, v, -55);
  } else if (IS("seconds gone")) {
    room_timer = (unsigned int)lround(v * 50.0);
  } else if (IS("letters")) {
    letters = (unsigned char)v;
  } else if (IS("hearts")) {
    phearts[0] = (unsigned char)v;
  } else if (IS("score")) {
    pscore[0] = (unsigned int)lround(v / 10.0);
  } else {
    return 0;
  }
  return 1;
}

int spec_when(const char *words, double v) {
  int i, n = (int)lround(v);
  unsigned char idx, saved_cell;
  int col, row;

  if (IS("right")) {
    move_start_x = px[0];
    hold(1, BB_RIGHT);
    steps(v);
    hold(1, 0);
  } else if (IS("jump")) {
    jump_start_y = py[0];
    jump_min_y = py[0];
    tap(1, BB_UP);
    if (py[0] < jump_min_y) jump_min_y = py[0];
  } else if (IS("blow")) {
    bub_ref_x = px[0];
    tap(1, BB_FIRE);
    for (i = MAX_BUBBLES - 1; i >= 0; --i) {
      if (bstate[i] != B_NONE) {
        bub_ref_idx = i;
        break;
      }
    }
  } else if (IS("fall holding jump")) {
    hold(1, BB_UP);
    steps(v);
    hold(1, 0);
  } else if (IS("fall")) {
    hold(1, 0);
    steps(v);
  } else if (IS("pop caught") || IS("pop empty")) {
    bubbles_clear();
    for (i = 0; i < MAX_SWEETS; ++i) sw_on[i] = 0;
    idx = MAX_BUBBLES;
    for (i = 0; i < n; ++i) {
      unsigned char b = bubble_spawn_float(
        (px[0] < 13 * TILE ? 8 : 18) * TILE + i * (TILE >> 1), 12 * TILE,
        IS("pop caught") ? E_WALK : E_NONE);
      if (idx == MAX_BUBBLES) idx = b;
    }
    if (idx < MAX_BUBBLES) bubble_pop(idx, 0);
  } else if (IS("eat sweet")) {
    for (i = 0; i < MAX_SWEETS; ++i) sw_on[i] = 0;
    sweet_add(px[0], py[0], (unsigned char)n);
    sw_vy[0] = 0;
    frames(1);
  } else if (IS("catch letter")) {
    letter_add(px[0]);
    let_home = px[0];
    let_y = py[0];
    frames(1);
  } else if (IS("it wants to leap")) {
    for (i = 0; i < MAX_ENEMIES; ++i) {
      if (ekind[i] == E_HOP) do_act(i, ACT_CROUCH, CROUCH_FRAMES);
    }
  } else if (IS("it wants to throw")) {
    for (i = 0; i < MAX_ENEMIES; ++i) {
      if (ekind[i] == E_GHOST && !forced_calm) eangry[i] = 1;
      ethrow_cd[i] = 0;
    }
  } else if (IS("come near")) {
    for (i = 0; i < MAX_ENEMIES; ++i) {
      if (ekind[i] != E_NONE) {
        px[0] = ex[i] - 2 * TILE;
        py[0] = ey[i];
        break;
      }
    }
  } else if (IS("they play")) {
    while (!doing(ACT_PLAY)) {
      two_meet();
      frames(8);
    }
  } else if (IS("dance begins")) {
    for (i = 0; i < MAX_ENEMIES; ++i) {
      if (ekind[i] != E_NONE) do_act(i, ACT_DANCE, DANCE_FRAMES);
    }
  } else if (IS("catch a dancer")) {
    for (i = 0; i < MAX_ENEMIES; ++i) {
      if (ekind[i] != E_NONE && eact[i] == ACT_DANCE) {
        idx = bubble_blow(0);
        if (idx < MAX_BUBBLES) {
          bx[idx] = ex[i] - 64;
          by[idx] = ey[i];
          bdir[idx] = 1;
        }
        frames(1);
        break;
      }
    }
  } else if (IS("they plan to close in")) {
    plan(0);
  } else if (IS("they plan a lure")) {
    plan(1);
  } else if (IS("they whistle")) {
    until(PLAN_WHISTLE);
  } else if (IS("catch a sneak")) {
    idx = with_part(0);
    bmon[bubble_spawn_float(ex[idx], ey[idx], ekind[idx])] = ekind[idx];
    enemy_caught(idx);
  } else if (IS("one of them touches the dragon")) {
    idx = with_part(0);
    px[0] = ex[idx];
    py[0] = ey[idx];
    pvy[0] = evy[idx]; /* it may be in the air */
    god = pinvul[0] = 0;
    frames(TURN);
  } else if (IS("the bait teases")) {
    until(PLAN_SNEAK);
    for (i = 0; bait != ACT_TEASE; ++i) {
      if (i == 1000) broken("the bait does not come");
      step_frame();
    }
  } else if (IS("come near the bait")) {
    idx = with_part(BAIT);
    px[0] = ex[idx] + (ex[idx] < px[0] ? 3 : -3) * TILE;
    py[0] = ey[idx];
  } else if (IS("go where it leads")) {
    stand(spot);
    frames(6);
  } else if (IS("touch walker") || IS("walker this far off")) {
    idx = enemy_add(
      E_WALK, px[0] + (IS("touch walker") ? 0 : (int)lround(v * TILE)), py[0]);
    if (idx < MAX_ENEMIES) do_act(idx, ACT_SLEEP, 250);
    frames(TURN);
    if (idx < MAX_ENEMIES) ekind[idx] = E_NONE;
  } else if (IS("touch rock") || IS("rock this far off")) {
    put_shot(SH_ROCK, IS("touch rock") ? 0 : v, 0);
    frames(1);
    sh_on[0] = SH_NONE;
    sh_cnt = 0;
  } else if (IS("touch spark")) {
    put_shot(SH_SPARK, 0, 0);
    frames(1);
  } else if (IS("touch skull")) {
    skull_spawn();
    skull_x = px[0];
    skull_y = py[0];
    frames(1);
    skull_on = 0;
  } else if (IS("touch pins")) {
    col = (px[0] + (TILE >> 1)) >> TSHIFT;
    row = (py[0] + (TILE >> 1)) >> TSHIFT;
    saved_cell = room_grid[row][col];
    room_grid[row][col] = C_PINS;
    pin_timer = PIN_UP_AT + 5;
    frames(1);
    room_grid[row][col] = saved_cell;
  } else if (IS("clear the room")) {
    enemies_clear();
    bubbles_clear();
    room_had_monsters = 1;
    frames(1);
  } else if (IS("press")) {
    tap(1, BB_FIRE);
  } else if (IS("second dragon joins")) {
    tap(2, BB_FIRE);
  } else {
    return 0;
  }
  return 1;
}

const char *spec_place(int row, int column) {
  static unsigned char room[1000];
  if (row < 1 || row > ROOM_H || column < 1 || column > ROOM_W)
    return "nothing";
  bb_room_get(round_no, room);
  switch (cell_at(room[(row - 1 + ROOM_OY) * 40 + column - 1])) {
  case C_PLAT:
    return row == 1 || row == ROOM_H || column == 1 || column == ROOM_W
             ? "wall"
             : "platform";
  case C_SLOPE_L:
    return "slope down to the left";
  case C_SLOPE_R:
    return "slope down to the right";
  case C_TRAP:
    return "trapdoor";
  case C_PINS:
    return "pins";
  case C_WTOP:
    return "waterfall's top";
  case C_WATER:
    return "waterfall";
  case C_P1:
    return "first dragon";
  case C_P2:
    return "second dragon";
  case C_WALK:
    return "walker";
  case C_HOP:
    return "hopper";
  case C_GHOST:
    return "ghost";
  case C_CLEVER:
    return "clever";
  default:
    return "nothing";
  }
}

int spec_fact(const char *words, double *v) {
  int i, n, r;

  if (IS("letters")) {
    *v = letters;
  } else if (IS("letters afloat")) {
    *v = let_on != 0;
  } else if (IS("hearts")) {
    *v = phearts[0];
  } else if (IS("hat")) {
    *v = phat[0] ? 1.0 : 0.0;
  } else if (IS("score")) {
    *v = (double)pscore[0] * 10.0;
  } else if (IS("seconds until you are touched standing still")) {
    int t, all = 0, try;
    for (try = 0; try < 100; ++try) {
      start_round();
      ready_t = pinvul[0] = 0;
      phat[0] = 1;
      phearts[0] = 5;
      for (t = 0; t < 3000 && phat[0] && phearts[0] == 5 && gstate == ST_PLAY;
           ++t, ++all)
        frames(1);
    }
    *v = all / 50.0 / 100.0;
  } else if (IS("nearest monster, share away")) {
    *v = nearest_monster();
  } else if (IS("round")) {
    *v = round_no;
  } else if (IS("went")) {
    *v = (double)(px[0] - move_start_x) / (double)TILE;
  } else if (IS("jumped")) {
    *v = (double)(jump_start_y - jump_min_y) / (double)TILE;
  } else if (IS("up")) {
    *v = (double)(22 * TILE - py[0]) / (double)TILE;
  } else if (IS("slides")) {
    *v = slid();
  } else if (IS("trapdoor open")) {
    *v = (trap_count > 0 && trap_st[0] == 2) ? 1.0 : 0.0;
  } else if (IS("pins show")) {
    *v = pins_showing() ? 1.0 : 0.0;
  } else if (IS("pins up")) {
    *v = pins_up() ? 1.0 : 0.0;
  } else if (IS("bubble went")) {
    *v = fabs((double)(bx[bub_ref_idx] - bub_ref_x)) / (double)TILE;
  } else if (IS("bubble floats")) {
    *v = (bstate[bub_ref_idx] == B_FLOAT || bstate[bub_ref_idx] == B_CAUGHT)
           ? 1.0
           : 0.0;
  } else if (IS("bubbles")) {
    for (n = i = 0; i < MAX_BUBBLES; ++i)
      if (bstate[i] != B_NONE) ++n;
    *v = n;
  } else if (IS("caught")) {
    for (n = i = 0; i < MAX_BUBBLES; ++i)
      if (bstate[i] == B_CAUGHT) ++n;
    *v = n;
  } else if (IS("bubble rose")) {
    *v = (double)(bub_ref_y - by[bub_ref_idx]) / (double)TILE;
  } else if (IS("bubble tile")) {
    *v = (double)bx[bub_ref_idx] / (double)TILE;
  } else if (IS("goes up")) {
    *v = (pvy[0] < 0) ? 1.0 : 0.0;
  } else if (IS("sweets")) {
    for (n = i = 0; i < MAX_SWEETS; ++i)
      if (sw_on[i]) ++n;
    *v = n;
  } else if (IS("best sweet")) {
    for (n = i = 0; i < MAX_SWEETS; ++i)
      if (sw_on[i] && sw_tier[i] > n) n = sw_tier[i];
    *v = n;
  } else if (IS("angry monsters")) {
    for (n = i = 0; i < MAX_ENEMIES; ++i)
      if (ekind[i] != E_NONE && eangry[i]) ++n;
    *v = n;
  } else if (IS("fastest")) {
    *v = fastest * 50.0 / (double)TILE;
  } else if (IS("leaps") || IS("jumps the bubble")) {
    for (n = i = 0; i < MAX_ENEMIES; ++i) n += ekind[i] && !eground[i];
    *v = n > 0;
  } else if (IS("shots")) {
    for (n = i = 0; i < MAX_SHOTS; ++i)
      if (sh_on[i] != SH_NONE) ++n;
    *v = n;
  } else if (IS("teases")) {
    *v = doing(ACT_TEASE) > 0 || (stage == PLAN_SNEAK && bait == ACT_TEASE);
  } else if (IS("runs off")) {
    *v = doing(ACT_FLEE) > 0 || (stage == PLAN_SNEAK && bait == ACT_FLEE);
  } else if (IS("sleeps")) {
    *v = doing(ACT_SLEEP) > 0;
  } else if (IS("gasps")) {
    *v = doing(ACT_GASP) > 0;
  } else if (IS("playing")) {
    *v = doing(ACT_PLAY);
  } else if (IS("whispers")) {
    *v = stage == PLAN_WHISPER && doing(ACT_GANG);
  } else if (IS("sneaks")) {
    *v = stage == PLAN_SNEAK && doing(ACT_GANG);
  } else if (IS("whistles")) {
    *v = stage == PLAN_WHISTLE && doing(ACT_GANG);
  } else if (IS("come")) {
    *v = stage == PLAN_RUSH && doing(ACT_GANG);
  } else if (IS("cheers")) {
    *v = doing(ACT_CHEER) > 0;
  } else if (IS("sulks")) {
    *v = doing(ACT_SULK) > 0;
  } else if (IS("ways out held")) {
    for (n = 0, r = LEFT_OF; r <= OVER; ++r) {
      for (i = 0; i < MAX_ENEMIES && !(ekind[i] && epart[i] == r); ++i) {
      }
      n += i < MAX_ENEMIES;
    }
    *v = n;
  } else if (IS("rest after a plan")) {
    stage = PLAN_RUSH;
    gang_over(ACT_CHEER);
    *v = gang_t / 50.0;
  } else if (IS("ways lost")) {
    *v = ways_lost();
  } else if (IS("meetings that end in play, in a hundred")) {
    *v = meetings();
  } else if (IS("clever is level with the dragon")) {
    *v = abs(ey[0] - py[0]) < TILE;
  } else if (IS("music hurries")) {
    *v = bb_hurry_by != 0;
  } else if (IS("tunes")) {
    unsigned int heard = 0;
    for (int i = 1; i <= 14; ++i) heard |= 1u << room_tune[i];
    *v = __builtin_popcount(heard);
  } else if (IS("rooms with the tune of the room before")) {
    *v = 0;
    for (int i = 2; i <= 14; ++i) *v += room_tune[i] == room_tune[i - 1];
  } else if (IS("dancers")) {
    *v = doing(ACT_DANCE);
  } else if (IS("tile")) {
    *v = (double)px[0] / (double)TILE;
  } else if (IS("falls")) {
    *v = pdying[0] > 0 ? 1.0 : 0.0;
  } else if (IS("angry after")) {
    *v = (double)angry_frames / 50.0;
  } else if (IS("skull after")) {
    *v = (double)skull_frames / 50.0;
  } else if (IS("skull speed")) {
    *v = (double)skull_speed() * 50.0 / (double)TILE;
  } else if (IS("skull is at the dragon")) {
    *v =
      (skull_on && abs(skull_x - px[0]) < TILE && abs(skull_y - py[0]) < TILE)
        ? 1.0
        : 0.0;
  } else if (IS("pace")) {
    *v = (double)round_pace(round_no) / 100.0;
  } else if (IS("leaps toward the dragon in a hundred")) {
    *v = toward(E_HOP);
  } else if (IS("walks turned toward the dragon in a hundred")) {
    *v = toward(E_WALK);
  } else if (IS("a catch lasts")) {
    *v = (double)catch_frames / 50.0;
  } else if (IS("won")) {
    *v = (gstate == ST_WON) ? 1.0 : 0.0;
  } else if (IS("game over")) {
    *v = (gstate == ST_CONTINUE) ? 1.0 : 0.0;
  } else if (IS("dragons")) {
    *v = (pactive[0] ? 1 : 0) + (pactive[1] ? 1 : 0);
  } else if (IS("second hearts")) {
    *v = phearts[1];
  } else {
    return 0;
  }
  return 1;
}

/* gang.c - the plushies' plans. Now and then a few of them put their heads together. Then either each goes to a way out of
 * where the dragon is, and when all are there they whistle and close in; or one of them teases the dragon and runs off to a
 * spot whose ways out its friends hold already. What worked on this player they do more often.
 *
 * Finding ways, following ways out and sharing the posts are blip-ai's. The maps are worked out one after another,
 * a few cells a frame: the posts move with the dragon, a second behind it. The clever ones use the map to the dragon, too. */
#include "bubbler.h"
#include <string.h>

/* The room as they know it: its columns on five floors, whose rows are four apart in every room, and a wall round it. */
#define WIDE   ROOM_W
#define FLOORS 5
#define TOP    7 /* the first floor's row */
#define CELLS  ((FLOORS + 2) * WIDE)
#define shut                                                                   \
  (BB_SPARE_2 + ROOM_H * ROOM_STRIDE) /* the ways, as blip-ai has them */

/* The way to the dragon, to its left, to its right, and over it; and one that is being worked out. */
enum { DRAGON, LEFT_OF, RIGHT_OF, OVER, NEXT, MAPS };
static AiMap map[MAPS];
static unsigned char goal[NEXT]; /* where they lead; 0: nowhere */
static unsigned char job, to, thought;
static unsigned char next_steps[CELLS];

/* What a monster does in the plan: it goes to LEFT_OF, RIGHT_OF or OVER, or */
enum { BEHIND = NEXT, BAIT };
unsigned char epart[MAX_ENEMIES];
static signed char eleap[MAX_ENEMIES];
static unsigned char ecell[MAX_ENEMIES], eway[MAX_ENEMIES];

unsigned char stage;
unsigned int gang_t;             /* how long the stage has been */
static unsigned char size, lure; /* how many they are; is it a lure? */
unsigned char bait; /* what the bait does: ACT_NORMAL, ACT_TEASE or ACT_FLEE */
static unsigned char spot,
  back; /* the bait runs there; the way there is in the map of the side that it comes from */
static unsigned char pace;   /* how fast they sneak */
static unsigned char chased; /* a clever one has asked the way */
static unsigned char bored; /* how long the dragon has not cared for the bait */
static unsigned char prey, prey_cell; /* which dragon, and where it is */
static int prey_x, prey_y;
static unsigned char lures =
  64; /* how often it is a lure: what worked they do more often */

#define WHISPER_FRAMES 60
#define SNEAK_FRAMES   450
#define WHISTLE_FRAMES 30
#define RUSH_FRAMES    200
#define EARSHOT        5    /* nobody whispers nearer than this */
#define FAR            24   /* or farther */
#define HEARD          14   /* so far off the whistle calls others */
#define LEAD (9 * TILE / 2) /* the bait lets the dragon come so near */

static unsigned char stands(unsigned char c, unsigned char r) {
  c = room_grid[r][c];
  return c == C_PLAT || c == C_TRAP;
}

/* The slope in the n cells from row r down, as in `shut`. */
static unsigned char slope(unsigned char c, unsigned char r, unsigned char n) {
  static const unsigned char *cell;
  for (cell = &room_grid[r][c]; n; --n, cell += ROOM_STRIDE) {
    if (*cell == C_SLOPE_L) return AI_RISE_RIGHT;
    if (*cell == C_SLOPE_R) return AI_RISE_LEFT;
  }
  return 0;
}

/* The room as blip-ai is to see it. A slope's tiles are in the cells that one is in who stands on them: a floor's row and
 * the three above it. */
void gang_room(void) {
  static unsigned char c, r, i, cell;
  memset(shut, 1, CELLS);
  for (i = WIDE + 1, r = TOP; r < ROOM_H; r += 4, i += 2)
    for (c = 1; c < WIDE - 1; ++c, ++i) {
      cell = slope(c, r - 3, 4);
      if (stands(c, r) || slope(c, r, 1)) {
        cell |=
          room_grid[r][c] == C_TRAP ? AI_FLOOR : AI_FLOOR | AI_SHUT(AI_DOWN);
        /* no jumping up a waterfall, nor from a slope: it slides off */
        if (slope(c, r, 1) || IN_WATER(room_grid[r - 1][c]))
          cell |= AI_SHUT(AI_UP);
      } else if (cell && !slope(c, r - 3, 1)) {
        cell |= AI_SHUT(AI_UP);
      }
      shut[i] = cell;
    }
  ai_floors(shut, CELLS, WIDE);
  for (i = 0; i < MAPS; ++i) {
    map[i].walls = shut;
    map[i].steps = i == NEXT ? next_steps : BB_SPARE + (unsigned int)i * CELLS;
    map[i].queue = (ai_word *)(BB_SPARE + NEXT * CELLS);
    map[i].cells = CELLS;
    map[i].wide = WIDE;
  }
  memset(epart, 0, sizeof epart);
  memset(goal, 0, sizeof goal);
  stage = to = 0;
  gang_t = bb_by_ai(225, 100, 76) * 2;
}

/* The cell that a body is in. */
static unsigned char __fastcall__ cell_of_body(int x, int y) {
  static const unsigned char floor[] = {WIDE,     WIDE,     2 * WIDE, 3 * WIDE,
                                        4 * WIDE, 5 * WIDE, 5 * WIDE, 5 * WIDE};
  return floor[(unsigned char)(CELL(y) + 1) >> 2] + CELL(x + TILE / 2);
}

static unsigned char __fastcall__ steps_off(unsigned char i, unsigned char m) {
  return map[m].steps[cell_of_body(ex[i], ey[i])];
}

/* The nearest to the dragon of those who have nothing better to do, or MAX_ENEMIES. */
static unsigned char nearest(unsigned char least, unsigned char most) {
  static unsigned char i, n, who;
  who = MAX_ENEMIES;
  for (i = 0; i < enemy_cap; ++i) {
    if (!ekind[i] || ekind[i] == E_GHOST || eact[i] || !eground[i]) continue;
    n = steps_off(i, DRAGON);
    if (n < least || n > most) continue;
    most = n;
    who = i;
  }
  return who;
}

static void enlist(unsigned char i, unsigned char part) {
  if (i == MAX_ENEMIES) return;
  if (!epart[i]) ++size;
  epart[i] = part;
  eleap[i] = ecell[i] = 0;
  do_act(i, ACT_GANG, 0);
}

/* The plan has ended, and this is how they take it. */
void gang_over(unsigned char mood) {
  static unsigned char i;
  if (!stage) return;
  if (mood == ACT_CHEER) lures += lure ? (255 - lures) >> 2 : -(lures >> 2);
  for (i = 0; i < enemy_cap; ++i) {
    if (!epart[i]) continue;
    epart[i] = 0;
    do_act(i, mood, mood == ACT_GASP ? GASP_FRAMES : 60);
  }
  stage = PLAN_NONE;
  gang_t = bb_by_ai(225, 75, 38) * 2 + bb_rnd() % 100;
}

static void begin(unsigned char now) {
  stage = now;
  gang_t = 0;
}

/* They put their heads together: over a new plan, or because the old one does not work. */
static void whisper(void) {
  begin(PLAN_WHISPER);
  job = to = thought = 0;
  bb_sfx(SFX_WHISPER);
}

static void close_in(void) {
  lure = back = 0;
  whisper();
}

/* One of them is caught. CHILL ones scatter; the others find somebody to take its place. */
void gang_caught(unsigned char i) {
  static unsigned char part;
  part = epart[i];
  epart[i] = 0;
  --size;
  if (stage < PLAN_WHISTLE) {
    if (bb_ai_level) enlist(nearest(EARSHOT, FAR), part);
    if (!bb_ai_level || size < 2) {
      gang_over(ACT_GASP);
    } else if (part == BAIT) {
      close_in();
    }
  } else if (!size) {
    gang_over(ACT_GASP);
  }
}

/* Where to wait at a way out: along the floor as far as the dragon runs in a second, or on the floor above. */
static unsigned char post(void) {
  static const unsigned char way[] = {AI_STAY, AI_LEFT, AI_RIGHT, AI_UP};
  static unsigned char n, end, from, cell;
  if (!job) return prey_cell;
  if (job == back) return spot;
  if (job == OVER && !bb_ai_level) return 0; /* CHILL ones leave it the jump */
  from = lure ? spot : goal[DRAGON];
  n = job == OVER ? 1 : 5;
  for (end = n + 3; n < end; ++n) {
    cell = ai_out(map, from, way[job], n);
    if (cell == from) break;
    if (shut[cell] & AI_FLOOR) return cell;
  }
  return 0;
}

static void think(void) {
  static ai_byte *was;
  if (to) {
    if (!ai_map_flood(&map[NEXT], 8)) return;
    was = map[job].steps;
    map[job].steps = map[NEXT].steps;
    map[NEXT].steps = was;
    goal[job] = to;
    to = 0;
  } else {
    to = post();
    if (to && to != goal[job]) {
      ai_map_clear(&map[NEXT]);
      ai_map_goal(&map[NEXT], to);
      return;
    }
    goal[job] = to;
    to = 0;
  }
  ++thought;
  if (++job == NEXT || stage < PLAN_WHISPER || stage == PLAN_RUSH) job = 0;
}

/* The nearest of them with room to run on its side is the bait. Its spot is along the dragon's floor. */
static unsigned char find_bait(void) {
  static unsigned char i, n, way, on;
  for (i = 0; i < enemy_cap; ++i) {
    if (!epart[i]) continue;
    way = ex[i] < prey_x ? AI_LEFT : AI_RIGHT;
    spot = goal[DRAGON];
    for (n = 0; n < 11; ++n) {
      on = ai_out(map, spot, way, 1);
      if (on == spot) break;
      spot = on;
    }
    for (; n >= 4; --n) {
      if (shut[spot] & AI_FLOOR) {
        epart[i] = BAIT;
        back = way == AI_LEFT ? RIGHT_OF : LEFT_OF;
        return 1;
      }
      spot += way == AI_LEFT ? 1 : -1;
    }
  }
  return 0;
}

/* Who goes to which post, so that the last of them is there soon. */
static void share(void) {
  static unsigned char off[3 * 4], who[3], they[4];
  static unsigned char i, n, m, *at;
  for (n = i = 0; i < enemy_cap && n < 4; ++i)
    if (epart[i] && epart[i] != BAIT) they[n++] = i;
  at = off;
  for (m = LEFT_OF; m <= OVER; ++m)
    for (i = 0; i < n; ++i)
      *at++ = goal[m] && m != back ? steps_off(they[i], m) : AI_FAR;
  ai_share(off, 3, n, who);
  for (m = 0; m < 3; ++m)
    if (who[m] < n) enlist(they[who[m]], m + LEFT_OF);
}

/* Is everyone at its post? The longer it takes the less exact they are. */
static unsigned char all_there(void) {
  static unsigned char i, off;
  off = 1 + gang_t / 80u;
  for (i = 0; i < enemy_cap; ++i)
    if (epart[i] && epart[i] < BEHIND && steps_off(i, epart[i]) > off) return 0;
  return 1;
}

/* Whether the dragon is where the bait leads. */
static unsigned char lured(void) {
  if ((unsigned char)(prey_cell - spot + 3) < 7) return 1;
  if (++bored > 62) close_in(); /* five seconds: then they come to it instead */
  return 0;
}

/* The plan of the moment, or the wait for the next. */
void gang_update(void) {
  static unsigned char i;
  prey_x = px[prey];
  prey_y = py[prey];
  if (pground[prey]) prey_cell = cell_of_body(prey_x, prey_y);
  if (stage || gang_t < 64 || chased)
    think(); /* (between plans only the clever ones ask the way) */
  chased = 0;
  if (!stage) {
    if (pactive[1] && !(gang_t & 63)) prey = pactive[0] ? !prey : 1;
    if (--gang_t) return;
    stage = PLAN_LOOK;
    size = lure = back = 0;
  }
  ++gang_t;
  switch (stage) {
  case PLAN_LOOK:
    if (!goal[DRAGON]) return;
    if (size < bb_by_ai(3, 4, 4)) {
      i = nearest(EARSHOT, FAR);
      enlist(i, BEHIND);
      if (i != MAX_ENEMIES) return;
    }
    if (size < 2) {
      gang_over(ACT_NORMAL);
      gang_t = 25;
      return;
    }
    lure = bb_rnd() < lures && find_bait();
    bored = 0;
    memset(goal + 1, 0, sizeof goal - 1);
    whisper();
    return;
  case PLAN_WHISPER:
    if (gang_t < WHISPER_FRAMES || thought < NEXT) return;
    share();
    pace = speed[E_WALK] * bb_by_ai(6, 7, 7) / 5u;
    begin(PLAN_SNEAK);
    return;
  case PLAN_SNEAK:
    if (gang_t & 3) return;
    if (lure ? !lured() : !all_there()) {
      if (gang_t >= SNEAK_FRAMES) gang_over(ACT_SULK);
      return;
    }
    begin(PLAN_WHISTLE);
    bb_sfx(SFX_WHISTLE);
    return;
  case PLAN_WHISTLE:
    if (gang_t < WHISTLE_FRAMES) { /* whoever hears it comes along */
      if (bb_ai_level && gang_t < 8) enlist(nearest(0, HEARD), BEHIND);
      return;
    }
    begin(PLAN_RUSH);
    return;
  default:
    if (gang_t > RUSH_FRAMES) gang_over(ACT_SULK);
  }
}

static void __fastcall__ push(int dx) {
  if (!dx) return;
  edir[mi] = dx < 0 ? -1 : 1;
  body_push(dx);
}

/* A jump is told by a crouch, as always. */
static void leap(unsigned char way, signed char v) {
  if (way) edir[mi] = way == AI_LEFT ? -1 : 1;
  eleap[mi] = way == AI_LEFT ? -v : way == AI_RIGHT ? v : 0;
  etime[mi] = CROUCH_FRAMES / 2;
}

/* From below, to the floor above or over on to the end of one. */
static void leap_up(unsigned char m, unsigned char cell) {
  static signed char over;
  over = (unsigned char)ai_ledge(&map[m], cell) - (unsigned char)(cell - WIDE);
  if (over < 0)
    leap(AI_LEFT, 80 - 14 * over);
  else
    leap(over ? AI_RIGHT : AI_STAY, 80 + 14 * over);
}

/* The monster at hand takes a turn on the way that map m leads, v units at most. */
static void go(unsigned char m, unsigned char v) {
  static unsigned char cell, col, way, foot, next, how;
  static int off;
  if (etime[mi]) {
    if (--etime[mi]) return;
    bvy_ = jump;
    eground[mi] = 0;
  }
  cell = cell_of_body(bx_, by_);
  if (cell != ecell[mi] || !(turn & 3)) {
    ecell[mi] = cell;
    eway[mi] = ai_floor_to(&map[m], cell);
  }
  how = eway[mi];
  way = how & 7;
  col = CELL(bx_ + TILE / 2);
  off = ((int)col << TSHIFT) - bx_; /* the middle of the column */
  if (!eground[mi]) {
    if (bvy_ <= 0 || (eleap[mi] && !(shut[cell] & AI_FLOOR)))
      push(eleap[mi]);
    else if (!(shut[cell] & AI_FLOOR) && (way == AI_LEFT || way == AI_RIGHT))
      push(way == AI_LEFT ? -80 : 80); /* on to the ledge beside it */
    else
      push(bb_clamp(off, -(int)v, v));
    return;
  }
  eleap[mi] = 0;
  next = CELL(by_) + 1;
  foot = slope(col, next, 1);
  if (foot) { /* uphill it hops */
    foot = foot == AI_RISE_LEFT ? AI_LEFT : AI_RIGHT;
    if (way == AI_UP
          ? !(next & 3)
          : way == foot &&
              (how & AI_CLIMB ||
               (next & 3) ==
                 3)) /* (it is on the top one, or on its floor's row) */
      leap(foot, 96);
    else
      push(foot == AI_LEFT ? v : -(int)v);
  } else if (
    way ==
    AI_UP) { /* through the floor above, or beside its end and then over on to it */
    if (off > 60 || off < -60) {
      if (v > 76) v = 76;
      push(bb_clamp(off, -(int)v, v));
      return;
    }
    leap_up(m, cell);
  } else if (way == AI_LEFT || way == AI_RIGHT) {
    if (how > AI_LEFT && body_edge(way == AI_LEFT ? -1 : 1))
      leap(way, 96);
    else
      push(way == AI_LEFT ? -(int)v : v);
  } else { /* it is there, or on a trapdoor that will open */
    if (way == AI_STAY && m == DRAGON) off = prey_x - bx_;
    push(bb_clamp(off, -(int)v, v));
  }
}

/* The part of the monster at hand, this frame. */
void gang_act(void) {
  static unsigned char part, close, v;
  static int dx;
  part = epart[mi];
  dx = prey_x - bx_;
  switch (stage) {
  case PLAN_SNEAK:
    if (part < BEHIND) {
      go(part, pace);
      return;
    }
    close = bb_abs(prey_y - by_) < 2 * TILE;
    if (part == BAIT) {
      close = close && bb_abs(dx) < LEAD;
      if (close) bored = 0;
      bait = ACT_NORMAL;
      ecell[mi] = 0; /* it may have changed its mind */
      if (close && cell_of_body(bx_, by_) != spot) {
        bait = ACT_FLEE;
        go(back,
           bb_by_ai(64, 74, 82)); /* it runs, but not off without the dragon */
      } else if (close || steps_off(mi, DRAGON) <= 7) {
        bait = ACT_TEASE;
        break;
      } else {
        go(DRAGON, pace);
      }
      return;
    }
    /* grandmother's footsteps: it stands stock still while the dragon looks its way */
    if (steps_off(mi, DRAGON) <= 5 ||
        (close && (dx < 0) != pleft[prey] && bb_abs(dx) < 9 * TILE))
      break;
    go(DRAGON, pace);
    return;
  case PLAN_RUSH:
    /* slower than the dragon, always: it can outrun them, if it has somewhere to run */
    v = bb_by_ai(66, 80, 90);
    if (part < BEHIND &&
        prey_y - by_ >
          3 * TILE) { /* over the dragon: there is no jumping out of this */
      edir[mi] = dx < 0 ? -1 : 1;
      if (bb_abs(dx) > v && !body_edge(edir[mi])) push(dx < 0 ? -(int)v : v);
      return;
    }
    go(DRAGON, v);
    return;
  case PLAN_WHISPER:
    if (turn & 8) dx = (13 * TILE) - bx_;
  }
  if (eground[mi]) edir[mi] = dx < 0 ? -1 : 1;
}

void gang_chase(unsigned char v) {
  chased = 1;
  go(DRAGON, v);
}

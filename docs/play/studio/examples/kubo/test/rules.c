/* Kubo's rules (blip-spec's kubo.spec) played on the game. */
#include "spec.h"
#include "game.h"

static const char *const ways[4] = {"up left", "up right", "down left",
                                    "down right"};
static const unsigned char pads[4] = {BB_UP | BB_LEFT, BB_UP | BB_RIGHT,
                                      BB_DOWN | BB_LEFT, BB_DOWN | BB_RIGHT};
static const char *const kinds[KINDS] = {"die", "shadow", "moth", "glitch",
                                         "comet"};
static const char *const sides[4] = {"up", "right", "down", "left"};
static const unsigned char pushes[4] = {BB_UP, BB_RIGHT, BB_DOWN, BB_LEFT};
static long clock0 = -1;

/* Which of `names` is `s`, or -1. */
static int which(const char *const *names, int n, const char *s) {
  while (n--)
    if (!strcmp(names[n], s)) return n;
  return -1;
}

/* Does `words` start with `s`? Then what follows it, else NULL. */
static const char *after(const char *words, const char *s) {
  return strncmp(words, s, strlen(s)) ? NULL : words + strlen(s);
}

/* The danger `words` names between `head` and `tail`, or -1. */
static int named(const char *words, const char *head, const char *tail) {
  char name[32];
  size_t n;
  if (!(words = after(words, head)) || (n = strlen(words)) <= strlen(tail) ||
      n >= sizeof name)
    return -1;
  n -= strlen(tail);
  if (strcmp(words + n, tail)) return -1;
  memcpy(name, words, n);
  name[n] = 0;
  return which(kinds, KINDS, name);
}

/* Past the look at the stage. */
static void into_play(void) {
  int n;
  for (n = 0; state != PLAY; ++n) {
    if (n > 200) broken("the stage does not start");
    frames(1);
  }
}

void spec_start(void) {
  tap(1, BB_FIRE);
  into_play();
}

/* Hero `p` hops, to wherever that ends. */
static void hop(int p, int d) {
  int n;
  tap(p + 1, pads[d]);
  for (n = 0; mode[p] != HOPPING; ++n) {
    if (n > 60) broken("the hero does not hop");
    frames(1);
  }
  for (n = 0; mode[p] == HOPPING && state == PLAY; ++n) {
    if (n > 300) broken("the hop never ends");
    frames(1);
  }
}

/* "up to left": one finger down, both, the other alone, each for 0.04 s. */
static int roll_over(const char *words) {
  int a, b;
  for (a = 0; a < 4; ++a)
    for (b = 0; b < 4; ++b) {
      const char *rest = after(words, sides[a]);
      if (!rest || !(rest = after(rest, " to ")) || strcmp(rest, sides[b]))
        continue;
      hold(1, pushes[a]);
      frames(2);
      hold(1, pushes[a] | pushes[b]);
      frames(2);
      hold(1, pushes[b]);
      frames(2);
      hold(1, 0);
      return 1;
    }
  return 0;
}

/* "die down left", "shadow coming down left", "moth on the start": a danger already there, or still showing itself. */
static int put_danger(const char *words) {
  const char *at;
  int k, n = 1, coming, d;
  unsigned char c = cell[0];
  for (k = 0; k < KINDS; ++k)
    if ((at = after(words, kinds[k])) && *at == ' ') break;
  if (k == KINDS) return 0;
  ++at;
  if ((coming = after(at, "coming ") != NULL)) at = after(at, "coming ");
  if (after(at, "two ")) {
    at = after(at, "two ");
    n = 2;
  }
  if ((d = which(ways, 4, at)) >= 0)
    while (n--) c += way[d];
  else if (!strcmp(at, "on the start"))
    c = start;
  else
    return 0;
  enter((unsigned char)k, c, coming ? 50 : 0);
  f_t[k] = 0;
  pips = DIE_HOPS;
  bites = GLITCH_LIFE;
  path_n = lost = hunted = 0;
  if (k == DIE) plan_die();
  return 1;
}

/* Every cube lit but `n`: the one down left of the hero, then the first others. */
static void light_all_but(int n) {
  unsigned char first = cell[0] + way[DOWN_LEFT];
  int i;
  if (cube[first]) --n;
  for (i = 0; i < cells_n; ++i) {
    if (cells[i] == first) continue;
    if (cells[i] != cell[0] && n > 0) {
      --n;
      continue;
    }
    light(cells[i]);
  }
}

int spec_given(const char *words, double v) {
  int n = (int)v;
  if (IS("stage")) {
    stage = (unsigned char)n;
    load_stage();
    into_play();
  } else if (IS("row"))
    place(0, (unsigned char)(n * WIDE + cell[0] % WIDE), 0);
  else if (IS("column"))
    place(0, (unsigned char)(cell[0] / WIDE * WIDE + n), 0);
  else if (IS("lives"))
    lives[0] = (unsigned char)n;
  else if (IS("score"))
    score[0] = (unsigned short)(n / 10);
  else if (IS("run"))
    run[0] = (unsigned char)n;
  else if (IS("unlit"))
    light_all_but(n);
  else if (IS("stage time"))
    stage_t = (unsigned short)(v * 50);
  else if (IS("grace"))
    safe[0] = (unsigned short)(v * 50);
  else if (IS("star down left")) {
    star = cell[0] + way[DOWN_LEFT];
    star_t = STAR;
  } else
    return put_danger(words);
  return 1;
}

int spec_when(const char *words, double v) {
  const char *rest;
  int n = (int)v, k;
  if (clock0 < 0) clock0 = bb_frames;
  if ((rest = after(words, "hop ")) && (k = which(ways, 4, rest)) >= 0)
    while (n--) hop(0, k);
  else if ((rest = after(words, "second hops ")) &&
           (k = which(ways, 4, rest)) >= 0)
    hop(1, k);
  else if ((k = named(words, "", " comes")) >= 0)
    spawn((unsigned char)k);
  else if ((rest = after(words, "tap ")) && (k = which(sides, 4, rest)) >= 0)
    tap(1, pushes[k]);
  else if ((rest = after(words, "roll from ")))
    return roll_over(rest);
  else if (IS("stomp")) {
    tap(1, BB_FIRE);
    while (squash[0]) frames(1);
  } else if (IS("press"))
    tap(1, BB_FIRE);
  else if (IS("second press"))
    tap(2, BB_FIRE);
  else
    return 0;
  return 1;
}

static unsigned char danger_at(void) {
  int k;
  for (k = 0; k < KINDS; ++k)
    if (on[k]) return f_t[k] * 2 < f_hop[k] ? f_from[k] : f_cell[k];
  broken("there is no danger");
  return 0;
}

static int dangers(int biting) {
  int k, n = 0;
  for (k = 0; k < KINDS; ++k)
    n += on[k] && (!biting || (k != MOTH && !show[k] && !stun[k] &&
                               !rolling[k] && !(k == SHADOW && lost)));
  return n;
}

/* The kind itself if this stage has it, or -1. */
static int foe(int k) {
  return k >= 0 && foe_every[k][st] ? k : -1;
}

static int dangers_here(void) {
  int k, n = 0;
  for (k = 0; k < KINDS; ++k) n += foe_every[k][st] > 0;
  return n;
}

const char *spec_place(int row, int column) {
  static const char *const names[6] = {"nothing",      "cube",   "lamp",
                                       "cracked cube", "switch", "spring"};
  unsigned char c = (unsigned char)(row * WIDE + column);
  if (c == balloon[0] || c == balloon[1]) return "balloon";
  return c == start ? "start" : names[cube[c]];
}

int spec_fact(const char *words, double *v) {
  int i, k;
  if ((i = foe(named(words, "", " due in"))) >= 0)
    *v = due[i] / 1000.0;
  else if ((i = foe(named(words, "another ", " after"))) >= 0)
    *v = foe_every[i][st];
  else if (IS("time"))
    *v = (bb_frames - clock0) / 50.0;
  else if (IS("lives"))
    *v = lives[0];
  else if (IS("score"))
    *v = score[0] * 10.0;
  else if (IS("seconds you last standing still")) {
    int i, t, all = 0, from = lives[0];
    for (i = 0; i < 100; ++i) {
      lives[0] = from;
      load_stage();
      into_play();
      for (t = 0; t < 3000 && lives[0] == from; ++t, ++all) frames(1);
    }
    *v = all / 50.0 / 100.0;
  } else if (IS("stage"))
    *v = stage;
  else if (IS("row"))
    *v = cell[0] / WIDE;
  else if (IS("column"))
    *v = cell[0] % WIDE;
  else if (IS("lit"))
    *v = lit_n;
  else if (IS("cubes"))
    *v = total;
  else if (IS("balloons"))
    *v = balloons;
  else if (IS("bonus stage"))
    *v = room_bonus[st];
  else if (IS("kinds of danger"))
    *v = dangers_here();
  else if (IS("stomp left"))
    *v = stomp_left[0];
  else if (IS("falling"))
    *v = mode[0] == FALLING;
  else if (IS("caught"))
    *v = mode[0] == HELD;
  else if (IS("riding"))
    *v = mode[0] == RIDING;
  else if (IS("grace"))
    *v = safe[0] / 50.0;
  else if (IS("dangers"))
    *v = dangers(0);
  else if (IS("biting"))
    *v = dangers(1);
  else if (IS("stunned"))
    for (*v = k = 0; k < KINDS; ++k) *v += on[k] && stun[k];
  else if (IS("danger row"))
    *v = danger_at() / WIDE;
  else if (IS("danger hops away"))
    *v = hops_apart(danger_at(), cell[0]);
  else if (IS("dice to your side in a hundred")) {
    int i;
    enter(DIE, start, 0);
    for (i = 0, *v = 0; i < 400; ++i) {
      plan_die();
      *v += (die_way == DOWN_LEFT) == (cell[0] % WIDE < start % WIDE);
    }
    *v /= 4;
  } else if (IS("dangers speed"))
    *v = pace / 20.0;
  else if (IS("star"))
    *v = star != NONE;
  else if (IS("star hops away"))
    *v = hops_apart(star, cell[0]);
  else if (IS("stage cleared"))
    *v = state == CLEAR_ST;
  else if (IS("playing"))
    *v = state == PLAY;
  else if (IS("continue offered"))
    *v = state == OFFER_ST;
  else if (IS("game over"))
    *v = state == OVER;
  else if (IS("second in"))
    *v = PLAYING(1);
  else if (IS("second lives"))
    *v = lives[1];
  else if (IS("second score"))
    *v = score[1] * 10.0;
  else if (IS("second row"))
    *v = cell[1] / WIDE;
  else if (IS("second column"))
    *v = cell[1] % WIDE;
  else
    return 0;
  return 1;
}

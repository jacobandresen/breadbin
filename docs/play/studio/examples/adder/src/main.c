/* Adder - vipers in a pit, in the C64's bitmap mode.
 * Made with the Breadbin Studio.
 *
 *   left/right  curve your viper (the first player: port 2)
 *   fire        start; on the other joystick, at any time: a second player joins
 *
 * The rules are blip's (blip-spec's adder.spec). A viper never stops, and its whole way stays behind it as a body with
 * gaps in it. A wall or a body puts it out, and pays whoever's body it was 100. Through a gap: 50 a round, once. The
 * last one in has 250. An egg lies in the open: the first there has 100 a round, and more for each. A person who outlasts a rival keeps the life. */

#include <string.h>
#include "bb.h"
#include "assets.h"
#include "bbpop.h"
#include "bbgame.h"

#define VIPERS      6
#define SLOT_YOU    6 /* the sprite after theirs; and then the egg's */
#define SLOT_POINTS 7
#define GAPS        128
#define NONE        0xff

#define PIT_L                                                                  \
  7 /* the pit's wall, a pixel thick; the floor is 304 x 180 inside it */
#define PIT_R 312
#define PIT_T 14
#define PIT_B 195
#define CELL(x, y)                                                             \
  ((unsigned int)((unsigned char)(y) >> 3) * 40 +                              \
   (unsigned char)((unsigned int)(x) >> 3))

/* a viper goes a pixel a frame; times in frames, 50 a second */
#define START_LEN   21 /* the body it starts with */
#define GAP_FRAMES  13
#define EGG_ROUND   3 /* the rivals go for it from this round on */
#define WAIT_FRAMES 100
#define OVER_FRAMES 100

enum { TITLE, PLAY, OVER };

/* the game's feel: tune it while it plays (the Studio's Tuning sliders, or drag the value) */
/* 65536ths of a turn a frame: half a turn a second */
unsigned int turn_speed = 668;
unsigned char gap_frames = 125; /* from one gap in a body to the next */
unsigned char egg_frames = 120; /* from the round's start, or the last egg */

static const unsigned char colours[VIPERS] = {
  BB_LIGHTGREEN, BB_CYAN, BB_LIGHTBLUE, BB_ORANGE, BB_YELLOW, BB_PINK};
/* How far the rivals see: less in a person's first rounds. That is how good they are: six of them alone last 3.6, 5.0 and 6.3 seconds each. */
static const unsigned char looks[3] = {16, 20, 32};

/* The vipers, a person's first: where (128ths of a pixel), which way (0 right, clockwise), how it is being turned. */
static unsigned int vx[VIPERS], vy[VIPERS], way[VIPERS], score[VIPERS];
static signed char turning[VIPERS];
static unsigned char alive[VIPERS], lives[2], person[VIPERS];
static unsigned char tag; /* frames the first player's YOU still shows */
static unsigned char vipers, round_no, state, wait, joining, thinker;

/* The gap each viper is leaving: frames to the next one, frames left of this one, and where it began. */
static unsigned char gap_wait[VIPERS], gap_left[VIPERS];
static int from_x[VIPERS], from_y[VIPERS];
/* The gaps left: the middle, and from end to end. In gap_in, each cell's gap (its number and one). */
static int gap_x[GAPS], gap_y[GAPS];
static signed char gap_dx[GAPS], gap_dy[GAPS];
static unsigned char gap_paid[GAPS], gap_of[GAPS], gaps, gap_n;
static unsigned char gap_in[1000];
static unsigned char target[VIPERS], candidate;   /* the gap a rival is after */
static unsigned char egg, egg_wait, eggs[VIPERS]; /* eaten this round */
static int egg_x, egg_y, egg_odds;

/* ── what is shown ────────────────────────────────────────────────────── */

static void hud(void) {
  bb_pen(BB_COPY);
  bb_blit(8, 0, bb_tile_picture(TILE_COIN), 1, 8);
  bb_bscore(3, 0, score[0], 6);
  bb_bhearts(35, lives[0]);
  if (person[1]) {
    bb_btext(15, 0, "P2");
    bb_bscore(18, 0, score[1], 5);
    bb_bhearts(24, lives[1]);
  } else {
    bb_ink(16, 0, 8, 1, BB_YELLOW, BB_BLACK);
    bb_btext(16, 0, "ROUND");
    bb_bscore(22, 0, round_no, 2);
  }
  bb_pen(BB_DRAW);
}

/* A line of text over the pit, in its own colour. */
static void say(unsigned char cx, unsigned char cy, const char *s,
                unsigned char colour) {
  bb_ink(cx, cy, strlen(s), 1, colour, BB_BLACK);
  bb_pen(BB_COPY);
  bb_btext(cx, cy, s);
  bb_pen(BB_DRAW);
}

/* ── the vipers ───────────────────────────────────────────────────────── */

/* The cell at x, y takes the colour of viper i if it has none: the first body in it keeps it, and that says whose a body
 * is. The light on the floor goes out there: in the viper's colour its dots would be a wall. */
static void claim(unsigned char i, int x, int y) {
  unsigned char *cell = &BB_SCREEN[CELL(x, y)], ink = *cell >> 4;
  if (ink == BB_BLUE) {
    bb_pen(BB_COPY);
    bb_blit(x & ~7, y & ~7, bb_tile_picture(' '), 1, 8);
    bb_pen(BB_DRAW);
    ink = BB_BLACK;
  }
  if (ink == BB_BLACK) *cell = colours[i] << 4;
}

static unsigned char in_x[VIPERS],
  in_y[VIPERS]; /* the cell each has claimed last */

/* Viper i's body where it was: two dots, side by side across its way. Its turns are too wide to meet the second. */
static void body(unsigned char i, int x, int y) {
  unsigned char cx = (unsigned char)(x >> 1) & 0xfc,
                cy = (unsigned char)y & 0xf8;
  if (cx != in_x[i] || cy != in_y[i]) {
    in_x[i] = cx;
    in_y[i] = cy;
    claim(i, x, y);
  }
  bb_plot(x, y);
  if (((way[i] >> 8) + 32) & 64)
    cx = ++x;
  else
    cx = ++y;
  if (!(cx & 7)) claim(i, x, y); /* into the next cell */
  bb_plot(x, y);
}

static unsigned char whose(int x, int y) {
  unsigned char i, colour = BB_SCREEN[CELL(x, y)] >> 4;
  for (i = 0; i < VIPERS && colours[i] != colour; ++i);
  return i;
}

static void put_viper(unsigned char i, int x, int y, unsigned char a) {
  unsigned char k;
  unsigned int bx, by;
  alive[i] = 1;
  vx[i] = bx = ((unsigned int)x << 7) + 64;
  vy[i] = by = ((unsigned int)y << 7) + 64;
  way[i] = (unsigned int)a << 8;
  turning[i] = 0;
  gap_wait[i] = gap_frames;
  gap_left[i] = 0;
  target[i] = NONE;
  for (k = 0; k < START_LEN; ++k) {
    bx -= bb_cos(a);
    by -= bb_sin(a);
    body(i, (int)(bx >> 7), (int)(by >> 7));
  }
  bb_spr(i, SPR_HEAD, x - 12, y - 10);
  bb_spr_color(i, colours[i]);
}

/* The pool of light in the middle of the floor, half this wide in each row of cells: thin blue lines, closer together
 * where it is brightest. They are in the one ink that isn't a wall. */
#define LIGHT_TOP  4
#define LIGHT_ROWS 16
static const unsigned char half[LIGHT_ROWS] = {5,  8,  10, 11, 12, 13, 13, 13,
                                               13, 13, 13, 12, 11, 10, 8,  5};
static void light_floor(void) {
  static unsigned char r, y, w, core;
  for (r = 0; r < LIGHT_ROWS; ++r) {
    w = half[r];
    core = r > 3 && r < LIGHT_ROWS - 4 ? half[r * 2 - 8] - 5 : 0;
    y = (LIGHT_TOP + r) << 3;
    bb_fill((20 - w) << 3, y + 1, w << 4, 1);
    bb_fill((20 - w) << 3, y + 5, w << 4, 1);
    if (!core) continue;
    bb_fill((20 - core) << 3, y + 3, core << 4, 1);
    bb_fill((20 - core) << 3, y + 7, core << 4, 1);
  }
}

/* An empty pit: a dark floor in a wooden frame. Every dot on the floor is a wall, but for the light's. */
static void draw_pit(void) {
  static unsigned char i;
  bb_bitmap(BB_BLACK, BB_BLACK);
  bb_split(0, 0, BB_BLACK, BB_BLACK);
  bb_split(1, 1, BB_BLACK, BB_BROWN);
  bb_splits_on(2);
  bb_ink(0, 0, 12, 1, BB_YELLOW, BB_BLACK);
  bb_ink(3, 0, 6, 1, BB_WHITE, BB_BLACK);
  bb_ink(12, 0, 12, 1, BB_CYAN, BB_BLACK);
  bb_ink(24, 0, 16, 1, BB_RED, BB_BLACK);
  bb_pen(BB_DRAW);
  for (i = 192; i; i -= 8) {
    bb_blit(0, i, bb_tile_picture(TILE_WOOD_LEFT), 1,
            8); /* 6 dots; the line comes after them */
    bb_blit(312, i, bb_tile_picture(TILE_WOOD_RIGHT), 1, 8);
  }
  bb_fill(0, 8, 320, PIT_T - 9);
  bb_fill(0, PIT_B + 2, 320, 198 - PIT_B);
  bb_rect(PIT_L, PIT_T, PIT_R - PIT_L + 1, PIT_B - PIT_T + 1);
  light_floor();
  /* Black until now: it is all seen when it is whole. */
  for (i = 0; i < LIGHT_ROWS; ++i)
    bb_ink(20 - half[i], LIGHT_TOP + i, half[i] << 1, 1, BB_BLUE, BB_BLACK);
  bb_unseen(BB_BLUE);
  bb_ink(0, 1, 40, 1, BB_BROWN, BB_BLACK);
  bb_ink(0, 24, 40, 1, BB_BROWN, BB_BLACK);
  bb_ink(0, 1, 1, 24, BB_BROWN, BB_BLACK);
  bb_ink(39, 1, 1, 24, BB_BROWN, BB_BLACK);
  memset(gap_in, 0, sizeof gap_in);
  memset(in_x, NONE, sizeof in_x);
  gaps = gap_n = 0;
  bb_spr_all_hide();
}

/* The person who has asked to join takes a rival's place. */
static void let_in(void) {
  joining = 0;
  person[1] = 1;
  lives[1] = 3;
}

/* Everyone starts somewhere apart: the pit in six, each going after the next one round, or all the other way. */
static void start_round(void) {
  static const unsigned char middle_x[3] = {64, 160, 0}; /* and 256 */
  static const unsigned char ways[6] = {0, 0, 64, 192, 128, 128};
  static unsigned char places[6];
  unsigned char i, j, p, a, back = bb_rnd() & 1;
  int x;
  if (joining) let_in();
  draw_pit();
  bb_music(round_no < 4 ? SONG_COIL : SONG_HUNT);
  for (i = 0; i < 6; ++i) places[i] = i;
  for (i = 5; i; --i) {
    j = bb_rnd() % (i + 1);
    p = places[i];
    places[i] = places[j];
    places[j] = p;
  }
  for (i = 0; i < VIPERS; ++i) {
    alive[i] = 0;
    if (i >= vipers || (person[i] && !lives[i])) continue;
    p = places[i];
    x = p % 3 == 2 ? 256 : middle_x[p % 3];
    a = ways[p];
    if (back)
      a = p == 0   ? 64
          : p == 5 ? 192
          : p < 3  ? 128
                   : 0; /* round the other way */
    put_viper(i, x - 16 + (bb_rnd() & 31), (p < 3 ? 52 : 140) + (bb_rnd() & 15),
              a - 8 + (bb_rnd() & 15));
  }
  memset(eggs, 0, sizeof eggs);
  egg = wait = 0;
  egg_wait = egg_frames;
  tag = 100; /* gone before the egg comes */
  hud();
}

static unsigned char still_in(void) {
  unsigned char i, n = 0;
  for (i = 0; i < VIPERS; ++i) n += alive[i];
  return n;
}

static unsigned char person_in(void) {
  return alive[0] || (person[1] && alive[1]);
}

static void pay(unsigned char i, unsigned int points) {
  score[i] = score[i] > 65535u - points ? 65535u : score[i] + points;
  if (person[i]) hud();
}

static unsigned char kept_life; /* the person out last kept theirs */

/* Viper i is out, on `killer`'s body (NONE: a wall). A person who outlasted a rival keeps the life. */
static void out(unsigned char i, unsigned char killer) {
  unsigned char k;
  if (!alive[i]) return;
  alive[i] = 0;
  bb_spr_hide(i);
  bb_sfx(SFX_CRASH);
  if (person[i]) {
    for (k = 0; k < vipers && (person[k] || alive[k]); ++k);
    kept_life = k < vipers;
    if (!kept_life) --lives[i];
    hud();
  }
  if (killer < VIPERS && killer != i) pay(killer, 100);
}

/* ── the gaps ─────────────────────────────────────────────────────────── */

/* Viper i has left its gap: from where it began to x, y. */
static void end_gap(unsigned char i, int x, int y) {
  unsigned char g = gap_n;
  gap_n = (gap_n + 1) & (GAPS - 1);
  if (gaps < GAPS) ++gaps;
  gap_x[g] = (from_x[i] + x) >> 1;
  gap_y[g] = (from_y[i] + y) >> 1;
  gap_dx[g] = (signed char)(x - from_x[i]);
  gap_dy[g] = (signed char)(y - from_y[i]);
  gap_paid[g] = 0;
  gap_of[g] = i;
  gap_in[CELL(from_x[i], from_y[i])] = gap_in[CELL(gap_x[g], gap_y[g])] =
    gap_in[CELL(x, y)] = g + 1;
}

/* Does going from ox, oy to nx, ny cross gap g? Its line is crossed when the two are on different sides of it. */
static unsigned char crosses(unsigned char g, int ox, int oy, int nx, int ny) {
  signed char dx = gap_dx[g], dy = gap_dy[g];
  int along;
  ox -= gap_x[g];
  oy -= gap_y[g];
  nx -= gap_x[g];
  ny -= gap_y[g];
  if ((ox * dy - oy * dx < 0) == (nx * dy - ny * dx < 0)) return 0;
  along = (nx * dx + ny * dy) * 2;
  return bb_abs(along) <= dx * dx + dy * dy;
}

static void through_gap(unsigned char i, int ox, int oy, int nx, int ny) {
  unsigned char g = gap_in[CELL(nx, ny)];
  if (!g) g = gap_in[CELL(ox, oy)];
  if (!g || gap_paid[--g] || !crosses(g, ox, oy, nx, ny)) return;
  gap_paid[g] = 1;
  pay(i, 50 * round_no);
  bb_pop(SPR_POINTS, nx, ny, 50 * round_no, 1, colours[i]);
  if (person[i]) bb_sfx(SFX_GAP);
}

/* ── the egg ──────────────────────────────────────────────────────────── */

/* How far x, y is from viper i, across and down together. */
static int head_far(unsigned char i, int x, int y) {
  return bb_abs((int)(vx[i] >> 7) - x) + bb_abs((int)(vy[i] >> 7) - y);
}

/* Once its wait is over, one place is tried a frame: with room all round, far from every head, and about as near to a
 * person as to a rival (less so the longer it takes). */
static void lay_egg(void) {
  unsigned char i;
  int x, y, off, mine = 999, theirs = 999;
  if (egg || --egg_wait) return;
  egg_wait = 1;
  egg_odds += 8;
  x = PIT_L + 27 + bb_rnd();
  y = PIT_T + 27 + (bb_rnd() & 127);
  for (i = 0; i < vipers; ++i) {
    if (!alive[i]) continue;
    off = head_far(i, x, y);
    if (off < 70) return;
    if (person[i]) {
      if (off < mine) mine = off;
    } else if (off < theirs)
      theirs = off;
  }
  if (mine > theirs + egg_odds) return;
  for (i = 0; i < 8; ++i)
    if (bb_ray(x, y, i << 5, 16) < 16) return;
  egg = 1;
  egg_x = x;
  egg_y = y;
  egg_odds = 0;
  bb_spr(SLOT_YOU, SPR_EGG, x - 12, y - 10);
}

static void eat_egg(unsigned char i) {
  unsigned int points = 100 * round_no * ++eggs[i];
  egg = 0;
  egg_wait = egg_frames;
  bb_spr_hide(SLOT_YOU);
  pay(i, points);
  bb_pop(SPR_POINTS, egg_x, egg_y, points, 1, colours[i]);
  if (person[i]) bb_sfx(SFX_EGG);
}

/* ── the rivals ───────────────────────────────────────────────────────── */

/* The round whose rivals a person meets: the CHILL ones are a round behind, the WICKED ones two ahead. */
static unsigned char wits(void) {
  return bb_by_ai(round_no > 1 ? round_no - 1 : 1, round_no, round_no + 2);
}

/* How far gap g's middle is from x, y: across and down together. */
static int gap_far(unsigned char g, int x, int y) {
  static int dx, dy;
  dx = gap_x[g] - x;
  dy = gap_y[g] - y;
  return (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
}

/* The ways a rival weighs: straight on, and two to each side. */
#define WAYS     5
#define WAY_STEP 24

/* The way rival i wants to go: to the egg, or a gap. It takes the nearest gap it hears of, one more of them each time. */
static unsigned char wanted(unsigned char i, int x, int y) {
  unsigned char g = candidate, t = target[i], a = way[i] >> 8, to;
  signed char s;
  int dx, dy;
  if (egg && wits() >= EGG_ROUND) {
    dx = egg_x - x;
    dy = egg_y - y;
    to = ai_way(dx, dy);
    /* not one inside its own turning circle, 16 pixels wide each way: it would go round it for ever */
    s = bb_sin(to - a) / 4;
    if (bb_abs(dx) + bb_abs(dy) > 45 || dx * dx + dy * dy > s * s) return to;
  }
  if (gaps) {
    if (++candidate >= gaps) candidate = 0;
    if (!gap_paid[g] && gap_of[g] != i) {
      if (t == NONE || gap_paid[t] || gap_far(g, x, y) < gap_far(t, x, y))
        t = g;
      target[i] = t;
    }
  }
  return t == NONE || gap_paid[t] ? a : ai_way(gap_x[t] - x, gap_y[t] - y);
}

static int eye_x, eye_y; /* the rival who thinks */
static unsigned char eye_way, sight;

/* How far it is clear to one side of it. */
static unsigned char seen(unsigned char side, void *none) {
  (void)none;
  return bb_ray(eye_x, eye_y, eye_way + (side - WAYS / 2) * WAY_STEP, sight);
}

/* Rival i decides how to turn: toward what it wants, if that way is clear as far as it looks. */
static void think(unsigned char i) {
  signed char off;
  unsigned char k;
  eye_x = (int)(vx[i] >> 7), eye_y = (int)(vy[i] >> 7);
  eye_way = way[i] >> 8, sight = looks[wits() > 2 ? 2 : wits() - 1];
  off = (signed char)(wanted(i, eye_x, eye_y) - eye_way) /
        (WAY_STEP / 2); /* in half steps */
  off = off < -3 ? 0 : off > 3 ? 4 : (off + 5) >> 1;
  k = ai_steer(WAYS, off, sight, seen, 0);
  turning[i] = k < WAYS / 2 ? -1 : k > WAYS / 2;
}

/* ── the round ────────────────────────────────────────────────────────── */

/* One viper's frame: it turns, goes on, meets what is there, and leaves its body or a gap. */
static void move(unsigned char i) {
  static int ox, oy, nx, ny;
  static unsigned int at; /* (each array but once: cc65 is slow at them) */
  static unsigned char a;
  static signed char turn;
  at = way[i];
  turn = turning[i];
  if (turn) {
    if (turn < 0)
      at -= turn_speed;
    else
      at += turn_speed;
    way[i] = at;
  }
  a = at >> 8;
  at = vx[i];
  ox = (int)(at >> 7);
  vx[i] = at += bb_cos(a);
  nx = (int)(at >> 7);
  at = vy[i];
  oy = (int)(at >> 7);
  vy[i] = at += bb_sin(a);
  ny = (int)(at >> 7);
  if (--gap_wait[i] == 0) {
    gap_wait[i] = gap_frames;
    gap_left[i] = GAP_FRAMES;
    from_x[i] = ox;
    from_y[i] = oy;
  }
  if (nx != ox || ny != oy) {
    if (nx <= PIT_L || nx >= PIT_R || ny <= PIT_T || ny >= PIT_B) {
      out(i, NONE);
      return;
    }
    if (bb_pget(nx, ny)) {
      out(i, whose(nx, ny));
      return;
    }
    /* between two pixels that touch at their corners there is no way through */
    if (nx != ox && ny != oy && bb_pget(nx, oy) && bb_pget(ox, ny)) {
      out(i, whose(nx, oy));
      return;
    }
    if (gaps) through_gap(i, ox, oy, nx, ny);
    if (egg && (unsigned int)(nx - egg_x + 8) < 17 &&
        (unsigned int)(ny - egg_y + 8) < 17)
      eat_egg(i);
    if (!gap_left[i]) body(i, ox, oy);
  }
  if (gap_left[i] && --gap_left[i] == 0) end_gap(i, nx, ny);
  bb_spr(i, SPR_HEAD, nx - 12, ny - 10);
  bb_spr_color(i, colours[i]);
}

/* Two heads that meet are both out, each on the other's body. */
static void meet(void) {
  unsigned char i, j, y;
  unsigned int x;
  for (i = 0; i < vipers; ++i) {
    if (!alive[i]) continue;
    x = vx[i] + 256;
    y = (unsigned char)(vy[i] >> 7) + 2;
    for (j = i + 1; j < vipers; ++j) {
      if (!alive[j] || (unsigned int)(x - vx[j]) > 512 ||
          (unsigned char)(y - (unsigned char)(vy[j] >> 7)) > 4)
        continue;
      out(i, j);
      out(j, i);
      break;
    }
  }
}

static signed char stick(unsigned char bits) {
  if (bits & BB_LEFT) return bits & BB_RIGHT ? 0 : -1;
  return bits & BB_RIGHT ? 1 : 0;
}

/* A plate from row `top` to row `end`, for the words to be read on, and no head on it. */
static void plate(unsigned char top, unsigned char end) {
  static unsigned char i, y, y0, y1;
  y0 = top << 3;
  y1 = end << 3;
  bb_pen(BB_ERASE);
  bb_fill(104, y0, 112, y1 - y0);
  bb_pen(BB_DRAW);
  for (i = 0; i < vipers; ++i) {
    y = vy[i] >> 7;
    if ((vx[i] >> 7) > 92 && (vx[i] >> 7) < 228 && y > y0 - 10 && y < y1 + 10)
      bb_spr_hide(i);
  }
}

static unsigned char digits(unsigned int n) {
  unsigned char d = 1;
  while (n > 9) {
    n /= 10;
    ++d;
  }
  return d;
}

/* The round ends when one viper is left, or no person. */
static void end_round(void) {
  static char name[3];
  unsigned char i, n, cy = 9, won = person_in();
  if (still_in() == 1) {
    for (i = 0; !alive[i]; ++i);
    pay(i, 250);
    bb_sfx(SFX_WIN);
  }
  wait = WAIT_FRAMES;
  bb_spr_hide(SLOT_YOU);
  plate(5, 9 + vipers * 2);
  say(15, 6, won ? " YOU  WIN " : "ROUND LOST", won ? BB_YELLOW : BB_RED);
  if (!won && kept_life) say(15, 7, "LIFE KEPT", BB_GREEN);
  for (i = 0; i < vipers; ++i, cy += 2) { /* how they stand */
    name[0] = person[i] ? 'P' : 'C';
    name[1] = '0' + (person[i] ? i + 1 : i);
    say(15, cy, name, colours[i]);
    bb_ink(17, cy, 8, 1, colours[i], BB_BLACK);
    n = digits(score[i]);
    bb_bnum(25 - n, cy, score[i], n);
  }
}

static void start_game(void) {
  unsigned char i;
  for (i = 0; i < VIPERS; ++i) score[i] = 0;
  lives[0] = lives[1] = 3;
  round_no = 1;
  vipers = person[1] ? 3 : 2;
  state = PLAY;
  start_round();
}

static void play(void) {
  static unsigned int best;
  unsigned char i;
  unsigned int top;
  if (!person[1] && bb_join2()) joining = 1;
  if (wait) {
    if (--wait) return;
    if (round_no < 99) ++round_no;
    if (vipers < VIPERS) ++vipers;
    start_round();
    return;
  }
  if (joining) { /* at once, or if that rival is out from the next round */
    let_in();
    hud();
  }
  turning[0] = stick(bb_joy1_now);
  if (person[1]) turning[1] = stick(bb_joy2_now);
  /* one rival thinks each frame, in turn: their looking ahead is the dearest part */
  for (i = 0; i < VIPERS; ++i) {
    if (++thinker >= vipers) thinker = 0;
    if (alive[thinker] && !person[thinker]) {
      think(thinker);
      break;
    }
  }
  for (i = 0; i < vipers; ++i)
    if (alive[i]) move(i);
  meet();
  if (bb_pop_on && !bb_pop_show(SLOT_POINTS, SPR_POINTS))
    bb_spr_hide(SLOT_POINTS);
  if (tag) { /* which one is yours, as a round begins */
    if (--tag && alive[0])
      bb_spr(SLOT_YOU, SPR_YOU, (int)(vx[0] >> 7) - 12, (int)(vy[0] >> 7) - 24);
    else
      bb_spr_hide(SLOT_YOU);
  }
  lay_egg();
  if (!lives[0] && !(person[1] && lives[1])) {
    bb_spr_hide(SLOT_YOU);
    plate(9, 18);
    say(15, 10, "GAME  OVER", BB_RED);
    say(16, 12, "ROUND   ", BB_LIGHTGREY);
    bb_bscore(22, 12, round_no, 2);
    top = person[1] && score[1] > score[0] ? score[1] : score[0];
    if (best) {
      say(15, 14, top > best ? "NEW BEST!" : "BEST      ", BB_YELLOW);
      if (top <= best) bb_bscore(20, 14, best, 5);
    }
    if (top > best) best = top;
    state = OVER;
    wait = OVER_FRAMES;
  } else if (still_in() < 2 || !person_in())
    end_round();
}

static void title(void) {
  bb_spr_all_hide();
  bb_splits_clear();
  bb_textmode();
  bb_room(ROOM_TITLE);
  for (;;) {
    bb_frame();
    bb_ai_choice(23);
    bb_press_fire(21, BB_WHITE);
    if (bb_btnp(BB_FIRE)) break;
  }
  bb_player_one();
}

int main(void) {
  bb_init();
  bb_music(SONG_COIL);
  person[0] = 1;
  title();
  start_game();
  for (;;) {
    bb_frame();
    if (state == PLAY) {
      do play();
      while (state == PLAY && bb_again());
    } else if (!wait) {
      if (bb_btnp1(BB_LEFT | BB_RIGHT)) title(); /* another level of AI */
      if (bb_btnp1(BB_FIRE)) start_game();
    } else if (--wait == 0)
      say(14, 16, "PRESS  FIRE", BB_WHITE);
  }
}

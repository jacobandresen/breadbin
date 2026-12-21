/* Adder - vipers in a pit, in the C64's bitmap mode.
 * Made with the breadbin Studio.
 *
 *   left/right  curve your viper (the first player: port 2)
 *   fire        start; in port 1, at any time: a second player joins
 *
 * The rules are blip's (blip-spec's adder.spec). A viper never stops, and its whole way stays behind it as a body with
 * gaps in it. A wall or a body puts it out, and pays whoever's body it was 100. Through a gap: 50 a round, once. The
 * last one in has 250. A person who outlasts a rival keeps the life. */

#include <string.h>
#include "bb.h"
#include "assets.h"

#define VIPERS 6
#define GAPS   128
#define NONE   0xff

#define PIT_L                                                                  \
  15 /* the pit's wall, a pixel thick; the floor is 288 x 180 inside it */
#define PIT_R 304
#define PIT_T 14
#define PIT_B 195
#define CELL(x, y)                                                             \
  ((unsigned int)((unsigned char)(y) >> 3) * 40 +                              \
   (unsigned char)((unsigned int)(x) >> 3))

/* a viper goes a pixel a frame; times in frames, 50 a second */
#define START_LEN   21 /* the body it starts with */
#define GAP_EVERY   125
#define GAP_FRAMES  13
#define WAIT_FRAMES 100
#define OVER_FRAMES 100

enum { TITLE, PLAY, OVER };

/* the game's feel: tune it while it plays (the Studio's Tuning sliders, or drag the value) */
unsigned int turn_speed =
  668; /* 65536ths of a turn a frame: half a turn a second */

static const unsigned char colours[VIPERS] = {
  BB_LIGHTGREEN, BB_CYAN, BB_LIGHTBLUE, BB_ORANGE, BB_YELLOW, BB_PINK};
/* How far the rivals see: less in a person's first rounds. */
static const unsigned char looks[3] = {18, 26, 44};

/* The vipers, a person's first: where (128ths of a pixel), which way (0 right, clockwise), how it is being turned. */
static unsigned int vx[VIPERS], vy[VIPERS], way[VIPERS], score[VIPERS];
static signed char turning[VIPERS];
static unsigned char alive[VIPERS], lives[2], person[VIPERS];
static unsigned char vipers, round_no, state, wait, joining, thinker;

/* The gap each viper is leaving: frames to the next one, frames left of this one, and where it began. */
static unsigned char gap_wait[VIPERS], gap_left[VIPERS];
static int from_x[VIPERS], from_y[VIPERS];
/* The gaps left: the middle, and from end to end. In gap_in, each cell's gap (its number and one). */
static int gap_x[GAPS], gap_y[GAPS];
static signed char gap_dx[GAPS], gap_dy[GAPS];
static unsigned char gap_paid[GAPS], gap_of[GAPS], gaps, gap_n;
static unsigned char gap_in[1000];
static unsigned char target[VIPERS], candidate; /* the gap a rival is after */

/* ── what is shown ────────────────────────────────────────────────────── */

static const unsigned char coin_bmp[8] = {0x00, 0x3c, 0x7e, 0x66,
                                          0x66, 0x7e, 0x3c, 0x00};
static const unsigned char heart_bmp[8] = {0x00, 0x66, 0xff, 0xff,
                                           0x7e, 0x3c, 0x18, 0x00};
static const unsigned char blank_bmp[8] = {0x00, 0x00, 0x00, 0x00,
                                           0x00, 0x00, 0x00, 0x00};

static void hud(void) {
  unsigned char k;
  bb_pen(BB_COPY);
  bb_blit(8, 0, coin_bmp, 1, 8);
  bb_bnum(2, 0, score[0], 5);
  for (k = 0; k < 3; ++k)
    bb_blit((int)(35 + k) * 8, 0, k < lives[0] ? heart_bmp : blank_bmp, 1, 8);
  if (person[1]) {
    bb_btext(15, 0, "P2");
    bb_bnum(18, 0, score[1], 5);
    for (k = 0; k < 3; ++k)
      bb_blit((int)(24 + k) * 8, 0, k < lives[1] ? heart_bmp : blank_bmp, 1, 8);
  }
  bb_pen(BB_DRAW);
}

/* A line of text over the pit, in its own colour. */
static void say(unsigned char cx, unsigned char cy, const char *s,
                unsigned char colour) {
  unsigned char n = 0;
  while (s[n]) ++n;
  bb_ink(cx, cy, n, 1, colour, BB_BLACK);
  bb_pen(BB_COPY);
  bb_btext(cx, cy, s);
  bb_pen(BB_DRAW);
}

/* ── the vipers ───────────────────────────────────────────────────────── */

/* Viper i's body at a pixel. A cell keeps the colour of the first body in it: that says whose a body is. */
static void body(unsigned char i, int x, int y) {
  unsigned char *cell = &BB_SCREEN[CELL(x, y)];
  if (!(*cell >> 4))
    *cell = (unsigned char)((colours[i] << 4) | (*cell & 0x0f));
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
  gap_wait[i] = GAP_EVERY;
  gap_left[i] = 0;
  target[i] = NONE;
  for (k = 0; k < START_LEN; ++k) {
    bx -= bb_cos(a);
    by -= bb_sin(a);
    body(i, (int)(bx >> 7), (int)(by >> 7));
  }
  bb_spr(i, SPR_HEAD, x - 2, y - 2);
  bb_spr_color(i, colours[i]);
}

/* An empty pit. */
static void draw_pit(void) {
  static const unsigned char spot_x0[22] = {
    20, 15, 13, 11, 9, 8, 7, 6, 6, 5, 5, 5, 5, 6, 6, 7, 8, 9, 11, 13, 15, 20};
  unsigned char cy, x0, x1;
  unsigned int off;
  bb_bitmap(BB_BLACK, BB_BLACK);
  /* C64 Trick: VIC-II raster split separates the black HUD bar from the warm wooden pit border. */
  bb_split(0, 0, BB_BLACK, BB_BLACK);
  bb_split(1, 1, BB_BLACK, BB_BROWN);
  bb_splits_on(2);
  bb_ink(0, 0, 12, 1, BB_YELLOW, BB_BLACK);
  bb_ink(12, 0, 12, 1, BB_CYAN, BB_BLACK);
  bb_ink(24, 0, 16, 1, BB_PINK, BB_BLACK);
  bb_ink(1, 1, 38, 1, BB_ORANGE, BB_BLACK);
  bb_ink(1, 24, 38, 1, BB_ORANGE, BB_BLACK);
  bb_ink(1, 1, 1, 24, BB_ORANGE, BB_BLACK);
  bb_ink(38, 1, 1, 24, BB_ORANGE, BB_BLACK);
  /* Subtle illuminated circular pit floor via direct Screen RAM paper writes (<1 frame). */
  for (cy = 0; cy < 22; ++cy) {
    x0 = spot_x0[cy];
    x1 = (unsigned char)(39 - x0);
    off = (unsigned int)(cy + 2) * 40 + x0;
    while (x0 <= x1) {
      BB_SCREEN[off++] = BB_DARKGREY;
      ++x0;
    }
  }
  bb_pen(BB_DRAW);
  bb_rect(PIT_L, PIT_T, PIT_R - PIT_L + 1, PIT_B - PIT_T + 1);
  bb_rect(PIT_L - 2, PIT_T - 2, PIT_R - PIT_L + 5, PIT_B - PIT_T + 5);
  bb_rect(PIT_L - 3, PIT_T - 3, PIT_R - PIT_L + 7, PIT_B - PIT_T + 7);
  memset(gap_in, 0, sizeof gap_in);
  gaps = gap_n = 0;
  bb_spr_all_hide();
}

/* Everyone starts somewhere apart: the pit in six, each going after the next one round, or all the other way. */
static void start_round(void) {
  static const unsigned char middle_x[3] = {64, 160, 0}; /* and 256 */
  static const unsigned char ways[6] = {0, 0, 64, 192, 128, 128};
  static unsigned char places[6];
  unsigned char i, j, p, a, back = bb_rnd() & 1;
  int x;
  if (joining) {
    joining = 0;
    person[1] = 1;
    lives[1] = 3;
  }
  draw_pit();
  bb_music(back);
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
  wait = 0;
  hud();
}

static unsigned char still_in(void) {
  unsigned char i, n = 0;
  for (i = 0; i < VIPERS; ++i) n += alive[i];
  return n;
}

static void pay(unsigned char i, unsigned int points) {
  score[i] = score[i] > 65535u - points ? 65535u : score[i] + points;
  if (person[i]) hud();
}

/* Viper i is out, on `killer`'s body (NONE: a wall). A person who outlasted a rival keeps the life. */
static void out(unsigned char i, unsigned char killer) {
  unsigned char k;
  if (!alive[i]) return;
  alive[i] = 0;
  bb_spr_hide(i);
  bb_sfx(SFX_CRASH);
  if (person[i]) {
    for (k = 0; k < vipers && (person[k] || alive[k]); ++k);
    if (k == vipers) --lives[i];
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
  if (along < 0) along = -along;
  return along <= dx * dx + dy * dy;
}

static void through_gap(unsigned char i, int ox, int oy, int nx, int ny) {
  unsigned char g = gap_in[CELL(nx, ny)];
  if (!g) g = gap_in[CELL(ox, oy)];
  if (!g || gap_paid[--g] || !crosses(g, ox, oy, nx, ny)) return;
  gap_paid[g] = 1;
  pay(i, 50 * round_no);
  if (person[i]) bb_sfx(SFX_GAP);
}

/* ── the rivals ───────────────────────────────────────────────────────── */

/* Which side the gap rival i is after lies on: -1 left, 1 right, 0 ahead or none. It takes the nearest it hears of,
 * one more of them each time. */
static signed char gap_side(unsigned char i, int x, int y) {
  unsigned char g = candidate, t = target[i], a = way[i] >> 8;
  int dx, dy, was;
  if (gaps) {
    if (++candidate >= gaps) candidate = 0;
    if (!gap_paid[g] && gap_of[g] != i) {
      if (t == NONE || gap_paid[t])
        t = g;
      else {
        dx = gap_x[t] - x;
        dy = gap_y[t] - y;
        was = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
        dx = gap_x[g] - x;
        dy = gap_y[g] - y;
        if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) < was) t = g;
      }
      target[i] = t;
    }
  }
  if (t == NONE || gap_paid[t]) return 0;
  was = (bb_cos(a) >> 2) * (gap_y[t] - y) - (bb_sin(a) >> 2) * (gap_x[t] - x);
  return was > 400 ? 1 : was < -400 ? -1 : 0;
}

/* Rival i decides how to turn: to the freer side when something is in the way, else toward a gap. */
static void think(unsigned char i) {
  int x = (int)(vx[i] >> 7), y = (int)(vy[i] >> 7);
  unsigned char a = way[i] >> 8, look = looks[round_no > 2 ? 2 : round_no - 1],
                l, r;
  signed char side = gap_side(i, x, y);
  if (bb_ray(x, y, a, look) == look) {
    turning[i] =
      side && bb_ray(x, y, a + (side < 0 ? -40 : 40), look) == look ? side : 0;
    return;
  }
  l = bb_ray(x, y, a - 40, look);
  r = bb_ray(x, y, a + 40, look);
  if (l > r)
    turning[i] = -1;
  else if (r > l)
    turning[i] = 1;
  else if (!turning[i])
    turning[i] = side ? side : (i & 1) ? 1 : -1;
}

/* ── the round ────────────────────────────────────────────────────────── */

/* One viper's frame: it turns, goes on, meets what is there, and leaves its body or a gap. */
static void move(unsigned char i) {
  int ox = (int)(vx[i] >> 7), oy = (int)(vy[i] >> 7), nx, ny;
  unsigned char a;
  if (turning[i] < 0)
    way[i] -= turn_speed;
  else if (turning[i])
    way[i] += turn_speed;
  a = way[i] >> 8;
  vx[i] += bb_cos(a);
  vy[i] += bb_sin(a);
  nx = (int)(vx[i] >> 7);
  ny = (int)(vy[i] >> 7);
  if (--gap_wait[i] == 0) {
    gap_wait[i] = GAP_EVERY;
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
    through_gap(i, ox, oy, nx, ny);
    if (!gap_left[i]) body(i, ox, oy);
  }
  if (gap_left[i] && --gap_left[i] == 0) end_gap(i, nx, ny);
  bb_spr(i, SPR_HEAD, nx - 2, ny - 2);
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

/* The round ends when one viper is left, or no person. */
static void end_round(void) {
  static char name[3];
  unsigned char i, cy = 9, won = alive[0] || (person[1] && alive[1]);
  if (still_in() == 1) {
    for (i = 0; !alive[i]; ++i);
    pay(i, 250);
    bb_sfx(SFX_WIN);
  }
  wait = WAIT_FRAMES;
  say(15, 6, won ? " YOU  WIN " : "ROUND LOST", won ? BB_YELLOW : BB_RED);
  for (i = 0; i < vipers; ++i, ++cy) { /* how they stand */
    name[0] = person[i] ? 'P' : 'C';
    name[1] = '0' + (person[i] ? i + 1 : i);
    say(15, cy, name, colours[i]);
    bb_ink(17, cy, 8, 1, colours[i], BB_BLACK);
    bb_bnum(19, cy, score[i], 5);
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
  unsigned char i;
  if (bb_btnp2(BB_FIRE) && !person[1]) joining = 1;
  if (wait) {
    if (--wait) return;
    if (round_no < 99) ++round_no;
    if (vipers < VIPERS) ++vipers;
    start_round();
    return;
  }
  if (
    joining) { /* a rival's place: at once, or if it is out from the next round */
    joining = 0;
    person[1] = 1;
    lives[1] = 3;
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
  if (!lives[0] && !(person[1] && lives[1])) {
    say(15, 10, "GAME  OVER", BB_RED);
    state = OVER;
    wait = OVER_FRAMES;
  } else if (still_in() < 2 || !(alive[0] || (person[1] && alive[1])))
    end_round();
}

static void title(void) {
  bb_room(ROOM_TITLE);
  for (;;) {
    bb_frame();
    bb_text(14, 21, (bb_frames & 32) ? "PRESS  FIRE" : "           ", BB_WHITE);
    if (bb_btnp2(BB_FIRE)) joining = 1;
    if (bb_btnp(BB_FIRE)) return;
  }
}

int main(void) {
  bb_init();
  bb_music(SONG_PIT);
  person[0] = 1;
  title();
  start_game();
  for (;;) {
    bb_frame();
    if (state == PLAY)
      play();
    else if (!wait) {
      if (bb_btnp1(BB_FIRE)) start_game();
    } else if (--wait == 0)
      say(14, 12, "PRESS  FIRE", BB_WHITE);
  }
}

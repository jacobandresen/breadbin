/* scenes.c - C64 Demo parts written in C (cc65, -Oirs -Cl), called from
 * demo.asm's main loop through cstart.s's jump table. The interrupts, the
 * raster colours and the music stay in assembly (demo.asm); these only move
 * sprites and characters, once a frame. For breadbin's C64 Demo. */
#include <string.h>
#include "demo.h"

/* ── The unicorn stampede ──────────────────────────────────────────────────
 * Four unicorns gallop across a meadow at sunset, each at its own speed
 * (two or three on the screen at a time),
 * their manes running through the rainbow; on the beat they leap, the one
 * on the bar's first beat highest. Sprites 0-7: a body and a mane each. */
#define N 4
#define GROUND 172              /* a unicorn's top line, standing on row 19 (double size: 15 rows of 2) */
#define LAP 504                 /* sprite X goes round in 504 (the PAL wrap) */

static unsigned int ux[N];      /* X, in 16ths of a pixel... */
static unsigned char fx[N];     /* ...the fraction */
static unsigned char speed[N] = { 24, 30, 20, 36 };     /* 16ths of a pixel a frame */
static unsigned char lift[N];   /* how high above the meadow */
static signed char vy[N];       /* climbing (+) or falling (-) */
static const unsigned char bit[8] = { 1, 2, 4, 8, 16, 32, 64, 128 };
static const unsigned char coat[N] = { 1, 10, 15, 3 };  /* white, pink, light grey, cyan (not yellow: the sky) */
static const unsigned char rainbow[8] = { 2, 8, 7, 5, 14, 4, 6, 10 };
/* the sunset, a line at a time down the 96 lines of the middle: dark blue,
 * purple, red, orange, yellow at the horizon */
static const unsigned char sunset[] = { 6, 6, 6, 4, 6, 4, 4, 4, 2, 4, 2, 2, 2, 8, 2, 8, 8, 8, 10, 8, 10, 7, 10, 7, 7, 7 };

static unsigned char s, i, t;

static void place(unsigned char sprite, unsigned int x, unsigned char y) {
  VIC[sprite << 1] = (unsigned char)x;
  VIC[(sprite << 1) + 1] = y;
  if (x & 0x100) VIC[0x10] |= bit[sprite];
  else VIC[0x10] &= ~bit[sprite];
}

void stampede_init(void) {
  /* the sky: the sunset over the middle's first 60 raster lines, then one
   * yellow where the unicorns run (eight sprites on a line steal the cycles
   * the raster loop needs to change colour on time: no change, no ragged edge) */
  for (i = 0; i < 96; ++i) coltab[i] = i < 60 ? sunset[(unsigned char)(i * 26u / 60u)] : 7;
  /* the meadow: rows 19-21, light green, then green */
  for (i = 0; i < 120; ++i) {
    screen[19 * 40 + i] = 0xa0;
    COLOUR[19 * 40 + i] = i < 40 ? 13 : 5;
  }
  /* the unicorns: hires, double size, spread across the lap */
  VIC[0x15] = 0xff;
  VIC[0x17] = 0xff;
  VIC[0x1d] = 0xff;
  VIC[0x1c] = 0;
  VIC[0x1b] = 0;
  for (i = 0; i < N; ++i) {
    ux[i] = i * (LAP / N);
    lift[i] = 0;
    vy[i] = 0;
    VIC[0x27 + i * 2] = coat[i];
  }
}

void stampede_frame(void) {
  for (i = 0; i < N; ++i) {
    /* gallop on */
    t = fx[i] + speed[i];
    fx[i] = t & 15;
    ux[i] += t >> 4;
    if (ux[i] >= LAP) ux[i] -= LAP;
    /* leap on the beat (out of step: each unicorn on its own beat of the bar) */
    if (flash >= 3 && lift[i] == 0 && ((beats + i) & 1) == 0) vy[i] = flash == 5 ? 7 : 5;
    if (vy[i] || lift[i]) {
      if ((signed char)lift[i] + vy[i] <= 0) {
        lift[i] = 0;
        vy[i] = 0;
      } else {
        lift[i] += vy[i];
        if ((frame & 1) == 0) --vy[i];
      }
    }
    /* the legs: galloping on the ground, tucked (the second step) in the air */
    s = i << 1;
    sprite_ptr[s] = SPR_BODY + (lift[i] ? 1 : ((frame >> 2) + i) & 1);
    sprite_ptr[s + 1] = SPR_MANE + (lift[i] ? 1 : ((frame >> 2) + i) & 1);
    VIC[0x28 + s] = rainbow[((frame >> 2) + i * 3) & 7];
    place(s, ux[i], GROUND - lift[i]);
    place(s + 1, ux[i], GROUND - lift[i]);
  }
}

/* ── The rainbow bridge ────────────────────────────────────────────────────
 * A starry night: a rainbow of six bands in characters arcs over the middle
 * of the screen, its colours rolling a band on every beat; three unicorns
 * walk up over it and down the other side, the moon looking on. The arc is
 * worked out once (squares added up, no multiplying in the loops); a frame
 * only moves the sprites and twinkles a star. Sprites 0-5 the unicorns
 * (body, mane), 6 the moon. */
#define CX 160                  /* the arc's centre, in screen pixels: column 20 ... */
#define CY 176                  /* ... the top of row 22 */
#define R_IN 64                 /* the inner band's radius; each band 8 pixels on */
#define R_OUT 112               /* the outer band's top: where the unicorns walk */
#define NB 3                    /* unicorns */
#define NSTAR 24
#define AROWS 15                /* the rows the arc can reach: 7 .. 21 */

static unsigned char arcy[R_OUT];           /* the walk's height over CY at dx (0..111) */
/* the arc as spans: per row and band (0 outside .. 5 inside), the columns
 * it covers on the left half (span_lo..span_hi, 255: none); the right half
 * is the mirror (column 39 - c). 180 bytes, where a list of every cell
 * took 1080: the C block has to fit beside the tune. */
static unsigned char span_lo[AROWS * 6], span_hi[AROWS * 6];
static unsigned int star_at[NSTAR];
static unsigned int bx[NB];
static unsigned char roll, lastbeat;
static unsigned int sq_col[20];
static unsigned char row, col;

static const unsigned char bands12[12] = { 2, 8, 7, 5, 14, 4, 2, 8, 7, 5, 14, 4 };  /* (no % 6: a call in cc65) */
static unsigned char paint_left;    /* thirds of the arc still to paint after a beat */

/* a third of the arc's colours, five rows (the whole arc is more than a frame's time in C) */
static void paint_arc(unsigned char third) {
  unsigned char r, b, c, k, colour;
  volatile unsigned char *p = COLOUR + 7 * 40 + third * (5 * 40);
  const unsigned char *bc = bands12 + roll;
  k = third * 5 * 6;
  for (r = 0; r < 5; ++r, p += 40) {
    for (b = 0; b < 6; ++b, ++k) {
      if (span_lo[k] == 255) continue;
      colour = bc[b];
      for (c = span_lo[k]; c <= span_hi[k]; ++c) {
        p[c] = colour;
        p[39 - c] = colour;
      }
    }
  }
}

void bridge_init(void) {
  unsigned int d2, dy2, x2, y2, r;
  unsigned char y, dy, k;
  static const unsigned int band_r2[7] = { 64u * 64, 72u * 72, 80u * 80, 88u * 88, 96u * 96, 104u * 104, 112u * 112 };
  /* the walk: y = sqrt(R_OUT^2 - dx^2), dx from 0 up, y only ever coming down */
  y = R_OUT;
  y2 = (unsigned int)R_OUT * R_OUT;
  x2 = 0;
  for (r = 0; r < R_OUT; ++r) {
    while (y2 > (unsigned int)R_OUT * R_OUT - x2) {
      y2 -= 2 * y - 1;
      --y;
    }
    arcy[r] = y;
    x2 += 2 * r + 1;
  }
  /* the left half's columns: each one's distance from the centre, squared */
  for (col = 0; col < 20; ++col) {
    r = CX - (col * 8 + 4);
    sq_col[col] = r * r;
  }
  memset(span_lo, 255, sizeof span_lo);
  for (row = 7; row < 22; ++row) {
    dy = CY - (row * 8 + 4);
    dy2 = (unsigned int)dy * dy;
    for (col = 0; col < 20; ++col) {
      d2 = sq_col[col] + dy2;
      if (d2 < band_r2[0] || d2 >= band_r2[6]) continue;
      for (y = 0; d2 >= band_r2[y + 1]; ++y) {}
      k = (row - 7) * 6 + 5 - y;
      if (span_lo[k] == 255) span_lo[k] = col;
      span_hi[k] = col;
      screen[row * 40 + col] = 0xa0;
      screen[row * 40 + 39 - col] = 0xa0;
    }
  }
  roll = 0;
  paint_arc(0);
  paint_arc(1);
  paint_arc(2);
  /* the stars, where the arc isn't */
  t = 77;               /* (a little random number generator: t = t * 5 + 17) */
  for (y = 0; y < NSTAR; ++y) {
    do {
      t = t * 5 + 17;
      row = 7 + (t >> 4) % 14;
      t = t * 5 + 17;
      r = row * 40 + t % 40;
    } while (screen[r] != 0x20);        /* (not on the arc, nor on another star) */
    star_at[y] = r;
    screen[r] = 46;     /* a full stop */
    COLOUR[r] = 1;
  }
  /* the unicorns, single size, a third of the way apart; the moon */
  VIC[0x15] = 0x7f;
  VIC[0x17] = 0x40;
  VIC[0x1d] = 0x40;
  VIC[0x1c] = 0;
  VIC[0x1b] = 0;
  for (i = 0; i < NB; ++i) {
    bx[i] = i * 90;
    VIC[0x27 + i * 2] = coat[i];
  }
  sprite_ptr[6] = SPR_BASE + 5;
  VIC[0x2d] = 15;
  place(6, 300, 58);
}

void bridge_frame(void) {
  unsigned int x, dx;
  unsigned char y;
  /* the rainbow rolls a band on every beat */
  if (beats != lastbeat) {
    lastbeat = beats;
    if (++roll == 6) roll = 0;
    paint_left = 3;
  }
  if (paint_left) paint_arc(--paint_left);
  /* a star twinkles */
  t = frame % NSTAR;
  COLOUR[star_at[t]] = (frame & 32) ? 15 : ((frame & 8) ? 1 : 12);
  for (i = 0; i < NB; ++i) {
    /* walk: a pixel a frame, from the far left over the bridge and on */
    if (++bx[i] >= 270) bx[i] = 0;
    x = CX - 135 + bx[i];               /* the hooves' screen x */
    dx = x > CX ? x - CX : CX - x;
    y = dx < R_OUT ? arcy[dx] : 0;      /* how high the bridge is there ... */
    if (y > 5) y -= 5;                  /* ... less a little: the arc's blocks round down */
    s = i << 1;
    sprite_ptr[s] = SPR_BODY + ((frame >> 3) & 1);
    sprite_ptr[s + 1] = SPR_MANE + ((frame >> 3) & 1);
    VIC[0x28 + s] = rainbow[((frame >> 2) + i * 2) & 7];
    /* the sprite's corner: hooves at its row 15, its body 12 pixels left of them */
    place(s, x + 24 - 12, CY + 50 - 15 - y);
    place(s + 1, x + 24 - 12, CY + 50 - 15 - y);
  }
}

/* ── The rainbow flight ────────────────────────────────────────────────────
 * A big unicorn flies through the night on a slow wave, a trail of rainbow
 * stardust streaming out behind it: every other frame the middle rows move a
 * column left (memmove: cc65's is assembly) and the column behind the
 * unicorn gets sparkles in a checker at its height, a star now and then.
 * Only the ten rows the trail can reach move (fifteen were more than a
 * frame's time in C); the rows above and below keep still stars that
 * twinkle: far away, so they don't seem to move. On the beat it
 * leaps the wave a little higher. Sprites 0-1 (double size). */
#define FX 168                  /* the unicorn's left edge, in screen pixels */
#define TAILCOL (FX / 8 + 1)    /* the column its tail leaves the trail in */
#define TOP 9                   /* the rows the trail can reach: 9 .. 18 (they move) */
#define ROWS 10
static const signed char wave[32] = { 0, 3, 6, 9, 11, 13, 15, 16, 16, 16, 15, 13, 11, 9, 6, 3,
                                      0, -3, -6, -9, -11, -13, -15, -16, -16, -16, -15, -13, -11, -9, -6, -3 };
static unsigned char fy, phase, kick, seed;

void flight_init(void) {
  VIC[0x15] = 0x03;
  VIC[0x17] = 0x03;
  VIC[0x1d] = 0x03;
  VIC[0x1c] = 0;
  VIC[0x1b] = 0;
  VIC[0x27] = 1;
  phase = 0;
  kick = 0;
  seed = 99;
  /* the still stars, above and below the moving rows */
  for (row = 0; row < 12; ++row) {
    seed = seed * 5 + 17;
    col = seed % 40;
    t = row < 6 ? 7 + (row & 1) : 19 + (row % 3);
    screen[t * 40 + col] = 46;
    COLOUR[t * 40 + col] = 12;
  }
}

void flight_frame(void) {
  unsigned char r, top;
  volatile unsigned char *p, *q;
  /* the wave, a step every 4 frames, and a lift on the beat that settles */
  if ((frame & 3) == 0) ++phase;
  if (flash == 5) kick = 12;
  else if (kick && (frame & 1)) --kick;
  /* (the sprite's top line: the middle of the rows, the wave, the kick) */
  fy = 50 + TOP * 8 + 40 + wave[phase & 31] - kick;
  /* wings: the legs tucked and stretched, fast */
  sprite_ptr[0] = SPR_BODY + ((frame >> 2) & 1);
  sprite_ptr[1] = SPR_MANE + ((frame >> 2) & 1);
  VIC[0x28] = rainbow[(frame >> 2) & 7];
  place(0, FX + 24, fy);
  place(1, FX + 24, fy);
  if (frame & 1) return;
  /* the trail: everything a column left ... */
  p = screen + TOP * 40;                /* (pointers stepped a row on: no multiplying) */
  q = COLOUR + TOP * 40;
  for (r = 0; r < ROWS; ++r, p += 40, q += 40) {
    memmove((void *)p, (void *)(p + 1), TAILCOL);
    memmove((void *)q, (void *)(q + 1), TAILCOL);
  }
  /* ... and a new column at the tail: three rows of stardust at the
   * unicorn's middle (its body: 18-24 pixels down) */
  top = (unsigned char)((fy - 50 + 14) >> 3);
  p = screen + TOP * 40 + TAILCOL;
  q = COLOUR + TOP * 40 + TAILCOL;
  for (r = TOP; r < TOP + ROWS; ++r, p += 40, q += 40) {
    if (r >= top && r < top + 3 && ((frame >> 1) + r) & 1) {
      /* stardust: sparkles (character 30) in a checker, the rainbow along it */
      *p = 30;
      *q = rainbow[(unsigned char)(r - top + (frame >> 1)) & 7];
    } else {
      seed = seed * 5 + 17;
      *p = seed < 12 ? 46 : 0x20;        /* a star, now and then */
      *q = seed < 4 ? 15 : 1;
    }
  }
}

/* ── The unicorn carousel ──────────────────────────────────────────────────
 * Four unicorns ride round a merry-go-round under a striped canopy: at the
 * front double size, facing right, over the others; at the back small,
 * facing left (the mirrored shapes), behind. The ride speeds up on the beat.
 * Each frame the four are sorted by depth: the nearest gets sprites 0-1,
 * which the VIC draws over the rest. */
#define RX 104                  /* the ride's half width, pixels */
static unsigned char spin, speed16, depth[4], who[4];

void carousel_init(void) {
  /* the canopy: rows 8-9 in stripes, a fringe under it; the pole; the floor */
  for (col = 0; col < 40; ++col) {
    t = (col >> 1) & 1;
    screen[8 * 40 + col] = 0xa0;
    COLOUR[8 * 40 + col] = t ? 2 : 1;
    screen[9 * 40 + col] = t ? 0xa0 : 0x20;
    COLOUR[9 * 40 + col] = 2;
    screen[20 * 40 + col] = 0xa0;
    COLOUR[20 * 40 + col] = (col >> 1) & 1 ? 7 : 8;
  }
  for (row = 10; row < 20; ++row) {
    screen[row * 40 + 19] = 0xa0;
    screen[row * 40 + 20] = 0xa0;
    COLOUR[row * 40 + 19] = 7;
    COLOUR[row * 40 + 20] = 15;
  }
  VIC[0x15] = 0xff;
  VIC[0x1c] = 0;
  VIC[0x1b] = 0;
  spin = 0;
  speed16 = 16;
}

void carousel_frame(void) {
  unsigned char a, k, j, s2, x, y, front;
  /* round it goes: faster on the beat, settling back */
  if (flash == 5) speed16 = 48;
  else if (speed16 > 16) --speed16;
  spin += speed16 >> 4;
  /* each unicorn's depth: the cosine of its angle (big: in front) */
  for (k = 0; k < 4; ++k) {
    depth[k] = sine[(unsigned char)(spin + k * 64 + 64)];
    who[k] = k;
  }
  /* nearest first (four: a few swaps) */
  for (k = 1; k < 4; ++k)
    for (j = k; j && depth[who[j]] > depth[who[j - 1]]; --j) {
      t = who[j];
      who[j] = who[j - 1];
      who[j - 1] = t;
    }
  for (k = 0; k < 4; ++k) {
    i = who[k];
    a = spin + i * 64;
    front = depth[i] >= 128;
    s2 = k << 1;
    /* x round the pole, y a little lower in front (the ride's tilt) */
    x = sine[a];
    y = depth[i] >> 3;
    /* up and down on the poles, out of step */
    y += sine[(unsigned char)(frame * 4 + i * 64)] >> 5;
    t = (frame >> 3) & 1;
    sprite_ptr[s2] = (front ? SPR_BODY : SPR_BODY_L) + t;
    sprite_ptr[s2 + 1] = (front ? SPR_MANE : SPR_MANE_L) + t;
    VIC[0x27 + s2] = coat[i];
    VIC[0x28 + s2] = rainbow[((frame >> 2) + i * 2) & 7];
    if (front) {                        /* double size, over the pole */
      VIC[0x17] |= 3 << s2;
      VIC[0x1d] |= 3 << s2;
      VIC[0x1b] &= ~(3 << s2);
    } else {                            /* single size, behind the pole */
      VIC[0x17] &= ~(3 << s2);
      VIC[0x1d] &= ~(3 << s2);
      VIC[0x1b] |= 3 << s2;
    }
    /* (double size: 48 wide, 42 high; the ride's centre at screen x 160) */
    place(s2, 24 + 160 - RX + ((unsigned int)x * (2 * RX) >> 8) - (front ? 24 : 12), 50 + 96 + y - (front ? 21 : 0));
    place(s2 + 1, 24 + 160 - RX + ((unsigned int)x * (2 * RX) >> 8) - (front ? 24 : 12), 50 + 96 + y - (front ? 21 : 0));
  }
}

/* ── Unicorns in space ─────────────────────────────────────────────────────
 * Deep space's starfield (demo.asm's stars_init/stars_frame, called from
 * here) with three unicorns drifting through it on slow Lissajous loops,
 * each facing the way it goes, its mane through the rainbow; the beat
 * kicks them along their loops. Sprites 0-5, double size. */
static unsigned char drift, oldx[3];

void space_unicorns_init(void) {
  stars_init();
  VIC[0x15] = 0x3f;
  VIC[0x17] = 0x3f;
  VIC[0x1d] = 0x3f;
  VIC[0x1c] = 0;
  VIC[0x1b] = 0;
  VIC[0x10] = 0;
  for (i = 0; i < 3; ++i) VIC[0x27 + i * 2] = coat[i];
  drift = 0;
}

void space_unicorns_frame(void) {
  unsigned char x, y, a;
  stars_frame();
  drift += flash == 5 ? 4 : 1;
  for (i = 0; i < 3; ++i) {
    s = i << 1;
    a = drift + i * 85;
    /* x: 40 + 0..240 (a sine across), y: 70 + 0..120 (twice as fast, a figure of eight) */
    x = sine[a] - (sine[a] >> 4);
    y = 70 + (sine[(unsigned char)(a * 2 + i * 40)] >> 1) - (sine[(unsigned char)(a * 2 + i * 40)] >> 3);
    t = (frame >> 3) & 1;
    /* facing the way it goes: right while x grows */
    sprite_ptr[s] = (x >= oldx[i] ? SPR_BODY : SPR_BODY_L) + t;
    sprite_ptr[s + 1] = (x >= oldx[i] ? SPR_MANE : SPR_MANE_L) + t;
    oldx[i] = x;
    VIC[0x28 + s] = rainbow[((frame >> 2) + i * 3) & 7];
    place(s, 40 + x, y);
    place(s + 1, 40 + x, y);
  }
}

/* ── The hurdle race ───────────────────────────────────────────────────────
 * A unicorn gallops along a meadow and leaps the rainbow hurdles that come
 * at it, a new one on the beat. The meadow and the hurdles scroll smoothly:
 * demo.asm's raster loop (barson = 2, as for the big scroller's tech-tech)
 * sets the middle's fine scroll from coltab, one value for every line here;
 * each 8 pixels the hurdle rows move a column (memmove) and a new column
 * comes in on the right, under the 38-column border. Sprites 0-1. */
#define HROW 16                 /* the hurdles: rows 16-18, the meadow 19-21 */
#define SPEED 2                 /* pixels a frame */
#define UX 104                  /* the unicorn's x (sprite coordinates) */
#define NH 4

static unsigned char xs, since, want;
static unsigned int hx[NH];     /* each hurdle's sprite x (0: none) */
static unsigned char hlift;
static signed char hvy;
static const unsigned char hcol[3] = { 2, 7, 14 };   /* a hurdle: red, yellow, light blue */

void hurdles_init(void) {
  for (i = 0; i < 120; ++i) {
    screen[19 * 40 + i] = 0xa0;
    COLOUR[19 * 40 + i] = i < 40 ? 13 : 5;
  }
  VIC[0x15] = 3;
  VIC[0x17] = 3;
  VIC[0x1d] = 3;
  VIC[0x1c] = 0;
  VIC[0x1b] = 0;
  VIC[0x10] = 0;
  VIC[0x27] = 1;
  memset(hx, 0, sizeof hx);
  xs = 7;
  since = 0;
  want = 0;
  hlift = 0;
  hvy = 0;
}

void hurdles_frame(void) {
  unsigned char *p;
  /* a hurdle wanted on the beat (not too close to the last) */
  if (flash == 5 || flash == 3) want = 1;
  /* the scroll: fine, then a column */
  if (xs < SPEED) {
    xs += 8 - SPEED;
    p = (unsigned char *)screen + HROW * 40;
    memmove(p, p + 1, 3 * 40 - 1);
    memmove((unsigned char *)COLOUR + HROW * 40, (unsigned char *)COLOUR + HROW * 40 + 1, 3 * 40 - 1);
    ++since;
    t = want && since >= 8;
    if (t) {
      since = 0;
      want = 0;
      for (i = 0; i < NH && hx[i]; ++i) {}
      if (i < NH) hx[i] = 24 + 39 * 8;
    }
    for (i = 0; i < 3; ++i) {
      screen[(HROW + i) * 40 + 39] = t ? 0xa0 : 0x20;
      COLOUR[(HROW + i) * 40 + 39] = hcol[i];
    }
  } else {
    xs -= SPEED;
  }
  memset(coltab, 0xc0 | xs, 96);   /* (38 columns: the new column comes in unseen) */
  /* the hurdles on their way: one near enough, on the ground, means a leap */
  for (i = 0; i < NH; ++i) {
    if (!hx[i]) continue;
    hx[i] -= SPEED;
    if (hx[i] < 24) hx[i] = 0;
    else if (hlift == 0 && hvy == 0 && hx[i] > UX + 24 && hx[i] < UX + 44) hvy = 7;
  }
  if (hvy || hlift) {
    if ((signed char)hlift + hvy <= 0) {
      hlift = 0;
      hvy = 0;
    } else {
      hlift += hvy;
      if (frame & 1) --hvy;
    }
  }
  t = hlift ? 1 : (frame >> 2) & 1;
  sprite_ptr[0] = SPR_BODY + t;
  sprite_ptr[1] = SPR_MANE + t;
  VIC[0x28] = rainbow[(frame >> 2) & 7];
  place(0, UX, GROUND - hlift);
  place(1, UX, GROUND - hlift);
}

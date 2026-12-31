/* Warlock - candlelit dungeon maze shooter (1P or 2P co-op), implementing
 * blip-spec's warlock for the C64.
 *
 *   joystick 4-way  walk & aim       tap fire   cast bolt (hold: 6/sec)
 *   hold fire       cast Reveal (shows wraiths, cleans adjacent stone, calls hounds)
 *   bolt right after Reveal = piercing Arcane Lance!
 *
 * Cleanse every cursed stone and slay every monster to open the way down: its seal has the number of what is left, and a
 * wisp shows what is next. */

#include <string.h>

#include "bb.h"
#include "assets.h"
#include "bbpop.h"
#include "bbgame.h"

#define MAP_W     15
#define MAP_H     13
#define PANEL     30 /* the first column right of the cellar */

#define MAX_BOLTS 3
#define MAX_FB    6
#define MAX_MON   10
#define MAX_POT   6

enum { D_UP, D_RIGHT, D_DOWN, D_LEFT };
static const signed char ddx[4] = {0, 1, 0, -1};
static const signed char ddy[4] = {-1, 0, 1, 0};

enum { C_FLOOR, C_WALL, C_STONE, C_CLEAN, C_EXIT, C_GATE, C_CIRCLE };
enum { ST_TITLE, ST_PLAY, ST_SPELL, ST_CONT };
enum { MK_NONE, MK_IMP, MK_WRAITH, MK_HOUND, MK_GARGOYLE };
enum { PK_NONE, PK_GOLD, PK_HASTE, PK_LIFE };

/* The chambers are rooms in MAP, all those after the title: 15 by 13 squares at the top left, a tile for each. Bricks
 * are wall, the "map ..." tiles stones, gates, the way down and the warlock's circles; a letter is who starts there: A
 * the apprentices, I an imp, W a wraith, H a hound, G a gargoyle. The last chamber is the warlock's. The room has its
 * name and what he says there, too, and both again for when it is met further below, mirrored. */
#define CHAMBERS  (ROOM_COUNT - 1)
#define LETTER(c) ((c) & 63)

/* What the warlock says in a fight. */
static const char *const taunts[7] = {
  "YOU WILL NOT LEAVE.",      "BURN, LITTLE WIZARD.", "MY TOWER, MY RULES.",
  "IS THAT YOUR BEST SPELL?", "MIND YOUR ROBES.",     "AGAIN!",
  "I AM NOT A VAMPIRE."};
static const char *spoken;    /* his last words */
static unsigned char taunt_t; /* and for how long yet */

static const unsigned char sc_sx[5] = {7, 11, 9, 5, 3};
static const unsigned char sc_sy[5] = {3, 5, 9, 9, 5};

/* the game's feel: tune it while it plays (the Studio's Tuning sliders, or drag the values) */
unsigned char step_time = 6; /* frames from one cell to the next */
unsigned char bolt_wait = 9; /* and from one bolt to the next */

static unsigned char grid[MAP_H][MAP_W];
static unsigned char state;
static unsigned char chamber, two_player, stones_left, fell_in_chamber;
static unsigned char double_active, double_next;
static unsigned char chamber_wait;
static unsigned int cont_t;
static unsigned long score, best;

static unsigned char wtx[2], wty[2], wpx[2], wpy[2], wdir[2];
static unsigned char wstep[2], wstep_max[2], wlives[2], walive[2];
static unsigned char wdown[2], whurt[2], wbolt_cd[2], wfire_hold[2];
static unsigned int whaste[2];
static unsigned char wstart_tx[2], wstart_ty[2];
#define UP(p) (walive[p] && !wdown[p]) /* on his feet */

static unsigned char bon[MAX_BOLTS], bdir[MAX_BOLTS];
static unsigned char
  blance[MAX_BOLTS]; /* a lance: 1 and the monsters it has been through */
static int bx[MAX_BOLTS], by[MAX_BOLTS];
static unsigned int bolts_cast;

static unsigned char fbon[MAX_FB], fbdir[MAX_FB];
static int fbx[MAX_FB], fby[MAX_FB];
static unsigned int fireballs_cast;
static unsigned char last_fb_dir;

static unsigned char mkind[MAX_MON], mtx[MAX_MON], mty[MAX_MON], mdir[MAX_MON],
  mroam[MAX_MON];
static unsigned char mstep[MAX_MON], mflick[MAX_MON], mpounce[MAX_MON];
static unsigned char malert[MAX_MON], mdestx[MAX_MON], mdesty[MAX_MON];
static unsigned char mwings[MAX_MON], mfire_t[MAX_MON];
static unsigned int msteps[MAX_MON];
static unsigned char mon_left, mon_init;

static unsigned char whelp_on, whelp_done, whelp_tx, whelp_ty, whelp_dir,
  whelp_step_t;
static unsigned int whelp_t, whelp_steps;

static unsigned char warlock_wards, warlock_circle, warlock_phase, warlock_t;
static unsigned char circle_x[4], circle_y[4], circle_sealed[4];

static unsigned char pot_kind[MAX_POT], pot_tx[MAX_POT], pot_ty[MAX_POT];
static unsigned int pot_t[MAX_POT];

static unsigned char gate_n, gate_x[2], gate_y[2], gate_cd;
static unsigned char exit_x, exit_y;

#define MAX_STONES 2
static unsigned char stone_n, stone_x[MAX_STONES], stone_y[MAX_STONES],
  stone_lit[MAX_STONES];

static unsigned char reveal_t, reveal_cd, lance_win, reveal_x, reveal_y;
static unsigned int reveals_cast;

static unsigned char sc_showing, sc_idx, sc_order[5], sc_done[5];
static unsigned int sc_t;

#define NOWHERE 255
static unsigned char way_walls[MAP_W * MAP_H], way_steps[MAP_W * MAP_H];
static ai_word way_queue[MAP_W * MAP_H];
static AiMap way = {MAP_W * MAP_H, MAP_W, way_walls, way_steps,
                    way_queue,     0,     0};
static unsigned char way_goal, way_shut; /* what the map was made for */

static unsigned char is_mirrored(unsigned char ch) {
  return (ch - 1) / CHAMBERS & 1;
}

static unsigned char extra_imp_count(unsigned char ch) {
  if (ch <= CHAMBERS) return 0;
  ch -= CHAMBERS;
  return ch > 5 ? 5 : ch;
}

static unsigned char left_to_do(void) {
  return stones_left + mon_left + whelp_on + warlock_wards;
}
#define way_down_open() (!left_to_do())

/* Where the sprite of a figure on square t goes, across or (a pixel up) down */
#define AT(t) ((int)(unsigned char)((t) << 4) - 4)

/* The wisp (below): a light on its way. */
static int light_x, light_y;
static unsigned int idle_t; /* frames since something got done */
static unsigned char
  bringing; /* and for how long yet the light of that flies */

static void add_score(unsigned int pts) {
  score += double_active ? pts * 2 : pts;
}

/* Points that rise from a square. */
static void pay_at(unsigned int pts, unsigned char tx, unsigned char ty,
                   unsigned char color) {
  add_score(pts);
  bb_pop(SPR_POINTS, (tx << 4) + 8, (ty << 4) + 4,
         double_active ? pts * 2 : pts, 1, color);
}

/* ---- the cellar ----
 * light[] says for every tile of the screen how much light falls there: 0 the dark, 1..3 a candle's or a torch's, 4 at a
 * cleansed stone. The same tiles are drawn in warmer colours the more light there is. */
static unsigned char light[24 * 40];
static const unsigned char floor_ink[5] = {BB_DARKGREY, BB_BROWN, BB_BROWN,
                                           BB_ORANGE, BB_YELLOW};
static const unsigned char wall_ink[5] = {BB_DARKGREY, BB_BROWN, BB_RED,
                                          BB_PINK, BB_YELLOW};
static const unsigned int cell_at[MAP_H] = {0,   80,  160, 240, 320, 400, 480,
                                            560, 640, 720, 800, 880, 960};

/* Torches and banners hang on the walls, candles and bones are on the floor. */
enum { D_NONE, D_TORCH, D_BANNER, D_CANDLES, D_BONES, D_SKULL, D_SKULL_NOSE };
static unsigned char decor[MAP_H][MAP_W];
#define MAX_LAMPS 14
static unsigned char lamp_n, lamp_x[MAX_LAMPS], lamp_y[MAX_LAMPS];

static unsigned char relight_y, relight_end,
  relight_x; /* the rows still to draw where a stone was lit */

/* How far apart two places are */
static unsigned char gap(unsigned char a, unsigned char b) {
  return a > b ? a - b : b - a;
}

/* Light at tile x, y, up to 4 tiles away, brightest in the middle: a level brighter for a cleansed stone. */
static void add_light(unsigned char x, unsigned char y, unsigned char more) {
  /* how wide each level is, by rows from the middle */
  static const unsigned char half[3][4] = {
    {4, 4, 3, 2}, {3, 2, 1, 0}, {1, 1, 0, 0}};
  static const unsigned char high[3] = {3, 2, 1};
  static unsigned char level, v, w, cx, cy, end;
  static unsigned char *l;
  for (level = 0; level < 3; ++level) {
    v = level + 1 + (level ? more : 0);
    for (cy = y - high[level]; cy != y + high[level] + 1; ++cy) {
      if (cy >= 24) continue;
      w = half[level][gap(cy, y)];
      end = x + w;
      if (end > 39) end = 39;
      l = light + cell_at[cy >> 1];
      if (cy & 1) l += 40;
      for (cx = x > w ? (unsigned char)(x - w) : 0; cx <= end; ++cx) {
        if (l[cx] < v) l[cx] = v;
      }
    }
  }
}

static unsigned char is_wall(unsigned char tx, unsigned char ty) {
  return tx >= MAP_W || ty >= MAP_H || grid[ty][tx] == C_WALL;
}

/* No lamp less than so many steps from here. */
static unsigned char apart(unsigned char tx, unsigned char ty,
                           unsigned char steps) {
  static unsigned char i;
  for (i = 0; i < lamp_n; ++i)
    if (gap(lamp_x[i], tx) + gap(lamp_y[i], ty) < steps) return 0;
  return 1;
}

static void put_lamp(unsigned char tx, unsigned char ty, unsigned char what) {
  if (lamp_n == MAX_LAMPS) return;
  lamp_x[lamp_n] = tx;
  lamp_y[lamp_n++] = ty;
  decor[ty][tx] = what;
}

/* The cell being dressed: `around` is grid's from the cell above it on, so [0] is above, [14] left, [15] the cell,
 * [16] right and [30] below; `dress` the same in decor. (One step of a pointer is far quicker than grid[y][x].) */
static unsigned char *around, *dress;

/* A floor cell with nothing that matters on it or beside it. */
static unsigned char idle_floor(void) {
  return around[15] == C_FLOOR && !dress[15] && around[0] < C_STONE &&
         around[30] < C_STONE && around[14] < C_STONE && around[16] < C_STONE;
}

/* Hang the torches and banners, set out candles and bones, and let the lamps shine. */
static void dress_cellar(void) {
  static unsigned char x, y, n, torches;
  memset(light, 0, sizeof light);
  memset(decor, D_NONE, sizeof decor);
  lamp_n = 0;
  for (x = 1; x < MAP_W - 1; ++x) { /* the top wall */
    if (grid[1][x] != C_WALL && x % 3 == 0 && apart(x, 0, 5))
      put_lamp(x, 0, D_TORCH);
  }
  around = grid[0];
  for (y = 1; y < MAP_H - 1; ++y, ++around) {
    for (x = 1, ++around; x < MAP_W - 1; ++x, ++around) {
      if (around[15] == C_WALL && around[30] != C_WALL &&
          (unsigned char)(x * 7 + y * 13) % 3 == 0 && apart(x, y, 5))
        put_lamp(x, y, D_TORCH);
    }
  }
  torches = lamp_n;
  decor[wstart_ty[0]][wstart_tx[0]] =
    D_BONES; /* (keeps the wizards' first cells free; undone below) */
  decor[wstart_ty[0] + 1][wstart_tx[0]] = D_BONES;
  around = grid[0];
  dress = decor[0];
  for (y = 1; y < MAP_H - 1;
       ++y, ++around, ++dress) { /* candles stand in the corners */
    for (x = 1, ++around, ++dress; x < MAP_W - 1; ++x, ++around, ++dress) {
      if (around[15] != C_FLOOR) continue;
      n = (around[14] == C_WALL) + (around[16] == C_WALL) +
          (around[0] == C_WALL) + (around[30] == C_WALL);
      if (n >= 2 && lamp_n < torches + 4 && idle_floor() && apart(x, y, 4))
        put_lamp(x, y, D_CANDLES);
    }
  }
  for (n = 0; n < lamp_n; ++n)
    add_light((unsigned char)(lamp_x[n] << 1),
              (unsigned char)((lamp_y[n] << 1) + 1), 0);
  n = 0;
  around = grid[0];
  dress = decor[0];
  for (y = 1; y < MAP_H - 1; ++y, ++around, ++dress) {
    for (x = 1, ++around, ++dress; x < MAP_W - 1; ++x, ++around, ++dress) {
      if (around[15] == C_WALL) {
        if (((x ^ y) & 3) == 1 && around[30] != C_WALL && !dress[15] &&
            !dress[14] && !dress[16])
          dress[15] = D_BANNER;
      } else if (y > 6 && !n && around[30] == C_WALL && around[31] == C_WALL &&
                 around[16] == C_FLOOR && !dress[16] && around[17] < C_STONE &&
                 idle_floor()) {
        dress[15] = D_SKULL;
        dress[16] = D_SKULL_NOSE;
        n = 1;
      } else if ((unsigned char)(x * 5 + y * 3) % 19 == 0 && idle_floor()) {
        dress[15] = D_BONES;
      }
    }
  }
  decor[wstart_ty[0]][wstart_tx[0]] = D_NONE;
  decor[wstart_ty[0] + 1][wstart_tx[0]] = D_NONE;
}

/* Old brick in the dark: a brick shows here and there, in courses. */
static unsigned char dark_brick(unsigned char x, unsigned char y) {
  x += y & 1;
  return ((x >> 1) * 5 + y * 3) % 7 < 2 ? TILE_DARK_BRICKS + (x & 1) : ' ';
}

/* The potion on this cell, or MAX_POT */
static unsigned char pot_at(unsigned char tx, unsigned char ty) {
  static unsigned char k;
  for (k = 0; k < MAX_POT; ++k)
    if (pot_kind[k] && pot_tx[k] == tx && pot_ty[k] == ty) break;
  return k;
}

static void draw_cell(unsigned char tx, unsigned char ty) {
  static const unsigned char part[4] = {0, 1, 4, 5}; /* of a wide picture */
  static unsigned char c, d, k, t, ink, open_below;
  static unsigned char tile[4], color[4];
  static unsigned char *at, *lit;
  static unsigned int off;

  if (ty >= MAP_H - 1) return;
  off = cell_at[ty] + (tx << 1);
  lit = light + off;
  c = grid[ty][tx];
  d = decor[ty][tx];
  t = 0;
  if (c == C_WALL) {
    color[0] = wall_ink[lit[0]];
    color[1] = wall_ink[lit[1]];
    color[2] = wall_ink[lit[40]];
    color[3] = wall_ink[lit[41]];
    open_below = !is_wall(tx, ty + 1);
    k = ty && !is_wall(tx, ty - 1);
    tile[0] = TILE_LEDGE_LEFT + k;
    tile[1] = TILE_LEDGE_RIGHT + k;
    tile[2] = TILE_LEDGE_LEFT;
    tile[3] = TILE_LEDGE_RIGHT;
    if (tx && !is_wall(tx - 1, ty)) {
      tile[0] += 2;
      tile[2] += 2;
    }
    if (!is_wall(tx + 1, ty)) {
      tile[1] += 2;
      tile[3] += 2;
    }
    if (open_below) {
      tile[2] = TILE_BRICKS;
      tile[3] = TILE_BRICKS + 1;
      if (d == D_TORCH) {
        tile[2] = TILE_TORCH;
        color[2] = BB_YELLOW;
      } else if (d == D_BANNER) {
        tile[2] = TILE_BANNER;
        color[2] = BB_RED;
      }
    }
    if (tx == 0 || tx == MAP_W - 1) { /* past the walls it is all old brick */
      k = tx == 0 ? 0 : 1;
      tile[k] = dark_brick((tx << 1) + k, ty << 1);
      tile[k + 2] = dark_brick((tx << 1) + k, (ty << 1) + 1);
      color[k] = color[k + 2] = BB_DARKGREY;
    }
  } else {
    k = pot_at(tx, ty);
    if (k < MAX_POT) {
      t = TILE_FLASK;
      ink = pot_kind[k] == PK_GOLD    ? BB_YELLOW
            : pot_kind[k] == PK_HASTE ? BB_CYAN
                                      : BB_PINK;
    } else if (c == C_STONE) {
      t = TILE_CURSED;
      ink = BB_PURPLE;
    } else if (c == C_CLEAN) {
      t = TILE_LIT;
      ink = BB_YELLOW;
    } else if (c == C_EXIT) {
      t = way_down_open() && !bringing ? TILE_WAY_DOWN : TILE_WAY_SHUT;
      ink = BB_YELLOW;
    } else if (c == C_GATE) {
      t = TILE_GATE;
      ink = gate_cd ? BB_DARKGREY : BB_CYAN;
    } else if (c == C_CIRCLE) {
      t = TILE_CIRCLE;
      ink = BB_PURPLE;
    } else if (d == D_CANDLES) {
      t = TILE_CANDLES;
      ink = BB_YELLOW;
    }
    if (t) {
      for (k = 0; k < 4; ++k) {
        tile[k] = t + k;
        color[k] = ink;
      }
      if (t == TILE_CANDLES) color[2] = color[3] = BB_LIGHTGREY;
    } else {
      t = TILE_FLOOR + ((ty & 1) << 3) + ((tx & 1) << 1);
      for (k = 0; k < 4; ++k) tile[k] = t + part[k];
      for (k = 0; k < 4; ++k) {
        t = lit[k < 2 ? k : k + 38];
        if (t < 2) tile[k] += TILE_DARK_FLOOR - TILE_FLOOR;
        color[k] = floor_ink[t];
      }
      if (d == D_BONES) {
        tile[2] = TILE_BONES;
        tile[3] = TILE_BONES + 1;
        color[2] = color[3] = BB_GREY;
      } else if (d) { /* the skull */
        t = d == D_SKULL ? TILE_SKULL : TILE_SKULL + 2;
        for (k = 0; k < 4; ++k) {
          tile[k] = t + part[k];
          color[k] = BB_GREY;
        }
      }
      if (decor[ty - 1][tx] == D_BANNER) {
        tile[0] = TILE_BANNER_END;
        color[0] = BB_RED;
      }
    }
  }
  at = BB_SCREEN + off;
  if (ty) { /* (the score is over the top wall) */
    at[0] = tile[0];
    at[1] = tile[1];
  }
  at[40] = tile[2];
  at[41] = tile[3];
  at = BB_COLOR + off;
  if (ty) {
    at[0] = color[0];
    at[1] = color[1];
  }
  at[40] = color[2];
  at[41] = color[3];
}

static void set_cell(unsigned char tx, unsigned char ty, unsigned char what) {
  grid[ty][tx] = what;
  draw_cell(tx, ty);
}

static void draw_row(unsigned char ty) {
  static unsigned char x;
  for (x = 0; x < MAP_W; ++x) draw_cell(x, ty);
}

/* A stone was cleansed: a shaft of light falls on it from above, and spreads over the cells around it, a row a frame. */
static void light_stone(unsigned char tx, unsigned char ty) {
  static unsigned char *l;
  static unsigned char y;
  add_light((unsigned char)((tx << 1) + 1), (unsigned char)((ty << 1) + 1), 1);
  l = light + (tx << 1);
  for (y = ty << 1; y; --y, l += 40) l[0] = l[1] = 4;
  relight_y = 0;
  relight_end = ty + 3;
  relight_x = tx > 3 ? (unsigned char)(tx - 3) : 0;
  draw_cell(tx, ty);
}

static void spread_light(void) {
  static unsigned char x, end;
  if (relight_y >= relight_end) return;
  end = relight_x + 7;
  for (x = relight_x; x < end && x < MAP_W; ++x) draw_cell(x, relight_y);
  ++relight_y;
}

/* ---- a spell's ring ---- points of light that run out from the wizard over the stones. */
#define RING 16
static unsigned int ring_at[RING];
static unsigned char ring_ink[RING], ring_r, ring_x, ring_y;

static void move_ring(void) {
  static unsigned char k, a, x, y;
  if (!ring_r) return;
  for (k = RING; k--;) { /* the last drawn goes first: two may be on one tile */
    if (ring_at[k]) BB_COLOR[ring_at[k]] = ring_ink[k];
    ring_at[k] = 0;
  }
  if (++ring_r > 14) {
    ring_r = 0;
    return;
  }
  a = ring_r << 2;
  for (k = 0; k < RING; ++k) {
    a += 256 / RING;
    x = ring_x + bb_cosr(a, ring_r);
    y = ring_y + bb_sinr(a, ring_r);
    if (x >= PANEL || y < 1 || y > 23) continue;
    ring_at[k] = cell_at[y >> 1] + (y & 1 ? 40 : 0) + x;
    ring_ink[k] = BB_COLOR[ring_at[k]];
    BB_COLOR[ring_at[k]] = ring_r < 6    ? BB_WHITE
                           : ring_r < 11 ? BB_CYAN
                                         : BB_LIGHTBLUE;
  }
}

/* The torches and candles flicker: their flames' few pixels move. */
static void flicker(void) {
  static unsigned char *flame;
  if (bb_frames & 7) return;
  flame = (unsigned char *)bb_tile_picture(TILE_TORCH);
  flame[0] = bb_frames & 8 ? 0x08 : 0x10;
  flame[1] = bb_frames & 8 ? 0x0C : 0x18;
  flame = (unsigned char *)bb_tile_picture(TILE_CANDLES);
  flame[0] = bb_frames & 8 ? 0x02 : 0x00;
  flame[5] = bb_frames & 8 ? 0x20 : 0x10;
}

/* ---- the panel and words ---- */

/* A dark box in a frame. */
static void box(unsigned char x0, unsigned char y0, unsigned char x1,
                unsigned char y1, unsigned char ink) {
  static unsigned char x, y;
  for (x = x0 + 1; x < x1; ++x) {
    bb_set_tile_col(x, y0, TILE_FRAME_TOP, ink);
    bb_set_tile_col(x, y1, TILE_FRAME_LOW, ink);
    for (y = y0 + 1; y < y1; ++y) bb_set_tile_col(x, y, 32, BB_BLACK);
  }
  for (y = y0 + 1; y < y1; ++y) {
    bb_set_tile_col(x0, y, TILE_FRAME_LEFT, ink);
    bb_set_tile_col(x1, y, TILE_FRAME_RIGHT, ink);
  }
  bb_set_tile_col(x0, y0, TILE_FRAME_TOP_LEFT, ink);
  bb_set_tile_col(x1, y0, TILE_FRAME_TOP_RIGHT, ink);
  bb_set_tile_col(x0, y1, TILE_FRAME_LOW_LEFT, ink);
  bb_set_tile_col(x1, y1, TILE_FRAME_LOW_RIGHT, ink);
}

static unsigned char
  said_t; /* frames a message stays up; its last ones draw the cellar back */

/* A message in a frame over the middle of the cellar. */
static void say(const char *s, unsigned char ink) {
  static unsigned char x;
  x = ((PANEL - strlen(s)) >> 1) - 1;
  box(x, 11, x + strlen(s) + 1, 13, BB_LIGHTGREY);
  bb_middle(PANEL, 12, s, ink);
  said_t = 80;
}

static void draw_panel(void) {
  static unsigned char x, y;
  for (y = 1; y < 25; ++y) {
    for (x = PANEL + 1; x < 40; ++x)
      bb_set_tile_col(x, y, dark_brick(x, y), BB_DARKGREY);
    bb_set_tile_col(PANEL, y, TILE_EDGE, BB_ORANGE);
  }
  box(31, 9, 39, 16, BB_ORANGE);
  bb_text(31, 18, "         ", BB_BLACK);
}

/* The panel's map of the cellar, a tile (four cells) each time: whoever is there, else a stone, else the walls. */
static void draw_map_tile(void) {
  static const unsigned char inks[6] = {BB_BLUE,   BB_BLUE, BB_YELLOW,
                                        BB_PURPLE, BB_PINK, BB_CYAN};
  static unsigned char mx, my, x, y, bit, k, best_of, rank, bits;
  if (++mx == 7) {
    mx = 0;
    if (++my == 6) my = 0;
  }
  best_of = bits = 0;
  bit = 1;
  for (y = my * 2 + 1; y < my * 2 + 3; ++y) {
    for (x = mx * 2 + 1; x < mx * 2 + 3; ++x, bit <<= 1) {
      k = grid[y][x];
      rank = k == C_WALL ? 1 : k == C_CLEAN ? 2 : k == C_STONE ? 3 : 0;
      if (wtx[0] == x && wty[0] == y) rank = 5;
      if (rank < 2) {
        for (k = 0; k < MAX_MON; ++k) {
          if (mtx[k] == x && mty[k] == y && mkind[k] && mkind[k] != MK_WRAITH)
            rank = 4;
        }
      }
      if (!rank || rank < best_of) continue;
      if (rank > best_of) {
        best_of = rank;
        bits = 0;
      }
      bits |= bit;
    }
  }
  bb_set_tile_col(32 + mx, 10 + my, bits ? 80 + bits : 32, inks[best_of]);
}

static void hats(unsigned char y, unsigned char p, unsigned char ink) {
  static unsigned char i;
  bb_text(31, y, p ? "P2 " : "P1 ", p ? BB_PINK : BB_CYAN);
  for (i = 0; i < 6; ++i) {
    bb_set_tile_col(
      (unsigned char)(34 + i), y,
      (i >> 1) < wlives[p] ? (unsigned char)(TILE_HAT + (i & 1)) : 32, ink);
  }
}

/* This chamber's room in MAP. */
static unsigned char room_of(void) {
  return (chamber - 1) % CHAMBERS + 1;
}

static const char *chamber_name(void) {
  return (chamber > CHAMBERS ? room_name_below : room_name)[room_of()];
}

static void hud(void) {
  static unsigned char i, open;
  bb_purse((unsigned int)(score / 10));
  for (i = 0; i < 6; ++i) {
    bb_set_tile_col((unsigned char)(38 - i), 0, i < wlives[0] ? TILE_HEART : 32,
                    BB_RED);
  }
  memset(BB_SCREEN + 24 * 40, 32, PANEL);
  if (state == ST_SPELL)
    bb_middle(PANEL, 24,
              sc_showing ? "WATCH THE STONES" : "STEP ON THEM IN ORDER",
              BB_YELLOW);
  else if (taunt_t)
    bb_middle(PANEL, 24, spoken, BB_PURPLE);
  else
    bb_middle(PANEL, 24, chamber_name(), BB_ORANGE);

  hats(2, 0, BB_LIGHTBLUE);
  if (two_player) hats(4, 1, BB_RED);
  bb_set_tile_col(31, 6, TILE_ORB,
                  lance_win   ? BB_WHITE
                  : reveal_cd ? BB_DARKGREY
                              : BB_CYAN);
  bb_text(32, 6, lance_win ? " LANCE! " : " REVEAL ",
          lance_win   ? BB_CYAN
          : reveal_cd ? BB_DARKGREY
                      : BB_LIGHTBLUE);

  bb_set_tile_col(31, 18, TILE_IMP, BB_RED);
  bb_text(33, 18, "  ", BB_WHITE);
  bb_small(33, 18, mon_left, BB_WHITE);
  bb_set_tile_col(36, 18, TILE_SLAB, BB_PURPLE);
  bb_num(38, 18, stones_left, 1, BB_WHITE);
  open = way_down_open();
  bb_text(31, 20,
          whelp_on            ? " WHELP!  "
          : state == ST_SPELL ? " SPELL   "
          : open              ? " WAY DOWN"
          : warlock_wards     ? " WARDS   "
          : stones_left       ? " CLEANSE "
                              : " HUNT    ",
          whelp_on              ? BB_ORANGE
          : open || stones_left ? BB_YELLOW
                                : BB_PINK);
  if (warlock_wards && !open) bb_num(38, 20, warlock_wards, 1, BB_WHITE);
  if (double_active) bb_text(31, 22, " DOUBLE  ", BB_YELLOW);
}

/* ---- the wisp ----
 * A light that shows what to do. The light of whatever gets done flies to the way down, and the number in its seal goes
 * down as it lands. When nothing gets done for a while, it goes from the wizard to what is next. */
#define WISP_WAIT                                                              \
  (chamber == 1 ? 50 : 500) /* at once where the game is learnt */
static unsigned char next_x, next_y, next_off; /* what is next, and how far */

/* The number of what is left to do, set into the ring of the seal. */
static void set_seal(void) {
  static unsigned char n, y;
  static unsigned int row;
  static unsigned char *ring;
  static const unsigned char *one, *digit;
  n = left_to_do();
  one = bb_tile_picture('1');
  digit = bb_tile_picture('0' + n % 10);
  ring = (unsigned char *)bb_tile_picture(TILE_WAY_SHUT) + 4;
  for (y = 0; y < 8; ++y, ++ring) {
    row = n > 9 ? ((unsigned int)one[y] << 7) | (digit[y] << 1)
                : (unsigned int)digit[y] << 4;
    if (y == 4) ring += 8; /* its lower two tiles */
    ring[0] = (ring[0] & 0xC0) | (row >> 8);
    ring[8] = (ring[8] & 3) | (row & 0xFC);
  }
}

/* Something got done at tx, ty. */
static void got_done(unsigned char tx, unsigned char ty) {
  light_x = AT(tx);
  light_y = AT(ty);
  bringing = 25;
  idle_t = 0;
  hud();
}

static void nearer(unsigned char tx, unsigned char ty) {
  static unsigned char p, off;
  p = !walive[0];
  off = gap(tx, wtx[p]) + gap(ty, wty[p]);
  if (off >= next_off) return;
  next_off = off;
  next_x = tx;
  next_y = ty;
}

/* The nearest stone, else the nearest monster, the warlock, or the way down. */
static void find_next(void) {
  static unsigned char i;
  next_off = 255;
  for (i = 0; i < stone_n; ++i)
    if (!stone_lit[i]) nearer(stone_x[i], stone_y[i]);
  if (stones_left) return;
  for (i = 0; i < MAX_MON; ++i)
    if (mkind[i]) nearer(mtx[i], mty[i]);
  if (mon_left) return;
  if (warlock_wards)
    nearer(circle_x[warlock_circle], circle_y[warlock_circle]);
  else
    nearer(exit_x, exit_y);
}

#define wisp_shows() (idle_t >= WISP_WAIT)

static void update_wisp(void) {
  static unsigned char p;
  if (bringing) {
    next_x = exit_x;
    next_y = exit_y;
    if (!--bringing) {
      set_seal();
      draw_cell(exit_x, exit_y);
      if (way_down_open()) say("THE WAY DOWN IS OPEN", BB_YELLOW);
      bb_sfx(way_down_open() ? SFX_OPEN : SFX_LIGHT);
    }
  } else {
    ++idle_t;
    if (!wisp_shows()) return;
    if (idle_t == WISP_WAIT) { /* from the wizard again and again */
      p = !walive[0];
      light_x = AT(wtx[p]);
      light_y = AT(wty[p]);
    }
    if (idle_t == WISP_WAIT + 150) idle_t = WISP_WAIT - 1;
    find_next();
  }
  light_x += (AT(next_x) + 4 - light_x) >> 3;
  light_y += (AT(next_y) + 4 - (bringing ? 0 : 14) - light_y) >> 3;
}

/* The chamber's name in the dark, before its lights come up. */
static void title_card(void) {
  static unsigned char x;
  memset(BB_SCREEN + 40, 32, 24 * 40);
  draw_panel();
  bb_middle(PANEL, 10, chamber_name(), BB_YELLOW);
  for (x = 5; x < 25; ++x) {
    bb_set_tile_col(x, 8, TILE_FRAME_TOP, BB_BROWN);
    bb_set_tile_col(x, 12, TILE_FRAME_LOW, BB_BROWN);
  }
  if (double_active) {
    bb_middle(PANEL, 14, "THIS CHAMBER PAYS DOUBLE", BB_GREY);
  } else {
    bb_text(10, 14, "CHAMBER", BB_GREY);
    bb_small(18, 14, chamber, BB_GREY);
  }
}

static unsigned char cast_t[2]; /* frames a wizard still holds the staff out */

/* A monster bursts. */
static unsigned char burst_t, burst_x, burst_y;

static unsigned char mon_at(unsigned char tx, unsigned char ty,
                            unsigned char skip) {
  unsigned char i;
  for (i = 0; i < MAX_MON; ++i) {
    if (i != skip && mkind[i] && mtx[i] == tx && mty[i] == ty) return 1;
  }
  return 0;
}

static unsigned char cell_blocked_walk(unsigned char tx, unsigned char ty) {
  return is_wall(tx, ty) || (gate_cd && grid[ty][tx] == C_GATE);
}

static unsigned char nx, ny; /* the cell look() or fly() last came to */

/* The cell one step from tx, ty; 1 if it can be walked on. */
static unsigned char look(unsigned char tx, unsigned char ty,
                          unsigned char dir) {
  nx = tx + ddx[dir];
  ny = ty + ddy[dir];
  return !cell_blocked_walk(nx, ny);
}

/* Frames to a step: up to a quarter fewer, the fewer monsters are left, and a quarter more for CHILL ones. */
static unsigned char mon_step_interval(unsigned char i) {
  static const unsigned char frames[4] = {0, 25, 22, 27};
  unsigned char base = malert[i] ? 13 : frames[mkind[i] & 3], part = base >> 2;
  if (!bb_ai_level) base += part;
  if (mon_left >= mon_init) return base;
  return base - part + part * mon_left / mon_init;
}

static unsigned char spawn_monster(unsigned char kind, unsigned char tx,
                                   unsigned char ty, unsigned char dir,
                                   unsigned char roam) {
  unsigned char i;
  for (i = 0; i < MAX_MON; ++i) {
    if (mkind[i]) continue;
    mkind[i] = kind;
    mtx[i] = mdestx[i] = tx;
    mty[i] = mdesty[i] = ty;
    mdir[i] = dir;
    mroam[i] = roam;
    msteps[i] = 0;
    mflick[i] = mpounce[i] = malert[i] = mwings[i] = 0;
    mfire_t[i] = 154;
    mstep[i] = mon_step_interval(i);
    ++mon_left;
    break;
  }
  return i;
}

static unsigned char wraith_visible(unsigned char i) {
  static unsigned char k;
  if (mkind[i] != MK_WRAITH) return 1;
  if (reveal_t || mpounce[i] || mflick[i] >= 50) return 1;
  for (k = 0; k < stone_n; ++k) /* a cleansed stone within two steps shows it */
    if (stone_lit[k] && gap(stone_x[k], mtx[i]) + gap(stone_y[k], mty[i]) < 3)
      return 1;
  return 0;
}

static unsigned char try_drop_potion(unsigned char tx, unsigned char ty) {
  unsigned char k, kind;
  if (bb_rnd() >= 46) return PK_NONE;
  bb_rnd();
  k = bb_rnd();
  kind = k < 128 ? PK_GOLD : k < 231 ? PK_HASTE : PK_LIFE;
  for (k = 0; k < MAX_POT; ++k) {
    if (pot_kind[k]) continue;
    pot_kind[k] = kind;
    pot_tx[k] = tx;
    pot_ty[k] = ty;
    pot_t[k] = 450;
    draw_cell(tx, ty);
    break;
  }
  return kind;
}

static void spawn_whelp(void) {
  unsigned char i, x, y, d, most;
  if (whelp_done || chamber < 2 || chamber % CHAMBERS == 0) return;
  whelp_done = whelp_on = 1;
  say("A DRAGON WHELP!", BB_YELLOW);
  whelp_t = 350;
  whelp_step_t = 18;
  whelp_steps = 0;
  whelp_dir = D_RIGHT;
  for (i = most = 0; i < 40; ++i) { /* it comes far from the wizard */
    x = 1 + bb_rnd() % (MAP_W - 2);
    y = 1 + bb_rnd() % (MAP_H - 2);
    d = gap(x, wtx[0]) + gap(y, wty[0]);
    if (d <= most || is_wall(x, y)) continue;
    most = d;
    whelp_tx = x;
    whelp_ty = y;
  }
  bb_sfx(SFX_REVEAL);
}

/* A lance pays double the last for each monster it goes through. */
static void kill_monster(unsigned char i, unsigned char lance) {
  static const unsigned int worth[5] = {0, 100, 200, 250, 300};
  if (!mkind[i]) return;
  pay_at(worth[mkind[i]] << (lance ? lance - 1 : 0), mtx[i], mty[i], BB_WHITE);
  mkind[i] = MK_NONE;
  burst_x = mtx[i];
  burst_y = mty[i];
  burst_t = 12;
  --mon_left;
  try_drop_potion(burst_x, burst_y);
  bb_sfx(SFX_BOOM);
  if (!mon_left) spawn_whelp();
  got_done(burst_x, burst_y);
}

static void spawn_fireball(unsigned char tx, unsigned char ty,
                           unsigned char dir) {
  unsigned char i;
  for (i = 0; i < MAX_FB; ++i) {
    if (fbon[i]) continue;
    fbon[i] = 1;
    fbdir[i] = last_fb_dir = dir;
    fbx[i] = tx * 16 + 8;
    fby[i] = ty * 16 + 8;
    ++fireballs_cast;
    bb_sfx(SFX_BOLT);
    return;
  }
}

static void put_wizard(unsigned char p, unsigned char tx, unsigned char ty) {
  wtx[p] = wpx[p] = tx;
  wty[p] = wpy[p] = ty;
}

/* At the chamber's start; `safe` frames before anything can hurt. */
static void place_wizard(unsigned char p, unsigned char safe) {
  put_wizard(p, wstart_tx[p], wstart_ty[p]);
  wdir[p] = is_mirrored(chamber) ? D_LEFT : D_RIGHT;
  wstep[p] = wdown[p] = 0;
  whurt[p] = safe;
}

static void fresh_wizard(unsigned char p, unsigned char safe) {
  place_wizard(p, safe);
  whaste[p] = 0;
  wbolt_cd[p] = wfire_hold[p] = 0;
}

static void add_circle(unsigned char n, unsigned char tx, unsigned char ty) {
  circle_x[n] = tx;
  circle_y[n] = ty;
}

static void chamber_music(void) {
  bb_music(warlock_wards        ? SONG_TOWER
           : chamber > CHAMBERS ? SONG_DEPTHS
                                : SONG_DUNGEON);
}

static void start_chamber(void) {
  unsigned char idx = room_of(), mir = is_mirrored(chamber);
  unsigned char way = mir ? D_LEFT : D_RIGHT; /* away from the wizard */
  unsigned char x, y, tx, c, cell, i;

  bb_spr_all_hide();
  ring_r = said_t = burst_t = relight_y = relight_end = 0;
  stone_n = bringing = idle_t = 0;
  double_active = double_next;
  double_next = fell_in_chamber = stones_left = mon_left = gate_n = gate_cd = 0;
  reveal_t = reveal_cd = lance_win = whelp_on = whelp_done = 0;
  warlock_circle = warlock_phase = 0;
  warlock_wards = idx == CHAMBERS ? 4 : 0;
  warlock_t = 90;
  way_goal = NOWHERE;
  chamber_wait = 50;
  spoken = (chamber > CHAMBERS ? room_says_below : room_says)[idx];
  taunt_t = 200;
  memset(circle_sealed, 0, sizeof circle_sealed);
  memset(bon, 0, sizeof bon);
  memset(fbon, 0, sizeof fbon);
  memset(mkind, MK_NONE, sizeof mkind);
  memset(pot_kind, PK_NONE, sizeof pot_kind);

  bb_room_get(idx, BB_SPARE);
  i = 0; /* the warlock's circles so far */
  for (y = 0; y < MAP_H; ++y) {
    for (x = 0; x < MAP_W; ++x) {
      tx = mir ? MAP_W - 1 - x : x;
      c = BB_SPARE[40 * y + x];
      cell = C_FLOOR;
      switch (c) {
      case TILE_MAP_WALL:
        cell = C_WALL;
        break;
      case LETTER('A'):
        wstart_tx[0] = wstart_tx[1] = tx;
        wstart_ty[0] = y;
        break;
      case TILE_MAP_CURSED_STONE:
        cell = C_STONE;
        stone_lit[stone_n] = 0;
        stone_x[stone_n] = tx;
        stone_y[stone_n] = y;
        stones_left = ++stone_n;
        break;
      case TILE_MAP_WAY_DOWN:
        cell = C_EXIT;
        exit_x = tx;
        exit_y = y;
        if (idx == CHAMBERS) add_circle(i++, tx, y);
        break;
      case TILE_MAP_CIRCLE:
        cell = C_CIRCLE;
        add_circle(i++, tx, y);
        break;
      case TILE_MAP_GATE:
        cell = C_GATE;
        gate_x[gate_n] = tx;
        gate_y[gate_n++] = y;
        break;
      case TILE_IMP:
        spawn_monster(MK_IMP, tx, y, way, 1);
        break;
      case LETTER('W'):
        spawn_monster(MK_WRAITH, tx, y, way, 1);
        break;
      case LETTER('H'):
        spawn_monster(MK_HOUND, tx, y, D_DOWN, 1);
        break;
      case LETTER('G'):
        spawn_monster(MK_GARGOYLE, tx, y, D_UP, 1);
      }
      grid[y][tx] = cell;
    }
  }
  wstart_ty[1] = wstart_ty[0] + 1;

  /* Extra imps past chamber 6 */
  c = extra_imp_count(chamber);
  while (c) { /* anywhere but beside the start */
    x = 1 + bb_rnd() % (MAP_W - 2);
    y = 1 + bb_rnd() % (MAP_H - 2);
    if (grid[y][x] != C_FLOOR || mon_at(x, y, MAX_MON) ||
        gap(x, wstart_tx[0]) + gap(y, wstart_ty[0]) < 8)
      continue;
    spawn_monster(MK_IMP, x, y, way, 1);
    --c;
  }
  mon_init = mon_left;
  set_seal();

  for (i = 0; i <= two_player; ++i) {
    if (!wlives[i]) wlives[i] = 1; /* a fallen wizard is back for this one */
    walive[i] = 1;
    fresh_wizard(i, 0);
  }

  state = ST_PLAY;
  chamber_music();
  title_card();
  hud();
  dress_cellar();
}

static void next_chamber(void) {
  ++chamber;
  start_chamber();
}

static void show_spell_stones(unsigned char lit) {
  unsigned char k;
  for (k = 0; k < 5; ++k)
    set_cell(sc_sx[k], sc_sy[k], k == lit ? C_CLEAN : C_STONE);
}

static void start_spell_circle(void) {
  unsigned char i, j, tmp;
  bb_spr_all_hide();
  state = ST_SPELL;
  sc_showing = 1;
  sc_t = 175;
  sc_idx = 0;
  memset(sc_done, 0, sizeof sc_done);
  for (i = 0; i < 5; ++i) sc_order[i] = i;
  while (--i) {
    j = bb_rnd() % (i + 1);
    tmp = sc_order[i];
    sc_order[i] = sc_order[j];
    sc_order[j] = tmp;
  }
  memset(grid, C_WALL, sizeof grid);
  for (i = 1; i < MAP_H - 1; ++i) memset(grid[i] + 1, C_FLOOR, MAP_W - 2);
  for (i = 0; i < 5; ++i) grid[sc_sy[i]][sc_sx[i]] = C_STONE;
  for (i = 0; i < 2; ++i) {
    put_wizard(i, 7, 6);
    wdir[i] = D_UP;
    wstep[i] = wdown[i] = 0;
  }
  memset(BB_SCREEN + 40, 32, 24 * 40);
  draw_panel();
  hud();
  wstart_ty[0] = 0;
  dress_cellar();
  for (i = 0; i < MAP_H - 1; ++i) draw_row(i);
}

static void touch_spell_stone(unsigned char k) {
  if (sc_showing || sc_done[k]) return;
  if (k != sc_order[sc_idx]) {
    bb_sfx(SFX_BOOM);
    next_chamber();
    return;
  }
  sc_done[k] = 1;
  ++sc_idx;
  pay_at(sc_idx * 100, sc_sx[k], sc_sy[k], BB_CYAN);
  set_cell(sc_sx[k], sc_sy[k], C_CLEAN);
  bb_sfx(SFX_RUNE);
  hud();
  if (sc_idx == 5) next_chamber();
}

static unsigned char can_cast(unsigned char p) {
  return state == ST_PLAY && !chamber_wait && UP(p);
}

static void cast_bolt(unsigned char p) {
  unsigned char i;
  if (wbolt_cd[p] || !can_cast(p)) return;
  for (i = 0; i < MAX_BOLTS; ++i) {
    if (bon[i]) continue;
    bon[i] = 1;
    bdir[i] = wdir[p];
    bx[i] = wtx[p] * 16 + 8;
    by[i] = wty[p] * 16 + 8;
    blance[i] = lance_win != 0;
    wbolt_cd[p] = bolt_wait;
    ++bolts_cast;
    cast_t[p] = 8;
    bb_sfx(SFX_BOLT);
    return;
  }
}

/* The cursed stone beside a wizard, or stone_n */
static unsigned char stone_beside(unsigned char p) {
  static unsigned char k;
  for (k = 0; k < stone_n; ++k)
    if (!stone_lit[k] && gap(wtx[p], stone_x[k]) < 2 &&
        gap(wty[p], stone_y[k]) < 2)
      break;
  return k;
}

static void cleanse(unsigned char k) {
  unsigned char tx = stone_x[k], ty = stone_y[k];
  stone_lit[k] = 1;
  grid[ty][tx] = C_CLEAN;
  --stones_left;
  pay_at(150, tx, ty, BB_CYAN);
  light_stone(tx, ty);
  bb_sfx(SFX_RUNE);
  got_done(tx, ty);
}

/* Reveal cleanses the stone beside the wizard, and calls every hound. */
static void cast_reveal(unsigned char p) {
  unsigned char i;
  if (reveal_cd || !can_cast(p)) return;
  reveal_t = 175;
  reveal_cd = 124;
  lance_win =
    40; /* a player a quarter of a second late casts four times as many as with 20 */
  reveal_x = wtx[p];
  reveal_y = wty[p];
  ++reveals_cast;
  cast_t[p] = 16;
  bb_sfx(SFX_REVEAL);
  ring_r = 1;
  ring_x = reveal_x * 2 + 1;
  ring_y = reveal_y * 2 + 1;

  i = stone_beside(p);
  if (i < stone_n) cleanse(i);
  for (i = 0; i < MAX_MON; ++i) {
    if (mkind[i] != MK_HOUND) continue;
    malert[i] = 1;
    mdestx[i] = reveal_x;
    mdesty[i] = reveal_y;
    if (mstep[i] > 13) mstep[i] = 13;
  }
  hud();
}

static void hurt_wizard(unsigned char p) {
  if (!UP(p) || whurt[p]) return;
  fell_in_chamber = 1;
  bb_sfx(SFX_BOOM);
  if (--wlives[p]) {
    wdown[p] = 100;
  } else {
    walive[p] = 0;
    if (!walive[0] && !walive[1]) {
      state = ST_CONT;
      cont_t = 450;
      bb_spr_all_hide();
      box(7, 11, 21, 14, BB_LIGHTGREY);
      bb_middle(PANEL, 12, "CONTINUE?   ", BB_PINK);
      if (score > best) {
        if (best) bb_middle(PANEL, 13, "NEW BEST!", BB_YELLOW);
        best = score;
      } else {
        bb_text(9, 13, "BEST", BB_YELLOW);
        bb_score(14, 13, best / 10, 1, BB_WHITE);
      }
    }
  }
  hud();
}

/* Whoever stands on a cell is hurt; 1 if somebody did. */
static unsigned char strike(unsigned char tx, unsigned char ty) {
  unsigned char p, hit = 0;
  for (p = 0; p < 2; ++p) {
    if (!UP(p) || wtx[p] != tx || wty[p] != ty) continue;
    hurt_wizard(p);
    hit = 1;
  }
  return hit;
}

/* A monster on the cell where a wizard comes back goes elsewhere. */
static void relocate_from_start(unsigned char sx, unsigned char sy) {
  unsigned char i, x, y;
  for (i = 0; i < MAX_MON; ++i) {
    if (!mkind[i] || mtx[i] != sx || mty[i] != sy) continue;
    x = MAP_W - 2;
    y = MAP_H - 2;
    while (is_wall(x, y) || mon_at(x, y, MAX_MON)) {
      if (--x) continue;
      x = MAP_W - 2;
      --y;
    }
    mtx[i] = x;
    mty[i] = y;
  }
}

static void check_potions(unsigned char p) {
  unsigned char k;
  while ((k = pot_at(wtx[p], wty[p])) < MAX_POT) {
    if (pot_kind[k] == PK_GOLD)
      pay_at(500, wtx[p], wty[p], BB_YELLOW);
    else if (pot_kind[k] == PK_HASTE) {
      whaste[p] = 300;
      say("HASTE!", BB_CYAN);
    } else {
      if (wlives[p] < 6) ++wlives[p];
      say("A SPARE HAT!", BB_LIGHTGREEN);
    }
    pot_kind[k] = PK_NONE;
    draw_cell(wtx[p], wty[p]);
    bb_sfx(SFX_RUNE);
    hud();
  }
}

static void descend(void) {
  if (!fell_in_chamber) add_score(1000);
  bb_sfx(SFX_REVEAL);
  if (chamber % CHAMBERS)
    next_chamber();
  else
    start_spell_circle();
}

/* The warlock comes out of the next circle that is not sealed. */
static void next_warlock_circle(void) {
  do {
    warlock_circle = (warlock_circle + 1) & 3;
  } while (circle_sealed[warlock_circle]);
  warlock_phase = 0;
  warlock_t = 90;
  spoken = taunts[bb_frames % 7];
  taunt_t = 90;
  hud();
}

static void break_warlock_ward(void) {
  pay_at(500, circle_x[warlock_circle], circle_y[warlock_circle], BB_PURPLE);
  circle_sealed[warlock_circle] = 1;
  bb_sfx(SFX_BOOM);
  --warlock_wards;
  got_done(circle_x[warlock_circle], circle_y[warlock_circle]);
  if (warlock_wards) next_warlock_circle();
  chamber_music();
}

/* The way a monster goes to its goal, or NOWHERE. The hunters share one map, made again only when the goal or the gates
 * change: 4 frames' work, where a search for each step of each took up to 23. */
static unsigned char way_to(unsigned char i) {
  unsigned char goal = mdesty[i] * MAP_W + mdestx[i], shut = gate_cd != 0, c;
  const unsigned char *at = grid[0];
  if (goal != way_goal || shut != way_shut) {
    way_goal = goal;
    way_shut = shut;
    for (c = 0; c < MAP_W * MAP_H; ++c, ++at)
      way_walls[c] = *at == C_WALL || (shut && *at == C_GATE);
    ai_map_clear(&way);
    ai_map_goal(&way, goal);
    ai_map_flood(&way, way.cells);
  }
  return ai_map_to(&way, mty[i] * MAP_W + mtx[i]) - AI_UP;
}

/* A monster takes a step, if nothing is in the way. */
static unsigned char mon_step(unsigned char i, unsigned char dir) {
  if (!look(mtx[i], mty[i], dir) || mon_at(nx, ny, i)) return 0;
  mtx[i] = nx;
  mty[i] = ny;
  mdir[i] = dir;
  ++msteps[i];
  if (strike(nx, ny)) mpounce[i] = 0;
  return 1;
}

/* The first way without a wall: up, down, or else to a side. */
static unsigned char open_way(unsigned char tx, unsigned char ty) {
  if (!is_wall(tx, ty - 1)) return D_UP;
  if (!is_wall(tx, ty + 1)) return D_DOWN;
  return is_wall(tx - 1, ty) ? D_RIGHT : D_LEFT;
}

/* Stands still; its wings are out for the 46 frames before it spits. */
static void update_gargoyle(unsigned char i) {
  --mfire_t[i];
  mwings[i] = mfire_t[i] && mfire_t[i] <= 46;
  if (mfire_t[i]) return;
  spawn_fireball(mtx[i], mty[i], open_way(mtx[i], mty[i]));
  mfire_t[i] = 200;
}

/* A wraith near a wizard stands in sight for 18 frames and then goes for the
 * nearest one, as long as one is near. 0: it only wanders. */
static unsigned char pounces(unsigned char i) {
  unsigned char p, x, y, best = 4;
  for (p = 0; p < 2; ++p) {
    if (!UP(p)) continue;
    x = gap(wtx[p], mtx[i]);
    y = gap(wty[p], mty[i]);
    if (x > 2 || y > 2 || x + y >= best) continue;
    best = x + y;
    mdestx[i] = wtx[p];
    mdesty[i] = wty[p];
  }
  if (best == 4) {
    mpounce[i] = 0;
    return 0;
  }
  if (!mpounce[i]) {
    mpounce[i] = 18;
  } else if (mpounce[i] != 0xFF) {
    if (--mpounce[i] == 0) {
      mpounce[i] = 0xFF;
      mstep[i] = 1;
    }
  } else if (!--mstep[i]) {
    mstep[i] = 10;
    p = way_to(i);
    if (p != NOWHERE) mon_step(i, p);
  }
  return 1;
}

/* The way a wall turns a monster: any, or for a WICKED one the way nearest a wizard. */
static unsigned char turn_of(unsigned char i) {
  unsigned char p, dir, off, best = 255, way = bb_rnd() & 3;
  /* (always the nearest, they circled for good in chambers 3 and 5) */
  if (bb_ai_level != BB_WICKED || bb_rnd() & 1) return way;
  for (dir = 5; --dir;) { /* up, left, down, right */
    if (!look(mtx[i], mty[i], dir & 3) || mon_at(nx, ny, i)) continue;
    for (p = 0; p < 2; ++p) {
      off = gap(wtx[p], nx) + gap(wty[p], ny);
      if (!UP(p) || off >= best) continue;
      best = off;
      way = dir;
    }
  }
  return way;
}

static void update_monsters(void) {
  unsigned char i, tries, dir, by;
  for (i = 0; i < MAX_MON; ++i) {
    if (!mkind[i]) continue;
    if (mkind[i] == MK_WRAITH && ++mflick[i] >= 60) mflick[i] = 0;
    if (!mroam[i]) continue;
    if (mkind[i] == MK_GARGOYLE) {
      update_gargoyle(i);
      continue;
    }
    if (mkind[i] == MK_WRAITH && pounces(i)) continue;

    if (mstep[i] && --mstep[i]) continue;
    mstep[i] = mon_step_interval(i);
    if (malert[i]) { /* a called hound runs there, and stays */
      if (mtx[i] == mdestx[i] && mty[i] == mdesty[i]) continue;
      dir = way_to(i);
      if (dir != NOWHERE) mon_step(i, dir);
      continue;
    }
    if (mon_step(i, mdir[i])) continue; /* straight on if it can */
    by = (bb_rnd() & 2) + 1; /* if there is a wall too, the next to a side */
    for (dir = turn_of(i), tries = 0; tries < 4 && !mon_step(i, dir & 3);
         ++tries)
      dir += by;
  }
}

static void update_whelp(void) {
  unsigned char tries, d;
  if (!whelp_on) return;
  if (--whelp_t == 0) {
    whelp_on = 0;
    say("IT FLEW AWAY", BB_PINK);
    got_done(whelp_tx, whelp_ty);
    return;
  }
  if (--whelp_step_t) return;
  whelp_step_t = 9;
  d = bb_rnd() & 3 ? whelp_dir : bb_rnd() & 3;
  for (tries = 0; tries < 4; ++tries, d = (d + 1) & 3) {
    if (!look(whelp_tx, whelp_ty, d)) continue;
    whelp_tx = nx;
    whelp_ty = ny;
    whelp_dir = d;
    ++whelp_steps;
    return;
  }
}

/* The warlock appears, casts at the first wizard, lingers for a second and
 * goes to the next circle. */
static void update_warlock(void) {
  unsigned char x, y, dir;
  if (!warlock_wards || (warlock_t && --warlock_t)) return;
  if (warlock_phase) {
    next_warlock_circle();
    return;
  }
  x = circle_x[warlock_circle];
  y = circle_y[warlock_circle];
  if (gap(wtx[0], x) >= gap(wty[0], y))
    dir = wtx[0] < x ? D_LEFT : D_RIGHT;
  else
    dir = wty[0] < y ? D_UP : D_DOWN;
  if (is_wall(x + ddx[dir], y + ddy[dir])) dir = open_way(x, y);
  spawn_fireball(x, y, dir);
  warlock_phase = 1;
  warlock_t = 50;
}

/* Moves a bolt or fireball; 0 when it comes to a wall. */
static unsigned char fly(int *x, int *y, unsigned char dir,
                         unsigned char speed) {
  *x += ddx[dir] * speed;
  *y += ddy[dir] * speed;
  nx = *x >> 4;
  ny = *y >> 4;
  return !is_wall(nx, ny);
}

static void update_bolts(void) {
  unsigned char i, m, hit;
  for (i = 0; i < MAX_BOLTS; ++i) {
    if (!bon[i]) continue;
    if (!fly(&bx[i], &by[i], bdir[i], 8)) {
      bon[i] = 0;
      continue;
    }
    hit = 0;
    for (m = 0; m < MAX_MON; ++m) {
      if (mkind[m] && mtx[m] == nx && mty[m] == ny) {
        kill_monster(m, blance[i]);
        if (blance[i]) ++blance[i];
        hit = 1;
      }
    }
    if (whelp_on && whelp_tx == nx && whelp_ty == ny) {
      whelp_on = 0;
      double_next = 1;
      pay_at(1000, nx, ny, BB_CYAN);
      bb_sfx(SFX_BOOM);
      got_done(nx, ny);
      say("NEXT CHAMBER PAYS DOUBLE", BB_CYAN);
      hit = 1;
    }
    if (warlock_wards && warlock_phase && circle_x[warlock_circle] == nx &&
        circle_y[warlock_circle] == ny) { /* only while he lingers */
      break_warlock_ward();
      hit = 1;
    }
    if (hit && !blance[i]) bon[i] = 0;
  }
}

static void update_fireballs(void) {
  unsigned char i;
  for (i = 0; i < MAX_FB; ++i) {
    if (fbon[i] && (!fly(&fbx[i], &fby[i], fbdir[i], 3) || strike(nx, ny)))
      fbon[i] = 0;
  }
}

static void update_potions(void) {
  unsigned char k;
  for (k = 0; k < MAX_POT; ++k) {
    if (!pot_kind[k] || --pot_t[k]) continue;
    pot_kind[k] = PK_NONE;
    draw_cell(pot_tx[k], pot_ty[k]);
  }
}

static void draw_gates(void) {
  if (gate_n < 2) return;
  draw_cell(gate_x[0], gate_y[0]);
  draw_cell(gate_x[1], gate_y[1]);
}

/* A wizard on a gate comes out of the other one, unless somebody is there. */
static void use_gate(unsigned char p) {
  unsigned char other = wtx[p] == gate_x[0] && wty[p] == gate_y[0];
  unsigned char tx = gate_x[other], ty = gate_y[other];
  if (gate_cd || gate_n < 2 || mon_at(tx, ty, MAX_MON) ||
      (UP(!p) && wtx[!p] == tx && wty[!p] == ty))
    return;
  put_wizard(p, tx, ty);
  gate_cd = 150;
  draw_gates();
  bb_sfx(SFX_REVEAL);
}

/* A wizard has come to a new cell. */
static void arrive(unsigned char p) {
  unsigned char k;
  if (state == ST_SPELL) {
    for (k = 0; k < 5; ++k) {
      if (sc_sx[k] != nx || sc_sy[k] != ny) continue;
      touch_spell_stone(k);
      return;
    }
    return;
  }
  check_potions(p);
  if (grid[ny][nx] == C_GATE) use_gate(p);
}

static void update_wizards(void) {
  unsigned char p, i, joy, now = state, here = chamber;

  if (!two_player && bb_join2()) {
    two_player = walive[1] = 1;
    wlives[1] = 3;
    fresh_wizard(1, 100);
    bb_sfx(SFX_REVEAL);
    hud();
  }

  for (p = 0; p < 2; ++p) {
    if (!walive[p]) continue;
    if (wdown[p]) {
      if (--wdown[p]) continue;
      relocate_from_start(wstart_tx[p], wstart_ty[p]);
      place_wizard(p, 100);
      continue;
    }
    if (whurt[p]) --whurt[p];
    if (whaste[p]) --whaste[p];
    if (wbolt_cd[p]) --wbolt_cd[p];
    if (wstep[p] && !--wstep[p] && state == ST_PLAY &&
        grid[wty[p]][wtx[p]] == C_EXIT && way_down_open()) {
      descend(); /* the end of the step, as in Blip */
      return;
    }

    joy = p ? bb_joy2_now : two_player ? bb_joy1_now : bb_joy_now;
    if (joy & BB_FIRE) { /* a tap casts a bolt; held, bolts and a Reveal */
      cast_bolt(p);
      if (wfire_hold[p] < 20 && ++wfire_hold[p] == 16) cast_reveal(p);
    } else {
      wbolt_cd[p] = wfire_hold[p] = 0;
    }

    if (wstep[p] || !(joy & (BB_UP | BB_DOWN | BB_LEFT | BB_RIGHT))) continue;
    wdir[p] = joy & BB_UP     ? D_UP
              : joy & BB_DOWN ? D_DOWN
              : joy & BB_LEFT ? D_LEFT
                              : D_RIGHT;
    if (!look(wtx[p], wty[p], wdir[p]) || mon_at(nx, ny, MAX_MON)) continue;
    wpx[p] = wtx[p];
    wpy[p] = wty[p];
    wtx[p] = nx;
    wty[p] = ny;
    i = whaste[p] ? step_time * 2 / 3 : step_time;
    wstep[p] = wstep_max[p] = i ? i : 1; /* (the way down is at a step's end) */
    arrive(p);
    if (state != now || chamber != here) return;
  }
}

/* ---- the figures ----
 * Each is two sprites on top of each other: a black one with fine pixels over one with three colours. When there are more
 * than eight sprites' worth, the last figures go without the black one. An image that can be mirrored has its mirror
 * image right after it, so the sprite below it is two images on, not one. */
static unsigned char slot,
  spare; /* the next free sprite, and how many figures can still have both */

static void show(unsigned char img, unsigned char under, int x, int y) {
  if (slot == 8) return;
  if (spare && slot < 7) {
    --spare;
    bb_spr(slot++, img, x, y);
  }
  bb_spr(slot++, (unsigned char)(img + under), x, y);
}

/* Colour the last one shown. */
static void tint(unsigned char color) {
  bb_spr_color(slot - 1, color);
}

/* The rules move a monster a cell at a time; here it glides there, until its next step is due. The last is the whelp's. */
#define GLIDERS (MAX_MON + 1)
static unsigned char glide_x[GLIDERS], glide_y[GLIDERS], glide_dir[GLIDERS],
  glide_t[GLIDERS], glide_len[GLIDERS];
static unsigned char mirrored[GLIDERS]; /* 1: it last went left */
static int at_x, at_y; /* where the glider is now, for its sprite */
static unsigned char
  strides; /* how far through its step, 0..15; 0 when it stands */

static void glide(unsigned char i, unsigned char tx, unsigned char ty,
                  unsigned char frames) {
  static unsigned char back, d;
  if (tx != glide_x[i] || ty != glide_y[i]) {
    for (d = 0; d < 4; ++d)
      if (tx == (unsigned char)(glide_x[i] + ddx[d]) &&
          ty == (unsigned char)(glide_y[i] + ddy[d]))
        break;
    glide_x[i] = tx;
    glide_y[i] = ty;
    glide_t[i] = 0;
    if (d < 4 &&
        frames) { /* (else it is a new one, or one that was sent elsewhere) */
      glide_dir[i] = d;
      glide_t[i] = glide_len[i] = frames;
      if (d == D_LEFT) mirrored[i] = 1;
      if (d == D_RIGHT) mirrored[i] = 0;
    }
  }
  at_x = AT(tx);
  at_y = AT(ty) - 1;
  strides = 0;
  if (glide_t[i]) {
    back =
      (unsigned char)((unsigned char)(--glide_t[i] << 3) / glide_len[i] << 1);
    strides = (unsigned char)(16 - back) & 15;
    switch (glide_dir[i]) {
    case D_UP:
      at_y += back;
      break;
    case D_DOWN:
      at_y -= back;
      break;
    case D_LEFT:
      at_x += back;
      break;
    default:
      at_x -= back;
    }
  }
}

static void show_wizard(unsigned char p) {
  static const unsigned char turning[4] = {
    SPR_WIZARD, SPR_WIZARD_RIGHT, SPR_WIZARD_UP, SPR_WIZARD_RIGHT_FLIP};
  static unsigned char img, under, back, walks, d;
  static int x, y;

  x = AT(wtx[p]);
  y = AT(wty[p]) - 1;
  d = wdir[p];
  if (wdown[p]) { /* falls: spins, sinks and is gone in a burst */
    d = 100 - wdown[p];
    if (d < 32) {
      img = turning[(d >> 2) & 3];
      show(img, img == SPR_WIZARD_RIGHT || img == SPR_WIZARD_RIGHT_FLIP ? 2 : 1,
           x, y + (d >> 3));
    } else if (d < 44) {
      show((unsigned char)(SPR_BURST + ((unsigned char)(d - 32) >> 2)), 0, x,
           y);
    }
    return;
  }
  if (whurt[p] && (bb_frames & 2)) return;
  walks = 0;
  if (wstep[p]) {
    back = (wstep[p] << 4) / wstep_max[p];
    if (wtx[p] > wpx[p]) x -= back;
    if (wtx[p] < wpx[p]) x += back;
    if (wty[p] > wpy[p]) y -= back;
    if (wty[p] < wpy[p]) y += back;
    walks = (wtx[p] ^ wty[p]) & 1; /* a foot for every cell */
    if (back > 4 && back < 12) --y;
  }
  under = walks ? 255 : 1; /* a step has the colours of the image before it */
  if (cast_t[p]) --cast_t[p];
  if (d == D_LEFT || d == D_RIGHT) {
    img = cast_t[p] ? SPR_WIZARD_RIGHT_CAST
          : walks   ? SPR_WIZARD_RIGHT_STEP
                    : SPR_WIZARD_RIGHT;
    if (d == D_LEFT) ++img;
    under = 2;
  } else if (d == D_UP) {
    img = walks ? SPR_WIZARD_UP_STEP : SPR_WIZARD_UP;
    if (cast_t[p]) --y;
  } else if (cast_t[p]) {
    img = SPR_WIZARD_CAST;
    under = 1;
  } else {
    img = walks ? SPR_WIZARD_STEP : SPR_WIZARD;
  }
  show(img, under, x, y);
  if (p) tint(BB_RED);
  /* blue light about whoever hurries; it flickers out in the last second */
  if (whaste[p] > 50 ? bb_frames & 8 : whaste[p] & 4) tint(BB_CYAN);
}

static void show_monster(unsigned char i) {
  static const unsigned char gallop[4] = {SPR_HOUND_RUN, SPR_HOUND,
                                          SPR_HOUND_LEAP, SPR_HOUND};
  static unsigned char beat;
  beat =
    (unsigned char)(bb_frames + (i << 3)); /* (so they don't all move as one) */
  glide(i, mtx[i], mty[i], mstep[i]);
  switch (mkind[i]) {
  case MK_IMP: /* flaps, and hops along */
    if (strides > 3 && strides < 13) at_y -= 2;
    show(beat & 8 ? SPR_IMP : SPR_IMP_FLAP, 1, at_x, at_y - ((beat >> 3) & 1));
    break;
  case MK_WRAITH: /* floats, and shakes before it pounces */
    if (mpounce[i] && mpounce[i] != 0xFF) at_x += beat & 2 ? 1 : -1;
    show(beat & 16 ? SPR_WRAITH : SPR_WRAITH_DRIFT, 1, at_x,
         at_y - 2 + (bb_sin((unsigned char)(beat << 2)) >> 6));
    break;
  case MK_HOUND:
    show((unsigned char)((strides ? gallop[strides >> 2] : SPR_HOUND) +
                         mirrored[i]),
         2, at_x, at_y - (strides > 7 && strides < 12));
    if (malert[i]) tint(BB_YELLOW);
    break;
  default: /* a gargoyle spreads its wings and trembles, then spits */
    if (mwings[i] && mfire_t[i] < 20) at_x += beat & 2 ? 1 : 0;
    show(mwings[i] ? SPR_GARGOYLE_SPREAD : SPR_GARGOYLE, 1, at_x, at_y);
  }
}

/* Beside a cursed stone, what to press; else the wisp or the light of what got done, on its way. */
static void show_light(void) {
  static unsigned char p, k;
  if (slot == 8 || state != ST_PLAY) return;
  p = two_player && stone_beside(0) == stone_n;
  if (stone_beside(p) <
      stone_n) { /* over the wizard, or under him at the top */
    bb_spr(slot, SPR_HOLD_BUTTON, AT(wtx[p]),
           wty[p] < 3 ? AT(wty[p]) + 21 : AT(wty[p]) - 20);
    bb_spr_color(slot++, reveal_cd        ? BB_DARKGREY
                         : bb_frames & 16 ? BB_CYAN
                                          : BB_WHITE);
  } else if (bringing || wisp_shows()) {
    k = bb_frames << 2;
    bb_spr(slot, SPR_WISP, light_x + (bb_cos(k) >> 4),
           light_y + (bb_sin(k) >> 5));
    bb_spr_color(slot++, bb_frames & 4 ? BB_WHITE : BB_YELLOW);
  }
}

static void render_sprites(void) {
  static unsigned char p, i, n;

  slot = 0;
  n = mon_left + whelp_on + (warlock_wards != 0) + (burst_t != 0) + two_player +
      bb_pop_on + 2;
  for (i = 0; i < MAX_BOLTS; ++i) n += bon[i];
  for (i = 0; i < MAX_FB; ++i) n += fbon[i];
  spare = n < 8 ? (unsigned char)(8 - n) : 0;

  for (p = 0; p < (two_player ? 2 : 1); ++p) {
    if (walive[p]) show_wizard(p);
  }
  n = bb_frames & 4 ? SPR_BOLT : SPR_BOLT_TURNED;
  for (i = 0; i < MAX_BOLTS && slot < 8; ++i) {
    if (!bon[i]) continue;
    bb_spr(slot, n, bx[i] - 12, by[i] - 10);
    bb_spr_color(slot++, blance[i] ? BB_CYAN : BB_YELLOW);
  }
  for (i = 0; i < MAX_FB && slot < 8; ++i) {
    if (!fbon[i]) continue;
    bb_spr(slot, n, fbx[i] - 12, fby[i] - 10);
    bb_spr_color(slot++, bb_frames & 2 ? BB_ORANGE : BB_RED);
  }

  if (warlock_wards && (warlock_phase || warlock_t < 78 ||
                        bb_frames & 2)) { /* (he comes flickering) */
    show(warlock_phase || warlock_t < 16 ? SPR_WARLOCK_CAST : SPR_WARLOCK, 1,
         AT(circle_x[warlock_circle]),
         AT(circle_y[warlock_circle]) - 2 +
           (bb_sin((unsigned char)(bb_frames << 2)) >> 6));
  }
  if (whelp_on) {
    glide(MAX_MON, whelp_tx, whelp_ty, whelp_step_t);
    show((unsigned char)((bb_frames & 4 ? SPR_WHELP : SPR_WHELP_FLAP) +
                         mirrored[MAX_MON]),
         2, at_x, at_y - 2 - ((bb_frames >> 2) & 1));
  }
  if (burst_t) {
    --burst_t;
    bb_spr(slot < 8 ? slot++ : 7, (unsigned char)(SPR_BURST_3 - (burst_t >> 2)),
           AT(burst_x), AT(burst_y) + 1);
  }

  /* When there are too many for the sprites, each frame starts at the next monster. */
  i = mon_left > 5 ? (unsigned char)(bb_frames % MAX_MON) : 0;
  for (p = 0; p < MAX_MON && slot < 8; ++p) {
    if (++i >= MAX_MON) i = 0;
    if (mkind[i] && wraith_visible(i)) show_monster(i);
  }
  if (slot < 8 && bb_pop_show(slot, SPR_POINTS)) ++slot;
  show_light();
  while (slot < 8) bb_spr_hide(slot++);
}

static void title_screen(void) {
  static unsigned int at;
  static unsigned char t;
  bb_colors(BB_BLACK, BB_BLACK, BB_DARKGREY, BB_GREY);
  bb_spr_all_hide();
  bb_room(ROOM_TITLE);
  bb_music(SONG_THEME);
  /* The cellar below the word is lit like the game's. */
  memset(light, 0, sizeof light);
  for (t = 4; t < 40; t += 10) add_light(t, 17, 0);
  add_light(2, 22, 0);
  add_light(38, 21, 0);
  add_light(21, 21, 1);
  for (at = 17 * 40; at < 24 * 40; ++at) {
    t = BB_SCREEN[at];
    if (t >= TILE_FLOOR && t < TILE_DARK_FLOOR) {
      if (light[at] < 2) BB_SCREEN[at] = t + TILE_DARK_FLOOR - TILE_FLOOR;
      BB_COLOR[at] = floor_ink[light[at]];
    } else if (t == TILE_BRICKS || t == TILE_BRICKS + 1) {
      BB_COLOR[at] = wall_ink[light[at]];
    } else if (t >= TILE_CURSED && t < TILE_CURSED + 4) {
      BB_SCREEN[at] = t + TILE_LIT - TILE_CURSED;
      BB_COLOR[at] = BB_YELLOW;
    }
  }
  bb_show_best(14, 0, best / 10);
  state = ST_TITLE;
  bb_text(6, 11, BB_JOIN_TEXT, BB_GREY);
  two_player = 0; /* (one may have joined the last game) */
  for (;;) {
    bb_frame();
    bb_ai_choice(13);
    bb_press_fire(15, BB_WHITE);
    flicker();
    t = bb_frames << 1; /* the bolt's way from the staff to the imp */
    slot = 0;
    spare = 3;
    if (t < 112)
      bb_spr(slot++, bb_frames & 4 ? SPR_BOLT : SPR_BOLT_TURNED, 100 + t, 158);
    show(t < 24 ? SPR_WIZARD_RIGHT_CAST : SPR_WIZARD_RIGHT, 2, 84, 158);
    show(bb_frames & 8 ? SPR_IMP : SPR_IMP_FLAP, 1, 212,
         150 - ((bb_frames >> 3) & 1) - (t > 80 && t < 150 ? 12 : 0));
    show(bb_frames & 16 ? SPR_WRAITH : SPR_WRAITH_DRIFT, 1, 256,
         156 + (bb_sin((unsigned char)(bb_frames << 1)) >> 5));
    show(bb_frames & 8 ? SPR_HOUND_RUN_FLIP : SPR_HOUND_LEAP_FLIP, 2, 226, 177);
    while (slot < 8) bb_spr_hide(slot++);
    if (bb_btnp(BB_FIRE)) break;
  }
  bb_player_one();
}

/* Three lives each, and no points: a new game or one that is continued. */
static void begin(void) {
  score = 0;
  wlives[0] = 3;
  wlives[1] = two_player ? 3 : 0;
  walive[1] = 0;
  start_chamber();
}

static void update_spell_circle(void) {
  if (sc_showing) { /* the stones light up in the order to touch them in */
    if (sc_t % 35 == 0) show_spell_stones(sc_order[5 - sc_t / 35]);
    if (--sc_t == 0) {
      sc_showing = 0;
      sc_t = 1000;
      hud();
      show_spell_stones(5);
    }
  } else {
    update_wizards();
    if (state != ST_SPELL) return;
    if (--sc_t == 0) {
      next_chamber();
      bb_middle(PANEL, 16, "THE CIRCLE FADES", BB_LIGHTBLUE); /* on its card */
      return;
    }
  }
  render_sprites();
}

static void update_play(void) {
  if (chamber_wait) {
    if (--chamber_wait < MAP_H - 1) draw_row(MAP_H - 2 - chamber_wait);
    return;
  }
  if (reveal_t) --reveal_t;
  flicker();
  move_ring();
  spread_light();
  if (said_t && --said_t < 3) draw_row(5 + said_t);
  if (taunt_t && !--taunt_t) hud();
  if (bb_frames & 1) draw_map_tile();
  if (reveal_cd && --reveal_cd == 0) hud();
  if (lance_win && --lance_win == 0) hud();
  if (gate_cd && --gate_cd == 0) draw_gates();

  update_wizards();
  if (state != ST_PLAY || chamber_wait) return;
  update_bolts();
  update_fireballs();
  if (state != ST_PLAY) return;
  update_monsters();
  if (state != ST_PLAY) return;
  update_whelp();
  update_warlock();
  update_wisp();
  update_potions();
  render_sprites();
}

int main(void) {
  bb_init();
  for (;;) {
    title_screen();
    chamber = 1;
    double_next = 0;
    begin();
    while (state != ST_TITLE) {
      bb_frame();
      if (state == ST_PLAY) {
        update_play();
      } else if (state == ST_SPELL) {
        update_spell_circle();
      } else {
        bb_num(19, 12, cont_t / 50 + 1, 1, BB_WHITE);
        if (cont_t < 410 && bb_btnp(BB_FIRE)) { /* 0.8 s on, not in mid-fight */
          begin();
        } else if (--cont_t == 0) {
          state = ST_TITLE;
        }
      }
    }
  }
}

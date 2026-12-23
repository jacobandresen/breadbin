/* rooms.c - the rooms from blip-spec/bubbler.spec, trapdoors, and pins.
 *
 * The rooms are painted in MAP, one after the other: "round 1" and on, 26 cells wide, from the second row down. A tile
 * there is a cell here: a wall or a ledge, a slope, a trapdoor, pins, water; and a letter says who starts there: 1 and
 * 2 the players, W a walker, H a hopper, G a ghost, C a clever one. One more room at the end is one more round. */
#include <string.h>
#include "bubbler.h"
#include "assets.h"

unsigned char room_grid[ROOM_H][ROOM_STRIDE];
int start_x[2], start_y[2];
static unsigned char trap_count;
static unsigned char trap_row[MAX_TRAPS], trap_c0[MAX_TRAPS],
  trap_c1[MAX_TRAPS];
/* 0 shut, 1 shaking, 2 open, and for how much longer */
static unsigned char trap_st[MAX_TRAPS], trap_tm[MAX_TRAPS];
static unsigned char pin_timer;

/* A cell is 12 x 8 pixels, a character and a half: three thirds of 4 pixels. The tiles from TILE_EMPTY on hold, for each
 * kind of cell in this order, a character of its thirds 1 and 2 and one of its thirds 2 and 3. */
enum {
  K_EMPTY,
  K_LEFT,
  K_MIDDLE,
  K_RIGHT,
  K_UP,
  K_DOWN,
  K_UP_FOOT,
  K_DOWN_FOOT,
  K_TRAP,
  K_TRAP_OPEN,
  K_PINS,
  K_PINS_WARN,
  K_PINS_UP,
  K_SPRING,
  K_WATER
};
/* the characters made here: a cell's end, the next's start */
#define JOIN_0   160
#define JOIN_MAX 48
static unsigned char join_n, join_of[JOIN_MAX];

/* The character that ends with cell kind a and goes on with b. */
static unsigned char join(unsigned char a, unsigned char b) {
  unsigned char key = (unsigned char)(a << 4) | b, i;
  const unsigned char *from, *to;
  unsigned char *out;
  for (i = 0; i < join_n; ++i)
    if (join_of[i] == key) return JOIN_0 + i;
  if (join_n == JOIN_MAX) return 32;
  join_of[join_n++] = key;
  from = bb_tile_picture(TILE_EMPTY + a + a + 1);
  to = bb_tile_picture(TILE_EMPTY + b + b);
  out = (unsigned char *)bb_tile_picture(JOIN_0 + i);
  for (key = 0; key < 8; ++key)
    out[key] = (unsigned char)(from[key] << 4) | (to[key] >> 4);
  return JOIN_0 + i;
}

static unsigned char pins_showing(void) {
  return pin_timer >= PIN_SHOW_AT && pin_timer < PIN_DOWN_AT;
}

unsigned char pins_up(void) {
  return pin_timer >= PIN_UP_AT && pin_timer < PIN_DOWN_AT;
}

/* What a cell looks like now. */
static unsigned char kind(unsigned char c, unsigned char r) {
  const unsigned char *cell = &room_grid[r][c];
  switch (*cell) {
  case C_PLAT:
    if (cell[-1] != C_PLAT) return K_LEFT;
    return cell[1] != C_PLAT ? K_RIGHT : K_MIDDLE;
  case C_SLOPE_L:
    return K_UP;
  case C_SLOPE_R:
    return K_DOWN;
  case C_TRAP:
    return K_TRAP;
  case C_OPEN:
    return K_TRAP_OPEN;
  case C_PINS:
    return pins_up() ? K_PINS_UP : pins_showing() ? K_PINS_WARN : K_PINS;
  case C_WTOP:
    return K_SPRING;
  case C_WATER:
    return K_WATER;
  }
  if (!r) return K_EMPTY;
  cell -= ROOM_STRIDE;
  return *cell == C_SLOPE_L   ? K_UP_FOOT
         : *cell == C_SLOPE_R ? K_DOWN_FOOT
                              : K_EMPTY;
}

/* The colour of a kind's own pixels. */
static const unsigned char ink[15] = {
  BB_WHITE, BB_WHITE,  BB_WHITE, BB_WHITE,  BB_CYAN, BB_CYAN,  BB_CYAN, BB_CYAN,
  BB_WHITE, BB_YELLOW, BB_WHITE, BB_YELLOW, BB_RED,  BB_WHITE, BB_CYAN};

/* The dusk behind an empty character. */
static unsigned char dusk(unsigned char y) {
  return y < 4          ? 32
         : y < 6        ? TILE_DUSK
         : y < 8        ? TILE_DUSK_2
         : y < 9        ? TILE_DUSK_3
         : y < DUSK_ROW ? TILE_DUSK_4
         : y < 11       ? TILE_DUSK_3
         : y < 13       ? TILE_DUSK_2
         : y < 15       ? TILE_DUSK
                        : 32;
}

/* A third of a cell and the next one: of kind k, or the dusk. */
static void put(unsigned char x, unsigned char y, unsigned char k,
                unsigned char tile) {
  bb_set_tile_col(x, y, k ? tile : dusk(y), 8 | ink[k]);
}

/* Draw the pair a cell is in: thirds 1 and 2 of the first, the third that they
 * share, thirds 2 and 3 of the second. */
static void draw_cell(unsigned char c, unsigned char r) {
  unsigned char k, n, x, y = ROOM_OY + r;
  c = (c - 1) | 1;
  x = 2 + (c >> 1) * 3;
  k = kind(c, r);
  n = kind(c + 1, r);
  put(x, y, k, TILE_EMPTY + k + k);
  put(x + 1, y, k ? k : n, join(k, n));
  put(x + 2, y, n, TILE_EMPTY + n + n + 1);
}

static void wall(unsigned char x, unsigned char r) {
  bb_set_tile_col(x, ROOM_OY + r, x & 1 ? TILE_WALL_R : TILE_WALL,
                  8 | room_walls[round_no]);
}

#define SLOPE(cell) ((cell) == C_SLOPE_L || (cell) == C_SLOPE_R)

static void draw_room(void) {
  static unsigned char c, r;
  static const unsigned char *cell, *above;
  unsigned int at = 40 * ROOM_OY + 2;
  join_n = 0;
  above = room_grid[ROOM_H - 1]; /* bricks, never a slope */
  for (r = 0; r < ROOM_H; ++r, at += 40) {
    memset(BB_SCREEN + at, dusk(ROOM_OY + r), 36); /* mostly it is empty */
    memset(BB_COLOR + at, 8 | BB_WHITE, 36);
    cell = room_grid[r];
    wall(0, r);
    wall(1, r);
    wall(38, r);
    wall(39, r);
    for (c = 1; c < ROOM_W - 1; c += 2)
      if (cell[c] | cell[c + 1] | SLOPE(above[c]) | SLOPE(above[c + 1]))
        draw_cell(c, r);
    above = cell;
  }
  /* The ceiling and the floor are of the wall's bricks, with a gap. */
  for (c = 2; c < 38; ++c)
    if (c < 17 || c > 22) {
      wall(c, 0);
      wall(c, ROOM_H - 1);
    }
}

/* It shakes for a while, then opens. */
void room_trigger_trap(unsigned char col, unsigned char row) {
  unsigned char i;
  for (i = 0; i < trap_count; ++i) {
    if (trap_row[i] != row || col < trap_c0[i] || col > trap_c1[i]) continue;
    if (trap_st[i]) return;
    trap_st[i] = 1;
    trap_tm[i] = TRAP_SHAKE_FRAMES;
    return;
  }
}

/* The cell that a tile of the MAP stands for, and the letters for C_P1 to C_CLEVER. */
static const unsigned char cell_of[] = {
  C_EMPTY, C_PLAT, C_PLAT, C_PLAT, C_SLOPE_L, C_SLOPE_R, C_EMPTY, C_EMPTY,
  C_TRAP,  C_TRAP, C_PINS, C_PINS, C_PINS,    C_WTOP,    C_WATER};
static const char who[] = "12WHGC";

static unsigned char cell_at(unsigned char tile) {
  static unsigned char i;
  if (tile >= TILE_EMPTY)
    return cell_of[(unsigned char)(tile - TILE_EMPTY) >> 1];
  if (tile == TILE_WALL) return C_PLAT;
  for (i = 0; i < 6; ++i)
    if (tile == (who[i] & 63)) return C_P1 + i;
  return C_EMPTY;
}

void room_load(void) {
  static const unsigned char *from;
  static unsigned char cell, row, col;
  static int x, y;
  from = BB_SPARE + 40 * ROOM_OY;
  enemies_clear();
  pin_timer = trap_count = 0;
  bb_room_get(round_no, BB_SPARE);
  for (row = 0; row < ROOM_H; ++row, from += 40) {
    for (col = 0; col < ROOM_W; ++col) {
      cell = cell_at(from[col]);
      if (cell <= C_WATER && cell != C_TRAP) {
        room_grid[row][col] = cell;
        continue;
      }
      room_grid[row][col] = cell == C_TRAP ? cell : C_EMPTY;
      x = (int)col << TSHIFT;
      y = (int)row << TSHIFT;
      if (cell >= C_WALK) {
        enemy_add(cell - C_WALK + E_WALK, x, y);
      } else if (cell >= C_P1) {
        start_x[cell - C_P1] = x;
        start_y[cell - C_P1] = y;
      } else if (cell == C_TRAP) {
        if (room_grid[row][col - 1] != C_TRAP) {
          trap_row[trap_count] = row;
          trap_c0[trap_count] = col;
          trap_st[trap_count++] = 0;
        }
        trap_c1[trap_count - 1] = col;
      }
    }
  }
  draw_room();
}

static void set_trap(unsigned char i, unsigned char cell) {
  unsigned char c;
  for (c = trap_c0[i]; c <= trap_c1[i]; ++c) {
    room_grid[trap_row[i]][c] = cell;
    draw_cell(c, trap_row[i]);
  }
}

static void tint_trap(unsigned char i, unsigned char color) {
  unsigned char x = CELL_X(trap_c0[i]), end = CELL_X(trap_c1[i] + 1);
  for (; x < end; ++x) bb_tile_color_at(x, ROOM_OY + trap_row[i], 8 | color);
}

void room_update(void) {
  unsigned char i, c, r;
  for (i = 0; i < trap_count; ++i) {
    if (!trap_st[i]) continue;
    if (--trap_tm[i]) {
      if (trap_st[i] == 1 && !(trap_tm[i] & 3))
        tint_trap(i, trap_tm[i] & 4 ? BB_YELLOW : BB_RED);
    } else if (trap_st[i] == 1) {
      trap_st[i] = 2;
      trap_tm[i] = TRAP_OPEN_FRAMES;
      set_trap(i, C_OPEN);
    } else {
      trap_st[i] = 0;
      set_trap(i, C_TRAP);
    }
  }
  if (++pin_timer == PIN_CYCLE) pin_timer = 0;
  if (pin_timer != PIN_SHOW_AT && pin_timer != PIN_UP_AT &&
      pin_timer != PIN_DOWN_AT)
    return;
  for (r = 0; r < ROOM_H; ++r)
    for (c = 0; c < ROOM_W; ++c)
      if (room_grid[r][c] == C_PINS) draw_cell(c, r);
}

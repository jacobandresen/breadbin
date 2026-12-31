/* body.c - what all that moves has in common: gravity, floors, slopes, walls. */
#include "bubbler.h"

#ifdef __CC65__
#pragma codesize(200) /* quick: this is done for all of them, all the time */
#endif

int bx_, by_, bvy_;
unsigned char bground_, bslide_;

void body_fall(void) {
  static unsigned char col, foot, was, cell;
  col = CELL(bx_ + TILE / 2);
  /* resting on a platform: quick */
  if (!bvy_ && !(by_ & (TILE - 1)) && by_ >= 0) {
    foot = CELL(by_) + 1;
    if (foot < ROOM_H && room_grid[foot][col] == C_PLAT) {
      bground_ = AT_REST;
      bslide_ = 0;
      return;
    }
  }
  was = by_ >= 0 ? CELL(by_ + TILE - 1) : 0;
  bvy_ += gravity;
  if (bvy_ > (int)max_fall) bvy_ = max_fall;
  by_ += bvy_;
  bground_ = bslide_ = 0;
  if (by_ >= ROOM_H * TILE) by_ -= ROOM_H * TILE; /* the hole in the floor */
  if (by_ < 0 || bvy_ < 0) return;
  foot = CELL(by_ + TILE);
  if (foot <= was || foot >= ROOM_H) return;
  cell = room_grid[foot][col];
  if (!SOLID(cell)) return;
  by_ = (int)(foot - 1) << TSHIFT;
  bvy_ = 0;
  bground_ = 1;
  if (cell == C_TRAP) {
    room_trigger_trap(col, foot);
  } else if (cell != C_PLAT) { /* down the slope */
    bslide_ = cell == C_SLOPE_R ? 2 : 4;
    body_push(cell == C_SLOPE_R ? SLIDE_SPD : -SLIDE_SPD);
    was = CELL(bx_ + TILE / 2);
    if (was != col && foot + 1 < ROOM_H && room_grid[foot + 1][was] == cell)
      by_ += TILE;
  }
}

/* Move dx across; returns whether a wall is in the way. */
unsigned char __fastcall__ body_push(int dx) {
  bx_ += dx;
  if (bx_ < TILE)
    bx_ = TILE;
  else if (bx_ > RIGHT)
    bx_ = RIGHT;
  else
    return 0;
  return 1;
}

/* No floor in that direction. */
unsigned char __fastcall__ body_edge(signed char dir) {
  static unsigned char col, foot;
  col = CELL(bx_ + TILE / 2) + dir;
  foot = CELL(by_ + TILE);
  return foot >= ROOM_H || !SOLID(room_grid[foot][col]);
}

/* The cell the middle of it is in. */
unsigned char body_cell(void) {
  unsigned char row = CELL(by_ + TILE / 2);
  return row < ROOM_H ? room_grid[row][CELL(bx_ + TILE / 2)] : C_EMPTY;
}

/* The dragon that touches it, or NOBODY. */
unsigned char body_dragon(void) {
  static unsigned char p, high;
  high = ((unsigned int)by_ >> 8) + 2;
  for (p = 0; p < 2; ++p)
    if (pactive[p] &&
        (unsigned char)(high - (unsigned char)((unsigned int)py[p] >> 8)) < 5 &&
        NEAR_TILE(py[p], by_) && NEAR_TILE(px[p], bx_) && !pdying[p])
      break;
  return p;
}

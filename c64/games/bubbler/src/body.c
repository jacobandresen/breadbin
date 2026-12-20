/* body.c - shared tile collision, gravity, slopes, trapdoors, and floor wrap. */
#include "bubbler.h"

int bx_, by_, bvy_;
unsigned char bground_, bslide_;

void body_fall(void) {
  int old_y, foot_row, old_foot_row, col, n_col;
  unsigned char cell;

  old_y = by_;
  if (bvy_ < (int)max_fall) {
    bvy_ += (int)gravity;
    if (bvy_ > (int)max_fall) bvy_ = (int)max_fall;
  }
  by_ += bvy_;
  bground_ = 0;
  bslide_ = 0;

  if (by_ >= 0 && bvy_ >= 0) {
    col = (bx_ + (TILE >> 1)) >> TSHIFT;
    if (col < 1) col = 1;
    if (col > ROOM_W - 2) col = ROOM_W - 2;

    old_foot_row = (old_y + TILE - 1) >> TSHIFT;
    foot_row = (by_ + TILE) >> TSHIFT;

    if (foot_row > old_foot_row && foot_row < ROOM_H && room_is_solid(col, foot_row)) {
      by_ = (foot_row - 1) << TSHIFT;
      bvy_ = 0;
      bground_ = 1;
      cell = room_grid[foot_row][col];
      if (cell == C_TRAP) {
        room_trigger_trap(col, foot_row);
      } else if (cell == C_SLOPE_R) {
        bslide_ = 2; /* right */
        if (!body_blocked(SLIDE_SPD)) {
          bx_ += SLIDE_SPD;
          n_col = (bx_ + (TILE >> 1)) >> TSHIFT;
          if (n_col != col && foot_row + 1 < ROOM_H && room_grid[foot_row + 1][n_col] == C_SLOPE_R) {
            by_ = foot_row << TSHIFT;
          }
        }
      } else if (cell == C_SLOPE_L) {
        bslide_ = 4; /* left */
        if (!body_blocked(-SLIDE_SPD)) {
          bx_ -= SLIDE_SPD;
          n_col = (bx_ + (TILE >> 1)) >> TSHIFT;
          if (n_col != col && foot_row + 1 < ROOM_H && room_grid[foot_row + 1][n_col] == C_SLOPE_L) {
            by_ = foot_row << TSHIFT;
          }
        }
      }
    }
  }

  /* Fall through the hole in the floor -> wrap in at the ceiling. */
  if (by_ >= ROOM_H * TILE) {
    by_ -= ROOM_H * TILE;
  }
}

unsigned char body_blocked(int dx) {
  int nx = bx_ + dx;
  if (nx < 1 * TILE) return 1;
  if (nx > (ROOM_W - 2) * TILE) return 1;
  return 0;
}

unsigned char body_edge(signed char dir) {
  int col = ((bx_ + (TILE >> 1)) >> TSHIFT) + (dir > 0 ? 1 : -1);
  int foot_row = (by_ + TILE) >> TSHIFT;
  if (col < 1 || col > ROOM_W - 2) return 1;
  if (foot_row < 0 || foot_row >= ROOM_H) return 1;
  return !room_is_solid(col, foot_row);
}

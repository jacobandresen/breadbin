/* body.c - shared tile collision, gravity, slopes, trapdoors, and floor wrap. */
#include "bubbler.h"

int bx_, by_, bvy_;
unsigned char bground_, bslide_;

#define DIV512(v) ((unsigned char)((unsigned int)(v) >> 8) >> 1)

void body_fall(void) {
  int old_y;
  unsigned char foot_row, old_foot_row, col, n_col, cell;

  /* Fast path: already resting flush on a solid platform */
  if (bvy_ == 0 && (by_ & 511) == 0 && by_ >= 0) {
    col = DIV512(bx_ + (TILE >> 1));
    if (col < 1) col = 1;
    if (col > ROOM_W - 2) col = ROOM_W - 2;
    foot_row = (unsigned char)(DIV512(by_) + 1);
    if (foot_row < ROOM_H && room_grid[foot_row][col] == C_PLAT) {
      bground_ = 1;
      bslide_ = 0;
      return;
    }
  }

  old_y = by_;
  if (bvy_ < (int)max_fall) {
    bvy_ += (int)gravity;
    if (bvy_ > (int)max_fall) bvy_ = (int)max_fall;
  }
  by_ += bvy_;
  bground_ = 0;
  bslide_ = 0;

  if (by_ >= 0 && bvy_ >= 0) {
    old_foot_row = old_y >= 0 ? DIV512(old_y + TILE - 1) : 0;
    foot_row = DIV512(by_ + TILE);

    if (foot_row > old_foot_row && foot_row < ROOM_H) {
      col = DIV512(bx_ + (TILE >> 1));
      if (col < 1) col = 1;
      if (col > ROOM_W - 2) col = ROOM_W - 2;
      cell = room_grid[foot_row][col];
      if (cell == C_PLAT || cell == C_SLOPE_L || cell == C_SLOPE_R ||
          (cell == C_TRAP && room_is_solid(col, foot_row))) {
        by_ = (int)(foot_row - 1) << TSHIFT;
        bvy_ = 0;
        bground_ = 1;
        if (cell == C_TRAP) {
          room_trigger_trap(col, foot_row);
        } else if (cell == C_SLOPE_R) {
          bslide_ = 2; /* right */
          if (!body_blocked(SLIDE_SPD)) {
            bx_ += SLIDE_SPD;
            n_col = DIV512(bx_ + (TILE >> 1));
            if (n_col != col && foot_row + 1 < ROOM_H &&
                room_grid[foot_row + 1][n_col] == C_SLOPE_R) {
              by_ = (int)foot_row << TSHIFT;
            }
          }
        } else if (cell == C_SLOPE_L) {
          bslide_ = 4; /* left */
          if (!body_blocked(-SLIDE_SPD)) {
            bx_ -= SLIDE_SPD;
            n_col = DIV512(bx_ + (TILE >> 1));
            if (n_col != col && foot_row + 1 < ROOM_H &&
                room_grid[foot_row + 1][n_col] == C_SLOPE_L) {
              by_ = (int)foot_row << TSHIFT;
            }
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

unsigned char __fastcall__ body_blocked(int dx) {
  int nx = bx_ + dx;
  if (nx < 1 * TILE) return 1;
  if (nx > (ROOM_W - 2) * TILE) return 1;
  return 0;
}

unsigned char __fastcall__ body_edge(signed char dir) {
  unsigned char col = DIV512(bx_ + (TILE >> 1));
  unsigned char foot_row, cell;
  col = (unsigned char)(dir > 0 ? col + 1 : col - 1);
  if (col < 1 || col > ROOM_W - 2) return 1;
  if (by_ < -TILE) return 1;
  foot_row = DIV512(by_ + TILE);
  if (foot_row >= ROOM_H) return 1;
  cell = room_grid[foot_row][col];
  if (cell == C_PLAT || cell == C_SLOPE_L || cell == C_SLOPE_R) return 0;
  if (cell == C_TRAP) return !room_is_solid((int)col, (int)foot_row);
  return 1;
}

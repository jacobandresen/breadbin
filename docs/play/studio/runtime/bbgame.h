/* bbgame.h - what the screens of most games have: the score, the lives, the best score and PRESS FIRE. A game that wants
 * them includes this in its main.c, after assets.h; it carries only the functions it calls. */
#ifndef BBGAME_H
#define BBGAME_H

#include <string.h>
#include "bb.h"

#ifdef __CC65__
/* clang-format off */
#pragma warn (unused-func, off)
/* clang-format on */
#endif

/* PRESS FIRE on a title screen's row `cy`, blinking: call it every frame. */
static void bb_press_fire(unsigned char cy, unsigned char color) {
  bb_text(14, cy, bb_frames & 32 ? "PRESS  FIRE" : "           ", color);
}

/* The level of AI on a title screen's row `cy` (cells 13 to 25); left and right on the stick choose. Call it every frame, there and
 * where a game that is over waits for another. */
static void bb_ai_choice(unsigned char cy) {
  static const char names[] = "CHILL \0SHARP \0WICKED"; /* 7 bytes each */
  static unsigned char half; /* a frame: the whole took two fifths of one */
  if (bb_btnp(BB_LEFT) && bb_ai_level) --bb_ai_level;
  if (bb_btnp(BB_RIGHT) && bb_ai_level < BB_WICKED) ++bb_ai_level;
  half ^= 1;
  if (half)
    bb_text(18, cy, names + bb_ai_level * 7, BB_YELLOW);
  else {
    bb_text(13, cy, "AI <", BB_WHITE);
    bb_text(25, cy, ">", BB_WHITE);
  }
}

/* `s` in the middle of the leftmost `wide` cells of row `cy`. */
static void bb_middle(unsigned char wide, unsigned char cy, const char *s,
                      unsigned char color) {
  bb_text((wide - strlen(s)) >> 1, cy, s, color);
}

/* The `record` (in tens) at cell cx, cy, once there is one, or that a game over with `points` beats it. Returns the best
 * from now on. */
static unsigned int bb_best(unsigned char cx, unsigned char cy,
                            unsigned int points, unsigned int record) {
  if (!record) return points;
  if (points > record) {
    bb_text(cx, cy, "NEW BEST!", BB_YELLOW);
    return points;
  }
  bb_text(cx, cy, "BEST", BB_YELLOW);
  bb_score(cx + 5, cy, record, 1, BB_WHITE);
  return record;
}
/* The record alone, for a title screen. */
#define bb_show_best(cx, cy, record) bb_best(cx, cy, 0, record)

/* A number below 100 in as few characters as it needs. */
static void bb_small(unsigned char cx, unsigned char cy, unsigned char n,
                     unsigned char color) {
  bb_num(cx, cy, n, n > 9 ? 2 : 1, color);
}

/* What the points are multiplied by, "X3" at cell cx of the top row; blank for once. */
static void bb_times(unsigned char cx, unsigned char n) {
  bb_text(cx, 0, n > 1 ? "X" : "  ", BB_YELLOW);
  if (n > 1) bb_num(cx + 1, 0, n, 1, BB_YELLOW);
}

#ifdef TILE_COIN
/* The score (in tens) at the top left, after its coin. */
static void bb_purse(unsigned int points) {
  bb_set_tile_col(1, 0, TILE_COIN, BB_YELLOW);
  bb_score(3, 0, points, 1, BB_WHITE);
}
#endif

#ifdef TILE_HEART
/* `n` lives as hearts from cell cx of the top row, in `room` cells: the first `kept` stay, in grey, when they are lost. */
static void bb_hearts(unsigned char cx, unsigned char n, unsigned char kept,
                      unsigned char room, unsigned char color) {
  unsigned char i;
  for (i = 0; i < room; ++i, ++cx)
    bb_set_tile_col(cx, 0, i < n || i < kept ? TILE_HEART : 32,
                    i < n ? color : BB_DARKGREY);
}

/* The same in the bitmap, three of them, with the pen at BB_COPY. */
static void bb_bhearts(unsigned char cx, unsigned char n) {
  unsigned char i;
  for (i = 0; i < 3; ++i, ++cx)
    bb_blit((int)cx * 8, 0, bb_tile_picture(i < n ? TILE_HEART : ' '), 1, 8);
}
#endif

#endif

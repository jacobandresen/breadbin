/* bbbest.h - the best score at the end of a game. A game that wants it includes this in its main.c. */
#ifndef BBBEST_H
#define BBBEST_H

#include "bb.h"

/* A game is over with `points` (in tens): on row `cy`, in the middle, that it is the best yet, or what the `record` is, or
 * nothing after a first game. Returns the best from now on. */
static unsigned int bb_best(unsigned char cy, unsigned int points,
                            unsigned int record) {
  if (!record) return points;
  if (points > record) {
    bb_text(15, cy, "NEW BEST!", BB_YELLOW);
    return points;
  }
  bb_text(15, cy, "BEST", BB_YELLOW);
  bb_score(20, cy, record, 1, BB_WHITE);
  return record;
}

#endif

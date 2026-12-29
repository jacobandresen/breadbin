/* ai_learn.c - finding out which of a few things works.
 *
 * What a thing is worth is one byte: a mean of what it brought, in which the latest
 * counts most. Each time it moves an eighth of the way to what it just brought, so
 * after five more times about half of the old opinion is gone. A plain mean would never
 * forget, and a player changes.
 *
 * Choosing by such means, and trying the others now and then, is called a bandit, after
 * the machine with many arms (Sutton & Barto, Reinforcement Learning, chapter 2:
 * incompleteideas.net/book/the-book-2nd.html). */
#include "ai.h"

/* The 7 rounds the eighth up. Without it the last steps would be 0, and a value that
 * should end at 255 would stop at 248. */
void ai_learn(ai_byte *value, ai_byte reward) {
  if (reward > *value)
    *value += (reward - *value + 7) >> 3;
  else
    *value -= (*value - reward + 7) >> 3;
}

ai_byte ai_pick(const ai_byte *values, ai_byte n, ai_byte curious, ai_word *seed) {
  ai_byte i, best = 0;
  if (ai_dice(seed, 255) < curious) return ai_dice(seed, n);
  for (i = 1; i < n; ++i)
    if (values[i] > values[best]) best = i;
  return best;
}

/* ai_draw.c - choosing among a few things by how much each weighs.
 *
 * Laid end to end, the weights make a line. The roll picks a place on it, and the thing
 * it falls on is drawn:
 *
 *     weights   60, 0, 30, 10       |-------- 0 --------|--- 2 ---| 3 |
 *     roll      128 of 256                             ^ thing 0
 *
 * So a style of play is a row of numbers, and a new opponent is a new row. (Graham, An
 * Introduction to Utility Theory, in Game AI Pro, chapter 9: gameaipro.com.) */
#include "ai.h"

ai_byte ai_draw(const ai_byte *weights, ai_byte n, ai_byte roll) {
  ai_byte at = 0, i = n;
  while (i) at += weights[--i];
  at = (ai_word)at * roll >> 8;
  /* The last is not asked, so there is an answer even if all weigh 0. */
  --n;
  while (i < n && at >= weights[i]) at -= weights[i++];
  return i;
}

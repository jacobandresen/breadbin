/* ai_way.c - the way to something.
 *
 * With 256 ways to a turn, a way is a byte, and adding to it goes round without a
 * thought: 250 + 10 is 4.
 *
 * The way of something is an arc tangent, which wants a division and a table. The table
 * holds an eighth of a turn in 33 steps, and a place in any other eighth is mirrored
 * into this one. (Shiffman, The Nature of Code, chapter 5, on what it is good for:
 * natureofcode.com/autonomous-agents.) */
#include "ai.h"

/* The way of something 32 to the right and 0 to 32 down: the arc tangent of n / 32, in
 * 256ths of a turn. One eighth of a turn is enough; the other seven are its mirror. */
static const ai_byte ways[33] = {0,  1,  3,  4,  5,  6,  8,  9,  10, 11, 12,
                                 13, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24,
                                 25, 25, 26, 27, 28, 29, 29, 30, 31, 31, 32};

/* How large a number is, with its sign left out. It takes and gives a word, because
 * words wrap round alike on every machine, which C does not promise of numbers with a
 * sign. */
static ai_word size(ai_word n) {
  return n & 0x8000 ? (ai_word)(0 - n) : n;
}

/* Mirrors the place into the eighth between right and right-and-down, reads the way in
 * the table, and mirrors that back. */
ai_byte ai_way(ai_int dx, ai_int dy) {
  ai_word across = size(dx), down = size(dy), steep = down > across, t;
  ai_byte way;
  if (steep) t = across, across = down, down = t;
  if (!across) return 0; /* it is right here: any way will do */
  while (across > 1023) across >>= 1, down >>= 1; /* so that 32 times it fits a word */
  way = ways[(ai_word)(down * 32 + (across >> 1)) / across]; /* rounded, not cut off */
  if (steep) way = 64 - way;
  if (dx < 0) way = 128 - way;
  return dy < 0 ? (ai_byte)(0 - way) : way;
}

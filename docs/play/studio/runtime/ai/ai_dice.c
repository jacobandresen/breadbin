/* ai_dice.c - luck that can be repeated.
 *
 * A number of 16 bits is mixed with itself, shifted: left by 7, right by 9, left by 8.
 * With these three shifts it comes by all 65,535 numbers but 0 before it repeats, and
 * from 0 it would never get away, so no seed may be 0. (Marsaglia's xorshift, 2003:
 * jstatsoft.org/article/view/v008i14.) It needs no multiplication, which a 6502 has
 * not. */
#include "ai.h"

ai_byte ai_dice(ai_word *seed, ai_byte n) {
  ai_word s = *seed;
  s ^= s << 7 & 0xffff; /* (where an int has 32 bits, the upper ones go) */
  s ^= s >> 9;
  s ^= s << 8 & 0xffff;
  *seed = s;
  /* The lower byte is 0 to 255; n 256ths of it are 0 to n - 1. No division, and no side
   * is favoured by more than 1 in 256. */
  return (ai_byte)((s & 255) * n >> 8);
}

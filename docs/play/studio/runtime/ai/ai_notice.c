/* ai_notice.c - seeing somebody's habits.
 *
 * Each thing that can be done has a byte. When one is done, all of them fade, by an
 * eighth and 1, and that one gains 32. Done every time, it climbs 32, 59, 83, 104, 122
 * and so on to 248, where fading takes 32 too. Done every other time it stays about
 * 120, every third time 80: so the byte says how much of what was done lately was this,
 * and what somebody has stopped doing is soon forgotten. */
#include "ai.h"

/* (A byte is enough for every step, which on a 6502 is three times as fast as a word.) */
void ai_notice(ai_byte *habits, ai_byte n, ai_byte did) {
  ai_byte is;
  while (n--) {
    is = habits[n];
    if (is) is -= (is >> 3) + 1;
    if (n == did) is += 32;
    habits[n] = is;
  }
}

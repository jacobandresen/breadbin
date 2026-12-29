/* ai_steer.c - context steering: weigh every way by itself, then take one.
 *
 * Who adds "toward the goal" and "away from the wall" together gets a way between the
 * two, which may be good for neither. Here they stay apart. Being clear comes first: a
 * way that is not clear enough loses to any that is. Only among those does it matter
 * where the goal lies.
 *
 *      \  |  /          five ways, clear for      9   40   20   30    9
 *     __\ | /__         clear enough (20)?       no  yes  yes  yes   no
 *         o             it wants the last: it takes the fourth
 *
 * It looks where it wants to go first, then one way further to both sides at a time. So
 * the first that is clear enough is the nearest too, and nothing beyond it is looked at:
 * looking is what costs. In the open that is one look, not five.
 *
 * (Fray, Context Steering, in Game AI Pro 2, chapter 18: gameaipro.com.) */
#include "ai.h"

ai_byte ai_steer(ai_byte ways, ai_byte want, ai_byte enough, AiLook look, void *game) {
  ai_byte off, side, way, room, best = want, most = 0;
  for (off = 0; off < ways && most < enough; ++off) {
    for (side = 0; side < 2; ++side) {
      way = side ? want - off : want + off;
      if (way >= ways || (side && !off)) continue; /* beside the fan (below 0 is above 200), or seen */
      room = look(way, game);
      if (room > most) most = room, best = way;
    }
  }
  return best;
}

/* ai_map.c - distance maps: how far every cell is from the nearest goal.
 *
 * The map is worked out from the goals outward (breadth-first search). A goal is 0
 * steps away, what lies beside it 1, what lies beside that 2, and so on round every
 * wall:
 *
 *     # # # # # # #
 *     # G 1 2 # 8 #        A hunter anywhere steps to a smaller number, and is on a
 *     # 1 2 3 # 7 #        shortest way. Any number of hunters use the same map.
 *     # 2 3 4 5 6 #
 *     # # # # # # #
 *
 * The queue holds the cells that were reached but not yet looked round from, the
 * nearest first. A cell is reached once, by a shortest way, so its number is final at
 * once, and the queue never needs more places than there are cells. That is also why
 * the work can stop anywhere and go on in the next frame.
 *
 * A way may be shut in one direction only. Since the map grows backward, from the goal
 * to those who are after it, a cell beside is reached if one can step from *there* to
 * here.
 *
 * (Erickson, Algorithms, chapter 8: jeffe.cs.illinois.edu/teaching/algorithms.) */
#include "ai.h"
#ifdef __CC65__
#pragma codesize(100) /* small: a C64 has little room */
#endif

void ai_map_clear(AiMap *m) {
  register const ai_byte *wall = m->walls;
  register ai_byte *at = m->steps;
  ai_byte *end = at + m->cells;
  while (at != end) *at++ = (*wall++ & 1) | AI_FAR; /* AI_WALL is one more */
  m->next = m->end = m->queue;
}

void ai_map_goal(AiMap *m, ai_word cell) {
  m->steps[cell] = 0;
  *m->end++ = cell;
}

/* Takes cells from the front of the queue, and puts what is new beside them at the
 * back. Only a cell that is AI_FAR is new: a wall is not, nor what was reached before.
 * No cell looks beyond the field, because its edge is wall. Whether the way is shut is
 * asked last: few cells get that far.
 *
 * `at` goes round the cell as a pointer, up, left, right and down, where indexes would
 * be plainer: a 6502 does it in half the time. */
ai_byte ai_map_flood(AiMap *m, ai_word cells) {
  register ai_byte *at;
  register ai_word *end = m->end;
  ai_word *next = m->next, left = cells, cell;
  const ai_byte *walls = m->walls;
  ai_byte *base = m->steps, steps, wide = m->wide;
#define REACH(from)                                                                      \
  if (*at == AI_FAR) {                                                                   \
    cell = (ai_word)(at - base);                                                         \
    if (!(walls[cell] & AI_SHUT(from))) *at = steps, *end++ = cell;                      \
  }
  while (next != end && left--) {
    at = base + *next++;
    steps = *at + 1;
    if (steps == AI_FAR) continue; /* a byte counts no farther */
    at -= wide;
    REACH(AI_DOWN)
    at += wide - 1;
    REACH(AI_RIGHT)
    at += 2;
    REACH(AI_LEFT)
    at += wide - 1;
    REACH(AI_UP)
  }
  m->next = next;
  m->end = end;
  return next == end;
}

ai_word ai_beside(const AiMap *m, ai_word cell, ai_byte way) {
  if (way == AI_UP) return cell - m->wide;
  if (way == AI_DOWN) return cell + m->wide;
  return way == AI_RIGHT ? cell + 1 : cell - 1;
}

/* Downhill: the smallest number beside it, if that is smaller than its own, and the way
 * there is not shut. AI_FAR and AI_WALL are the largest there are, so they are never
 * chosen. */
ai_byte ai_map_to(const AiMap *m, ai_word cell) {
  ai_byte way, steps, least = m->steps[cell], best = AI_STAY;
  for (way = AI_UP; way <= AI_LEFT; ++way) {
    steps = m->steps[ai_beside(m, cell, way)];
    if (steps < least && !(m->walls[cell] & AI_SHUT(way))) least = steps, best = way;
  }
  return best;
}

/* Uphill: the largest number beside it, if that is larger than its own. Here AI_FAR and
 * AI_WALL have to be left out. */
ai_byte ai_map_from(const AiMap *m, ai_word cell) {
  ai_byte way, steps, most = m->steps[cell], best = AI_STAY;
  for (way = AI_UP; way <= AI_LEFT; ++way) {
    steps = m->steps[ai_beside(m, cell, way)];
    if (steps < AI_FAR && steps > most && !(m->walls[cell] & AI_SHUT(way)))
      most = steps, best = way;
  }
  return best;
}

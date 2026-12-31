/* ai_floor.c - a room seen from the side as a map: floors, gaps, slopes and holes.
 *
 * A cell is a column of a floor, and the air over it up to the next floor. A floor is
 * walked along, and jumped up through from below. In the air there is only one way, and
 * that is down, but for where a leap carries: over a gap, or up past the end of a floor
 * and over on to it. Those ways through the air are opened here:
 *
 *     # = = = > > = = #        > a gap that is leapt over
 *     #       ^       #        ^ up beside the end of the floor, and then over
 *     # = = = = = = = #
 *
 * After that it is a map like any other (ai_map.c). What a map does not say is how to
 * take a step: whether to walk or to leap, and how far. The two questions below look
 * ahead along the way for that. */
#include "ai.h"
#ifdef __CC65__
#pragma codesize(100) /* small: a C64 has little room */
#endif

/* The nearest floor to one side of `cell` that a leap gets to, not past a slope that
 * rises there. `cell` itself when there is none. */
static ai_word ledge(const ai_byte *walls, ai_word cell, ai_byte way) {
  ai_byte n, stop = 1 | (way == AI_LEFT ? AI_RISE_LEFT : AI_RISE_RIGHT);
  ai_word at = cell;
  for (n = 0; n < AI_GAP && !(walls[at] & stop); ++n) {
    way == AI_LEFT ? --at : ++at;
    if (walls[at] & AI_FLOOR) return at;
  }
  return cell;
}

/* Opens the ways through the air from `cell` to the floors beside it. Returns whether
 * there is one. */
static ai_byte open_leaps(ai_byte *walls, ai_word cell) {
  ai_word at, left = ledge(walls, cell, AI_LEFT), right = ledge(walls, cell, AI_RIGHT);
  for (at = cell; at != left; --at) walls[at] &= ~AI_SHUT(AI_LEFT);
  for (at = cell; at != right; ++at) walls[at] &= ~AI_SHUT(AI_RIGHT);
  return left != right;
}

#define RISES (AI_RISE_LEFT | AI_RISE_RIGHT)
#define HOLDS (AI_FLOOR | RISES)

/* First what is not a floor: whoever is there can only go on to where something holds,
 * and up only on a slope. Then the leaps, from every floor. */
void ai_floors(ai_byte *walls, ai_word cells, ai_byte wide) {
  ai_word i;
  ai_byte is;
  for (i = wide; i < cells; ++i) {
    is = walls[i];
    if (is & (AI_FLOOR | 1)) continue;
    if (!(walls[i - 1] & HOLDS)) is |= AI_SHUT(AI_LEFT);
    if (!(walls[i + 1] & HOLDS)) is |= AI_SHUT(AI_RIGHT);
    if (!(is & RISES)) is |= AI_SHUT(AI_UP);
    walls[i] = is;
  }
  for (i = wide; i < cells; ++i) {
    is = walls[i];
    if (!(is & AI_FLOOR)) continue;
    open_leaps(walls, i);
    if (is & AI_SHUT(AI_UP)) continue;
    if (!open_leaps(walls, i - wide) && !(walls[i - wide] & AI_FLOOR))
      walls[i] |= AI_SHUT(AI_UP);
  }
}

/* It looks along the way until there is a floor, or the way turns. */
ai_byte ai_floor_to(const AiMap *m, ai_word cell) {
  ai_byte is, then, n, way = ai_map_to(m, cell);
  if (way != AI_LEFT && way != AI_RIGHT) return way;
  for (n = 0; n <= AI_GAP; ++n) {
    way == AI_LEFT ? --cell : ++cell;
    is = m->walls[cell];
    if (is & AI_FLOOR) return n ? way | AI_LEAP : way;
    then = ai_map_to(m, cell);
    if (then != way) {
      if (then == AI_UP && is & (way == AI_LEFT ? AI_RISE_LEFT : AI_RISE_RIGHT))
        return way | AI_CLIMB;
      return n && is & RISES ? way | AI_LEAP : way;
    }
  }
  return way;
}

ai_word ai_ledge(const AiMap *m, ai_word cell) {
  ai_word up = cell - m->wide, left, right;
  if (m->walls[up] & AI_FLOOR) return up;
  left = ledge(m->walls, up, AI_LEFT), right = ledge(m->walls, up, AI_RIGHT);
  return right == up || (left != up && m->steps[left] < m->steps[right]) ? left : right;
}

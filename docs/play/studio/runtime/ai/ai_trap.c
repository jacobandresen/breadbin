/* ai_trap.c - the ways out of a place, and who shuts which.
 *
 * Who follows a way out gets to where to wait at it: far enough off that the prey is on
 * its way there already, and cannot go back when it sees who is there.
 *
 * Then the places are shared out. First every place takes the nearest hunter who is
 * free. That can leave the last place with somebody from the far end, so then they trade,
 * two at a time, as long as the later of the two gets there sooner by it, or as late with
 * less walking:
 *
 *              place 0  place 1
 *     hunter A    2        3         A goes to 0 and B to 1: the trap shuts after 9.
 *     hunter B    4        9         They trade, and it shuts after 4.
 *
 * With a handful of hunters that ends after a trade or two. Tried on 20,000 fields with
 * three places and five hunters, it found the best there is nine times in ten, and was a
 * third of a step late on average.
 *
 * (For the best every time: Burkard and Cela, Linear Assignment Problems and Extensions,
 * section 5: www.opt.math.tugraz.at/~cela/papers/lap_bericht.pdf.) */
#include "ai.h"
#ifdef __CC65__
#pragma codesize(100) /* small: a C64 has little room */
#endif

/* The cell that `way` leads to, or `cell` when it leads nowhere. */
static ai_word step(const AiMap *m, ai_word cell, ai_byte way) {
  ai_word to = ai_beside(m, cell, way);
  return m->walls[cell] & AI_SHUT(way) || m->walls[to] & 1 ? cell : to;
}

/* Like someone in a corridor: straight on, or else the first way there is that is not back.
 * Where the corridor parts it takes one of the ways, and does not mind the other: whoever
 * waits at the end leaves the prey a chance. */
ai_word ai_out(const AiMap *m, ai_word cell, ai_byte way, ai_byte steps) {
  ai_word at = cell, to;
  ai_byte turn, back;
  while (steps--) {
    to = step(m, at, way);
    back = way > AI_RIGHT ? way - 2 : way + 2;
    for (turn = AI_UP; to == at && at != cell && turn <= AI_LEFT; ++turn)
      if (turn != back) to = step(m, at, way = turn);
    if (to == at) return cell;
    at = to;
  }
  return at;
}

/* How far off hunter `h` of `n` is, by the row of a place. Nobody is AI_FAR off. */
static ai_byte from(const ai_byte *row, ai_byte n, ai_byte h) {
  return h < n ? row[h] : AI_FAR;
}

/* Whether `h` has one of the first `places` already. */
static ai_byte taken(const ai_byte *who, ai_byte places, ai_byte h) {
  while (places--)
    if (who[places] == h) return 1;
  return 0;
}

/* Whether `a` with `b` is better than `c` with `d`. */
static ai_byte better(ai_byte a, ai_byte b, ai_byte c, ai_byte d) {
  ai_byte is = a > b ? a : b, was = c > d ? c : d;
  return is < was || (is == was && (ai_word)a + b < (ai_word)c + d);
}

void ai_share(const ai_byte *off, ai_byte places, ai_byte hunters, ai_byte *who) {
  const ai_byte *row = off, *other;
  ai_byte p, q, h, k, traded;

  for (p = 0; p < places; ++p, row += hunters) {
    k = hunters;
    for (h = 0; h < hunters; ++h)
      if (row[h] < from(row, hunters, k) && !taken(who, p, h)) k = h;
    who[p] = k;
  }
  do {
    traded = 0;
    for (p = 0, row = off; p < places; ++p, row += hunters)
      for (q = p + 1, other = row + hunters; q < places; ++q, other += hunters) {
        h = who[p], k = who[q];
        if (better(from(row, hunters, k), from(other, hunters, h),
                   from(row, hunters, h), from(other, hunters, k)))
          who[p] = k, who[q] = h, traded = 1;
      }
  } while (traded);
}

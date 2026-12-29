/* ai_tune.c - finding good numbers for a game, when each game takes long and luck has a
 * say.
 *
 * With three numbers of ten values there are a thousand settings, and one game of each
 * would say little. But a game with setting (7, 2, 5) says something about every
 * setting with a 7 in the first place, and something surer about those with 7 and 2. So
 * a game is remembered for each value in it and for each pair of values, and what a
 * setting promises is the sum of what is known of its parts.
 *
 * What to play next is the setting with the best promise, where a part that was seldom
 * seen gets something extra: it may be better than it looked. The extra for one part is
 *
 *     curious * root(log2(all games) / (games with this part + 1/2))
 *
 * points. It shrinks as the part is seen, and grows slowly while it is not, so nothing
 * is given up for good after a bad day.
 *
 * This is the N-Tuple Bandit Evolutionary Algorithm (Lucas, Liu & Perez-Liebana 2018:
 * arxiv.org/abs/1802.05991); the extra is that of UCB1 (Lattimore & Szepesvari, Bandit
 * Algorithms, chapter 7).
 *
 * There is no floating point, so scores are kept x 128, and roots and their factors
 * scaled:
 *
 *     rare       = 1024 * 1 / root(n + 1/2)
 *     root(bits) =   16 * root(log2(games))
 *     their product, by curious, / 128 is the extra x 128 */
#include "ai.h"

#define NEAR 50 /* settings looked at before each game */

/* The square root, rounded down, bit by bit from the top. Up to 2047, which is more
 * than any root here. */
static ai_word root(unsigned long x) {
  ai_word r = 0, bit;
  for (bit = 1024; bit; bit >>= 1)
    if ((unsigned long)(r + bit) * (r + bit) <= x) r += bit;
  return r;
}

static void copy(ai_byte *to, const ai_byte *from) {
  ai_byte a;
  for (a = 0; a < AI_DIMS; ++a) to[a] = from[a];
}

/* What is known of the value of number `a` in setting `v`, or of the values of `a` and
 * `b` together if they are two. `seen` holds a table for a alone, then one for a and a
 * + 1, a and a + 2 and so on, then the same for a + 1. So who asks for the pairs in
 * this order finds them by going on from `at`, and nobody has to keep where each table
 * begins. */
static AiSeen *known(const AiTune *t, const ai_byte *v, ai_byte a, ai_byte b,
                     AiSeen **at) {
  AiSeen *here = *at;
  if (a == b) {
    *at += t->sizes[a];
    return here + v[a];
  }
  *at += (ai_word)t->sizes[a] * t->sizes[b];
  return here + (ai_word)v[a] * t->sizes[b] + v[b];
}

/* What a setting promises, x 128: the mean scores of its parts, and the extra for what
 * is little known. A part never seen counts as an average one. If it counted as 0, one
 * good game would beat everything untried, and the search would end there. */
static long promise(const AiTune *t, const ai_byte *v, ai_word curious) {
  AiSeen *at = t->seen;
  long sum = 0;
  ai_word rare = 0;
  ai_byte a, b;
  for (a = 0; a < t->dims; ++a)
    for (b = a; b < t->dims; ++b) {
      const AiSeen *s = known(t, v, a, b, &at);
      sum += s->n ? s->mean : t->mean;
      rare += s->rare;
    }
  return sum + (long)curious * rare / 128;
}

/* Makes `now` the most promising of NEAR changes to it, and returns what it promises. A
 * change gives one of the numbers another value, and each of the others with one chance
 * in as many as there are: two that only work together must be able to change
 * together. */
static long look_around(AiTune *t, ai_word curious) {
  ai_byte from[AI_DIMS], to[AI_DIMS], i, a, one;
  long is, most = -1;
  copy(from, t->now);
  for (i = 0; i < NEAR; ++i) {
    copy(to, from);
    one = ai_dice(&t->seed, t->dims);
    for (a = 0; a < t->dims; ++a)
      if (a == one || !ai_dice(&t->seed, t->dims)) to[a] = ai_dice(&t->seed, t->sizes[a]);
    is = promise(t, to, curious);
    if (is > most) most = is, copy(t->now, to);
  }
  return most;
}

/* Goes through the tables once only to find where they end. */
void ai_tune_clear(AiTune *t) {
  AiSeen *at = t->seen, *s;
  ai_byte a, b;
  t->games = t->mean = 0;
  for (a = 0; a < t->dims; ++a)
    for (b = a; b < t->dims; ++b) known(t, t->now, a, b, &at);
  for (s = t->seen; s < at; ++s)
    s->n = s->mean = 0, s->rare = 1448; /* 1024 / the root of 1/2 */
}

/* A mean is kept without a sum: a new score moves it by an nth of the difference. */
void ai_tune_learn(AiTune *t, ai_byte score) {
  AiSeen *at = t->seen, *s;
  ai_byte a, b;
  ai_word bits = 0, n;
  for (a = 0; a < t->dims; ++a)
    for (b = a; b < t->dims; ++b) {
      s = known(t, t->now, a, b, &at);
      ++s->n;
      s->mean += (score * 128L - s->mean) / (long)s->n;
      s->rare = root(2097152UL / (2UL * s->n + 1)); /* 1024 squared / (n + 1/2) */
    }
  ++t->games;
  t->mean += (score * 128L - t->mean) / (long)t->games;
  for (n = t->games; n; n >>= 1) bits += 256; /* 256 times the logarithm, near enough */
  look_around(t, t->curious * root(bits));
}

/* Goes from the best near to the best near that, NEAR times, and remembers the best of
 * all. */
void ai_tune_best(AiTune *t) {
  ai_byte best[AI_DIMS], i;
  long is, most = -1;
  for (i = 0; i < NEAR; ++i) {
    is = look_around(t, 0);
    if (is > most) most = is, copy(best, t->now);
  }
  copy(t->now, best);
}
#undef NEAR

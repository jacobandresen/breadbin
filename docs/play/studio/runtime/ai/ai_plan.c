/* ai_plan.c - a player that knows nothing of the game but how to try it out.
 *
 * It keeps a plan: a move for each of the next few turns. Before each move it changes
 * the plan somewhere, has the game played by it on a copy, and keeps the change if that
 * was worth more. Then it makes the first move of the plan. The rest is not thrown
 * away: the next turn starts from it, so a good idea gets better from turn to turn.
 *
 * This is rolling horizon evolution, with one parent and one child (Gaina et al. 2020:
 * arxiv.org/abs/2003.12331). A tree search would look at more ways to go on, but wants
 * memory for each; this wants one plan. */
#include "ai.h"

ai_byte ai_plan(AiPlan *p, AiWorth worth, void *game) {
  ai_byte plan[AI_PLAN], i, from, to, move;
  ai_word n;
  long is;

  /* The last move was made: the others come one nearer, and one is new at the end. */
  for (i = 1; i < p->length; ++i) p->plan[i - 1] = p->plan[i];
  p->plan[p->length - 1] = ai_dice(&p->seed, p->moves);
  p->most = p->least = worth(p->plan, p->length, game);

  for (n = 0; n < p->tries; ++n) {
    /* A change is one move held for a while, since a game seldom turns on a single one.
     * First each move there is, from now on: so nothing that can be done at once is
     * overlooked, whatever the dice say. After that any move, anywhere in the plan. */
    move = n < p->moves ? (ai_byte)n : ai_dice(&p->seed, p->moves);
    from = n < p->moves ? 0 : ai_dice(&p->seed, p->length);
    to = from + 1 + ai_dice(&p->seed, p->length - from);
    for (i = 0; i < p->length; ++i) plan[i] = i >= from && i < to ? move : p->plan[i];
    is = worth(plan, p->length, game);
    if (is < p->least) p->least = is;
    if (is <= p->most) continue;
    p->most = is;
    for (i = from; i < to; ++i) p->plan[i] = move;
  }
  return p->plan[0];
}

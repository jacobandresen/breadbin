/* spec.h - what a game's test/rules.c and the rule runner (spec.c) share.
 *
 * rules.c is compiled with the game itself, so it sees the game's own variables:
 *
 *   #include "spec.h"
 *   #include "game.h"      // the game's src/main.c, its ints 16 bits as on the C64
 *
 * and answers for the words of blip-spec's games/<game> (its format: that repository's FORMAT.md). Each case runs in a process of its
 * own, on a game fresh from bb_init(); the real main loop runs, one bb_frame() at a time. */
#ifndef SPEC_H
#define SPEC_H

#include <stdlib.h>
#include <string.h>
#include "bb.h"
#include "assets.h"
#include "stage.h" /* frames(), hold(), tap(), broken() */

/* Is this step's phrase `s`? */
#define IS(s) (!strcmp(words, s))

/* ── for rules.c to write ── */

/* From power-on (the title) into play. */
void spec_start(void);
/* The same for the players (play.c), and no more than a player does; to be written only where one press is not enough. */
void spec_play(void);
/* Make a fact so; 0 if the game has no such fact. */
int spec_given(const char *words, double v);
/* Do something (v is 1 when the spec names no value); 0 if the game has no such act. */
int spec_when(const char *words, double v);
/* What a fact is now, into *v; 0 if the game has no such fact. */
int spec_fact(const char *words, double *v);
/* Optional: what is at a place of the level's drawing, counted from 1 at its top left: what one of the spec's signs means,
 * or "nothing". */
const char *spec_place(int row, int column);
/* Optional: wait `secs`, keeping play going (a ball off the ground). Without it, the frames just run. */
void spec_wait(double secs);

#endif

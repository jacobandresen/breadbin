/* spec.h - what a game's test/rules.c and the rule runner (spec.c) share.
 *
 * rules.c is compiled with the game itself, so it sees the game's own variables:
 *
 *   #include "spec.h"
 *   #include "game.h"      // the game's src/main.c, its ints 16 bits as on the C64
 *
 * and answers for the words of blip-spec's <game>.spec (its format: that repository's README). Each case runs in a process of its
 * own, on a game fresh from bb_init(); the real main loop runs, one bb_frame() at a time. */
#ifndef SPEC_H
#define SPEC_H

#include <stdlib.h>
#include <string.h>
#include "bb.h"
#include "assets.h"

/* Is this step's phrase `s`? */
#define IS(s) (!strcmp(words, s))

/* ── for rules.c to use ── */

/* Run `n` frames with the sticks as they are. */
void frames(int n);
/* Hold player `p`'s (1 or 2) stick at BB_ bits, until told otherwise. */
void hold(int p, int bits);
/* Press and let go: player `p`'s stick at `bits` for one frame, then centred for one. */
void tap(int p, int bits);
/* The rule cannot go on (a step that never came): fails it, with the reason. */
void broken(const char *why);

/* ── for rules.c to write ── */

/* From power-on (the title) into play. */
void spec_start(void);
/* Make a fact so; 0 if the game has no such fact. */
int spec_given(const char *words, double v);
/* Do something (v is 1 when the spec names no value); 0 if the game has no such act. */
int spec_when(const char *words, double v);
/* What a fact is now, into *v; 0 if the game has no such fact. */
int spec_fact(const char *words, double *v);
/* Optional: what is at a place of the scene's map, counted from 1 at its top left: one of the words of the spec's key,
 * or "nothing". */
const char *spec_place(int row, int column);
/* Optional: wait `secs`, keeping play going (a ball off the ground). Without it, the frames just run. */
void spec_wait(double secs);

#endif

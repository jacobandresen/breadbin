/* stage.h - running the game under test (stage.c). */
#ifndef STAGE_H
#define STAGE_H

/* Switch the machine on: the game from its start to its first frame, its chances following from `seed`. */
void power_on(unsigned int seed);
/* Makes the level of AI the one of this name (chill, sharp, wicked); 0 if there is none. BLIP_AI_LEVEL names the one a game starts with. */
int ai_named(const char *name);
/* Run `n` frames with the sticks as they are. */
void frames(int n);
/* Hold player `p`'s (1 or 2) stick at BB_ bits, until told otherwise. */
void hold(int p, int bits);
/* Press and let go: player `p`'s stick at `bits` for one frame, then centred for one. */
void tap(int p, int bits);
/* A number the spec tunes: its words, the game's variable for it (unsigned), and how many of the variable's make one, as 50 frames do a
 * second. */
typedef struct {
  const char *words;
  void *at;
  unsigned long size;
  double one;
} Tuned;
#define TUNED(words, variable, one) {words, &variable, sizeof variable, one}
/* Optional: a game's, in its test/rules.c, with a {0} after the last. */
extern const Tuned spec_tuned[] __attribute__((weak));
/* What the number of these words is, and to make it `v`; nothing else changes with it. Fails without such a number. */
double tuned(const char *words);
void tune(const char *words, double v);

/* The rule cannot go on (a step that never came): fails it, with the reason. */
void broken(const char *why);

#endif

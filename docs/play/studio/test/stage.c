/* stage.c - the game as a coroutine: its real main loop runs, one bb_frame() at a time, with the sticks as the test holds
 * them. For the rule runner (spec.c) and the players (play.c). */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>
#include "bb.h"
#include "stage.h"

short game_main(void); /* 16-bit ints: see game.h */

unsigned char
  bb_test_pad[2]; /* the sticks, as bb_linux.c reads them in a test */
unsigned int bb_test_seed;

static ucontext_t test_ctx, game_ctx;
static char stack[1 << 17];

static void game(void) {
  game_main();
}
void bb_test_frame(void) {
  swapcontext(&game_ctx, &test_ctx);
}

int ai_named(const char *name) {
  static const char *const names[] = {"chill", "sharp", "wicked"};
  unsigned char i;
  for (i = 0; i < 3; ++i)
    if (!strcmp(names[i], name)) bb_ai_level = i;
  return !strcmp(names[bb_ai_level], name);
}

void power_on(unsigned int seed) {
  const char *level = getenv("BLIP_AI_LEVEL");
  if (level && !ai_named(level)) broken(level);
  bb_test_seed = seed;
  getcontext(&game_ctx);
  game_ctx.uc_stack.ss_sp = stack;
  game_ctx.uc_stack.ss_size = sizeof stack;
  game_ctx.uc_link = &test_ctx;
  makecontext(&game_ctx, game, 0);
  frames(1);
}

void frames(int n) {
  while (n-- > 0) swapcontext(&test_ctx, &game_ctx);
}
void hold(int p, int bits) {
  bb_test_pad[p - 1] = (unsigned char)bits;
}
void tap(int p, int bits) {
  hold(p, bits);
  frames(1);
  hold(p, 0);
  frames(1);
}

static const Tuned *find_tuned(const char *words) {
  const Tuned *t = spec_tuned;
  while (t && t->words && strcmp(t->words, words)) ++t;
  if (!t || !t->words) broken(words);
  return t;
}
double tuned(const char *words) {
  const Tuned *t = find_tuned(words);
  unsigned long is = 0;
  memcpy(&is, t->at, t->size);
  return is / t->one;
}
void tune(const char *words, double v) {
  const Tuned *t = find_tuned(words);
  unsigned long is = (unsigned long)lround(v * t->one);
  memcpy(t->at, &is, t->size);
}

/* Optional: a game whose play must be kept going through a long wait takes it itself. */
__attribute__((weak)) void spec_wait(double secs) {
  frames((int)lround(secs * 50));
}

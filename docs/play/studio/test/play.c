/* play.c - lets blip-spec's players play a game: players.mjs starts this program, and blip-spec's lib/pipe.mjs has the lines they
 * speak.
 *
 * A state is all of the program's memory: the game's variables, the machine's and the coroutine's stack. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bb.h"
#include "stage.h"

#define STEP 12 /* frames a move is held: 0.24 s */
#define PRESS                                                                  \
  6 /* of them with the button down, so two moves with it are two presses */
#define HELD      0x20u /* in a pad: the button stays down */
#define ACROSS    40    /* an eighth of the screen */
#define DOWN      25
#define STATES    4
#define LOOK      25 /* frames the stick is tried */
#define FAR_APART 8  /* pixels that are no accident */

int spec_fact(const char *words, double *v);
int bb_test_spr(int n, int *x, int *y);
extern char __data_start[], _end[];

static FILE *answers;               /* never changed once play starts, */
static char *saved[STATES], *fresh; /* nor these */
static char *score_is, *loss_is, *over_is, *away_is;
static int rises;
/* Part of the state, as is the game: what its facts were a frame ago, how much was lost in all, how far there is to go, and which
 * sprite is the player's. */
static double score, had, away, lost, to_go;
static int you = -1;

void broken(const char *why) {
  fprintf(stderr, "%s\n", why);
  exit(1);
}

static double fact(const char *words) {
  double v = 0;
  if (*words && !spec_fact(words, &v)) broken(words);
  return v;
}

static void save(char *to) {
  memcpy(to, __data_start, (size_t)(_end - __data_start));
}
static void load(const char *from) {
  memcpy(__data_start, from, (size_t)(_end - __data_start));
}

/* One frame, and whether it took a loss. What scores may be the thing the player was
 * on the way to: that the next one is farther off is no going back. */
static int cost(void) {
  double scored = score, held = had, off = away, by;
  frames(1);
  score = fact(score_is), had = fact(loss_is), away = fact(away_is);
  if (away < off || score <= scored) to_go += away - off;
  by = rises ? had - held : held - had;
  if (by > 0) lost += by;
  return by > 0;
}

static int apart(const int a[3], const int b[3]) {
  return a[2] && b[2] ? abs(a[0] - b[0]) + abs(a[1] - b[1]) : 0;
}

/* Most games are played from the title with one press. */
__attribute__((weak)) void spec_play(void) {
  tap(1, BB_FIRE);
}

/* The player is the first sprite that heeds the stick: it is somewhere else after half a second of left than after as much of right
 * from the same moment, or after up than after down. (Farthest would be wrong: Bouncer's ball, thrown, goes farther than its paddle.)
 * Looks again each half second, as many games begin with a wait. */
static void find_player(void) {
  static const int ways[4] = {BB_LEFT, BB_RIGHT, BB_UP, BB_DOWN};
  int look, w, n, (*seen)[8][3] = malloc(4 * sizeof *seen);
  char *now = malloc((size_t)(_end - __data_start));
  int best = -1;
  for (look = 0; look < 10 && best < 0; ++look) {
    save(now);
    for (w = 0; w < 4; ++w) {
      hold(1, ways[w]);
      frames(LOOK);
      for (n = 0; n < 8; ++n)
        seen[w][n][2] = bb_test_spr(n, &seen[w][n][0], &seen[w][n][1]);
      load(now);
    }
    for (n = 0; n < 8 && best < 0; ++n)
      if (apart(seen[0][n], seen[1][n]) + apart(seen[2][n], seen[3][n]) >
          FAR_APART)
        best = n;
    if (best < 0) frames(LOOK);
  }
  you = best;
  free(seen);
  free(now);
}

/* "mouse stays=6;meals a level=5;" */
static void take_numbers(char *numbers) {
  char *name, *value;
  for (name = strtok(numbers, "="); name && (value = strtok(NULL, ";"));
       name = strtok(NULL, "="))
    tune(name, atof(value));
}

static void answer(int to) {
  int x = -1, y = -1;
  int over = *over_is ? fact(over_is) != 0 : !rises && had <= 0;
  if (to >= 0) save(saved[to]);
  if (you >= 0 && !bb_test_spr(you, &x, &y)) x = y = -1;
  fprintf(answers, "%g %g %d %d %d %g\n", score, lost, over,
          x < 0 ? -1 : x / ACROSS, y < 0 ? -1 : y / DOWN, to_go);
  fflush(answers);
}

/* "facts score;lives;0;game over;" */
static void take_facts(char *line) {
  strsep(&line, " ");
  line[strcspn(line, "\n")] = 0;
  score_is = strsep(&line, ";"), loss_is = strsep(&line, ";");
  rises = atoi(strsep(&line, ";"));
  over_is = strsep(&line, ";"), away_is = line;
}

int main(void) {
  static char facts[256];
  char line[256], pads[128], numbers[256];
  int i, from, to, stop, hurt;
  long dice;
  unsigned pad;
  answers = fdopen(3, "w");
  if (!answers || !fgets(facts, sizeof facts, stdin))
    broken("play: no players to play with");
  take_facts(facts);
  for (i = 0; i < STATES; ++i) saved[i] = malloc((size_t)(_end - __data_start));
  fresh = malloc((size_t)(_end - __data_start));
  save(fresh);
  while (fgets(line, sizeof line, stdin)) {
    *numbers = 0;
    if (sscanf(line, "new %d %ld %255[^\n]", &to, &dice, numbers) >= 2) {
      load(fresh);
      power_on((unsigned)dice);
      spec_play();
      take_numbers(numbers);
      find_player();
      score = fact(score_is), had = fact(loss_is), to_go = away = fact(away_is);
    } else if (sscanf(line, "run %d %d %ld %d %127s", &from, &to, &dice, &stop,
                      pads) == 5) {
      load(saved[from]);
      if (dice >= 0) bb_seed((unsigned)dice);
      for (i = hurt = 0; pads[i / STEP * 2] && !(stop && hurt); ++i) {
        sscanf(pads + i / STEP * 2, "%2x", &pad);
        if (i % STEP >= PRESS && !(pad & HELD)) pad &= ~(unsigned)BB_FIRE;
        hold(1, (int)(pad & ~HELD));
        hurt |= cost();
      }
    } else
      broken("not a line play.c knows");
    answer(to);
  }
  return 0;
}

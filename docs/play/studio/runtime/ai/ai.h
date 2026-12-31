/* blip-ai 2.0.0 (MIT) - thinking for small games, in C that a C64 can run (cc65).
 *
 * This file is the whole interface. Each .c file explains how its part works,
 * index.html what it is good for, and test/test.c shows what it promises.
 *
 * What holds for all of it:
 * - The caller owns all memory. Nothing is allocated, and nothing is kept between calls
 *   but in what the caller hands over.
 * - There is no floating point, and a number is as wide on every machine, so every
 *   machine gives the same answers.
 * - Luck comes from the caller, as a `seed` that moves on or a `roll` already thrown.
 *   The same luck gives the same thoughts, so a game can be replayed.
 * - Nothing is checked. What the caller must see to is said here, with "must".
 * - Distances are in whatever the game counts in, and a frame is one round of its loop.
 *
 * Every game has these files unaltered: change them in the blip-ai repository. */
#ifndef AI_H
#define AI_H

typedef unsigned char ai_byte;  /* 0 to 255 */
typedef unsigned short ai_word; /* 0 to 65535 */
typedef signed short ai_int;    /* -32768 to 32767 */

/* ── dice ── */

/* In use: if (ai_dice(&seed, 6) == 5) it_is_a_six(); */

/* Throws a die with `n` sides (1 to 255): 0 to n - 1, each as likely. `seed` is any
 * number but 0, and moves on to the next throw. */
ai_byte ai_dice(ai_word *seed, ai_byte n);

/* ── ways: how far every cell of a field is from the goals ── */

/* In use, when the player has moved, and then for each hunter that takes a step:
 *
 *   ai_map_clear(&map);
 *   ai_map_goal(&map, player);
 *   while (!ai_map_flood(&map, 40)) wait_for_the_next_frame();
 *
 *   go(hunter, ai_map_to(&map, hunter->cell)); */

/* Ways to step. Counted from 1, so 0 can mean no step at all. */
enum { AI_STAY, AI_UP, AI_RIGHT, AI_DOWN, AI_LEFT };

/* For `walls`: nobody can leave the cell this way. A floor that is jumped up through but
 * not fallen down through has AI_SHUT(AI_DOWN) on top of it. */
#define AI_SHUT(way) (1 << (way))

#define AI_FAR  254 /* in `steps`: no way there, or not worked out yet */
#define AI_WALL 255 /* in `steps`: nobody can be here */

/* A field of cells, row by row: the cell in column x of row y is y * wide + x. The
 * caller fills in all but `next` and `end`, with three arrays of `cells` places. */
typedef struct {
  ai_word cells;        /* how many cells there are */
  ai_byte wide;         /* how many of them make a row */
  const ai_byte *walls; /* 1 where nobody can be, or else the AI_SHUTs of the cell, added up:
                           0 is open all round. The outermost cells must be walls */
  ai_byte *steps;       /* the answer: steps to the nearest goal, AI_FAR or AI_WALL */
  ai_word *queue;       /* room to work in */
  ai_word *next, *end;  /* what is still to be done in the queue; not the caller's */
} AiMap;

/* Starts a new map: no goals, and nothing worked out. Do it when a wall or a goal
 * moves. */
void ai_map_clear(AiMap *m);

/* Adds a goal. Any number of them, before the first flood, and no cell twice. */
void ai_map_goal(AiMap *m, ai_word cell);

/* Works out up to `cells` more cells, the nearest to the goals first. Returns 1 when
 * the map is done. A slow machine does a few each frame: what is there already is
 * right. */
ai_byte ai_map_flood(AiMap *m, ai_word cells);

/* The cell beside `cell`, for AI_UP to AI_LEFT. */
ai_word ai_beside(const AiMap *m, ai_word cell, ai_byte way);

/* The step that leads from `cell` to the nearest goal, on a shortest way. AI_STAY at
 * the goal, and where no way leads there. */
ai_byte ai_map_to(const AiMap *m, ai_word cell);

/* The step that leads farthest from the goals. AI_STAY in a dead end: it looks no
 * farther than one step. */
ai_byte ai_map_from(const AiMap *m, ai_word cell);

/* ── floors: a room seen from the side, for those who walk, jump and leap ── */

/* In use, for a hunter in a room with a wall round it, where a cell is a column of a
 * floor:
 *
 *   for (i = 0; i < CELLS; ++i)
 *     walls[i] = is_wall(i) ? 1 : has_floor(i) ? AI_FLOOR | AI_SHUT(AI_DOWN) : 0;
 *   ai_floors(walls, CELLS, WIDE);                      then the map as above
 *
 *   way = ai_floor_to(&map, hunter->cell);
 *   if (way == AI_UP)
 *     jump_up_to(ai_ledge(&map, hunter->cell));
 *   else if (way & AI_LEAP && no_floor_ahead(hunter))
 *     leap(way & 7);
 *   else
 *     walk(way & 7); */

/* What is in a cell, on top of its AI_SHUTs. Nothing at all is air. */
#define AI_FLOOR      32  /* a floor. Without AI_SHUT(AI_DOWN) it is a trapdoor. With
                             AI_SHUT(AI_UP) nobody jumps up from it */
#define AI_RISE_LEFT  64  /* a slope that is higher on the left, */
#define AI_RISE_RIGHT 128 /* or on the right. Give it AI_SHUT(AI_UP), but not where it
                             comes up to the floor above. Where it is level with a floor
                             it is a floor as well */

#define AI_GAP 3 /* a leap carries this many columns to the side at most */

/* Works out the ways between floors, slopes and holes: adds the AI_SHUTs to what is in
 * the cells. Once for each room. */
void ai_floors(ai_byte *walls, ai_word cells, ai_byte wide);

/* As ai_map_to, and how. Added to AI_LEFT and AI_RIGHT: */
#define AI_LEAP  8  /* over a gap, from the edge */
#define AI_CLIMB 16 /* up the slope that begins there, not past below it */
ai_byte ai_floor_to(const AiMap *m, ai_word cell);

/* Where to jump to from `cell`, when the way is up: the floor over it, or the end of one
 * at most AI_GAP columns beside that, whichever is nearer the goal. */
ai_word ai_ledge(const AiMap *m, ai_word cell);

/* ── traps: the ways out, and who shuts which ── */

/* In use, for three wolves around a hare:
 *
 *   for (way = AI_UP; way <= AI_LEFT; ++way) {
 *     cell = ai_out(&map, hare, way, 4);
 *     if (cell != hare) post[posts++] = cell;
 *   }
 *   if (posts > 3) return;                              the hare would get away
 *   for (i = 0; i < posts; ++i)
 *     for (w = 0; w < 3; ++w) off[i * 3 + w] = steps_from(wolf[w], post[i]);
 *   ai_share(off, posts, 3, who);                       wolf who[i] goes to post[i] */

/* Where somebody gets to who leaves `cell` by `way` and goes on for `steps` steps:
 * straight on where that is open, and round the corner where it is not. It is `cell`
 * itself when that is no way out: shut, or a dead end sooner than that. Only `wide` and
 * `walls` of the map are looked at. */
ai_word ai_out(const AiMap *m, ai_word cell, ai_byte way, ai_byte steps);

/* Who goes where, so that the last of them is there soon. `off` says how far each hunter
 * is from each place, place by place: hunter h is off[place * hunters + h] from it, and
 * AI_FAR is too far. who[place] becomes the hunter, or `hunters` when nobody is left who
 * can. */
void ai_share(const ai_byte *off, ai_byte places, ai_byte hunters, ai_byte *who);

/* ── aiming: the way to something, as one byte ── */

/* In use, for a gun on the ground: shoot(ai_way(you_x - x, you_y - y));
 *
 * A way is 0 to 255: 0 to the right, 64 down, 128 to the left, 192 up. Going past 255
 * comes round to 0 by itself. */

/* The way to something `dx` to the right and `dy` down (less than 0: left and up). */
ai_byte ai_way(ai_int dx, ai_int dy);

/* ── steering: clear of trouble, and still toward something ── */

/* In use, for a car that sees five ways ahead, straight on in the middle:
 *
 *   ai_byte look(ai_byte way, void *car) {
 *     Car *c = car;
 *     return how_far_is_it_free(c->x, c->y, c->way + (way - 2) * 24);
 *   }
 *
 *   car.way += (ai_steer(5, 2, 40, look, &car) - 2) * 8; */

/* How far `way` is clear. */
typedef ai_byte (*AiLook)(ai_byte way, void *game);

/* Chooses among `ways` ways, up to 100, side by side like a fan. It would like `want`
 * best, and asks `look` how far a way is clear; `game` is passed on to it. The answer is
 * the way nearest to `want` that is clear for `enough`, or the clearest when none is. It
 * looks no further to the sides than it must. */
ai_byte ai_steer(ai_byte ways, ai_byte want, ai_byte enough, AiLook look, void *game);

/* ── plans: a player for any game that can be tried out ── */

/* In use, for a player who sees ten moves ahead and has 30 tries at each:
 *
 *   long worth(const ai_byte *plan, ai_byte length, void *game) {
 *     Game copy = *(Game *)game;
 *     while (length-- && copy.alive) play(&copy, *plan++);
 *     return copy.alive ? copy.score : -1000;
 *   }
 *
 *   static AiPlan player = {MOVES, 10, 30, 1};
 *   play(&game, ai_plan(&player, worth, &game)); */

#define AI_PLAN 16 /* the most moves ahead */

/* The caller's: plays the moves of `plan` on a copy of the game, and says what came of
 * it. More is better; only which of two is more matters. `game` is as given to
 * ai_plan. */
typedef long (*AiWorth)(const ai_byte *plan, ai_byte length, void *game);

/* A player. Keep it from move to move: it goes on from its last plan. */
typedef struct {
  ai_byte moves;         /* how many kinds of move there are: 0 to moves - 1 */
  ai_byte length;        /* how many moves it looks ahead, 1 to AI_PLAN */
  ai_word tries;         /* how many other plans it tries for each move */
  ai_word seed;          /* its luck: any number but 0 */
  ai_byte plan[AI_PLAN]; /* the best plan so far. Any moves there are will do at first */
  long most, least;      /* the worth of the best and the worst plan it tried just now:
                            alike when it did not matter what to do */
} AiPlan;

/* The next move. Calls `worth` once more than there are tries. */
ai_byte ai_plan(AiPlan *p, AiWorth worth, void *game);

/* ── learning while playing, and choosing ── */

/* In use, for a fighter with three blows, who learns which of them hits you:
 *
 *   blow = ai_pick(works, 3, 40, &seed);
 *   ...
 *   ai_learn(&works[blow], it_hit ? 255 : 0);
 *
 * and for one with a style of its own, who guards low when you have kicked a lot:
 *
 *   blow = ai_draw(style, 3, random_byte());
 *   ...
 *   ai_notice(habits, 3, your_blow);
 *   if (habits[KICK] > 100) guard_low(); */

/* One of `n` things, each as often as its weight says: 60 comes twice as often as 30,
 * and 0 never. All weights together must be 255 or less. `roll`, 0 to 255, is the
 * luck. */
ai_byte ai_draw(const ai_byte *weights, ai_byte n, ai_byte roll);

/* Moves `value`, what something is thought to be worth, an eighth of the way to
 * `reward`, what it just brought. Both are 0 to 255. */
void ai_learn(ai_byte *value, ai_byte reward);

/* The one of `n` things that is worth most. But `curious` times in 255 it is any of
 * them: who never tries the others does not notice when they get better. */
ai_byte ai_pick(const ai_byte *values, ai_byte n, ai_byte curious, ai_word *seed);

/* Somebody just did thing `did` of `n`. `habits`, all 0 at first, say how often each
 * has been done lately: 248, every time; about 120, every other time; near 0, not for
 * long. */
void ai_notice(ai_byte *habits, ai_byte n, ai_byte did);

/* ── tuning: finding good numbers for a game by playing it ── */

/* In use, for a program that plays 200 games by itself and says what was best:
 *
 *   ai_tune_clear(&tune);
 *   while (tune.games < 200) {
 *     speed = speeds[tune.now[0]], many = numbers[tune.now[1]];
 *     ai_tune_learn(&tune, how_good_was(play_a_game()));
 *   }
 *   ai_tune_best(&tune); */

#define AI_DIMS 8 /* the most numbers tuned together */

/* How the games went that had a value, or a pair of values, in them. */
typedef struct {
  ai_word n;    /* how many games */
  ai_word mean; /* their mean score x 128 */
  ai_word rare; /* how little that is to go by: 1024 / the root of (n + 1/2) */
} AiSeen;

/* A search for the values that score best. Each number has a list of values it may
 * take; here a value is its place in that list. The caller fills in all but `games` and
 * `mean`.
 *
 * `seen` needs a place for each value, and for each pair of values of two numbers.
 * Three numbers with 3, 4 and 5 values need 3 + 4 + 5 and 3*4 + 3*5 + 4*5: 59 places. */
typedef struct {
  ai_byte dims;           /* how many numbers, 1 to AI_DIMS */
  ai_byte sizes[AI_DIMS]; /* how many values each may take */
  ai_byte curious;        /* what trying something new is worth, in points of the score */
  ai_word seed;           /* its luck: any number but 0 */
  ai_byte now[AI_DIMS];   /* the values for the next game; at first, where to begin */
  AiSeen *seen;           /* all it knows */
  ai_word games, mean;    /* how many were played, and their mean score x 128 */
} AiTune;

/* Forgets every game. Do this first. */
void ai_tune_clear(AiTune *t);

/* The game that was played with `now` scored `score`, 0 to 255. Then `now` is what to
 * play next: what promises most, by how it went or by how little is known of it. */
void ai_tune_learn(AiTune *t, ai_byte score);

/* Makes `now` the best there is, by all that is known, with nothing for being new. */
void ai_tune_best(AiTune *t);

#endif

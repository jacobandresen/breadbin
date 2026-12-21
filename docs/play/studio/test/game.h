/* game.h - the game under test (its src/main.c), for its test/rules.c. Its ints are the C64's 16 bits, so a score that
 * overflows there overflows here, and its main() is game_main(), which spec.c runs a frame at a time. */
#define main game_main
#define int  short
#include "main.c"
#undef int
#undef main

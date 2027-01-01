/* bb.h - the Breadbin Studio runtime: a small game library for the C64,
 * with a small API. Every Studio project links it; the Studio
 * writes it into the project's gen/ folder with the assets, so the folder
 * also builds with a native cc65 (see the project's Makefile).
 *
 *   #include "bb.h"
 *   #include "assets.h"            // SPR_..., TILE_..., ROOM_..., SONG_..., SFX_...
 *
 *   int main(void) {
 *     bb_init();                   // graphics, sprites, tiles, music IRQ
 *     bb_room(ROOM_START);
 *     bb_music(SONG_THEME);
 *     for (;;) {
 *       bb_frame();                // wait for the next frame (50 per second)
 *       if (bb_btn(BB_LEFT)) --x;
 *       bb_spr(0, SPR_PLAYER, x, y);
 *     }
 *   }
 *
 * Memory: the program has $0801-$BFFF. The runtime keeps VIC bank 3 for
 * itself: the screen at $C000 (the bitmap's colours in bitmap mode), the
 * tiles (a 256-character set) at $C800, up to 64 sprite images from $D000
 * (in the RAM under the I/O chips) and the 320x200 bitmap at $E000 (in the
 * RAM under the KERNAL ROM). A game that draws no bitmap can put 128 images
 * more there, 64 to 191 (bb_spr_load); with more than 4 KB of loaded pictures
 * the last 3.8 KB there, from image 132 on, are theirs. A game short of memory
 * has BB_SPARE, too.
 *
 * Coordinates are screen pixels: x 0..319, y 0..199, for sprites too
 * (a sprite at 0,0 has its top-left corner at the screen's). Cells are the
 * 40x25 grid of 8x8 tiles.
 */
#ifndef BB_H
#define BB_H

#include "ai.h" /* what opponents think with (blip-ai): ai_way, ai_steer, ai_plan... */

#ifndef __CC65__
#define __fastcall__
#endif

/* ── joystick ─────────────────────────────────────────────────────────── */

/* Bits of bb_joy(): either joystick port, read and merged. */
#define BB_UP    0x01
#define BB_DOWN  0x02
#define BB_LEFT  0x04
#define BB_RIGHT 0x08
#define BB_FIRE  0x10

/* The joysticks (both ports, merged), as BB_ bits. */
unsigned char bb_joy(void);
/* Player 1's joystick (C64 port 2, $DC00, or see bb_player_one()), as BB_ bits. */
unsigned char bb_joy1(void);
/* Player 2's joystick (the other port), as BB_ bits. */
unsigned char bb_joy2(void);
/* Whoever presses fire now is player 1 from here on, in whichever port the joystick is. For the title screen, when fire
 * starts the game: without it a lone player in port 1 is taken for player 2. */
void bb_player_one(void);
/* Player 2 asks to join a game that is on: holds fire while player 1's stick is at rest. (A C64's keys share the
 * joysticks' wires: with one stick pushed, a key can look like fire on the other.) */
#ifdef __CC65__
#define bb_join2() (bb_joy2_now & BB_FIRE && !bb_joy1_now)
#else
/* The same on Linux, where it is the 2 key: both hands' keys are a lone player's. */
unsigned char bb_join2(void);
#endif
/* What a title screen says about it (27 characters). */
#ifdef __CC65__
#define BB_JOIN_TEXT "PLAYER 2: HOLD FIRE TO JOIN"
#else
#define BB_JOIN_TEXT " PLAYER 2: PRESS 2 TO JOIN "
#endif
/* Held now? `b` is BB_ bits; true if any of them is held. Updated by bb_frame(). */
#define bb_btn(b) (bb_joy_now & (b))
/* Pressed since the last frame (held now, not before)? */
#define bb_btnp(b) (bb_joy_now & ~bb_joy_was & (b))
/* Player 1 held now? Updated by bb_frame(). */
#define bb_btn1(b) (bb_joy1_now & (b))
/* Player 1 pressed since the last frame? */
#define bb_btnp1(b) (bb_joy1_now & ~bb_joy1_was & (b))
/* Player 2 held now? Updated by bb_frame(). */
#define bb_btn2(b) (bb_joy2_now & (b))
/* Player 2 pressed since the last frame? */
#define bb_btnp2(b) (bb_joy2_now & ~bb_joy2_was & (b))
/* The joystick bits of this frame and of the one before (bb_frame reads them). */
extern unsigned char bb_joy_now, bb_joy_was;
/* Player 1's joystick bits of this frame and of the one before. */
extern unsigned char bb_joy1_now, bb_joy1_was;
/* Player 2's joystick bits of this frame and of the one before. */
extern unsigned char bb_joy2_now, bb_joy2_was;

/* ── the level of AI ──────────────────────────────────────────────────── */

/* How well whoever plays against you thinks: the player's choice on the title screen (bbgame.h's bb_ai_choice). */
#define BB_CHILL  0
#define BB_SHARP  1
#define BB_WICKED 2
extern unsigned char bb_ai_level;
/* What a number of the game is at that level. */
#define bb_by_ai(chill, sharp, wicked)                                         \
  (bb_ai_level == BB_SHARP ? (sharp) : bb_ai_level ? (wicked) : (chill))

/* ── the frame ────────────────────────────────────────────────────────── */

/* Set up the screen, tiles, sprites and the music interrupt. Call first. */
void bb_init(void);
/* Wait for the next frame (the bottom of the picture), then read the joysticks. */
void bb_frame(void);
/* Has another frame passed since the game's last step? A game whose frame takes
 * longer than a frame keeps its speed so, with one drawing for several steps
 * (up to four): `bb_frame(); do step(); while (bb_again()); draw();`. A press
 * counts in the first of them only. */
unsigned char bb_again(void);
/* Frames since bb_init(), counting up 50 times a second (wraps at 65535). */
extern volatile unsigned int bb_frames;
/* The tape (bb.c): the joystick frame by frame, which the Studio plays back
 * for "Keep my place" and "Replay", two bytes for each change of the stick.
 * Every game has one of 768 bytes, some minutes of play (bbtape.c); one that
 * needs the memory brings a shorter one: `BB_TAPE(256);` outside its
 * functions. */
#define BB_TAPE(size)                                                          \
  unsigned char bb_tape[size] = {0};                                           \
  const unsigned int bb_tape_size = size

/* Border, background and the two shared multicolours of the tiles. */
void bb_colors(unsigned char border, unsigned char bg, unsigned char mc1,
               unsigned char mc2);
/* Raster splits a frame can have. */
#define BB_SPLITS 20
/* Clear all VIC-II raster colour splits. */
void bb_splits_clear(void);
/* Set VIC-II raster colour split `i` (0..19) at screen row `cy` (0..24) to `bg` and `border`. */
void __fastcall__ bb_split(unsigned char i, unsigned char cy, unsigned char bg,
                           unsigned char border);
/* Set VIC-II raster colour split `i` (0..19) at screen row `cy` (0..24) to `bg`, `border`, `mc1` and `mc2`. */
void __fastcall__ bb_split_mc(unsigned char i, unsigned char cy,
                              unsigned char bg, unsigned char border,
                              unsigned char mc1, unsigned char mc2);
/* Like bb_split(), and from row `cy` on every tile is plain hires in any of the 16 colours (in a project with
 * multicolour tiles, colours 8..15 are multicolour elsewhere): for a line of text over or under the game. */
void __fastcall__ bb_split_text(unsigned char i, unsigned char cy,
                                unsigned char bg, unsigned char border);
/* Enable `n` (0..20) raster colour splits configured with bb_split()/bb_split_mc() (ordered by increasing row). */
void __fastcall__ bb_splits_on(unsigned char n);
/* From split `i` on (set it up first), move the picture `x` (0..7) pixels to the right, with the border over the
 * outer 7..9 pixels to hide the edge. Cheap: call it on every frame for roads and parallax. 8 + `x`: without the border,
 * to shake the picture (8 puts it back). */
void __fastcall__ bb_split_x(unsigned char i, unsigned char x);

/* C64 colours. */
enum {
  BB_BLACK,
  BB_WHITE,
  BB_RED,
  BB_CYAN,
  BB_PURPLE,
  BB_GREEN,
  BB_BLUE,
  BB_YELLOW,
  BB_ORANGE,
  BB_BROWN,
  BB_PINK,
  BB_DARKGREY,
  BB_GREY,
  BB_LIGHTGREEN,
  BB_LIGHTBLUE,
  BB_LIGHTGREY
};

/* ── sprites (the eight hardware sprites, slots 0..7) ─────────────────── */

/* Show slot `n` as sprite image `img` (an SPR_ constant) with its top-left at x, y. Sprites change together, below the
 * picture, once bb_frame() is called; so don't poke their registers ($D000-$D010, $D015, $D017, $D01C, $D01D, $D027 on). */
void __fastcall__ bb_spr(unsigned char n, unsigned char img, int x, int y);
/* Hide slot `n`. */
void __fastcall__ bb_spr_hide(unsigned char n);
/* Hide all eight hardware sprites at once. */
void bb_spr_all_hide(void);
/* Change slot `n`'s colour (bb_spr sets the image's own colour). */
void __fastcall__ bb_spr_color(unsigned char n, unsigned char color);
/* Put the picture at `rows` (63 bytes, 3 for each of the 21 lines) into sprite image `img` while the game runs, for
 * more pictures than the 64 images hold. `mirror` turns it to look the other way: a table of 256 bytes with each byte's
 * pixels in reverse, or 0 to leave it. `color` is the image's own colour from now on; for an image after the project's own
 * (SPR_COUNT and on) with BB_MULTI if it is a multicolour one. */
#define BB_MULTI 0x80
void __fastcall__ bb_spr_load(unsigned char img, const unsigned char *rows,
                              const unsigned char *mirror, unsigned char color);
/* The sprites "loaded while playing", packed: put the next image of a drawing into bb_picture_rows, for bb_spr_load().
 * `from` is where you are in it: at first {bb_pictures[PIC_...], 0}. `multi`: is it a multicolour one (the outline's are
 * not)? */
typedef struct {
  const unsigned char *at;
  unsigned char bits;
} BBPicture;
void __fastcall__ bb_picture(BBPicture *from, unsigned char multi);
extern unsigned char bb_picture_rows[63];
/* Draw a contour: in the rows `ink`, of an outline, every pixel beside one of the multicolour picture in bb_picture_rows
 * (used up by this). So a line all around costs a project's pictures nothing. */
void __fastcall__ bb_picture_edge(unsigned char *ink);
/* The image `from` into another, `to`, turned to look the other way by `mirror` (see bb_spr_load): in a tenth of the time
 * it takes to unpack it again. Both after SPR_COUNT; or both the project's own, alike in colour: an empty one costs less than
 * its "flip", if the mirror is there anyway. */
void __fastcall__ bb_spr_turn(unsigned char to, unsigned char from,
                              const unsigned char *mirror);
/* Set slot `n`'s hardware double-width (`dw`) and double-height (`dh`) flags. */
void __fastcall__ bb_spr_size(unsigned char n, unsigned char dw,
                              unsigned char dh);
/* Do two boxes overlap? (x, y, w, h each) - for sprite-against-sprite hits. */
unsigned char __fastcall__ bb_overlap(int ax, int ay, unsigned char aw,
                                      unsigned char ah, int bx, int by,
                                      unsigned char bw, unsigned char bh);

/* ── tiles and rooms ──────────────────────────────────────────────────── */

/* Draw room `n` (a ROOM_ constant, painted in the MAP editor) on the screen. */
void __fastcall__ bb_room(unsigned char n);
/* Room `n`'s 1000 tiles into memory at `to` (BB_SPARE has the room), row after row, 40 to each, and not on the screen:
 * for a game that reads its level from the MAP editor and draws it itself. */
#define bb_room_get(n, to) bb_unpack(to, bb_rooms[n], 1000)
/* Unpack `size` bytes to `to`: a byte is itself, but 255 is followed by a count and the byte to repeat, or by 0, a
 * distance and a count: that many bytes again from so far back (how the Studio packs the rooms, sprites and tiles). */
void __fastcall__ bb_unpack(unsigned char *to, const unsigned char *from,
                            unsigned int size);
extern const unsigned char *const bb_rooms[];
/* The lights out (0) while a room is drawn, and on again (1): the whole screen is the border's colour, and drawing is
 * quicker, as the video chip reads no text. Not in bitmap mode. */
#ifdef __CC65__
#define bb_lights(on) (*(volatile unsigned char *)0xD011 = (on) ? 0x1B : 0x0B)
#else
#define bb_lights(on) ((void)(on))
#endif
/* The tile in cell cx, cy (0..39, 0..24). */
unsigned char __fastcall__ bb_tile(unsigned char cx, unsigned char cy);
/* Put tile `t` in cell cx, cy, in its own colour. */
void __fastcall__ bb_set_tile(unsigned char cx, unsigned char cy,
                              unsigned char t);
/* Put tile `t` in cell cx, cy, in explicit `color` (0..15; +8 for multicolour). */
void __fastcall__ bb_set_tile_col(unsigned char cx, unsigned char cy,
                                  unsigned char t, unsigned char color);
/* Change only the colour of cell cx, cy without altering its tile. */
void __fastcall__ bb_tile_color_at(unsigned char cx, unsigned char cy,
                                   unsigned char color);
/* Scroll tile rows `top`..`bot` (0..24) down by one row; row `top` is left to redraw. */
void __fastcall__ bb_scroll_down(unsigned char top, unsigned char bot);
/* Charset animation: rotate tile `t`'s 8x8 pixels down by 1 pixel in-place (animates every copy on screen!). */
void __fastcall__ bb_char_scroll_down(unsigned char t);
/* The flags of tile `t` (the FLAG_ bits ticked in the TILES editor). */
#define bb_fget(t) (bb_tile_flags[(unsigned char)(t)])
/* The flags of the tile under screen pixel x, y (0 off the screen). */
unsigned char __fastcall__ bb_flags_at(int x, int y);
extern const unsigned char bb_tile_flags[256];
extern const unsigned char bb_tile_color[256];

/* ── text (the font is tiles 0..63, in screen-code order) ─────────────── */

/* Write `s` (letters, digits, punctuation) at cell cx, cy in `color`. */
void __fastcall__ bb_text(unsigned char cx, unsigned char cy, const char *s,
                          unsigned char color);
/* Write `n` with `digits` digits (leading zeros) at cell cx, cy. */
void __fastcall__ bb_num(unsigned char cx, unsigned char cy, unsigned int n,
                         unsigned char digits, unsigned char color);
/* Write a score without leading zeros, 6 cells from cx, cy (the rest blank); with `tens` it is `n` times 10. */
void __fastcall__ bb_score(unsigned char cx, unsigned char cy, unsigned int n,
                           unsigned char tens, unsigned char color);
/* Write 32-bit `n` with `digits` digits (1..10, leading zeros) at cell cx, cy — for scores over 65535. */
void __fastcall__ bb_num32(unsigned char cx, unsigned char cy, unsigned long n,
                           unsigned char digits, unsigned char color);
/* Fill the screen with tile `t` in `color`. */
void __fastcall__ bb_cls(unsigned char t, unsigned char color);

/* ── sound (the MUSIC editor's songs and sound effects) ───────────────── */

/* Start song `n` (a SONG_ constant), or let it play on if it is playing;
 * BB_STOP stops the music. */
void __fastcall__ bb_music(unsigned char n);
/* Play pattern `n` (an SFX_ constant) once, on the third voice. */
void __fastcall__ bb_sfx(unsigned char n);

/* bb_music(BB_STOP) stops the music. */
#define BB_STOP 0xff

/* The music hurries: every step of a song is `n` frames shorter, until bb_hurry(0). */
#define bb_hurry(n) (bb_hurry_by = (n))
extern unsigned char bb_hurry_by;

/* ── pixels: the bitmap mode ──────────────────────────────────────────── */

/* Switch to the 320x200 bitmap, cleared, every cell in `ink` on `paper`.
 * Sprites still show over it; tiles and bb_text don't (bb_btext does). */
void __fastcall__ bb_bitmap(unsigned char ink, unsigned char paper);
/* Back to tiles and text (the screen is cleared). */
void bb_textmode(void);

/* How pixels are drawn (bb_pen): set them, clear them, flip them (drawing
 * twice in BB_FLIP leaves the picture as it was: moving things without
 * saving what was under them), or, for bb_blit, copy over what is there. */
#define BB_DRAW  0
#define BB_ERASE 1
#define BB_FLIP  2
#define BB_COPY  3
/* The pen for the drawing calls below: BB_DRAW, BB_ERASE, BB_FLIP or BB_COPY. */
#define bb_pen(mode) (bb_pen_mode = (mode))
extern unsigned char bb_pen_mode;

/* One pixel at x, y (off the screen: nothing). */
void __fastcall__ bb_plot(int x, int y);
/* Is the pixel at x, y set? (0 off the screen) */
unsigned char __fastcall__ bb_pget(int x, int y);
/* bb_pget() and bb_ray() don't see the pixels in cells of this ink: a floor can have a pattern on it that isn't a wall. */
#define bb_unseen(ink) (bb_unseen_ink = (unsigned char)((ink) << 4))
/* The ink bb_unseen() has set, times 16 (0xff: none). */
extern unsigned char bb_unseen_ink;
/* How many pixels are free from x, y on the way `a` (256ths of a turn: 0 right, 64 down) before a set
 * pixel or the screen's edge: looks in steps of 2, and no further than `max` (which means free). */
unsigned char __fastcall__ bb_ray(int x, int y, unsigned char a,
                                  unsigned char max);
/* A line from x0, y0 to x1, y1. */
void __fastcall__ bb_line(int x0, int y0, int x1, int y1);
/* A rectangle's outline, w x h pixels from x, y. */
void __fastcall__ bb_rect(int x, int y, int w, int h);
/* A filled rectangle, w x h pixels from x, y: a byte at a time, quick. */
void __fastcall__ bb_fill(int x, int y, int w, int h);
/* A circle's outline around cx, cy. */
void __fastcall__ bb_circle(int cx, int cy, unsigned char r);
/* A filled circle (a disc) around cx, cy. */
void __fastcall__ bb_disc(int cx, int cy, unsigned char r);
/* The colours of the cells cx, cy (w x h cells): `ink` for set pixels, `paper` for the rest. */
void __fastcall__ bb_ink(unsigned char cx, unsigned char cy, unsigned char w,
                         unsigned char h, unsigned char ink,
                         unsigned char paper);
/* Text in the bitmap, with the font tiles, at cell cx, cy (in the cells' colours). */
void __fastcall__ bb_btext(unsigned char cx, unsigned char cy, const char *s);
/* Write 32-bit `n` with `digits` digits (1..10, leading zeros) in the bitmap at cell cx, cy. */
void __fastcall__ bb_bnum(unsigned char cx, unsigned char cy, unsigned long n,
                          unsigned char digits);
/* Write 32-bit `n` in the bitmap without leading zeros, `digits` cells (the rest blank). */
void __fastcall__ bb_bscore(unsigned char cx, unsigned char cy, unsigned long n,
                            unsigned char digits);

/* Blit: copy a picture `src` onto the bitmap at x, y with the pen, fast (a
 * byte, 8 pixels, at a time). It is `wb` bytes (8 x wb pixels) wide and h
 * rows tall, row after row; x is rounded down to a multiple of 8. wb is at
 * most 31, the C64's reach with one index. A tile
 * from the TILES mode is a picture of 1 x 8: bb_tile_picture(t). */
void __fastcall__ bb_blit(int x, int y, const unsigned char *src,
                          unsigned char wb, unsigned char h);
/* The opposite: copy the bitmap at x, y into `dst` (wb x h bytes, as for
 * bb_blit), to put back later what something drawn over it hid. */
void __fastcall__ bb_grab(int x, int y, unsigned char *dst, unsigned char wb,
                          unsigned char h);
/* Put `n` of the tile pictures the program keeps besides the 256 (TILES, "+ 16 more") into tile `t` and those after it,
 * from `more` (a MORE_ constant) on; bb_more_color[more] is its colour, for bb_set_tile_col(). */
#define bb_tile_load(t, more, n)                                               \
  memcpy((unsigned char *)bb_tile_picture(t), bb_more_tiles[more], (n) * 8)
/* The 8 bytes of tile `t`'s picture, for bb_blit. */
#ifdef __CC65__
#define bb_tile_picture(t)                                                     \
  ((const unsigned char *)(0xc800 + (unsigned int)(unsigned char)(t) * 8))
#endif

/* ── memory ───────────────────────────────────────────────────────────── */

#ifdef __CC65__
/* Screen RAM (40x25 tile codes) and Colour RAM (40x25 colour bytes). */
#define BB_SCREEN ((unsigned char *)0xc000)
#define BB_COLOR  ((unsigned char *)0xd800)
/* 1024 bytes more for the program, not cleared: the C64's own text screen,
 * which the runtime has no use for. */
#define BB_SPARE ((unsigned char *)0x0400)
/* Variables between these two are in there, the first of them at BB_SPARE. */
#define BB_SPARE_BEGIN _Pragma("bss_name(push, \"SPARE\")")
#define BB_SPARE_END   _Pragma("bss_name(pop)")
/* And these in the zero page, where code that uses them is shorter and faster:
 * 116 bytes, for the few single ones (not arrays) a game uses most, outside
 * its functions. bb_init() sets both kinds to 0. */
#define BB_FAST_BEGIN _Pragma("bss_name(push, \"FAST\", \"zp\")")
#define BB_FAST_END   _Pragma("bss_name(pop)")
/* And 1024 more, between the screen and the tiles. */
#define BB_SPARE_2 ((unsigned char *)0xc400)
/* The byte at `addr` in the C64's memory or its chips (bb_peek(0xd012): the raster line). */
#define bb_peek(addr) (*(volatile unsigned char *)(addr))
/* Write `v` to `addr` (bb_poke(0xd020, BB_RED): a red border). */
#define bb_poke(addr, v) (*(volatile unsigned char *)(addr) = (v))
/* The 16-bit word at `addr` (low byte first). */
#define bb_peekw(addr) (*(volatile unsigned int *)(addr))
/* Write the 16-bit word `v` to `addr`. */
#define bb_pokew(addr, v) (*(volatile unsigned int *)(addr) = (v))
#else
#include "bb_host.h"
#endif

/* ── math and random ──────────────────────────────────────────────────── */

/* A random number 0..255. */
unsigned char bb_rnd(void);
/* A 16-bit random number 0..65535. */
unsigned int bb_rnd16(void);
/* A random integer in `lo`..`hi` inclusive (returns `lo` if `hi <= lo`). */
unsigned int __fastcall__ bb_rnd_range(unsigned int lo, unsigned int hi);
/* Seed the random numbers (bb_init seeds from the raster beam). */
void __fastcall__ bb_seed(unsigned int s);
/* Sine of angle `a` (0..255 = full circle), returned in -127..127. */
signed char __fastcall__ bb_sin(unsigned char a);
/* Cosine of angle `a` (0..255 = full circle), returned in -127..127. */
signed char __fastcall__ bb_cos(unsigned char a);
/* `r` (0..255) times the sine of angle `a`: with bb_cosr, the point at distance r. */
int __fastcall__ bb_sinr(unsigned char a, unsigned char r);
/* `r` (0..255) times the cosine of angle `a`. */
#define bb_cosr(a, r) bb_sinr((unsigned char)((a) + 64), r)
/* Angle of vector (`dx`, `dy`) in 256ths of a turn: 0 right, 64 down, 128 left, 192 up. */
#define bb_atan2(dy, dx) ai_way(dx, dy)
/* Absolute value of signed integer `x`. */
int __fastcall__ bb_abs(int x);
/* Clamp signed integer `v` to the inclusive range `lo`..`hi`. */
int __fastcall__ bb_clamp(int v, int lo, int hi);
/* Floor of the integer square root of 32-bit `n` (no multiplies or divides). */
unsigned int __fastcall__ bb_isqrt(unsigned long n);

#endif

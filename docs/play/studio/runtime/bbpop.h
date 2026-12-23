/* bbpop.h - points that rise from where they were won, as in "+50" and "100X3", in a sprite of their own. A game that
 * wants them includes this in its main.c, with a sprite image kept free for it; the others don't carry it. */
#ifndef BBPOP_H
#define BBPOP_H

#include <string.h>
#include "bb.h"

#define BB_POP_TIME 40 /* frames it is up */

/* 0 to 9, X and +: 3 x 7 pixels, each row in both halves of its byte */
static const unsigned char bb_pop_font[12][7] = {
  {0xee, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xee},
  {0x44, 0xcc, 0x44, 0x44, 0x44, 0x44, 0xee},
  {0xee, 0x22, 0x22, 0xee, 0x88, 0x88, 0xee},
  {0xee, 0x22, 0x22, 0xee, 0x22, 0x22, 0xee},
  {0xaa, 0xaa, 0xaa, 0xee, 0x22, 0x22, 0x22},
  {0xee, 0x88, 0x88, 0xee, 0x22, 0x22, 0xee},
  {0xee, 0x88, 0x88, 0xee, 0xaa, 0xaa, 0xee},
  {0xee, 0x22, 0x22, 0x44, 0x44, 0x44, 0x44},
  {0xee, 0xaa, 0xaa, 0xee, 0xaa, 0xaa, 0xee},
  {0xee, 0xaa, 0xaa, 0xee, 0x22, 0x22, 0xee},
  {0x00, 0xaa, 0xaa, 0x44, 0xaa, 0xaa, 0x00},
  {0x00, 0x00, 0x44, 0xee, 0x44, 0x00, 0x00}};

static unsigned char bb_pop_on, bb_pop_since; /* up, and from which frame */
static int bb_pop_x, bb_pop_y;

/* Show `n` points, won `times` over (1: "+n"), rising from the middle x, y; `img` is the image kept free. Up to six
 * characters. Points that are still up make way. */
static void bb_pop(unsigned char img, int x, int y, unsigned int n,
                   unsigned char times, unsigned char color) {
  static unsigned char rows[63], text[8];
  unsigned char at = 8, half, i, k, mask;
  const unsigned char *glyph;
  if (times > 1) {
    do text[--at] = times % 10;
    while (times /= 10);
    text[--at] = 10;
    times = 0;
  }
  do text[--at] = n % 10;
  while (n /= 10);
  if (times && at > 2) text[--at] = 11;
  if (at < 2) at = 2;
  memset(rows, 0, 21);
  half = (at - 2) >> 1; /* where it starts, in half bytes: about the middle */
  for (; at < 8; ++at, ++half) {
    glyph = bb_pop_font[text[at]];
    mask = half & 1 ? 0x0f : 0xf0;
    k = half >> 1;
    for (i = 0; i < 7; ++i, k += 3) rows[k] |= glyph[i] & mask;
  }
  bb_spr_load(img, rows, 0, color);
  bb_pop_x = bb_clamp(x - 12, 0, 296); /* all of it on the screen */
  bb_pop_y = y - 16;
  bb_pop_on = 1;
  bb_pop_since = (unsigned char)bb_frames;
}

/* Every picture: the points in slot `slot`, up quickly and then slower, and gone after a blink. Returns 0 when there are
 * none, and leaves the slot alone then: hide it, or use it for something else. */
static unsigned char bb_pop_show(unsigned char slot, unsigned char img) {
  unsigned char left = BB_POP_TIME - ((unsigned char)bb_frames - bb_pop_since);
  if (left > BB_POP_TIME) bb_pop_on = 0;
  if (!bb_pop_on) return 0;
  if (left < 12 && left & 2)
    bb_spr_hide(slot);
  else
    bb_spr(slot, img, bb_pop_x, bb_pop_y + (left * left >> 7));
  return 1;
}

#endif

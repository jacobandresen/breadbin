/* bbmath.c - what calculates in 32 bits (see bb.h): the square root, the angle
 * of a vector and long numbers. Linked only into a game that calls them. */

#include "bb.h"
#include "bbdigits.h"

unsigned int __fastcall__ bb_isqrt(unsigned long n) {
  unsigned long bit = 0x40000000UL;
  unsigned long res = 0;
  while (bit > n) bit >>= 2;
  while (bit) {
    if (n >= res + bit) {
      n -= res + bit;
      res = (res >> 1) + bit;
    } else {
      res >>= 1;
    }
    bit >>= 2;
  }
  return (unsigned int)res;
}

static const unsigned char atan_lut[33] = {
  0,  1,  3,  4,  5,  6,  8,  9,  10, 11, 12, 14, 15, 16, 17, 18, 19,
  20, 21, 22, 23, 24, 25, 26, 27, 28, 28, 29, 30, 30, 31, 32, 32};

unsigned char __fastcall__ bb_atan2(int dy, int dx) {
  unsigned int big = dx < 0 ? -dx : dx, small = dy < 0 ? -dy : dy, t;
  unsigned char a, steep = small > big; /* past 45 degrees: from 64 back */
  if (steep) {
    t = big;
    big = small;
    small = t;
  }
  if (!big) return 0;
  a = atan_lut[(unsigned int)(((unsigned long)small * 32 + (big >> 1)) / big)];
  if (steep) a = 64 - a;
  if (dx < 0) a = (unsigned char)(128 - a);
  if (dy < 0) a = (unsigned char)(0 - a);
  return a;
}

void __fastcall__ bb_num32(unsigned char cx, unsigned char cy, unsigned long n,
                           unsigned char digits, unsigned char color) {
  bb_text(cx, cy, bb_digits(n, digits, 1), color);
}

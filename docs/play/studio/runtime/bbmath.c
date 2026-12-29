/* bbmath.c - what calculates in 32 bits (see bb.h): the square root and long
 * numbers. Linked only into a game that calls them. */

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

void __fastcall__ bb_num32(unsigned char cx, unsigned char cy, unsigned long n,
                           unsigned char digits, unsigned char color) {
  bb_text(cx, cy, bb_digits(n, digits, 1), color);
}

/* bbmath.c - what calculates in 32 bits (see bb.h): the square root, the angle
 * of a vector and long numbers. Linked only into a game that calls them. */

#include "bb.h"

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
  unsigned int ax, ay, idx;
  unsigned char a;
  ax = dx < 0 ? (unsigned int)(-dx) : (unsigned int)dx;
  ay = dy < 0 ? (unsigned int)(-dy) : (unsigned int)dy;
  if (ax == 0 && ay == 0) return 0;
  if (ax >= ay) {
    idx = (unsigned int)(((unsigned long)ay * 32 + (ax >> 1)) / ax);
    if (idx > 32) idx = 32;
    a = atan_lut[idx];
  } else {
    idx = (unsigned int)(((unsigned long)ax * 32 + (ay >> 1)) / ay);
    if (idx > 32) idx = 32;
    a = (unsigned char)(64 - atan_lut[idx]);
  }
  if (dx < 0) a = (unsigned char)(128 - a);
  if (dy < 0) a = (unsigned char)(0 - a);
  return a;
}

void __fastcall__ bb_num32(unsigned char cx, unsigned char cy, unsigned long n,
                           unsigned char digits, unsigned char color) {
  char buf[11];
  unsigned char i = digits > 10 ? 10 : digits;
  buf[i] = 0;
  while (i) {
    buf[--i] = '0' + (unsigned char)(n % 10UL);
    n /= 10UL;
  }
  bb_text(cx, cy, buf, color);
}

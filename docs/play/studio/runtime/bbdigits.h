/* bbdigits.h - 32-bit numbers as text, for bb_num32 (bbmath.c), bb_bnum and bb_bscore (bbpixel.c). */
#ifndef BBDIGITS_H
#define BBDIGITS_H

/* `n` in `digits` (1..10) characters at the returned text: with leading zeros, or from its first digit on with the rest
 * blank. */
static const char *bb_digits(unsigned long n, unsigned char digits,
                             unsigned char zeros) {
  static char buf[11];
  unsigned char i = digits > 10 ? 10 : digits, k = i, j = 0;
  buf[k] = 0;
  do {
    buf[--i] = '0' + (unsigned char)(n % 10UL);
    n /= 10UL;
  } while (i && (n || zeros));
  if (i) {
    while (i < k) buf[j++] = buf[i++];
    while (j < k) buf[j++] = ' ';
  }
  return buf;
}

#endif

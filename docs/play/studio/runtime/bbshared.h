/* bbshared.h - the runtime's code that touches no chip: the same on the C64 (bb.c) and on Linux (bb_linux.c), which each
 * include it once. */

void __fastcall__ bb_num(unsigned char cx, unsigned char cy, unsigned int n,
                         unsigned char digits, unsigned char color) {
  char buf[6];
  unsigned char i = digits > 5 ? 5 : digits;
  buf[i] = 0;
  while (i) {
    buf[--i] = '0' + (unsigned char)(n % 10);
    n /= 10;
  }
  bb_text(cx, cy, buf, color);
}

void __fastcall__ bb_score(unsigned char cx, unsigned char cy, unsigned int n,
                           unsigned char tens, unsigned char color) {
  char buf[7];
  unsigned char i = 5, k = 0;
  char digit[5];
  do {
    digit[--i] = '0' + (unsigned char)(n % 10);
    n /= 10;
  } while (n);
  while (i < 5) buf[k++] = digit[i++];
  if (tens && !(k == 1 && buf[0] == '0')) buf[k++] = '0';
  while (k < 6) buf[k++] = ' ';
  buf[6] = 0;
  bb_text(cx, cy, buf, color);
}

/* ── random numbers: a 16-bit xorshift ─────────────────────────────────── */

static unsigned short rnd = 0x2a5f; /* 16 bits, on Linux too */

void __fastcall__ bb_seed(unsigned int s) {
  rnd = s ? s : 0x2a5f;
}

unsigned char bb_rnd(void) {
  rnd ^= rnd << 7;
  rnd ^= rnd >> 9;
  rnd ^= rnd << 8;
  return (unsigned char)rnd;
}

unsigned int bb_rnd16(void) {
  unsigned int hi = (unsigned int)bb_rnd();
  return (hi << 8) | bb_rnd();
}

unsigned int __fastcall__ bb_rnd_range(unsigned int lo, unsigned int hi) {
  unsigned int span;
  if (hi <= lo) return lo;
  span = hi - lo + 1;
  return lo + (bb_rnd16() % span);
}

/* ── math helpers ──────────────────────────────────────────────────────── */

int __fastcall__ bb_abs(int x) {
  return x < 0 ? -x : x;
}

int __fastcall__ bb_clamp(int v, int lo, int hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

/* ── the joysticks ─────────────────────────────────────────────────────── */

unsigned char bb_joy_now, bb_joy_was;
unsigned char bb_ai_level = BB_SHARP;
unsigned char bb_joy1_now, bb_joy1_was;
unsigned char bb_joy2_now, bb_joy2_was;
/* 1: player 1 has the other stick (port 1; W A S D) */
static unsigned char swapped;

/* What was held becomes what was held before. */
static void sticks_age(void) {
  bb_joy1_was = bb_joy1_now;
  bb_joy2_was = bb_joy2_now;
  bb_joy_was = bb_joy_now;
}

void bb_player_one(void) {
  if (bb_joy1_now & BB_FIRE || !(bb_joy2_now & BB_FIRE)) return;
  swapped ^= 1;
  bb_joy1_now = bb_joy2_now;
  bb_joy2_now = 0;
}

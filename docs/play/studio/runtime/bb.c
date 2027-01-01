/* bb.c - the Breadbin Studio runtime (see bb.h). The assets it shows come
 * from gen/assets.c, which the Studio writes from the SPRITES, TILES and MAP
 * editors. The calls a game makes many times a frame (sprites, tiles,
 * overlaps) are in assembly, in bbfast.s; the music player and the frame
 * interrupt are in bbsound.s and bbirq.s. */

#include <string.h>
#include "bb.h"

#define CHARSET ((unsigned char *)0xc800)
#define SPRITES ((unsigned char *)0xd000)
#define VIC     ((volatile unsigned char *)0xd000)

/* From gen/assets.c. */
extern const unsigned char bb_sprite_packed[];
extern const unsigned char bb_sprite_count;
extern const unsigned char bb_sprite_mc[2];
extern const unsigned char bb_charset_packed[];
extern const unsigned char bb_screen_colors[4];
extern const unsigned char bb_multicolor_tiles;
extern const unsigned char bb_room_count;

/* From bbirq.s. */
void bb_irq_on(void);
extern unsigned char bb_split_line[BB_SPLITS], bb_split_bg[BB_SPLITS],
  bb_split_bd[BB_SPLITS];
extern unsigned char bb_split_mc1[BB_SPLITS], bb_split_mc2[BB_SPLITS],
  bb_split_mode[BB_SPLITS];

/* $D016: multicolour characters when any tile uses them, 40 columns. */
#define TILE_MODE (bb_multicolor_tiles ? 0x18 : 0x08)

#include "bbshared.h"

/* ── the tape: the joystick, frame by frame, for the Studio ────────────────
 * Every bb_frame()'s joystick bits are kept here, run-length coded (pairs of
 * bits and a count of frames, 1-255), with the random seed bb_init used:
 * everything that makes one play differ from another. The Studio reads it to
 * play a run again: it writes it into the next build's program (these are
 * initialised, so they are in the PRG, not cleared at start) with
 * bb_tape_mode 2, and the game then takes its joystick and its seed from the
 * tape until the tape ends, and records on from there (mode 1 again). With
 * the emulator at warp speed that brings the new build to the same place in
 * the game: edit and continue. Mode 0: neither (the tape full). */
unsigned char bb_tape_mode = 1;
unsigned int bb_tape_len = 0;   /* bytes used */
unsigned int bb_tape_pos = 0;   /* replaying: the next pair */
unsigned char bb_tape_left = 0; /* replaying: frames left of that pair */
unsigned int bb_tape_seed = 0;
unsigned int bb_tape_frames = 0; /* bb_frame()s since bb_init */
extern unsigned char bb_tape[];
extern const unsigned int bb_tape_size;

static unsigned char tape_rec(unsigned char live) {
  if (bb_tape_len >= 2 && bb_tape[bb_tape_len - 2] == live &&
      bb_tape[bb_tape_len - 1] < 255)
    ++bb_tape[bb_tape_len - 1];
  else if (bb_tape_len < bb_tape_size) {
    bb_tape[bb_tape_len] = live;
    bb_tape[bb_tape_len + 1] = 1;
    bb_tape_len += 2;
  } else
    bb_tape_mode = 0; /* full: no more recording */
  return live;
}

static unsigned char tape(unsigned char live) {
  ++bb_tape_frames;
  if (bb_tape_mode == 2) {
    if (bb_tape_left == 0) {
      if (bb_tape_pos >= bb_tape_len) {
        bb_tape_mode = 1; /* the end of the tape: recording on from here */
        return tape_rec(live);
      }
      bb_tape_left = bb_tape[bb_tape_pos + 1];
      bb_tape_pos += 2;
    }
    --bb_tape_left;
    return bb_tape[bb_tape_pos - 2];
  }
  return bb_tape_mode == 1 ? tape_rec(live) : live;
}

/* The screen address of each row: cy * 40, without a multiply. */
const unsigned int bb_row[25] = {
  0,   40,  80,  120, 160, 200, 240, 280, 320, 360, 400, 440, 480,
  520, 560, 600, 640, 680, 720, 760, 800, 840, 880, 920, 960,
};
/* C64 Trick: compression (classic C64 RAM/disk packing, C64-Wiki).
 * Unpacks the charset, the sprites and the 40x25 rooms: runs, and copies of what came before; in bbfast.s. */
void bb_room_colors(void);

void bb_colors(unsigned char border, unsigned char bg, unsigned char mc1,
               unsigned char mc2) {
  VIC[0x20] = border;
  VIC[0x21] = bg;
  VIC[0x22] = mc1;
  VIC[0x23] = mc2;
}

void bb_splits_clear(void) {
  bb_splits_on(0);
  VIC[0x16] = TILE_MODE;
}

/* (The interrupt may come between any two of these lines: no value is written that is not meant.) */
void __fastcall__ bb_split_mc(unsigned char i, unsigned char cy,
                              unsigned char bg, unsigned char border,
                              unsigned char mc1, unsigned char mc2) {
  if (i >= BB_SPLITS || cy >= 25) return;
  /* (the first in good time, behind the border: an interrupt held back for a line showed in one frame of fifty) */
  bb_split_line[i] = cy ? (unsigned char)(50 + cy * 8) : 46;
  bb_split_bg[i] = bg;
  bb_split_bd[i] = border;
  bb_split_mc2[i] = mc2;
  bb_split_mc1[i] = mc1;
  bb_split_mode[i] = mc2 == 0xff ? 0x08 : TILE_MODE;
}

/* (0xff for the first multicolour leaves both alone; for the second, it is a split for text) */
void __fastcall__ bb_split(unsigned char i, unsigned char cy, unsigned char bg,
                           unsigned char border) {
  bb_split_mc(i, cy, bg, border, 0xff, 0);
}

void __fastcall__ bb_split_text(unsigned char i, unsigned char cy,
                                unsigned char bg, unsigned char border) {
  bb_split_mc(i, cy, bg, border, 0xff, 0xff);
}

void __fastcall__ bb_split_x(unsigned char i, unsigned char x) {
  bb_split_mode[i] = (bb_split_mode[i] & 0x10) | x; /* and 38 columns */
}

void bb_init(void) {
  /* Bank out BASIC ROM ($A000-$BFFF -> RAM, keeping I/O and KERNAL: $01 = $36)
   * so programs and cc65's stack can use the full $0801-$BFFF range. */
  bb_poke(1, (bb_peek(1) & 0xf8) | 0x06);
  memset((void *)0x1c, 0, 0x74);   /* BB_FAST_BEGIN's */
  memset((void *)0x334, 0, 0x4cc); /* CASSETTE (bb.cfg) and BB_SPARE */
  /* VIC bank 3 ($C000-$FFFF): CIA2 port A bits 0-1 = %00 */
  bb_poke(0xdd02, bb_peek(0xdd02) | 3);
  bb_poke(0xdd00, bb_peek(0xdd00) & 0xfc);
  /* screen at $C000 (+$0000), character set at $C800 (+$0800) */
  VIC[0x18] = 0x02;
  /* the KERNAL's screen editor writes to $C000 too, should anything print */
  bb_poke(0x0288, 0xc0);

  bb_unpack(CHARSET, bb_charset_packed, 2048);
  /* The sprite images go to $D000, in the RAM under the I/O chips (the VIC
   * reads that RAM; the bitmap has $E000). The CPU only reaches it with the
   * I/O switched out ($01 = $34): interrupts off meanwhile, as the KERNAL is
   * out then too. */
  {
    unsigned char port = bb_peek(1);
    __asm__("sei");
    bb_poke(1, (port & 0xf8) | 0x04);
    bb_unpack(SPRITES, bb_sprite_packed, (unsigned int)bb_sprite_count * 64);
    bb_poke(1, port);
    __asm__("cli");
  }

  VIC[0x15] = 0; /* all sprites off */
  VIC[0x17] = 0; /* no double height */
  VIC[0x1d] = 0; /* no double width */
  VIC[0x1b] = 0; /* sprites in front of the tiles */
  VIC[0x25] = bb_sprite_mc[0];
  VIC[0x26] = bb_sprite_mc[1];
  VIC[0x16] = TILE_MODE;
  bb_colors(bb_screen_colors[0], bb_screen_colors[1], bb_screen_colors[2],
            bb_screen_colors[3]);
  bb_cls(32, BB_WHITE);
  /* the seed: the tape's when it is being played, else the raster's (and kept on the tape) */
  if (bb_tape_mode == 2)
    bb_seed(bb_tape_seed);
  else {
    bb_tape_seed = VIC[0x12] | ((unsigned int)bb_peek(0xdc04) << 8);
    bb_seed(bb_tape_seed);
  }
  bb_tape_frames = 0;
  /* A fixed start: the frame interrupt begins on the raster's line 0 with the
   * frame count at 0, however long the C64 took to get here (the Studio's
   * RUN arrives at a different moment each time). A run played again from
   * the tape then meets its frames as the first one did. */
  while (VIC[0x12] != 0 || (VIC[0x11] & 0x80)) {
  }
  bb_irq_on();
  /* The keyboard's lines high, so that no key reads as a joystick. Only now: the KERNAL's interrupt, until here, scans
   * the keyboard and leaves the row of SPACE selected, where SPACE is fire in port 1 (a lone player's let player 2 in). */
  bb_poke(0xdc00, 0xff);
  bb_frames = 0;
  bb_joy_now = bb_joy_was = 0;
  bb_joy1_now = bb_joy1_was = 0;
  bb_joy2_now = bb_joy2_was = 0;
}

unsigned char bb_joy1(void) {
  /* port 2 ($DC00), active low: bits 0-4 up, down, left, right, fire */
  return ~bb_peek(0xdc00 + swapped) & 0x1f;
}

unsigned char bb_joy2(void) {
  /* port 1 ($DC01), active low: bits 0-4 up, down, left, right, fire */
  return ~bb_peek(0xdc01 - swapped) & 0x1f;
}

unsigned char bb_joy(void) {
  /* both ports, active low: bits 0-4 up, down, left, right, fire */
  return ~(bb_peek(0xdc00) & bb_peek(0xdc01)) & 0x1f;
}

/* The Studio's frame meter: the raster line the game called bb_frame() at
 * (its frame's work done; the frame began at line 250, with the interrupt),
 * and how many frames it lost: passed while it worked, and not made up for by
 * bb_again(). */
extern unsigned int bb_busy_line;
extern unsigned char bb_busy_late;
void bb_spr_done(void);
static unsigned char last_frame, owed; /* frames since, not stepped yet */

void bb_frame(void) {
  unsigned char f = (unsigned char)bb_frames;
  bb_busy_line = VIC[0x12] | ((unsigned int)(VIC[0x11] & 0x80) << 1);
  bb_spr_done(); /* the sprites, below the picture (bbirq.s) */
  while (f == last_frame)
    f = (unsigned char)bb_frames; /* (late: straight on) */
  bb_busy_late += owed;
  owed = f - last_frame - 1;
  if (owed > 3) {
    bb_busy_late += owed - 3;
    owed = 3;
  }
  last_frame = f;
  sticks_age();
  {
    unsigned char j1 = bb_joy1();
    unsigned char j2 = bb_joy2();
    bb_joy_now = tape(j1 | j2);
    bb_joy1_now = bb_tape_mode == 2 ? bb_joy_now : j1;
    bb_joy2_now = bb_tape_mode == 2 ? 0 : j2;
  }
}

unsigned char bb_again(void) {
  if (!owed) return 0;
  --owed;
  sticks_age();
  return 1;
}

/* ── rooms ───────────────────────────────────────────────────────────────── */

/* A room is run-length coded, row by row (40x25 cells): a byte is a tile,
 * except $FF, which is followed by a count and the tile to repeat. */
void __fastcall__ bb_room(unsigned char n) {
  if (n >= bb_room_count) return;
  bb_unpack(BB_SCREEN, bb_rooms[n], 1000);
  bb_room_colors();
}

/* ── text ──────────────────────────────────────────────────────────────── */

/* A string's character to the screen code of its font tile. cc65 stores
 * string literals in PETSCII: "a" is $41 and "A" is $C1, both the letter A,
 * screen code 1. @A-Z[\]^_ are screen codes 0..31, space to ? are 32..63. */
unsigned char __fastcall__ bb_code(unsigned char ch) {
  if (ch == 0xa4) return 31;        /* "_": cc65 writes it as PETSCII $A4 */
  if (ch >= 0xc0) return ch - 0xc0; /* PETSCII capitals ("A" in C) */
  if (ch >= 0x60) return ch & 0x1f; /* the graphics range: as letters */
  if (ch >= 0x40) return ch - 0x40; /* PETSCII letters ("a" in C), @ [ ] */
  return ch;                        /* space, digits, punctuation */
}

void __fastcall__ bb_text(unsigned char cx, unsigned char cy, const char *s,
                          unsigned char color) {
  unsigned int o = bb_row[cy] + cx;
  while (*s && cx < 40) {
    BB_SCREEN[o] = bb_code(*s++);
    BB_COLOR[o] = color;
    ++o;
    ++cx;
  }
}

void __fastcall__ bb_cls(unsigned char t, unsigned char color) {
  unsigned char *s = BB_SCREEN;
  unsigned char *c = BB_COLOR;
  unsigned int n = 1000;
  while (n--) {
    *s++ = t;
    *c++ = color;
  }
}

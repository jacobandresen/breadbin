/* bb_linux.c - native Linux SDL2 implementation of the breadbin C64 runtime
 * (bb.h). Compiles and runs every C64 game natively on Linux with zero C64
 * emulator: exact 16-colour C64 palette, 40x25 hires/multicolour tiles,
 * 320x200 bitmap + blits, 8 hardware sprites (with double-width/height),
 * 50 fps PAL pacing, local 2-player keyboard controls, and chiptune SFX. */

#include "bb.h"
#include <SDL2/SDL.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* From gen/assets.c */
extern const unsigned char bb_sprite_rle[];
static unsigned char sprite_ram[64 * 64];
extern const unsigned char bb_sprite_count;
extern const unsigned char bb_sprite_color[];
extern const unsigned char bb_sprite_multi[];
extern const unsigned char bb_sprite_mc[2];
extern const unsigned char bb_charset_rle[];
static unsigned char charset_ram[2048];
extern const unsigned char bb_tile_color[256];
extern const unsigned char bb_tile_flags[256];
extern const unsigned char bb_screen_colors[4];
extern const unsigned char bb_multicolor_tiles;
extern const unsigned char *const bb_rooms[];
extern const unsigned char bb_room_count;

/* Exact C64 16-colour Colodore palette (0xAARRGGBB) */
static const uint32_t PAL[16] = {
  0xff000000u, 0xffffffffu, 0xff813338u, 0xff75cec8u, 0xff8e3c97u, 0xff56ac4du,
  0xff2e2c9bu, 0xffedf171u, 0xff8e5029u, 0xff553800u, 0xffc46c71u, 0xff4a4a4au,
  0xff7b7b7bu, 0xffa9ff9fu, 0xff706debu, 0xffb2b2b2u,
};

#define FB_W 384
#define FB_H 272
#define BX   32
#define BY   36

unsigned char bb_joy_now, bb_joy_was;
unsigned char bb_joy1_now, bb_joy1_was;
unsigned char bb_joy2_now, bb_joy2_was;
volatile unsigned int bb_frames;
unsigned char bb_pen_mode;
unsigned char bb_unseen_ink = 0xff;

unsigned char bb_spare[1024], bb_spare_2[1024];
unsigned char bb_screen_buf
  [1000]; /* the tiles; in bitmap mode each cell's colours (high nibble ink, low paper), as on the C64 */
unsigned char bb_color_buf[1000];

static unsigned char bmp_mode;
static unsigned char bmp[8000];
static unsigned char col_border, col_bg, col_mc1, col_mc2, spr_mc[2];
static unsigned char split_row[BB_SPLITS], split_bg[BB_SPLITS],
  split_bd[BB_SPLITS], split_mc1[BB_SPLITS], split_mc2[BB_SPLITS],
  split_hires[BB_SPLITS], split_x[BB_SPLITS], split_n;
#define FULL_WIDTH 8 /* a split_x: 40 columns, not moved */

typedef struct {
  unsigned char on, img, color, dw, dh;
  int x, y;
} Spr;
static Spr sprs[8];

/* the game's name and its card, 64 rows of 64 colours (gen/linux.c) */
extern const char bb_game[], *const bb_card[64];

static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *tex;
static uint32_t fb[FB_W * FB_H];
#ifndef BB_TEST
static uint32_t next_tick;
static int headless_limit = -1;
static int headless_count = 0;
#endif

/* ── 3-voice SID-style music & SFX synthesizer (mirrors bbsound.s) ────── */
typedef struct {
  uint8_t wave, a, d, s, r, pw, vib, arp1, arp2, drum;
  int8_t slide;
} BbIns;
typedef struct {
  uint8_t note, ins, fx, param;
} BbStep;
typedef struct {
  uint8_t speed, len;
  const BbStep *steps;
} BbPat;
typedef struct {
  int8_t loop;
  uint8_t len;
  const uint8_t (*rows)[3];
} BbSong;

extern const uint8_t bb_m_ins_n, bb_m_pat_n, bb_m_song_n;
extern const BbIns bb_m_ins[];
extern const BbPat bb_m_pats[];
extern const BbSong bb_m_songs[];

typedef struct {
  double phase, freq, base_freq, env;
  int env_st; /* 0=off, 1=atk, 2=dec, 3=sus, 4=rel */
  uint8_t ins_id, note, age, cut, fx, param;
  uint8_t pat, step, tick;
  uint32_t lfsr;
} SidVoice;

static SDL_AudioDeviceID audio_dev;
static SidVoice voices[3];
static int cur_song = -1, song_row = 0;
static int sfx_active = 0;
static int samples_to_tick = 0;
static double note_hz[96];

static void init_note_table(void) {
  int i;
  for (i = 0; i < 96; ++i)
    note_hz[i] = 16.35159783 * pow(2.0, (double)i / 12.0);
}

static void start_voice_pat(SidVoice *v, uint8_t pat) {
  v->pat = pat;
  v->step = 0;
  v->tick = 0;
}

static void load_song_row(int row) {
  int i;
  if (cur_song < 0 || cur_song >= (int)bb_m_song_n) return;
  song_row = row;
  for (i = 0; i < 3; ++i) {
    if (i == 2 && sfx_active) continue;
    start_voice_pat(&voices[i], bb_m_songs[cur_song].rows[row][i]);
  }
}

static void trigger_step(SidVoice *v, const BbStep *st) {
  if (st->note == 255) {
    if (v->env_st) v->env_st = 4;
    return;
  }
  if (st->note > 0 && st->note <= 96) {
    v->note = (uint8_t)(st->note - 1);
    v->ins_id = st->ins < bb_m_ins_n ? st->ins : 0;
    v->base_freq = note_hz[v->note];
    v->freq = v->base_freq;
    v->age = 0;
    v->env_st = 1;
    v->fx = st->fx;
    v->param = st->param;
    v->cut = (st->fx == 4) ? st->param : 0;
  } else if (st->fx) {
    v->fx = st->fx;
    v->param = st->param;
    if (st->fx == 4) v->cut = st->param;
  }
}

static void tracker_tick_50hz(void) {
  int i;
  /* Advance active song / SFX patterns */
  for (i = 0; i < 3; ++i) {
    SidVoice *v = &voices[i];
    int is_sfx = (i == 2 && sfx_active);
    if (v->pat < bb_m_pat_n) {
      const BbPat *p = &bb_m_pats[v->pat];
      if (p->len > 0) {
        if (v->tick == 0) {
          if (v->step < p->len) {
            trigger_step(v, &p->steps[v->step]);
            ++v->step;
          }
        }
        if (++v->tick >= p->speed) {
          v->tick = 0;
          if (v->step >= p->len) {
            if (is_sfx) {
              sfx_active = 0;
              v->pat = 255;
              v->env_st = 4;
              if (cur_song >= 0 && cur_song < (int)bb_m_song_n) {
                start_voice_pat(v, bb_m_songs[cur_song].rows[song_row][2]);
              }
            } else if (i == 0 && cur_song >= 0 && cur_song < (int)bb_m_song_n) {
              int nr = song_row + 1;
              if (nr >= (int)bb_m_songs[cur_song].len) {
                if (bb_m_songs[cur_song].loop >= 0)
                  load_song_row(bb_m_songs[cur_song].loop);
                else
                  cur_song = -1;
              } else {
                load_song_row(nr);
              }
            } else {
              v->step = 0;
            }
          }
        }
      }
    }

    /* Per-frame pitch modulation (slide, arpeggio, vibrato, cut) */
    if (v->env_st && bb_m_ins_n > 0) {
      const BbIns *ins = &bb_m_ins[v->ins_id < bb_m_ins_n ? v->ins_id : 0];
      double f = v->base_freq;
      if (ins->slide) {
        v->base_freq *= pow(2.0, (double)ins->slide / 480.0);
        if (v->base_freq < 20.0) v->base_freq = 20.0;
        if (v->base_freq > 8000.0) v->base_freq = 8000.0;
        f = v->base_freq;
      }
      if (v->fx == 1) {
        v->base_freq *= pow(2.0, (double)v->param / 320.0);
        f = v->base_freq;
      } else if (v->fx == 2) {
        v->base_freq *= pow(2.0, -(double)v->param / 320.0);
        f = v->base_freq;
      }
      if (ins->arp1 || ins->arp2) {
        int m = v->age % 3;
        int off = m == 1 ? ins->arp1 : (m == 2 ? ins->arp2 : 0);
        int nn = (int)v->note + off;
        if (nn >= 0 && nn < 96) f = note_hz[nn];
      }
      if ((ins->vib || v->fx == 3) && v->age > 4) {
        int vd = v->fx == 3 ? v->param : ins->vib;
        f *= 1.0 + 0.004 * (double)vd * sin((double)v->age * 0.7);
      }
      v->freq = f;
      if (v->cut && v->age >= v->cut) v->env_st = 4;
      if (v->age < 255) ++v->age;
    }
  }
}

static void audio_cb(void *ud, Uint8 *stream, int len) {
  int16_t *out = (int16_t *)stream;
  int n = len / 2, i, v_i;
  (void)ud;
  for (i = 0; i < n; ++i) {
    double mix = 0.0;
    if (samples_to_tick <= 0) {
      tracker_tick_50hz();
      samples_to_tick = 882; /* 44100 / 50 Hz PAL */
    }
    --samples_to_tick;

    for (v_i = 0; v_i < 3; ++v_i) {
      SidVoice *v = &voices[v_i];
      const BbIns *ins;
      double s = 0.0, sus, atk, dec, rel;
      uint8_t wave;
      if (!v->env_st || bb_m_ins_n == 0) continue;
      ins = &bb_m_ins[v->ins_id < bb_m_ins_n ? v->ins_id : 0];
      sus = (double)ins->s / 15.0;
      atk = 1.0 / (40.0 + (double)ins->a * 600.0);
      dec = 1.0 / (250.0 + (double)ins->d * 1800.0);
      rel = 1.0 / (250.0 + (double)ins->r * 2200.0);

      if (v->env_st == 1) {
        v->env += atk;
        if (v->env >= 1.0) {
          v->env = 1.0;
          v->env_st = 2;
        }
      } else if (v->env_st == 2) {
        v->env -= dec;
        if (v->env <= sus) {
          v->env = sus;
          v->env_st = 3;
        }
      } else if (v->env_st == 4) {
        v->env -= rel;
        if (v->env <= 0.0) {
          v->env = 0.0;
          v->env_st = 0;
          continue;
        }
      }

      v->phase += v->freq / 44100.0;
      if (v->phase >= 1.0) {
        v->phase -= 1.0;
        if (v->lfsr == 0) v->lfsr = 0xace1u;
        v->lfsr = (v->lfsr >> 1) ^ (-(v->lfsr & 1u) & 0xb400u);
      }
      wave = (ins->drum && v->age < 2) ? 0x80 : ins->wave;
      if (wave & 0x80)
        s = (v->lfsr & 1u) ? 0.7 : -0.7;
      else if (wave & 0x40)
        s = (v->phase < (0.08 + 0.05 * (double)ins->pw)) ? 0.7 : -0.7;
      else if (wave & 0x20)
        s = 1.4 * v->phase - 0.7;
      else
        s = (v->phase < 0.5 ? (4.0 * v->phase - 1.0) : (3.0 - 4.0 * v->phase)) *
            0.85;
      mix += s * v->env;
    }
    mix *= 5500.0;
    if (mix > 32000.0) mix = 32000.0;
    if (mix < -32000.0) mix = -32000.0;
    out[i] = (int16_t)mix;
  }
}

/* 256-entry sine table matching bbfast.s */
static const signed char sintab[256] = {
  0,    3,    6,    9,    12,   16,   19,   22,   25,   28,   31,   34,   37,
  40,   43,   46,   49,   51,   54,   57,   60,   63,   65,   68,   71,   73,
  76,   78,   81,   83,   85,   88,   90,   92,   94,   96,   98,   100,  102,
  104,  106,  107,  109,  111,  112,  113,  115,  116,  117,  118,  120,  121,
  122,  122,  123,  124,  125,  125,  126,  126,  126,  127,  127,  127,  127,
  127,  127,  127,  126,  126,  126,  125,  125,  124,  123,  122,  122,  121,
  120,  118,  117,  116,  115,  113,  112,  111,  109,  107,  106,  104,  102,
  100,  98,   96,   94,   92,   90,   88,   85,   83,   81,   78,   76,   73,
  71,   68,   65,   63,   60,   57,   54,   51,   49,   46,   43,   40,   37,
  34,   31,   28,   25,   22,   19,   16,   12,   9,    6,    3,    0,    -3,
  -6,   -9,   -12,  -16,  -19,  -22,  -25,  -28,  -31,  -34,  -37,  -40,  -43,
  -46,  -49,  -51,  -54,  -57,  -60,  -63,  -65,  -68,  -71,  -73,  -76,  -78,
  -81,  -83,  -85,  -88,  -90,  -92,  -94,  -96,  -98,  -100, -102, -104, -106,
  -107, -109, -111, -112, -113, -115, -116, -117, -118, -120, -121, -122, -122,
  -123, -124, -125, -125, -126, -126, -126, -127, -127, -127, -127, -127, -127,
  -127, -126, -126, -126, -125, -125, -124, -123, -122, -122, -121, -120, -118,
  -117, -116, -115, -113, -112, -111, -109, -107, -106, -104, -102, -100, -98,
  -96,  -94,  -92,  -90,  -88,  -85,  -83,  -81,  -78,  -76,  -73,  -71,  -68,
  -65,  -63,  -60,  -57,  -54,  -51,  -49,  -46,  -43,  -40,  -37,  -34,  -31,
  -28,  -25,  -22,  -19,  -16,  -12,  -9,   -6,   -3,
};

signed char bb_sin(unsigned char a) {
  return sintab[a];
}
signed char bb_cos(unsigned char a) {
  return sintab[(unsigned char)(a + 64)];
}
int bb_sinr(unsigned char a, unsigned char r) {
  return sintab[a] < 0 ? -(-sintab[a] * r >> 7) : sintab[a] * r >> 7;
}

/* ── random ───────────────────────────────────────────────────────────── */
static uint16_t rnd = 0x2a5fu;
void bb_seed(unsigned int s) {
  rnd = s ? (uint16_t)s : 0x2a5fu;
}
unsigned char bb_rnd(void) {
  rnd ^= (uint16_t)(rnd << 7);
  rnd ^= (uint16_t)(rnd >> 9);
  rnd ^= (uint16_t)(rnd << 8);
  return (unsigned char)rnd;
}
unsigned int bb_rnd16(void) {
  unsigned int hi = (unsigned int)bb_rnd();
  return (hi << 8) | bb_rnd();
}
unsigned int bb_rnd_range(unsigned int lo, unsigned int hi) {
  unsigned int span;
  if (hi <= lo) return lo;
  span = hi - lo + 1;
  return lo + (bb_rnd16() % span);
}

/* ── math helpers ─────────────────────────────────────────────────────── */
int bb_abs(int x) {
  return x < 0 ? -x : x;
}
int bb_clamp(int v, int lo, int hi) {
  return v < lo ? lo : v > hi ? hi : v;
}
unsigned int bb_isqrt(unsigned long n) {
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
unsigned char bb_atan2(int dy, int dx) {
  unsigned int ax = dx < 0 ? (unsigned int)(-dx) : (unsigned int)dx;
  unsigned int ay = dy < 0 ? (unsigned int)(-dy) : (unsigned int)dy;
  unsigned int idx;
  unsigned char a;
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

/* ── host peek/poke ───────────────────────────────────────────────────── */
const unsigned char *bb_tile_picture(unsigned char t) {
  return charset_ram + (unsigned int)t * 8;
}
unsigned char bb_peek(unsigned int addr) {
  if (addr == 0xd012u) return (unsigned char)(bb_frames * 7);
  if (addr == 0xd020u) return col_border;
  if (addr == 0xd021u) return col_bg;
  return 0;
}
void bb_poke(unsigned int addr, unsigned char v) {
  if (addr == 0xd020u)
    col_border = v & 15;
  else if (addr == 0xd021u)
    col_bg = v & 15;
  else if (addr == 0xd022u)
    col_mc1 = v & 15;
  else if (addr == 0xd023u)
    col_mc2 = v & 15;
  else if (addr == 0xd025u || addr == 0xd026u)
    spr_mc[addr & 1 ? 0 : 1] = v & 15;
}
unsigned int bb_peekw(unsigned int addr) {
  return bb_peek(addr);
}
void bb_pokew(unsigned int addr, unsigned int v) {
  bb_poke(addr, (unsigned char)v);
}

/* ── colours, init & rendering ────────────────────────────────────────── */
void bb_colors(unsigned char border, unsigned char bg, unsigned char mc1,
               unsigned char mc2) {
  col_border = border & 15;
  col_bg = bg & 15;
  col_mc1 = mc1 & 15;
  col_mc2 = mc2 & 15;
}

void bb_splits_clear(void) {
  split_n = 0;
}
unsigned char bb_split_line[20]; /* (unused: Coast sets one) */
void bb_split(unsigned char i, unsigned char cy, unsigned char bg,
              unsigned char border) {
  if (i >= BB_SPLITS || cy >= 25) return;
  split_row[i] = cy;
  split_bg[i] = bg & 15;
  split_bd[i] = border & 15;
  split_mc1[i] = 0xff;
  split_hires[i] = 0;
  split_x[i] = FULL_WIDTH;
}
void bb_split_text(unsigned char i, unsigned char cy, unsigned char bg,
                   unsigned char border) {
  if (i >= BB_SPLITS) return;
  bb_split(i, cy, bg, border);
  split_hires[i] = 1;
}
void bb_split_mc(unsigned char i, unsigned char cy, unsigned char bg,
                 unsigned char border, unsigned char mc1, unsigned char mc2) {
  if (i >= BB_SPLITS || cy >= 25) return;
  bb_split(i, cy, bg, border);
  split_mc1[i] = mc1 & 15;
  split_mc2[i] = mc2 & 15;
}
void bb_split_x(unsigned char i, unsigned char x) {
  split_x[i] = x;
}
void bb_splits_on(unsigned char n) {
  split_n = n > BB_SPLITS ? BB_SPLITS : n;
}

static void shutdown_sdl(void) {
  static int done = 0;
  if (done) return;
  done = 1;
  if (audio_dev) {
    SDL_PauseAudioDevice(audio_dev, 1);
    SDL_CloseAudioDevice(audio_dev);
    audio_dev = 0;
  }
  if (tex) {
    SDL_DestroyTexture(tex);
    tex = NULL;
  }
  if (ren) {
    SDL_DestroyRenderer(ren);
    ren = NULL;
  }
  if (win) {
    SDL_DestroyWindow(win);
    win = NULL;
  }
  SDL_Quit();
}

static void quit_game(void) {
  shutdown_sdl();
  exit(0);
}

#ifdef BB_TEST
/* A rule test (test/spec.c): no window, sound or clock; bb_frame() hands over to the test, which holds the sticks. */
extern unsigned char bb_test_pad[2];
extern unsigned int bb_test_seed;
void bb_test_frame(void);
#endif

/* The images bb_spr_load has put in place of the project's. */
static unsigned char loaded_rows[64][63];
static unsigned char is_loaded[64], loaded_color[64];

static const unsigned char *sprite_rows(unsigned char img) {
  return is_loaded[img] ? loaded_rows[img]
                        : sprite_ram + (unsigned int)img * 64;
}

void bb_spr_load(unsigned char img, const unsigned char *rows,
                 const unsigned char *mirror, unsigned char color) {
  int i;
  is_loaded[img] = 1;
  loaded_color[img] = color;
  for (i = 0; i < 63; ++i)
    loaded_rows[img][i] =
      mirror ? mirror[rows[i / 3 * 3 + 2 - i % 3]] : rows[i];
}

void bb_unpack(unsigned char *to, const unsigned char *from,
               unsigned int left) {
  while (left) {
    unsigned char v = *from++, k = 1;
    if (v == 0xff) {
      k = *from++;
      v = *from++;
    }
    if (k > left) k = (unsigned char)left;
    left -= k;
    while (k--) *to++ = v;
  }
}

#ifndef BB_TEST
/* The window's class: "breadbin-" and the game's name in small letters, as its
 * entry among the desktop's applications has it (tools/studio/linux-app.mjs). */
static void name_window(void) {
  static char id[64] = "breadbin-";
  char *to = id + strlen(id);
  const char *from = bb_game;
  while (*from && to < id + sizeof id - 1)
    *to++ = (char)SDL_tolower((unsigned char)*from++);
  SDL_setenv("SDL_VIDEO_X11_WMCLASS", id, 0);
  SDL_setenv("SDL_VIDEO_WAYLAND_WMCLASS", id, 0);
}

/* The game's card as the window's icon. */
static void card_icon(void) {
  static uint32_t px[64 * 64];
  SDL_Surface *s;
  int i;
  for (i = 0; i < 64 * 64; ++i) {
    char c = bb_card[i / 64][i % 64];
    px[i] = c == '.' ? 0 : PAL[c <= '9' ? c - '0' : c - 'a' + 10];
  }
  s = SDL_CreateRGBSurfaceWithFormatFrom(px, 64, 64, 32, 64 * 4,
                                         SDL_PIXELFORMAT_ARGB8888);
  if (!s) return;
  SDL_SetWindowIcon(win, s);
  SDL_FreeSurface(s);
}
#endif

void bb_init(void) {
  memcpy(spr_mc, bb_sprite_mc, sizeof spr_mc);
#ifndef BB_TEST
  const char *hl = getenv("BB_HEADLESS_FRAMES");
  if (hl) headless_limit = atoi(hl);

  name_window();
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
    SDL_Init(SDL_INIT_VIDEO);
  }
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
  win =
    SDL_CreateWindow(bb_game, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                     FB_W * 3, FB_H * 3, SDL_WINDOW_RESIZABLE);
  card_icon();
  ren = SDL_CreateRenderer(
    win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
  SDL_RenderSetLogicalSize(ren, FB_W, FB_H);
  tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888,
                          SDL_TEXTUREACCESS_STREAMING, FB_W, FB_H);

  {
    SDL_AudioSpec want, have;
    int i;
    init_note_table();
    memset(voices, 0, sizeof(voices));
    for (i = 0; i < 3; ++i) {
      voices[i].pat = 255;
      voices[i].lfsr = 0xace1u + (uint32_t)i * 77u;
    }
    cur_song = -1;
    sfx_active = 0;
    samples_to_tick = 0;
    memset(&want, 0, sizeof(want));
    want.freq = 44100;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 512;
    want.callback = audio_cb;
    audio_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (audio_dev) SDL_PauseAudioDevice(audio_dev, 0);
  }
#endif

  bb_unpack(sprite_ram, bb_sprite_rle, (unsigned int)bb_sprite_count * 64);
  bb_unpack(charset_ram, bb_charset_rle,
            2048); /* in RAM, so that tiles can be animated */
  bb_colors(bb_screen_colors[0], bb_screen_colors[1], bb_screen_colors[2],
            bb_screen_colors[3]);
  bb_cls(32, BB_WHITE);
  memset(sprs, 0, sizeof(sprs));
  bmp_mode = 0;
  bb_frames = 0;
  bb_joy_now = bb_joy_was = bb_joy1_now = bb_joy1_was = bb_joy2_now =
    bb_joy2_was = 0;
#ifdef BB_TEST
  bb_seed(bb_test_seed);
#else
  bb_seed((unsigned int)SDL_GetTicks() ^ 0x2a5fu);
  next_tick = SDL_GetTicks() + 20;
#endif
}

static void render_frame(void) {
  int i, cx, cy, py, px, s;
  unsigned char row_bg[25], row_bd[25], row_mc1[25], row_mc2[25], row_hires[25],
    row_x[25];
  unsigned char cur_hires = 0, cur_x = FULL_WIDTH;
  unsigned char cur_bg = col_bg, cur_bd = col_border, cur_mc1 = col_mc1,
                cur_mc2 = col_mc2;
  for (cy = 0; cy < 25; ++cy) {
    for (i = 0; i < (int)split_n; ++i) {
      if (split_row[i] == cy) {
        cur_bg = split_bg[i];
        cur_bd = split_bd[i];
        cur_hires = split_hires[i];
        cur_x = split_x[i];
        if (split_mc1[i] != 0xff) {
          cur_mc1 = split_mc1[i];
          cur_mc2 = split_mc2[i];
        }
      }
    }
    row_bg[cy] = cur_bg;
    row_bd[cy] = cur_bd;
    row_mc1[cy] = cur_mc1;
    row_hires[cy] = cur_hires;
    row_x[cy] = cur_x;
    row_mc2[cy] = cur_mc2;
  }
  {
    uint32_t top_bd = PAL[(split_n ? row_bd[0] : col_border) & 15];
    uint32_t bot_bd = PAL[(split_n ? row_bd[24] : col_border) & 15];
    for (py = 0; py < BY; ++py)
      for (px = 0; px < FB_W; ++px) fb[py * FB_W + px] = top_bd;
    for (cy = 0; cy < 25; ++cy) {
      uint32_t bd = PAL[row_bd[cy] & 15];
      for (py = 0; py < 8; ++py) {
        uint32_t *line = &fb[(BY + cy * 8 + py) * FB_W];
        for (px = 0; px < FB_W; ++px) line[px] = bd;
      }
    }
    for (py = BY + 200; py < FB_H; ++py)
      for (px = 0; px < FB_W; ++px) fb[py * FB_W + px] = bot_bd;
  }

  if (bmp_mode) {
    for (cy = 0; cy < 25; ++cy) {
      for (cx = 0; cx < 40; ++cx) {
        unsigned char cbyte = bb_screen_buf[cy * 40 + cx];
        uint32_t ink = PAL[(cbyte >> 4) & 15];
        uint32_t pap = PAL[cbyte & 15];
        int base = (cy * 40 + cx) * 8;
        for (py = 0; py < 8; ++py) {
          unsigned char bits = bmp[base + py];
          uint32_t *dst = &fb[(BY + cy * 8 + py) * FB_W + (BX + cx * 8)];
          for (px = 0; px < 8; ++px)
            dst[px] = (bits & (0x80 >> px)) ? ink : pap;
        }
      }
    }
  } else {
    for (cy = 0; cy < 25; ++cy) {
      for (cx = 0; cx < 40; ++cx) {
        unsigned char t = bb_screen_buf[cy * 40 + cx];
        unsigned char col = bb_color_buf[cy * 40 + cx];
        int left = BX + cx * 8 + (row_x[cy] & 7);
        const unsigned char *glyph = charset_ram + (unsigned int)t * 8;
        int is_mc = bb_multicolor_tiles && !row_hires[cy] && (col & 8);
        for (py = 0; py < 8; ++py) {
          unsigned char bits = glyph[py];
          uint32_t *dst = &fb[(BY + cy * 8 + py) * FB_W + left];
          if (is_mc) {
            for (px = 0; px < 4; ++px) {
              unsigned char pair = (bits >> (6 - px * 2)) & 3;
              uint32_t c = pair == 0   ? PAL[row_bg[cy]]
                           : pair == 1 ? PAL[row_mc1[cy]]
                           : pair == 2 ? PAL[row_mc2[cy]]
                                       : PAL[col & 7];
              dst[px * 2] = c;
              dst[px * 2 + 1] = c;
            }
          } else {
            uint32_t fg = PAL[col & 15];
            uint32_t bg = PAL[row_bg[cy]];
            for (px = 0; px < 8; ++px)
              dst[px] = (bits & (0x80 >> px)) ? fg : bg;
          }
        }
      }
    }
  }

  /* 8 hardware sprites (7 down to 0 so slot 0 has highest priority, like VIC-II) */
  for (s = 7; s >= 0; --s) {
    int sx, sy, mult_x, mult_y, row, b;
    const unsigned char *data;
    if (!sprs[s].on || sprs[s].img >= bb_sprite_count) continue;
    data = sprite_rows(sprs[s].img);
    mult_x = sprs[s].dw ? 2 : 1;
    mult_y = sprs[s].dh ? 2 : 1;
    for (row = 0; row < 21; ++row) {
      for (b = 0; b < 3; ++b) {
        unsigned char byte = data[row * 3 + b];
        if (!byte) continue;
        if (bb_sprite_multi[sprs[s].img]) {
          int p;
          for (p = 0; p < 4; ++p) {
            unsigned char pair = (byte >> (6 - p * 2)) & 3;
            uint32_t c;
            int dx, dy;
            if (!pair) continue;
            c = pair == 1   ? PAL[spr_mc[0]]
                : pair == 2 ? PAL[sprs[s].color & 15]
                            : PAL[spr_mc[1]];
            for (dy = 0; dy < mult_y; ++dy) {
              sy = sprs[s].y + row * mult_y + dy;
              if (sy < 0 || sy >= 200) continue;
              for (dx = 0; dx < 2 * mult_x; ++dx) {
                sx = sprs[s].x + (b * 8 + p * 2) * mult_x + dx;
                if (sx >= 0 && sx < 320) fb[(BY + sy) * FB_W + (BX + sx)] = c;
              }
            }
          }
        } else {
          int bit;
          uint32_t c = PAL[sprs[s].color & 15];
          for (bit = 0; bit < 8; ++bit) {
            int dx, dy;
            if (!(byte & (0x80 >> bit))) continue;
            for (dy = 0; dy < mult_y; ++dy) {
              sy = sprs[s].y + row * mult_y + dy;
              if (sy < 0 || sy >= 200) continue;
              for (dx = 0; dx < mult_x; ++dx) {
                sx = sprs[s].x + (b * 8 + bit) * mult_x + dx;
                if (sx >= 0 && sx < 320) fb[(BY + sy) * FB_W + (BX + sx)] = c;
              }
            }
          }
        }
      }
    }
  }

  for (cy = 0; cy < 25; ++cy) /* 38 columns: the border is wider */
    if (row_x[cy] != FULL_WIDTH)
      for (py = 0; py < 8; ++py) {
        uint32_t *line = &fb[(BY + cy * 8 + py) * FB_W + BX];
        for (px = 0; px < 7; ++px) line[px] = PAL[row_bd[cy]];
        for (px = 311; px < 328; ++px) line[px] = PAL[row_bd[cy]];
      }

  SDL_UpdateTexture(tex, NULL, fb, FB_W * (int)sizeof(uint32_t));
  SDL_RenderClear(ren);
  SDL_RenderCopy(ren, tex, NULL, NULL);
  SDL_RenderPresent(ren);
}

/* ── joysticks & frame loop ───────────────────────────────────────────── */
static unsigned char swapped; /* 1: player 1 has W A S D */

static unsigned char arrows(void) {
  const Uint8 *k = SDL_GetKeyboardState(NULL);
  unsigned char j = 0;
  if (k[SDL_SCANCODE_UP]) j |= BB_UP;
  if (k[SDL_SCANCODE_DOWN]) j |= BB_DOWN;
  if (k[SDL_SCANCODE_LEFT]) j |= BB_LEFT;
  if (k[SDL_SCANCODE_RIGHT]) j |= BB_RIGHT;
  if (k[SDL_SCANCODE_SPACE] || k[SDL_SCANCODE_RETURN] || k[SDL_SCANCODE_RSHIFT])
    j |= BB_FIRE;
  return j;
}

static unsigned char letters(void) {
  const Uint8 *k = SDL_GetKeyboardState(NULL);
  unsigned char j = 0;
  if (k[SDL_SCANCODE_W]) j |= BB_UP;
  if (k[SDL_SCANCODE_S]) j |= BB_DOWN;
  if (k[SDL_SCANCODE_A]) j |= BB_LEFT;
  if (k[SDL_SCANCODE_D]) j |= BB_RIGHT;
  if (k[SDL_SCANCODE_F] || k[SDL_SCANCODE_Q] || k[SDL_SCANCODE_LSHIFT])
    j |= BB_FIRE;
  return j;
}

unsigned char bb_joy1(void) {
  return swapped ? letters() : arrows();
}

unsigned char bb_joy2(void) {
  return swapped ? arrows() : letters();
}

void bb_player_one(void) {
  if (bb_joy1_now & BB_FIRE || !(bb_joy2_now & BB_FIRE)) return;
  swapped ^= 1;
  bb_joy1_now = bb_joy2_now;
  bb_joy2_now = 0;
}

unsigned char bb_joy(void) {
  return bb_joy1() | bb_joy2();
}

/* The 2 key, not player 2's fire: one keyboard has both, and a lone player
 * may use either (F or the space bar) without another one joining. */
unsigned char bb_join2(void) {
#ifdef BB_TEST
  return bb_joy2_now & BB_FIRE && !bb_joy1_now;
#else
  return SDL_GetKeyboardState(NULL)[SDL_SCANCODE_2];
#endif
}

/* A frame is never late here. */
unsigned char bb_again(void) {
  return 0;
}

#ifdef BB_TEST
void bb_frame(void) {
  bb_test_frame();
  bb_joy1_was = bb_joy1_now;
  bb_joy2_was = bb_joy2_now;
  bb_joy_was = bb_joy_now;
  bb_joy1_now = bb_test_pad[swapped];
  bb_joy2_now = bb_test_pad[!swapped];
  bb_joy_now = bb_joy1_now | bb_joy2_now;
  ++bb_frames;
}
#else
void bb_frame(void) {
  SDL_Event ev;
  uint32_t now;
  while (SDL_PollEvent(&ev)) {
    if (ev.type == SDL_QUIT) quit_game();
    if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_ESCAPE) quit_game();
  }
  render_frame();

  if (headless_limit > 0) {
    ++headless_count;
    if (headless_count >= headless_limit) quit_game();
    bb_joy1_was = bb_joy1_now;
    bb_joy2_was = bb_joy2_now;
    bb_joy_was = bb_joy_now;
    /* press FIRE around frame 10..13, then wiggle right/up */
    bb_joy1_now = (headless_count >= 10 && headless_count < 14) ? BB_FIRE
                  : (headless_count >= 30 && headless_count < 60)
                    ? (BB_RIGHT | BB_UP)
                    : 0;
    bb_joy2_now = 0;
    bb_joy_now = bb_joy1_now;
    ++bb_frames;
    return;
  }

  now = SDL_GetTicks();
  if ((int32_t)(next_tick - now) > 0) SDL_Delay(next_tick - now);
  next_tick = SDL_GetTicks() + 20; /* 50 Hz PAL */

  bb_joy1_was = bb_joy1_now;
  bb_joy2_was = bb_joy2_now;
  bb_joy_was = bb_joy_now;
  bb_joy1_now = bb_joy1();
  bb_joy2_now = bb_joy2();
  bb_joy_now = bb_joy1_now | bb_joy2_now;
  ++bb_frames;
}
#endif

/* ── sprites ──────────────────────────────────────────────────────────── */
void bb_spr(unsigned char n, unsigned char img, int x, int y) {
  if (n >= 8) return;
  if (y < -20 || y >= 200 || x < -24 || x >= 344) {
    sprs[n].on = 0;
    return;
  }
  sprs[n].on = 1;
  sprs[n].img = img;
  sprs[n].x = x;
  sprs[n].y = y;
  sprs[n].color = is_loaded[img]          ? loaded_color[img]
                  : img < bb_sprite_count ? bb_sprite_color[img]
                                          : BB_WHITE;
}
void bb_spr_hide(unsigned char n) {
  if (n < 8) sprs[n].on = 0;
}
void bb_spr_all_hide(void) {
  int i;
  for (i = 0; i < 8; ++i) sprs[i].on = 0;
}
void bb_spr_color(unsigned char n, unsigned char color) {
  if (n < 8) sprs[n].color = color & 15;
}
void bb_spr_size(unsigned char n, unsigned char dw, unsigned char dh) {
  if (n < 8) {
    sprs[n].dw = dw ? 1 : 0;
    sprs[n].dh = dh ? 1 : 0;
  }
}
unsigned char bb_overlap(int ax, int ay, unsigned char aw, unsigned char ah,
                         int bx, int by, unsigned char bw, unsigned char bh) {
  return (ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah) ? 1 : 0;
}

/* ── tiles, rooms & text ──────────────────────────────────────────────── */
void bb_room(unsigned char n) {
  unsigned int i;
  if (n >= bb_room_count) return;
  bb_unpack(bb_screen_buf, bb_rooms[n], 1000);
  for (i = 0; i < 1000; ++i) bb_color_buf[i] = bb_tile_color[bb_screen_buf[i]];
}

unsigned char bb_tile(unsigned char cx, unsigned char cy) {
  if (cx >= 40 || cy >= 25) return 0;
  return bb_screen_buf[cy * 40 + cx];
}
void bb_set_tile(unsigned char cx, unsigned char cy, unsigned char t) {
  if (cx >= 40 || cy >= 25) return;
  bb_screen_buf[cy * 40 + cx] = t;
  bb_color_buf[cy * 40 + cx] = bb_tile_color[t];
}
void bb_set_tile_col(unsigned char cx, unsigned char cy, unsigned char t,
                     unsigned char color) {
  if (cx >= 40 || cy >= 25) return;
  bb_screen_buf[cy * 40 + cx] = t;
  bb_color_buf[cy * 40 + cx] = color;
}
void bb_tile_color_at(unsigned char cx, unsigned char cy, unsigned char color) {
  if (cx >= 40 || cy >= 25) return;
  bb_color_buf[cy * 40 + cx] = color;
}
void bb_scroll_down(unsigned char top, unsigned char bot) {
  int r;
  if (bot >= 25) bot = 24;
  for (r = (int)bot; r > (int)top; --r) {
    memcpy(&bb_screen_buf[r * 40], &bb_screen_buf[(r - 1) * 40], 40);
    memcpy(&bb_color_buf[r * 40], &bb_color_buf[(r - 1) * 40], 40);
  }
}
void bb_char_scroll_down(unsigned char t) {
  unsigned char *p = charset_ram + (unsigned int)t * 8;
  unsigned char last = p[7];
  int i;
  for (i = 7; i > 0; --i) p[i] = p[i - 1];
  p[0] = last;
}
void bb_char_scroll_left(unsigned char t) {
  unsigned char *p = charset_ram + (unsigned int)t * 8;
  int i;
  for (i = 0; i < 8; ++i) p[i] = (unsigned char)((p[i] << 1) | (p[i] >> 7));
}
unsigned char bb_flags_at(int x, int y) {
  if (x < 0 || x >= 320 || y < 0 || y >= 200) return 0;
  return bb_tile_flags[bb_screen_buf[(y >> 3) * 40 + (x >> 3)]];
}

/* ASCII -> C64 screen code (0..63) */
static unsigned char ascii_to_sc(unsigned char ch) {
  if (ch >= 'a' && ch <= 'z') return (unsigned char)(ch - 'a' + 1);
  if (ch >= 'A' && ch <= 'Z') return (unsigned char)(ch - 'A' + 1);
  if (ch == '@') return 0;
  if (ch == '[') return 27;
  if (ch == ']') return 29;
  if (ch == '_') return 31;
  if (ch >= 32 && ch < 64) return ch;
  return 32;
}

void bb_text(unsigned char cx, unsigned char cy, const char *s,
             unsigned char color) {
  unsigned int o;
  if (cy >= 25) return;
  o = (unsigned int)cy * 40 + cx;
  while (*s && cx < 40) {
    bb_screen_buf[o] = ascii_to_sc((unsigned char)*s++);
    bb_color_buf[o] = color;
    ++o;
    ++cx;
  }
}

void bb_num(unsigned char cx, unsigned char cy, unsigned int n,
            unsigned char digits, unsigned char color) {
  char buf[6];
  unsigned char i = digits > 5 ? 5 : digits;
  buf[i] = 0;
  while (i) {
    buf[--i] = (char)('0' + (n % 10));
    n /= 10;
  }
  bb_text(cx, cy, buf, color);
}

void bb_score(unsigned char cx, unsigned char cy, unsigned int n,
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

void bb_num32(unsigned char cx, unsigned char cy, unsigned long n,
              unsigned char digits, unsigned char color) {
  char buf[11];
  unsigned char i = digits > 10 ? 10 : digits;
  buf[i] = 0;
  while (i) {
    buf[--i] = (char)('0' + (n % 10UL));
    n /= 10UL;
  }
  bb_text(cx, cy, buf, color);
}

void bb_cls(unsigned char t, unsigned char color) {
  memset(bb_screen_buf, t, 1000);
  memset(bb_color_buf, color, 1000);
}

/* ── sound ────────────────────────────────────────────────────────────── */
void bb_music(unsigned char n) {
  if (audio_dev) SDL_LockAudioDevice(audio_dev);
  if (n == BB_STOP || n >= bb_m_song_n) {
    int i;
    cur_song = -1;
    for (i = 0; i < 3; ++i) {
      if (i == 2 && sfx_active) continue;
      voices[i].pat = 255;
      voices[i].env_st = 4;
    }
  } else if (cur_song != (int)n) { /* one that is playing plays on */
    cur_song = (int)n;
    load_song_row(0);
  }
  if (audio_dev) SDL_UnlockAudioDevice(audio_dev);
}
void bb_sfx(unsigned char n) {
  if (n >= bb_m_pat_n) return;
  if (audio_dev) SDL_LockAudioDevice(audio_dev);
  sfx_active = 1;
  start_voice_pat(&voices[2], n);
  if (audio_dev) SDL_UnlockAudioDevice(audio_dev);
}

/* ── bitmap mode ──────────────────────────────────────────────────────── */
void bb_bitmap(unsigned char ink, unsigned char paper) {
  bmp_mode = 1;
  memset(bmp, 0, sizeof(bmp));
  memset(bb_screen_buf, (unsigned char)(((ink & 15) << 4) | (paper & 15)),
         sizeof(bb_screen_buf));
}
void bb_textmode(void) {
  bmp_mode = 0;
  bb_cls(32, BB_WHITE);
}
void bb_plot(int x, int y) {
  unsigned int idx;
  unsigned char bit;
  if (x < 0 || x >= 320 || y < 0 || y >= 200) return;
  idx = (unsigned int)((y >> 3) * 40 + (x >> 3)) * 8 + (unsigned int)(y & 7);
  bit = (unsigned char)(0x80 >> (x & 7));
  if (bb_pen_mode == BB_DRAW)
    bmp[idx] |= bit;
  else if (bb_pen_mode == BB_ERASE)
    bmp[idx] &= (unsigned char)~bit;
  else if (bb_pen_mode == BB_FLIP)
    bmp[idx] ^= bit;
  else
    bmp[idx] |= bit;
}
unsigned char bb_pget(int x, int y) {
  unsigned int idx;
  if (x < 0 || x >= 320 || y < 0 || y >= 200) return 0;
  idx = (unsigned int)((y >> 3) * 40 + (x >> 3));
  if ((bb_screen_buf[idx] & 0xf0) == bb_unseen_ink) return 0;
  return (bmp[idx * 8 + (y & 7)] & (0x80 >> (x & 7))) ? 1 : 0;
}
unsigned char bb_ray(int x, int y, unsigned char a, unsigned char max) {
  int fx = x * 256 + 128, fy = y * 256 + 128, n;
  for (n = 0; n < max; n += 2) {
    fx += bb_cos(a) * 4;
    fy += bb_sin(a) * 4;
    x = fx >> 8 & ~1;
    y = fy >> 8 & ~1;
    if (fx < 0 || x >= 320 || fy < 0 || y >= 200) return (unsigned char)n;
    if (bb_pget(x, y) || bb_pget(x + 1, y) || bb_pget(x, y + 1) ||
        bb_pget(x + 1, y + 1))
      return (unsigned char)n;
  }
  return max;
}
void bb_line(int x0, int y0, int x1, int y1) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy, e2;
  for (;;) {
    bb_plot(x0, y0);
    if (x0 == x1 && y0 == y1) break;
    e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y0 += sy;
    }
  }
}
void bb_rect(int x, int y, int w, int h) {
  if (w <= 0 || h <= 0) return;
  bb_line(x, y, x + w - 1, y);
  bb_line(x, y + h - 1, x + w - 1, y + h - 1);
  bb_line(x, y, x, y + h - 1);
  bb_line(x + w - 1, y, x + w - 1, y + h - 1);
}
void bb_fill(int x, int y, int w, int h) {
  int j, i;
  for (j = 0; j < h; ++j)
    for (i = 0; i < w; ++i) bb_plot(x + i, y + j);
}
void bb_circle(int cx, int cy, unsigned char r) {
  int x = r, y = 0, err = 1 - x;
  while (x >= y) {
    bb_plot(cx + x, cy + y);
    bb_plot(cx + y, cy + x);
    bb_plot(cx - y, cy + x);
    bb_plot(cx - x, cy + y);
    bb_plot(cx - x, cy - y);
    bb_plot(cx - y, cy - x);
    bb_plot(cx + y, cy - x);
    bb_plot(cx + x, cy - y);
    ++y;
    if (err < 0)
      err += 2 * y + 1;
    else {
      --x;
      err += 2 * (y - x) + 1;
    }
  }
}
void bb_disc(int cx, int cy, unsigned char r) {
  int y, x;
  for (y = -(int)r; y <= (int)r; ++y)
    for (x = -(int)r; x <= (int)r; ++x)
      if (x * x + y * y <= (int)r * (int)r) bb_plot(cx + x, cy + y);
}
void bb_ink(unsigned char cx, unsigned char cy, unsigned char w,
            unsigned char h, unsigned char ink, unsigned char paper) {
  unsigned char y, x;
  unsigned char c = (unsigned char)(((ink & 15) << 4) | (paper & 15));
  for (y = cy; y < cy + h && y < 25; ++y)
    for (x = cx; x < cx + w && x < 40; ++x) bb_screen_buf[y * 40 + x] = c;
}
void bb_btext(unsigned char cx, unsigned char cy, const char *s) {
  unsigned int base;
  int r;
  if (cy >= 25) return;
  while (*s && cx < 40) {
    const unsigned char *g =
      charset_ram + (unsigned int)ascii_to_sc((unsigned char)*s++) * 8;
    base = (unsigned int)(cy * 40 + cx) * 8;
    for (r = 0; r < 8; ++r) bmp[base + r] = g[r];
    ++cx;
  }
}
void bb_bnum(unsigned char cx, unsigned char cy, unsigned long n,
             unsigned char digits) {
  char buf[11];
  unsigned char i = digits > 10 ? 10 : digits;
  buf[i] = 0;
  while (i) {
    buf[--i] = (char)('0' + (n % 10UL));
    n /= 10UL;
  }
  bb_btext(cx, cy, buf);
}
void bb_bscore(unsigned char cx, unsigned char cy, unsigned long n,
               unsigned char digits) {
  char buf[11];
  unsigned char i = digits > 10 ? 10 : digits, k = i, j = 0;
  buf[k] = 0;
  do {
    buf[--i] = '0' + (unsigned char)(n % 10UL);
    n /= 10UL;
  } while (n && i);
  while (i < k) buf[j++] = buf[i++];
  while (j < k) buf[j++] = ' ';
  bb_btext(cx, cy, buf);
}
void bb_blit(int x, int y, const unsigned char *src, unsigned char wb,
             unsigned char h) {
  int row, b, cx, py;
  int col0 = x >> 3;
  for (row = 0; row < h; ++row) {
    py = y + row;
    if (py < 0 || py >= 200) continue;
    for (b = 0; b < wb; ++b) {
      unsigned char v = src[row * wb + b];
      unsigned int idx;
      cx = col0 + b;
      if (cx < 0 || cx >= 40) continue;
      idx = (unsigned int)((py >> 3) * 40 + cx) * 8 + (unsigned int)(py & 7);
      if (bb_pen_mode == BB_DRAW)
        bmp[idx] |= v;
      else if (bb_pen_mode == BB_ERASE)
        bmp[idx] &= (unsigned char)~v;
      else if (bb_pen_mode == BB_FLIP)
        bmp[idx] ^= v;
      else
        bmp[idx] = v;
    }
  }
}
void bb_grab(int x, int y, unsigned char *dst, unsigned char wb,
             unsigned char h) {
  int row, b, cx, py;
  int col0 = x >> 3;
  for (row = 0; row < h; ++row) {
    py = y + row;
    for (b = 0; b < wb; ++b) {
      cx = col0 + b;
      if (py < 0 || py >= 200 || cx < 0 || cx >= 40)
        dst[row * wb + b] = 0;
      else
        dst[row * wb + b] =
          bmp[(unsigned int)((py >> 3) * 40 + cx) * 8 + (unsigned int)(py & 7)];
    }
  }
}

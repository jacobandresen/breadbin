/* bb_linux.c - native Linux/macOS SDL2 implementation of the breadbin C64
 * runtime (bb.h). Compiles and runs every C64 game natively with zero C64
 * emulator: exact 16-colour C64 palette, 40x25 hires/multicolour tiles,
 * 320x200 bitmap + blits, 8 hardware sprites (with double-width/height),
 * 50 fps PAL pacing, local 2-player keyboard controls, and chiptune SFX. */

#include "bb.h"
#if defined(__has_include)
#if __has_include(<SDL2/SDL.h>)
#include <SDL2/SDL.h>
#else
#include <SDL.h>
#endif
#else
#include <SDL2/SDL.h>
#endif
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "bbshared.h" /* what bb.c has too */
#include "bbmath.c"

/* From gen/assets.c */
extern const unsigned char bb_sprite_packed[];
static unsigned char sprite_ram[256][64]; /* as the C64's: 63 bytes of rows */
static unsigned char image_color[256];    /* ... and here BB_MULTI with it */
extern const unsigned char bb_sprite_count;
extern const unsigned char bb_sprite_color[];
extern const unsigned char bb_sprite_multi[];
extern const unsigned char bb_sprite_mc[2];
extern const unsigned char bb_charset_packed[];
static unsigned char charset_ram[2048];
extern const unsigned char bb_screen_colors[4];
extern const unsigned char bb_multicolor_tiles;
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

volatile unsigned int bb_frames;
unsigned char bb_pen_mode, bb_hurry_by;
unsigned char bb_unseen_ink = 0xff;

unsigned char bb_spare[1024], bb_spare_2[1024];
unsigned char bb_screen_buf
  [1000]; /* the tiles; in bitmap mode each cell's colours (high nibble ink, low paper), as on the C64 */
unsigned char bb_color_buf[1000];

static unsigned char bmp_mode;
static unsigned char bmp[8000];
static unsigned char spr_mc[2];

/* How a row of cells looks, and from which row on each split does. */
#define FULL_WIDTH 8    /* in an x: 40 columns */
#define SAME       0xff /* a split's mc1: both multicolours as they were */
typedef struct {
  unsigned char bg, bd, mc1, mc2, hires, x;
} Look;
static Look look = {.x = FULL_WIDTH}, splits[BB_SPLITS];
static unsigned char split_row[BB_SPLITS], split_n;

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

/* The row ends with the pattern of the first voice that has one. */
static int leads(int voice) {
  int i = 0;
  if (cur_song < 0 || cur_song >= (int)bb_m_song_n) return 0;
  while (i < 2 && bb_m_songs[cur_song].rows[song_row][i] >= bb_m_pat_n) ++i;
  return i == voice;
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
        if (++v->tick + (is_sfx ? 0 : bb_hurry_by) >= p->speed) {
          v->tick = 0;
          if (v->step >= p->len) {
            if (is_sfx) {
              sfx_active = 0;
              v->pat = 255;
              v->env_st = 4;
              if (cur_song >= 0 && cur_song < (int)bb_m_song_n) {
                start_voice_pat(v, bb_m_songs[cur_song].rows[song_row][2]);
              }
            } else if (leads(i)) {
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

/* The table in bbfast.s. */
signed char bb_sin(unsigned char a) {
  return (signed char)lround(127 * sin(a * M_PI / 128));
}
signed char bb_cos(unsigned char a) {
  return bb_sin((unsigned char)(a + 64));
}
int bb_sinr(unsigned char a, unsigned char r) {
  return bb_sin(a) * r / 128;
}

/* ── host peek/poke ───────────────────────────────────────────────────── */
const unsigned char *bb_tile_picture(unsigned char t) {
  return charset_ram + (unsigned int)t * 8;
}
unsigned char bb_peek(unsigned int addr) {
  if (addr == 0xd012u) return (unsigned char)(bb_frames * 7);
  if (addr == 0xd020u) return look.bd;
  if (addr == 0xd021u) return look.bg;
  return 0;
}
void bb_poke(unsigned int addr, unsigned char v) {
  if (addr == 0xd020u)
    look.bd = v & 15;
  else if (addr == 0xd021u)
    look.bg = v & 15;
  else if (addr == 0xd022u)
    look.mc1 = v & 15;
  else if (addr == 0xd023u)
    look.mc2 = v & 15;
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
  look = (Look){bg & 15, border & 15, mc1 & 15, mc2 & 15, 0, FULL_WIDTH};
}

void bb_splits_clear(void) {
  split_n = 0;
}
unsigned char bb_split_line[20]; /* (unused: Coast sets one) */
void bb_split_mc(unsigned char i, unsigned char cy, unsigned char bg,
                 unsigned char border, unsigned char mc1, unsigned char mc2) {
  if (i >= BB_SPLITS || cy >= 25) return;
  split_row[i] = cy;
  splits[i] = (Look){bg & 15, border & 15, mc1, mc2 & 15, 0, FULL_WIDTH};
}
void bb_split(unsigned char i, unsigned char cy, unsigned char bg,
              unsigned char border) {
  bb_split_mc(i, cy, bg, border, SAME, 0);
}
void bb_split_text(unsigned char i, unsigned char cy, unsigned char bg,
                   unsigned char border) {
  if (i >= BB_SPLITS) return;
  bb_split(i, cy, bg, border);
  splits[i].hires = 1;
}
void bb_split_x(unsigned char i, unsigned char x) {
  splits[i].x = x;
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

void bb_spr_load(unsigned char img, const unsigned char *rows,
                 const unsigned char *mirror, unsigned char color) {
  int i;
  if (img < bb_sprite_count) color |= image_color[img] & BB_MULTI;
  image_color[img] = color;
  for (i = 0; i < 63; ++i)
    sprite_ram[img][i] = mirror ? mirror[rows[i / 3 * 3 + 2 - i % 3]] : rows[i];
}

void bb_spr_turn(unsigned char to, unsigned char from,
                 const unsigned char *mirror) {
  bb_spr_load(to, sprite_ram[from], mirror, image_color[from]);
}

/* Only in a game that has loaded pictures (gen/assets.c). */
extern const unsigned char bb_picture_trees[] __attribute__((weak));
extern const unsigned char bb_picture_left[] __attribute__((weak));
extern const unsigned char bb_picture_right[] __attribute__((weak));
unsigned char bb_picture_rows[63];

/* (`bits`: how many of the byte at `at` are used) */
static unsigned char picture_symbol(BBPicture *from, unsigned char place) {
  unsigned char node = bb_picture_trees[place];
  while (node < 240) {
    node = *from->at << from->bits & 0x80 ? bb_picture_right[node]
                                          : bb_picture_left[node];
    if (++from->bits == 8) from->bits = 0, ++from->at;
  }
  return node - 240;
}

void bb_picture(BBPicture *from, unsigned char multi) {
  unsigned char base = multi ? 24 : 0, mask = 0, above, high;
  int i;
  for (i = 0; i < 63; ++i) {
    if (i % 3 == 0) mask = picture_symbol(from, base + mask);
    above = i < 3 ? 0 : bb_picture_rows[i - 3];
    if (mask >> i % 3 & 1) {
      high = picture_symbol(from, base + 8 + (above >> 4));
      above = high << 4 | picture_symbol(from, base + 8 + (above & 15));
    }
    bb_picture_rows[i] = above;
  }
}

void bb_picture_edge(unsigned char *ink) {
  unsigned char *b = bb_picture_rows, c, near;
  int i;
  for (i = 0; i < 63; ++i) {
    c = b[i] | (b[i] >> 1 & 0x55);
    b[i] = c | (c << 1 & 0xaa);
  }
  for (i = 0; i < 63; ++i) {
    near = b[i] >> 1 | b[i] << 1;
    if (i % 3) near |= b[i - 1] << 7;
    if (i % 3 < 2) near |= b[i + 1] >> 7;
    if (i > 2) near |= b[i - 3];
    if (i < 60) near |= b[i + 3];
    ink[i] |= near & ~b[i];
  }
}

void bb_unpack(unsigned char *to, const unsigned char *from,
               unsigned int left) {
  while (left) {
    unsigned char v = *from++, k = 1, back = 0;
    if (v == 0xff) {
      k = *from++;
      v = *from++;
      if (!k) {
        back = v;
        k = *from++;
      }
    }
    if (k > left) k = (unsigned char)left;
    left -= k;
    for (; k--; ++to) *to = back ? to[-back] : v;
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
  win = SDL_CreateWindow(bb_game, SDL_WINDOWPOS_CENTERED,
                         SDL_WINDOWPOS_CENTERED, FB_W * 3, FB_H * 3,
                         SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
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

  bb_unpack(sprite_ram[0], bb_sprite_packed,
            (unsigned int)bb_sprite_count * 64);
  for (int i = 0; i < bb_sprite_count; ++i)
    image_color[i] = bb_sprite_color[i] | (bb_sprite_multi[i] ? BB_MULTI : 0);
  bb_unpack(charset_ram, bb_charset_packed,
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

/* A row of a cell or of the bitmap: 8 pixels. */
static void eight(uint32_t *to, unsigned char bits, uint32_t ink,
                  uint32_t paper) {
  int px;
  for (px = 0; px < 8; ++px) to[px] = bits & (0x80 >> px) ? ink : paper;
}

/* The row of a multicolour cell: 4 pixels, each twice as wide. */
static void four(uint32_t *to, unsigned char bits, const uint32_t c[4]) {
  int px;
  for (px = 0; px < 8; ++px) to[px] = c[bits >> (6 - (px & 6)) & 3];
}

static void draw_sprite(const Spr *s) {
  const unsigned char *data = sprite_ram[s->img];
  int row, px, dx, dy, x, y, w = 1 + s->dw, h = 1 + s->dh;
  for (row = 0; row < 21; ++row)
    for (px = 0; px < 24; ++px) {
      unsigned char byte = data[row * 3 + (px >> 3)], pair, ink = s->color;
      if (image_color[s->img] & BB_MULTI) {
        pair = byte >> (6 - (px & 6)) & 3;
        if (!pair) continue;
        if (pair != 2) ink = spr_mc[pair >> 1];
      } else if (!(byte & (0x80 >> (px & 7))))
        continue;
      for (dy = 0; dy < h; ++dy)
        for (dx = 0; dx < w; ++dx) {
          x = s->x + px * w + dx;
          y = s->y + row * h + dy;
          if (x >= 0 && x < 320 && y >= 0 && y < 200)
            fb[(BY + y) * FB_W + BX + x] = PAL[ink & 15];
        }
    }
}

static void render_frame(void) {
  int i, at, cy, py, px;
  Look rows[25], now = look;
  for (cy = 0; cy < 25; ++cy) {
    for (i = 0; i < (int)split_n; ++i)
      if (split_row[i] == cy) {
        Look was = now;
        now = splits[i];
        if (now.mc1 == SAME) {
          now.mc1 = was.mc1;
          now.mc2 = was.mc2;
        }
      }
    rows[cy] = now;
  }

  for (py = 0; py < FB_H; ++py) { /* the border, under it all */
    cy = py < BY ? 0 : py >= BY + 200 ? 24 : (py - BY) >> 3;
    for (px = 0; px < FB_W; ++px) fb[py * FB_W + px] = PAL[rows[cy].bd];
  }

  for (at = 0; at < 1000; ++at) {
    const Look *l = &rows[at / 40];
    unsigned char cell = bb_screen_buf[at], col = bb_color_buf[at];
    const unsigned char *glyph = charset_ram + cell * 8;
    uint32_t *to = &fb[(BY + at / 40 * 8) * FB_W + BX + at % 40 * 8];
    if (!bmp_mode) to += l->x & 7;
    for (py = 0; py < 8; ++py, to += FB_W)
      if (bmp_mode)
        eight(to, bmp[at * 8 + py], PAL[cell >> 4], PAL[cell & 15]);
      else if (bb_multicolor_tiles && !l->hires && col & 8)
        four(to, glyph[py],
             (uint32_t[4]){PAL[l->bg], PAL[l->mc1 & 15], PAL[l->mc2],
                           PAL[col & 7]});
      else
        eight(to, glyph[py], PAL[col & 15], PAL[l->bg]);
  }

  for (i = 7; i >= 0; --i) /* slot 0 is in front, as on the VIC-II */
    if (sprs[i].on) draw_sprite(&sprs[i]);

  for (py = 0; py < 200; ++py) /* 38 columns: the border is wider */
    if (rows[py >> 3].x < FULL_WIDTH) {
      uint32_t *line = &fb[(BY + py) * FB_W + BX], bd = PAL[rows[py >> 3].bd];
      for (px = 0; px < 7; ++px) line[px] = bd;
      for (px = 311; px < 328; ++px) line[px] = bd;
    }

  SDL_UpdateTexture(tex, NULL, fb, FB_W * (int)sizeof(uint32_t));
  SDL_RenderClear(ren);
  SDL_RenderCopy(ren, tex, NULL, NULL);
  SDL_RenderPresent(ren);
}

/* ── joysticks & frame loop ───────────────────────────────────────────── */
/* The keys held of one hand: the arrows (0) or W A S D (1), as BB_ bits. */
static unsigned char keys(int hand) {
  static const SDL_Scancode of[2][7] = {
    {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
     SDL_SCANCODE_SPACE, SDL_SCANCODE_RETURN, SDL_SCANCODE_RSHIFT},
    {SDL_SCANCODE_W, SDL_SCANCODE_S, SDL_SCANCODE_A, SDL_SCANCODE_D,
     SDL_SCANCODE_F, SDL_SCANCODE_Q, SDL_SCANCODE_LSHIFT}};
  const Uint8 *held = SDL_GetKeyboardState(NULL);
  unsigned char i, j = 0;
  for (i = 0; i < 7; ++i)
    if (held[of[hand][i]]) j |= i < 4 ? 1 << i : BB_FIRE;
  return j;
}

unsigned char bb_joy1(void) {
  return keys(swapped);
}

unsigned char bb_joy2(void) {
  return keys(!swapped);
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

/* The next frame, with the sticks as they are now. */
static void next_frame(unsigned char j1, unsigned char j2) {
  sticks_age();
  bb_joy1_now = j1;
  bb_joy2_now = j2;
  bb_joy_now = j1 | j2;
  ++bb_frames;
}

void bb_frame(void) {
#ifdef BB_TEST
  bb_test_frame();
  next_frame(bb_test_pad[swapped], bb_test_pad[!swapped]);
#else
  SDL_Event ev;
  uint32_t now;
  while (SDL_PollEvent(&ev)) {
    if (ev.type == SDL_QUIT) quit_game();
    if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_ESCAPE) quit_game();
  }
  render_frame();

  if (headless_limit > 0) {
    int n = ++headless_count;
    if (n >= headless_limit) quit_game();
    /* fire around frame 10, then right and up */
    next_frame(n >= 10 && n < 14   ? BB_FIRE
               : n >= 30 && n < 60 ? BB_RIGHT | BB_UP
                                   : 0,
               0);
    return;
  }

  now = SDL_GetTicks();
  if ((int32_t)(next_tick - now) > 0) SDL_Delay(next_tick - now);
  next_tick = SDL_GetTicks() + 20; /* 50 Hz PAL */
  next_frame(bb_joy1(), bb_joy2());
#endif
}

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
  sprs[n].color = image_color[img] & 15;
}
void bb_spr_hide(unsigned char n) {
  if (n < 8) sprs[n].on = 0;
}
#ifdef BB_TEST
/* Where sprite `n` is; 0 when it is hidden. */
int bb_test_spr(int n, int *x, int *y) {
  *x = sprs[n].x;
  *y = sprs[n].y;
  return sprs[n].on;
}
#endif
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
/* (none, for a game whose assets.c has no table of them) */
__attribute__((weak)) const unsigned char bb_tile_flags[256] = {0};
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
/* Eight pixels of the bitmap with the pen (BB_COPY: over cleared ones). */
static void draw_bits(unsigned int idx, unsigned char bits) {
  if (bb_pen_mode == BB_ERASE)
    bmp[idx] &= (unsigned char)~bits;
  else if (bb_pen_mode == BB_FLIP)
    bmp[idx] ^= bits;
  else
    bmp[idx] |= bits;
}
void bb_plot(int x, int y) {
  if (x < 0 || x >= 320 || y < 0 || y >= 200) return;
  draw_bits(((y >> 3) * 40 + (x >> 3)) * 8 + (y & 7), 0x80 >> (x & 7));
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
  bb_btext(cx, cy, bb_digits(n, digits, 1));
}
void bb_bscore(unsigned char cx, unsigned char cy, unsigned long n,
               unsigned char digits) {
  bb_btext(cx, cy, bb_digits(n, digits, 0));
}
/* Byte `cx` of the bitmap's row `y`, or -1 off the screen. */
static int byte_at(int cx, int y) {
  if (cx < 0 || cx >= 40 || y < 0 || y >= 200) return -1;
  return ((y >> 3) * 40 + cx) * 8 + (y & 7);
}
void bb_blit(int x, int y, const unsigned char *src, unsigned char wb,
             unsigned char h) {
  int row, b, at;
  for (row = 0; row < h; ++row)
    for (b = 0; b < wb; ++b, ++src) {
      if ((at = byte_at((x >> 3) + b, y + row)) < 0) continue;
      if (bb_pen_mode == BB_COPY) bmp[at] = 0;
      draw_bits((unsigned int)at, *src);
    }
}
void bb_grab(int x, int y, unsigned char *dst, unsigned char wb,
             unsigned char h) {
  int row, b, at;
  for (row = 0; row < h; ++row)
    for (b = 0; b < wb; ++b) {
      at = byte_at((x >> 3) + b, y + row);
      *dst++ = at < 0 ? 0 : bmp[at];
    }
}

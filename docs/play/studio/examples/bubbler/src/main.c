/* main.c - Bubbler for the C64 (blip-spec v1). */
#include "bubbler.h"

/* Studio Tuning knobs (512 sub-units per tile, 50 Hz) */
int jump = -298;
unsigned char gravity = 18;
unsigned char max_fall = 140;

unsigned char gstate, round_no, tick;
unsigned int cont_timer;
unsigned int catch_frames, angry_frames, skull_frames;
static unsigned int best_score;
static unsigned char clear_timer, room_had_monsters, sky;

/* How much harder than the first a round is, 0 to 4. */
static unsigned char round_step(unsigned char r) {
  return r > 4 ? 4 : r - 1;
}

unsigned char round_pace(unsigned char r) {
  return 80 + 4 * round_step(r);
}

void add_score(unsigned char p, unsigned int tens) {
  pscore[p] += tens;
  draw_hud();
}

static void draw_hearts(unsigned char x, unsigned char n, unsigned char room,
                        unsigned char color) {
  for (; room; --room, ++x) {
    bb_set_tile_col(x, 0, n ? TILE_HEART : 32, color);
    if (n) --n;
  }
}

void draw_hud(void) {
  bb_score(3, 0, pscore[0], 1, BB_WHITE);
  draw_hearts(10, phearts[0], 5, BB_RED);
  bb_text(27, 0, phat[0] ? "HAT" : "   ", BB_PINK);
  if (!pactive[1]) return;
  bb_text(32, 0, "P2", BB_CYAN);
  draw_hearts(35, phearts[1], 4, BB_CYAN);
}

static const unsigned char dark[MAX_ROUNDS] = {
  BB_BLUE,  BB_BLUE,     BB_BLUE,  BB_BROWN, BB_DARKGREY, BB_BLUE, BB_BLUE,
  BB_BROWN, BB_DARKGREY, BB_BROWN, BB_BLUE,  BB_BLUE,     BB_BLUE, BB_BLUE};
static const unsigned char light[MAX_ROUNDS] = {
  BB_PURPLE, BB_LIGHTBLUE, BB_LIGHTBLUE, BB_RED,   BB_GREEN,
  BB_PURPLE, BB_LIGHTBLUE, BB_PURPLE,    BB_GREEN, BB_ORANGE,
  BB_PURPLE, BB_PURPLE,    BB_LIGHTBLUE, BB_PURPLE};
static const unsigned char cushion[MAX_ROUNDS] = {
  BB_PINK,      BB_CYAN,      BB_CYAN, BB_YELLOW,     BB_LIGHTGREEN,
  BB_LIGHTBLUE, BB_CYAN,      BB_PINK, BB_LIGHTGREEN, BB_YELLOW,
  BB_PINK,      BB_LIGHTBLUE, BB_CYAN, BB_ORANGE};

static void start_round(void) {
  unsigned char r = round_no - 1, step = round_step(round_no);
  bubbles_clear();
  room_load();
  room_had_monsters = enemies_left();
  player_spawn(0);
  player_spawn(1);
  gstate = ST_PLAY;
  catch_frames = 500 - 25 * step;
  angry_frames = 3500 - 125 * step;
  skull_frames = 4750 - 175 * step;

  /* the dusk: two colours, dithered from one to the other down the room */
  sky = dark[r];
  bb_split_text(0, 0, BB_BLACK, BB_BLACK);
  bb_split_mc(1, 1, sky, BB_BLACK, light[r], cushion[r]);
  bb_split_mc(2, DUSK_ROW, light[r], BB_BLACK, sky, cushion[r]);
  bb_splits_on(3);
  bb_spr_all_hide();
  bb_text(0, 0, "                                        ", BB_BLACK);
  bb_set_tile_col(1, 0, TILE_COIN, BB_YELLOW);
  bb_text(17, 0, "ROUND", BB_LIGHTGREY);
  bb_num(23, 0, round_no, 2, BB_WHITE);
  draw_hud();
}

/* One dragon, on this round. */
static void start_game(void) {
  pactive[1] = 0;
  player_init(0);
  start_round();
}

/* A place in the room as a sprite's: 12 pixels a cell across, 8 down. */
static int __fastcall__ to_sx(int x) {
  unsigned int t = x + x + x;
  unsigned char half = t >> 8;
  return ((unsigned char)t & 0x80 ? half + half + 1 : half + half) - 2;
}

static int __fastcall__ to_sy(int y) {
  unsigned char hi = (unsigned int)y >> 8;
  unsigned char lo = (unsigned char)y;
  return ROOM_OY * 8 - 13 + (unsigned char)((hi << 2) | (lo >> 6));
}

static unsigned char slot; /* the next free sprite */

/* At bx_, by_. */
static void __fastcall__ put_sprite(unsigned char img) {
  bb_spr(slot++, img, to_sx(bx_), to_sy(by_));
}

static void tint(unsigned char color) {
  bb_spr_color(slot - 1, color);
}

static void render_dragon(unsigned char p) {
  unsigned char img;
  if (!pactive[p]) return;
  if (pinvul[p] & 4) {
    bb_spr_hide(slot++);
    return;
  }
  if (pdying[p])
    img = pdying[p] & 8 ? SPR_BUB_HURT : SPR_BUB_HURT_FLIP;
  else
    img = pleft[p] + (pblowcd[p] > BLOW_CD - 6 ? SPR_BUB_BLOW
                      : !pground[p]            ? SPR_BUB_JUMP
                      : pstep[p] & 8           ? SPR_BUB_WALK
                                               : SPR_BUB_STAND);
  if (!phat[p] && !pdying[p]) img += SPR_BARE_STAND - SPR_BUB_STAND;
  bx_ = px[p];
  by_ = py[p];
  put_sprite(img);
  if (p) tint(BB_CYAN);
}

/* Sprites go to those who matter most; monsters take turns if they must. All
 * but the dragons are so slow that every other frame will do. */
static void render_sprites(void) {
  static const unsigned char sweet_ink[5] = {0, BB_RED, BB_PINK, BB_YELLOW,
                                             BB_CYAN};
  static unsigned char odd;
  unsigned char i, n, kind, blink = tick & 4;
  slot = 0;
  render_dragon(0);
  render_dragon(1);
  odd ^= 1;
  if (odd) return;
  if (skull_on) {
    bx_ = skull_x;
    by_ = skull_y;
    put_sprite(SPR_GHOST);
    tint(blink ? BB_WHITE : BB_RED);
  }
  i = tick & 7;
  for (n = enemy_cap; n && slot < 8; --n, ++i) {
    while (i >= enemy_cap) i -= enemy_cap;
    kind = ekind[i];
    if (!kind) continue;
    bx_ = ex[i];
    by_ = ey[i];
    if (kind == E_HOP || kind == E_GHOST)
      put_sprite((kind == E_HOP ? SPR_BUNNY : SPR_GHOST) + (edir[i] < 0));
    else
      put_sprite(tick & 16 ? SPR_OWL : SPR_OWL_STEP);
    if (eangry[i])
      tint(blink ? BB_RED : BB_WHITE);
    else if (kind == E_CLEVER)
      tint(BB_YELLOW);
  }
  for (i = 0; i < bub_cap && slot < 8; ++i) {
    if (!bstate[i]) continue;
    bx_ = bx[i];
    by_ = by[i];
    put_sprite(bstate[i] != B_CAUGHT ? SPR_BUBBLE
               : tick & 16           ? SPR_TRAPPED
                                     : SPR_TRAPPED_WOBBLE);
    if (blink && bstate[i] == B_CAUGHT && btime[i] + 50 >= catch_frames)
      tint(BB_RED);
  }
  for (i = 0; sh_cnt && i < MAX_SHOTS && slot < 8; ++i) {
    if (!sh_on[i]) continue;
    bx_ = sh_x[i];
    by_ = sh_y[i];
    put_sprite(SPR_BUBBLE_POP);
    tint(sh_on[i] == SH_ROCK ? BB_ORANGE : BB_YELLOW);
  }
  for (i = 0; sw_cnt && i < MAX_SWEETS && slot < 8; ++i) {
    if (!sw_on[i]) continue;
    bx_ = sw_x[i];
    by_ = sw_y[i];
    put_sprite(SPR_CHERRY);
    tint(sweet_ink[sw_tier[i]]);
  }
  while (slot < 8) bb_spr_hide(slot++);
}

static void show_title(void) {
  static const unsigned char rainbow[7] = {BB_PINK, BB_YELLOW,    BB_LIGHTGREEN,
                                           BB_CYAN, BB_LIGHTBLUE, BB_PURPLE,
                                           BB_PINK};
  unsigned char x, y;
  bb_spr_all_hide();
  bb_room(ROOM_TITLE);
  bb_split_text(0, 0, BB_BLUE, BB_BLACK);
  bb_splits_on(1);
  for (x = 0; x < 27; ++x)
    for (y = 4; y < 8; ++y)
      if (bb_tile(6 + x, y) != TILE_TITLE_BUBBLE)
        bb_tile_color_at(6 + x, y, rainbow[x >> 2]);
  bb_music(SONG_THEME);
  if (pscore[0] > best_score) best_score = pscore[0];
  if (best_score) {
    bb_text(14, 2, "BEST", BB_YELLOW);
    bb_score(19, 2, best_score, 1, BB_WHITE);
  }
  gstate = ST_TITLE;
}

/* The two of them, hopping in turn on the title. */
static void title_dance(void) {
  unsigned char i, t, y;
  for (i = 0; i < 2; ++i) {
    t = (unsigned char)(bb_frames + (i ? 24 : 0)) % 48;
    y = 112;
    if (t < 24) y -= (unsigned char)(t * (24 - t)) >> 2;
    bb_spr(i, (t < 24 ? SPR_BUB_JUMP : SPR_BUB_STAND) + i, 116 + i * 64, y);
    if (i) bb_spr_color(1, BB_CYAN);
  }
}

/* The room is empty: a heart each, and a pause. */
static void clear_room(void) {
  unsigned char p;
  for (p = 0; p < 2; ++p)
    if (pactive[p] && phearts[p] < 7) ++phearts[p];
  clear_timer = CLEAR_FRAMES;
  gstate = ST_CLEAR;
  bb_sfx(SFX_CLEAR);
  draw_hud();
}

static void next_round(void) {
  bb_split(1, 1, sky,
           clear_timer <= CLEAR_FRAMES - 24 ? BB_BLACK
           : clear_timer & 4                ? BB_CYAN
                                            : BB_BLUE);
  if (--clear_timer) return;
  if (round_no < MAX_ROUNDS) {
    ++round_no;
    start_round();
  } else {
    gstate = ST_WON;
    bb_text(14, 12, "YOU   WIN!", BB_YELLOW);
  }
}

static void play(void) {
  room_update();
  player_update();
  if (gstate == ST_CONTINUE) {
    bb_text(14, 11, "GAME  OVER", BB_RED);
    bb_text(14, 13, "CONTINUE?", BB_YELLOW);
  } else {
    bubble_update();
    enemies_update();
    if (gstate == ST_CLEAR)
      next_round();
    else if (room_had_monsters && !enemies_left())
      clear_room();
  }
  render_sprites();
}

int main(void) {
  bb_init();
  show_title();
  for (;;) {
    bb_frame();
    tick = bb_frames;
    switch (gstate) {
    case ST_TITLE:
      bb_text(14, 18, tick & 32 ? "PRESS  FIRE" : "           ", BB_LIGHTGREEN);
      title_dance();
      if (!bb_btnp(BB_FIRE)) break;
      round_no = 1;
      start_game();
      break;
    case ST_CONTINUE:
      bb_num(25, 13, cont_timer / 50, 1, BB_WHITE);
      if (bb_btnp(BB_FIRE)) {
        start_game();
        bb_music(SONG_THEME);
      } else if (!--cont_timer) {
        show_title();
      }
      break;
    case ST_WON:
      if (bb_btnp(BB_FIRE)) show_title();
      break;
    default: /* ST_PLAY, ST_CLEAR */
      play();
    }
  }
}

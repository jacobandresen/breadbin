/* main.c - Bubbler for the C64 (blip-spec v1). */
#include "bubbler.h"
#include "bbpop.h"
#include "bbgame.h"
#include <string.h>

/* Studio Tuning knobs (512 sub-units per tile, 50 Hz) */
int jump = -298;
unsigned char gravity = 18;
unsigned char max_fall = 140;

unsigned char gstate, round_no, tick;
unsigned int cont_timer;
unsigned int catch_frames, angry_frames, skull_frames, hurry_frames;
static unsigned int best_score;
static unsigned char clear_timer, room_had_monsters, sky;

/* How much harder than the first a round is, 0 to 8. */
static unsigned char round_step(unsigned char r) {
  return r > 8 ? 8 : r - 1;
}

unsigned char round_pace(unsigned char r) {
  return (20 + round_step(r)) * bb_by_ai(15, 20, 23) / 4u;
}

void add_score(unsigned char p, unsigned int tens) {
  pscore[p] += tens;
  draw_hud();
}

void draw_hud(void) {
  bb_score(3, 0, pscore[0], 1, BB_LIGHTGREEN);
  bb_hearts(10, phearts[0], 0, 5, BB_RED);
  bb_text(27, 0, "BLIP", BB_GREY);
  memset(BB_COLOR + 27, BB_YELLOW, letters);
  if (!pactive[1]) return;
  bb_text(32, 0, "P2", BB_CYAN);
  bb_hearts(35, phearts[1], 0, 4, BB_CYAN);
}

static unsigned char
  chain_t; /* n CHAIN! stands where the round does for so long */

static void show_round(void) {
  bb_text(17, 0, "ROUND    ", BB_PINK);
  bb_small(23, 0, round_no, BB_PINK);
  chain_t = 0;
}

/* Nine letters in the bar, in the round's place, for a while */
void call_out(const char *s) {
  bb_text(17, 0, s, BB_YELLOW);
  chain_t = 100;
}

void call_chain(unsigned char n) {
  bb_text(17, 0, n > 9 ? "   CHAIN!" : "  CHAIN! ", BB_YELLOW);
  bb_small(17, 0, n, BB_YELLOW);
  chain_t = 75;
}

static unsigned char
  ready_t; /* the round's number and READY! stand so long, and all waits */

/* What the two words cover in the room is kept, and put `back`. */
static void ready_words(unsigned char back) {
  static unsigned char cells[16], inks[16];
  unsigned char i;
  unsigned int at = 9 * 40 + 16;
  for (i = 0; i < 16; ++i, ++at) {
    if (i == 8) at += 80 - 8;
    if (back) {
      BB_SCREEN[at] = cells[i];
      BB_COLOR[at] = inks[i];
    } else {
      cells[i] = BB_SCREEN[at];
      inks[i] = BB_COLOR[at];
    }
  }
  if (back) return;
  bb_text(16, 9, "ROUND   ", BB_YELLOW);
  bb_small(22, 9, round_no, BB_YELLOW);
}

static unsigned int
  sign_at[MAX_ENEMIES]; /* where a sign over a monster stands; 0: none */

static void start_round(void) {
  unsigned char step = round_step(round_no);
  bb_lights(0);
  bb_spr_all_hide();
  bubbles_clear();
  room_load();
  memset(sign_at, 0, sizeof sign_at);
  room_had_monsters = enemies_left();
  player_spawn(0);
  player_spawn(1);
  gstate = ST_PLAY;
  bb_hurry(0);
  bb_music(room_tune[round_no]);
  catch_frames = 500 - 19 * step;
  angry_frames = 3500 - 125 * step;
  skull_frames = 4750 - 175 * step;
  hurry_frames = 3500 - 125 * step;

  /* the dusk: two colours, dithered from one to the other down the room */
  sky = room_sky[round_no];
  bb_split_text(0, 0, BB_BLACK, BB_BLACK);
  bb_split_mc(1, 1, sky, BB_BLACK, room_horizon[round_no],
              room_ledges[round_no]);
  bb_split_mc(2, DUSK_ROW, room_horizon[round_no], BB_BLACK, sky,
              room_ledges[round_no]);
  bb_splits_on(3);
  bb_text(0, 0, "                                        ", BB_BLACK);
  bb_set_tile_col(1, 0, TILE_COIN, BB_YELLOW);
  show_round();
  draw_hud();
  ready_t = 90;
  ready_words(0);
  bb_lights(1);
}

/* One dragon, on this round. */
static void start_game(void) {
  pactive[1] = letters = 0;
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

void show_points(int x, int y, unsigned int tens, unsigned char color) {
  bb_pop(SPR_POINTS, to_sx(x) + 12, to_sy(y) + 6, tens * 10, 1, color);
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

/* What they are about stands over their heads, where the room is empty: whispering, a whistle or a start, a cheer, a sulk
 * or sleep. One of them is seen to in a frame. */
static void show_signs(void) {
  static const unsigned char by_act[] = {
    0, 0, 0, 0, 0, 26, /* Z */ 33, /* ! */ 0, 0, 0, TILE_HEART, TILE_HUFF};
  static unsigned char under[MAX_ENEMIES], ink[MAX_ENEMIES], i, sign;
  static unsigned int at;
  if (++i >= MAX_ENEMIES) i = 0;
  sign = eact[i] != ACT_GANG     ? by_act[eact[i]]
         : stage == PLAN_WHISPER ? TILE_HUSH
         : stage == PLAN_WHISTLE ? 33
                                 : 0;
  at = !sign || !ekind[i] || ey[i] < 2 * TILE
         ? 0
         : (unsigned int)(ROOM_OY - 2 + CELL(ey[i])) * 40 +
             ((unsigned int)(to_sx(ex[i]) + 12) >> 3);
  if (at && at == sign_at[i] && BB_SCREEN[at] == sign) return;
  if (sign_at[i]) {
    BB_SCREEN[sign_at[i]] = under[i];
    BB_COLOR[sign_at[i]] = ink[i];
    sign_at[i] = 0;
  }
  if (!at) return;
  under[i] = BB_SCREEN[at];
  ink[i] = BB_COLOR[at];
  if ((unsigned char)(under[i] - TILE_DUSK) > 3 && under[i] != 32) return;
  sign_at[i] = at;
  BB_SCREEN[at] = sign;
  BB_COLOR[at] = sign == TILE_HEART  ? BB_RED
                 : sign == 33        ? BB_YELLOW
                 : sign == TILE_HUSH ? BB_WHITE
                                     : BB_CYAN;
}

/* The bubbles in `state`. When more empty ones float than there are sprites
 * left the oldest is gone: none is ever there and not seen. */
static void __fastcall__ render_bubbles(unsigned char state) {
  static const unsigned char image[] = {SPR_BUBBLE, SPR_TRAPPED,
                                        SPR_TRAPPED_BUNNY, SPR_TRAPPED_GHOST,
                                        SPR_TRAPPED}; /* by kind */
  unsigned char i, kind, n = slot, oldest = 0;
  for (i = 0; i < bub_cap; ++i) {
    if (bstate[i] != state) continue;
    ++n;
    if (bstate[oldest] != state || btime[i] > btime[oldest]) oldest = i;
  }
  if (n > 8 && state == B_FLOAT) bstate[oldest] = B_NONE;
  for (i = 0; i < bub_cap && slot < 8; ++i) {
    if (bstate[i] != state) continue;
    bx_ = bx[i];
    by_ = by[i];
    kind = bmon[i];
    put_sprite(image[kind] + (kind && !(tick & 16)));
    if (tick & 4 && btime[i] + 50 >= catch_frames)
      tint(BB_RED);
    else if (kind == E_CLEVER)
      tint(BB_YELLOW);
  }
}

/* Sprites go to those who matter most: the bubble just blown, what can hurt,
 * what can be won, and last the empty bubbles; monsters take turns if they
 * must. All but the dragons are so slow that every other frame will do. */
static void render_sprites(void) {
  static const unsigned char letter_ink[4] = {BB_WHITE, BB_YELLOW,
                                              BB_LIGHTGREEN, BB_CYAN};
  static unsigned char odd;
  unsigned char i, n, kind, blink = tick & 4;
  show_signs();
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
  if (let_on && (let_rest > 75 || blink)) {
    bx_ = let_x;
    by_ = let_y;
    put_sprite(SPR_LETTER_B - 1 + let_on);
    tint(letter_ink[let_on - 1]);
  }
  for (i = 0; sh_cnt && i < MAX_SHOTS && slot < 8; ++i) {
    if (!sh_on[i]) continue;
    bx_ = sh_x[i];
    by_ = sh_y[i];
    put_sprite(SPR_BUBBLE_POP);
    tint(sh_on[i] == SH_ROCK ? BB_ORANGE : BB_YELLOW);
  }
  render_bubbles(B_FLY);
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
  render_bubbles(B_CAUGHT);
  for (i = 0; sw_cnt && i < MAX_SWEETS && slot < 8; ++i) {
    if (!sw_on[i]) continue;
    bx_ = sw_x[i];
    by_ = sw_y[i];
    put_sprite(SPR_BONBON - 1 + sw_tier[i]); /* to the cupcake, tier 4 */
    if (blink && !phat[0] && (sw_tier[i] > 1 || !bb_ai_level))
      tint(BB_WHITE); /* the hat is in it */
  }
  if (slot < 8 && bb_pop_show(slot, SPR_POINTS)) ++slot;
  render_bubbles(B_FLOAT);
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
  bb_hurry(0);
  bb_music(SONG_THEME);
  if (pscore[0] > best_score) best_score = pscore[0];
  bb_show_best(14, 2, best_score);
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

void hearts_for_all(void) {
  unsigned char p;
  for (p = 0; p < 2; ++p)
    if (pactive[p] && phearts[p] < 7) ++phearts[p];
}

/* The room is empty: a heart each, and a pause. */
static void clear_room(void) {
  hearts_for_all();
  clear_timer = CLEAR_FRAMES;
  gstate = ST_CLEAR;
  bb_sfx(SFX_CLEAR);
  draw_hud();
  if (treat)
    bb_text(12, 11, "SWEETS FOR ALL!", BB_WHITE);
  else
    bb_text(17, 11, "CLEAR!", BB_WHITE);
  call_out("+1 LIFE! ");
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
    clear_timer = 125; /* until fire counts */
    bb_text(12, 9, "ALL ROUNDS CLEAR!", BB_WHITE);
    bb_text(15, 11, "HAPPY  END", BB_YELLOW);
    best_score = bb_best(15, 13, pscore[0], best_score);
  }
}

static void play(void) {
  ++tick;
  if (ready_t) {
    if (--ready_t == 55) bb_text(17, 11, "READY!", BB_WHITE);
    if (!ready_t) ready_words(1);
    return;
  }
  if (chain_t && --chain_t == 0) show_round();
  room_update();
  player_update();
  if (gstate == ST_CONTINUE) {
    bb_text(14, 11, "GAME  OVER", BB_WHITE);
    best_score = bb_best(15, 12, pscore[0], best_score);
    bb_text(14, 13, "CONTINUE?", BB_YELLOW);
  } else {
    bubble_update();
    enemies_update();
    if (gstate == ST_CLEAR)
      next_round();
    else if (room_had_monsters && !enemies_left())
      clear_room();
  }
}

int main(void) {
  bb_init();
  show_title();
  for (;;) {
    bb_frame();
    switch (gstate) {
    case ST_TITLE:
      bb_ai_choice(23);
      bb_press_fire(18, BB_LIGHTGREEN);
      title_dance();
      if (!bb_btnp(BB_FIRE)) break;
      round_no = 1;
      start_game();
      break;
    case ST_CONTINUE:
      bb_num(25, 13, cont_timer / 50, 1, BB_WHITE);
      /* a press counts after 0.8 s: not one still meant for a bubble */
      if (cont_timer < CONT_FRAMES - 40 && bb_btnp(BB_FIRE)) {
        start_game();
      } else if (!--cont_timer) {
        show_title();
      }
      break;
    case ST_WON:
      if (clear_timer) {
        if (--clear_timer == 0) bb_text(14, 14, "PRESS  FIRE", BB_WHITE);
      } else if (bb_btnp(BB_FIRE)) {
        show_title();
      }
      break;
    default: /* ST_PLAY, ST_CLEAR */
      do play();
      while ((gstate == ST_PLAY || gstate == ST_CLEAR) && bb_again());
      render_sprites();
    }
  }
}

/* main.c - Bubbler for the C64 (blip-spec v1). */
#include "bubbler.h"

/* Studio Tuning knobs (512 sub-units per tile, 50 Hz) */
int jump = -298;
unsigned char gravity = 18;
unsigned char max_fall = 140;

unsigned char gstate;
unsigned char round_no;
unsigned char tick;
unsigned char room_had_monsters;
unsigned int clear_timer;
unsigned int cont_timer;
unsigned int best_score;
unsigned int cur_catch_frames, cur_angry_frames, cur_skull_frames;

static unsigned char sky, prev_slots;

static unsigned char round_step(unsigned char r) {
  if (r <= 1) return 0;
  if (r >= 5) return 4;
  return (unsigned char)(r - 1);
}

unsigned char round_pace(unsigned char r) {
  return (unsigned char)(80u + 4u * (unsigned int)round_step(r));
}

unsigned int round_catch_frames(unsigned char r) {
  return 500u - 25u * (unsigned int)round_step(r);
}

unsigned int round_angry_frames(unsigned char r) {
  return 3500u - 125u * (unsigned int)round_step(r);
}

unsigned int round_skull_frames(unsigned char r) {
  return 4750u - 175u * (unsigned int)round_step(r);
}

void add_score(unsigned char p, unsigned int tens) {
  pscore[p] += tens;
  draw_hud();
}

void draw_hud(void) {
  unsigned char i;
  bb_num(3, 0, pscore[0], 5, BB_WHITE);
  for (i = 0; i < 5; ++i) {
    bb_set_tile_col((unsigned char)(10 + i), 0,
                    i < phearts[0] ? TILE_HEART : 32,
                    i < phearts[0] ? BB_RED : BB_BLACK);
  }
  bb_text(27, 0, phat[0] ? "HAT" : "   ", BB_PINK);
  if (pactive[1]) {
    bb_text(32, 0, "P2", BB_CYAN);
    for (i = 0; i < 4; ++i) {
      bb_set_tile_col((unsigned char)(35 + i), 0,
                      i < phearts[1] ? TILE_HEART : 32,
                      i < phearts[1] ? BB_CYAN : BB_BLACK);
    }
  }
}

static void init_hud(void) {
  unsigned char i;
  for (i = 0; i < 40; ++i) {
    BB_SCREEN[i] = 32;
    BB_COLOR[i] = BB_BLACK;
  }
  bb_set_tile_col(1, 0, TILE_COIN, BB_YELLOW);
  bb_text(8, 0, "0", BB_WHITE);
  bb_text(17, 0, "ROUND", BB_LIGHTGREY);
  bb_num(23, 0, round_no, 2, BB_WHITE);
  draw_hud();
}

void start_round(void) {
  unsigned char mc1, mc2;
  bubbles_clear();
  room_load(round_no);
  room_had_monsters = enemies_left() ? 1 : 0;
  if (pactive[0]) player_spawn(0);
  if (pactive[1]) player_spawn(1);
  clear_timer = 0;
  gstate = ST_PLAY;
  cur_catch_frames = round_catch_frames(round_no);
  cur_angry_frames = round_angry_frames(round_no);
  cur_skull_frames = round_skull_frames(round_no);

  /* Deep blue outer cavern with soft purple inner glow on Round 1 */
  sky = (0x26a8u >> ((round_no - 1) % 14)) & 1 ? BB_PURPLE : BB_BLUE;
  mc1 = (sky == BB_BLUE) ? BB_PURPLE : BB_BLUE;
  mc2 = (round_no & 1) ? BB_PINK : BB_LIGHTBLUE;
  bb_colors(BB_BLACK, sky, mc1, mc2);
  bb_split(0, 0, BB_BLACK, BB_BLACK);
  bb_split_mc(1, 1, sky, BB_BLACK, mc1, mc2);
  bb_splits_on(2);
  prev_slots = 8;
  init_hud();
}

static int __fastcall__ to_sx(int x) {
  unsigned char hi = (unsigned char)((unsigned int)x >> 8);
  unsigned char lo = (unsigned char)x;
  return (ROOM_OX * 8 - 8) + (int)(unsigned char)((hi << 2) | (lo >> 6));
}

static int __fastcall__ to_sy(int y) {
  unsigned char hi = (unsigned char)((unsigned int)y >> 8);
  unsigned char lo = (unsigned char)y;
  return (ROOM_OY * 8 - 13) + (int)(unsigned char)((hi << 2) | (lo >> 6));
}

static void render_sprites(void) {
  unsigned char slot = 0, p, i, idx, img, col;

  for (p = 0; p < 2; ++p) {
    if (!pactive[p]) {
      if (p == 0) bb_spr_hide(0);
      continue;
    }
    if (pdying[p]) {
      img = (pdying[p] & 8) ? SPR_BUB_HURT : SPR_BUB_HURT_FLIP;
    } else if (pblowcd[p] > BLOW_CD - 6) {
      img = SPR_BUB_BLOW;
      if (pleft[p]) ++img;
    } else if (!pground[p]) {
      img = SPR_BUB_JUMP;
      if (pleft[p]) ++img;
    } else {
      img = (pstep[p] & 8) ? SPR_BUB_WALK : SPR_BUB_STAND;
      if (pleft[p]) ++img;
    }
    if (pinvul[p] && (pinvul[p] & 4)) {
      bb_spr_hide(slot);
    } else {
      bb_spr(slot, img, to_sx(px[p]), to_sy(py[p]));
      if (p == 1) bb_spr_color(slot, BB_CYAN);
    }
    ++slot;
  }

  if (skull_on && slot < 8) {
    bb_spr(slot, SPR_GHOST, to_sx(skull_x), to_sy(skull_y));
    bb_spr_color(slot, (tick & 4) ? BB_WHITE : BB_RED);
    ++slot;
  }

  if (enemy_cap) {
    idx = (unsigned char)(tick & 7);
    while (idx >= enemy_cap) idx -= enemy_cap;
    for (i = 0; i < enemy_cap && slot < 8; ++i) {
      if (ekind[idx] != E_NONE) {
        if (ekind[idx] == E_HOP) {
          img = SPR_BUNNY;
        } else if (ekind[idx] == E_GHOST) {
          img = SPR_GHOST;
        } else {
          img = (tick & 16) ? SPR_ROBOT : SPR_ROBOT_STEP;
        }
        if (edir[idx] < 0) ++img;
        bb_spr(slot, img, (int)esx[idx], (int)esy[idx]);
        if (eangry[idx]) {
          bb_spr_color(slot, (tick & 4) ? BB_RED : BB_WHITE);
        } else if (ekind[idx] == E_CLEVER) {
          bb_spr_color(slot, BB_YELLOW);
        }
        ++slot;
      }
      if (++idx >= enemy_cap) idx = 0;
    }
  }

  for (i = 0; i < bub_cap && slot < 8; ++i) {
    if (bstate[i] == B_NONE) continue;
    if (bstate[i] == B_CAUGHT) {
      img = (tick & 16) ? SPR_TRAPPED : SPR_TRAPPED_WOBBLE;
      bb_spr(slot, img, (int)bsx[i], (int)bsy[i]);
      if (btime[i] + 50 >= cur_catch_frames && (tick & 4)) {
        bb_spr_color(slot, BB_RED);
      }
    } else {
      bb_spr(slot, SPR_BUBBLE, (int)bsx[i], (int)bsy[i]);
    }
    ++slot;
  }

  if (sh_cnt) {
    for (i = 0; i < MAX_SHOTS && slot < 8; ++i) {
      if (sh_on[i] == SH_NONE) continue;
      bb_spr(slot, SPR_BUBBLE_POP, to_sx(sh_x[i]), to_sy(sh_y[i]));
      bb_spr_color(slot, sh_on[i] == SH_ROCK ? BB_ORANGE : BB_YELLOW);
      ++slot;
    }
  }

  if (sw_cnt) {
    for (i = 0; i < MAX_SWEETS && slot < 8; ++i) {
      if (!sw_on[i]) continue;
      bb_spr(slot, SPR_CHERRY, to_sx(sw_x[i]), to_sy(sw_y[i]));
      col = sw_tier[i] == 1   ? BB_RED
            : sw_tier[i] == 2 ? BB_PINK
            : sw_tier[i] == 3 ? BB_YELLOW
                              : BB_CYAN;
      bb_spr_color(slot, col);
      ++slot;
    }
  }

  {
    unsigned char lim = prev_slots;
    prev_slots = slot;
    while (slot < lim) {
      bb_spr_hide(slot);
      ++slot;
    }
  }
}

static void show_title(void) {
  bb_splits_clear();
  bb_colors(BB_BLACK, BB_BLACK, BB_DARKGREY, BB_LIGHTGREY);
  bb_spr_all_hide();
  bb_room(ROOM_TITLE);
  bb_music(SONG_THEME);
  if (best_score) {
    bb_text(14, 18, "BEST", BB_YELLOW);
    bb_num(19, 18, best_score, 5, BB_WHITE);
    bb_text(24, 18, "0", BB_WHITE);
  }
  gstate = ST_TITLE;
}

int main(void) {
  unsigned char p;

  bb_init();
  best_score = 0;
  player_god = 0;
  show_title();

  for (;;) {
    bb_frame();
    tick = (unsigned char)bb_frames;

    if (gstate == ST_TITLE) {
      bb_text(14, 21, (bb_frames & 32) ? "PRESS  FIRE" : "           ",
              BB_LIGHTGREEN);
      bb_spr(0, (bb_frames & 16) ? SPR_BUB_WALK : SPR_BUB_STAND, 148, 112);
      if (bb_btnp(BB_FIRE)) {
        round_no = 1;
        pactive[1] = 0;
        player_init(0);
        start_round();
      }
      continue;
    }

    if (gstate == ST_PLAY) {
      room_update();
      player_update();
      if (gstate != ST_PLAY) {
        if (gstate == ST_CONTINUE) {
          bb_text(14, 11, "GAME  OVER", BB_RED);
          bb_text(14, 13, "CONTINUE?", BB_YELLOW);
        }
        render_sprites();
        continue;
      }
      bubble_update();
      enemies_update();
      if (room_had_monsters && !enemies_left()) {
        for (p = 0; p < 2; ++p) {
          if (pactive[p] && phearts[p] < 7) ++phearts[p];
        }
        clear_timer = CLEAR_FRAMES;
        gstate = ST_CLEAR;
        bb_sfx(SFX_CLEAR);
        draw_hud();
      }
      render_sprites();
      continue;
    }

    if (gstate == ST_CLEAR) {
      room_update();
      player_update();
      bubble_update();
      enemies_update();
      if (clear_timer > CLEAR_FRAMES - 24) {
        bb_split(1, 1, sky, (clear_timer & 4) ? BB_CYAN : BB_BLUE);
      } else {
        bb_split(1, 1, sky, BB_BLACK);
      }
      if (clear_timer > 0) --clear_timer;
      if (clear_timer == 0) {
        if (round_no < MAX_ROUNDS) {
          ++round_no;
          start_round();
        } else {
          gstate = ST_WON;
          bb_text(14, 12, "YOU   WIN!", BB_YELLOW);
        }
      }
      render_sprites();
      continue;
    }

    if (gstate == ST_CONTINUE) {
      bb_num(25, 13, (unsigned int)(cont_timer / 50u), 1, BB_WHITE);
      if (bb_btnp(BB_FIRE)) {
        pactive[1] = 0;
        player_init(0);
        pscore[0] = 0;
        start_round();
        bb_music(SONG_THEME);
      } else {
        if (cont_timer > 0) --cont_timer;
        if (cont_timer == 0) {
          if (pscore[0] > best_score) best_score = pscore[0];
          show_title();
        }
      }
      continue;
    }

    if (gstate == ST_WON) {
      if (bb_btnp(BB_FIRE)) {
        if (pscore[0] > best_score) best_score = pscore[0];
        show_title();
      }
      continue;
    }
  }
}

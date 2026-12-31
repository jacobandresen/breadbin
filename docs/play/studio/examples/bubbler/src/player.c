/* player.c - one or two bubble dragons: run, jump, blow, hat and hearts. */
#include "bubbler.h"

int px[2], py[2], pvy[2];
unsigned char pleft[2], pground[2];
unsigned char pactive[2], phearts[2], phat[2];
unsigned char pinvul[2], pdying[2], pblowcd[2], pstep[2];
unsigned int pscore[2];

void player_spawn(unsigned char p) {
  px[p] = start_x[p];
  py[p] = start_y[p];
  pvy[p] = 0;
  pleft[p] = p;
  pground[p] = 1;
  pdying[p] = pblowcd[p] = pinvul[p] = 0;
}

void player_init(unsigned char p) {
  pactive[p] = phat[p] = 1;
  phearts[p] = 5;
  pscore[p] = 0;
  player_spawn(p);
}

void player_hit(unsigned char p) {
  if (pinvul[p] || pdying[p]) return;
  bb_sfx(SFX_OUCH);
  gang_over(ACT_CHEER);
  if (!phat[p]) {
    pdying[p] = DYING_FRAMES;
    return;
  }
  phat[p] = 0;
  pinvul[p] = HAT_INVULN;
  draw_hud();
}

/* A heart less; without one the dragon is out, and without dragons it is over. */
static void lose_heart(unsigned char p) {
  if (--phearts[p]) {
    player_spawn(p);
    phat[p] = 1;
    pinvul[p] = RESPAWN_INVULN;
  } else {
    pactive[p] = 0;
    if (!pactive[1 - p]) {
      gstate = ST_CONTINUE;
      cont_timer = CONT_FRAMES;
      bb_music(BB_STOP);
    }
  }
  draw_hud();
}

void player_update(void) {
  unsigned char p, now, was, cell, wet;
  int dx;

  /* the second one joins at any time */
  if (!pactive[1] && bb_join2()) {
    player_init(1);
    draw_hud();
  }
  for (p = 0; p < 2; ++p) {
    if (!pactive[p]) continue;
    if (pdying[p]) {
      if (--pdying[p] == 0) lose_heart(p);
      continue;
    }
    if (pinvul[p]) --pinvul[p];
    if (pblowcd[p]) --pblowcd[p];
    now = p ? bb_joy2_now : bb_joy1_now;
    was = p ? bb_joy2_was : bb_joy1_was;
    bx_ = px[p];
    by_ = py[p];
    bvy_ = pvy[p];
    cell = body_cell();
    wet = IN_WATER(cell);
    if (now & (BB_LEFT | BB_RIGHT)) {
      pleft[p] = now & BB_LEFT ? 1 : 0;
      dx = wet ? RUN_SPD * 7 / 8 : RUN_SPD;
      if (pleft[p]) dx = -dx;
      body_push(dx);
      ++pstep[p];
    }
    now &= ~was;
    if (now & BB_UP && pground[p]) {
      bvy_ = wet ? WATER_JUMP_VY : jump;
      bb_sfx(SFX_JUMP);
    }
    if (wet && !pground[p]) bvy_ += 2; /* the water pulls */
    body_fall();
    px[p] = bx_;
    py[p] = by_;
    pvy[p] = bvy_;
    pground[p] = bground_;
    if (now & BB_FIRE && !pblowcd[p]) {
      bubble_blow(p);
      pblowcd[p] = BLOW_CD;
    }
    if (pins_up() && body_cell() == C_PINS) player_hit(p);
  }
}

/* player.c - one or two bubble dragons: run, jump, blow, hat, hearts, invulnerability. */
#include "bubbler.h"

int px[2], py[2], pvy[2];
unsigned char pleft[2], pground[2], pslide[2];
unsigned char pactive[2], phearts[2], phat[2];
unsigned int pinvul[2], pdying[2], pblowcd[2];
unsigned char pstep[2];
unsigned int pscore[2];
unsigned char player_god;

void player_spawn(unsigned char p) {
  px[p] = (p == 0) ? p1_start_x : p2_start_x;
  py[p] = (p == 0) ? p1_start_y : p2_start_y;
  pvy[p] = 0;
  pleft[p] = (p == 1) ? 1 : 0;
  pground[p] = 1;
  pslide[p] = 0;
  pdying[p] = 0;
  pblowcd[p] = 0;
  pinvul[p] = 0;
}

void player_init(unsigned char p) {
  pactive[p] = 1;
  phearts[p] = 5;
  phat[p] = 1;
  pscore[p] = 0;
  pstep[p] = 0;
  player_spawn(p);
}

void player_hit(unsigned char p) {
  if (!pactive[p] || player_god || pinvul[p] || pdying[p]) return;
  if (phat[p]) {
    phat[p] = 0;
    pinvul[p] = HAT_INVULN;
    bb_sfx(SFX_OUCH);
    draw_hud();
  } else {
    pdying[p] = DYING_FRAMES;
    bb_sfx(SFX_OUCH);
  }
}

void player_update(void) {
  unsigned char p, pmax, btn, btnp, col, row;

  /* Second dragon may join at any time by pressing fire on port 2. */
  if (!pactive[1] && bb_btnp2(BB_FIRE)) {
    player_init(1);
    draw_hud();
  }

  pmax = pactive[1] ? 2 : 1;
  for (p = 0; p < pmax; ++p) {
    if (!pactive[p]) continue;

    if (pdying[p]) {
      --pdying[p];
      if (pdying[p] == 0) {
        if (phearts[p] > 0) --phearts[p];
        draw_hud();
        if (phearts[p] > 0) {
          player_spawn(p);
          phat[p] = 1;
          pinvul[p] = RESPAWN_INVULN;
          draw_hud();
        } else {
          pactive[p] = 0;
          if (!pactive[0] && !pactive[1]) {
            gstate = ST_CONTINUE;
            cont_timer = CONT_FRAMES;
            bb_music(BB_STOP);
          }
        }
      }
      continue;
    }

    if (pinvul[p]) --pinvul[p];
    if (pblowcd[p]) --pblowcd[p];

    btn = (p == 0) ? bb_joy1_now : bb_joy2_now;
    btnp = (p == 0) ? (unsigned char)(bb_joy1_now & ~bb_joy1_was)
                    : (unsigned char)(bb_joy2_now & ~bb_joy2_was);

    bx_ = px[p];
    by_ = py[p];
    bvy_ = pvy[p];

    if (btn & BB_LEFT) {
      pleft[p] = 1;
      if (!body_blocked(-RUN_SPD))
        bx_ -= RUN_SPD;
      else
        bx_ = 1 * TILE;
      ++pstep[p];
    } else if (btn & BB_RIGHT) {
      pleft[p] = 0;
      if (!body_blocked(RUN_SPD))
        bx_ += RUN_SPD;
      else
        bx_ = (ROOM_W - 2) * TILE;
      ++pstep[p];
    }

    if ((btnp & BB_UP) && pground[p]) {
      col = (unsigned char)((unsigned int)(bx_ + (TILE >> 1)) >> 8) >> 1;
      row = (unsigned char)((unsigned int)(by_ + (TILE >> 1)) >> 8) >> 1;
      bvy_ = room_is_water((int)col, (int)row) ? WATER_JUMP_VY : jump;
      bb_sfx(SFX_JUMP);
    }

    body_fall();
    px[p] = bx_;
    py[p] = by_;
    pvy[p] = bvy_;
    pground[p] = bground_;
    pslide[p] = bslide_;

    if ((btnp & BB_FIRE) && pblowcd[p] == 0) {
      bubble_blow(p);
      pblowcd[p] = BLOW_CD;
    }

    /* Pin trap hazard. */
    if (pin_timer >= PIN_UP_AT && pin_timer < PIN_DOWN_AT) {
      col = (unsigned char)((unsigned int)(bx_ + (TILE >> 1)) >> 8) >> 1;
      row = (unsigned char)((unsigned int)(by_ + (TILE >> 1)) >> 8) >> 1;
      if (row < ROOM_H && col < ROOM_W && room_grid[row][col] == C_PINS) {
        player_hit(p);
      }
    }
  }
}

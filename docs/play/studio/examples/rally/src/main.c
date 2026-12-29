/* Rally - table tennis for the C64 (1P vs CPU or 2P local).
 * Made with the Breadbin Studio.
 *
 *   1P vs CPU: either joystick up/down moves the left bat, fire serves
 *   2P local:  port 2 (P1) left bat, port 1 (P2) right bat
 *
 * The rules are blip's (blip-spec's rally.spec). First to 7 points wins. Every return speeds the ball up; hit near a
 * bat's ends for a sharper angle, or with a moving bat to bend the ball its way.
 *
 * The game is worked out on a court of 480 x 512 units, in 32nds of a unit, and drawn at 2/3 across and 3/8 down. */

#include <string.h>
#include "bb.h"
#include "assets.h"
#include "bbgame.h"

#define SLOT_LPAD    0
#define SLOT_RPAD    1
#define SLOT_BALL    2
#define SLOT_TRAIL   3
#define SLOT_HALO    4 /* round the ball */
#define SLOT_HIT     5 /* the light where a bat met the ball */

#define U(n)         ((n) * 32) /* units, in 32nds */
#define COURT_W      480
#define COURT_H      512
#define PAD_W        12
#define PAD_H        72
#define BALL_SZ      12
#define LPAD_X       28
#define RPAD_X       (COURT_W - LPAD_X - PAD_W)
#define PAD_TOP      U(2)
#define PAD_BOT      U(COURT_H - PAD_H - 2)
#define PAD_MID      U((COURT_H - PAD_H) / 2)
#define WIN_SCORE    7
#define COURT_Y      10 /* the court's top on the screen */
#define SCREEN_Y(y)  (COURT_Y + (y) / 86)

#define POINT_FRAMES 60
#define OVER_FRAMES  100

/* tuning knobs: drag these in the Studio's Tuning panel while the game plays (32nds of a unit a frame) */
unsigned char pad_speed = 192;
/* the computer's bat at each level of AI; half of it while the ball goes away */
unsigned char ai_speed[] = {93, 106, 131};

/* The ball's speed after so many returns: 275 units a second, 15 more each, up to 450. */
#define RETURNS_MAX 12
static const int speeds[RETURNS_MAX + 1] = {176, 186, 195, 205, 214, 224, 234,
                                            243, 253, 262, 272, 282, 288};

enum { SERVE, PLAY, POINT, OVER };

static int ly, ry;           /* tops of the bats */
static int lv, rv;           /* how far they moved this frame */
static int bx, by, bvx, bvy; /* the ball, and its way a frame */
static int
  ai_off; /* how far off its middle the computer means to meet the ball */
static unsigned char returns; /* since the serve */
static unsigned char lscore, rscore;
static unsigned char two_player;
static unsigned char serve_left; /* the next serve goes to the left bat */
static unsigned char state, pause_t, flash_t, flash_col;
static unsigned char hit_t; /* frames the light of a hit has left */

static void hud(void) {
  bb_num(14, 0, lscore, 1, BB_YELLOW);
  bb_text(15, 0, ":7", BB_YELLOW);
  bb_num(22, 0, rscore, 1, BB_YELLOW);
  bb_text(23, 0, ":7", BB_YELLOW);
}

/* The ball's way: `angle` in 256ths of a turn below straight across, at the speed of its returns. */
static void send(signed char angle, unsigned char left) {
  int v = speeds[returns];
  bvx = (int)((long)v * bb_cos((unsigned char)angle) / 127);
  bvy = (int)((long)v * bb_sin((unsigned char)angle) / 127);
  if (left) bvx = -bvx;
}

static void ready(void) {
  ly = ry = PAD_MID;
  bx = U((COURT_W - BALL_SZ) / 2);
  by = U((COURT_H - BALL_SZ) / 2);
  bvx = bvy = 0;
  returns = 0;
}

/* Up to 22 degrees either way. */
static void serve(void) {
  send((signed char)(bb_rnd() % 31) - 15, serve_left);
  state = PLAY;
}

static void start_match(void) {
  bb_room(ROOM_COURT);
  /* Two raster splits: the score line stays black while the court below it flashes. */
  bb_split_text(0, 0, BB_BLACK, BB_BLACK);
  bb_split(1, 1, BB_BLACK, BB_BLACK);
  bb_splits_on(2);
  bb_spr_size(SLOT_LPAD, 0, 1);
  bb_spr_size(SLOT_RPAD, 0, 1);
  bb_spr_size(SLOT_HIT, 1, 1);
  lscore = rscore = 0;
  flash_t = 0;
  serve_left = bb_rnd() & 1;
  hud();
  ready();
  state = SERVE;
}

static void title(void) {
  bb_splits_clear();
  bb_colors(BB_BLUE, BB_BLACK, BB_DARKGREY, BB_LIGHTGREY);
  bb_spr_all_hide();
  bb_spr_size(SLOT_LPAD, 0, 0);
  bb_spr_size(SLOT_RPAD, 0, 0);
  bb_room(ROOM_TITLE);
  bb_music(SONG_LOOPS);
  for (;;) {
    bb_frame();
    if (bb_btnp(BB_UP) || bb_btnp(BB_DOWN)) {
      two_player ^= 1;
      bb_sfx(SFX_HIT_L);
    }
    bb_text(13, 13, two_player ? "  1P VS CPU" : "> 1P VS CPU",
            two_player ? BB_GREY : BB_LIGHTGREEN);
    bb_text(13, 15, two_player ? "> 2P LOCAL " : "  2P LOCAL ",
            two_player ? BB_LIGHTGREEN : BB_GREY);
    bb_ai_choice(11);
    bb_press_fire(21, BB_WHITE);
    if (bb_btnp(BB_FIRE)) break;
  }
  bb_player_one();
}

/* A bat at `y` after a frame of `stick`. */
static int moved(int y, unsigned char stick) {
  if (stick & BB_UP) y -= pad_speed;
  if (stick & BB_DOWN) y += pad_speed;
  return bb_clamp(y, PAD_TOP, PAD_BOT);
}

static void move_pads(void) {
  int l0 = ly, r0 = ry;
  ly = moved(ly, two_player ? bb_joy1_now : bb_joy_now);
  if (two_player) ry = moved(ry, bb_joy2_now);
  lv = ly - l0;
  rv = ry - r0;
}

/* Where the ball will be when it gets to the computer's bat, off the rails and all. */
static int arrival(void) {
  int y = by + (U(RPAD_X - BALL_SZ) - bx) / bvx * bvy;
  if (y < 0) return -y;
  return y > U(COURT_H - BALL_SZ) ? 2 * U(COURT_H - BALL_SZ) - y : y;
}

/* Where on its bat the computer means to take the ball. The WICKED one sends it away from the player: a bat above the ball sends it
 * down. */
static void choose_spot(void) {
  if (bb_ai_level < BB_WICKED)
    ai_off = U((int)(bb_rnd() % 51) - 25);
  else {
    ai_off = U(11 + bb_rnd() % 22);
    if (ly < PAD_MID) ai_off = -ai_off;
  }
}

/* The computer goes for a ball that comes to it, and back to the middle while it goes away. The CHILL one only follows it. */
static void move_cpu(void) {
  int step = ai_speed[bb_ai_level], to = PAD_MID, r0 = ry;
  if (bvx <= 0)
    step /= 2;
  else
    to = (bb_ai_level ? arrival() : by) + U(BALL_SZ / 2 - PAD_H / 2) + ai_off;
  ry = bb_clamp(ry + bb_clamp(to - ry, -step, step), PAD_TOP, PAD_BOT);
  rv = ry - r0;
}

/* Does the ball touch a bat at pad_x, pad_y? */
static unsigned char meets(int pad_x, int pad_y) {
  return bx + U(BALL_SZ) >= pad_x && bx <= pad_x + U(PAD_W) &&
         by + U(BALL_SZ) >= pad_y && by <= pad_y + U(PAD_H);
}

/* A return: steeper (up to 31 degrees) toward the bat's ends, bent by a moving bat, and a little faster. */
static void bounce_pad(int py, int pv, unsigned char left) {
  int off, bend;
  py -= pv / 2; /* where the bat was, halfway through the frame */
  off =
    bb_clamp((by - py) / 32 + BALL_SZ / 2 - PAD_H / 2, -PAD_H / 2, PAD_H / 2);
  if (returns < RETURNS_MAX) ++returns;
  bend =
    10 - returns / 4; /* what a quarter of the bat's speed turns this ball by */
  if (!pv) bend = 0;
  if (pv < 0) bend = -bend;
  off = (off * 5 + (off < 0 ? -4 : 4)) / 8; /* 36 units is 22.4 of 256 */
  send((signed char)(off + bend), left);
}

static void draw(void) {
  int x = bx / 48, y = SCREEN_Y(by) - 2;
  static int tx, ty;
  bb_spr(SLOT_LPAD, SPR_PAD_L, LPAD_X * 2 / 3, SCREEN_Y(ly));
  bb_spr(SLOT_RPAD, SPR_PAD_R, RPAD_X * 2 / 3, SCREEN_Y(ry));
  /* Hardware sprite comet trail on fast volleys */
  if (state == PLAY && returns >= 4) {
    bb_spr(SLOT_TRAIL, SPR_BALL, tx, ty);
    bb_spr_color(SLOT_TRAIL, returns >= 8 ? BB_YELLOW : BB_LIGHTBLUE);
  } else {
    bb_spr_hide(SLOT_TRAIL);
  }
  if (state == OVER || state == POINT) {
    bb_spr_hide(SLOT_BALL);
    bb_spr_hide(SLOT_HALO);
  } else {
    bb_spr(SLOT_BALL, SPR_BALL, x, y);
    bb_spr(SLOT_HALO, SPR_HALO, x - 8, y - 6);
  }
  if (hit_t && !--hit_t) bb_spr_hide(SLOT_HIT);
  tx = x;
  ty = y;
}

/* The ball lights up the bat it meets. */
static void light(int x, unsigned char color) {
  bb_spr(SLOT_HIT, SPR_HIT, x, SCREEN_Y(by) - 19);
  bb_spr_color(SLOT_HIT, color);
  hit_t = 12;
}

/* POINT! on the net, or the net again. */
static void say_point(unsigned char on) {
  static unsigned char net[6], net_ink[6], said;
  unsigned char i;
  if (on && !said) {
    memcpy(net, BB_SCREEN + 12 * 40 + 17, 6);
    memcpy(net_ink, BB_COLOR + 12 * 40 + 17, 6);
    bb_text(17, 12, "POINT!", BB_YELLOW);
    said = 1;
  } else if (!on && said) {
    for (i = 0; i < 6; ++i) bb_set_tile_col(17 + i, 12, net[i], net_ink[i]);
    said = 0;
  }
}

static void point(unsigned char left) {
  if (left)
    ++lscore;
  else
    ++rscore;
  serve_left = !left; /* the loser receives */
  flash_col = left ? BB_LIGHTGREEN : BB_RED;
  flash_t = 10;
  hud();
  if (lscore < WIN_SCORE && rscore < WIN_SCORE) {
    bb_sfx(SFX_POINT);
    ready();
    state = POINT;
    pause_t = POINT_FRAMES;
    return;
  }
  state = OVER;
  pause_t = OVER_FRAMES;
  bb_sfx(SFX_WIN);
  bb_text(13, 12,
          left ? "PLAYER 1 WINS!"
               : (two_player ? "PLAYER 2 WINS!" : "  CPU  WINS!  "),
          BB_YELLOW);
  bb_text(14, 15, "PRESS  FIRE", BB_WHITE);
}

static void play(void) {
  move_pads();
  if (!two_player) move_cpu();
  bx += bvx;
  by += bvy;

  /* top and bottom rails: what went past comes back */
  if (by < 0) {
    by = -by;
    bvy = -bvy;
    bb_sfx(SFX_WALL);
  } else if (by > U(COURT_H - BALL_SZ)) {
    by = U(COURT_H - BALL_SZ) - (by - U(COURT_H - BALL_SZ));
    bvy = -bvy;
    bb_sfx(SFX_WALL);
  }

  if (bvx < 0 && meets(U(LPAD_X), ly)) {
    bx = U(LPAD_X + PAD_W);
    bounce_pad(ly, lv, 0);
    choose_spot();
    light(LPAD_X * 2 / 3 - 16, BB_BLUE);
    bb_sfx(SFX_HIT_L);
  } else if (bvx > 0 && meets(U(RPAD_X), ry)) {
    bx = U(RPAD_X - BALL_SZ);
    bounce_pad(ry, rv, 1);
    light(RPAD_X * 2 / 3 - 24, BB_RED);
    bb_sfx(SFX_HIT_R);
  }

  if (bx < -U(BALL_SZ))
    point(0);
  else if (bx > U(COURT_W))
    point(1);
}

int main(void) {
  bb_init();
  title();
  start_match();
  for (;;) {
    bb_frame();
    if (flash_t) {
      --flash_t;
      bb_split(1, 1, BB_BLACK, flash_t ? flash_col : BB_BLACK);
    }
    if (pause_t) --pause_t;
    if (state == PLAY)
      play();
    else if (state == SERVE) {
      move_pads();
      if (bb_btnp(0xff)) serve();
    } else if (state == POINT) {
      say_point(pause_t & 8);
      if (!pause_t) state = SERVE;
    } else if (!pause_t) {
      if (!two_player) bb_ai_choice(18);
      if (bb_btnp(BB_FIRE))
        start_match();
      else if (bb_btnp(BB_UP | BB_DOWN)) { /* another number of players */
        title();
        start_match();
      }
    }
    draw();
  }
}

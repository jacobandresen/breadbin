/* bubble.c - bubbles fly, catch, float up, drift together and pop in chains. */
#include "bubbler.h"
#include <string.h>

unsigned char bstate[MAX_BUBBLES], bub_cap, flyer;
int bx[MAX_BUBBLES], by[MAX_BUBBLES];
signed char bdir[MAX_BUBBLES];
unsigned int btime[MAX_BUBBLES];
unsigned char bmon[MAX_BUBBLES]; /* the kind of monster in it */

void bubbles_clear(void) {
  memset(bstate, B_NONE, sizeof bstate);
  bub_cap = 0;
  flyer = MAX_BUBBLES;
}

/* Returns which one it is; MAX_BUBBLES if there are that many already. */
unsigned char bubble_blow(unsigned char p) {
  unsigned char i;
  for (i = 0; i < MAX_BUBBLES; ++i) {
    if (bstate[i]) continue;
    bstate[i] = B_FLY;
    bx[i] = px[p];
    by[i] = py[p];
    bdir[i] = pleft[p] ? -1 : 1;
    btime[i] = 0;
    bmon[i] = E_NONE;
    if (i >= bub_cap) bub_cap = i + 1;
    bb_sfx(SFX_BLOW);
    break;
  }
  return i;
}

/* Dragon p pops bubble i, that those it touches, and so on. An empty one is
 * worth 10 points; the caught 1000, 2000, 4000 ... and a sweet each. */
static void bubble_pop(unsigned char i, unsigned char p) {
  static unsigned char popped[MAX_BUBBLES], n, at, j, empty, caught;
  static int first_x, first_y; /* where all the points rise from */
  unsigned int tens, all = 0;
  popped[0] = i;
  bstate[i] = B_NONE;
  empty = caught = 0;
  for (n = 1, at = 0; at < n; ++at) {
    i = popped[at];
    if (bmon[i]) {
      tens = 100u << (caught < 4 ? caught : 4);
      add_score(p, tens);
      if (!all) {
        first_x = bx[i];
        first_y = by[i];
      }
      all += tens;
      ++caught;
      sweet_add(bx[i], by[i], caught < 4 ? caught : 4);
    } else {
      ++empty;
    }
    for (j = 0; j < bub_cap; ++j) {
      if (bstate[j] < B_FLOAT || bb_abs(bx[j] - bx[i]) > TILE * 3 / 2 ||
          bb_abs(by[j] - by[i]) > TILE * 3 / 2)
        continue;
      popped[n++] = j;
      bstate[j] = B_NONE;
    }
  }
  if (all) show_points(first_x, first_y, all, BB_YELLOW);
  if (caught > 1) {
    call_chain(caught);
    letter_add(first_x);
  }
  if (empty) add_score(p, empty);
  bb_sfx(SFX_POP);
}

static unsigned char bi;

/* The first monster it meets on its way out is in it. */
static unsigned char bubble_catch(void) {
  static unsigned char i;
  for (i = 0; i < enemy_cap; ++i) {
    if (!ekind[i] || !NEAR_TILE(by_, ey[i]) || !NEAR_TILE(bx_, ex[i])) continue;
    bmon[bi] = ekind[i];
    bx[bi] = ex[i];
    by[bi] = ey[i];
    enemy_caught(i);
    bb_sfx(SFX_CATCH);
    return 1;
  }
  return 0;
}

static void bubble_fly(void) {
  unsigned char st = B_FLY;
  if (body_push(bdir[bi] > 0 ? BUB_FLY_SPD : -BUB_FLY_SPD) ||
      btime[bi] >= BUB_FLY_FRAMES)
    st = B_FLOAT;
  bx[bi] = bx_;
  if (sh_cnt && shot_stopped()) {
    st = B_NONE;
    bb_sfx(SFX_POP);
  } else if (bubble_catch()) {
    st = B_CAUGHT;
  }
  if (st != B_FLY) btime[bi] = 0;
  bstate[bi] = st;
}

static void bubble_float(void) {
  unsigned char i, caught = bstate[bi] == B_CAUGHT;
  i = body_cell();
  if (IN_WATER(i) && by_ < (ROOM_H - 2) * TILE) { /* down and out of it */
    by[bi] = by_ += BUB_WATER_DOWN;
    body_push(bi & 2 ? BUB_WATER_OUT : -BUB_WATER_OUT);
    bx[bi] = bx_;
  } else if (by_ > 2 * TILE) {
    by_ -= 2 * (caught ? BUB_RISE_CAUGHT : BUB_RISE_EMPTY);
    if (by_ < 2 * TILE) by_ = 2 * TILE;
    by[bi] = by_;
  } else {
    bx_ += bb_clamp(13 * TILE - bx_, -2 * BUB_DRIFT_SPD, 2 * BUB_DRIFT_SPD);
    bx[bi] = bx_;
  }
  if (sh_cnt && shot_stopped() && !caught) {
    bstate[bi] = B_NONE;
    bb_sfx(SFX_POP);
    return;
  }
  if (btime[bi] >= (caught ? catch_frames : BUB_EMPTY_LIFE)) {
    bstate[bi] = B_NONE;
    if (!caught) return;
    i = enemy_add(bmon[bi], bx_, by_);
    if (i < MAX_ENEMIES) eangry[i] = 1;
    return;
  }
  i = body_dragon();
  if (i == NOBODY) return;
  if (pvy[i] >= 0 && py[i] < by_ && (i ? bb_joy2_now : bb_joy1_now) & BB_UP) {
    pvy[i] = jump;
    bb_sfx(SFX_JUMP);
  }
  bubble_pop(bi, i);
}

/* Those that float go every second frame, twice as far: half of them in each. */
void bubble_update(void) {
  static unsigned char flies;
  flyer = MAX_BUBBLES;
  for (bi = 0; bi < bub_cap; ++bi) {
    if (!bstate[bi]) continue;
    flies = bstate[bi] == B_FLY;
    if (!flies && (bi ^ tick) & 1) continue;
    bx_ = bx[bi];
    by_ = by[bi];
    ++btime[bi];
    if (flies) {
      flyer = bi;
      bubble_fly();
    } else {
      ++btime[bi];
      bubble_float();
    }
  }
}

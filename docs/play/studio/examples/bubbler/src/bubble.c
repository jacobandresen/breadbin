/* bubble.c - blowing, flying, floating, catching, drifting, chain-popping, and bouncing. */
#include "bubbler.h"

unsigned char bstate[MAX_BUBBLES], bub_cap;
unsigned char bsx[MAX_BUBBLES], bsy[MAX_BUBBLES];
int bx[MAX_BUBBLES], by[MAX_BUBBLES];
signed char bdir[MAX_BUBBLES];
unsigned int btime[MAX_BUBBLES];
unsigned char bmon[MAX_BUBBLES];
unsigned char bowner[MAX_BUBBLES];

void bubbles_clear(void) {
  unsigned char i;
  for (i = 0; i < MAX_BUBBLES; ++i) {
    bstate[i] = B_NONE;
    bmon[i] = E_NONE;
  }
  bub_cap = 0;
}

unsigned char bubble_blow(unsigned char p) {
  unsigned char i;
  for (i = 0; i < MAX_BUBBLES; ++i) {
    if (bstate[i] != B_NONE) continue;
    bstate[i] = B_FLY;
    bx[i] = px[p];
    by[i] = py[p];
    bsx[i] = TO_SX_U8(px[p]);
    bsy[i] = TO_SY_U8(py[p]);
    bdir[i] = pleft[p] ? -1 : 1;
    btime[i] = 0;
    bmon[i] = E_NONE;
    bowner[i] = p;
    if (i + 1 > bub_cap) bub_cap = (unsigned char)(i + 1);
    bb_sfx(SFX_BLOW);
    return i;
  }
  return MAX_BUBBLES;
}

unsigned char bubble_spawn_float(int x, int y, unsigned char mon_kind) {
  unsigned char i;
  for (i = 0; i < MAX_BUBBLES; ++i) {
    if (bstate[i] != B_NONE) continue;
    bstate[i] = mon_kind ? B_CAUGHT : B_FLOAT;
    bx[i] = x;
    by[i] = y;
    bsx[i] = TO_SX_U8(x);
    bsy[i] = TO_SY_U8(y);
    bdir[i] = 0;
    btime[i] = 0;
    bmon[i] = mon_kind;
    bowner[i] = 0;
    if (i + 1 > bub_cap) bub_cap = (unsigned char)(i + 1);
    return i;
  }
  return MAX_BUBBLES;
}

void bubble_pop_chain(unsigned char idx, unsigned char p) {
  unsigned char q[MAX_BUBBLES];
  int cx[MAX_BUBBLES], cy[MAX_BUBBLES];
  unsigned char qh = 0, qt = 0;
  unsigned char empty_n = 0, caught_n = 0;
  unsigned char cur, j, k;
  unsigned int pts;

  if (idx >= MAX_BUBBLES || bstate[idx] == B_NONE) return;

  q[qt++] = idx;
  if (bstate[idx] == B_CAUGHT) {
    cx[caught_n] = bx[idx];
    cy[caught_n] = by[idx];
    ++caught_n;
  } else {
    ++empty_n;
  }
  bstate[idx] = B_NONE;

  while (qh < qt) {
    cur = q[qh++];
    for (j = 0; j < MAX_BUBBLES; ++j) {
      if (bstate[j] != B_FLOAT && bstate[j] != B_CAUGHT) continue;
      if (bb_abs(bx[j] - bx[cur]) <= (TILE + (TILE >> 1)) &&
          bb_abs(by[j] - by[cur]) <= (TILE + (TILE >> 1))) {
        q[qt++] = j;
        if (bstate[j] == B_CAUGHT) {
          cx[caught_n] = bx[j];
          cy[caught_n] = by[j];
          ++caught_n;
        } else {
          ++empty_n;
        }
        bstate[j] = B_NONE;
      }
    }
  }

  /* Score empty bubbles: 10 points (1 ten) each. */
  if (empty_n) add_score(p, empty_n);

  /* Score caught monsters: 1000, 2000, 4000, 8000, 16000, 16000... and drop sweets. */
  for (k = 0; k < caught_n; ++k) {
    pts = (unsigned int)(100u << (k < 4 ? k : 4));
    add_score(p, pts);
    sweet_add(cx[k], cy[k], (unsigned char)(k < 4 ? k + 1 : 4));
  }
  bb_sfx(SFX_POP);
}

static unsigned char bi, bm, bs;
static int bbx, bby;

void bubble_update(void) {
  unsigned char st;
  int spd, dx;

#ifdef BB_TEST
  bub_cap = MAX_BUBBLES;
  cur_catch_frames = round_catch_frames(round_no);
#endif
  for (bi = 0; bi < bub_cap; ++bi) {
    st = bstate[bi];
    if (st == B_NONE) continue;
    bbx = bx[bi];
    bby = by[bi];

    if (st == B_FLY) {
      bbx += bdir[bi] > 0 ? BUB_FLY_SPD : -BUB_FLY_SPD;
      if (bbx < 1 * TILE) {
        bbx = 1 * TILE;
        st = B_FLOAT;
        btime[bi] = 0;
      } else if (bbx > (ROOM_W - 2) * TILE) {
        bbx = (ROOM_W - 2) * TILE;
        st = B_FLOAT;
        btime[bi] = 0;
      }
      bx[bi] = bbx;
      bsx[bi] = TO_SX_U8(bbx);
      bstate[bi] = st;

      /* Bubble stops a shot. */
      if (sh_cnt) {
        for (bs = 0; bs < MAX_SHOTS; ++bs) {
          if (!sh_on[bs]) continue;
          if (NEAR_TILE(bby, sh_y[bs]) && NEAR_TILE(bbx, sh_x[bs])) {
            sh_on[bs] = SH_NONE;
            if (sh_cnt) --sh_cnt;
            bstate[bi] = B_NONE;
            bb_sfx(SFX_POP);
            break;
          }
        }
      }
      if (bstate[bi] == B_NONE) continue;

      /* Catch first monster met on the way out. */
#ifdef BB_TEST
      enemy_cap = MAX_ENEMIES;
#endif
      for (bm = 0; bm < enemy_cap; ++bm) {
        if (ekind[bm] == E_NONE) continue;
        if (NEAR_TILE(bby, ey[bm]) && NEAR_TILE(bbx, ex[bm])) {
          bstate[bi] = B_CAUGHT;
          bmon[bi] = ekind[bm];
          bx[bi] = ex[bm];
          by[bi] = ey[bm];
          bsx[bi] = esx[bm];
          bsy[bi] = esy[bm];
          btime[bi] = 0;
          enemy_on_caught(bm);
          bb_sfx(SFX_CATCH);
          break;
        }
      }
      if (bstate[bi] != B_FLY) continue;

      ++btime[bi];
      if (btime[bi] >= BUB_FLY_FRAMES) {
        bstate[bi] = B_FLOAT;
        btime[bi] = 0;
      }
      continue;
    }

    /* B_FLOAT or B_CAUGHT */
    spd = (st == B_CAUGHT) ? BUB_RISE_CAUGHT : BUB_RISE_EMPTY;
    if (bby > 2 * TILE) {
      bby -= spd;
      if (bby < 2 * TILE) bby = 2 * TILE;
      by[bi] = bby;
      bsy[bi] = TO_SY_U8(bby);
    } else {
      dx = 13 * TILE - bbx;
      if (dx > BUB_DRIFT_SPD)
        bbx += BUB_DRIFT_SPD;
      else if (dx < -BUB_DRIFT_SPD)
        bbx -= BUB_DRIFT_SPD;
      else
        bbx = 13 * TILE;
      bx[bi] = bbx;
      bsx[bi] = TO_SX_U8(bbx);
    }

    /* Floating bubble also stops a shot. */
    if (sh_cnt) {
      for (bs = 0; bs < MAX_SHOTS; ++bs) {
        if (!sh_on[bs]) continue;
        if (NEAR_TILE(bby, sh_y[bs]) && NEAR_TILE(bbx, sh_x[bs])) {
          sh_on[bs] = SH_NONE;
          if (sh_cnt) --sh_cnt;
          if (st == B_FLOAT) {
            bstate[bi] = B_NONE;
            bb_sfx(SFX_POP);
          }
          break;
        }
      }
    }
    if (bstate[bi] == B_NONE) continue;

    ++btime[bi];
    if (st == B_FLOAT) {
      if (btime[bi] >= BUB_EMPTY_LIFE) {
        bstate[bi] = B_NONE;
        continue;
      }
    } else {
      if (btime[bi] >= cur_catch_frames) {
        bm = enemy_add(bmon[bi], bbx, bby);
        if (bm < MAX_ENEMIES) eangry[bm] = 1;
        bstate[bi] = B_NONE;
        continue;
      }
    }

    /* Any touch by a dragon pops the bubble (and touching bubbles). */
    if (pactive[0] && !pdying[0] && NEAR_TILE(px[0], bbx) &&
        NEAR_TILE(py[0], bby)) {
      if (pvy[0] >= 0 && py[0] < bby && (bb_joy1_now & BB_UP)) {
        pvy[0] = jump;
        bb_sfx(SFX_JUMP);
      }
      bubble_pop_chain(bi, 0);
    } else if (pactive[1] && !pdying[1] && NEAR_TILE(px[1], bbx) &&
               NEAR_TILE(py[1], bby)) {
      if (pvy[1] >= 0 && py[1] < bby && (bb_joy2_now & BB_UP)) {
        pvy[1] = jump;
        bb_sfx(SFX_JUMP);
      }
      bubble_pop_chain(bi, 1);
    }
  }
}

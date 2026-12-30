/* Brawler's rules (blip-spec's brawler.spec) played on the game. */
#include <math.h>
#include "spec.h"
#include "game.h"

/* Saved measurements from the last action */
static int last_dmg;
static double last_hits_after;
static double last_open_after;
static double last_air_time;
static double last_crossed;
static int last_another_blow;
static int last_pushed_back;
static int last_second_underway;
static int last_p1_was_left;
static int other_bolt_pending;
static double parry_delay;
static int parry_pending;
static unsigned char opp_guard_joy;
static int opp_hurt_flag;
static unsigned int opp_hp_start;
static int ease_before_think;
static int ease_before_guard;

static unsigned char thinks; /* the other does what it wants */
static int reeled, aloft;    /* frames, since the last blow began */
static unsigned char was_hit, had;

static void keep_ai_quiet(void) {
  was_hit |= fhp[0] < had;
  had = fhp[0];
  reeled += fst[1] == ST_HURT;
  aloft += fy[0] != FLOOR_SUB;
  if (thinks) return;
  ai_timer = 255;
  ai_joy = opp_guard_joy;
}

static void step_n(int n) {
  while (n-- > 0) {
    if (mode != MODE_VS) keep_ai_quiet();
    frames(1);
  }
}

void spec_wait(double secs) {
  int n = (int)lround(secs * 50.0);
  while (n-- > 0) {
    if (mode != MODE_VS) keep_ai_quiet();
    frames(1);
  }
}

#define HEIGHT 84 /* Ryuka's, in pixels */

/* Position P1 and P2 at default melee reach (44 pixels: inside reach, outside throw range). */
#define MELEE 704
static void place_default(void) {
  fx[0] = STAGE_LEFT + (STAGE_W - MELEE) / 2;
  fx[1] = fx[0] + MELEE;
  fy[0] = fy[1] = FLOOR_SUB;
  facing[0] = 0;
  facing[1] = 1;
}

/* From the title, FIRE for the 1P ladder and FIRE for Ryuka (vs Brutus). */
void spec_play(void) {
  tap(1, BB_FIRE);
  tap(1, BB_FIRE);
}

void spec_start(void) {
  last_dmg = 0;
  last_hits_after = 0;
  last_open_after = 0;
  last_air_time = 0;
  last_crossed = 0;
  last_another_blow = 0;
  last_pushed_back = 0;
  last_second_underway = 0;
  last_p1_was_left = 1;
  other_bolt_pending = 0;
  parry_delay = 0;
  parry_pending = 0;
  opp_guard_joy = thinks = was_hit = had = 0;
  opp_hurt_flag = 0;
  ease_before_think = 0;
  ease_before_guard = 0;

  spec_play();
  /* Skip the bow into active fighting */
  gstate = GS_FIGHT;
  gtimer = 0;
  place_default();
  keep_ai_quiet();
  opp_hp_start = fhp[1];
  frames(1);
}

static void set_fighter(unsigned char id) {
  fid[0] = id;
  build_ladder(id);
  fid[1] = (id == F_BRUTUS) ? F_RYUKA : F_BRUTUS;
  start_round();
  gstate = GS_FIGHT;
  gtimer = 0;
  place_default();
  opp_guard_joy = 0;
  keep_ai_quiet();
  opp_hp_start = fhp[1];
}

/* Measure an attack from P1: startup, recovery on miss, and damage dealt. */
static void do_attack_bits(unsigned char bits) {
  unsigned int hp_before = fhp[1];
  int x0_before = fx[0];
  int hit_frame = -1;
  int total = 0;
  int n;
  unsigned char atk_id;

  last_p1_was_left = (fx[0] <= fx[1]);
  blows_landed[0] = reeled = aloft = 0;

  hold(1, bits);
  keep_ai_quiet();
  frames(1);
  hold(1, 0);

  atk_id = fatk[0];
  if (other_bolt_pending) {
    other_bolt_pending = 0;
    start_attack(1, ATK_TRICK1, 0);
  }

  for (n = 1; n <= 120; ++n) {
    if (fhp[1] != hp_before && hit_frame < 0) hit_frame = n;
    if ((gstate != GS_FIGHT && gstate != GS_BONUS) ||
        (fst[0] == ST_IDLE && !fbon[0] && !fbon[1] && fy[0] == FLOOR_SUB)) {
      total = n;
      break;
    }
    keep_ai_quiet();
    frames(1);
  }
  if (total == 0) total = 120;

  last_dmg = (int)hp_before - (int)fhp[1];
  if (fhp[1] < opp_hp_start) opp_hurt_flag = 1;
  last_hits_after = atk_startup[atk_id] / 50.0;
  last_open_after = (atk_recovery[atk_id] + 2) / 50.0;
  last_pushed_back = (fx[0] < x0_before);
  last_air_time = aloft / 50.0;
  last_crossed = (double)bb_abs(fx[0] - x0_before) / STAGE_W;
}

static void do_motion_trick(int which) {
  unsigned char fwd = facing[0] ? BB_LEFT : BB_RIGHT;
  unsigned char back = facing[0] ? BB_RIGHT : BB_LEFT;
  unsigned int hp_before = fhp[1];
  int n;

  last_p1_was_left = (fx[0] <= fx[1]);
  blows_landed[0] = 0;

  if (which == 1) {
    hold(1, BB_DOWN);
    keep_ai_quiet();
    frames(2);
    hold(1, fwd);
    keep_ai_quiet();
    frames(2);
    hold(1, fwd | BTN_PUNCH);
    keep_ai_quiet();
    frames(1);
    hold(1, 0);
  } else if (which == 2) {
    hold(1, BB_DOWN);
    keep_ai_quiet();
    frames(2);
    hold(1, back);
    keep_ai_quiet();
    frames(2);
    hold(1, back | BTN_KICK);
    keep_ai_quiet();
    frames(1);
    hold(1, 0);
  } else {
    hold(1, back);
    keep_ai_quiet();
    frames(2);
    hold(1, BB_DOWN);
    keep_ai_quiet();
    frames(2);
    hold(1, fwd);
    keep_ai_quiet();
    frames(2);
    hold(1, fwd | BTN_KICK);
    keep_ai_quiet();
    frames(1);
    hold(1, 0);
  }

  if (other_bolt_pending) {
    other_bolt_pending = 0;
    start_attack(1, ATK_TRICK1, 0);
  }

  /* If it's a counter, stop immediately so the next step can throw opponent's blow into it */
  if (fst[0] == ST_COUNTER) {
    last_dmg = 0;
    return;
  }

  for (n = 0; n < 120; ++n) {
    if (gstate != GS_FIGHT ||
        (fst[0] == ST_IDLE && !fbon[0] && !fbon[1] && fy[0] == FLOOR_SUB))
      break;
    keep_ai_quiet();
    frames(1);
  }
  last_dmg = (int)hp_before - (int)fhp[1];
  if (fhp[1] < opp_hp_start) opp_hurt_flag = 1;
}

static void do_run(const char *seq) {
  int i;
  unsigned int hp_before = fhp[1];
  for (i = 0; seq[i]; ++i) {
    unsigned char btn = (seq[i] == 'P') ? BTN_PUNCH : BTN_KICK;
    hold(1, btn);
    keep_ai_quiet();
    frames(1);
    hold(1, 0);
    while (fst[0] == ST_ATK) {
      keep_ai_quiet();
      frames(1);
    }
  }
  last_dmg = (int)hp_before - (int)fhp[1];
}

static void do_own_combo(void) {
  unsigned char c = roster[fid[0]].combo;
  char seq[4];
  seq[0] = ((c & 3) == CB_P) ? 'P' : 'K';
  seq[1] = (((c >> 2) & 3) == CB_P) ? 'P' : 'K';
  seq[2] = (((c >> 4) & 3) == CB_P) ? 'P' : 'K';
  seq[3] = 0;
  do_run(seq);
}

static void do_jump_attack(unsigned char btn) {
  unsigned int hp_before = fhp[1];
  int n;
  hold(1, BB_UP);
  keep_ai_quiet();
  frames(1);
  hold(1, 0);
  for (n = 0; n < 12; ++n) {
    keep_ai_quiet();
    frames(1);
  }
  hold(1, btn);
  keep_ai_quiet();
  frames(1);
  hold(1, 0);
  for (n = 0; n < 60; ++n) {
    if (fy[0] == FLOOR_SUB && fst[0] == ST_IDLE) break;
    keep_ai_quiet();
    frames(1);
  }
  last_dmg = (int)hp_before - (int)fhp[1];
}

int spec_given(const char *words, double v) {
  int n = (int)lround(v);
  if (IS("a new round")) {
    start_round();
    opp_guard_joy = 0;
    keep_ai_quiet();
  } else if (IS("distance") || IS("close") || IS("a step apart")) {
    int d = IS("close")          ? nearest() * 16
            : IS("a step apart") ? HEIGHT * 16 * 3 / 5
                                 : (int)lround(v * STAGE_W);
    fx[0] = STAGE_LEFT + 320;
    fx[1] = fx[0] + d;
    if (fx[1] > STAGE_RIGHT) {
      fx[1] = STAGE_RIGHT;
      fx[0] = fx[1] - d;
    }
    facing[0] = 0;
    facing[1] = 1;
  } else if (IS("other thinks")) {
    thinks = 1;
    ai_timer = 1;
  } else if (IS("nobody near") || IS("other far away")) {
    fx[0] = STAGE_LEFT + 160;
    fx[1] = STAGE_RIGHT - 160;
  } else if (IS("other guards standing")) {
    opp_guard_joy = BB_RIGHT;
    fst[1] = ST_GUARD;
    keep_ai_quiet();
  } else if (IS("other guards crouching")) {
    opp_guard_joy = BB_RIGHT | BB_DOWN;
    fst[1] = ST_LGUARD;
    keep_ai_quiet();
  } else if (IS("other does not guard") || IS("other does nothing")) {
    opp_guard_joy = 0;
    fst[1] = ST_IDLE;
    keep_ai_quiet();
  } else if (IS("other crouches")) {
    opp_guard_joy = BB_DOWN;
    fst[1] = ST_CROUCH;
    keep_ai_quiet();
  } else if (IS("other is in the air")) {
    fy[1] = FLOOR_SUB - 480;
    fvy[1] = -20;
  } else if (IS("other against the wall")) {
    fx[1] = STAGE_RIGHT;
    fx[0] = STAGE_RIGHT - MELEE;
    facing[0] = 0;
    facing[1] = 1;
  } else if (IS("other has taken blows in a row")) {
    combo_hits[1] = (unsigned char)n;
  } else if (IS("Ryuka"))
    set_fighter(F_RYUKA);
  else if (IS("Brutus"))
    set_fighter(F_BRUTUS);
  else if (IS("Kestrel"))
    set_fighter(F_KESTREL);
  else if (IS("Giotto"))
    set_fighter(F_GIOTTO);
  else if (IS("Webber"))
    set_fighter(F_WEBBER);
  else if (IS("Gamma"))
    set_fighter(F_GAMMA);
  else if (IS("Zenith"))
    set_fighter(F_ZENITH);
  else if (IS("Jade"))
    set_fighter(F_JADE);
  else if (IS("Regent"))
    set_fighter(F_REGENT);
  else if (IS("Kite"))
    set_fighter(F_KITE);
  else if (IS("Aurelia"))
    set_fighter(F_AURELIA);
  else if (IS("Mack"))
    set_fighter(F_MACK);
  else if (IS("Drake"))
    set_fighter(F_DRAKE);
  else if (IS("Lancer"))
    set_fighter(F_LANCER);
  else if (IS("other is in the middle of a blow")) {
    fst[1] = ST_ATK;
    fatk[1] = ATK_HKICK;
    ftimer[1] = 40;
    fatk_age[1] = 0;
    fhit[1] = 1; /* won't interrupt P1 */
  } else if (IS("health")) {
    fhp[0] = (unsigned int)n;
  } else if (IS("other health")) {
    fhp[1] = (unsigned int)n;
    opp_hp_start = fhp[1];
  } else if (IS("other has lately lost")) {
    recent_dmg[1] = (unsigned int)n;
    recent_dec[1] = 0;
  } else if (IS("other has been dizzy")) {
    been_dizzy[1] = (unsigned char)(n != 0);
  } else if (IS("other throws a bolt too")) {
    other_bolt_pending = 1;
    fid[1] = F_RYUKA;
    fhp[1] = roster[F_RYUKA].hp;
  } else if (IS("against Zenith")) {
    fid[1] = F_ZENITH;
    fhp[1] = roster[F_ZENITH].hp;
    opp_hp_start = fhp[1];
  } else if (IS("seconds left")) {
    round_timer = (unsigned int)lround(v * 50.0);
  } else if (IS("round has had its first blow")) {
    first_blow = (unsigned char)(n != 0);
  } else if (IS("fight")) {
    bout = (unsigned char)(n - 1);
    fid[1] = ladder[bout];
    fhp[1] = roster[fid[1]].hp;
    opp_hp_start = fhp[1];
  } else if (IS("rounds won")) {
    rounds_won = (unsigned char)n;
  } else if (IS("rounds lost")) {
    rounds_lost = (unsigned char)n;
  } else if (IS("points")) {
    points = (unsigned int)lround(v / 10);
  } else if (IS("training")) {
    mode = MODE_TRAIN;
    train_done = 0;
    train_end_t = 0;
    start_fight();
    gstate = GS_FIGHT;
    gtimer = 0;
    place_default();
  } else if (IS("spirit")) {
    spirit[0] = (unsigned char)n;
  } else if (IS("last blow was a low punch")) {
    last_blow[0] = ATK_LPUNCH;
  } else if (IS("last blow was a low kick")) {
    last_blow[0] = ATK_LKICK;
  } else if (IS("survival")) {
    mode = MODE_SURVIVE;
    start_ladder();
    start_fight();
    gstate = GS_FIGHT;
    gtimer = 0;
    place_default();
  } else if (IS("two players")) {
    mode = MODE_VS;
    enter_select();
    fid[0] = F_RYUKA;
    fid[1] = F_BRUTUS;
  } else
    return 0;
  return 1;
}

int spec_when(const char *words, double v) {
  int n = (int)lround(v);
  if (IS("low punch at once")) {
    tap(1, BTN_PUNCH);
  } else if (IS("low punch")) {
    do_attack_bits(BTN_PUNCH);
  } else if (IS("low kick")) {
    do_attack_bits(BTN_KICK);
  } else if (IS("high punch")) {
    do_attack_bits(BB_UP | BTN_PUNCH);
  } else if (IS("high kick")) {
    do_attack_bits(BB_UP | BTN_KICK);
  } else if (IS("sweep")) {
    do_attack_bits(BB_DOWN | BTN_KICK);
  } else if (IS("uppercut")) {
    do_attack_bits(BB_UP | (facing[0] ? BB_LEFT : BB_RIGHT) | BTN_PUNCH);
  } else if (IS("uppercut and a low kick on the way down")) {
    int k;
    blows_landed[0] = 0;
    hold(1, BB_UP | BB_RIGHT | BTN_PUNCH);
    for (k = 0; k < 90 && blows_landed[0] < 2; ++k) {
      keep_ai_quiet();
      frames(1);
      hold(1, fst[0] == ST_IDLE && fvy[1] > 0 ? BTN_KICK : 0);
    }
  } else if (IS("throw")) {
    /* Move into throw range if currently at default melee distance */
    if (bb_abs(fx[0] - fx[1]) > (nearest() + throw_reach) * 16)
      fx[0] = fx[1] - nearest() * 16;
    do_attack_bits(BTN_PUNCH);
  } else if (IS("jump punch")) {
    do_jump_attack(BTN_PUNCH);
  } else if (IS("jump kick")) {
    do_jump_attack(BTN_KICK);
  } else if (IS("flying kick")) {
    do_attack_bits((facing[0] ? BB_LEFT : BB_RIGHT) | BTN_KICK);
  } else if (IS("jump toward")) {
    last_p1_was_left = fx[0] <= fx[1];
    hold(1, BB_UP | (facing[0] ? BB_LEFT : BB_RIGHT));
    step_n(1);
    hold(1, 0);
    step_n(60);
  } else if (IS("jump and hold toward")) {
    int x0 = fx[0], air = 0;
    hold(1, BB_UP);
    keep_ai_quiet();
    frames(1);
    hold(1, facing[0] ? BB_LEFT : BB_RIGHT);
    while (air < 100) {
      keep_ai_quiet();
      frames(1);
      ++air;
      if (fy[0] == FLOOR_SUB) break;
    }
    hold(1, 0);
    last_air_time = air / 50.0;
    last_crossed = (double)bb_abs(fx[0] - x0) / STAGE_W;
  } else if (IS("high kick with a low punch this long before its end")) {
    int before = (int)lround(v * 50.0);
    int left, k;
    hold(1, BB_UP | BTN_KICK);
    keep_ai_quiet();
    frames(1);
    hold(1, 0);
    while (ftimer[0] > before && fst[0] == ST_ATK) {
      keep_ai_quiet();
      frames(1);
    }
    hold(1, BTN_PUNCH);
    keep_ai_quiet();
    frames(1);
    hold(1, 0);
    /* Run remaining frames of the high kick */
    left = ftimer[0] + 1;
    for (k = 0; k < left; ++k) {
      keep_ai_quiet();
      frames(1);
    }
    last_another_blow = (fst[0] == ST_ATK && fatk[0] == ATK_LPUNCH);
  } else if (IS("tap toward this long before the blow")) {
    parry_delay = v;
    parry_pending = 1;
  } else if (IS("other's high kick lands")) {
    unsigned int opp_hp_before = fhp[1];
    int su = atk_startup[ATK_HKICK];
    int delay_f = (int)lround(parry_delay * 50.0);
    int tap_at = su - delay_f;
    int k;
    start_attack(1, ATK_HKICK, 0);
    for (k = 0; k < su + 3; ++k) {
      if (parry_pending && k == tap_at) {
        hold(1, facing[0] ? BB_LEFT : BB_RIGHT);
        keep_ai_quiet();
        frames(1);
        hold(1, 0);
        parry_pending = 0;
        continue;
      }
      keep_ai_quiet();
      frames(1);
    }
    parry_pending = 0;
    last_dmg = (int)opp_hp_before - (int)fhp[1];
  } else if (IS("walk away")) {
    if (v > 0) {
      int x0 = fx[0];
      hold(1, facing[0] ? BB_RIGHT : BB_LEFT);
      step_n((int)lround(v * 50.0));
      hold(1, 0);
      last_crossed = (double)bb_abs(fx[0] - x0) / STAGE_W;
    }
  } else if (IS("walk toward")) {
    if (v > 0) {
      int x0;
      if (fx[1] - fx[0] ==
          MELEE) { /* nobody said where they stand: with room to walk */
        fx[0] = STAGE_LEFT + 160;
        fx[1] = STAGE_RIGHT;
      }
      x0 = fx[0];
      facing[0] = 0;
      facing[1] = 1;
      hold(1, BB_RIGHT);
      step_n((int)lround(v * 50.0));
      hold(1, 0);
      last_crossed = (double)bb_abs(fx[0] - x0) / STAGE_W;
    }
  } else if (IS("low punch and at once a high kick")) {
    int su = atk_startup[ATK_LPUNCH];
    hold(1, BTN_PUNCH);
    keep_ai_quiet();
    frames(1);
    hold(1, 0);
    step_n(su); /* right when low punch connects */
    hold(1, BB_UP | BTN_KICK);
    keep_ai_quiet();
    frames(1);
    hold(1, 0);
    last_second_underway = (fst[0] == ST_ATK && fatk[0] == ATK_HKICK);
  } else if (IS("punch punch"))
    do_run("PP");
  else if (IS("punch punch punch"))
    do_run("PPP");
  else if (IS("kick kick"))
    do_run("KK");
  else if (IS("kick kick kick"))
    do_run("KKK");
  else if (IS("own combo"))
    do_own_combo();
  else if (IS("stick down toward punch"))
    do_motion_trick(1);
  else if (IS("stick down back kick"))
    do_motion_trick(2);
  else if (IS("stick back down toward kick"))
    do_motion_trick(3);
  else if (IS("strong trick 1"))
    do_motion_trick(1);
  else if (IS("strong trick 2"))
    do_motion_trick(2);
  else if (IS("strong trick 3"))
    do_motion_trick(3);
  else if (IS("weak trick"))
    do_attack_bits(BTN_PUNCH | BTN_KICK);
  else if (IS("guard standing") || IS("guard crouching")) {
    for (n = (int)lround(v * 50.0); n > 0; --n) {
      hold(1, BACK(0) | (IS("guard crouching") ? BB_DOWN : 0));
      step_n(1);
    }
    hold(1, 0);
  } else if (IS("do nothing"))
    step_n(10);
  else if (IS("other's first trick lands")) {
    int k;
    start_attack(1, ATK_TRICK1, 0);
    for (k = 0; k < 40; ++k) {
      if (fst[1] == ST_IDLE && !fbon[1]) break;
      keep_ai_quiet();
      frames(1);
    }
  } else if (IS("eat the fruit")) {
    fx[0] = FRUIT_X;
    fy[0] = FLOOR_SUB;
    step_n(2);
  } else if (IS("lose the fight")) {
    if (gstate == GS_BOW) {
      gstate = GS_FIGHT;
      gtimer = 0;
    }
    ease_before_think = ai_think_frames(bout);
    ease_before_guard = ai_guard_pct(1);
    rounds_lost = 1;
    fhp[0] = 0;
    step_n(115); /* finish round + 2.2s banner -> GS_CONTINUE */
  } else if (IS("go on")) {
    step_n(45); /* a press counts once the offer has been up for 0.8 s */
    tap(1, BB_FIRE);
  } else if (IS("win the fight")) {
    if (gstate == GS_BOW) {
      gstate = GS_FIGHT;
      gtimer = 0;
    }
    rounds_won = 1;
    fhp[1] = 0;
    step_n(
      115); /* finish round + 2.2s banner -> next fight, bonus, champion or game over */
  } else if (IS("hit a barrel lightly")) {
    int k;
    fx[0] = bar_x[0] - 256;
    for (k = 0; k < n; ++k) do_attack_bits(BTN_PUNCH);
  } else if (IS("hit a barrel hard")) {
    int k;
    fx[0] = bar_x[0] - 256;
    for (k = 0; k < n; ++k) do_attack_bits(BB_UP | BTN_KICK);
  } else if (IS("break a barrel")) {
    points = 0;
    fx[0] = bar_x[0] - 256;
    do_attack_bits(BB_UP | BTN_KICK);
    do_attack_bits(BB_UP | BTN_KICK);
  } else if (IS("break the last barrel with ten seconds left")) {
    int i;
    points = 0;
    for (i = 0; i < bonus_n - 1; ++i) {
      bar_st[i] = 0;
      bar_hp[i] = 0;
    }
    barrels_broken = (unsigned char)(bonus_n - 1);
    barrels_left = 1;
    fx[0] = bar_x[bonus_n - 1] - 256;
    do_attack_bits(BB_UP | BTN_KICK);
    round_timer = 10 * 50 + 25;
    do_attack_bits(BB_UP | BTN_KICK);
  } else if (IS("do three tricks")) {
    do_motion_trick(1);
    do_motion_trick(2);
    do_motion_trick(3);
    while (fst[0] != ST_IDLE) {
      keep_ai_quiet();
      frames(1);
    }
  } else if (IS("another player joins")) {
    tap(2, BB_FIRE);
  } else if (IS("both choose the same")) {
    fid[0] = F_RYUKA;
    fid[1] = F_RYUKA;
    hold(1, BB_FIRE);
    hold(2, BB_FIRE);
    frames(1);
    hold(1, 0);
    hold(2, 0);
    frames(2);
  } else
    return 0;
  return 1;
}

static int stage_match(const char *s, unsigned char stg) {
  if (!strcmp(s, "island")) return stg == ROOM_THE_ISLAND;
  if (!strcmp(s, "docks")) return stg == ROOM_THE_DOCKS;
  if (!strcmp(s, "air base")) return stg == ROOM_AIR_BASE;
  if (!strcmp(s, "bath house")) return stg == ROOM_BATH_HOUSE;
  if (!strcmp(s, "rooftop")) return stg == ROOM_ROOFTOP;
  if (!strcmp(s, "river village")) return stg == ROOM_RIVER_VLG;
  if (!strcmp(s, "crystal fortress")) return stg == ROOM_FORTRESS;
  if (!strcmp(s, "moonlit temple")) return stg == ROOM_TEMPLE;
  if (!strcmp(s, "street")) return stg == ROOM_THE_STREET;
  if (!strcmp(s, "pagoda")) return stg == ROOM_PAGODA;
  if (!strcmp(s, "colosseum")) return stg == ROOM_COLOSSEUM;
  return -1;
}

static int trick_match(const char *s, unsigned char trk) {
  if (!strcmp(s, "bolt")) return trk == TRK_BOLT;
  if (!strcmp(s, "rise")) return trk == TRK_RISE;
  if (!strcmp(s, "counter")) return trk == TRK_COUNTER;
  if (!strcmp(s, "charge")) return trk == TRK_CHARGE;
  if (!strcmp(s, "grab")) return trk == TRK_GRAB;
  if (!strcmp(s, "quake")) return trk == TRK_QUAKE;
  if (!strcmp(s, "leaping kick")) return trk == TRK_LEAP;
  if (!strcmp(s, "flurry")) return trk == TRK_FLURRY;
  if (!strcmp(s, "slide")) return trk == TRK_SLIDE;
  if (!strcmp(s, "call for help")) return trk == TRK_BROTHERS;
  if (!strcmp(s, "step")) return trk == TRK_STEP;
  if (!strcmp(s, "laser")) return trk == TRK_LASER;
  if (!strcmp(s, "drive-by")) return trk == TRK_DRIVEBY;
  if (!strcmp(s, "nunchaku")) return trk == TRK_NUNCHAKU;
  if (!strcmp(s, "one-inch punch")) return trk == TRK_ONEINCH;
  return -1;
}

static int combo_match(const char *s, unsigned char c) {
  if (!strcmp(s, "none")) return c == 0;
  if (!strcmp(s, "punch punch kick")) return c == COMBO3(CB_P, CB_P, CB_K);
  if (!strcmp(s, "kick punch punch")) return c == COMBO3(CB_K, CB_P, CB_P);
  if (!strcmp(s, "kick kick kick")) return c == COMBO3(CB_K, CB_K, CB_K);
  if (!strcmp(s, "punch kick kick")) return c == COMBO3(CB_P, CB_K, CB_K);
  if (!strcmp(s, "kick punch kick")) return c == COMBO3(CB_K, CB_P, CB_K);
  if (!strcmp(s, "punch punch punch")) return c == COMBO3(CB_P, CB_P, CB_P);
  if (!strcmp(s, "kick kick punch")) return c == COMBO3(CB_K, CB_K, CB_P);
  if (!strcmp(s, "punch kick punch")) return c == COMBO3(CB_P, CB_K, CB_P);
  return -1;
}

int spec_fact(const char *words, double *v) {
  int i, m;
  if (IS("other health"))
    *v = fhp[1];
  else if (IS("spirit"))
    *v = spirit[0];
  else if (IS("fighting own shadow"))
    *v = (shadow == 1 && fid[1] == fid[0] && gstate != GS_CHAMPION);
  else if (IS("has beaten"))
    *v = beaten;
  else if (IS("fighting next"))
    *v = (gstate == GS_BOW || gstate == GS_FIGHT);
  else if (IS("parts of the car"))
    *v = (gstate == GS_BONUS && bonus_n == CAR) ? bonus_n : 0;
  else if (IS("fighting"))
    *v = (gstate == GS_FIGHT);
  else if (IS("seconds left"))
    *v = round_timer / 50.0;
  else if (IS("health"))
    *v = fhp[0];
  else if (IS("damage"))
    *v = last_dmg;
  else if (IS("hits after"))
    *v = last_hits_after;
  else if (IS("open after a miss"))
    *v = last_open_after;
  else if (IS("other on the floor"))
    *v = (fst[1] == ST_DOWN);
  else if (IS("was in the air"))
    *v = last_air_time;
  else if (IS("crossed the stage by"))
    *v = last_crossed;
  else if (IS("another blow comes"))
    *v = last_another_blow;
  else if (IS("other is open"))
    *v = (fst[1] == ST_STUN);
  else if (IS("other is against the wall"))
    *v = (fx[1] >= STAGE_RIGHT || fx[1] <= STAGE_LEFT);
  else if (IS("was pushed back"))
    *v = last_pushed_back;
  else if (IS("second blow is under way"))
    *v = last_second_underway;
  else if (IS("strength of the blow"))
    *v = fbase_dmg[0];
  else if (IS("points"))
    *v = points * 10.0;
  else if (IS("was hit"))
    *v = was_hit;
  else if (IS("other reels for"))
    *v = reeled / 50.0;
  else if (IS("other staggers"))
    *v = (stagger_t[1] > 0);
  else if (IS("other is dizzy"))
    *v = (fst[1] == ST_DIZZY);
  else if (IS("other cannot be hit"))
    *v = (invuln_t[1] > 0 || fst[1] == ST_DOWN);
  else if (IS("trick"))
    *v = last_trick[0];
  else if (IS("blows landed"))
    *v = blows_landed[0];
  else if (IS("apart"))
    *v = bb_abs(fx[1] - fx[0]) / 16.0 / HEIGHT;
  else if (IS("is behind the other"))
    *v = last_p1_was_left ? (fx[0] > fx[1]) : (fx[0] < fx[1]);
  else if (IS("other is webbed"))
    *v = (web_t[1] > 0);
  else if (IS("brothers came"))
    *v = bro_came[0];
  else if (IS("other is hurt"))
    *v = (fhp[1] < opp_hp_start || opp_hurt_flag);
  else if (IS("rounds won"))
    *v = rounds_won;
  else if (IS("rounds lost"))
    *v = rounds_lost;
  else if (IS("fruit lies there"))
    *v = fruit_on;
  else if (IS("fights"))
    *v = LADDER_LEN;
  else if (IS("each is met once")) {
    unsigned int mask = 0;
    int ok = 1;
    for (i = 0; i < LADDER_LEN; ++i) {
      if (ladder[i] == fid[0] || (mask & (1u << ladder[i]))) ok = 0;
      mask |= (1u << ladder[i]);
    }
    *v = ok;
  } else if (IS("opponent is Brutus"))
    *v = (ladder[bout] == F_BRUTUS);
  else if (IS("opponent is Gamma"))
    *v = (ladder[bout] == F_GAMMA);
  else if (IS("opponent is Zenith"))
    *v = (ladder[bout] == F_ZENITH);
  else if (IS("same place twice running")) {
    int same = 0;
    for (i = 1; i < LADDER_LEN; ++i) {
      if (roster[ladder[i]].stage == roster[ladder[i - 1]].stage) same = 1;
    }
    *v = same;
  } else if (IS("other thinks again after")) {
    *v = ai_think_frames(bout) / 50.0;
  } else if (IS("heavy blows guarded in a hundred")) {
    m = ai_sharp();
    *v = ai_guard_pct(1) * (m < 0 ? 100 + m : 100) / 100.0; /* it hesitates */
  } else if (IS("seconds you last standing still")) {
    int i, t, all = 0;
    thinks = 1;
    for (i = 0; i < 50; ++i) {
      start_round();
      gstate = GS_FIGHT;
      gtimer = 0;
      for (t = 0; t < 2250 && fhp[0] && gstate == GS_FIGHT; ++t, ++all)
        step_n(1);
    }
    *v = all / 50.0 / 50.0;
  } else if (IS("fight"))
    *v = bout + 1;
  else if (IS("asks to go on"))
    *v = (gstate == GS_CONTINUE);
  else if (IS("opponent is easier")) {
    *v = (ai_think_frames(bout) > ease_before_think &&
          ai_guard_pct(1) < ease_before_guard);
  } else if (IS("game is over"))
    *v = (gstate == GS_GAMEOVER);
  else if (IS("is champion"))
    *v = (gstate == GS_CHAMPION);
  else if (IS("barrels"))
    *v = (gstate == GS_BONUS) ? bonus_n : 0;
  else if (IS("barrels broken"))
    *v = barrels_broken;
  else if (IS("barrels left"))
    *v = barrels_left;
  else if (IS("lessons left")) {
    int left = 0;
    for (i = 0; i < 4; ++i)
      if (!(train_done & (1 << i))) ++left;
    *v = left;
  } else if (IS("training is over"))
    *v = (mode == MODE_LADDER);
  else if (IS("players"))
    *v = (mode == MODE_VS) ? 2 : 1;
  else if (IS("both choose"))
    *v = (gstate == GS_SELECT);
  else if (IS("same fighter twice"))
    *v = (fid[0] == fid[1]);
  else if (IS("crosses the stage in")) {
    *v = (double)STAGE_W / (roster[fid[0]].walk_spd * 50.0);
  } else if (IS("jumps higher than Ryuka by")) {
    double v0 = roster[fid[0]].jump_v0;
    double r0 = roster[F_RYUKA].jump_v0;
    *v = (v0 * v0) / (r0 * r0);
  } else if (IS("strength"))
    *v = roster[fid[0]].str_pct / 100.0;
  else if (IS("reach"))
    *v = roster[fid[0]].reach_pct / 100.0;
  else if (IS("size"))
    *v = roster[fid[0]].size_pct / 100.0;
  else if (!strncmp(words, "at home at the ", 15)) {
    m = stage_match(words + 15, roster[fid[0]].stage);
    if (m < 0) return 0;
    *v = m;
  } else if (!strncmp(words, "first trick is a ", 17)) {
    m = trick_match(words + 17, roster[fid[0]].trick[0]);
    if (m < 0) return 0;
    *v = m;
  } else if (!strncmp(words, "second trick is a ", 18)) {
    m = trick_match(words + 18, roster[fid[0]].trick[1]);
    if (m < 0) return 0;
    *v = m;
  } else if (!strncmp(words, "third trick is a ", 17)) {
    m = trick_match(words + 17, roster[fid[0]].trick[2]);
    if (m < 0) return 0;
    *v = m;
  } else if (!strncmp(words, "own combo is ", 13)) {
    m = combo_match(words + 13, roster[fid[0]].combo);
    if (m < 0) return 0;
    *v = m;
  } else
    return 0;
  return 1;
}

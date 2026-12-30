/* Raider's rules (blip-spec's raider.spec) played on the game. */
#include <math.h>
#include "spec.h"
#include "game.h"

#define NEVER 30000
#define TRIES 16000

static int start_px;
static double takeoff_secs;
static double stat_min_wait, stat_max_wait;
static double stat_glances, stat_guns_pct, stat_repairs_pct, stat_dodges;
static double
  stat_near; /* how near two planes of a flight came, a share of the sky */
static int stat_max_form, stat_behind_ace, stat_pincers, stat_behind_pair;
static int stat_flak_guns, stat_hits, stat_min_hits, stat_max_hits;
static int chain_given;
static double burn_share;
static double rested; /* seconds since the ace rolled */
static int flak_gx, flak_gy;
static int
  aside; /* how far from the middle of the plane the next thing that hits it is */

static void calm(void) {
  wait_t[W_ATTACK] = NEVER;
  wait_t[W_CRATE] = NEVER;
  wait_t[W_BOAT] = NEVER;
  wait_t[W_ISLAND] = NEVER;
  wait_t[W_RAFT] = NEVER;
  wait_t[W_BEAM] = NEVER;
}

static void reset_to_air(unsigned char lv) {
  start_level(lv);
  clear_entities();
  state = ST_PLAY;
  takeoff_t = 1100;
  hurt_t = 0;
  wait_t[W_COUGH] = 25 * 50;
  calm();
  start_px = px[0];
}

void spec_start(void) {
  chain_given = 1;
  rested = NEVER;
  burn_share = 0.1;
  takeoff_secs = 0.0;
  stat_min_wait = stat_max_wait = 0.0;
  stat_glances = stat_guns_pct = stat_repairs_pct = stat_dodges = 0.0;
  stat_max_form = stat_behind_ace = stat_pincers = stat_behind_pair = 0;
  stat_flak_guns = stat_hits = stat_min_hits = stat_max_hits = 0;
  flak_gx = SKY / 2;
  flak_gy = 1000;

  tap(1, BB_FIRE);
  clear_entities();
  state = ST_PLAY;
  takeoff_t = 1100;
  hurt_t = 0;
  wait_t[W_COUGH] = 25 * 50;
  calm();
  start_px = px[0];
}

static void hold_secs(int p, int bits, double secs) {
  hold(p, bits);
  frames((int)lround(secs * 50.0));
  hold(p, 0);
}

static int count_planes(void) {
  int i, n = 0;
  for (i = 0; i < MAX_PLANES; ++i) {
    if (pkind[i] && !(epflags[i] & 1)) ++n;
  }
  return n;
}

static int count_pshots(void) {
  int i, n = 0;
  for (i = 0; i < MAX_PSHOTS; ++i)
    if (pson[i]) ++n;
  return n;
}

static int count_eshots(void) {
  int i, n = 0;
  for (i = 0; i < MAX_ESHOTS; ++i)
    if (eson[i]) ++n;
  return n;
}

static int count_flak(void) {
  int i, n = 0;
  for (i = 0; i < MAX_FLAK; ++i)
    if (flakon[i]) ++n;
  return n;
}

/* A round, flak, a plane, a beam or a laser where the player's plane is, or `aside` of its middle (a beam lies across the
 * sky: ahead of it). */
static void struck(char by) {
  int i;
  clear_entities();
  if (by == 'r') {
    eson[0] = 1;
    esx[0] = px[0] + aside;
    esy[0] = py[0];
    esvx[0] = esvy[0] = 0;
  } else if (by == 'f') {
    flakon[0] = 1;
    flakx[0] = px[0] + aside;
    flaky[0] = py[0];
    flakt[0] = 2;
  } else if (by == 'p') {
    spawn_plane(PK_FIGHTER, px[0] + aside, py[0], 0, 1, 0, 0);
  } else if (by == 'b') {
    beam_on = 1;
    beam_hp = 3;
    beam_delay = 0;
    beam_y8 = (py[0] - aside) * 8;
  } else {
    spec_given("level", 6);
    spawn_giant();
    giant_enter_t = 0;
    for (i = 0; t_kind[i] != TK_LASER; ++i)
      if (i == giant_turrets) broken("the giant has no laser");
    t_lstate[i] = 2;
    t_ltimer[i] = 40;
    px[0] = turret_x((unsigned char)i) - aside;
  }
  frames(2);
  clear_entities();
}

/* What the plane catches comes down over it, or `aside` of its middle. */
static void fly_over(unsigned char kind) {
  spawn_drop(kind, px[0] + aside, py[0]);
  frames(2);
  memset(drkind, DR_NONE, sizeof drkind);
}

static int shoot_plane_slot(int idx) {
  int hits = 0, guard = 0;
  while (pkind[idx] && !(epflags[idx] & 1)) {
    if (++guard > 500) broken("plane never goes down");
    if (hit_plane_by_shot((unsigned char)idx)) ++hits;
  }
  return hits;
}

/* Does an ace, alone in the middle of the sky, roll out of the way of a burst? */
static int burst_at_ace(void) {
  signed char s;
  int i;
  clear_entities();
  s = spawn_plane(PK_ACE, SKY / 2, 1000, 0, 250, 0, 0);
  if (rested * 25 < ACE_REST) /* it counts every second frame */
    eprest[s] = (unsigned char)(ACE_REST - rested * 25);
  ammo = 400;
  fire_volley();
  for (i = 0; i < MAX_PSHOTS; ++i) pson[i] = 0;
  return eproll[s] != 0;
}

static void sample_waits(unsigned char what) {
  int k;
  unsigned short w, lo = 65535u, hi = 0;
  for (k = 0; k < TRIES; ++k) {
    w = next_wait(what);
    if (w < lo) lo = w;
    if (w > hi) hi = w;
  }
  stat_min_wait = lo / 50.0;
  stat_max_wait = hi / 50.0;
}

/* A hundred attacks fly to their end, with nobody in their way. */
static void fly_attacks(void) {
  int k, t, i, j;
  double d;
  stat_near = 1;
  for (k = 0; k < 100; ++k) {
    clear_entities();
    spawn_attack();
    for (t = 0; t < 300; ++t) {
      respawn_t = 100;
      update_planes();
      for (i = 1; i < MAX_PLANES; ++i)
        for (j = 0; j < i; ++j) {
          if (!pkind[i] || !pkind[j] || !epform[i] || epform[i] != epform[j])
            continue;
          d = hypot(epx[i] - epx[j], epy[i] - epy[j]) / SKY;
          if (d < stat_near) stat_near = d;
        }
    }
  }
  clear_entities();
  respawn_t = 0;
}

int spec_given(const char *words, double v) {
  int i, n = (int)v;
  if (IS("level")) {
    unsigned char g = guns;
    reset_to_air((unsigned char)n);
    guns = g;
  } else if (IS("health")) {
    health = (unsigned char)n;
  } else if (IS("ammunition")) {
    ammo = (unsigned int)n;
  } else if (IS("guns")) {
    guns = (unsigned char)n;
  } else if (IS("lives")) {
    lives = (unsigned char)n;
  } else if (IS("score")) {
    score = (unsigned long)lround(v);
  } else if (IS("kills in a row")) {
    streak = (unsigned int)n;
  } else if (IS("the enemy is on its way")) {
    n = level;
    reset_to_air(n);
    for (i = W_ATTACK; i <= W_BEAM; ++i) wait_for(i);
  } else if (IS("engine about to cough")) {
    wait_t[W_COUGH] = 1;
  } else if (IS("planes in the chain")) {
    chain_given = n;
  } else if (IS("share of the fall gone")) {
    burn_share = v;
  } else if (IS("fighter coming")) {
    clear_entities();
    px[0] = SKY / 2;
    py[0] = 3500;
    spawn_plane(PK_FIGHTER, px[0], py[0] - (int)lround(v * SKY), 0, 1, 0, 0);
  } else if (IS("fighter leaving")) {
    clear_entities();
    px[0] = SKY / 2;
    py[0] = 3500;
    spawn_plane(PK_FIGHTER, px[0], py[0] - (int)lround(v * SKY), 128, 1, 0, 0);
  } else if (IS("aside")) {
    aside = (int)lround(v * SKY);
  } else if (IS("flak gun away")) {
    flak_gx = px[0];
    flak_gy = py[0] - (int)lround(v * SKY);
  } else if (IS("beam is due")) {
    wait_t[W_BEAM] = 1;
  } else if (IS("enough planes are down")) {
    level_kills = LEVEL_QUOTA;
  } else if (IS("plane cannot be hurt")) {
    invuln_cheat = 1;
  } else if (IS("laser is charging") || IS("laser is charging at the plane")) {
    if (!giant_on) spawn_giant();
    giant_enter_t = 0;
    for (i = 0; i < giant_turrets; ++i) {
      if (t_kind[i] == TK_LASER) {
        t_lstate[i] = 1;
        t_ltimer[i] = 65;
        if (IS("laser is charging at the plane"))
          px[0] = turret_x((unsigned char)i);
      }
    }
  } else if (IS("strength left")) {
    giant_hp = (unsigned int)lround(v * giant_max_hp);
  } else if (IS("wingman in place")) {
    if (n) {
      px[1] = px[0] + 300;
      py[1] = py[0] + 200;
    } else {
      px[1] = 200;
      py[1] = 600;
    }
  } else if (IS("seconds since the ace rolled")) {
    rested = v;
  } else if (IS("seconds in place")) {
    w_form_t = (unsigned int)lround(v * 50.0);
  } else {
    return 0;
  }
  return 1;
}

/* A round straight up from below y, in the middle of the sky. */
static void shoot_at(int y) {
  pson[0] = 1;
  psx[0] = 2000;
  psy[0] = y;
  psvx[0] = 0;
  frames(2);
}

/* An island alone in the sea, shot until it is gone. */
static void shoot_island(unsigned char size) {
  clear_entities();
  spawn_island(size, 2000, 400);
  for (stat_hits = 0; islon[0]; ++stat_hits) shoot_at(isly[0] + 200);
}

int spec_when(const char *words, double v) {
  int i, k, n = (int)v;
  if (IS("take off") || IS("take off holding fire")) {
    int f = 0;
    unsigned char hold_f = IS("take off holding fire") ? 1 : 0;
    start_level(level);
    calm();
    if (hold_f) hold(1, BB_FIRE);
    while (state == ST_TAKEOFF) {
      if (++f > 2000) broken("take-off never ends");
      frames(1);
    }
    if (hold_f) hold(1, 0);
    takeoff_secs = f / 50.0;
  } else if (IS("right")) {
    hold_secs(1, BB_RIGHT, v);
  } else if (IS("left")) {
    hold_secs(1, BB_LEFT, v);
  } else if (IS("forward")) {
    hold_secs(1, BB_UP, v);
  } else if (IS("back")) {
    hold_secs(1, BB_DOWN, v);
  } else if (IS("stay")) {
    hold_secs(1, 0, v);
  } else if (IS("many coughs come")) {
    sample_waits(W_COUGH);
  } else if (IS("break")) {
    start_break(0, 1);
  } else if (IS("wingman breaks")) {
    start_break(1, 1);
  } else if (IS("both break")) {
    start_break(0, 1);
    start_break(1, 1);
  } else if (IS("one volley")) {
    fire_cd = 0;
    hold(1, BB_FIRE);
    frames(1);
    hold(1, 0);
  } else if (IS("fire")) {
    hold_secs(1, BB_FIRE, v);
  } else if (IS("catch crate")) {
    fly_over(DR_CRATE);
  } else if (IS("many crates come")) {
    sample_waits(W_CRATE);
  } else if (IS("catch gun")) {
    fly_over(DR_GUN);
  } else if (IS("catch repair")) {
    fly_over(DR_REPAIR);
  } else if (IS("catch medal")) {
    fly_over(DR_MEDAL);
  } else if (IS("shoot down fighter") || IS("shoot down raider") ||
             IS("shoot down ace")) {
    unsigned char pk = IS("shoot down fighter")  ? PK_FIGHTER
                       : IS("shoot down raider") ? PK_RAIDER
                                                 : PK_ACE;
    signed char s = spawn_plane(pk, SKY / 2, 1000, 0, 1, 0, 0);
    if (s < 0) broken("no plane slot");
    stat_hits = shoot_plane_slot(s);
  } else if (IS("shoot down formation")) {
    clear_entities();
    spawn_flight(PK_FIGHTER, VIC, (unsigned char)n, 2000, 900, 0, L_AWAY, 0);
    for (i = 0; i < MAX_PLANES; ++i) {
      if (pkind[i] && !(epflags[i] & 1)) shoot_plane_slot(i);
    }
  } else if (IS("a burning plane meets a fighter")) {
    signed char b, f;
    clear_entities();
    b = spawn_plane(PK_FIGHTER, 2000, 1500, 0, 1, 0, 1);
    epchain[b] = (unsigned char)chain_given;
    epburn[b] = (unsigned char)lround(burn_share * BURN_DUR);
    f = spawn_plane(PK_FIGHTER, 2000, 1500, 0, 1, 0, 0);
    (void)f;
    frames(2); /* planes and rounds go every second frame */
  } else if (IS("many rounds hit")) {
    int glances = 0;
    signed char s;
    clear_entities();
    s = spawn_plane(PK_FIGHTER, 2000, 1000, 0, 250, 0, 0);
    for (k = 0; k < TRIES; ++k) {
      ephp[s] = 250;
      if (!hit_plane_by_shot((unsigned char)s)) ++glances;
    }
    stat_glances = 100.0 * glances / TRIES;
  } else if (IS("many aces fall") || IS("many fighters fall")) {
    unsigned char pk = IS("many aces fall") ? PK_ACE : PK_FIGHTER;
    int gcnt = 0, rcnt = 0;
    for (k = 0; k < TRIES; ++k) {
      signed char s;
      clear_entities();
      s = spawn_plane(pk, 2000, 1000, 0, 1, 0, 0);
      kill_plane((unsigned char)s, 0);
      for (i = 0; i < MAX_DROPS; ++i) {
        if (drkind[i] == DR_GUN)
          ++gcnt;
        else if (drkind[i] == DR_REPAIR)
          ++rcnt;
      }
    }
    stat_guns_pct = 100.0 * gcnt / TRIES;
    stat_repairs_pct = 100.0 * rcnt / TRIES;
  } else if (IS("it is ready to fire")) {
    for (i = 0; i < MAX_PLANES; ++i) {
      if (pkind[i] && !(epflags[i] & 1)) epfire_t[i] = 1;
    }
  } else if (IS("many attacks come")) {
    sample_waits(W_ATTACK);
    stat_max_form = 0;
    stat_behind_ace = 0;
    stat_pincers = 0;
    stat_behind_pair = 0;
    for (k = 0; k < TRIES; ++k) {
      clear_entities();
      spawn_attack();
      if (last_atk_type == 0 && last_atk_size > stat_max_form)
        stat_max_form = last_atk_size;
      if (last_atk_type == 1) stat_behind_ace = 1;
      if (last_atk_type == 2) stat_pincers = 1;
      if (last_atk_type == 3) stat_behind_pair = 1;
    }
  } else if (IS("many attacks fly past")) {
    fly_attacks();
  } else if (IS("many bursts at an ace")) {
    int dodges = 0;
    for (k = 0; k < TRIES; ++k) dodges += burst_at_ace();
    stat_dodges = 10.0 * dodges / TRIES;
  } else if (IS("ace rolls")) {
    while (!burst_at_ace());
  } else if (IS("wingman slips out")) {
    px[1] = 200;
    frames((int)lround(v * 50.0));
    px[1] = px[0] + 300;
  } else if (IS("ace from behind is called")) {
    clear_entities();
    behind_ace_t = 74;
  } else if (IS("shoot it down") || IS("shoot the ace down")) {
    for (i = 0; i < MAX_PLANES; ++i) {
      if (pkind[i] && !(epflags[i] & 1)) {
        stat_hits = shoot_plane_slot(i);
        break;
      }
    }
  } else if (IS("let it fly")) {
    /* do nothing, let duel time out */
  } else if (IS("a round hits") || IS("a burst hits") || IS("a plane hits") ||
             IS("a beam hits") || IS("a laser hits")) {
    struck(IS("a burst hits") ? 'f' : words[2]);
  } else if (IS("shoot boat")) {
    clear_entities();
    spawn_drop(DR_BOAT, 2000, 1500);
    shoot_at(1600);
  } else if (IS("shoot small island") || IS("shoot middle island") ||
             IS("shoot large island")) {
    unsigned char sz = IS("shoot small island")    ? 0
                       : IS("shoot middle island") ? 1
                                                   : 2;
    stat_flak_guns = ISL_GUNS[sz];
    shoot_island(sz);
  } else if (IS("it fires")) {
    try_fire_flak(flak_gx, flak_gy);
  } else if (IS("fly over raft")) {
    fly_over(DR_RAFT);
  } else if (IS("many boats come")) {
    sample_waits(W_BOAT);
  } else if (IS("many islands come")) {
    sample_waits(W_ISLAND);
  } else if (IS("many rafts come")) {
    sample_waits(W_RAFT);
  } else if (IS("many beams come")) {
    int lo = 100, hi = 0;
    sample_waits(W_BEAM);
    for (k = 0; k < TRIES; ++k) {
      beam_on = 0;
      spawn_beam();
      if (beam_hp < lo) lo = beam_hp;
      if (beam_hp > hi) hi = beam_hp;
    }
    stat_min_hits = lo;
    stat_max_hits = hi;
  } else if (IS("beam comes")) {
    beam_on = 0;
    spawn_beam();
  } else if (IS("shoot motor down")) {
    if (!beam_on) spawn_beam();
    while (beam_on) hit_beam_motor();
  } else if (IS("giant comes")) {
    spawn_giant();
  } else if (IS("shoot gun off") || IS("shoot laser off")) {
    unsigned char tk = IS("shoot laser off") ? TK_LASER : TK_GUN;
    for (i = 0; i < giant_turrets; ++i) {
      if (t_kind[i] == tk && t_hp[i]) {
        stat_hits = 0;
        while (t_hp[i]) {
          hit_turret((unsigned char)i);
          ++stat_hits;
        }
        break;
      }
    }
  } else if (IS("last hit on the giant")) {
    giant_hp = 1;
    hit_giant_body();
  } else if (IS("shoot gun on land")) {
    over_land = 1;
    coast_guns = 16;
    shoot_island(ON_LAND);
    if (coast_guns != 15) broken("the gun still counts");
  } else if (IS("wingman joins")) {
    join_wingman();
  } else if (IS("wingman is shot down")) {
    w_hurt_t = 0;
    hit_wingman(1);
  } else {
    return 0;
  }
  return 1;
}

const char *spec_place(int row, int column) {
  int i;
  for (i = 0; i < giant_turrets; ++i) {
    if (t_hp[i] && t_row[i] == row && t_col[i] == column) {
      return (t_kind[i] == TK_LASER) ? "laser" : "gun";
    }
  }
  return "nothing";
}

int spec_fact(const char *words, double *v) {
  int i;
  if (IS("medal"))
    *v = memchr(drkind, DR_MEDAL, MAX_DROPS) != 0;
  else if (IS("seconds you last standing still")) {
    int t, all = 0, from = lives;
    for (i = 0; i < 100; ++i) {
      spec_given("the enemy is on its way", 1);
      px[0] = SKY / 2;
      lives = from;
      for (t = 0; t < 3000 && lives == from; ++t, ++all) frames(1);
    }
    *v = all / 50.0 / 100.0;
  } else if (IS("lives"))
    *v = lives;
  else if (IS("health"))
    *v = health;
  else if (IS("guns"))
    *v = guns;
  else if (IS("ammunition"))
    *v = ammo;
  else if (IS("score"))
    *v = (double)score;
  else if (IS("level"))
    *v = level;
  else if (IS("take-off took"))
    *v = takeoff_secs;
  else if (IS("planes"))
    *v = count_planes();
  else if (IS("enemy rounds"))
    *v = count_eshots();
  else if (IS("went"))
    *v = (double)(px[0] - start_px) / SKY;
  else if (IS("airspeed"))
    *v = airspeed / 1000.0;
  else if (IS("stalls"))
    *v = stalling ? 1 : 0;
  else if (IS("first cough after"))
    *v = wait_t[W_COUGH] / 50.0;
  else if (IS("shortest wait"))
    *v = stat_min_wait;
  else if (IS("longest wait"))
    *v = stat_max_wait;
  else if (IS("rounds"))
    *v = count_pshots();
  else if (IS("kills in a row"))
    *v = streak;
  else if (IS("glances in a hundred"))
    *v = stat_glances;
  else if (IS("guns left in a hundred"))
    *v = stat_guns_pct;
  else if (IS("repairs left in a hundred"))
    *v = stat_repairs_pct;
  else if (IS("planes of a flight come within"))
    *v = stat_near;
  else if (IS("largest formation"))
    *v = stat_max_form;
  else if (IS("aces from behind come"))
    *v = stat_behind_ace;
  else if (IS("pincers come"))
    *v = stat_pincers;
  else if (IS("pairs from behind come"))
    *v = stat_behind_pair;
  else if (IS("a fighter's guns rest"))
    *v = gun_rest(PK_FIGHTER) / 50.0;
  else if (IS("it slid"))
    *v = fabs((double)epx[0] / SKY - 0.5);
  else if (IS("dodges in ten"))
    *v = stat_dodges;
  else if (IS("flying"))
    *v = (state == ST_PLAY && !respawn_t) ? 1 : 0;
  else if (IS("game over"))
    *v = (state == ST_CONTINUE || state == ST_TITLE) ? 1 : 0;
  else if (IS("flak guns"))
    *v = stat_flak_guns;
  else if (IS("hits it took"))
    *v = stat_hits;
  else if (IS("shells"))
    *v = count_flak();
  else if (IS("beam"))
    *v = beam_on ? 1 : 0;
  else if (IS("beam came down"))
    *v = beam_y8 / 32000.0;
  else if (IS("fewest hits"))
    *v = stat_min_hits;
  else if (IS("most hits"))
    *v = stat_max_hits;
  else if (IS("duel"))
    *v = duel_on ? 1 : 0;
  else if (IS("giant"))
    *v = giant_on ? 1 : 0;
  else if (IS("rounds in a burst"))
    *v = room_burst[LEVEL_ROOM];
  else if (IS("bursts before it reloads"))
    *v = 5;
  else if (IS("reloading takes"))
    *v = 130.0 / 50.0;
  else if (IS("fans"))
    *v = room_fans[LEVEL_ROOM];
  else if (IS("aims"))
    *v = room_aims[LEVEL_ROOM];
  else if (IS("sweeps"))
    *v = room_sweeps[LEVEL_ROOM];
  else if (IS("curtains"))
    *v = room_curtains[LEVEL_ROOM];
  else if (IS("laser burns")) {
    int b = 0;
    for (i = 0; i < giant_turrets; ++i)
      if (t_kind[i] == TK_LASER && t_lstate[i] == 2) b = 1;
    *v = b;
  } else if (IS("seconds between bursts"))
    *v = giant_burst_interval() / 50.0;
  else if (IS("taking off"))
    *v = (state == ST_TAKEOFF) ? 1 : 0;
  else if (IS("won"))
    *v = won ? 1 : 0;
  else if (IS("over land"))
    *v = over_land ? 1 : 0;
  else if (IS("guns along the coast"))
    *v = coast_guns;
  else if (IS("wingman flies"))
    *v = (two_player && w_lives > 0 && !w_respawn_t) ? 1 : 0;
  else if (IS("wingman lives"))
    *v = w_lives;
  else if (IS("wingman health"))
    *v = w_health;
  else if (IS("wingman guns"))
    *v = w_guns;
  else if (IS("planes to shoot down"))
    *v = LEVEL_QUOTA;
  else if (IS("hits the giant takes"))
    *v = giant_max_hp;
  else if (IS("fighters come with it"))
    *v = (level >= 5) ? 1 : 0;
  else
    return 0;
  return 1;
}

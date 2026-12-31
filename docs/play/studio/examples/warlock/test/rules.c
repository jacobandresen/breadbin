/* Warlock's rules (blip-spec's warlock) played on the game. */
#include <math.h>
#include "spec.h"
#include "game.h"

static int custom_mon;
static long slay_total, slay_pots, slay_gold, slay_haste, slay_life;

static void clear_monsters(void) {
  int i;
  for (i = 0; i < MAX_MON; ++i) mkind[i] = MK_NONE;
  mon_left = 0;
  mon_init = 0;
}

static void prep_custom_mon(void) {
  if (!custom_mon) {
    clear_monsters();
    custom_mon = 1;
  }
}

/* This stone alone. */
static void only_stone(int x, int y, int clean) {
  while (stone_n) --stone_n, grid[stone_y[stone_n]][stone_x[stone_n]] = C_FLOOR;
  stone_n = 1;
  stone_x[0] = (unsigned char)x;
  stone_y[0] = (unsigned char)y;
  stone_lit[0] = (unsigned char)clean;
  grid[y][x] = clean ? C_CLEAN : C_STONE;
  stones_left = !clean;
}

void spec_start(void) {
  int i;
  tap(1, BB_FIRE);
  chamber_wait = 0;
  /* Default Chamber 1 monsters stand still unless a rule loads a chamber or spawns roaming monsters. */
  for (i = 0; i < MAX_MON; ++i) mroam[i] = 0;
  custom_mon = 0;
  slay_total = slay_pots = slay_gold = slay_haste = slay_life = 0;
}

static void move(int stick, double secs) {
  hold(1, stick);
  frames((int)lround(secs * 50));
  hold(1, 0);
}

/* A monster beside the wizard steps onto the same tile. */
static void touch(unsigned char kind) {
  unsigned char dir = 0;
  while (wstep[0]) frames(1);
  clear_monsters();
  while (!look(wtx[0], wty[0], dir))
    if (++dir == 4) broken("no way to the wizard");
  spawn_monster(kind, nx, ny, D_UP, 0);
  mon_step(0, dir ^ 2);
  frames(1);
  clear_monsters();
}

static void fire_at_warlock(void) {
  unsigned char cx = circle_x[warlock_circle];
  unsigned char cy = circle_y[warlock_circle];
  wtx[0] = (unsigned char)(cx - 1);
  wty[0] = cy;
  wpx[0] = wtx[0];
  wpy[0] = wty[0];
  wdir[0] = D_RIGHT;
  wbolt_cd[0] = 0;
  tap(1, BB_FIRE);
  frames(6);
}

int spec_given(const char *words, double v) {
  int i, n = (int)v;
  if (IS("chamber")) {
    chamber = (unsigned char)n;
    start_chamber();
    chamber_wait = 0;
    custom_mon = 0;
  } else if (IS("its monsters are home")) {
    for (i = 0; i < MAX_MON; ++i) mroam[i] = 1;
  } else if (IS("just entered")) {
    chamber_wait = 50;
  } else if (IS("wizard at column")) {
    wtx[0] = (unsigned char)n;
  } else if (IS("wizard at row")) {
    wty[0] = (unsigned char)n;
  } else if (IS("facing a wall")) {
    wdir[0] = D_LEFT;
  } else if (IS("imp ahead")) {
    prep_custom_mon();
    spawn_monster(MK_IMP, (unsigned char)(wtx[0] + n), wty[0], D_LEFT, 0);
    mon_init = mon_left;
  } else if (IS("wraith ahead")) {
    prep_custom_mon();
    spawn_monster(MK_WRAITH, (unsigned char)(wtx[0] + n), wty[0], D_LEFT, 0);
    mon_init = mon_left;
  } else if (IS("hound ahead")) {
    prep_custom_mon();
    spawn_monster(MK_HOUND, (unsigned char)(wtx[0] + n), wty[0], D_LEFT, 0);
    mon_init = mon_left;
  } else if (IS("gargoyle ahead")) {
    prep_custom_mon();
    spawn_monster(MK_GARGOYLE, (unsigned char)(wtx[0] + n), wty[0], D_UP, 0);
    mon_init = mon_left;
  } else if (IS("imps in line")) {
    prep_custom_mon();
    for (i = 0; i < n; ++i)
      spawn_monster(MK_IMP, (unsigned char)(wtx[0] + 2 + i * 2), wty[0], D_LEFT,
                    0);
    mon_init = mon_left;
  } else if (IS("tiles from the stone")) {
    only_stone(wtx[0] + n, wty[0], 0);
  } else if (IS("roaming imp")) {
    prep_custom_mon();
    spawn_monster(MK_IMP, 4, 1, D_RIGHT, 1);
    mon_init = mon_left;
  } else if (IS("roaming wraith")) {
    prep_custom_mon();
    spawn_monster(MK_WRAITH, 4, 1, D_RIGHT, 1);
    mon_init = mon_left;
  } else if (IS("roaming hound")) {
    prep_custom_mon();
    spawn_monster(MK_HOUND, 8, 1, D_RIGHT, 1);
    mon_init = mon_left;
  } else if (IS("roaming gargoyle")) {
    prep_custom_mon();
    spawn_monster(MK_GARGOYLE, 8, 1, D_UP, 1);
    mon_init = mon_left;
  } else if (IS("monsters at first")) {
    mon_init = (unsigned char)n;
    for (i = 0; i < MAX_MON; ++i)
      if (mkind[i]) mstep[i] = mon_step_interval((unsigned char)i);
  } else if (IS("stone is clean")) {
    only_stone(7, 1, n);
  } else if (IS("wraith tiles from the stone")) {
    prep_custom_mon();
    spawn_monster(MK_WRAITH, (unsigned char)(7 + n), 1, D_LEFT, 0);
    mon_init = mon_left;
  } else if (IS("wraith closing in")) {
    prep_custom_mon();
    spawn_monster(MK_WRAITH, (unsigned char)(wtx[0] + n), wty[0], D_LEFT, 1);
    mon_init = mon_left;
  } else if (IS("waking gargoyle")) {
    prep_custom_mon();
    i = spawn_monster(MK_GARGOYLE, 7, 5, D_UP, 1);
    mfire_t[i] = 46;
    mwings[i] = 1;
    mon_init = mon_left;
  } else if (IS("waking gargoyle under a wall")) {
    prep_custom_mon();
    i = spawn_monster(MK_GARGOYLE, 8, 1, D_UP, 1);
    mfire_t[i] = 46;
    mwings[i] = 1;
    mon_init = mon_left;
  } else if (IS("waking gargoyle between walls")) {
    prep_custom_mon();
    i = spawn_monster(MK_GARGOYLE, 3, 1, D_UP, 1);
    mfire_t[i] = 46;
    mwings[i] = 1;
    mon_init = mon_left;
  } else if (IS("fireball at the far end")) {
    spawn_fireball(13, 1, D_LEFT);
  } else if (IS("lives")) {
    wlives[0] = (unsigned char)n;
    walive[0] = n > 0;
  } else if (IS("potion ahead")) {
    pot_kind[0] = PK_GOLD;
    pot_tx[0] = (unsigned char)(wtx[0] + n);
    pot_ty[0] = wty[0];
    pot_t[0] = 450;
  } else if (IS("fell here")) {
    fell_in_chamber = (unsigned char)(n != 0);
  } else if (IS("score")) {
    score = (unsigned long)n;
  } else if (IS("monster at the far gate")) {
    clear_monsters();
    if (n && gate_n == 2) {
      spawn_monster(MK_IMP, gate_x[1], gate_y[1], D_RIGHT, 0);
      mon_init = mon_left;
    }
  } else if (IS("he lingers")) {
    warlock_phase = n ? 1 : 0;
    warlock_t = n ? 50 : 90;
  } else if (IS("the spell circle")) {
    chamber = 6;
    start_spell_circle();
  } else if (IS("imp at the start")) {
    prep_custom_mon();
    spawn_monster(MK_IMP, wstart_tx[0], wstart_ty[0], D_RIGHT, 0);
    mon_init = mon_left;
  } else if (IS("second wizard ahead")) {
    wtx[1] = (unsigned char)(wtx[0] + n);
    wty[1] = wty[0];
    wpx[1] = wtx[1];
    wpy[1] = wty[1];
  } else if (IS("second lives")) {
    wlives[1] = (unsigned char)n;
    walive[1] = n > 0;
  } else
    return 0;
  return 1;
}

static void clean_all_stones(void) {
  int i;
  for (i = 0; i < stone_n; ++i)
    if (!stone_lit[i]) cleanse((unsigned char)i);
}

static void slay_all_monsters(void) {
  int i;
  for (i = 0; i < MAX_MON; ++i)
    if (mkind[i]) kill_monster((unsigned char)i, 0);
}

int spec_when(const char *words, double v) {
  int i, n = (int)v;
  if (IS("right"))
    move(BB_RIGHT, v);
  else if (IS("down"))
    move(BB_DOWN, v);
  else if (IS("bolt")) {
    for (i = 0; i < n; ++i) tap(1, BB_FIRE);
  } else if (IS("hold bolt")) {
    hold(1, BB_FIRE);
    frames((int)lround(v * 50));
    hold(1, 0);
  } else if (IS("reveal")) {
    cast_reveal(0);
    frames(1);
  } else if (IS("wait a moment"))
    frames(2);
  else if (IS("slay many")) {
    int k;
    for (i = 0; i < 20000; ++i) {
      unsigned char drop;
      for (k = 0; k < MAX_POT; ++k) pot_kind[k] = PK_NONE;
      drop = try_drop_potion(1, 1);
      ++slay_total;
      if (drop) {
        ++slay_pots;
        if (drop == PK_GOLD)
          ++slay_gold;
        else if (drop == PK_HASTE)
          ++slay_haste;
        else if (drop == PK_LIFE)
          ++slay_life;
      }
    }
    for (k = 0; k < MAX_POT; ++k) pot_kind[k] = PK_NONE;
  } else if (IS("drink gold")) {
    pot_kind[0] = PK_GOLD;
    pot_tx[0] = wtx[0];
    pot_ty[0] = wty[0];
    pot_t[0] = 450;
    check_potions(0);
  } else if (IS("drink haste")) {
    pot_kind[0] = PK_HASTE;
    pot_tx[0] = wtx[0];
    pot_ty[0] = wty[0];
    pot_t[0] = 450;
    check_potions(0);
  } else if (IS("drink life")) {
    pot_kind[0] = PK_LIFE;
    pot_tx[0] = wtx[0];
    pot_ty[0] = wty[0];
    pot_t[0] = 450;
    check_potions(0);
  } else if (IS("clean the stones"))
    clean_all_stones();
  else if (IS("slay the monsters"))
    slay_all_monsters();
  else if (IS("do both")) {
    clean_all_stones();
    slay_all_monsters();
  } else if (IS("go down")) {
    if (!way_down_open()) broken("the way down is not open");
    wtx[0] = exit_x;
    wty[0] = exit_y;
    descend();
    if (state == ST_PLAY) chamber_wait = 0;
  } else if (IS("strike the whelp")) {
    if (!whelp_on) broken("there is no whelp");
    if (grid[whelp_ty][whelp_tx - 1] != C_WALL) {
      wtx[0] = (unsigned char)(whelp_tx - 1);
      wty[0] = whelp_ty;
      wdir[0] = D_RIGHT;
    } else {
      wtx[0] = (unsigned char)(whelp_tx + 1);
      wty[0] = whelp_ty;
      wdir[0] = D_LEFT;
    }
    wbolt_cd[0] = 0;
    tap(1, BB_FIRE);
    for (i = 0; i < 15 && whelp_on; ++i) frames(1);
    if (whelp_on) broken("bolt did not hit the whelp");
  } else if (IS("step on the gate")) {
    wtx[0] = (unsigned char)(gate_x[0] - 1);
    wty[0] = gate_y[0];
    wpx[0] = wtx[0];
    wpy[0] = wty[0];
    wstep[0] = 0;
    hold(1, BB_RIGHT);
    frames(2);
    hold(1, 0);
  } else if (IS("bolt at him")) {
    fire_at_warlock();
  } else if (IS("break wards")) {
    for (i = 0; i < n; ++i) {
      warlock_phase = 1;
      warlock_t = 50;
      fire_at_warlock();
    }
  } else if (IS("touch right stones")) {
    while (state == ST_SPELL && sc_showing) frames(1);
    for (i = 0; i < n; ++i) touch_spell_stone(sc_order[sc_idx]);
  } else if (IS("touch wrong stone")) {
    while (state == ST_SPELL && sc_showing) frames(1);
    for (i = 0; i < 5; ++i) {
      if (!sc_done[i] && i != sc_order[sc_idx]) {
        touch_spell_stone((unsigned char)i);
        break;
      }
    }
  } else if (IS("touch imp") || IS("touch wraith") || IS("touch hound") ||
             IS("touch gargoyle")) {
    touch(IS("touch imp")      ? MK_IMP
          : IS("touch wraith") ? MK_WRAITH
          : IS("touch hound")  ? MK_HOUND
                               : MK_GARGOYLE);
  } else if (IS("touch fireball")) {
    spawn_fireball((unsigned char)(wtx[0] + 1), wty[0], D_LEFT);
    frames(6);
  } else if (IS("second wizard joins")) {
    tap(2, BB_FIRE);
  } else
    return 0;
  return 1;
}

const char *spec_place(int row, int column) {
  int i;
  unsigned char tx, ty, c;
  if (row < 1 || row > MAP_H || column < 1 || column > MAP_W) return "nothing";
  tx = (unsigned char)(column - 1);
  ty = (unsigned char)(row - 1);
  if (walive[0] && wtx[0] == tx && wty[0] == ty) return "wizard";
  for (i = 0; i < MAX_MON; ++i) {
    if (mkind[i] && mtx[i] == tx && mty[i] == ty) {
      if (mkind[i] == MK_IMP) return "imp";
      if (mkind[i] == MK_WRAITH) return "wraith";
      if (mkind[i] == MK_HOUND) return "hound";
      if (mkind[i] == MK_GARGOYLE) return "gargoyle";
    }
  }
  c = grid[ty][tx];
  if (c == C_WALL) return "wall";
  if (c == C_STONE) return "cursed stone";
  if (c == C_EXIT) return "way down";
  if (c == C_GATE) return "gate";
  if (c == C_CIRCLE) return "circle";
  return "nothing";
}

/* How far the wizard has to walk to the nearest monster or stone, or to the way down once it is open: a share of all the squares. */
/* How many monsters step where another stands, in twenty minutes with a wizard they cannot hurt. */
static double in_one_another(void) {
  int try, t, i, j, now, together, met = 0;
  for (try = 0; try < 20; ++try) {
    spec_given("chamber", chamber);
    spec_given("its monsters are home", 1);
    for (together = t = 0; t < 3000; ++t) {
      whurt[0] = 100;
      frames(1);
      for (now = i = 0; i < MAX_MON; ++i)
        for (j = 0; j < i; ++j)
          now += mkind[i] && mkind[j] && mtx[i] == mtx[j] && mty[i] == mty[j];
      if (now > together) met += now - together;
      together = now;
    }
  }
  return met;
}

static double share_left(void) {
  static unsigned char walls[MAP_W * MAP_H], steps[MAP_W * MAP_H];
  static ai_word queue[MAP_W * MAP_H];
  AiMap m = {MAP_W * MAP_H, MAP_W, walls, steps, queue, 0, 0};
  int i, least = MAP_W * MAP_H;
  for (i = 0; i < MAP_W * MAP_H; ++i)
    walls[i] = grid[i / MAP_W][i % MAP_W] == C_WALL;
  ai_map_clear(&m);
  ai_map_goal(&m, (ai_word)(wty[0] * MAP_W + wtx[0]));
  ai_map_flood(&m, m.cells);
  for (i = 0; i < MAP_W * MAP_H; ++i)
    if ((grid[i / MAP_W][i % MAP_W] == C_STONE ||
         (way_down_open() && i == exit_y * MAP_W + exit_x)) &&
        steps[i] < least)
      least = steps[i];
  for (i = 0; i < MAX_MON; ++i)
    if (mkind[i] && steps[mty[i] * MAP_W + mtx[i]] < least)
      least = steps[mty[i] * MAP_W + mtx[i]];
  return least / (double)(MAP_W * MAP_H);
}

int spec_fact(const char *words, double *v) {
  int i, n;
  if (IS("chamber"))
    *v = chamber;
  else if (IS("seconds you last standing still") ||
           IS("seconds until the first is found, of many")) {
    int t, all = 0, try, soonest = 3000;
    for (try = 0; try < 100; ++try) {
      wlives[0] = 3;
      spec_given("chamber", chamber);
      spec_given("its monsters are home", 1);
      for (t = 0; t < 3000 && wlives[0] == 3; ++t, ++all) frames(1);
      if (t < soonest) soonest = t;
    }
    *v = (IS("seconds you last standing still") ? all / 100.0 : soonest) / 50.0;
  } else if (IS("monsters that step where another stands"))
    *v = in_one_another();
  else if (IS("what is left to do, share away"))
    *v = share_left();
  else if (IS("lives"))
    *v = wlives[0];
  else if (IS("score"))
    *v = (double)score;
  else if (IS("wizards"))
    *v = (walive[0] ? 1 : 0) + (two_player && walive[1] ? 1 : 0);
  else if (IS("went"))
    *v = abs((int)wtx[0] - (int)wstart_tx[0]) +
         abs((int)wty[0] - (int)wstart_ty[0]);
  else if (IS("bolts")) {
    for (n = i = 0; i < MAX_BOLTS; ++i) n += bon[i] != 0;
    *v = n;
  } else if (IS("bolts cast"))
    *v = bolts_cast;
  else if (IS("monsters"))
    *v = mon_left;
  else if (IS("reveals"))
    *v = reveals_cast;
  else if (IS("wraith shows")) {
    for (i = 0; i < MAX_MON && mkind[i] != MK_WRAITH; ++i);
    *v = i < MAX_MON ? wraith_visible((unsigned char)i) : 0;
  } else if (IS("stones left"))
    *v = stones_left;
  else if (IS("hound is where the light was")) {
    for (i = 0; i < MAX_MON && mkind[i] != MK_HOUND; ++i);
    *v = (i < MAX_MON && mtx[i] == reveal_x && mty[i] == reveal_y) ? 1 : 0;
  } else if (IS("monster went"))
    *v = msteps[0];
  else if (IS("monster speed")) {
    unsigned char iv = mon_step_interval(0);
    *v = iv ? 50.0 / iv : 0.0;
  } else if (IS("wings are up")) {
    for (i = 0; i < MAX_MON && mkind[i] != MK_GARGOYLE; ++i);
    *v = i < MAX_MON ? mwings[i] : 0;
  } else if (IS("fireballs cast"))
    *v = fireballs_cast;
  else if (IS("fireball goes")) {
    static const int dir_map[4] = {1, 2, 3, 4};
    *v = dir_map[last_fb_dir & 3];
  } else if (IS("fireballs")) {
    for (n = i = 0; i < MAX_FB; ++i) n += fbon[i] != 0;
    *v = n;
  } else if (IS("potions in a hundred"))
    *v = slay_total ? 100.0 * slay_pots / slay_total : 0;
  else if (IS("gold in ten"))
    *v = slay_pots ? 10.0 * slay_gold / slay_pots : 0;
  else if (IS("haste in ten"))
    *v = slay_pots ? 10.0 * slay_haste / slay_pots : 0;
  else if (IS("lives in ten"))
    *v = slay_pots ? 10.0 * slay_life / slay_pots : 0;
  else if (IS("potions")) {
    for (n = i = 0; i < MAX_POT; ++i) n += pot_kind[i] != PK_NONE;
    *v = n;
  } else if (IS("way down is open"))
    *v = way_down_open();
  else if (IS("the way down says"))
    *v = left_to_do();
  else if (IS("what to press shows"))
    *v = stone_beside(0) < stone_n;
  else if (IS("wisp"))
    *v = wisp_shows();
  else if (IS("wisp at a stone"))
    *v = wisp_shows() && grid[next_y][next_x] == C_STONE;
  else if (IS("wisp at a monster"))
    *v = wisp_shows() && mon_at(next_x, next_y, MAX_MON);
  else if (IS("wisp at the way down"))
    *v = wisp_shows() && grid[next_y][next_x] == C_EXIT;
  else if (IS("whelp"))
    *v = whelp_on;
  else if (IS("next chamber pays double"))
    *v = double_next;
  else if (IS("whelp steps"))
    *v = whelp_steps;
  else if (IS("chamber pays double"))
    *v = double_active;
  else if (IS("at the far gate"))
    *v = (gate_n == 2 && wtx[0] == gate_x[1] && wty[0] == gate_y[1]) ? 1 : 0;
  else if (IS("gate is open"))
    *v = gate_cd == 0;
  else if (IS("he lingers"))
    *v = warlock_phase == 1;
  else if (IS("circle"))
    *v = warlock_circle + 1;
  else if (IS("wards"))
    *v = warlock_wards;
  else if (IS("circles sealed"))
    *v =
      circle_sealed[0] + circle_sealed[1] + circle_sealed[2] + circle_sealed[3];
  else if (IS("in the spell circle"))
    *v = state == ST_SPELL;
  else if (IS("stones are showing"))
    *v = (state == ST_SPELL && sc_showing) ? 1 : 0;
  else if (IS("wizard is down"))
    *v = wdown[0] > 0;
  else if (IS("monsters at the start")) {
    for (n = i = 0; i < MAX_MON; ++i)
      if (mkind[i] && mtx[i] == wstart_tx[0] && mty[i] == wstart_ty[0]) ++n;
    *v = n;
  } else if (IS("game over"))
    *v = (state == ST_CONT || state == ST_TITLE) ? 1 : 0;
  else if (IS("second lives"))
    *v = wlives[1];
  else if (IS("mirrored"))
    *v = is_mirrored(chamber);
  else if (IS("extra imps"))
    *v = extra_imp_count(chamber);
  else
    return 0;
  return 1;
}

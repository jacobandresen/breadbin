/* Warlock - candlelit dungeon maze shooter (1P or 2P co-op), implementing
 * blip-spec/warlock.spec for the C64.
 *
 *   joystick 4-way  walk & aim       tap fire   cast bolt (hold: 6/sec)
 *   hold fire       cast Reveal (shows wraiths, cleans adjacent stone, calls hounds)
 *   bolt right after Reveal = piercing Arcane Lance!
 *
 * Cleanse every cursed stone and slay every monster to open the way down. */

#include "bb.h"
#include "assets.h"

#define MAP_W     15
#define MAP_H     13
#define OX_CHAR   5
#define OX_PX     40

#define MAX_BOLTS 3
#define MAX_FB    6
#define MAX_MON   10
#define MAX_POT   6

enum { D_UP, D_RIGHT, D_DOWN, D_LEFT };
static const signed char ddx[4] = {0, 1, 0, -1};
static const signed char ddy[4] = {-1, 0, 1, 0};

enum { C_FLOOR, C_WALL, C_STONE, C_CLEAN, C_EXIT, C_GATE, C_CIRCLE };
enum { ST_TITLE, ST_PLAY, ST_SPELL, ST_CONT };
enum { MK_NONE, MK_IMP, MK_WRAITH, MK_HOUND, MK_GARGOYLE };
enum { PK_NONE, PK_GOLD, PK_HASTE, PK_LIFE };

static const char *const chamber_maps[6][MAP_H] = {
  {/* Chamber 1: The Undercroft */
   "===============", "=A            =", "=  ==    ==   =", "=          i  =",
   "=    ==       =", "=         ==  =", "= ==   o   == =", "=         =   =",
   "=   ==        =", "=           i =", "=      ==  == =", "=            >=",
   "==============="},
  {/* Chamber 2: The Bone Crypt */
   "===============", "=A     o      =", "= ==== ====   =", "=    =   w=   =",
   "=    =    =   =", "=             =", "= ==== ====   =", "=   w  o      =",
   "=   === ===   =", "=             =", "=             =", "=            >=",
   "==============="},
  {/* Chamber 3: The Kennels */
   "===============", "=A  ===h  === =", "=   =     =   =", "=   =  =  =   =",
   "=      o      =", "= ==  ==  === =", "=          i  =", "= ===    ===  =",
   "=      o      =", "=   ==  ==    =", "=             =", "=            >=",
   "==============="},
  {/* Chamber 4: The Hall of Gates */
   "===============", "=A   i   i   *=", "=   ===   === =", "=   =     =   =",
   "=   =     =   =", "=      o   w  =", "=   ===   === =", "=      o      =",
   "=   =     =   =", "=   =     =   =", "=   ===   === =", "=*           >=",
   "==============="},
  {/* Chamber 5: The Gargoyle Gallery */
   "===============", "=A   = o =    =", "= == = = = == =", "= =      = =  =",
   "= = === = ==  =", "=  i=  g=  =  =", "=    ===      =", "=  = = = =    =",
   "= ==   g  =   =", "= =  = =  =   =", "=    = = =    =", "=      o     >=",
   "==============="},
  {/* Chamber 6: The Warlock's Sanctum */
   "===============", "=A     O     o=", "= ====  ====  =", "= =        =  =",
   "= =  ====  =  =", "= =  =  =  =  =", "= = O=  = O=  =", "=  ==    ==   =",
   "=   =  ==     =", "=  w =  =  w  =", "=             =", "=      >     o=",
   "==============="}};

static const char *const chamber_names[6] = {
  "THE UNDERCROFT",    "THE BONE CRYPT",   "THE KENNELS",
  "THE HALL OF GATES", "GARGOYLE GALLERY", "WARLOCK'S SANCTUM"};

static const unsigned char sc_sx[5] = {7, 11, 9, 5, 3};
static const unsigned char sc_sy[5] = {3, 5, 9, 9, 5};

static unsigned char grid[MAP_H][MAP_W];
static unsigned char state;
static unsigned char chamber, two_player, stones_left, fell_in_chamber;
static unsigned char double_active, double_next;
static unsigned char chamber_wait;
static unsigned int cont_t;
static unsigned long score, best;

static unsigned char wtx[2], wty[2], wpx[2], wpy[2], wdir[2];
static unsigned char wstep[2], wstep_max[2], wlives[2], walive[2];
static unsigned char wdown[2], whurt[2], wbolt_cd[2], wfire_hold[2];
static unsigned int whaste[2];
static unsigned char wstart_tx[2], wstart_ty[2];

static unsigned char bon[MAX_BOLTS], bdir[MAX_BOLTS], blance[MAX_BOLTS],
  bowner[MAX_BOLTS];
static int bx[MAX_BOLTS], by[MAX_BOLTS];
static unsigned int bolts_cast;

static unsigned char fbon[MAX_FB], fbdir[MAX_FB];
static int fbx[MAX_FB], fby[MAX_FB];
static unsigned int fireballs_cast;
static unsigned char last_fb_dir;

static unsigned char mkind[MAX_MON], mtx[MAX_MON], mty[MAX_MON], mdir[MAX_MON],
  mroam[MAX_MON];
static unsigned char mstep[MAX_MON], mflick[MAX_MON], mpounce[MAX_MON];
static unsigned char malert[MAX_MON], mdestx[MAX_MON], mdesty[MAX_MON];
static unsigned char mwings[MAX_MON], mfire_t[MAX_MON];
static unsigned int msteps[MAX_MON];
static unsigned char mon_left, mon_init;

static unsigned char whelp_on, whelp_done, whelp_tx, whelp_ty, whelp_dir,
  whelp_step_t;
static unsigned int whelp_t, whelp_steps;

static unsigned char warlock_wards, warlock_circle, warlock_phase, warlock_t;
static unsigned char circle_x[4], circle_y[4], circle_sealed[4];

static unsigned char pot_kind[MAX_POT], pot_tx[MAX_POT], pot_ty[MAX_POT];
static unsigned int pot_t[MAX_POT];

static unsigned char gate_n, gate_x[2], gate_y[2], gate_cd;
static unsigned char exit_x, exit_y;

static unsigned char reveal_t, reveal_cd, lance_win, reveal_x, reveal_y;
static unsigned int reveals_cast;

static unsigned char sc_showing, sc_idx, sc_order[5], sc_done[5];
static unsigned int sc_t;

static unsigned char bfs_q[MAP_W * MAP_H];
static unsigned char bfs_dist[MAP_W * MAP_H];

static unsigned char is_mirrored(unsigned char ch) {
  return (unsigned char)((((ch - 1) / 6) & 1) != 0);
}

static unsigned char extra_imp_count(unsigned char ch) {
  if (ch <= 6) return 0;
  return (ch - 6 > 5) ? 5 : (unsigned char)(ch - 6);
}

static unsigned char way_down_open(void) {
  return (unsigned char)(stones_left == 0 && mon_left == 0 && !whelp_on &&
                         warlock_wards == 0);
}

static void add_score(unsigned int pts) {
  score += double_active ? (unsigned long)pts * 2UL : (unsigned long)pts;
}

static unsigned char is_torch_cell(unsigned char tx, unsigned char ty) {
  return (
    unsigned char)(((tx == 0 || tx == MAP_W - 1) && (ty == 3 || ty == 9)) ||
                   (tx == 4 && ty == 2) || (tx == 10 && ty == 2) ||
                   (tx == 5 && ty == 8) || (tx == 10 && ty == 8));
}

static unsigned char near_light(unsigned char tx, unsigned char ty) {
  unsigned char r = 0, v;
  if (ty > 0) {
    v = grid[ty - 1][tx];
    if (v == C_CLEAN) return 2;
    if (v == C_STONE || v == C_CIRCLE || is_torch_cell(tx, ty - 1)) r = 1;
  }
  if (ty + 1 < MAP_H) {
    v = grid[ty + 1][tx];
    if (v == C_CLEAN) return 2;
    if (v == C_STONE || v == C_CIRCLE || is_torch_cell(tx, ty + 1)) r = 1;
  }
  if (tx > 0) {
    v = grid[ty][tx - 1];
    if (v == C_CLEAN) return 2;
    if (v == C_STONE || v == C_CIRCLE || is_torch_cell(tx - 1, ty)) r = 1;
  }
  if (tx + 1 < MAP_W) {
    v = grid[ty][tx + 1];
    if (v == C_CLEAN) return 2;
    if (v == C_STONE || v == C_CIRCLE || is_torch_cell(tx + 1, ty)) r = 1;
  }
  return r;
}

static void draw_cell(unsigned char tx, unsigned char ty) {
  unsigned char cx = (unsigned char)(OX_CHAR + (tx << 1));
  unsigned char c = grid[ty][tx];
  unsigned char t = 32, col = BB_BLACK;
  unsigned char cy, k, lt;
  unsigned int off;

  if (ty == 0 || ty == MAP_H - 1) return;
  cy = (unsigned char)(1 + ((ty - 1) << 1));
  off = (unsigned int)cy * 40 + cx;

  if (c == C_WALL) {
    t = TILE_WALL;
    lt = near_light(tx, ty);
    col = lt == 2 ? BB_ORANGE : lt == 1 ? BB_GREY : BB_DARKGREY;
  } else if (c == C_FLOOR) {
    lt = near_light(tx, ty);
    if (lt == 2) {
      t = TILE_COBBLE;
      col = BB_ORANGE;
    } else if (lt == 1) {
      t = TILE_COBBLE;
      col = BB_BROWN;
    } else if (((tx + ty) & 1) == 0) {
      t = TILE_COBBLE;
      col = BB_DARKGREY;
    }
  } else if (c == C_STONE) {
    t = TILE_RUNE;
    col = BB_PURPLE;
  } else if (c == C_CLEAN) {
    t = TILE_LIT_RUNE;
    col = BB_CYAN;
  } else if (c == C_EXIT) {
    t = way_down_open() ? TILE_LIT_RUNE : 32;
    col = way_down_open() ? BB_YELLOW : BB_BLACK;
  } else if (c == C_GATE) {
    t = TILE_RUNE;
    col = gate_cd ? BB_RED : BB_LIGHTBLUE;
  } else if (c == C_CIRCLE) {
    t = TILE_LIT_RUNE;
    col = BB_ORANGE;
  }

  for (k = 0; k < MAX_POT; ++k) {
    if (pot_kind[k] && pot_tx[k] == tx && pot_ty[k] == ty) {
      t = TILE_TORCH;
      col = pot_kind[k] == PK_GOLD    ? BB_YELLOW
            : pot_kind[k] == PK_HASTE ? BB_CYAN
                                      : BB_PINK;
      break;
    }
  }

  /* Wall torches & red dungeon banners on perimeter and interior ledges */
  if (c == C_WALL && (((tx == 0 || tx == MAP_W - 1) && (ty == 3 || ty == 9)) ||
                      (tx == 4 && ty == 2) || (tx == 10 && ty == 2) ||
                      (tx == 5 && ty == 8) || (tx == 10 && ty == 8))) {
    if (tx == 0) {
      BB_SCREEN[off] = TILE_WALL;
      BB_COLOR[off] = BB_DARKGREY;
      BB_SCREEN[off + 40] = TILE_WALL;
      BB_COLOR[off + 40] = BB_DARKGREY;
      BB_SCREEN[off + 1] = TILE_TORCH;
      BB_COLOR[off + 1] = BB_ORANGE;
      BB_SCREEN[off + 41] = TILE_WALL;
      BB_COLOR[off + 41] = BB_BROWN;
    } else if (tx == MAP_W - 1) {
      BB_SCREEN[off] = TILE_TORCH;
      BB_COLOR[off] = BB_ORANGE;
      BB_SCREEN[off + 40] = TILE_WALL;
      BB_COLOR[off + 40] = BB_BROWN;
      BB_SCREEN[off + 1] = TILE_WALL;
      BB_COLOR[off + 1] = BB_DARKGREY;
      BB_SCREEN[off + 41] = TILE_WALL;
      BB_COLOR[off + 41] = BB_DARKGREY;
    } else {
      BB_SCREEN[off] = TILE_BANNER;
      BB_COLOR[off] = BB_RED;
      BB_SCREEN[off + 1] = TILE_TORCH;
      BB_COLOR[off + 1] = BB_ORANGE;
      BB_SCREEN[off + 40] = TILE_WALL;
      BB_COLOR[off + 40] = BB_BROWN;
      BB_SCREEN[off + 41] = TILE_WALL;
      BB_COLOR[off + 41] = BB_BROWN;
    }
    return;
  }

  /* Slimmer perimeter walls: outer edge black, inner edge dark stone for a spacious crypt */
  if (c == C_WALL && (tx == 0 || tx == MAP_W - 1)) {
    if (tx == 0) {
      BB_SCREEN[off] = 32;
      BB_COLOR[off] = BB_BLACK;
      BB_SCREEN[off + 40] = 32;
      BB_COLOR[off + 40] = BB_BLACK;
      BB_SCREEN[off + 1] = TILE_WALL;
      BB_COLOR[off + 1] = col;
      BB_SCREEN[off + 41] = TILE_WALL;
      BB_COLOR[off + 41] = col;
    } else {
      BB_SCREEN[off] = TILE_WALL;
      BB_COLOR[off] = col;
      BB_SCREEN[off + 40] = TILE_WALL;
      BB_COLOR[off + 40] = col;
      BB_SCREEN[off + 1] = 32;
      BB_COLOR[off + 1] = BB_BLACK;
      BB_SCREEN[off + 41] = 32;
      BB_COLOR[off + 41] = BB_BLACK;
    }
    return;
  }

  BB_SCREEN[off] = t;
  BB_COLOR[off] = col;
  BB_SCREEN[off + 1] = t;
  BB_COLOR[off + 1] = col;
  BB_SCREEN[off + 40] = t;
  BB_COLOR[off + 40] = col;
  BB_SCREEN[off + 41] = t;
  BB_COLOR[off + 41] = col;
}

static void draw_cell_and_neighbors(unsigned char tx, unsigned char ty) {
  unsigned char d, nx, ny;
  draw_cell(tx, ty);
  for (d = 0; d < 4; ++d) {
    nx = (unsigned char)(tx + ddx[d]);
    ny = (unsigned char)(ty + ddy[d]);
    if (nx < MAP_W && ny < MAP_H) draw_cell(nx, ny);
  }
}

static void draw_map(void) {
  unsigned char x, y;
  bb_cls(32, BB_BLACK);
  for (y = 1; y < MAP_H - 1; ++y) {
    for (x = 0; x < MAP_W; ++x) draw_cell(x, y);
  }
}

static unsigned char str_len(const char *s) {
  unsigned char n = 0;
  while (s[n]) ++n;
  return n;
}

static void clear_chamber_banner(void) {
  unsigned char x, y;
  for (y = 4; y <= 7; ++y) {
    for (x = 0; x < MAP_W; ++x) draw_cell(x, y);
  }
}

static void draw_chamber_banner(void) {
  const char *name = chamber_names[(chamber - 1) % 6];
  unsigned char len = str_len(name);
  unsigned char x, y, cx;
  for (y = 9; y <= 13; ++y) {
    for (x = 7; x <= 32; ++x) bb_set_tile_col(x, y, 32, BB_BLACK);
  }
  cx = (unsigned char)((40 - len) >> 1);
  bb_text(cx, 10, name, BB_YELLOW);
  if (double_active) {
    bb_text(8, 12, "THIS CHAMBER PAYS DOUBLE", BB_GREY);
  } else {
    bb_text(15, 12, "CHAMBER", BB_ORANGE);
    bb_num(23, 12, chamber, 2, BB_WHITE);
  }
}

static void hud(void) {
  const char *name;
  unsigned char i, len, cx;

  /* Top bar (row 0): gold score on left, red hearts on right */
  bb_set_tile_col(1, 0, TILE_LIT_RUNE, BB_YELLOW);
  bb_num32(3, 0, score, 5, BB_WHITE);
  bb_text(10, 0, "CH", BB_ORANGE);
  bb_num(12, 0, chamber, 2, BB_YELLOW);

  if (two_player) {
    bb_text(20, 0, "P2", BB_LIGHTGREEN);
    for (i = 0; i < 6; ++i) {
      bb_set_tile_col((unsigned char)(23 + i), 0,
                      i < wlives[1] ? TILE_BANNER : 32,
                      i < wlives[1] ? BB_LIGHTGREEN : BB_BLACK);
    }
  } else {
    bb_text(20, 0, "         ", BB_BLACK);
  }
  for (i = 0; i < 6; ++i) {
    bb_set_tile_col((unsigned char)(33 + i), 0,
                    i < wlives[0] ? TILE_BANNER : 32,
                    i < wlives[0] ? BB_RED : BB_BLACK);
  }

  /* Bottom status bar (rows 23-24) */
  bb_text(1, 23, "P1", BB_LIGHTBLUE);
  bb_text(9, 23, "                     ", BB_BLACK);
  name =
    (state == ST_SPELL) ? "SPELL CIRCLE" : chamber_names[(chamber - 1) % 6];
  len = str_len(name);
  cx = (unsigned char)((40 - len) >> 1);
  bb_text(cx, 23, name, BB_ORANGE);
  bb_text(31, 23, "F:", BB_ORANGE);
  bb_num(33, 23, mon_left, 2, BB_WHITE);
  bb_text(36, 23, "S:", BB_PURPLE);
  bb_num(38, 23, stones_left, 1, BB_WHITE);

  if (lance_win)
    bb_text(1, 24, "LANCE! ", BB_CYAN);
  else if (reveal_cd)
    bb_text(1, 24, "REVEAL ", BB_DARKGREY);
  else
    bb_text(1, 24, "REVEAL ", BB_LIGHTBLUE);

  if (warlock_wards) {
    bb_text(15, 24, "WARDS ", BB_PURPLE);
    bb_num(21, 24, warlock_wards, 1, BB_WHITE);
    bb_text(22, 24, "   ", BB_BLACK);
  } else if (way_down_open()) {
    bb_text(15, 24, "EXIT OPEN!", BB_YELLOW);
  } else {
    /* Compact live gold-framed chamber minimap strip */
    unsigned char mx, my, pcol = (unsigned char)(16 + (wtx[0] >> 1));
    BB_SCREEN[24 * 40 + 15] = 91;
    BB_COLOR[24 * 40 + 15] = BB_ORANGE;
    BB_SCREEN[24 * 40 + 24] = 93;
    BB_COLOR[24 * 40 + 24] = BB_ORANGE;
    for (mx = 0; mx < 8; ++mx) {
      unsigned char ch = 45, cc = BB_DARKGREY;
      for (my = 2; my < MAP_H - 2; ++my) {
        if (grid[my][(unsigned char)(mx << 1)] == C_STONE) {
          ch = 42;
          cc = BB_PURPLE;
          break;
        }
      }
      if ((unsigned char)(16 + mx) == pcol) {
        ch = 42;
        cc = BB_YELLOW;
      }
      BB_SCREEN[24 * 40 + 16 + mx] = ch;
      BB_COLOR[24 * 40 + 16 + mx] = cc;
    }
  }

  if (double_active)
    bb_text(31, 24, "DOUBLE  ", BB_YELLOW);
  else if (two_player)
    bb_text(31, 24, "2P CO-OP", BB_LIGHTGREEN);
  else
    bb_text(31, 24, "        ", BB_BLACK);
}

static unsigned char mon_at(unsigned char tx, unsigned char ty,
                            unsigned char skip) {
  unsigned char i;
  for (i = 0; i < MAX_MON; ++i) {
    if (i != skip && mkind[i] && mtx[i] == tx && mty[i] == ty) return 1;
  }
  return 0;
}

static unsigned char wiz_at(unsigned char tx, unsigned char ty) {
  unsigned char p;
  for (p = 0; p < (two_player ? 2 : 1); ++p) {
    if (walive[p] && !wdown[p] && wtx[p] == tx && wty[p] == ty) return 1;
  }
  return 0;
}

static unsigned char cell_blocked_walk(unsigned char tx, unsigned char ty) {
  if (tx >= MAP_W || ty >= MAP_H) return 1;
  if (grid[ty][tx] == C_WALL) return 1;
  if (grid[ty][tx] == C_GATE && gate_cd > 0) return 1;
  return 0;
}

static unsigned char mon_step_interval(unsigned char i) {
  unsigned char fast =
    (unsigned char)(mon_init > 1 && mon_left <= (mon_init >> 1));
  if (mkind[i] == MK_IMP) return fast ? 21 : 25;
  if (mkind[i] == MK_WRAITH) return fast ? 18 : 22;
  if (mkind[i] == MK_HOUND) return malert[i] ? 13 : 27;
  return 0;
}

static unsigned char spawn_monster(unsigned char kind, unsigned char tx,
                                   unsigned char ty, unsigned char dir,
                                   unsigned char roam) {
  unsigned char i;
  for (i = 0; i < MAX_MON; ++i) {
    if (!mkind[i]) {
      mkind[i] = kind;
      mtx[i] = tx;
      mty[i] = ty;
      mdir[i] = dir;
      mroam[i] = roam;
      msteps[i] = 0;
      mflick[i] = 0;
      mpounce[i] = 0;
      malert[i] = 0;
      mdestx[i] = tx;
      mdesty[i] = ty;
      mwings[i] = 0;
      mfire_t[i] = 154;
      mstep[i] = mon_step_interval(i);
      ++mon_left;
      return i;
    }
  }
  return MAX_MON;
}

static unsigned char wraith_visible(unsigned char i) {
  unsigned char x, y, dx, dy;
  if (mkind[i] != MK_WRAITH) return 1;
  if (reveal_t > 0) return 1;
  if (mpounce[i] > 0) return 1;
  if (mflick[i] >= 50) return 1;
  for (y = 0; y < MAP_H; ++y) {
    for (x = 0; x < MAP_W; ++x) {
      if (grid[y][x] == C_CLEAN) {
        dx = mtx[i] > x ? (unsigned char)(mtx[i] - x)
                        : (unsigned char)(x - mtx[i]);
        dy = mty[i] > y ? (unsigned char)(mty[i] - y)
                        : (unsigned char)(y - mty[i]);
        if ((unsigned char)(dx + dy) <= 2) return 1;
      }
    }
  }
  return 0;
}

static unsigned char try_drop_potion(unsigned char tx, unsigned char ty) {
  unsigned char r, k, kind;
  if (bb_rnd() >= 46) return PK_NONE;
  bb_rnd();
  r = bb_rnd();
  if (r < 128)
    kind = PK_GOLD;
  else if (r < 231)
    kind = PK_HASTE;
  else
    kind = PK_LIFE;
  for (k = 0; k < MAX_POT; ++k) {
    if (!pot_kind[k]) {
      pot_kind[k] = kind;
      pot_tx[k] = tx;
      pot_ty[k] = ty;
      pot_t[k] = 450;
      draw_cell(tx, ty);
      return kind;
    }
  }
  return kind;
}

static void spawn_whelp(void) {
  unsigned char x, y;
  if (whelp_done || chamber < 2 || (chamber % 6) == 0) return;
  whelp_done = 1;
  whelp_on = 1;
  whelp_t = 350;
  whelp_step_t = 18;
  whelp_steps = 0;
  whelp_dir = D_RIGHT;
  whelp_tx = 7;
  whelp_ty = 5;
  if (grid[whelp_ty][whelp_tx] == C_WALL) {
    for (y = 1; y < MAP_H - 1; ++y) {
      for (x = 1; x < MAP_W - 1; ++x) {
        if (grid[y][x] != C_WALL) {
          whelp_tx = x;
          whelp_ty = y;
          y = MAP_H;
          break;
        }
      }
    }
  }
  bb_music(SONG_WHELP);
  bb_sfx(SFX_REVEAL);
}

static void kill_monster(unsigned char i) {
  unsigned char k = mkind[i];
  unsigned int pts = k == MK_IMP      ? 100
                     : k == MK_WRAITH ? 200
                     : k == MK_HOUND  ? 250
                                      : 300;
  if (!k) return;
  add_score(pts);
  mkind[i] = MK_NONE;
  if (mon_left) --mon_left;
  try_drop_potion(mtx[i], mty[i]);
  bb_sfx(SFX_BOOM);
  if (mon_left == 0) spawn_whelp();
  draw_cell(exit_x, exit_y);
  hud();
}

static void spawn_fireball(unsigned char tx, unsigned char ty,
                           unsigned char dir) {
  unsigned char i;
  for (i = 0; i < MAX_FB; ++i) {
    if (!fbon[i]) {
      fbon[i] = 1;
      fbdir[i] = dir;
      fbx[i] = (int)tx * 16 + 8;
      fby[i] = (int)ty * 16 + 8;
      ++fireballs_cast;
      last_fb_dir = dir;
      bb_sfx(SFX_BOLT);
      return;
    }
  }
}

static void start_chamber(void) {
  unsigned char idx = (unsigned char)((chamber - 1) % 6);
  unsigned char mir = is_mirrored(chamber);
  unsigned char x, y, tx, c, ci, ex, i;

  bb_spr_all_hide();
  bb_split(0, 0, BB_BLACK, BB_BLACK);
  bb_split(1, 1, BB_BLACK, BB_BLACK);
  bb_split(2, 23, BB_BLACK, BB_BLACK);
  bb_splits_on(3);

  double_active = double_next;
  double_next = 0;
  fell_in_chamber = 0;
  chamber_wait = 50;
  stones_left = 0;
  mon_left = 0;
  gate_n = 0;
  gate_cd = 0;
  reveal_t = 0;
  reveal_cd = 0;
  lance_win = 0;
  whelp_on = 0;
  whelp_done = 0;
  whelp_t = 0;
  whelp_steps = 0;
  warlock_wards = 0;
  warlock_circle = 0;
  warlock_phase = 0;
  warlock_t = 90;
  for (i = 0; i < 4; ++i) circle_sealed[i] = 0;
  for (i = 0; i < MAX_BOLTS; ++i) bon[i] = 0;
  for (i = 0; i < MAX_FB; ++i) fbon[i] = 0;
  for (i = 0; i < MAX_MON; ++i) mkind[i] = MK_NONE;
  for (i = 0; i < MAX_POT; ++i) pot_kind[i] = PK_NONE;

  ci = 0;
  wstart_tx[0] = mir ? (MAP_W - 2) : 1;
  wstart_ty[0] = 1;

  for (y = 0; y < MAP_H; ++y) {
    for (x = 0; x < MAP_W; ++x) {
      tx = mir ? (unsigned char)(MAP_W - 1 - x) : x;
      c = (unsigned char)chamber_maps[idx][y][x];
      grid[y][tx] = C_FLOOR;
      if (c == '=')
        grid[y][tx] = C_WALL;
      else if (c == 'A') {
        wstart_tx[0] = tx;
        wstart_ty[0] = y;
      } else if (c == 'o') {
        grid[y][tx] = C_STONE;
        ++stones_left;
      } else if (c == '>') {
        grid[y][tx] = C_EXIT;
        exit_x = tx;
        exit_y = y;
        if (idx == 5 && ci < 4) {
          circle_x[ci] = tx;
          circle_y[ci] = y;
          ++ci;
        }
      } else if (c == '*') {
        grid[y][tx] = C_GATE;
        if (gate_n < 2) {
          gate_x[gate_n] = tx;
          gate_y[gate_n] = y;
          ++gate_n;
        }
      } else if (c == 'O') {
        grid[y][tx] = C_CIRCLE;
        if (ci < 4) {
          circle_x[ci] = tx;
          circle_y[ci] = y;
          ++ci;
        }
      } else if (c == 'i')
        spawn_monster(MK_IMP, tx, y, mir ? D_RIGHT : D_LEFT, 1);
      else if (c == 'w')
        spawn_monster(MK_WRAITH, tx, y, mir ? D_RIGHT : D_LEFT, 1);
      else if (c == 'h')
        spawn_monster(MK_HOUND, tx, y, D_DOWN, 1);
      else if (c == 'g')
        spawn_monster(MK_GARGOYLE, tx, y, D_UP, 1);
    }
  }

  /* Extra imps past chamber 6 */
  ex = extra_imp_count(chamber);
  for (y = MAP_H - 2; y >= 1 && ex > 0; --y) {
    for (x = MAP_W - 2; x >= 1 && ex > 0; --x) {
      if (grid[y][x] == C_FLOOR && !mon_at(x, y, MAX_MON) &&
          (x != wstart_tx[0] || y != wstart_ty[0]) && (x > 3 || y > 3)) {
        spawn_monster(MK_IMP, x, y, D_LEFT, 1);
        --ex;
      }
    }
  }
  mon_init = mon_left;

  if (idx == 5) {
    warlock_wards = 4;
    warlock_circle = 0;
    warlock_phase = 0;
    warlock_t = 90;
  }

  /* Position wizards; revive dead joined wizard with 1 life */
  wstart_tx[1] = wstart_tx[0];
  wstart_ty[1] = (unsigned char)(wstart_ty[0] + 1);
  if (grid[wstart_ty[1]][wstart_tx[1]] == C_WALL) wstart_ty[1] = wstart_ty[0];

  for (i = 0; i < 2; ++i) {
    if (i == 1 && !two_player) continue;
    if (!walive[i] && wlives[i] == 0) {
      wlives[i] = 1;
      walive[i] = 1;
    }
    wtx[i] = wstart_tx[i];
    wty[i] = wstart_ty[i];
    wpx[i] = wtx[i];
    wpy[i] = wty[i];
    wdir[i] = mir ? D_LEFT : D_RIGHT;
    wstep[i] = 0;
    wstep_max[i] = 6;
    wdown[i] = 0;
    whurt[i] = 0;
    whaste[i] = 0;
    wbolt_cd[i] = 0;
    wfire_hold[i] = 0;
  }

  state = ST_PLAY;
  draw_map();
  draw_chamber_banner();
  hud();
}

static void start_spell_circle(void) {
  unsigned char i, j, tmp;
  bb_spr_all_hide();
  state = ST_SPELL;
  sc_showing = 1;
  sc_t = 175;
  sc_idx = 0;
  for (i = 0; i < 5; ++i) {
    sc_order[i] = i;
    sc_done[i] = 0;
  }
  for (i = 4; i > 0; --i) {
    j = (unsigned char)(bb_rnd() % (unsigned char)(i + 1));
    tmp = sc_order[i];
    sc_order[i] = sc_order[j];
    sc_order[j] = tmp;
  }
  for (i = 0; i < MAP_H; ++i) {
    for (j = 0; j < MAP_W; ++j) {
      grid[i][j] = (i == 0 || i == MAP_H - 1 || j == 0 || j == MAP_W - 1)
                     ? C_WALL
                     : C_FLOOR;
    }
  }
  for (i = 0; i < 5; ++i) grid[sc_sy[i]][sc_sx[i]] = C_STONE;
  for (i = 0; i < 2; ++i) {
    if (i == 1 && !two_player) continue;
    wtx[i] = 7;
    wty[i] = 6;
    wpx[i] = 7;
    wpy[i] = 6;
    wdir[i] = D_UP;
    wstep[i] = 0;
    wdown[i] = 0;
  }
  draw_map();
  hud();
}

static void touch_spell_stone(unsigned char k) {
  if (sc_showing || k >= 5 || sc_done[k]) return;
  if (k == sc_order[sc_idx]) {
    sc_done[k] = 1;
    ++sc_idx;
    score += (unsigned long)sc_idx * 100UL;
    grid[sc_sy[k]][sc_sx[k]] = C_CLEAN;
    draw_cell(sc_sx[k], sc_sy[k]);
    bb_sfx(SFX_RUNE);
    hud();
    if (sc_idx == 5) {
      ++chamber;
      start_chamber();
    }
  } else {
    bb_sfx(SFX_BOOM);
    ++chamber;
    start_chamber();
  }
}

static void cast_bolt(unsigned char p) {
  unsigned char i;
  if (state != ST_PLAY || chamber_wait || !walive[p] || wdown[p]) return;
  if (wbolt_cd[p] > 0) return;
  for (i = 0; i < MAX_BOLTS; ++i) {
    if (!bon[i]) {
      bon[i] = 1;
      bdir[i] = wdir[p];
      bowner[i] = p;
      bx[i] = (int)wtx[p] * 16 + 8;
      by[i] = (int)wty[p] * 16 + 8;
      blance[i] = lance_win > 0 ? 1 : 0;
      wbolt_cd[p] = 9;
      ++bolts_cast;
      bb_sfx(SFX_BOLT);
      return;
    }
  }
}

static void cast_reveal(unsigned char p) {
  unsigned char i, tx, ty, nx, ny;
  if (state != ST_PLAY || chamber_wait || !walive[p] || wdown[p]) return;
  if (reveal_cd > 0) return;
  reveal_t = 175;
  reveal_cd = 124;
  lance_win = 20;
  reveal_x = wtx[p];
  reveal_y = wty[p];
  ++reveals_cast;
  bb_sfx(SFX_REVEAL);
  bb_split(1, 1, BB_BLUE, BB_CYAN);

  /* Cleanse any cursed stone orthogonally adjacent (or under wizard) */
  tx = wtx[p];
  ty = wty[p];
  for (i = 0; i < 4; ++i) {
    nx = (unsigned char)(tx + ddx[i]);
    ny = (unsigned char)(ty + ddy[i]);
    if (nx < MAP_W && ny < MAP_H && grid[ny][nx] == C_STONE) {
      grid[ny][nx] = C_CLEAN;
      if (stones_left) --stones_left;
      add_score(150);
      draw_cell_and_neighbors(nx, ny);
      bb_sfx(SFX_RUNE);
    }
  }
  if (grid[ty][tx] == C_STONE) {
    grid[ty][tx] = C_CLEAN;
    if (stones_left) --stones_left;
    add_score(150);
    draw_cell_and_neighbors(tx, ty);
    bb_sfx(SFX_RUNE);
  }
  draw_cell(exit_x, exit_y);

  /* Call every hound to where the light was cast */
  for (i = 0; i < MAX_MON; ++i) {
    if (mkind[i] == MK_HOUND) {
      malert[i] = 1;
      mdestx[i] = reveal_x;
      mdesty[i] = reveal_y;
      if (mstep[i] > 13) mstep[i] = 13;
    }
  }
  hud();
}

static void hurt_wizard(unsigned char p) {
  if (!walive[p] || wdown[p] || whurt[p]) return;
  if (wlives[p]) --wlives[p];
  fell_in_chamber = 1;
  bb_sfx(SFX_BOOM);
  if (wlives[p] > 0) {
    wdown[p] = 100;
  } else {
    walive[p] = 0;
    if (!walive[0] && (!two_player || !walive[1])) {
      state = ST_CONT;
      cont_t = 450;
      bb_spr_all_hide();
      bb_text(14, 11, "CONTINUE?", BB_RED);
    }
  }
  hud();
}

static void relocate_from_start(unsigned char sx, unsigned char sy) {
  unsigned char i, x, y;
  for (i = 0; i < MAX_MON; ++i) {
    if (mkind[i] && mtx[i] == sx && mty[i] == sy) {
      for (y = MAP_H - 2; y >= 1; --y) {
        for (x = MAP_W - 2; x >= 1; --x) {
          if (grid[y][x] != C_WALL && (x != sx || y != sy) &&
              !mon_at(x, y, i)) {
            mtx[i] = x;
            mty[i] = y;
            y = 1;
            break;
          }
        }
      }
    }
  }
}

static void check_potions(unsigned char p) {
  unsigned char k;
  for (k = 0; k < MAX_POT; ++k) {
    if (pot_kind[k] && pot_tx[k] == wtx[p] && pot_ty[k] == wty[p]) {
      if (pot_kind[k] == PK_GOLD)
        add_score(500);
      else if (pot_kind[k] == PK_HASTE)
        whaste[p] = 300;
      else if (pot_kind[k] == PK_LIFE && wlives[p] < 6)
        ++wlives[p];
      pot_kind[k] = PK_NONE;
      draw_cell(wtx[p], wty[p]);
      bb_sfx(SFX_RUNE);
      hud();
    }
  }
}

static void descend(void) {
  if (!fell_in_chamber) add_score(1000);
  bb_sfx(SFX_REVEAL);
  if ((chamber % 6) == 0) {
    start_spell_circle();
  } else {
    ++chamber;
    start_chamber();
  }
}

static void next_warlock_circle(void) {
  unsigned char k, c;
  for (k = 1; k <= 4; ++k) {
    c = (unsigned char)((warlock_circle + k) & 3);
    if (!circle_sealed[c]) {
      warlock_circle = c;
      return;
    }
  }
}

static void break_warlock_ward(void) {
  if (warlock_wards == 0) return;
  --warlock_wards;
  add_score(500);
  circle_sealed[warlock_circle] = 1;
  bb_sfx(SFX_BOOM);
  if (warlock_wards > 0) {
    next_warlock_circle();
    warlock_phase = 0;
    warlock_t = 90;
  }
  draw_cell(exit_x, exit_y);
  hud();
}

static unsigned char hound_step_dir(unsigned char i) {
  unsigned char head = 0, tail = 0, idx, x, y, d, nx, ny, nidx, best_d,
                best_dist;
  unsigned char tx = mtx[i], ty = mty[i];
  unsigned char gx = mdestx[i], gy = mdesty[i];

  for (idx = 0; idx < MAP_W * MAP_H; ++idx) bfs_dist[idx] = 255;
  idx = (unsigned char)(gy * MAP_W + gx);
  bfs_dist[idx] = 0;
  bfs_q[tail++] = idx;

  while (head < tail) {
    idx = bfs_q[head++];
    x = (unsigned char)(idx % MAP_W);
    y = (unsigned char)(idx / MAP_W);
    if (x == tx && y == ty) break;
    for (d = 0; d < 4; ++d) {
      nx = (unsigned char)(x + ddx[d]);
      ny = (unsigned char)(y + ddy[d]);
      if (cell_blocked_walk(nx, ny)) continue;
      nidx = (unsigned char)(ny * MAP_W + nx);
      if (bfs_dist[nidx] == 255) {
        bfs_dist[nidx] = (unsigned char)(bfs_dist[idx] + 1);
        bfs_q[tail++] = nidx;
      }
    }
  }

  best_d = 4;
  best_dist = 255;
  for (d = 0; d < 4; ++d) {
    nx = (unsigned char)(tx + ddx[d]);
    ny = (unsigned char)(ty + ddy[d]);
    if (cell_blocked_walk(nx, ny) || mon_at(nx, ny, i)) continue;
    nidx = (unsigned char)(ny * MAP_W + nx);
    if (bfs_dist[nidx] < best_dist) {
      best_dist = bfs_dist[nidx];
      best_d = d;
    }
  }
  return best_d;
}

static void update_monsters(void) {
  unsigned char i, p, d, nx, ny, tries, dir;
  int dx, dy;

  for (i = 0; i < MAX_MON; ++i) {
    if (!mkind[i]) continue;

    /* Wraith flicker (10 frames visible in every 60) */
    if (mkind[i] == MK_WRAITH) {
      if (++mflick[i] >= 60) mflick[i] = 0;
    }

    if (!mroam[i]) continue;

    /* Gargoyle: stationary, 4s fireball cycle, 46-frame wing telegraph */
    if (mkind[i] == MK_GARGOYLE) {
      if (mfire_t[i] > 0) --mfire_t[i];
      if (mfire_t[i] <= 46 && mfire_t[i] > 0) mwings[i] = 1;
      if (mfire_t[i] == 0) {
        mwings[i] = 0;
        if (grid[mty[i] - 1][mtx[i]] != C_WALL)
          dir = D_UP;
        else if (grid[mty[i] + 1][mtx[i]] != C_WALL)
          dir = D_DOWN;
        else if (grid[mty[i]][mtx[i] - 1] != C_WALL)
          dir = D_LEFT;
        else
          dir = D_RIGHT;
        spawn_fireball(mtx[i], mty[i], dir);
        mfire_t[i] = 200;
      }
      continue;
    }

    /* Wraith close-range pounce */
    if (mkind[i] == MK_WRAITH) {
      if (mpounce[i] == 0) {
        for (p = 0; p < (two_player ? 2 : 1); ++p) {
          if (!walive[p] || wdown[p]) continue;
          dx = (int)wtx[p] - (int)mtx[i];
          dy = (int)wty[p] - (int)mty[i];
          if (dx < 0) dx = -dx;
          if (dy < 0) dy = -dy;
          if (dx + dy <= 2) {
            mpounce[i] = 25;
            break;
          }
        }
      }
      if (mpounce[i] > 0 && mpounce[i] < 0xFF) {
        if (--mpounce[i] == 0) {
          mpounce[i] = 0xFF;
          mstep[i] = 5;
        }
        continue;
      }
      if (mpounce[i] == 0xFF) {
        if (mstep[i] > 0 && --mstep[i] > 0) continue;
        mstep[i] = 5;
        /* step toward wizard 0 (or alive wizard) */
        p = (walive[0] && !wdown[0])                 ? 0
            : (two_player && walive[1] && !wdown[1]) ? 1
                                                     : 2;
        if (p == 2) {
          mpounce[i] = 0;
          continue;
        }
        dx = (int)wtx[p] - (int)mtx[i];
        dy = (int)wty[p] - (int)mty[i];
        if (dx > 0)
          dir = D_RIGHT;
        else if (dx < 0)
          dir = D_LEFT;
        else if (dy > 0)
          dir = D_DOWN;
        else
          dir = D_UP;
        nx = (unsigned char)(mtx[i] + ddx[dir]);
        ny = (unsigned char)(mty[i] + ddy[dir]);
        if (!cell_blocked_walk(nx, ny) && !mon_at(nx, ny, i)) {
          mtx[i] = nx;
          mty[i] = ny;
          mdir[i] = dir;
          ++msteps[i];
          if (wtx[p] == nx && wty[p] == ny) {
            hurt_wizard(p);
            mpounce[i] = 0;
          }
        } else {
          mpounce[i] = 0;
        }
        continue;
      }
    }

    /* Regular movement countdown */
    if (mstep[i] > 0) --mstep[i];
    if (mstep[i] > 0) continue;
    mstep[i] = mon_step_interval(i);

    /* Called hound runs to reveal tile and stays there */
    if (mkind[i] == MK_HOUND && malert[i]) {
      if (mtx[i] == mdestx[i] && mty[i] == mdesty[i]) continue;
      dir = hound_step_dir(i);
      if (dir < 4) {
        nx = (unsigned char)(mtx[i] + ddx[dir]);
        ny = (unsigned char)(mty[i] + ddy[dir]);
        mtx[i] = nx;
        mty[i] = ny;
        mdir[i] = dir;
        ++msteps[i];
        for (p = 0; p < (two_player ? 2 : 1); ++p) {
          if (walive[p] && !wdown[p] && wtx[p] == nx && wty[p] == ny)
            hurt_wizard(p);
        }
      }
      continue;
    }

    /* Patrol: go straight on if possible, else turn */
    dir = mdir[i];
    nx = (unsigned char)(mtx[i] + ddx[dir]);
    ny = (unsigned char)(mty[i] + ddy[dir]);
    if (cell_blocked_walk(nx, ny) || mon_at(nx, ny, i)) {
      for (tries = 0; tries < 4; ++tries) {
        d = (unsigned char)((dir + 1 + tries) & 3);
        nx = (unsigned char)(mtx[i] + ddx[d]);
        ny = (unsigned char)(mty[i] + ddy[d]);
        if (!cell_blocked_walk(nx, ny) && !mon_at(nx, ny, i)) {
          dir = d;
          break;
        }
      }
    }
    nx = (unsigned char)(mtx[i] + ddx[dir]);
    ny = (unsigned char)(mty[i] + ddy[dir]);
    if (!cell_blocked_walk(nx, ny) && !mon_at(nx, ny, i)) {
      mtx[i] = nx;
      mty[i] = ny;
      mdir[i] = dir;
      ++msteps[i];
      for (p = 0; p < (two_player ? 2 : 1); ++p) {
        if (walive[p] && !wdown[p] && wtx[p] == nx && wty[p] == ny)
          hurt_wizard(p);
      }
    }
  }
}

static void update_whelp(void) {
  unsigned char tries, d, nx, ny;
  if (!whelp_on) return;
  if (--whelp_t == 0) {
    whelp_on = 0;
    draw_cell(exit_x, exit_y);
    return;
  }
  if (--whelp_step_t == 0) {
    whelp_step_t = 9;
    d = whelp_dir;
    if ((bb_rnd() & 3) == 0) d = (unsigned char)(bb_rnd() & 3);
    for (tries = 0; tries < 4; ++tries) {
      nx = (unsigned char)(whelp_tx + ddx[d]);
      ny = (unsigned char)(whelp_ty + ddy[d]);
      if (!cell_blocked_walk(nx, ny)) {
        whelp_tx = nx;
        whelp_ty = ny;
        whelp_dir = d;
        ++whelp_steps;
        return;
      }
      d = (unsigned char)((d + 1) & 3);
    }
  }
}

static void update_warlock(void) {
  unsigned char wx, wy, dir;
  int dx, dy;
  if (warlock_wards == 0) return;
  if (warlock_t > 0) --warlock_t;
  if (warlock_t > 0) return;

  if (warlock_phase == 0) {
    /* Cast fireball toward wizard, then linger for 1s (50 frames) */
    wx = circle_x[warlock_circle];
    wy = circle_y[warlock_circle];
    dx = (int)wtx[0] - (int)wx;
    dy = (int)wty[0] - (int)wy;
    if ((dx < 0 ? -dx : dx) >= (dy < 0 ? -dy : dy)) {
      dir = dx < 0 ? D_LEFT : D_RIGHT;
    } else {
      dir = dy < 0 ? D_UP : D_DOWN;
    }
    if (grid[wy + ddy[dir]][wx + ddx[dir]] == C_WALL) {
      for (dir = 0; dir < 4; ++dir) {
        if (grid[wy + ddy[dir]][wx + ddx[dir]] != C_WALL) break;
      }
    }
    spawn_fireball(wx, wy, dir & 3);
    warlock_phase = 1;
    warlock_t = 50;
  } else {
    next_warlock_circle();
    warlock_phase = 0;
    warlock_t = 90;
  }
}

static void update_bolts(void) {
  unsigned char i, m, tx, ty;
  for (i = 0; i < MAX_BOLTS; ++i) {
    if (!bon[i]) continue;
    bx[i] += ddx[bdir[i]] * 8;
    by[i] += ddy[bdir[i]] * 8;
    if (bx[i] < 0 || by[i] < 0) {
      bon[i] = 0;
      continue;
    }
    tx = (unsigned char)(bx[i] >> 4);
    ty = (unsigned char)(by[i] >> 4);
    if (tx >= MAP_W || ty >= MAP_H || grid[ty][tx] == C_WALL) {
      bon[i] = 0;
      continue;
    }
    /* Hit monsters */
    for (m = 0; m < MAX_MON; ++m) {
      if (mkind[m] && mtx[m] == tx && mty[m] == ty) {
        kill_monster(m);
        if (!blance[i]) {
          bon[i] = 0;
          break;
        }
      }
    }
    if (!bon[i]) continue;
    /* Hit whelp */
    if (whelp_on && whelp_tx == tx && whelp_ty == ty) {
      whelp_on = 0;
      double_next = 1;
      add_score(1000);
      bb_sfx(SFX_BOOM);
      draw_cell(exit_x, exit_y);
      hud();
      if (!blance[i]) {
        bon[i] = 0;
        continue;
      }
    }
    /* Hit Warlock (only while lingering!) */
    if (warlock_wards > 0 && circle_x[warlock_circle] == tx &&
        circle_y[warlock_circle] == ty) {
      if (warlock_phase == 1) {
        break_warlock_ward();
        if (!blance[i]) {
          bon[i] = 0;
          continue;
        }
      }
    }
  }
}

static void update_fireballs(void) {
  unsigned char i, p, tx, ty;
  for (i = 0; i < MAX_FB; ++i) {
    if (!fbon[i]) continue;
    fbx[i] += ddx[fbdir[i]] * 3;
    fby[i] += ddy[fbdir[i]] * 3;
    if (fbx[i] < 0 || fby[i] < 0) {
      fbon[i] = 0;
      continue;
    }
    tx = (unsigned char)(fbx[i] >> 4);
    ty = (unsigned char)(fby[i] >> 4);
    if (tx >= MAP_W || ty >= MAP_H || grid[ty][tx] == C_WALL) {
      fbon[i] = 0;
      continue;
    }
    for (p = 0; p < (two_player ? 2 : 1); ++p) {
      if (walive[p] && !wdown[p] && wtx[p] == tx && wty[p] == ty) {
        fbon[i] = 0;
        hurt_wizard(p);
        break;
      }
    }
  }
}

static void update_potions(void) {
  unsigned char k;
  for (k = 0; k < MAX_POT; ++k) {
    if (pot_kind[k]) {
      if (--pot_t[k] == 0) {
        pot_kind[k] = PK_NONE;
        draw_cell(pot_tx[k], pot_ty[k]);
      }
    }
  }
}

static void join_second_wizard(void) {
  if (two_player) return;
  two_player = 1;
  wlives[1] = 3;
  walive[1] = 1;
  wtx[1] = wstart_tx[1];
  wty[1] = wstart_ty[1];
  wpx[1] = wtx[1];
  wpy[1] = wty[1];
  wdir[1] = wdir[0];
  wstep[1] = 0;
  wstep_max[1] = 6;
  wdown[1] = 0;
  whurt[1] = 100;
  whaste[1] = 0;
  wbolt_cd[1] = 0;
  wfire_hold[1] = 0;
  bb_sfx(SFX_REVEAL);
  hud();
}

static void update_wizards(void) {
  unsigned char p, joy, nx, ny, g, twin;

  if (!two_player && (bb_joy2_now & ~bb_joy2_was & BB_FIRE)) {
    join_second_wizard();
  }

  for (p = 0; p < (two_player ? 2 : 1); ++p) {
    if (!walive[p]) continue;
    if (wdown[p] > 0) {
      if (--wdown[p] == 0) {
        relocate_from_start(wstart_tx[p], wstart_ty[p]);
        wtx[p] = wstart_tx[p];
        wty[p] = wstart_ty[p];
        wpx[p] = wtx[p];
        wpy[p] = wty[p];
        wdir[p] = is_mirrored(chamber) ? D_LEFT : D_RIGHT;
        wstep[p] = 0;
        whurt[p] = 100;
      }
      continue;
    }
    if (whurt[p] > 0) --whurt[p];
    if (whaste[p] > 0) --whaste[p];
    if (wbolt_cd[p] > 0) --wbolt_cd[p];
    if (wstep[p] > 0) --wstep[p];

    joy = p == 0 ? (two_player ? bb_joy1_now : bb_joy_now) : bb_joy2_now;

    /* Tap fire = bolt; hold fire = rapid bolts (6/sec) and casts Reveal at 16 frames. */
    if (joy & BB_FIRE) {
      cast_bolt(p);
      if (wfire_hold[p] < 20) ++wfire_hold[p];
      if (wfire_hold[p] == 16) cast_reveal(p);
    } else {
      wbolt_cd[p] = 0;
      wfire_hold[p] = 0;
    }

    if (wstep[p] == 0 && (joy & (BB_UP | BB_DOWN | BB_LEFT | BB_RIGHT))) {
      if (joy & BB_UP)
        wdir[p] = D_UP;
      else if (joy & BB_DOWN)
        wdir[p] = D_DOWN;
      else if (joy & BB_LEFT)
        wdir[p] = D_LEFT;
      else
        wdir[p] = D_RIGHT;

      nx = (unsigned char)(wtx[p] + ddx[wdir[p]]);
      ny = (unsigned char)(wty[p] + ddy[wdir[p]]);
      if (!cell_blocked_walk(nx, ny) && !mon_at(nx, ny, MAX_MON)) {
        wpx[p] = wtx[p];
        wpy[p] = wty[p];
        wtx[p] = nx;
        wty[p] = ny;
        wstep_max[p] = whaste[p] > 0 ? 4 : 6;
        wstep[p] = wstep_max[p];

        if (state == ST_PLAY) {
          check_potions(p);

          /* Gate teleport */
          if (grid[ny][nx] == C_GATE && gate_cd == 0 && gate_n == 2) {
            g = (nx == gate_x[0] && ny == gate_y[0]) ? 0 : 1;
            twin = (unsigned char)(1 - g);
            if (!mon_at(gate_x[twin], gate_y[twin], MAX_MON) &&
                !wiz_at(gate_x[twin], gate_y[twin])) {
              wtx[p] = gate_x[twin];
              wty[p] = gate_y[twin];
              wpx[p] = wtx[p];
              wpy[p] = wty[p];
              gate_cd = 150;
              draw_cell(gate_x[0], gate_y[0]);
              draw_cell(gate_x[1], gate_y[1]);
              bb_sfx(SFX_REVEAL);
            }
          }

          /* Way down */
          if (grid[wty[p]][wtx[p]] == C_EXIT && way_down_open()) {
            descend();
            return;
          }
        } else if (state == ST_SPELL && !sc_showing) {
          for (g = 0; g < 5; ++g) {
            if (sc_sx[g] == nx && sc_sy[g] == ny) {
              touch_spell_stone(g);
              return;
            }
          }
        }
      }
    }
  }
}

static void render_sprites(void) {
  unsigned char slot = 0, p, i, start, idx, spr, col;
  int sx, sy;

  bb_spr_all_hide();

  /* Wizards */
  for (p = 0; p < (two_player ? 2 : 1); ++p) {
    if (!walive[p] || wdown[p]) continue;
    if (whurt[p] && (bb_frames & 2)) continue;
    sx = OX_PX + (int)wtx[p] * 16 + 2;
    sy = (int)wty[p] * 16 - 6;
    if (wstep[p] > 0 && wstep_max[p] > 0) {
      sx -=
        ((int)wtx[p] - (int)wpx[p]) * 16 * (int)wstep[p] / (int)wstep_max[p];
      sy -=
        ((int)wty[p] - (int)wpy[p]) * 16 * (int)wstep[p] / (int)wstep_max[p];
    }
    bb_spr(slot, p == 0 ? SPR_WIZ_1 : SPR_WIZ_2, sx, sy);
    ++slot;
  }

  /* Bolts */
  for (i = 0; i < MAX_BOLTS && slot < 8; ++i) {
    if (!bon[i]) continue;
    bb_spr(slot, SPR_BOLT, OX_PX + bx[i] - 3, by[i] - 11);
    bb_spr_color(slot, blance[i] ? BB_CYAN : BB_YELLOW);
    ++slot;
  }

  /* Fireballs */
  for (i = 0; i < MAX_FB && slot < 8; ++i) {
    if (!fbon[i]) continue;
    bb_spr(slot, SPR_BOLT, OX_PX + fbx[i] - 3, fby[i] - 11);
    bb_spr_color(slot, BB_RED);
    ++slot;
  }

  /* Warlock */
  if (warlock_wards > 0 && slot < 8) {
    bb_spr(slot, SPR_WIZ_2, OX_PX + (int)circle_x[warlock_circle] * 16 + 2,
           (int)circle_y[warlock_circle] * 16 - 6);
    bb_spr_color(slot, warlock_phase == 1 ? BB_WHITE : BB_PURPLE);
    ++slot;
  }

  /* Dragon Whelp */
  if (whelp_on && slot < 8) {
    bb_spr(slot, SPR_WHELP, OX_PX + (int)whelp_tx * 16 + 2,
           (int)whelp_ty * 16 - 6);
    bb_spr_color(slot, BB_LIGHTGREEN);
    ++slot;
  }

  /* Monsters (rotated start index for C64 8-sprite multiplexing) */
  start = (unsigned char)(bb_frames % MAX_MON);
  for (i = 0; i < MAX_MON && slot < 8; ++i) {
    idx = (unsigned char)((start + i) % MAX_MON);
    if (!mkind[idx]) continue;
    if (mkind[idx] == MK_WRAITH && !wraith_visible(idx)) continue;
    if (mkind[idx] == MK_IMP) {
      spr = SPR_HOUND;
      col = BB_LIGHTGREEN;
    } else if (mkind[idx] == MK_WRAITH) {
      spr = SPR_WRAITH;
      col = BB_CYAN;
    } else if (mkind[idx] == MK_HOUND) {
      spr = SPR_HOUND;
      col = malert[idx] ? BB_YELLOW : BB_ORANGE;
    } else {
      spr = SPR_WHELP;
      col = mwings[idx] ? BB_WHITE : BB_GREY;
    }
    bb_spr(slot, spr, OX_PX + (int)mtx[idx] * 16 + 2, (int)mty[idx] * 16 - 6);
    bb_spr_color(slot, col);
    ++slot;
  }
}

static void title_screen(void) {
  bb_splits_clear();
  bb_colors(BB_BLACK, BB_BLACK, BB_DARKGREY, BB_GREY);
  bb_spr_all_hide();
  bb_room(ROOM_TITLE);
  bb_music(SONG_CRYPT);
  if (best) {
    bb_text(14, 20, "BEST", BB_YELLOW);
    bb_num32(19, 20, best, 5, BB_WHITE);
  }
  state = ST_TITLE;
  for (;;) {
    bb_frame();
    if (bb_btnp(BB_UP) || bb_btnp(BB_DOWN)) {
      two_player ^= 1;
      bb_sfx(SFX_BOLT);
    }
    bb_text(13, 12, two_player ? "  1P SOLO  " : "> 1P SOLO  ",
            two_player ? BB_GREY : BB_LIGHTGREEN);
    bb_text(13, 14, two_player ? "> 2P CO-OP " : "  2P CO-OP ",
            two_player ? BB_LIGHTGREEN : BB_GREY);
    bb_text(14, 22, (bb_frames & 32) ? "PRESS  FIRE" : "           ", BB_WHITE);
    bb_spr(0, SPR_WIZ_1, 152, 72);
    if (bb_btnp(BB_FIRE)) break;
  }
}

static void start_new_game(void) {
  score = 0;
  chamber = 1;
  double_active = 0;
  double_next = 0;
  bolts_cast = 0;
  fireballs_cast = 0;
  reveals_cast = 0;
  wlives[0] = 3;
  walive[0] = 1;
  wlives[1] = two_player ? 3 : 0;
  walive[1] = two_player;
  start_chamber();
}

static void update_spell_circle(void) {
  unsigned char k, show_idx;
  if (sc_showing) {
    show_idx = (unsigned char)((175 - sc_t) / 35);
    for (k = 0; k < 5; ++k) {
      grid[sc_sy[k]][sc_sx[k]] = (k == sc_order[show_idx]) ? C_CLEAN : C_STONE;
      draw_cell(sc_sx[k], sc_sy[k]);
    }
    if (--sc_t == 0) {
      sc_showing = 0;
      sc_t = 1000;
      for (k = 0; k < 5; ++k) {
        grid[sc_sy[k]][sc_sx[k]] = C_STONE;
        draw_cell(sc_sx[k], sc_sy[k]);
      }
    }
  } else {
    update_wizards();
    if (state != ST_SPELL) return;
    if (--sc_t == 0) {
      ++chamber;
      start_chamber();
      return;
    }
  }
  render_sprites();
}

int main(void) {
  bb_init();
  for (;;) {
    title_screen();
    start_new_game();

    while (state != ST_TITLE) {
      bb_frame();

      if (state == ST_PLAY) {
        if (chamber_wait > 0) {
          if (--chamber_wait == 0) {
            clear_chamber_banner();
            hud();
          }
          render_sprites();
          continue;
        }
        if (reveal_t > 0) {
          --reveal_t;
          if (reveal_t > 171)
            bb_split(1, 1, BB_BLUE, BB_CYAN);
          else if (reveal_t > 165)
            bb_split(1, 1, BB_BLACK, BB_BLUE);
          else
            bb_split(1, 1, BB_BLACK, BB_BLACK);
        }
        if (reveal_cd > 0) {
          if (--reveal_cd == 0) hud();
        }
        if (lance_win > 0) {
          if (--lance_win == 0) hud();
        }
        if (gate_cd > 0) {
          if (--gate_cd == 0 && gate_n == 2) {
            draw_cell(gate_x[0], gate_y[0]);
            draw_cell(gate_x[1], gate_y[1]);
          }
        }

        update_wizards();
        if (state != ST_PLAY) continue;
        update_bolts();
        update_fireballs();
        if (state != ST_PLAY) continue;
        update_monsters();
        if (state != ST_PLAY) continue;
        update_whelp();
        update_warlock();
        update_potions();
        render_sprites();
      } else if (state == ST_SPELL) {
        update_spell_circle();
      } else if (state == ST_CONT) {
        bb_num(24, 11, (unsigned int)(cont_t / 50 + 1), 1, BB_WHITE);
        if (bb_btnp(BB_FIRE)) {
          score = 0;
          wlives[0] = 3;
          walive[0] = 1;
          if (two_player) {
            wlives[1] = 3;
            walive[1] = 1;
          }
          start_chamber();
        } else if (--cont_t == 0) {
          if (score > best) best = score;
          state = ST_TITLE;
        }
      }
    }
  }
}

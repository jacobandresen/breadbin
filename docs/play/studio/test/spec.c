/* spec.c - plays a game's rules (its folder in the blip-spec repository) on the game, compiled for this computer.
 *
 *   rules ../../blip-spec/games/serpent
 *
 * Reads the spec as blip-spec's FORMAT.md describes, calls the game's test/rules.c for each step, and fails
 * listing each rule the game breaks. A word the game does not know fails its rule. */
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "stage.h"

#define SEEDS     3  /* each case is played this many times */
#define SECONDS   20 /* a case that takes longer hangs */
#define MAX_STEPS 512
#define MAX_CELLS 16 /* in a row of a table */
#define MAX_ROWS  64 /* of a drawing */
#define MAX_WIDE  128
#define MAX_SHARES                                                             \
  4 /* shared files, and the words each game says in its own way */
#define MAX_WHERE 8

void spec_start(void);
int spec_given(const char *words, double v);
int spec_when(const char *words, double v);
int spec_fact(const char *words, double *v);
void spec_wait(double secs);
/* Optional: what is at a place of the level's drawing (see spec.h). */
__attribute__((weak)) const char *spec_place(int row, int column) {
  (void)row;
  (void)column;
  return NULL;
}

/* What one line of a rule, or one cell of its table, asks for. */
typedef struct {
  int row; /* only in this row's case; -1: in every case */
  char at[64], verb[8], words[96], op[3];
  double v, most; /* most: of a range */
} Step;

static Step steps[MAX_STEPS];
static int step_n, cases, rules, bad_rules;
static char rule[256], rule_at[64];
/* A rule the C64 game goes its own way with (its test/rules.c names it and says why): said, not played. */
extern const char *const own_way __attribute__((weak));
static char map[MAX_ROWS][MAX_WIDE]; /* the level's drawing */
static int map_n;
static char key[128][32]; /* what each sign of a drawing means */

static int out; /* the pipe a case reports through */

void broken(const char *why) {
  if (write(out, why, strlen(why)) < 0) _exit(2);
  _exit(1);
}

/* ── one case ── */

static int holds(double is, const char *op, double v) {
  int same = fabs(is - v) < 1e-3;
  if (!strcmp(op, "=")) return same;
  if (!strcmp(op, "!=")) return !same;
  if (!strcmp(op, "<")) return is < v && !same;
  if (!strcmp(op, "<=")) return is < v || same;
  if (!strcmp(op, ">")) return is > v && !same;
  if (!strcmp(op, ">=")) return is > v || same;
  return fabs(is - v) <= fabs(v) * 0.1 + 1e-3; /* ~: within a tenth */
}

/* Compare the drawing with the game's map, and with nothing all round it. */
static void look(void) {
  char why[200];
  const char *is, *want;
  int r, c, wide = 0;
  for (r = 0; r < map_n; ++r)
    if ((int)strlen(map[r]) > wide) wide = (int)strlen(map[r]);
  for (r = 0; r <= map_n + 1; ++r)
    for (c = 0; c <= wide + 1; ++c) {
      want = "nothing";
      if (r && r <= map_n && c && c <= (int)strlen(map[r - 1]) &&
          map[r - 1][c - 1] != ' ')
        want = key[(int)map[r - 1][c - 1]];
      is = spec_place(r, c);
      if (!is) broken("the game has no map");
      if (!strcmp(is, want)) continue;
      snprintf(why, sizeof why, "row %d, column %d of the map is %s, not %s", r,
               c, is, want);
      broken(why);
    }
}

/* Is the game's own value one the spec names, and does the game take `v`? */
static void try_number(const char *words, double v) {
  char why[200];
  double is = tuned(words);
  int i, named = 0;
  for (i = 0; i < step_n; ++i) named |= holds(is, "~", steps[i].v);
  if (!named) {
    snprintf(why, sizeof why, "%s is %g, which the spec does not name", words,
             is);
    broken(why);
  }
  tune(words, v);
  is = tuned(words);
  if (holds(is, "~", v)) return;
  snprintf(why, sizeof why, "%s made %g is %g", words, v, is);
  broken(why);
}

static void play(int c, int seed) {
  char why[400];
  double is;
  int i, known;
  const Step *s;
  alarm(SECONDS);
  power_on((unsigned)seed * 7919u);
  /* the level of AI is chosen before the game starts */
  for (i = 0; i < step_n; ++i)
    if (steps[i].row < 0 || steps[i].row == c) ai_named(steps[i].words);
  spec_start();
  for (s = steps; s < steps + step_n; ++s) {
    if (s->row >= 0 && s->row != c) continue;
    known = 1;
    if (!strcmp(s->verb, "map"))
      look();
    else if (!strcmp(s->verb, "wait"))
      spec_wait(s->v);
    else if (!strcmp(s->verb, "tune"))
      try_number(s->words, s->v);
    else if (!strcmp(s->verb, "given"))
      known = ai_named(s->words) || spec_given(s->words, s->v);
    else if (!strcmp(s->verb, "when"))
      known = spec_when(s->words, s->v);
    else if ((known = spec_fact(s->words, &is)) &&
             !(holds(is, s->op, s->v) && holds(is, "<=", s->most))) {
      snprintf(why, sizeof why, "%s: %s is %g, not %s %g", s->at, s->words, is,
               s->op, s->v);
      if (s->most < HUGE_VAL)
        snprintf(why + strlen(why), sizeof why - strlen(why), " to %g",
                 s->most);
      broken(why);
    }
    if (known) continue;
    snprintf(why, sizeof why, "%s: the game has no %s \"%s\"", s->at,
             strcmp(s->verb, "then") ? s->verb : "fact", s->words);
    broken(why);
  }
  _exit(0);
}

/* Play the rule just read, each case and seed in a process of its own; say what broke, once a rule. */
static void finish_rule(void) {
  int i, c, seed, checks = 0, fd[2], st, n;
  char why[512];
  if (!*rule) return;
  if (&own_way && !strcmp(rule, own_way)) {
    printf("  own way: %s\n", rule);
    return;
  }
  ++rules;
  for (i = 0; i < step_n; ++i)
    checks |= strchr("tm", *steps[i].verb) != NULL; /* then, tune, map */
  if (!checks) {
    printf("  %s: %s: checks nothing\n", rule_at, rule);
    ++bad_rules;
    return;
  }
  for (c = 0; c < cases; ++c)
    for (seed = 1; seed <= SEEDS; ++seed) {
      fflush(stdout);
      if (pipe(fd)) {
        perror("pipe");
        exit(2);
      }
      if (!fork()) {
        out = fd[1];
        play(c, seed);
      }
      close(fd[1]);
      for (n = 0;
           n < (int)sizeof why - 1 &&
           (i = (int)read(fd[0], why + n, sizeof why - 1 - (size_t)n)) > 0;
           n += i);
      why[n] = 0;
      close(fd[0]);
      wait(&st);
      if (WIFEXITED(st) && !WEXITSTATUS(st)) continue;
      if (WIFSIGNALED(st))
        snprintf(why, sizeof why,
                 WTERMSIG(st) == SIGALRM ? "it hangs"
                                         : "it crashes (signal %d)",
                 WTERMSIG(st));
      printf("  %s: %s (case %d): %s\n", rule_at, rule, c + 1, why);
      ++bad_rules;
      return;
    }
}

/* ── reading the spec ── */

static char at[64]; /* the line being read: its file and number */

static void fail(const char *what) {
  printf("  %s: %s\n", at, what);
  exit(1);
}

static char *trim(char *s) {
  char *e = s + strlen(s);
  while (*s == ' ' || *s == '\t') ++s;
  while (e > s && strchr(" \t\r\n", e[-1])) --e;
  *e = 0;
  return s;
}

/* What follows `with` in `s`, or NULL. */
static char *after(char *s, const char *with) {
  return strncmp(s, with, strlen(with)) ? NULL : trim(s + strlen(with));
}

static double number(const char *w) {
  static const char *const shared[] = {"no", "yes", "right", "down", "left"};
  char *end;
  double v;
  int i;
  for (i = 0; i < 5; ++i)
    if (!strcmp(w, shared[i])) return i;
  if (!strcmp(w, "none")) return 0;
  if (!strcmp(w, "up")) return 1;
  v = strtod(w, &end);
  if (!*w || *end) fail("not a value");
  return v;
}

/* What a shared file's words are in the game: a word, or some steps. */
typedef struct {
  char shared[96], own[256];
} Where;
static struct {
  char name[96];
  Where where[MAX_WHERE];
  int n;
} shares[MAX_SHARES];
static int share_n;

/* The shared file being read says its words in the game's way; NULL: the game's own files. */
static const Where *own;
static int own_n;

static const char *own_word(const char *word) {
  int i;
  for (i = 0; own && i < own_n; ++i)
    if (!strcmp(own[i].shared, word)) return own[i].own;
  return word;
}

static Step *new_step(const char *verb, int row) {
  Step *s = &steps[step_n];
  if (++step_n > MAX_STEPS) fail("too many steps");
  memset(s, 0, sizeof *s);
  strcpy(s->at, at);
  strcpy(s->verb, verb);
  strcpy(s->op, "=");
  s->row = row;
  s->v = 1;
  s->most = HUGE_VAL;
  return s;
}

/* " = ", or the like, in `s`; *op is which. */
static char *operator(char *s, const char **op) {
  static const char *const ops[] = {
    " = ", " != ", " < ", " <= ", " > ", " >= ", " ~ "};
  char *found = NULL;
  size_t i;
  for (i = 0; i < sizeof ops / sizeof *ops && !found; ++i)
    found = strstr(s, *op = ops[i]);
  if (!found) *op = ops[0];
  return found;
}

static void read_step(const char *line, int row) {
  static const char *const verbs[] = {"given ", "when ", "wait ", "then "};
  char text[512], verb[8] = "", *words = NULL, *v = NULL, *most;
  const char *op = " = ", *said;
  const Where *was = own;
  Step *s;
  size_t i;
  snprintf(text, sizeof text, "%s ", line);
  for (i = 0; i < 4 && !words; ++i)
    if ((words = after(text, verbs[i])))
      snprintf(verb, sizeof verb, "%.*s", (int)strlen(verbs[i]) - 1, verbs[i]);
  if (!words) fail("not a step");
  if (!strcmp(verb, "wait")) {
    v = words;
    words = text + strlen(text);
  } else if ((v = operator(words, &op))) {
    *v = 0;
    v = trim(v + strlen(op));
  } else if (!strcmp(verb, "then"))
    fail("no value");
  said = own_word(trim(words));
  if (!strncmp(said, "given ", 6) || !strncmp(said, "when ", 5)) {
    snprintf(text, sizeof text, "%s", said);
    own = NULL; /* these steps are the game's own */
    for (words = strtok(text, ";"); words; words = strtok(NULL, ";"))
      read_step(trim(words), row);
    own = was;
    return;
  }
  s = new_step(verb, row);
  snprintf(s->words, sizeof s->words, "%s", said);
  snprintf(s->op, sizeof s->op, "%.*s", (int)strlen(op) - 2, op + 1);
  if (strcmp(verb, "then") && strcmp(s->op, "="))
    fail("only \"then\" compares");
  if (!v) return;
  if ((most = strstr(v, " to "))) {
    if (strcmp(verb, "then") || strcmp(s->op, "="))
      fail("only \"then\" with = has a range");
    *most = 0;
    s->most = number(trim(most + 4));
    strcpy(s->op, ">=");
  }
  s->v = number(own_word(trim(v)));
}

static void new_rule(const char *name) {
  finish_rule();
  strcpy(rule_at, at);
  snprintf(rule, sizeof rule, "%s", name);
  step_n = map_n = 0;
  cases = 1;
}

/* What a line outside the rules says of the whole game. */
static void read_head(char *s) {
  char *said = strstr(s, ": "), name[256];
  double is;
  if (!said) fail("says nothing of a game");
  *said = 0;
  said = trim(said + 2);
  if (!strcmp(s, "cute")) return;
  if (!strcmp(s, "shares")) {
    if (share_n == MAX_SHARES) fail("too many \"shares\"");
    snprintf(shares[share_n++].name, sizeof shares[0].name, "%s", said);
    for (s = shares[share_n - 1].name; *s; ++s)
      if (*s == ' ') *s = '-';
  } else if (!strncmp(s, "tune ", 5)) {
    snprintf(name, sizeof name, "%s: %s", s, said);
    new_rule(name);
    cases = 0;
    for (said = strtok(said, ","); said; said = strtok(NULL, ",")) {
      Step *t = new_step("tune", cases++);
      snprintf(t->words, sizeof t->words, "%s", s + 5);
      t->v = number(trim(said));
    }
    finish_rule();
    *rule = 0;
  } else if (!strcmp(s, "goal") || !strcmp(s, "toward") || !strcmp(s, "risk") ||
             !strcmp(s, "over")) {
    /* what players go by: the game has to know it, too */
    if ((s = strstr(said, " rises"))) *s = 0;
    if (!spec_fact(said, &is)) fail("a fact the game does not know");
  } else
    fail("says nothing of a game");
}

/* A row of a table: what its columns begin, then a case (in a rule) or a sign of the drawings in each. */
static void read_row(char *s) {
  static char heads[MAX_CELLS][96];
  static int head_n;
  char *cells[MAX_CELLS], *end, text[512];
  const char *op;
  int i, n = 0;
  static int tabled;
  if (!s) { /* a line that is not a row: the next row begins a table */
    head_n = 0;
    return;
  }
  if (strspn(s, "|:- ") == strlen(s)) return;
  for (++s; (end = strchr(s, '|')); s = end + 1) {
    if (n == MAX_CELLS) fail("too many cells");
    *end = 0;
    cells[n++] = trim(s);
  }
  if (!head_n) {
    if (*rule && tabled == rules) fail("a rule has one table");
    if (*rule) {
      tabled = rules;
      cases = 0;
    }
    for (i = 0; i < n; ++i) snprintf(heads[i], sizeof heads[0], "%s", cells[i]);
    head_n = n;
  } else if (*rule) {
    if (n != head_n) fail("not as many cells as the table has columns");
    for (i = 0; i < n; ++i) {
      if (!*cells[i]) continue;
      snprintf(text, sizeof text, " %s ", cells[i]);
      end = operator(text, &op);
      snprintf(text, sizeof text, "%.95s%s%.400s", heads[i],
               strchr(heads[i], ' ') && end != text ? " = " : " ", cells[i]);
      read_step(text, cases);
    }
    ++cases;
  } else if (!strcmp(heads[0], "Sign") && n > 1 && *cells[0] == '`')
    snprintf(key[cells[0][1] & 127], sizeof key[0], "%s", cells[1]);
}

/* Read one of the spec's files; 0 if there is none. */
static int read_file(const char *dir, const char *name) {
  FILE *f;
  char buf[512], path[512], *s, *is;
  int line = 0, drawing = 0, i;
  snprintf(path, sizeof path, "%s/%s.md", dir, name);
  if (!(f = fopen(path, "r"))) return 0;
  *rule = 0;
  while (fgets(buf, sizeof buf, f)) {
    snprintf(at, sizeof at, "%.40s.md:%d", name, ++line);
    if (!strncmp(buf, "```", 3)) {
      if ((drawing = !drawing)) {
        if (!*rule || map_n)
          fail("a drawing belongs to a rule, and a rule has one");
        new_step("map", -1);
      }
      continue;
    }
    if (drawing) {
      buf[strcspn(buf, "\r\n")] = 0;
      for (s = buf; *s; ++s)
        if (*s != ' ' && !*key[*s & 127]) fail("not in the key");
      if (map_n == MAX_ROWS) fail("too high a drawing");
      snprintf(map[map_n++], MAX_WIDE, "%.127s", buf);
      continue;
    }
    s = trim(buf);
    if (*s != '|') read_row(NULL);
    if ((is = after(s, "### ")))
      new_rule(is);
    else if (*s == '#') {
      finish_rule();
      *rule = 0;
    } else if (*s == '|')
      read_row(s);
    else if (!(is = after(s, "- "))) {
      if (*s && *rule && step_n) fail("neither a step nor a table");
    } else if (*rule)
      read_step(is, -1);
    else if ((s = after(is, "where ")) && (is = strstr(s, " is "))) {
      if (!share_n || shares[share_n - 1].n == MAX_WHERE)
        fail("a \"where\" without its \"shares\", or too many");
      i = shares[share_n - 1].n++;
      *is = 0;
      snprintf(shares[share_n - 1].where[i].shared,
               sizeof shares[0].where[0].shared, "%s", trim(s));
      snprintf(shares[share_n - 1].where[i].own, sizeof shares[0].where[0].own,
               "%s", trim(is + 4));
    } else
      read_head(is);
  }
  fclose(f);
  if (drawing) fail("a drawing without an end");
  finish_rule();
  *rule = 0;
  return 1;
}

int main(int argc, char **argv) {
  char dir[512];
  int i;
  if (argc < 2) {
    fprintf(stderr, "usage: rules <blip-spec>/games/<game>\n");
    return 2;
  }
  if (!read_file(argv[1], "rules")) {
    printf("  cannot read %s/rules.md\n", argv[1]);
    return 1;
  }
  read_file(argv[1], "levels");
  snprintf(dir, sizeof dir, "%s/../../shared", argv[1]);
  for (i = 0; i < share_n; ++i) {
    own = shares[i].where;
    own_n = shares[i].n;
    if (read_file(dir, shares[i].name)) continue;
    printf("  cannot read shared/%s.md\n", shares[i].name);
    return 1;
  }
  printf("%s %s: %d of %d rules kept\n", bad_rules || !rules ? "FAIL" : "ok  ",
         argv[1], rules - bad_rules, rules);
  return bad_rules || !rules;
}

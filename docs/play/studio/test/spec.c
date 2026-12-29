/* spec.c - plays a game's rules (<game>.spec in the blip-spec repository) on the game, compiled for this computer.
 *
 *   rules ../../blip-spec/serpent.spec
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
#define MAX_STEPS 64
#define MAX_CASES 32
#define MAX_ROWS  64 /* of a map */
#define MAX_WIDE  128
#define MAX_LINES 2000 /* of a spec with what it shares */
#define MAX_WHERE 8    /* shared words a game says in its own way */

void spec_start(void);
int spec_given(const char *words, double v);
int spec_when(const char *words, double v);
int spec_fact(const char *words, double *v);
void spec_wait(double secs);
/* Optional: what is at a place of the scene's map (see spec.h). */
__attribute__((weak)) const char *spec_place(int row, int column) {
  (void)row;
  (void)column;
  return NULL;
}

/* One line of a rule: its words and its value for each case (one of either: the same for all). */
typedef struct {
  int line, words_n, n;
  char verb[8], words[MAX_CASES][96], op[3];
  double v[MAX_CASES];
} Step;

static Step steps[MAX_STEPS];
static int step_n, rule_line, rules, bad_rules;
static char rule[256];
/* A rule the C64 game goes its own way with (its test/rules.c names it and says why): said, not played. */
extern const char *const own_way __attribute__((weak));
static char
  map[MAX_ROWS]
     [MAX_WIDE]; /* the scene's map, and what each character of a map means */
static int map_n;
static char key[128][32];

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

/* Compare the scene's map with the game's, and with nothing all round it. */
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
static void try_number(const Step *s, double v) {
  char why[200];
  const char *words = s->words[0];
  double is = tuned(words);
  int i, named = 0;
  for (i = 0; i < s->n; ++i) named |= holds(is, "~", s->v[i]);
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
  alarm(SECONDS);
  power_on((unsigned)seed * 7919u);
  /* the level of AI is chosen before the game starts */
  for (i = 0; i < step_n; ++i)
    ai_named(steps[i].words[steps[i].words_n > 1 ? c : 0]);
  spec_start();
  for (i = 0; i < step_n; ++i) {
    const Step *s = &steps[i];
    const char *words = s->words[s->words_n > 1 ? c : 0];
    double v = s->v[s->n > 1 ? c : 0];
    if (!strcmp(s->verb, "map")) {
      look();
      continue;
    }
    if (!strcmp(s->verb, "wait")) {
      spec_wait(v);
      continue;
    }
    if (!strcmp(s->verb, "tune")) {
      try_number(s, v);
      continue;
    }
    if (!strcmp(s->verb, "given"))
      known = ai_named(words) || spec_given(words, v);
    else if (!strcmp(s->verb, "when"))
      known = spec_when(words, v);
    else
      known = spec_fact(words, &is);
    if (!known) {
      snprintf(why, sizeof why, "line %d: the game has no %s \"%s\"", s->line,
               strcmp(s->verb, "then") ? s->verb : "fact", words);
      broken(why);
    }
    if (strcmp(s->verb, "then") || holds(is, s->op, v)) continue;
    snprintf(why, sizeof why, "line %d: %s is %g, not %s %g", s->line, words,
             is, s->op, v);
    broken(why);
  }
  _exit(0);
}

/* Play the rule just read, each case and seed in a process of its own; say what broke, once a rule. */
static void finish_rule(void) {
  int i, c, seed, cases = 1, checks = map_n > 0, fd[2], st, n;
  char why[512];
  if (!rule_line) return;
  if (&own_way && !strcmp(rule, own_way)) {
    printf("  own way: %s\n", rule);
    return;
  }
  ++rules;
  for (i = 0; i < step_n; ++i) {
    if (steps[i].n > cases) cases = steps[i].n;
    if (steps[i].words_n > cases) cases = steps[i].words_n;
    checks |= !strcmp(steps[i].verb, "then") || !strcmp(steps[i].verb, "tune");
  }
  for (i = 0; i < step_n; ++i) {
    if (steps[i].n != 1 && steps[i].n != cases) checks = 0;
    if (steps[i].words_n != 1 && steps[i].words_n != cases) checks = 0;
  }
  if (!checks) {
    printf("  line %d: %s: checks nothing, or its values do not match up\n",
           rule_line, rule);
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
      printf("  line %d: %s (case %d): %s\n", rule_line, rule, c + 1, why);
      ++bad_rules;
      return;
    }
}

/* ── reading the spec ── */

static void fail(int line, const char *what) {
  printf("  line %d: %s\n", line, what);
  exit(1);
}

static char *trim(char *s) {
  char *e = s + strlen(s);
  while (*s == ' ' || *s == '\t') ++s;
  while (e > s && strchr(" \t\r\n", e[-1])) --e;
  *e = 0;
  return s;
}

static int number(const char *w, double *v) {
  static const struct {
    const char *w;
    double v;
  } shared[] = {
    {"no", 0},    {"none", 0}, {"yes", 1},  {"up", 1},
    {"right", 2}, {"down", 3}, {"left", 4},
  };
  char *end;
  size_t i;
  for (i = 0; i < sizeof shared / sizeof *shared; ++i)
    if (!strcmp(w, shared[i].w)) {
      *v = shared[i].v;
      return 1;
    }
  *v = strtod(w, &end);
  return *w && !*end;
}

static void read_step(int line, const char *verb, char *rest) {
  static const char *const ops[] = {
    " = ", " != ", " < ", " <= ", " > ", " >= ", " ~ "};
  Step *s = &steps[step_n++];
  char *at = NULL, *v = NULL, *next;
  size_t i;
  if (step_n > MAX_STEPS) fail(line, "too many steps");
  memset(s, 0, sizeof *s);
  s->line = line;
  strcpy(s->verb, verb);
  strcpy(s->op, "=");
  s->words_n = 1;
  if (!strcmp(verb, "wait"))
    v = rest;
  else {
    s->words_n = 0;
    for (i = 0; i < sizeof ops / sizeof *ops && !at; ++i)
      if ((at = strstr(rest, ops[i]))) {
        v = at + strlen(ops[i]);
        snprintf(s->op, sizeof s->op, "%.*s", (int)strlen(ops[i]) - 2,
                 ops[i] + 1);
        *at = 0;
      }
    if (!v && strcmp(verb, "when") && strcmp(verb, "given"))
      fail(line, "no value");
    if (strcmp(verb, "then") && strcmp(s->op, "="))
      fail(line, "only \"then\" compares");
    for (; rest; rest = next) {
      if ((next = strchr(rest, '|'))) *next++ = 0;
      if (s->words_n == MAX_CASES) fail(line, "too many cases");
      snprintf(s->words[s->words_n++], sizeof s->words[0], "%s", trim(rest));
    }
  }
  if (!v) {
    s->v[0] = 1;
    s->n = 1;
    return;
  }
  for (; v; v = next) {
    if ((next = strchr(v, '|'))) *next++ = 0;
    if (s->n == MAX_CASES || !number(trim(v), &s->v[s->n++]))
      fail(line, "not a value");
  }
}

/* The spec's lines, the shared rules in place of their "shares". */
static struct {
  int at; /* its line in its own file */
  char text[512];
} lines[MAX_LINES];
static int line_n;

/* What a shared file's words are in the game: a word, or some steps. */
typedef struct {
  char shared[96], own[256];
} Where;

static const char *own_word(const Where *w, int n, const char *word) {
  while (n--)
    if (!strcmp(w[n].shared, word)) return w[n].own;
  return word;
}

static void add_line(int at, const char *text) {
  if (line_n == MAX_LINES) fail(at, "the spec is too long");
  lines[line_n].at = at;
  snprintf(lines[line_n++].text, sizeof lines[0].text, "%s", text);
}

/* A step of a shared file, said in the game's words. */
static void add_reworded(int at, char *s, const Where *w, int n) {
  static const char *const ops[] = {
    " = ", " != ", " < ", " <= ", " > ", " >= ", " ~ "};
  char out[512], *verb = s, *words, *value = NULL, *next, op[5] = "";
  const char *own;
  size_t i;
  if (!(words = strchr(s, ' '))) {
    add_line(at, s);
    return;
  }
  *words++ = 0;
  for (i = 0; i < sizeof ops / sizeof *ops && !value; ++i)
    if ((value = strstr(words, ops[i]))) {
      strcpy(op, ops[i]);
      *value = 0;
      value += strlen(op);
    }
  own = own_word(w, n, trim(words));
  if (!strncmp(own, "given ", 6) || !strncmp(own, "when ", 5)) {
    snprintf(out, sizeof out, "%s", own);
    for (s = out; s; s = next) {
      if ((next = strchr(s, ';'))) *next++ = 0;
      add_line(at, trim(s));
    }
    return;
  }
  i = (size_t)snprintf(out, sizeof out, "%s %s%s", verb, own, op);
  for (; value; value = next) {
    if ((next = strchr(value, '|'))) *next++ = 0;
    i += (size_t)snprintf(out + i, sizeof out - i, "%s%s",
                          own_word(w, n, trim(value)), next ? " | " : "");
  }
  add_line(at, out);
}

/* Add a file's lines; `spec` is where shared/ stands beside, `w` a shared file's words in the game. */
static void read_file(const char *name, const char *spec, const Where *w,
                      int n) {
  FILE *f = fopen(name, "r");
  char buf[512], shares[128] = "", path[512], *s, *is;
  Where where[MAX_WHERE];
  int at = 0, where_n = 0, more;
  if (!f) {
    printf("  cannot read %s\n", name);
    exit(1);
  }
  do {
    more = fgets(buf, sizeof buf, f) != NULL;
    ++at;
    if (!more) *buf = 0;
    s = trim(buf);
    if (*s != '|' && (is = strchr(s, '#')) && strncmp(s, "key ", 4)) *is = 0;
    s = trim(s);
    if (*shares && !strncmp(s, "where ", 6) && (is = strstr(s, " is "))) {
      if (where_n == MAX_WHERE) fail(at, "too many \"where\"");
      *is = 0;
      snprintf(where[where_n].shared, sizeof where[0].shared, "%s",
               trim(s + 6));
      snprintf(where[where_n++].own, sizeof where[0].own, "%s", trim(is + 4));
      continue;
    }
    if (*shares) {
      snprintf(path, sizeof path, "%.*sshared/%s.spec",
               (int)(strrchr(spec, '/') ? strrchr(spec, '/') + 1 - spec : 0),
               spec, shares);
      read_file(path, spec, where, where_n);
      *shares = 0;
      where_n = 0;
    }
    if (!strncmp(s, "shares ", 7)) {
      snprintf(shares, sizeof shares, "%s", trim(s + 7));
      for (s = shares; *s; ++s)
        if (*s == ' ') *s = '-';
    } else if (w && (!strncmp(s, "given ", 6) || !strncmp(s, "when ", 5) ||
                     !strncmp(s, "then ", 5)))
      add_reworded(at, s, w, n);
    else
      add_line(at, s);
  } while (more);
  fclose(f);
}

int main(int argc, char **argv) {
  char *buf, *s, *rest;
  double is;
  int i, line;
  if (argc < 2) {
    fprintf(stderr, "usage: rules <game>.spec\n");
    return 2;
  }
  read_file(argv[1], argv[1], NULL, 0);
  for (i = 0; i < line_n; ++i) {
    buf = lines[i].text;
    line = lines[i].at;
    if (*(s = trim(buf)) == '|') {
      if (!rule_line || map_n == MAX_ROWS)
        fail(line, "a map before the first scene, or too high");
      if (!(rest = strchr(++s, '|'))) fail(line, "a map's row ends with |");
      *rest = 0;
      for (rest = s; *rest; ++rest)
        if (*rest != ' ' && !*key[*rest & 127]) fail(line, "not in the key");
      if (!map_n && step_n < MAX_STEPS) {
        memset(&steps[step_n], 0, sizeof steps[0]);
        steps[step_n].line = line;
        steps[step_n].words_n = steps[step_n].n = 1;
        strcpy(steps[step_n++].verb, "map");
      }
      if (!step_n || strcmp(steps[step_n - 1].verb, "map"))
        fail(line, "a scene has one map");
      snprintf(map[map_n++], MAX_WIDE, "%s", s);
      continue;
    }
    if ((s = strchr(buf, '#'))) *s = 0;
    s = trim(buf);
    if ((rest = strchr(s, ' '))) {
      *rest++ = 0;
      rest = trim(rest);
    } else
      rest = s + strlen(s);
    if (!*s || !strcmp(s, "game") || !strcmp(s, "cute")) continue;
    /* what players go by: the game has to know it, too */
    if (!strcmp(s, "goal") || !strcmp(s, "toward") || !strcmp(s, "risk") ||
        !strcmp(s, "over")) {
      if ((s = strstr(rest, " rises"))) *s = 0;
      if (!spec_fact(rest, &is)) fail(line, "a fact the game does not know");
      continue;
    }
    if (!strcmp(s, "key")) {
      if (!*rest || rest[1] != ' ')
        fail(line, "a key is a character and what it means");
      snprintf(key[*rest & 127], sizeof key[0], "%s", trim(rest + 1));
    } else if (!strcmp(s, "rule") || !strcmp(s, "scene")) {
      finish_rule();
      rule_line = line;
      step_n = map_n = 0;
      snprintf(rule, sizeof rule, "%s", rest);
    } else if (!strcmp(s, "tune")) {
      finish_rule();
      rule_line = line;
      step_n = map_n = 0;
      snprintf(rule, sizeof rule, "tune %s", rest);
      read_step(line, s, rest);
    } else if (!strcmp(s, "given") || !strcmp(s, "when") ||
               !strcmp(s, "wait") || !strcmp(s, "then")) {
      if (!rule_line) fail(line, "a step before the first rule");
      read_step(line, s, rest);
    } else
      fail(line, "not a step");
  }
  finish_rule();
  printf("%s %s: %d of %d rules kept\n", bad_rules || !rules ? "FAIL" : "ok  ",
         argv[1], rules - bad_rules, rules);
  return bad_rules || !rules;
}

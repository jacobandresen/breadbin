// make-examples - writes what follows from each Studio example's src/ and
// assets/: project.json, README.md, Makefile, its line in files.json, and (for the
// games) gen/* for native builds. The assets are the Studio editors' own
// files, docs/play/studio/examples/<id>/assets/: open that folder in the
// Studio, or edit the files, and run this. Nothing else makes them.
//
//   node tools/studio/make-examples.mjs [example ...]
//
// With BLIP_SPEC=<a checkout of blip-spec>, assets/levels.md is taken from there.

import fs from 'node:fs';
import path from 'node:path';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { parseStep, WAVES } from '../../docs/play/studio/assets/music.js';
import { pretty, ASSET_PATHS } from '../../docs/play/studio/project.js';
import { CARD_PATH, cardOf } from '../../docs/play/studio/assets/card.js';
import { levelsPath } from '../../docs/play/studio/assets/levels.js';
import { generateAssets, readAssets, drawsPixels, usedParts, usesFlags } from '../../docs/play/studio/codegen.js';

const here = path.dirname(fileURLToPath(import.meta.url));
const OUT = path.join(here, '../../docs/play/studio/examples');
const LISTS = path.join(OUT, 'files.json'); // every example's files, for the Studio in a browser, which can't list a folder
const only = process.argv.slice(2);

const NATIVE_MAKE = `
UNAME_S    := $(shell uname -s)
NATIVE_BIN := $(if $(filter Darwin,$(UNAME_S)),game-mac,game-linux)
CC         ?= gcc
SDL_CF     := $(shell pkg-config --cflags sdl2 2>/dev/null || sdl2-config --cflags 2>/dev/null)
SDL_LD     := $(shell pkg-config --libs sdl2 2>/dev/null || sdl2-config --libs 2>/dev/null)
ifeq ($(strip $(SDL_LD)),)
  ifeq ($(UNAME_S),Darwin)
    BREW_PREFIX := $(shell brew --prefix 2>/dev/null || (test -d /opt/homebrew && echo /opt/homebrew || echo /usr/local))
    SDL_CF := -I$(BREW_PREFIX)/include -I$(BREW_PREFIX)/include/SDL2 -D_THREAD_SAFE
    SDL_LD := -L$(BREW_PREFIX)/lib -lSDL2main -lSDL2 -Wl,-framework,Cocoa
  else
    SDL_LD := -lSDL2
  endif
endif

native: $(NATIVE_BIN)
mac: game-mac
linux: game-linux

game-mac game-linux: $(wildcard src/*.c gen/assets.c gen/linux.c $(RT)/bb_linux.c $(RT)/ai/*.c) $(wildcard src/*.h gen/*.h $(RT)/*.h $(RT)/ai/*.h)
\t$(CC) -O2 -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -funsigned-char -I src -I gen -I $(RT) -I $(RT)/ai $(SDL_CF) -o $@ src/*.c gen/assets.c gen/linux.c $(RT)/bb_linux.c $(wildcard $(RT)/ai/*.c) $(SDL_LD) -lm

run: $(NATIVE_BIN)
\t./$(NATIVE_BIN)
`;

const MAKEFILE = (name, usesPixels = false, parts = [], hasNative = true) => `# Builds ${name} with a native cc65 (https://cc65.github.io), the same way
# the Breadbin Studio builds it in the browser:
#
#   make            # -> game.prg; run it with x64sc game.prg, or any C64 emulator${hasNative ? '\n#   make run        # -> native SDL2 build (macOS or Linux, no emulator needed)' : ''}
#
# The Studio writes gen/ (the runtime and the assets as C) on every build;
# when run inside docs/play/studio/examples/<name>/, it falls back to ../../runtime
# and the repo's local target/cc65 toolchain automatically.

CL65   ?= $(shell command -v cl65 2>/dev/null || echo ../../../../../target/cc65/bin/cl65)
CC65_H ?= $(abspath $(dir $(CL65))/..)
RT      = $(if $(wildcard gen/bb.c),gen,../../runtime)
RT_SRCS = $(if $(wildcard gen/bb.c),,$(RT)/bb.c $(RT)/bbfast.s $(RT)/bbirq.s $(RT)/bbsound.s${usesPixels ? ' $(RT)/bbpixel.c $(RT)/bbdraw.s' : ''}${parts.map((part) => ` $(RT)/${part}`).join('')})

# (sorted: the order the Studio links them in, so both make the same program)
SOURCES = $(sort $(filter-out gen/linux.c,$(wildcard src/*.c src/*.s gen/*.c gen/*.s))) $(RT_SRCS)

game.prg: $(SOURCES) $(wildcard src/*.h gen/*.h $(RT)/*.h)
\tCC65_HOME=$(CC65_H) $(CL65) -t c64 -C $(RT)/bb.cfg -Oirs -Cl -I src -I gen -I $(RT) -I $(RT)/ai -m game.map -o $@ $(SOURCES) && rm -f src/*.o gen/*.o $(RT)/*.o $(RT)/ai/*.o
${hasNative ? NATIVE_MAKE : ''}
clean:
\trm -f game.prg game.map game-linux game-mac src/*.o gen/*.o $(RT)/*.o $(RT)/ai/*.o

.PHONY: clean${hasNative ? ' native mac linux run' : ''}
`;

const README = (name, about, extra, levels) => `# ${name}

${about}

Made with the Breadbin Studio: open it in the Studio tab of
https://jacobandresen.github.io/breadbin/play/#studio, or build it here with
\`make\` and a native cc65.

## Files

- \`src/\`: the game, in C (cc65)
- \`assets/sprites.json\`, \`tiles.json\`, \`map.json\`, \`music.json\`: the
  SPRITES, TILES, MAP and MUSIC editors' work, as text${levels ? '\n- `assets/levels.md`: the levels, drawn as text; MAP paints them, and keeps versions of your own beside them' : ''}
- \`assets/card.png\`: the game's card in Projects and its icon, from the CARD editor
- \`gen/\`: written by every build (the runtime \`bb.h\` and the assets as C)
- \`Makefile\`: the same build with a native cc65
- \`game.prg\`: the program, written by every build when the project is in a
  folder on your disk (it is in \`.gitignore\`)
${extra}`;

const cleanLinux = (s) => String(s ?? '').replace(/\*\//g, '* /').replace(/[^\x20-\x7e]/g, '?');

function linuxInstruments(ins) {
  const lines = [
    '/* Instruments: wave, a, d, s, r, pw, vib, arp1, arp2, drum, slide */',
    `const uint8_t bb_m_ins_n = ${ins.length};`,
    `const BbIns bb_m_ins[${Math.max(1, ins.length)}] = {`,
  ];
  if (!ins.length) lines.push('  {0x40, 0, 6, 4, 4, 8, 0, 0, 0, 0, 0},');
  ins.forEach((x, idx) => {
    const w = WAVES[x.wave] ?? 0x40;
    const arp = x.arp || [0, 0];
    lines.push(
      `  {${w}, ${x.a & 15}, ${x.d & 15}, ${x.s & 15}, ${x.r & 15}, ${x.pw & 15}, ${x.vib & 15}, ${arp[0] & 15}, ${arp[1] & 15}, ${x.drum ? 1 : 0}, ${Math.max(-127, Math.min(127, x.slide | 0))}}, /* [${idx}] ${cleanLinux(x.name)} */`,
    );
  });
  return [...lines, '};', ''];
}

function linuxPatterns(pats) {
  const lines = [];
  pats.forEach((p, pi) => {
    const steps = p.steps || [];
    lines.push(`/* Pattern [${pi}] ${cleanLinux(p.name)} */`, `static const BbStep pat_s_${pi}[${Math.max(1, steps.length)}] = {`);
    if (!steps.length) lines.push('  {0, 0, 0, 0},');
    else {
      let lastIns = 0;
      const items = steps.map((st) => {
        const s = parseStep(st);
        if (s.ins != null) lastIns = s.ins;
        const n = s.release ? 255 : (s.note != null ? s.note + 1 : 0);
        return `{${n}, ${s.ins != null ? s.ins : lastIns}, ${s.fx}, ${s.param & 255}}`;
      });
      for (let i = 0; i < items.length; i += 4) lines.push(`  ${items.slice(i, i + 4).join(', ')},`);
    }
    lines.push('};');
  });
  lines.push('', `const uint8_t bb_m_pat_n = ${pats.length};`, `const BbPat bb_m_pats[${Math.max(1, pats.length)}] = {`);
  if (!pats.length) lines.push('  {6, 0, 0},');
  pats.forEach((p, pi) => lines.push(`  {${Math.max(1, p.speed | 0)}, ${(p.steps || []).length}, pat_s_${pi}},`));
  return [...lines, '};', ''];
}

function linuxSongs(songs) {
  const lines = [];
  songs.forEach((sg, si) => {
    const rs = sg.rows || [];
    lines.push(`/* Song [${si}] ${cleanLinux(sg.name)} */`, `static const uint8_t song_r_${si}[${Math.max(1, rs.length)}][3] = {`);
    if (!rs.length) lines.push('  {255, 255, 255},');
    for (const r of rs) lines.push(`  {${r.map((v) => (v == null || v < 0 ? 255 : v)).join(', ')}},`);
    lines.push('};');
  });
  lines.push('', `const uint8_t bb_m_song_n = ${songs.length};`, `const BbSong bb_m_songs[${Math.max(1, songs.length)}] = {`);
  if (!songs.length) lines.push('  {-1, 0, 0},');
  songs.forEach((sg, si) => lines.push(`  {${sg.loop == null ? -1 : sg.loop}, ${(sg.rows || []).length}, song_r_${si}},`));
  return [...lines, '};', ''];
}

/** What the native Linux version (bb_linux.c) needs besides assets.c: the game's name and card (its window's title and icon), and the music as tables for its 3-voice SID synth. */
function linuxC(name, card, music) {
  const lines = [
    '/* gen/linux.c - for the native Linux version (bb_linux.c): the game\'s name\n * (project.json), its card (assets/card.png: 64x64, a colour a pixel) and its music (assets/music.json). */',
    '#include <stdint.h>',
    '',
    `const char bb_game[] = "${cleanLinux(name)}";`,
    'const char *const bb_card[64] = {',
    ...card.map((r) => `  "${r}",`),
    '};',
    '',
    'typedef struct {',
    '  uint8_t wave, a, d, s, r, pw, vib, arp1, arp2, drum;',
    '  int8_t slide;',
    '} BbIns;',
    '',
    'typedef struct {',
    '  uint8_t note, ins, fx, param;',
    '} BbStep;',
    '',
    'typedef struct {',
    '  uint8_t speed, len;',
    '  const BbStep *steps;',
    '} BbPat;',
    '',
    'typedef struct {',
    '  int8_t loop;',
    '  uint8_t len;',
    '  const uint8_t (*rows)[3];',
    '} BbSong;',
    '',
    ...linuxInstruments(music.instruments || []),
    ...linuxPatterns(music.patterns || []),
    ...linuxSongs(music.songs || []),
  ];
  return lines.join('\n');
}

async function project(id, name, about, extra = '', nativeGen = true) {
  if (only.length && !only.includes(id)) return;
  const dir = path.join(OUT, id);
  const assets = Object.fromEntries(ASSET_PATHS.map((p) => [path.basename(p, '.json'), JSON.parse(fs.readFileSync(path.join(dir, p), 'utf8'))]));
  const src = path.join(dir, 'src');
  const files = {
    'project.json': `${pretty({ name, lang: 'c', entry: 'src/main.c', about })}\n`,
    'README.md': README(name, about, extra, assets.map.levels),
  };
  for (const f of fs.readdirSync(src).filter((x) => /\.(c|h|s)$/.test(x)).sort()) {
    files[`src/${f}`] = fs.readFileSync(path.join(src, f), 'utf8');
  }
  files.Makefile = MAKEFILE(name, drawsPixels(files), usedParts(files), nativeGen);
  for (const [k, v] of Object.entries(assets)) files[`assets/${k}.json`] = `${pretty(v)}\n`;
  if (assets.map.levels) {
    const spec = path.join(process.env.BLIP_SPEC ?? '', 'games', id, 'levels.md');
    files[levelsPath()] = fs.readFileSync(process.env.BLIP_SPEC ? spec : path.join(dir, levelsPath()), 'utf8');
  }
  if (fs.existsSync(path.join(dir, CARD_PATH))) files[CARD_PATH] = fs.readFileSync(path.join(dir, CARD_PATH));

  for (const [p, text] of Object.entries(files)) {
    if (p.startsWith('src/')) continue;
    fs.mkdirSync(path.dirname(path.join(dir, p)), { recursive: true });
    fs.writeFileSync(path.join(dir, p), text);
  }
  const lists = { ...JSON.parse(fs.readFileSync(LISTS, 'utf8')), [id]: Object.keys(files).sort() };
  fs.writeFileSync(LISTS, `${JSON.stringify(Object.fromEntries(Object.entries(lists).sort(([a], [b]) => a.localeCompare(b))), null, 1)}\n`);
  console.log(`${id}: ${Object.keys(files).length} files`);

  if (nativeGen) {
    const gen = generateAssets(readAssets(files), usesFlags(files));
    const genDir = path.join(dir, 'gen');
    fs.mkdirSync(genDir, { recursive: true });
    for (const [p, text] of Object.entries(gen)) {
      fs.writeFileSync(path.join(dir, p), text);
    }
    const linuxPath = path.join(genDir, 'linux.c');
    fs.writeFileSync(linuxPath, linuxC(name, await cardOf(files, name), assets.music));
    try {
      execFileSync('clang-format', ['-i', path.join(genDir, 'assets.h'), path.join(genDir, 'assets.c'), linuxPath], { stdio: 'ignore' });
    } catch { /* clang-format optional when regenerating without LLVM installed */ }
  }
}

await project('bubbler', 'Bubbler', 'A one-screen platformer: blow bubbles, trap the monsters, pop them for points..',
  '\n## Playing\n\nJoystick left and right to run, up to jump, fire to blow a bubble. A\nmonster caught in a bubble floats up: touch it to pop it into a sweet.\nClear the room to go on to the next round.\n');
await project('bouncer', 'Bouncer', 'Bricks, a bat and a ball: catch the falling pickups..',
  '\n## Playing\n\nJoystick left and right move the bat, two quick taps dash, fire launches the\nball. Steel takes two hits, a bomb takes its neighbours along. Prizes: W a wide\nbat, N a narrow one, S a slower ball, M three balls, F fire, L a life.\n');
await project('rally', 'Rally', 'Table tennis, 1P vs CPU or 2P local. First to 7 wins..',
  '\n## Playing\n\nUp and down move your bat, fire serves. Choose 1P vs CPU or 2P local on\nthe title screen (P1 on joystick port 2, P2 on port 1), and with left and right how good\nthe CPU is: CHILL, SHARP or WICKED.\n');
await project('serpent', 'Serpent', 'A snake that grows through a meadow of apples, rocks, golden mice and shears..',
  '\n## Playing\n\nSteer with the joystick. Eat fast for up to a x5 streak, catch the\nfleeing golden mouse for 50x streak, and grab shears to trim your tail.\n');
await project('adder', 'Adder', 'Six vipers in a pit, free-angle trails in bitmap mode, 1P or 2P local..',
  '\n## Playing\n\nLeft and right curve your viper; fire on the other joystick lets a second\nplayer in at any time. Keep off walls and bodies, go through the gaps for\npoints, and be the last one in.\n');
await project('defender', 'Defender', 'Marching alien fleet, crumbling shields, saucers, divers and wave-5 mothership..',
  '\n## Playing\n\nLeft and right move the cannon, fire shoots. Hit streaks raise the\nmultiplier; watch for saucers charging a death ray and diving aliens.\n');
await project('meteors', 'Meteors', 'Spin, thrust and split asteroids in bitmap mode with 16 rotated ship sprites..',
  '\n## Playing\n\nLeft and right turn, up thrusts, fire shoots, down jumps to hyperspace.\nSplit rocks, catch crystals for 500 points, and watch out for saucers.\n');
await project('kubo', 'Kubo', 'Hop over fourteen boards of cubes and light them all, for one or two..',
  '\n## Playing\n\nPush the stick into a corner to hop that way; one way alone hops to the next\ncorner clockwise. Fire stomps, once a stage, and stuns what is near. A balloon\ntakes you back to the top. Fire on the other joystick lets a second player in at any time.\n');
await project('warlock', 'Warlock', 'Candlelit cellar maze shooter with invisible wraiths, Reveal and Arcane Lance, 1P or 2P co-op..',
  '\n## Playing\n\nWalk and aim with the joystick. Tap fire to shoot a bolt, hold fire to\ncast Reveal (exposes wraiths and alerts hounds). Cleanse all stones and clear the cellar: the\nseal on the stairs says how much is left, and a wisp shows what is next.\n');
await project('raider', 'Raider', 'Carrier-launched vertical fighter sweep with throttle, stall, ammo crates and boss, 1P or 2P wingman..',
  '\n## Playing\n\nLeft and right steer, up and down set throttle (do not stall!), fire\nshoots. Catch parachute crates for ammo and bring down the end-of-stage bomber.\n\n## Levels\n\nEach level is a room in MAP, from `level 1` on: paint the giant\'s guns and\nlasers (`map gun`, `map laser`) where they sit on it, up to 12. Its values are\nthe giant\'s name (8 letters), the planes to shoot down before it comes, the\nhits it takes, the rounds in its bursts, and 1 for each way it fires in:\nfans, aims, sweeps, curtains. A room more is a level more.\n');
await project('orbit', 'Orbit', 'Tube shooter on the rim of a 3D star tunnel, 100 light-hours home, 1P or 2P co-op..',
  '\n## Playing\n\nLeft and right orbit the rim, fire shoots inward, down fires the charge\ncannon when ready. Clear every swirl to make the 100 light-hours home.\n\n## Stops\n\nEach stop is a room in MAP, `stop 1` to `stop 8`: its three waves are painted, a\nrow each, with the ways its four swirls fly in (`map spiral`, `map loop`,\n`map eight`, `map edge`). Its values are its name, its card\'s words and planet,\nwhen the swirls, rocks and gates come (in 1/50 s; none: they don\'t), 1 for\n`mirror`, `narrow` and `dust`, and what the friend wants and gives:\n\n- `wish`: 1 whole swirls, 2 at most so many rocks hit, 3 gates, 4 no ship lost,\n  5 full cannons; `wish count` says how many\n- `gift`: 1 a shield, 2 double shot, 3 a full cannon, 4 a slower wave\n');
await project('brawler', 'Brawler', 'One-on-one martial arts: ten fighters, tricks and supers, a ladder, survival, training and 2P versus.',
  '\n## Playing\n\nBack guards high, down+back guards low. With fire, the stick says which blow it is:\n\n| Stick | Blow |\n|---|---|\n| none | quick punch; close by, a throw |\n| toward | high kick; from afar, a flying kick |\n| back | roundhouse |\n| down | low kick |\n| down+back | sweep |\n| up | hard punch |\n| up+toward | uppercut |\n| in the air | punch; with the stick to a side, a kick |\n| down, toward | the first trick |\n| down, back | the second |\n| back, down, toward | the third |\n\nA blow unlike the last fills the gauge under your health: full, that trick is a super, at double strength.\nOn the title screen up and down choose 1P Ladder, 2P Versus, Training or Survival, left and\nright the AI: CHILL, SHARP or WICKED. The first opponent is easy on all three. Training shows the\nfighter\'s three tricks and run of blows one after the other, and goes on as each is done.\n\n## Stages\n\nThe rooms after `arena` in MAP are the stages. Paint a stage\'s name in row 3 and\nwhat stands before its sky in rows 4 to 11; the rest is the arena\'s, which is also\nall of the docks. Its values are the colours of the sky (`sky high`,\n`sky middle`, `sky low`), the ground, the water or ground behind the people,\nwhat is behind the gauges (`top`), the ground in front and the hills, the\ntile that stands at both ends to be thrown against (`end`), and its tune.\n');
await project('coast', 'Coast', 'OutRun-style summer road trip along an imaginary coast with 5 radio stations, forks and nitrous..',
  '\n## Playing\n\nOn the title screen up and down tune the radio, left and right choose the AI: CHILL, SHARP\nor WICKED. Left and right steer, up is gas, down brakes, fire fires nitrous. Keep left or right at forks to choose your route.\n\n## Stages\n\nThe 15 stages are painted in MAP, six to a room, each in a block of 20 x 8\ntiles: its name, the road as `-`, `/` and `\\` (in the middle row straight,\nabove it bending right, below it left), and its numbers down the side. From the\ntop: the stages its left and right forks lead to, length (10 m), time (1/10 s),\ntraffic, the slowest and the fastest car (km/h), sea to the left and right (`W`)\nwith sand between (`S`), then how far down the coast it is and its postcards.\nPaint a block more and send a fork there: that is a stage more.\n');
await project('pixels', 'Pixels', 'A tour of the bitmap mode: lines, circles, fills, blits racing plots, bouncing balls, and peek and poke.',
  '\n## Playing\n\nJoystick left and right, or fire, changes the scene. Five scenes: lines,\ncircles and fills; a race between plotting and blitting; bouncing balls;\npeeking and poking pixels; and a UFO sprite flying over the bitmap.\n', false);
await project('blank', 'My Game', 'A hero, a room, a tune. Start here.', '', false);

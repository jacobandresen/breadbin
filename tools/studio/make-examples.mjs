// make-examples - generates each Studio example's assets/*.json, files.json,
// project.json, README.md, Makefile, and (for the 14 games) gen/* for native
// CLI builds. All example sources and asset generators live in one place:
// docs/play/studio/examples/<id>/.
//
//   node tools/studio/make-examples.mjs

import fs from 'node:fs';
import path from 'node:path';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { parseStep, WAVES } from '../../docs/play/studio/assets/music.js';
import { pretty } from '../../docs/play/studio/project.js';
import { generateAssets, drawsPixels } from '../../docs/play/studio/codegen.js';
import { bubblerAssets } from '../../docs/play/studio/examples/bubbler/assets.mjs';
import { bouncerAssets } from '../../docs/play/studio/examples/bouncer/assets.mjs';
import { rallyAssets } from '../../docs/play/studio/examples/rally/assets.mjs';
import { serpentAssets } from '../../docs/play/studio/examples/serpent/assets.mjs';
import { adderAssets } from '../../docs/play/studio/examples/adder/assets.mjs';
import { defenderAssets } from '../../docs/play/studio/examples/defender/assets.mjs';
import { meteorsAssets } from '../../docs/play/studio/examples/meteors/assets.mjs';
import { kuboAssets } from '../../docs/play/studio/examples/kubo/assets.mjs';
import { warlockAssets } from '../../docs/play/studio/examples/warlock/assets.mjs';
import { raiderAssets } from '../../docs/play/studio/examples/raider/assets.mjs';
import { roundsAssets } from '../../docs/play/studio/examples/rounds/assets.mjs';
import { orbitAssets } from '../../docs/play/studio/examples/orbit/assets.mjs';
import { brawlerAssets } from '../../docs/play/studio/examples/brawler/assets.mjs';
import { coastAssets } from '../../docs/play/studio/examples/coast/assets.mjs';
import { pixelsAssets } from '../../docs/play/studio/examples/pixels/assets.mjs';
import { blankAssets } from '../../docs/play/studio/examples/blank/assets.mjs';

const here = path.dirname(fileURLToPath(import.meta.url));
const OUT = path.join(here, '../../docs/play/studio/examples');

const MAKEFILE = (name, usesPixels = false) => `# Builds ${name} with a native cc65 (https://cc65.github.io), the same way
# the breadbin Studio builds it in the browser:
#
#   make            # -> game.prg; run it with x64sc game.prg, or any C64 emulator
#
# The Studio writes gen/ (the runtime and the assets as C) on every build;
# when run inside docs/play/studio/examples/<name>/, it falls back to ../../runtime
# and the repo's local target/cc65 toolchain automatically.

CL65   ?= $(shell command -v cl65 2>/dev/null || echo ../../../../../target/cc65/bin/cl65)
CC65_H ?= $(abspath $(dir $(CL65))/..)
RT      = $(if $(wildcard gen/bb.c),gen,../../runtime)
RT_SRCS = $(if $(wildcard gen/bb.c),,$(RT)/bb.c $(RT)/bbfast.s $(RT)/bbirq.s $(RT)/bbsound.s${usesPixels ? ' $(RT)/bbpixel.c $(RT)/bbdraw.s' : ''})

# (sorted: the order the Studio links them in, so both make the same program)
SOURCES = $(sort $(filter-out gen/music_linux.c,$(wildcard src/*.c src/*.s gen/*.c gen/*.s))) $(RT_SRCS)

game.prg: $(SOURCES) $(wildcard src/*.h gen/*.h $(RT)/*.h)
\tCC65_HOME=$(CC65_H) $(CL65) -t c64 -Oirs -Cl -I src -I gen -I $(RT) -Wl -D,__HIMEM__=0xC000 -m game.map -o $@ $(SOURCES) && rm -f src/*.o gen/*.o $(RT)/*.o

clean:
\trm -f game.prg game.map src/*.o gen/*.o $(RT)/*.o

.PHONY: clean
`;

const README = (name, about, extra) => `# ${name}

${about}

Made with the breadbin Studio: open it in the Hack tab of
https://jacobandresen.github.io/breadbin/play/#hack, or build it here with
\`make\` and a native cc65.

## Files

- \`src/\`: the game, in C (cc65)
- \`assets/sprites.json\`, \`tiles.json\`, \`map.json\`, \`music.json\`: the
  SPRITES, TILES, MAP and MUSIC editors' work, as text
- \`gen/\`: written by every build (the runtime \`bb.h\` and the assets as C)
- \`Makefile\`: the same build with a native cc65
- \`game.prg\`: the program, written by every build when the project is in a
  folder on your disk (it is in \`.gitignore\`)
${extra}`;

/** Emit C data tables of assets.music for the native Linux 3-voice SID synth (bb_linux.c). */
function musicLinuxC(music) {
  const ins = music.instruments || [];
  const pats = music.patterns || [];
  const songs = music.songs || [];
  const clean = (s) => String(s ?? '').replace(/\*\//g, '* /').replace(/[^\x20-\x7e]/g, '?');
  const lines = [
    '/* gen/music_linux.c - tracker data for native Linux 3-voice SID synth (bb_linux.c). */',
    '#include <stdint.h>',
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
    '/* Instruments: wave, a, d, s, r, pw, vib, arp1, arp2, drum, slide */',
    `const uint8_t bb_m_ins_n = ${ins.length};`,
    `const BbIns bb_m_ins[${Math.max(1, ins.length)}] = {`,
  ];
  if (!ins.length) lines.push('  {0x40, 0, 6, 4, 4, 8, 0, 0, 0, 0, 0},');
  ins.forEach((x, idx) => {
    const w = WAVES[x.wave] ?? 0x40;
    const arp = x.arp || [0, 0];
    lines.push(
      `  {${w}, ${x.a & 15}, ${x.d & 15}, ${x.s & 15}, ${x.r & 15}, ${x.pw & 15}, ${x.vib & 15}, ${arp[0] & 15}, ${arp[1] & 15}, ${x.drum ? 1 : 0}, ${Math.max(-127, Math.min(127, x.slide | 0))}}, /* [${idx}] ${clean(x.name)} */`,
    );
  });
  lines.push('};', '');
  pats.forEach((p, pi) => {
    const steps = p.steps || [];
    lines.push(`/* Pattern [${pi}] ${clean(p.name)} */`);
    lines.push(`static const BbStep pat_s_${pi}[${Math.max(1, steps.length)}] = {`);
    if (!steps.length) {
      lines.push('  {0, 0, 0, 0},');
    } else {
      let lastIns = 0;
      const items = steps.map((st) => {
        const s = parseStep(st);
        if (s.ins != null) lastIns = s.ins;
        const n = s.release ? 255 : (s.note != null ? s.note + 1 : 0);
        return `{${n}, ${s.ins != null ? s.ins : lastIns}, ${s.fx}, ${s.param & 255}}`;
      });
      for (let i = 0; i < items.length; i += 4) {
        lines.push(`  ${items.slice(i, i + 4).join(', ')},`);
      }
    }
    lines.push('};');
  });
  lines.push('', `const uint8_t bb_m_pat_n = ${pats.length};`);
  lines.push(`const BbPat bb_m_pats[${Math.max(1, pats.length)}] = {`);
  if (!pats.length) lines.push('  {6, 0, 0},');
  pats.forEach((p, pi) => lines.push(`  {${Math.max(1, p.speed | 0)}, ${(p.steps || []).length}, pat_s_${pi}},`));
  lines.push('};', '');
  songs.forEach((sg, si) => {
    const rs = sg.rows || [];
    lines.push(`/* Song [${si}] ${clean(sg.name)} */`);
    lines.push(`static const uint8_t song_r_${si}[${Math.max(1, rs.length)}][3] = {`);
    if (!rs.length) lines.push('  {255, 255, 255},');
    for (const r of rs) lines.push(`  {${r[0] < 0 ? 255 : r[0]}, ${r[1] < 0 ? 255 : r[1]}, ${r[2] < 0 ? 255 : r[2]}},`);
    lines.push('};');
  });
  lines.push('', `const uint8_t bb_m_song_n = ${songs.length};`);
  lines.push(`const BbSong bb_m_songs[${Math.max(1, songs.length)}] = {`);
  if (!songs.length) lines.push('  {-1, 0, 0},');
  songs.forEach((sg, si) => lines.push(`  {${sg.loop == null ? -1 : sg.loop}, ${(sg.rows || []).length}, song_r_${si}},`));
  lines.push('};', '');
  return lines.join('\n');
}

function project(id, name, about, assets, extra = '', nativeGen = true) {
  const dir = path.join(OUT, id);
  const src = path.join(dir, 'src');
  const files = {
    'project.json': `${pretty({ name, lang: 'c', entry: 'src/main.c', about })}\n`,
    'README.md': README(name, about, extra),
    '.gitignore': '# what builds make (the Studio writes game.prg into a folder it saves to)\ngame.prg\ngame.map\ngame-linux\n*.o\n',
  };
  for (const f of fs.readdirSync(src).filter((x) => /\.(c|h|s)$/.test(x)).sort()) {
    files[`src/${f}`] = fs.readFileSync(path.join(src, f), 'utf8');
  }
  files.Makefile = MAKEFILE(name, drawsPixels(files));
  for (const [k, v] of Object.entries(assets)) files[`assets/${k}.json`] = `${pretty(v)}\n`;

  fs.rmSync(path.join(dir, 'assets'), { recursive: true, force: true });
  for (const [p, text] of Object.entries(files)) {
    if (p.startsWith('src/')) continue;
    fs.mkdirSync(path.dirname(path.join(dir, p)), { recursive: true });
    fs.writeFileSync(path.join(dir, p), text);
  }
  fs.writeFileSync(path.join(dir, 'files.json'), `${JSON.stringify(Object.keys(files).sort(), null, 1)}\n`);
  console.log(`${id}: ${Object.keys(files).length} files`);

  if (nativeGen) {
    const gen = generateAssets(assets);
    const genDir = path.join(dir, 'gen');
    fs.mkdirSync(genDir, { recursive: true });
    for (const [p, text] of Object.entries(gen)) {
      fs.writeFileSync(path.join(dir, p), text);
    }
    const musicPath = path.join(genDir, 'music_linux.c');
    fs.writeFileSync(musicPath, musicLinuxC(assets.music));
    try {
      execFileSync('clang-format', ['-i', path.join(genDir, 'assets.h'), path.join(genDir, 'assets.c'), musicPath], { stdio: 'ignore' });
    } catch { /* clang-format optional when regenerating without LLVM installed */ }
  }
}

project('bubbler', 'Bubbler', 'A one-screen platformer: blow bubbles, trap the monsters, pop them for points..', bubblerAssets(),
  '\n## Playing\n\nJoystick left and right to run, up to jump, fire to blow a bubble. A\nmonster caught in a bubble floats up: touch it to pop it into a cherry.\nClear the room to go on to the next round.\n');
project('bouncer', 'Bouncer', 'Bricks, a bat and a ball: catch the falling pickups..', bouncerAssets(),
  '\n## Playing\n\nJoystick left and right move the bat, two quick taps dash, fire launches the\nball. Steel takes two hits, a bomb takes its neighbours along. Prizes: W a wide\nbat, N a narrow one, S a slower ball, M three balls, F fire, L a life.\n');
project('rally', 'Rally', 'Table tennis, 1P vs CPU or 2P local. First to 7 wins..', rallyAssets(),
  '\n## Playing\n\nUp and down move your bat, fire serves. Choose 1P vs CPU or 2P local on\nthe title screen (P1 on joystick port 2, P2 on port 1).\n');
project('serpent', 'Serpent', 'A snake that grows through a meadow of apples, rocks, golden mice and shears..', serpentAssets(),
  '\n## Playing\n\nSteer with the joystick. Eat fast for up to a x5 streak, catch the\nfleeing golden mouse for 50x streak, and grab shears to trim your tail.\n');
project('adder', 'Adder', 'Six vipers in a pit, free-angle trails in bitmap mode, 1P or 2P local..', adderAssets(),
  '\n## Playing\n\nLeft and right curve your viper (port 2); fire in port 1 lets a second\nplayer in at any time. Keep off walls and bodies, go through the gaps for\npoints, and be the last one in.\n');
project('defender', 'Defender', 'Marching alien fleet, crumbling shields, saucers, divers and wave-5 mothership..', defenderAssets(),
  '\n## Playing\n\nLeft and right move the cannon, fire shoots. Hit streaks raise the\nmultiplier; watch for saucers charging a death ray and diving aliens.\n');
project('meteors', 'Meteors', 'Spin, thrust and split asteroids in bitmap mode with 16 rotated ship sprites..', meteorsAssets(),
  '\n## Playing\n\nLeft and right turn, up thrusts, fire shoots, down jumps to hyperspace.\nSplit rocks, catch crystals for 500 points, and watch out for saucers.\n');
project('kubo', 'Kubo', 'Hop over fourteen boards of cubes and light them all, for one or two..', kuboAssets(),
  '\n## Playing\n\nPush the stick into a corner to hop that way; one way alone hops to the next\ncorner clockwise. Fire stomps, once a stage, and stuns what is near. A balloon\ntakes you back to the top. Fire in port 1 lets a second player in at any time.\n');
project('warlock', 'Warlock', 'Candlelit cellar maze shooter with invisible wraiths, Reveal and Arcane Lance, 1P or 2P co-op..', warlockAssets(),
  '\n## Playing\n\nWalk and aim with the joystick. Tap fire to shoot a bolt, hold fire to\ncast Reveal (exposes wraiths and alerts hounds). Cleanse all runes and clear the cellar.\n');
project('raider', 'Raider', 'Carrier-launched vertical fighter sweep with throttle, stall, ammo crates and boss, 1P or 2P wingman..', raiderAssets(),
  '\n## Playing\n\nLeft and right steer, up and down set throttle (do not stall!), fire\nshoots. Catch parachute crates for ammo and bring down the end-of-stage bomber.\n');
project('rounds', 'Rounds', 'Copenhagen dawn cargo-bike paper round with weather and traffic, 1P or 2P tandem..', roundsAssets(),
  '\n## Playing\n\nSteer with left/right, pedal faster/slower with up/down, fire throws a\npaper toward your side. Hit lit yellow subscriber doors and reach Nyhavn.\n');
project('orbit', 'Orbit', 'Tube shooter on the rim of a 3D star tunnel, 100 light-hours home, 1P or 2P co-op..', orbitAssets(),
  '\n## Playing\n\nLeft and right orbit the rim, fire shoots inward, down fires the charge\ncannon when ready. Clear every swirl to make the 100 light-hours home.\n');
project('brawler', 'Brawler', 'One-on-one martial arts fighter with 6 fighters, specials, ladder, training and 2P versus..', brawlerAssets(),
  '\n## Playing\n\nBack guards high, down+back guards low, fire punches, down+fire kicks low,\nup+fire kicks high, forward+fire throws a fireball. Choose 1P Ladder, 2P Versus or Training.\n');
project('coast', 'Coast', 'OutRun-style summer road trip along an imaginary coast with 3 radio stations, forks and nitrous..', coastAssets(),
  '\n## Playing\n\nPick a radio station on the title screen. Left and right steer, up is gas,\ndown brakes, fire fires nitrous. Keep left or right at forks to choose your route.\n');
project('pixels', 'Pixels', 'A tour of the bitmap mode: lines, circles, fills, blits racing plots, bouncing balls, and peek and poke.', pixelsAssets(),
  '\n## Playing\n\nJoystick left and right, or fire, changes the scene. Five scenes: lines,\ncircles and fills; a race between plotting and blitting; bouncing balls;\npeeking and poking pixels; and a UFO sprite flying over the bitmap.\n', false);
project('blank', 'My Game', 'A hero, a room, a tune. Start here.', blankAssets(), '', false);

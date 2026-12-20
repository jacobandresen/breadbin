// playtest.mjs - automated C64 gameplay playtester for all 14 Blip games on breadbin.wasm.
// Inspired by blip's bot_bench / fun_report: verifies boot, start, live control response
// (active vs idle), motion activity, C64 colour richness, SID audio loudness, and 2P port 1.
//
//   node c64/playtest.mjs [game ...]

import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadBlipPlaythroughs, loadSymbols, C64Probe } from './blip-playtests.mjs';
import { SCRIPTS, UP, DOWN, LEFT, RIGHT, FIRE } from './sticks.mjs';

const here = path.dirname(fileURLToPath(import.meta.url));
const root = path.resolve(here, '..');
const GAMES = [
  'bubbler', 'bouncer', 'rally', 'serpent', 'adder', 'defender', 'meteors',
  'kubo', 'warlock', 'raider', 'rounds', 'orbit', 'brawler', 'coast',
];
const TWO_P = new Set(['rally', 'adder', 'kubo', 'warlock', 'raider', 'rounds', 'orbit', 'brawler']);


const { instance } = await WebAssembly.instantiate(
  fs.readFileSync(path.join(root, 'docs/play/breadbin.wasm')),
  { env: { host_peek: () => 0, host_poke() {}, host_event() {} } },
);
const w = instance.exports;
const put = (b) => {
  const p = w.bb_alloc(b.length);
  new Uint8Array(w.memory.buffer, p, b.length).set(b);
  return [p, b.length];
};
const font = new Uint8Array(4096);

function runGame(prg, mode, scriptFn, frames = 160, id = '') {
  const m = w.bb_machine_new(...put(prg), ...put(font), 44100);
  // Boot into title
  for (let i = 0; i < 50; i++) w.bb_machine_frame(m);
  const titlePx = new Uint32Array(w.memory.buffer, w.bb_machine_frame(m), 384 * 272).slice();

  // If 2P test, press DOWN once on title before FIRE
  if (mode === '2p') {
    w.bb_machine_joy(m, 2, DOWN);
    for (let i = 0; i < 3; i++) w.bb_machine_frame(m);
    w.bb_machine_joy(m, 2, 0);
    for (let i = 0; i < 4; i++) w.bb_machine_frame(m);
  }

  // Start game with FIRE
  w.bb_machine_joy(m, 2, FIRE);
  for (let i = 0; i < 4; i++) w.bb_machine_frame(m);
  w.bb_machine_joy(m, 2, 0);
  for (let i = 0; i < 30; i++) w.bb_machine_frame(m);
  // In Brawler 2P Versus, confirm both fighters on the select screen
  if (mode === '2p' && id === 'brawler') {
    w.bb_machine_joy(m, 2, FIRE);
    w.bb_machine_joy(m, 1, FIRE);
    for (let i = 0; i < 4; i++) w.bb_machine_frame(m);
    w.bb_machine_joy(m, 2, 0);
    w.bb_machine_joy(m, 1, 0);
    for (let i = 0; i < 115; i++) w.bb_machine_frame(m); // past 2.1s round bow
  }
  // In Raider, carrier take-off takes 4.4s holding fire before flight controls unlock
  if (mode === '2p' && id === 'raider') {
    w.bb_machine_joy(m, 2, FIRE);
    for (let i = 0; i < 280; i++) w.bb_machine_frame(m);
    w.bb_machine_joy(m, 2, 0);
  }
  // In some games player 2 joins with fire in port 1
  if (mode === '2p' && id !== 'brawler') {
    w.bb_machine_joy(m, 1, FIRE);
    for (let i = 0; i < 4; i++) w.bb_machine_frame(m);
    w.bb_machine_joy(m, 1, 0);
  }
  const startPx = new Uint32Array(w.memory.buffer, w.bb_machine_frame(m), 384 * 272).slice();

  let prevPx = startPx;
  let activeFrames = 0;
  let audioPeak = 0;
  let colors = new Set();
  const moments = []; // the picture twice a second

  for (let f = 0; f < frames; f++) {
    const bits = scriptFn(f);
    if (mode === '2p') {
      w.bb_machine_joy(m, 2, 0);
      w.bb_machine_joy(m, 1, bits);
    } else {
      w.bb_machine_joy(m, 2, bits);
    }
    const ptr = w.bb_machine_frame(m);
    const curPx = new Uint32Array(w.memory.buffer, ptr, 384 * 272);
    // Audio RMS/peak from real reSID output
    const n = w.bb_out_len() >> 1;
    if (n > 0) {
      const pcm = new Int16Array(w.memory.buffer, w.bb_out_ptr(), n);
      for (let i = 0; i < n; i += 8) {
        const a = Math.abs(pcm[i]);
        if (a > audioPeak) audioPeak = a;
      }
    }
    if (f % 25 === 24) moments.push(curPx.slice());
    // Check frame-to-frame motion every 4 frames
    if ((f & 3) === 3) {
      let d = 0;
      for (let i = 0; i < curPx.length; i += 4) if (curPx[i] !== prevPx[i]) { d++; break; }
      if (d > 0) activeFrames++;
      prevPx = curPx.slice();
    }
    if (f === frames - 1) {
      for (let i = 0; i < curPx.length; i += 2) colors.add(curPx[i] & 0xffffff);
    }
  }
  const endPx = new Uint32Array(w.memory.buffer, w.bb_machine_frame(m), 384 * 272).slice();
  const ended = w.bb_machine_ended(m);
  w.bb_machine_free(m);

  let titleToPlay = 0;
  for (let i = 0; i < titlePx.length; i++) if (titlePx[i] !== startPx[i]) titleToPlay++;
  return { ended, titleToPlay, activeFrames, totalChecks: frames / 4, colors: colors.size, audioPeak, endPx, moments };
}

// Exact-hitbox BFS + live C64 emulator traversal check for Warlock's mazes.
// Ensures no corridor is too narrow for the wizard's 10x10 hitbox (x+1..x+10, y+1..y+10)
// and that all runes, P2 spawn, and monster spawns are reachable in every chamber.
function verifyWarlockMaze(prg) {
  const exDir = path.join(root, 'docs/play/studio/examples/warlock/assets');
  const map = JSON.parse(fs.readFileSync(path.join(exDir, 'map.json'), 'utf8'));
  const tiles = JSON.parse(fs.readFileSync(path.join(exDir, 'tiles.json'), 'utf8'));
  const solid = new Uint8Array(256);
  tiles.tiles.forEach((t, i) => { if (t && (t.flags & 1)) solid[i] = 1; });
  const runeTile = tiles.tiles.findIndex((t) => t && t.name === 'rune');
  const legend = map.legend || {};
  const chambers = map.rooms.filter((r) => /^chm /i.test(r.name));
  if (!chambers.length) return 'no chambers found';

  const spawns = [[8, 16], [8, 168], [296, 16], [296, 168], [152, 88], [152, 40]];
  for (const room of chambers) {
    const grid = new Uint8Array(40 * 25);
    const runes = [];
    for (let cy = 0; cy < 25; cy++) {
      const row = room.rows[cy] || '';
      for (let cx = 0; cx < 40; cx++) {
        const ch = row[cx] ?? ' ';
        const t = ch in legend ? legend[ch] : ch.charCodeAt(0);
        grid[cy * 40 + cx] = t;
        if (t === runeTile) runes.push([cx, cy]);
      }
    }
    const blocked = (x, y) => {
      if (x < 0 || y < 0 || x + 10 >= 320 || y + 10 >= 200) return true;
      for (const [dx, dy] of [[1, 1], [10, 1], [1, 10], [10, 10]]) {
        const cx = (x + dx) >> 3;
        const cy = (y + dy) >> 3;
        if (solid[grid[cy * 40 + cx]]) return true;
      }
      return false;
    };
    for (const [sx, sy] of spawns) {
      if (blocked(sx, sy)) return `${room.name}: spawn (${sx},${sy}) is blocked`;
    }
    // BFS on 2px grid (160x100) from P1 spawn (8, 16)
    const vis = new Uint8Array(160 * 100);
    const q = [8, 16];
    vis[(16 >> 1) * 160 + (8 >> 1)] = 1;
    for (let head = 0; head < q.length; head += 2) {
      const x = q[head], y = q[head + 1];
      for (const [dx, dy] of [[2, 0], [-2, 0], [0, 2], [0, -2]]) {
        const nx = x + dx, ny = y + dy;
        const k = (ny >> 1) * 160 + (nx >> 1);
        if (nx < 0 || ny < 0 || nx >= 320 || ny >= 200 || vis[k] || blocked(nx, ny)) continue;
        vis[k] = 1;
        q.push(nx, ny);
      }
    }
    for (const [sx, sy] of spawns) {
      if (!vis[(sy >> 1) * 160 + (sx >> 1)]) return `${room.name}: spawn (${sx},${sy}) unreachable from P1`;
    }
    for (const [rcx, rcy] of runes) {
      let ok = false;
      for (let py = rcy * 8 - 8; py <= rcy * 8 + 8 && !ok; py += 2) {
        for (let px = rcx * 8 - 8; px <= rcx * 8 + 8 && !ok; px += 2) {
          if (px >= 0 && py >= 0 && px < 320 && py < 200 && vis[(py >> 1) * 160 + (px >> 1)]) {
            if (((px + 6) >> 3) === rcx && ((py + 6) >> 3) === rcy) ok = true;
          }
        }
      }
      if (!ok) return `${room.name}: rune at (${rcx},${rcy}) unreachable`;
    }
  }

  // Live emulator check: wait past the 1s chamber entry pause, then hold RIGHT / DOWN
  // and verify the wizard moves freely in the 15x13 chamber (OX_PX = 40, start x = 58, y = 18).
  const idle = runGame(prg, '1p', () => 0, 110);
  const goRight = runGame(prg, '1p', () => RIGHT, 110);
  const goDown = runGame(prg, '1p', () => DOWN, 110);
  let rightDiff = 0;
  let downDiff = 0;
  for (let y = 36 + 12; y < 36 + 44; y++) {
    for (let x = 32 + 72; x < 32 + 240; x++) {
      if (goRight.endPx[y * 384 + x] !== idle.endPx[y * 384 + x]) rightDiff++;
    }
  }
  for (let y = 36 + 48; y < 36 + 180; y++) {
    for (let x = 32 + 48; x < 32 + 84; x++) {
      if (goDown.endPx[y * 384 + x] !== idle.endPx[y * 384 + x]) downDiff++;
    }
  }
  if (rightDiff < 10) return `live emulator: wizard blocked moving RIGHT (${rightDiff}px)`;
  if (downDiff < 10) return `live emulator: wizard blocked moving DOWN (${downDiff}px)`;
  return null;
}

/** Boot a C64 game into live play and run a closed-loop bot with white-box C64Probe. */
function runClosedLoop(prg, syms, frames, stepFn) {
  const m = w.bb_machine_new(...put(prg), ...put(font), 44100);
  const probe = new C64Probe(w, m, syms);
  for (let i = 0; i < 50; i++) w.bb_machine_frame(m);
  w.bb_machine_joy(m, 2, FIRE);
  for (let i = 0; i < 4; i++) w.bb_machine_frame(m);
  w.bb_machine_joy(m, 2, 0);
  for (let i = 0; i < 30; i++) w.bb_machine_frame(m);

  let err = null;
  for (let f = 0; f < frames; f++) {
    const res = stepFn(f, probe);
    if (typeof res === 'string') { err = res; break; }
    w.bb_machine_joy(m, 2, res || 0);
    w.bb_machine_frame(m);
  }
  const ended = w.bb_machine_ended(m);
  w.bb_machine_free(m);
  return err || (ended ? 'machine ended unexpectedly' : null);
}

// Blip-shared closed-loop C64 playthrough verifiers (mirroring /opt/Projects/blip/crates/*/src/bot.rs)
const BLIP_VERIFIERS = {
  defender(prg, syms) {
    let startAliens = 0;
    let minAliens = 999;
    let bestScore = 0;
    const err = runClosedLoop(prg, syms, 500, (f, p) => {
      // Invariant: no alien tiles (64..69) may ever corrupt row 0 HUD or wrap off-edge
      const hudAliens = p.countTiles(0, 0, (t) => t >= 64 && t <= 69);
      if (hudAliens > 0) return `alien leaked onto HUD row (${hudAliens})`;
      let alive = 0;
      let targetX = -1;
      let lowestY = -1;
      for (let cy = 2; cy <= 20; cy++) {
        for (let cx = 0; cx < 40; cx++) {
          const t = p.tile(cx, cy);
          if (t >= 64 && t <= 69) {
            alive++;
            if (cy > lowestY) { lowestY = cy; targetX = cx * 8; }
          }
        }
      }
      if (f === 0) startAliens = alive;
      if (alive < minAliens) minAliens = alive;
      const sc = p.hudNumber(7, 0, 5);
      if (sc > bestScore) bestScore = sc;
      const me = p.sprite(0).x;
      let bits = (f & 3) === 0 ? FIRE : 0;
      if (targetX >= 0) {
        if (me + 6 < targetX) bits |= RIGHT;
        else if (me + 2 > targetX) bits |= LEFT;
      }
      return bits;
    });
    if (err) return { err };
    const killed = Math.max(0, startAliens - minAliens);
    if (killed < 5 || bestScore === 0) return { err: `bot only killed ${killed} aliens (score ${bestScore})` };
    return { info: `killed=${killed} scr=${bestScore}0` };
  },

  bouncer(prg, syms) {
    let startBricks = 0;
    let minBricks = 999;
    let bestScore = 0;
    const err = runClosedLoop(prg, syms, 500, (f, p) => {
      const bricks = p.countTiles(4, 14, (t) => t >= 64 && t <= 90);
      if (f === 0) startBricks = bricks;
      if (bricks < minBricks) minBricks = bricks;
      const sc = p.hudNumber(9, 0, 5);
      if (sc > bestScore) bestScore = sc;
      const bat = p.sprite(0);
      const ball = p.sprite(3);
      if (f % 100 < 8) return FIRE;
      if (ball.en) {
        if (bat.x + 22 < ball.x + 2) return RIGHT;
        if (bat.x + 22 > ball.x + 6) return LEFT;
      }
      return 0;
    });
    if (err) return { err };
    const broken = Math.max(0, Math.floor((startBricks - minBricks) / 3));
    if (broken < 3 || bestScore === 0) return { err: `bot only broke ${broken} bricks (score ${bestScore})` };
    return { info: `bricks=${broken} scr=${bestScore}0` };
  },

  rally(prg, syms) {
    let prevX = -1;
    let prevDir = 0;
    let bounces = 0;
    const err = runClosedLoop(prg, syms, 300, (_f, p) => {
      const pad = p.sprite(0);
      const ball = p.sprite(2);
      if (ball.en) {
        if (prevX >= 0 && ball.x !== prevX) {
          const dir = ball.x > prevX ? 1 : -1;
          if (prevDir && dir !== prevDir) bounces++;
          prevDir = dir;
        }
        prevX = ball.x;
        if (pad.y + 18 < ball.y + 4) return DOWN;
        if (pad.y + 18 > ball.y + 4) return UP;
      }
      return 0;
    });
    if (err) return { err };
    if (bounces < 2) return { err: `only ${bounces} rally bounce(s)` };
    return { info: `volleys=${bounces}` };
  },

  warlock(prg) {
    const err = verifyWarlockMaze(prg);
    return err ? { err } : { info: 'bfs+nav=ok' };
  },
};

const filter = process.argv.slice(2);
const list = filter.length ? GAMES.filter((g) => filter.includes(g)) : GAMES;
let failed = 0;

console.log('GAME       STATUS  TITLE->PLAY  CTRL_DIFF  MOTION   COLS  SID_PEAK  2P_PORT1  BLIP_PT  BOT_GOAL');
console.log('---------  ------  -----------  ---------  -------  ----  --------  --------  -------  --------');

for (const id of list) {
  const prg = fs.readFileSync(path.join(here, 'games', id, 'game.prg'));
  const syms = loadSymbols(path.join(here, 'games', id, 'game.map'));
  const blipPts = loadBlipPlaythroughs(id);
  const activeFramesN = id === 'coast' ? 280 : 160;
  const active = runGame(prg, '1p', SCRIPTS[id], activeFramesN, id);
  const idle = runGame(prg, '1p', () => 0, activeFramesN, id);
  let ctrlDiff = 0;
  for (let i = 0; i < active.endPx.length; i++) if (active.endPx[i] !== idle.endPx[i]) ctrlDiff++;

  let p2Str = '-';
  let p2Ok = true;
  if (TWO_P.has(id)) {
    const p2Frames = id === 'brawler' ? 160 : 100;
    const p2Act = runGame(prg, '2p', SCRIPTS[id], p2Frames, id);
    const p2Idle = runGame(prg, '2p', () => 0, p2Frames, id);
    let p2Diff = 0;
    p2Act.moments.forEach((px, k) => px.forEach((v, i) => { if (v !== p2Idle.moments[k][i]) p2Diff++; }));
    p2Ok = !p2Act.ended && p2Diff > 0;
    p2Str = `${p2Diff}px`;
  }

  const botRes = BLIP_VERIFIERS[id] ? BLIP_VERIFIERS[id](prg, syms) : { info: '-' };
  const extraErr = botRes.err || null;
  const ok = !active.ended && active.titleToPlay > 200 && ctrlDiff > 0 && active.activeFrames > 5 && active.colors >= 3 && active.audioPeak > 100 && p2Ok && !extraErr;
  if (!ok) failed++;
  const motion = `${Math.round((active.activeFrames / active.totalChecks) * 100)}%`;
  const ptStr = blipPts.length ? `${blipPts.length} specs` : '-';
  console.log(
    `${id.padEnd(10)} ${ok ? 'PASS  ' : 'FAIL  '}  ${String(active.titleToPlay).padStart(11)}  ${String(ctrlDiff).padStart(9)}  ${motion.padStart(7)}  ${String(active.colors).padStart(4)}  ${String(active.audioPeak).padStart(8)}  ${p2Str.padStart(8)}  ${ptStr.padStart(7)}  ${extraErr ? `FAIL: ${extraErr}` : botRes.info}`,
  );
}

if (failed) {
  console.error(`\n${failed} game(s) failed playtest.`);
  process.exit(1);
}
console.log(`\nAll ${list.length} games passed C64 playtest!`);

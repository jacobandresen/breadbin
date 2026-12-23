// playtest.mjs - automated C64 gameplay playtester for all 14 Blip games on breadbin.wasm.
// Inspired by blip's bot_bench / fun_report: verifies boot, start, live control response
// (active vs idle), motion activity, C64 colour richness, SID audio loudness, and 2P port 1.
//
//   node docs/play/studio/test/playtest.mjs [game ...]

import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadBlipPlaythroughs, loadSymbols, C64Probe } from './blip-playtests.mjs';
import { SCRIPTS, UP, DOWN, LEFT, RIGHT, FIRE } from './sticks.mjs';

const here = path.dirname(fileURLToPath(import.meta.url));
const root = path.resolve(here, '../../../..');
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

function runGame(prg, mode, scriptFn, frames = 160, id = '', syms = null, port = 2) {
  const m = w.bb_machine_new(...put(prg), ...put(font), 44100);
  // Boot into title
  for (let i = 0; i < (id === 'coast' || id === 'orbit' ? 100 : 50); i++) w.bb_machine_frame(m);
  const titlePx = new Uint32Array(w.memory.buffer, w.bb_machine_frame(m), 384 * 272).slice();

  // For two players, press DOWN once on the title before FIRE (Rally and Brawler have a menu)
  if (mode !== '1p') {
    w.bb_machine_joy(m, port, mode === 'calm' ? 0 : DOWN);
    for (let i = 0; i < 3; i++) w.bb_machine_frame(m);
    w.bb_machine_joy(m, port, 0);
    for (let i = 0; i < 4; i++) w.bb_machine_frame(m);
  }

  // Start game with FIRE
  w.bb_machine_joy(m, port, FIRE);
  for (let i = 0; i < 4; i++) w.bb_machine_frame(m);
  w.bb_machine_joy(m, port, 0);
  for (let i = 0; i < 30; i++) w.bb_machine_frame(m);
  // In Brawler 2P Versus, confirm both fighters on the select screen
  if (mode === '2p' && id === 'brawler') {
    w.bb_machine_joy(m, port, FIRE);
    w.bb_machine_joy(m, 1, FIRE);
    for (let i = 0; i < 4; i++) w.bb_machine_frame(m);
    w.bb_machine_joy(m, port, 0);
    w.bb_machine_joy(m, 1, 0);
    for (let i = 0; i < 115; i++) w.bb_machine_frame(m); // past 2.1s round bow
  }
  // In Raider, carrier take-off takes 4.4s holding fire before flight controls unlock
  if (mode === '2p' && id === 'raider') {
    w.bb_machine_joy(m, port, FIRE);
    for (let i = 0; i < 280; i++) w.bb_machine_frame(m);
    w.bb_machine_joy(m, port, 0);
  }
  // In some games player 2 joins with fire in port 1
  if (mode === '2p' && id !== 'brawler') {
    w.bb_machine_joy(m, 1, FIRE);
    for (let i = 0; i < 20; i++) w.bb_machine_frame(m);
    w.bb_machine_joy(m, 1, 0);
  }
  // The key M shares a wire with fire in port 1, and shows there while fire is held in port 2
  if (mode === 'nudge' || mode === 'calm') {
    w.bb_machine_joy(m, port, FIRE);
    for (let i = 0; i < 12; i++) {
      w.bb_machine_key(m, 4, 4, mode === 'nudge' && i > 3 && i < 8 ? 1 : 0);
      w.bb_machine_frame(m);
    }
    w.bb_machine_joy(m, port, 0);
  }
  const startPx = new Uint32Array(w.memory.buffer, w.bb_machine_frame(m), 384 * 272).slice();
  const lateAddr = syms?._bb_busy_late ?? null;
  const lineAddr = syms?._bb_busy_line ?? null;
  let prevLate = lateAddr != null ? w.bb_machine_peek(m, lateAddr) : 0;
  let lateCount = 0;
  let cpuSum = 0;
  let cpuSamples = 0;

  let prevPx = startPx;
  let activeFrames = 0;
  let audioPeak = 0;
  let audioFrames = 0;
  let colors = new Set();
  const moments = []; // the picture twice a second

  for (let f = 0; f < frames; f++) {
    const bits = scriptFn(f);
    if (mode === '2p') {
      w.bb_machine_joy(m, port, 0);
      w.bb_machine_joy(m, 1, bits);
    } else {
      w.bb_machine_joy(m, port, bits);
    }
    const ptr = w.bb_machine_frame(m);
    const curPx = new Uint32Array(w.memory.buffer, ptr, 384 * 272);
    if (lateAddr != null) {
      const curLate = w.bb_machine_peek(m, lateAddr);
      const lost = (curLate - prevLate) & 0xff;
      if (lost < 12) lateCount += lost; // more at once is a new screen being made
      prevLate = curLate;
    }
    if (lineAddr != null) {
      const lo = w.bb_machine_peek(m, lineAddr);
      const hi = w.bb_machine_peek(m, lineAddr + 1);
      const ln = lo | (hi << 8);
      // Frame starts at raster line 250 (of 312 PAL lines)
      const busyLines = ln >= 250 ? ln - 250 : ln + 62;
      cpuSum += (busyLines * 100) / 312;
      cpuSamples++;
    }
    // Audio RMS/peak from real reSID output
    const n = w.bb_out_len() >> 1;
    if (n > 0) {
      const pcm = new Int16Array(w.memory.buffer, w.bb_out_ptr(), n);
      let fPeak = 0;
      for (let i = 0; i < n; i += 8) {
        const a = Math.abs(pcm[i]);
        if (a > fPeak) fPeak = a;
      }
      if (fPeak > audioPeak) audioPeak = fPeak;
      if (fPeak > 120) audioFrames++;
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
  // The game's speed: its steps a second, 50 less the frames it lost (bb_busy_late)
  const ticks = Math.max(1, frames - lateCount);
  const fps = Math.round((ticks / frames) * 50);
  const cpuPct = cpuSamples ? Math.round(cpuSum / cpuSamples) : 0;
  return {
    ended, titleToPlay, activeFrames, totalChecks: frames / 4,
    colors: colors.size, audioPeak, audioPct: Math.round((audioFrames / frames) * 100),
    lateCount, fps, cpuPct, endPx, moments,
  };
}

// Exact-hitbox BFS + live C64 emulator traversal check for Warlock's mazes.
// Ensures no corridor is too narrow for the wizard's 10x10 hitbox (x+1..x+10, y+1..y+10)
// and that all runes, P2 spawn, and monster spawns are reachable in every chamber.
/** Boot a C64 game into live play and run a closed-loop bot with white-box C64Probe. */
function runClosedLoop(prg, syms, frames, stepFn, boot = 60) {
  const m = w.bb_machine_new(...put(prg), ...put(font), 44100);
  const probe = new C64Probe(w, m, syms);
  for (let i = 0; i < boot; i++) w.bb_machine_frame(m);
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
      // Invariant: no alien tiles (160..243) may ever corrupt row 0 HUD or wrap off-edge
      const hudAliens = p.countTiles(0, 0, (t) => t >= 160 && t <= 243);
      if (hudAliens > 0) return `alien leaked onto HUD row (${hudAliens})`;
      let alive = 0;
      let targetX = -1;
      let lowestY = -1;
      for (let cy = 2; cy <= 20; cy++) {
        for (let cx = 0; cx < 40; cx++) {
          const t = p.tile(cx, cy);
          if (t >= 160 && t <= 243) {
            alive++;
            if (cy > lowestY) { lowestY = cy; targetX = cx * 8; }
          }
        }
      }
      if (f === 0) startAliens = alive;
      if (alive < minAliens) minAliens = alive;
      const sc = p.hudNumber(3, 0, 5);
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
      const sc = p.hudNumber(3, 0, 5);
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

  warlock(prg, syms) {
    let moved = 0, bolts = 0, x0 = -1;
    const err = runClosedLoop(prg, syms, 300, (f, p) => {
      const s0 = p.sprite(0);
      if (s0.en) {
        if (x0 < 0) x0 = s0.x;
        else if (Math.abs(s0.x - x0) > 24) moved++;
      }
      if (p.sprite(1).en) bolts++;
      return (f % 120 < 60 ? RIGHT : LEFT) | (f % 20 < 2 ? FIRE : 0);
    });
    if (err) return { err };
    if (moved < 5 || bolts < 10) return { err: `moved=${moved} bolts=${bolts}` };
    return { info: 'walk+bolts=ok' };
  },

  bubbler(prg, syms) {
    let moved = 0, bubbles = 0, x0 = -1;
    const err = runClosedLoop(prg, syms, 260, (f, p) => {
      const s0 = p.sprite(0);
      if (s0.en) {
        if (x0 < 0) x0 = s0.x;
        else if (Math.abs(s0.x - x0) > 12) moved++;
      }
      for (let s = 1; s < 8; s++) if (p.sprite(s).en) bubbles++;
      return (f % 60 < 30 ? RIGHT : LEFT) | (f % 35 === 0 ? UP : 0) | (f % 16 < 2 ? FIRE : 0);
    });
    if (err) return { err };
    if (moved < 5 || bubbles < 10) return { err: `moved=${moved} activeSpr=${bubbles}` };
    return { info: `nav+bub=ok` };
  },

  kubo(prg, syms) {
    let hops = 0, px = -1, py = -1;
    const err = runClosedLoop(prg, syms, 260, (f, p) => {
      const s0 = p.sprite(0);
      if (s0.en) {
        if (px >= 0 && (Math.abs(s0.x - px) > 6 || Math.abs(s0.y - py) > 6)) hops++;
        px = s0.x; py = s0.y;
      }
      return [RIGHT | DOWN, LEFT | DOWN, RIGHT | UP, LEFT | UP][Math.floor(f / 28) & 3];
    });
    if (err) return { err };
    if (hops < 2) return { err: `only ${hops} cube hops` };
    return { info: `hops=${hops}` };
  },

  raider(prg, syms) {
    let shots = 0, moved = 0, x0 = -1;
    const err = runClosedLoop(prg, syms, 420, (f, p) => {
      if (f < 240) return FIRE;
      const s0 = p.sprite(0);
      if (s0.en) {
        if (x0 < 0) x0 = s0.x;
        else if (Math.abs(s0.x - x0) > 10) moved++;
      }
      if (p.sprite(2).en) shots++;
      return (f % 40 < 20 ? RIGHT : LEFT) | (f % 6 < 2 ? FIRE : 0);
    });
    if (err) return { err };
    if (moved < 5 || shots < 5) return { err: `post-takeoff moved=${moved} shots=${shots}` };
    return { info: `air+guns=ok` };
  },

  orbit(prg, syms) {
    let xs = new Set();
    const err = runClosedLoop(prg, syms, 200, (f, p) => {
      const s0 = p.sprite(0);
      if (s0.en) xs.add(s0.x >> 3);
      return RIGHT | (f % 8 < 2 ? FIRE : 0);
    });
    if (err) return { err };
    if (xs.size < 4) return { err: `ship did not orbit (${xs.size} sectors)` };
    return { info: `sectors=${xs.size}` };
  },

  brawler(prg, syms) {
    let x0 = -1, moved = 0;
    const err = runClosedLoop(prg, syms, 260, (f, p) => {
      if (f < 85) return 0; // wait past 2.1s round-start bow
      const s = p.sprite(5);
      if (s.en) {
        if (x0 < 0) x0 = s.x;
        else if (Math.abs(s.x - x0) > 6) moved++;
      }
      return f < 130 ? RIGHT : ((f % 24 < 16 ? RIGHT : LEFT) | (f % 10 < 2 ? FIRE : 0));
    });
    if (err) return { err };
    if (moved < 5) return { err: `fighter did not advance (${moved})` };
    return { info: `bout=ok` };
  },

  serpent(prg, syms) {
    let diffs = 0, prev = -1;
    const err = runClosedLoop(prg, syms, 180, (f, p) => {
      const cnt = p.countTiles(1, 23, (t) => t >= 64 && t <= 79);
      if (prev >= 0 && cnt !== prev) diffs++;
      prev = cnt;
      return [RIGHT, DOWN, LEFT, UP][Math.floor(f / 32) & 3];
    });
    if (err) return { err };
    if (diffs < 1) return { err: 'snake tiles static' };
    return { info: `slither=ok` };
  },

  adder(prg, syms) {
    let xs = new Set();
    const err = runClosedLoop(prg, syms, 160, (f, p) => {
      const s0 = p.sprite(0);
      if (s0.en) xs.add(s0.x >> 3);
      return (f % 40 < 20) ? RIGHT : LEFT;
    });
    if (err) return { err };
    if (xs.size < 3) return { err: `viper static (${xs.size} cells)` };
    return { info: `pit=ok` };
  },

  meteors(prg, syms) {
    let xs = new Set();
    const err = runClosedLoop(prg, syms, 180, (f, p) => {
      const s0 = p.sprite(0);
      if (s0.en) xs.add(`${s0.x >> 3},${s0.y >> 3}`);
      return UP | (f % 30 < 10 ? RIGHT : 0) | (f % 12 < 2 ? FIRE : 0);
    });
    if (err) return { err };
    if (xs.size < 3) return { err: `ship static (${xs.size} cells)` };
    return { info: `thrust=ok` };
  },

  rounds(prg, syms) {
    let papers = 0;
    const err = runClosedLoop(prg, syms, 220, (f, p) => {
      for (let s = 1; s < 8; s++) if (p.sprite(s).en) papers++;
      return UP | (f % 30 < 15 ? RIGHT : LEFT) | (f % 18 === 0 ? FIRE : 0);
    });
    if (err) return { err };
    if (papers < 5) return { err: `no active traffic/papers (${papers})` };
    return { info: `route=ok` };
  },

  coast(prg, syms) {
    let score = 0;
    const err = runClosedLoop(prg, syms, 320, (f, p) => {
      score = Math.max(score, p.hudNumber(3, 0, 3));
      return UP | (f === 240 ? FIRE : 0);
    }, 100);
    if (err) return { err };
    if (score < 100) return { err: `car did not accelerate (score ${score})` };
    return { info: `score=${score}` };
  },
};

const filter = process.argv.slice(2);
const list = filter.length ? GAMES.filter((g) => filter.includes(g)) : GAMES;
let failed = 0;

console.log('GAME       STATUS  FPS  CPU%  LATE  TITLE->PLAY  CTRL_DIFF  MOTION  COLS  SID_ACT  2P_PORT1  BLIP_PT  BOT_GOAL');
console.log('---------  ------  ---  ----  ----  -----------  ---------  ------  ----  -------  --------  -------  --------');

for (const id of list) {
  const prg = fs.readFileSync(path.join(here, '../examples', id, 'game.prg'));
  const syms = loadSymbols(path.join(here, '../examples', id, 'game.map'));
  const blipPts = loadBlipPlaythroughs(id);
  const activeFramesN = id === 'coast' ? 280 : 160;
  const active = runGame(prg, '1p', SCRIPTS[id], activeFramesN, id, syms);
  const idle = runGame(prg, '1p', () => 0, activeFramesN, id, syms);
  let ctrlDiff = 0;
  for (let i = 0; i < active.endPx.length; i++) if (active.endPx[i] !== idle.endPx[i]) ctrlDiff++;

  let p2Str = '-';
  let p2Ok = true;
  let phantom = 0;
  let uninvited = 0;
  // (a player stays; one moment alone is a picture caught half drawn)
  const apart = (a, b) => a.moments.map((px, k) => px.reduce((n, v, i) => n + (v !== b.moments[k][i]), 0)).sort((x, y) => y - x)[1];
  if (TWO_P.has(id)) {
    // A lone player may have the joystick in either port: the same moves give the same game, and no player 2 in it
    // (but for a few pixels caught while they are drawn)
    const other = runGame(prg, '1p', SCRIPTS[id], activeFramesN, id, syms, 1);
    phantom = apart(active, other);
    // Nor does one come in by a push of the stick at the title, or by a key
    if (id !== 'rally' && id !== 'brawler')
      uninvited = apart(...['nudge', 'calm'].map((mode) => runGame(prg, mode, SCRIPTS[id], id === 'orbit' ? 400 : activeFramesN, id, syms)));
    const p2Frames = id === "brawler" || id === "warlock" ? 160 : id === "adder" ? 500 : 100;
    const p2Act = runGame(prg, '2p', SCRIPTS[id], p2Frames, id, syms);
    const p2Idle = runGame(prg, '2p', () => 0, p2Frames, id, syms);
    let p2Diff = 0;
    p2Act.moments.forEach((px, k) => px.forEach((v, i) => { if (v !== p2Idle.moments[k][i]) p2Diff++; }));
    p2Ok = !p2Act.ended && p2Diff > 0;
    p2Str = `${p2Diff}px`;
  }

  const botRes = BLIP_VERIFIERS[id] ? BLIP_VERIFIERS[id](prg, syms) : { info: '-' };
  const extraErr = botRes.err || (phantom > 100 ? `another game with the joystick in port 1 (${phantom}px)` : null) || (uninvited > 100 ? `another game after a push at the title or a key (${uninvited}px)` : null) || (active.fps < 38 ? `slow 6502 (${active.fps}fps, ${active.lateCount} late)` : null);
  const ok = !active.ended && active.titleToPlay > 200 && ctrlDiff > 0 && active.activeFrames > 5 && active.colors >= 3 && active.audioPeak > 100 && p2Ok && !extraErr;
  if (!ok) failed++;
  const motion = `${Math.round((active.activeFrames / active.totalChecks) * 100)}%`;
  const ptStr = blipPts.length ? `${blipPts.length} specs` : '-';
  const sidAct = `${active.audioPct}%`;
  const cpuStr = `${active.cpuPct}%`;
  console.log(
    `${id.padEnd(10)} ${ok ? 'PASS  ' : 'FAIL  '}  ${String(active.fps).padStart(3)}  ${cpuStr.padStart(4)}  ${String(active.lateCount).padStart(4)}  ${String(active.titleToPlay).padStart(11)}  ${String(ctrlDiff).padStart(9)}  ${motion.padStart(6)}  ${String(active.colors).padStart(4)}  ${sidAct.padStart(7)}  ${p2Str.padStart(8)}  ${ptStr.padStart(7)}  ${extraErr ? `FAIL: ${extraErr}` : botRes.info}`,
  );
}

if (failed) {
  console.error(`\n${failed} game(s) failed playtest.`);
  process.exit(1);
}
console.log(`\nAll ${list.length} games passed C64 playtest!`);

// Meteors assets - Asteroids tribute with 16 rotated ship sprites, saucer,
// crystal, shots, and classic heartbeat SID SFX.
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  hires, paint, putText, addLogoTiles, putBigWord, note, sfx, drumSteps,
} from '../_lib.mjs';

function rotatedShip(i) {
  const ang = (i * Math.PI * 2) / 16;
  const ca = Math.cos(ang);
  const sa = Math.sin(ang);
  // Vector ship vertices around (12, 10.5): nose, left wing, rear notch, right wing
  const pts = [[8, 0], [-6, -5], [-3, 0], [-6, 5]].map(([x, y]) => [
    12 + x * ca - y * sa,
    10.5 + x * sa + y * ca,
  ]);
  const distSeg = (px, py, a, b) => {
    const vx = b[0] - a[0];
    const vy = b[1] - a[1];
    const l2 = vx * vx + vy * vy || 1;
    let t = ((px - a[0]) * vx + (py - a[1]) * vy) / l2;
    t = Math.max(0, Math.min(1, t));
    return Math.hypot(px - (a[0] + t * vx), py - (a[1] + t * vy));
  };
  return hires(`ship ${i}`, 1, paint((x, y) => {
    for (let k = 0; k < 4; k++) {
      if (distSeg(x, y, pts[k], pts[(k + 1) & 3]) < 0.85) return '1';
    }
    return '.';
  }, false));
}

export function meteorsAssets() {
  const tiles = newTileset();
  tiles.colors = { border: 0, bg: 0, mc1: 11, mc2: 15 };
  tiles.flags = ['solid', 'flag1', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  tiles.tiles[64] = {
    name: 'rule', multi: false, color: 14, flags: 0,
    rows: ['........', '11111111', '........', '........', '........', '........', '........', '........'],
  };
  addLogoTiles(tiles, 80, 1);

  const map = { legend: { ' ': 32 }, rooms: [] };
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'METEORS', 3, 80);
  putText(map, title, 8, 9, 'SPIN  THRUST  SPLIT THE ROCKS');
  putText(map, title, 5, 12, 'LEFT/RIGHT: TURN    UP: THRUST');
  putText(map, title, 5, 14, 'FIRE: SHOOT   DOWN: HYPERSPACE');
  putText(map, title, 6, 16, 'CATCH CRYSTALS FOR 500 POINTS');
  for (let x = 0; x < COLS; x++) {
    setCell(map, title, x, 1, 64);
    setCell(map, title, x, 24, 64);
  }
  map.rooms.push(title);

  const ships = [...Array(16)].map((_, i) => rotatedShip(i));
  const shot = hires('shot', 7, paint((x, y) => (x >= 1 && x <= 3 && y >= 1 && y <= 3 ? '1' : '.'), false));
  const eshot = hires('eshot', 10, paint((x, y) => (Math.hypot(x - 2.5, y - 2.5) <= 2.2 ? '1' : '.'), false));
  const saucer = hires('saucer', 10, paint((x, y) => {
    const dome = Math.hypot((x - 10) / 4, (y - 5) / 2.5);
    if (dome >= 0.7 && dome <= 1.15 && y < 6.5) return '1';
    const body = Math.hypot((x - 10) / 8.5, (y - 8) / 2.4);
    if (body >= 0.75 && body <= 1.1) return '1';
    if (y > 7.5 && y < 8.5 && x >= 2 && x <= 18) return '1';
    return '.';
  }, false));
  const crystal = hires('crystal', 3, paint((x, y) => {
    const d = Math.abs(x - 5) + Math.abs(y - 5);
    return d <= 4.2 && d >= 2.2 ? '1' : '.';
  }, false));

  return {
    sprites: {
      mc1: 0,
      mc2: 1,
      sprites: [...ships, shot, eshot, saucer, crystal],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'thump', wave: 'tri', a: 0, d: 6, s: 0, r: 2, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -12, drum: false },
        { name: 'laser', wave: 'pulse', a: 0, d: 5, s: 0, r: 2, pw: 4, pwm: 0, vib: 0, arp: [0, 0], slide: -32, drum: false },
        { name: 'boom', wave: 'noise', a: 0, d: 10, s: 0, r: 6, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'chime', wave: 'tri', a: 0, d: 6, s: 5, r: 5, pw: 8, pwm: 0, vib: 2, arp: [4, 7], slide: 0, drum: false },
        { name: 'warp', wave: 'saw', a: 0, d: 7, s: 0, r: 4, pw: 8, pwm: 0, vib: 6, arp: [0, 0], slide: 28, drum: false },
        { name: 'kick', wave: 'tri', a: 0, d: 6, s: 0, r: 0, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -40, drum: true },
      ],
      patterns: [
        sfx('beat a', 1, ['F-2 0 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('beat b', 1, ['E-2 0 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('fire', 1, ['C-6 1 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('boom', 2, ['C-4 2 ...', EMPTY, EMPTY, EMPTY, '=== . ...', EMPTY]),
        sfx('crystal', 2, ['E-5 3 ...', 'G-5 3 ...', 'B-5 3 ...', 'E-6 3 ...', '=== . ...', EMPTY]),
        sfx('warp', 2, ['C-4 4 ...', EMPTY, EMPTY, '=== . ...', EMPTY]),
        /* Exact Rust Meteors drift_song() in E Lydian (bars 1-4 & 9-12) */
        { name: 'space arp', speed: 7, steps: [
          64, 0, 0, 71, 70, 0, 68, 0, 66, 0, 0, 0, -1, 0, 64, 66,
          68, 0, 0, 70, 71, 0, 75, 0, 73, 0, 0, 0, -1, 0, 0, 0,
        ].map((n) => (n > 0 ? note(n, 3) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'space pad', speed: 7, steps: [28, 28, 35, 28, 30, 30, 37, 30, 32, 32, 35, 35, 37, 37, 44, 37].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'space drums', speed: 7, steps: drumSteps(5, 2, 'drive') },
        { name: 'space arp b', speed: 7, steps: [
          76, 0, 0, 75, 71, 0, 0, 0, 73, 0, 71, 0, 70, 0, -1, 0,
          68, 0, 0, 70, 71, 0, 73, 0, 75, 0, 0, 0, -1, 0, 0, 0,
        ].map((n) => (n > 0 ? note(n, 3) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'space pad b', speed: 7, steps: [28, 28, 35, 35, 37, 37, 30, 30, 32, 32, 37, 37, 35, 35, 42, 35].flatMap((n) => [note(n, 0), EMPTY]) },
        /* Wave 2: A-minor cosmic arpeggio drift */
        { name: 'drift arp', speed: 6, steps: [
          69, 0, 72, 0, 76, 0, 72, 69, 67, 0, 71, 0, 74, 0, 71, 67,
          65, 0, 69, 0, 72, 0, 69, 65, 64, 0, 68, 0, 71, 0, -1, 0,
        ].map((n) => (n > 0 ? note(n, 3) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'drift pad', speed: 6, steps: [33, 33, 40, 33, 31, 31, 38, 31, 29, 29, 36, 29, 28, 28, 35, 28].flatMap((n) => [note(n, 0), EMPTY]) },
        /* Wave 3: E-minor dark-space pulse */
        { name: 'pulse arp', speed: 5, steps: [
          64, 67, 71, 0, 76, 71, 67, 0, 62, 66, 69, 0, 74, 69, 66, 0,
          60, 64, 67, 0, 72, 67, 64, 0, 59, 63, 66, 0, 71, 66, -1, 0,
        ].map((n) => (n > 0 ? note(n, 3) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'pulse pad', speed: 5, steps: [28, 40, 28, 40, 26, 38, 26, 38, 24, 36, 24, 36, 23, 35, 23, 35].flatMap((n) => [note(n, 0), EMPTY]) },
      ],
      songs: [
        { name: 'space', loop: 0, rows: [[6, 7, 8], [6, 7, 8], [9, 10, 8], [6, 7, 8]] },
        { name: 'drift', loop: 0, rows: [[11, 12, 8], [11, 12, 8], [9, 10, 8], [11, 12, 8]] },
        { name: 'pulse', loop: 0, rows: [[13, 14, 8], [13, 14, 8], [11, 12, 8], [13, 14, 8]] },
      ],
    },
  };
}

// Bubbler assets - one-screen bubble-trapping platformer.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import {
  newTileset, blankRoom, setCell, COLS, EMPTY, glyph,
  mc, hires, paint, note, sfx,
} from '../_lib.mjs';

const here = path.dirname(fileURLToPath(import.meta.url));

export const BUB_TOP = [
  '....2222....',
  '..22111122..',
  '.2111113332.',
  '.2111113232.',
  '21211113332.',
  '21111111112.',
  '.2111111112.',
];
export const BUB_BODY = [
  '.2111122222.',
  '.21111111122',
  '.2211111112.',
  '2112111112..',
  '.2.21111112.',
  '...2111112..',
];
export const bub = (top, body, legs) => [...top, ...body, ...legs];
export const LEGS_STAND = ['...2111112..', '..221..221..', '..222..222..'];
export const LEGS_WALK = ['..21111112..', '.221...2212.', '.222....222.'];
const LEGS_JUMP = ['.2211111122.', '.22.2222.22.', '............'];
const BUB_BLOW_BODY = ['.2111111222.', '.21111123332', '.2111111222.', '2112111112..', '.2.21111112.', '...2111112..'];
const BUB_HURT_TOP = ['....2222....', '..22111122..', '.2111113.3..', '.21111113...', '2121113.3...', '21111111112.', '.2111111112.'];

const ROBOT_HEAD = ['.....2......', '.....3......', '...222222...', '..21111112..', '..21133312..', '..21322312..', '..21111112..', '..22222222..',
  '.2111111112.', '21211111121.', '21211111121.', '.2111111112.', '..22222222..'];
const BUNNY = ['...22..22...', '...21..21...', '...21..21...', '...21..21...', '...21..21...', '..22111122..', '.2111111112.', '.2132111321.',
  '.2111111112.', '.2111221112.', '..21111112..', '..22111122..', '.2111111112.', '211113311112', '211133331112', '.2111331112.', '.2111111112.',
  '..21111112..', '.2211..1122.', '.222....222.'];
const GHOST = ['....2222....', '..22111122..', '.2111111112.', '.2133113312.', '.2132113212.', '211111111112', '211111111112', '211122221112',
  '211111111112', '211111111112', '211111111112', '211111111112', '211111111112', '21221221122.', '2..2..2..2..', '............', '............', '............'];

export const BLOCK = ['3333', '3113', '3333', '3333', '3333', '3333', '2222', '....'];
export const BRICK = ['3332', '1112', '1112', '2222', '3233', '1211', '1211', '2222'];

const ring = (cx, cy, r0, r1) => (x, y) => {
  const d = Math.hypot(x - cx, y - cy);
  return d >= r0 && d <= r1;
};

function bubblerSprites() {
  const bubble = paint((x, y) => {
    const d = Math.hypot(x - 12, y - 10.5);
    if (d > 8.3 && d < 9.8) return '1';
    if (Math.hypot(x - 8, y - 6.5) < 1.6) return '1';
    if (Math.hypot(x - 10.5, y - 5.2) < 0.8) return '1';
    return '.';
  }, false);
  const pop = paint((x, y) => (ring(12, 10.5, 8.6, 10.2)(x, y) && Math.floor(Math.atan2(y - 10.5, x - 12) * 3) % 2 === 0 ? '1' : '.'), false);
  const trapped = (squash) => paint((x, y) => {
    const d = Math.hypot((x - 12) * squash, (y - 10.5) / squash);
    if (d > 8.4 && d < 10.2) return '1';
    if (Math.hypot(x - 8, y - 6) < 1.8) return '3';
    const e = Math.hypot((x - 12) * 1.1, y - 11.5);
    if (e < 5.2) return Math.hypot(x - 10, y - 10) < 1.3 || Math.hypot(x - 14, y - 10) < 1.3 ? '2' : '3';
    return '.';
  }, true);
  const cherry = paint((x, y) => {
    const a = Math.hypot(x - 8, y - 15);
    const b = Math.hypot(x - 16, y - 14);
    if (Math.hypot(x - 6.5, y - 13.5) < 1.2 || Math.hypot(x - 14.5, y - 12.5) < 1.2) return '3';
    if (a < 4.2 || b < 4.2) return '1';
    if (a < 5.3 || b < 5.3) return '2';
    const t1 = (y - 4) / 7;
    if (y > 4 && y < 11.5 && Math.abs(x - (14 - 5.5 * t1)) < 1.1) return '2';
    const t2 = (y - 4) / 6;
    if (y > 4 && y < 10.5 && Math.abs(x - (14 + 2 * t2)) < 1.1) return '2';
    if (y > 2.5 && y < 5 && x > 13 && x < 19) return y < 3.8 ? '2' : '1';
    return '.';
  }, true);
  return {
    mc1: 0,
    mc2: 1,
    sprites: [
      mc('bub stand', 13, bub(BUB_TOP, BUB_BODY, LEGS_STAND), true),
      mc('bub walk', 13, bub(BUB_TOP, BUB_BODY, LEGS_WALK), true),
      mc('bub jump', 13, bub(BUB_TOP, BUB_BODY, LEGS_JUMP), true),
      mc('bub blow', 13, bub(BUB_TOP, BUB_BLOW_BODY, LEGS_STAND), true),
      mc('bub hurt', 10, bub(BUB_HURT_TOP, BUB_BODY, LEGS_JUMP), true),
      hires('bubble', 3, bubble),
      hires('bubble pop', 3, pop),
      mc('robot', 15, [...ROBOT_HEAD, '...21..12...', '...21..12...', '..221..122..', '..222..222..'], true),
      mc('robot step', 15, [...ROBOT_HEAD, '...21...12..', '..21....21..', '.221....122.', '.222....222.'], true),
      mc('bunny', 10, BUNNY, true),
      mc('ghost', 14, GHOST, true),
      mc('trapped', 3, trapped(1)),
      mc('trapped wobble', 3, trapped(1.08)),
      mc('cherry', 2, cherry),
    ],
  };
}

const MARK = (letter) => glyph(letter.charCodeAt(0) - 64).map((r) => r);

function bubblerTiles() {
  const set = newTileset();
  set.colors = { border: 0, bg: 6, mc1: 4, mc2: 10 };
  set.flags = ['solid', 'wall', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];
  const SOLID = 1;
  const WALL = 2;
  const looks = [['a', 2, 1], ['b', 3, 1], ['c', 5, 7], ['d', 7, 1]];
  let i = 64;
  for (const [k, wallCol, platCol] of looks) {
    set.tiles[i++] = { name: `wall ${k}`, multi: true, color: wallCol, flags: SOLID | WALL, rows: BRICK };
    set.tiles[i++] = { name: `block ${k}`, multi: true, color: platCol, flags: SOLID, rows: BLOCK };
  }
  set.tiles[72] = { name: 'spawn player', multi: false, color: 13, flags: 0, rows: MARK('P') };
  set.tiles[73] = { name: 'spawn robot', multi: false, color: 15, flags: 0, rows: MARK('R') };
  set.tiles[74] = { name: 'spawn bunny', multi: false, color: 10, flags: 0, rows: MARK('B') };
  set.tiles[75] = { name: 'spawn ghost', multi: false, color: 14, flags: 0, rows: MARK('G') };
  set.tiles[76] = {
    name: 'coin', multi: false, color: 7, flags: 0,
    rows: ['........', '..1111..', '.11..11.', '.11.111.', '.111.11.', '.11..11.', '..1111..', '........'],
  };
  set.tiles[77] = {
    name: 'heart', multi: false, color: 2, flags: 0,
    rows: ['........', '.11..11.', '11111111', '11111111', '11111111', '.111111.', '..1111..', '...11...'],
  };
  set.tiles[78] = {
    name: 'bokeh', multi: true, color: 6, flags: 0,
    rows: ['2222', '2222', '2222', '2222', '2222', '2222', '2222', '2222'],
  };
  for (let q = 1; q < 16; q++) {
    const r = [...Array(8)].map((_, y) => [...Array(8)].map((_, x) => (q & (1 << ((y >= 4 ? 2 : 0) + (x >= 4 ? 1 : 0))) ? '1' : '.')).join(''));
    set.tiles[80 + q] = { name: q === 15 ? 'logo' : '', multi: false, color: 7, flags: 0, rows: r };
  }
  return set;
}

const LEVELS = (() => {
  const src = fs.readFileSync(path.join(here, 'levels.txt'), 'utf8');
  return src.trim().split(/\n\s*\n/).map((block) => block.trim().split('\n').map((l) => l.trim()));
})();

function bubblerMap(tiles) {
  const map = { legend: { ' ': 32 }, rooms: [] };
  const named = (n) => tiles.tiles.findIndex((t) => t?.name === n);
  const title = blankRoom(map, 'title');
  const text = (x, y, s) => [...s].forEach((ch, i) => setCell(map, title, x + i, y, ch.charCodeAt(0) >= 64 ? ch.charCodeAt(0) - 64 : ch.charCodeAt(0)));
  const word = 'BUBBLER';
  const x0 = Math.floor((COLS - (word.length * 3 + word.length - 1)) / 2);
  [...word].forEach((ch, k) => {
    const g = glyph(ch.charCodeAt(0) - 64);
    for (let ty = 0; ty < 4; ty++) {
      for (let tx = 0; tx < 3; tx++) {
        let q = 0;
        for (let dy = 0; dy < 2; dy++) for (let dx = 0; dx < 2; dx++) if (g[ty * 2 + dy]?.[1 + tx * 2 + dx] === '1') q |= 1 << (dy * 2 + dx);
        if (q) setCell(map, title, x0 + k * 4 + tx, 3 + ty, 80 + q);
      }
    }
  });
  text(9, 9, 'A ONE-SCREEN PLATFORMER');
  text(5, 12, 'UP JUMPS, FIRE BLOWS A BUBBLE.');
  text(5, 13, 'CATCH THE MONSTERS, THEN TOUCH');
  text(5, 14, 'THEM TO POP THEM INTO CHERRIES.');
  for (let x = 0; x < COLS; x++) setCell(map, title, x, 24, named('block a'));
  for (let x = 0; x < COLS; x++) setCell(map, title, x, 0, named('wall a'));
  map.rooms.push(title);

  const look = ['a', 'b', 'c', 'd'];
  LEVELS.forEach((level, n) => {
    const room = blankRoom(map, `round ${n + 1}`);
    const wall = named(`wall ${look[n % 4]}`);
    const block = named(`block ${look[n % 4]}`);
    level.forEach((line, r) => {
      [...line].forEach((ch, c) => {
        const from = Math.floor((c * COLS) / 26);
        const to = Math.floor(((c + 1) * COLS) / 26);
        for (let x = from; x < to; x++) {
          const y = r + 1;
          if (ch === '#') setCell(map, room, x, y, c === 0 || c === 25 ? wall : block);
          else if (x === from && ch === 'A') setCell(map, room, x, y, named('spawn player'));
          else if (x === from && ch === 'w') setCell(map, room, x, y, named('spawn robot'));
          else if (x === from && ch === 'h') setCell(map, room, x, y, named('spawn bunny'));
          else if (x === from && ch === 'g') setCell(map, room, x, y, named('spawn ghost'));
        }
      });
    });
    map.rooms.push(room);
  });
  return map;
}

const H = -2;
const RR = -1;
const LEAD = [
  [76, H, 79, H, 84, H, 79, 76], [81, H, 76, H, 72, H, 76, 81], [77, H, 81, 84, H, 81, 77, H], [79, H, H, 83, 86, H, 83, H],
  [76, 79, 84, H, 88, H, 86, 84], [81, H, 84, H, 88, H, 86, 84], [81, H, 77, H, 79, H, 83, 86], [84, H, H, H, RR, 79, 81, 83],
  [84, H, 81, H, 77, H, 81, 84], [86, H, 83, H, 79, H, 83, 86], [88, H, 83, H, 79, 83, 88, H], [84, H, 81, H, 76, H, 81, H],
  [77, 81, 84, 89, H, 88, 86, 84], [86, H, 83, 79, H, 81, 83, 86], [88, H, 86, H, 84, H, 79, H], [84, H, H, H, RR, H, RR, H],
];
const ROOTS = [[48, 48], [45, 45], [41, 41], [43, 43], [48, 48], [45, 45], [41, 43], [48, 48],
  [48, 48], [41, 41], [43, 43], [40, 40], [45, 45], [41, 41], [43, 43], [48, 43]];

function bubblerMusic() {
  const lead = [];
  const bass = [];
  for (let p = 0; p < 4; p++) {
    const ls = [];
    const bs = [];
    for (let b = p * 4; b < p * 4 + 4; b++) {
      for (const n of LEAD[b]) ls.push(n === H ? EMPTY : n === RR ? '=== . ...' : note(n - 24, 0));
      for (const root of ROOTS[b]) for (const off of [0, 12, 7, 12]) bs.push(note(root - 12 + off, 1));
    }
    lead.push({ name: `theme lead ${p + 1}`, speed: 10, steps: ls });
    bass.push({ name: `theme bass ${p + 1}`, speed: 10, steps: bs });
  }
  const drums = [];
  for (let b = 0; b < 4; b++) {
    for (let s = 0; s < 8; s++) {
      if (b === 3 && s >= 6) drums.push(note(60, 3));
      else if (s % 4 === 0) drums.push(note(36, 2));
      else if (s % 4 === 2) drums.push(note(60, 3));
      else drums.push(note(84, 4));
    }
  }
  const patterns = [
    ...lead, ...bass, { name: 'theme drums', speed: 10, steps: drums },
    sfx('jump', 1, ['C-4 5 U28', ...Array(9).fill(EMPTY), '=== . ...', ...Array(4).fill(EMPTY)]),
    sfx('blow', 1, ['G-6 6 D20', EMPTY, EMPTY, EMPTY, EMPTY, '=== . ...', EMPTY, EMPTY]),
    sfx('catch', 2, ['C-5 7 ...', 'E-5 7 ...', 'G-5 7 ...', 'C-6 7 ...', '=== . ...', EMPTY]),
    sfx('pop', 1, ['C-6 6 ...', EMPTY, 'G-5 6 ...', EMPTY, '=== . ...', EMPTY, EMPTY, EMPTY]),
    sfx('yum', 3, ['G-5 8 ...', 'C-6 8 ...', 'E-6 8 ...', 'G-6 8 ...', 'C-7 8 ...', EMPTY, '=== . ...', EMPTY]),
    sfx('ouch', 2, ['C-5 5 D20', ...Array(14).fill(EMPTY), '=== . ...', EMPTY, EMPTY]),
    sfx('clear', 5, ['C-5 8 ...', 'E-5 8 ...', 'G-5 8 ...', 'C-6 8 ...', EMPTY, 'G-5 8 ...', 'C-6 8 ...', EMPTY, EMPTY, '=== . ...', EMPTY, EMPTY]),
    { name: 'hurry lead', speed: 7, steps: lead[0].steps.slice(0, 8) },
    { name: 'hurry bass', speed: 7, steps: bass[0].steps.slice(0, 8) },
    { name: 'hurry drums', speed: 7, steps: drums.slice(0, 8) },
  ];
  return {
    instruments: [
      { name: 'lead', wave: 'pulse', a: 0, d: 9, s: 7, r: 5, pw: 6, pwm: 2, vib: 3, arp: [0, 0], slide: 0, drum: false },
      { name: 'bass', wave: 'pulse', a: 0, d: 7, s: 2, r: 3, pw: 3, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
      { name: 'kick', wave: 'tri', a: 0, d: 7, s: 0, r: 0, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -40, drum: true },
      { name: 'snare', wave: 'noise', a: 0, d: 7, s: 0, r: 6, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
      { name: 'hat', wave: 'noise', a: 0, d: 2, s: 0, r: 2, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
      { name: 'zap', wave: 'tri', a: 0, d: 8, s: 0, r: 5, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
      { name: 'puff', wave: 'noise', a: 0, d: 5, s: 0, r: 4, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
      { name: 'bling', wave: 'pulse', a: 0, d: 6, s: 4, r: 6, pw: 4, pwm: 3, vib: 0, arp: [0, 0], slide: 0, drum: false },
      { name: 'chime', wave: 'tri', a: 0, d: 5, s: 6, r: 6, pw: 8, pwm: 0, vib: 2, arp: [4, 7], slide: 0, drum: false },
    ],
    patterns,
    songs: [
      { name: 'theme', loop: 0, rows: [0, 1, 2, 3].map((i) => [i, 4 + i, 8]) },
      { name: 'hurry', loop: 0, rows: [[16, 17, 18]] },
    ],
  };
}

export function bubblerAssets() {
  const tiles = bubblerTiles();
  return {
    sprites: bubblerSprites(),
    tiles,
    map: bubblerMap(tiles),
    music: bubblerMusic(),
  };
}

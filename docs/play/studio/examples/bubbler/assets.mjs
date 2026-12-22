// Bubbler assets - one-screen bubble-trapping platformer.
import {
  newTileset, blankRoom, setCell, putText, addLogoTiles, putBigWord, EMPTY,
  mc, hires, paint, note, sfx, COIN, HEART,
} from '../_lib.mjs';

// The hero: a round green toy, its cream snout forward, in a strawberry hat. '2', every sprite's dark, is the red.
const HEAD = [
  '.....11.....',
  '...111111...',
  '..11222211..',
  '..22322232..',
  '..22222222..',
  '.2232223222.',
  '.2222222222.',
];
const BARE = [
  '............',
  '............',
  '.....11.....',
  '....1111....',
  '...111111...',
  '..11111111..',
  '.1111111111.',
];
const FACE = [
  '.1111111111.',
  '.1111132132.',
  '111111321321',
  '111111321321',
  '111111133333',
  '111111333333',
  '111111333323',
  '111111333333',
  '.1111113333.',
  '.1111111111.',
];
const BLOW = FACE.map((r, y) => (y > 3 && y < 7 ? `${r.slice(0, 9)}${['323', '222', '323'][y - 4]}` : r));
const HURT = FACE.map((r, y) => ['.1112122121.', '111111211211', '111112122121'][y - 1] ?? r);
const LEGS_STAND = ['..11111111..', '..111..111..', '.1111..1111.'];
const LEGS_WALK = ['..11111111..', '.111....111.', '1111....111.'];
const LEGS_JUMP = ['.1111111111.', '.111....111.', '............'];
// The walker: a pale round owl with ears, wings and a cream belly.
const OWL = [
  '.1........1.',
  '.11......11.',
  '.1111..1111.',
  '..11111111..',
  '.1111111111.',
  '.1133113311.',
  '.1323113231.',
  '113231132311',
  '111331133111',
  '111111111111',
  '111111111111',
  '1.11133111.1',
  '..11333311..',
  '..11333311..',
  '..11333311..',
  '..11133111..',
  '...111111...',
];

const BUNNY = ['...22..22...', '...21..21...', '...21..21...', '...21..21...', '...21..21...', '..22111122..', '.2111111112.', '.2132111321.',
  '.2111111112.', '.2111221112.', '..21111112..', '..22111122..', '.2111111112.', '211113311112', '211133331112', '.2111331112.', '.2111111112.',
  '..21111112..', '.2211..1122.', '.222....222.'];
const GHOST = ['....2222....', '..22111122..', '.2111111112.', '.2133113312.', '.2132113212.', '211111111112', '211111111112', '211122221112',
  '211111111112', '211111111112', '211111111112', '211111111112', '211111111112', '21221221122.', '2..2..2..2..', '............', '............', '............'];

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
    mc1: 2,
    mc2: 1,
    sprites: [
      ...[['bub', HEAD], ['bare', BARE]].flatMap(([name, head]) => [
        mc(`${name} stand`, 13, [...head, ...FACE, ...LEGS_STAND], true),
        mc(`${name} walk`, 13, [...head, ...FACE, ...LEGS_WALK], true),
        mc(`${name} jump`, 13, [...head, ...FACE, ...LEGS_JUMP], true),
        mc(`${name} blow`, 13, [...head, ...BLOW, ...LEGS_STAND], true),
      ]),
      mc('bub hurt', 10, [...BARE, ...HURT, ...LEGS_JUMP], true),
      hires('bubble', 3, bubble),
      hires('bubble pop', 3, pop),
      mc('owl', 3, [...OWL, '..11....11..']),
      mc('owl step', 3, [...OWL, '...11..11...']),
      mc('bunny', 10, BUNNY, true),
      mc('ghost', 14, GHOST, true),
      mc('trapped', 3, trapped(1)),
      mc('trapped wobble', 3, trapped(1.08)),
      mc('cherry', 2, cherry),
    ],
  };
}

/**
 * The room is 26 cells of 12 x 8 pixels: a character and a half each. So a cell is drawn in thirds of 4 pixels, and a
 * character shows two of them. Each kind of cell has two tiles here: its thirds 1 and 2, and its thirds 2 and 3. The
 * third character of every two cells joins the end of one with the start of the next: the game makes it (src/rooms.c).
 */
const CELLS = ['empty', 'left', 'middle', 'right', 'slope /', 'slope \\', 'slope / foot', 'slope \\ foot', 'trap', 'trap open',
  'pins', 'pins warn', 'pins up', 'spring', 'water'];
export const CELL_TILES = 100;

function cellRows(kind) {
  const all = (fn) => [...Array(8)].map((_, y) => [...Array(6)].map((__, x) => fn(x, y)).join(''));
  const cushion = (l, r) => all((x, y) => {
    if ((y === 0 || y === 7) && ((l && x === 0) || (r && x === 5))) return '.';
    if (y === 7) return '2';
    if (y === 1) return x === (l ? 0 : -1) ? '3' : '1';
    if (y === 2 && (x & 1)) return '1';
    if (y === 5 && x === 3) return '1';
    return '3';
  });
  // y from the slope's top line: white, then ice, then its dark foot
  const ice = (d) => (d < 0 || d > 6 ? '.' : d >= 5.4 ? '2' : '1');
  switch (kind) {
    case 'left': return cushion(true, false);
    case 'middle': return cushion(false, false);
    case 'right': return cushion(false, true);
    case 'slope /': return all((x, y) => ice(y - (5 - x) * 8 / 6));
    case 'slope \\': return all((x, y) => ice(y - x * 8 / 6));
    case 'slope / foot': return all((x, y) => ice(y + 8 - (5 - x) * 8 / 6));
    case 'slope \\ foot': return all((x, y) => ice(y + 8 - x * 8 / 6));
    case 'trap': return all((x, y) => (y > 4 ? '.' : y === 4 ? '2' : x === 0 || x === 5 ? (y === 2 ? '2' : '1') : '1'));
    case 'trap open': return all((x, y) => (y < 5 && (x === 0 || x === 5) ? '1' : '.'));
    case 'pins': return all((x, y) => (y === 6 ? '3' : y === 7 ? '2' : '.'));
    case 'pins warn': return all((x, y) => (y === 6 ? '1' : y === 7 ? '2' : y === 5 && x & 1 ? '1' : '.'));
    case 'pins up': return all((x, y) => (y === 7 ? '2' : y === 6 ? '1' : x & 1 && y > 1 ? '1' : '.'));
    case 'spring': return all((x, y) => (y < 2 && (x + y) % 3 === 0 ? '.' : '1'));
    case 'water': return all((x, y) => ((x * 3 + y) % 8 < 3 ? '.' : '1'));
    default: return all(() => '.');
  }
}

function bubblerTiles() {
  const set = newTileset();
  set.colors = { border: 0, bg: 6, mc1: 4, mc2: 10 };
  set.flags = ['solid', 'wall', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];
  const put = (at, name, color, multi, rows) => { set.tiles[at] = { name, multi, color, flags: 0, rows }; };
  CELLS.forEach((kind, i) => {
    const rows = cellRows(kind);
    put(CELL_TILES + i * 2, kind, 1, true, rows.map((r) => r.slice(0, 4)));
    put(CELL_TILES + i * 2 + 1, '', 1, true, rows.map((r) => r.slice(2)));
  });
  put(64, 'wall', 2, true, ['.111', '1311', '1111', '1131', '1111', '1111', '1111', '.222']);
  put(65, 'wall r', 2, true, ['1112', '1112', '1112', '1112', '1112', '1112', '1112', '2222']);
  // the dusk behind it all, in the shared colour 1: ever denser
  put(66, 'dusk', 6, true, ['2...', '....', '....', '....', '..2.', '....', '....', '....']);
  put(67, 'dusk 2', 6, true, ['2...', '....', '..2.', '....', '2...', '....', '..2.', '....']);
  put(68, 'dusk 3', 6, true, ['2.2.', '....', '.2.2', '....', '2.2.', '....', '.2.2', '....']);
  put(69, 'dusk 4', 6, true, ['2.2.', '.2.2', '2.2.', '.2.2', '2.2.', '.2.2', '2.2.', '.2.2']);
  put(76, 'coin', 7, false, COIN);
  put(77, 'heart', 2, false, HEART);
  put(78, 'title bubble', 4, false, ['..1111..', '.1....1.', '1.11...1', '1.1....1', '1......1', '1......1', '.1....1.', '..1111..']);
  addLogoTiles(set, 80, 7);
  return set;
}

function bubblerMap() {
  const map = { legend: { ' ': 32 }, rooms: [] };
  const title = blankRoom(map, 'title');
  for (let i = 0; i < 26; i++) setCell(map, title, (i * 17 + 3) % 40, 1 + ((i * 7) % 23), 78);
  for (let y = 11; y < 17; y++) for (let x = 11; x < 29; x++) setCell(map, title, x, y, 32);
  putBigWord(map, title, 'BUBBLER', 4, 80);
  putText(map, title, 5, 20, 'UP JUMPS, FIRE BLOWS A BUBBLE.');
  putText(map, title, 5, 21, 'TOUCH A CAUGHT ONE TO POP IT.');
  map.rooms.push(title);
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
    map: bubblerMap(),
    music: bubblerMusic(),
  };
}

// Raider assets - vertical carrier-launched shooter (1P or 2P wingman).
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, hires, paint, putText, addLogoTiles, putBigWord, note, sfx, drumSteps, COIN, HEART,
} from '../_lib.mjs';

export function raiderAssets() {
  const tiles = newTileset();
  // The sea is the background colour; the shared black shades it, and the shared light blue is spray, surf and the
  // shade of the clouds.
  tiles.colors = { border: 0, bg: 6, mc1: 0, mc2: 14 };
  tiles.flags = ['solid', 'flag1', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];
  const put = (n, name, multi, color, list) => { tiles.tiles[n] = { name, multi, color, flags: 0, rows: list }; };

  put(64, 'swell', true, 0, ['2.2.', '....', '.2.2', '....', '2.2.', '....', '.2.2', '....']);
  put(65, 'jungle', true, 5, ['1111', '1121', '1111', '2111', '1111', '1112', '1211', '1111']);
  put(66, 'sand', false, 7, ['..1111..', '.111111.', '111.1111', '111111.1', '1.111111', '1111.111', '.111111.', '..1111..']);
  put(67, 'deck', true, 1, ['2222', '2222', '2222', '2222', '2222', '2222', '2222', '2222']);
  put(68, 'swell_left', true, 0, ['....', '....', '...2', '....', '..2.', '....', '...2', '....']);
  put(69, 'swell_right', true, 0, ['....', '....', '.2..', '....', '2...', '....', '.2..', '....']);
  put(70, 'spray', true, 0, ['....', '....', '.333', '3...', '....', '....', '....', '....']);
  put(71, 'deck_line', true, 1, ['2112', '2112', '2112', '2112', '2112', '2222', '2222', '2222']);
  put(72, 'deck_left', true, 1, ['.322', '.322', '.322', '.322', '.322', '.322', '.322', '.322']);
  put(73, 'deck_right', true, 1, ['223.', '223.', '223.', '223.', '223.', '223.', '223.', '223.']);
  put(74, 'heart', false, 2, HEART);
  const bar = ['........', '........', '11111111', '11111111', '11111111', '11111111', '........', '........'];
  put(75, 'bar', false, 7, bar);
  put(76, 'bar_empty', false, 0, bar);
  put(79, 'coin', false, 7, COIN);

  // Clouds with their shadows on the sea, and islands: each is drawn whole, and is a run of tiles, row by row. The
  // game brings them in at the top (stamps[] in main.c).
  const inAny = (balls, x, y) => balls.some(([cx, cy, r]) => Math.hypot(x - cx, y - cy) < r);
  const cloud = (balls) => (x, y) => {
    if (inAny(balls, x, y)) {
      if (!inAny(balls, x + 2, y + 4)) return '3';
      return !inAny(balls, x + 4, y + 8) && (x / 2 + y | 0) % 2 ? '3' : '1';
    }
    return inAny(balls, x - 12, y - 11) && ((x - 1) / 2 + y) % 2 === 0 ? '2' : '.';
  };
  const island = (rx, ry) => (x, y) => {
    const u = (x - rx - 5) / rx, v = (y - ry - 3) / ry, a = Math.atan2(v, u);
    const d = Math.hypot(u, v) * (1 + 0.1 * Math.sin(a * 3 + 1) + 0.07 * Math.sin(a * 7));
    if (d > 1.12) return '.';
    if (d > 0.88) return d < 1 || (x / 2 + y) % 2 < 1 ? '3' : '.';
    const tree = Math.abs(Math.sin(Math.floor(x / 6 + (y >> 3)) * 12.9 + Math.floor(y / 4) * 78.2) * 43758.5) % 1;
    return tree > 0.72 && (x % 6 < 4) && (y % 4 < 3) ? '2' : '1';
  };
  const STAMPS = [ // the first tile of each, cells across and down, picture
    ['cloud', 100, 12, 4, cloud([[10, 13, 7], [22, 9, 9], [36, 11, 10], [51, 9, 8], [64, 11, 9], [75, 14, 6], [44, 15, 8]])],
    ['small_cloud', 148, 7, 3, cloud([[8, 8, 5], [18, 6, 6], [29, 7, 6], [38, 9, 4]])],
    ['island', 169, 10, 5, island(34, 16)],
    ['small_island', 219, 6, 3, island(18, 9)],
  ];
  for (const [name, first, wide, high, fn] of STAMPS) {
    for (let i = 0; i < wide * high; i++) {
      put(first + i, i ? '' : name, true, name.includes('island') ? 5 : 1,
        [...Array(8)].map((_, y) => [0, 1, 2, 3].map((x) => fn((i % wide) * 8 + x * 2 + 1, Math.floor(i / wide) * 8 + y)).join('')));
    }
  }
  addLogoTiles(tiles, 80, 7);

  const map = { legend: { ' ': 32 }, rooms: [] };
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'RAIDER', 3, 80);
  putText(map, title, 6, 8, 'CARRIER FIGHTER SWEEP  1P/2P');
  putText(map, title, 4, 15, 'UP/DOWN: THROTTLE (DO NOT STALL!)');
  // The sea: long dark swells that drift from row to row, a little spray, and what floats above it
  const paintSea = (room, y0, y1) => {
    const rnd = (n) => Math.floor(Math.abs(Math.sin(n * 12.9898) * 43758.5453) % 1 * 256);
    const at = [4, 24], wide = [9, 7];
    for (let y = y0; y <= y1; y++) {
      for (let s = 0; s < 2; s++) {
        at[s] += (rnd(y * 7 + s) % 5) - 2;
        wide[s] = 5 + (rnd(y * 11 + s * 3) % 7);
        for (let x = 0; x < wide[s]; x++) {
          if (at[s] + x >= 0 && at[s] + x < COLS) setCell(map, room, at[s] + x, y, !x ? 68 : x === wide[s] - 1 ? 69 : 64);
        }
      }
      setCell(map, room, rnd(y * 3 + 90) % COLS, y, 70);
    }
  };
  const stamp = (room, k, x0, y0) => {
    const [, first, wide, high] = STAMPS[k];
    for (let i = 0; i < wide * high; i++) {
      const x = x0 + (i % wide), y = y0 + Math.floor(i / wide);
      if (x >= 0 && x < COLS && y < 25) setCell(map, room, x, y, first + i);
    }
  };
  paintSea(title, 18, 24);
  stamp(title, 0, 2, 19);
  stamp(title, 1, 31, 18);
  stamp(title, 3, 19, 21);
  map.rooms.push(title);

  const sea = blankRoom(map, 'sea');
  paintSea(sea, 1, 24);
  stamp(sea, 0, 2, 4);
  stamp(sea, 1, 28, 3);
  stamp(sea, 0, 25, 12);
  stamp(sea, 1, 5, 17);
  // The carrier, under the plane
  for (let y = 15; y < 25; y++) {
    for (let x = 14; x < 26; x++) setCell(map, sea, x, y, x === 14 ? 72 : x === 25 ? 73 : x === 20 ? 71 : 67);
  }
  map.rooms.push(sea);

  // The twin-boom fighter from above; own light grey, white, and a red nose
  const p38 = [
    '...3....3...', '...1.33.1...', '...1.32.1...', '...111211...', '.3331111333.', '333111111333',
    '111111111111', '.1111111111.', '...1.11.1...', '...1.11.1...', '...1....1...', '...1....1...',
    '...1....1...', '...1....1...', '..33333333..', '..31111113..', '...1....1...',
  ];
  // Theirs, coming the other way, with red suns on the wings
  const foe = [
    '....1331....', '....1111....', '.....11.....', '.....11.....', '.....11.....', '....1111....',
    '..11111111..', '.1111111111.', '112211112211', '112211112211', '.1111331111.', '...113311...',
    '.....11.....', '.....33.....',
  ];
  // The left half of a giant bomber; two sprites, twice as large, make it
  const giant = [
    '..........11', '.....1111111', '.....1111111', '......111111', '..........11', '..........11',
    '..........11', '..1111111111', '111111111111', '112221111111', '112221111113', '111111111111',
    '...11..11.11', '...33..33.11', '..........11', '..........12', '..........12', '..........33',
    '..........11', '...........1',
  ];
  const pad = (list) => [...list, ...Array(21 - list.length).fill('............')];
  const flip = (list) => list.map((r) => [...r].reverse().join(''));
  const smoke = paint((x, y) => (Math.hypot(x - 12, y - 10) < 9 && Math.sin(x * 1.7 + y) + Math.cos(y * 1.3 - x) > -0.5 ? '1' : '.'), false);
  // Twin parallel tracer bolts
  const bullet = paint((x, y) => (((x >= 1 && x <= 2) || (x >= 6 && x <= 7)) && y >= 0 && y <= 7 ? '1' : '.'), false);
  const crate = paint((x, y) => {
    if (x > 14 || y > 14) return '.';
    if (y <= 5 && Math.hypot(x - 7, y - 5) < 5.5) return '3'; // parachute canopy
    if ((x === 5 || x === 9) && y >= 5 && y <= 7) return '2'; // shroud lines
    if (y >= 8 && y <= 12 && x >= 4 && x <= 10) return '1';   // supply crate
    return '.';
  }, true);

  // Driving military march theme
  const mel = [52, 52, 55, 59, 64, 62, 59, 55, 57, 57, 60, 64, 62, 59, 57, 55];
  const bas = [28, 40, 28, 40, 28, 40, 28, 40, 33, 45, 33, 45, 31, 43, 31, 43];
  const leadSteps = mel.flatMap((n) => [note(n, 0), EMPTY]);
  const bassSteps = bas.flatMap((n) => [note(n, 1), EMPTY]);
  const raidDrums = drumSteps(2, 3, 'march');

  return {
    sprites: {
      mc1: 2,
      mc2: 1,
      sprites: [
        mc('p38', 15, pad(p38)),
        mc('wingman', 3, pad(p38)),
        mc('foe', 8, pad(foe)),
        mc('giant_left', 5, pad(giant)),
        mc('giant_right', 5, flip(pad(giant))),
        hires('smoke', 0, smoke),
        hires('shot', 7, bullet),
        mc('crate', 7, crate),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'brass', wave: 'saw', a: 0, d: 8, s: 7, r: 4, pw: 6, pwm: 2, vib: 2, arp: [0, 0], slide: 0, drum: false },
        { name: 'bass', wave: 'pulse', a: 0, d: 6, s: 4, r: 2, pw: 4, pwm: 1, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'kick', wave: 'tri', a: 0, d: 7, s: 0, r: 0, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -40, drum: true },
        { name: 'snare', wave: 'noise', a: 0, d: 6, s: 0, r: 4, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'gun', wave: 'noise', a: 0, d: 4, s: 0, r: 2, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -12, drum: false },
        { name: 'boom', wave: 'noise', a: 0, d: 11, s: 2, r: 7, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -20, drum: false },
        { name: 'chime', wave: 'tri', a: 0, d: 6, s: 5, r: 5, pw: 8, pwm: 0, vib: 2, arp: [4, 7], slide: 0, drum: false },
      ],
      patterns: [
        { name: 'raid lead', speed: 6, steps: leadSteps },
        { name: 'raid bass', speed: 6, steps: bassSteps },
        { name: 'raid drums', speed: 6, steps: raidDrums },
        sfx('gun', 1, ['C-6 4 ...', 'G-5 4 ...', '=== . ...', EMPTY]),
        sfx('boom', 2, ['C-3 5 ...', 'G-2 5 ...', EMPTY, EMPTY, '=== . ...', EMPTY]),
        sfx('pickup', 2, ['E-5 6 ...', 'G-5 6 ...', 'B-5 6 ...', 'E-6 6 ...', '=== . ...', EMPTY]),
        { name: 'raid lead b', speed: 6, steps: [57, 60, 62, 64, 67, 64, 62, 60, 59, 62, 64, 67, 64, 62, 59, 57].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'raid bass b', speed: 6, steps: [29, 41, 29, 41, 31, 43, 31, 43, 33, 45, 33, 45, 31, 43, 31, 43].flatMap((n) => [note(n, 1), EMPTY]) },
        /* Urgent A-minor giant bomber boss theme */
        { name: 'boss lead', speed: 4, steps: [69, 69, 72, 69, 76, 72, 71, 69, 68, 68, 71, 68, 76, 71, 69, 68].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'boss bass', speed: 4, steps: [33, 45, 33, 45, 29, 41, 29, 41, 28, 40, 28, 40, 33, 45, 28, 40].flatMap((n) => [note(n, 1), EMPTY]) },
      ],
      songs: [
        { name: 'raid', loop: 0, rows: [[0, 1, 2], [0, 1, 2], [6, 7, 2], [0, 1, 2]] },
        { name: 'boss', loop: 0, rows: [[8, 9, 2], [8, 9, 2]] },
      ],
    },
  };
}

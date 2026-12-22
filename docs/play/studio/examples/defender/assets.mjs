// Defender assets - marching alien fleet, crumbling shields, saucer, diver & mothership.
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, hires, paint, putText, addLogoTiles, putBigWord, note, sfx, drumSteps, COIN, HEART,
} from '../_lib.mjs';

export function defenderAssets() {
  const tiles = newTileset();
  // A night sky: black above, blue lines thickening to the horizon; roofs are the shared purple
  tiles.colors = { border: 0, bg: 0, mc1: 6, mc2: 4 };
  tiles.flags = ['solid', 'alien', 'shield', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];
  const put = (n, name, multi, color, flags, list) => { tiles.tiles[n] = { name, multi, color, flags, rows: list }; };

  // 64..99: the invaders, 24 by 16, as they are drawn here. The game makes the ones on the screen (160..243) from
  // them, moved by some pixels. Each is the left half of its picture, in two steps of its walk.
  const body = {
    squid: ['.....11....', '.....111111', '...11111111', '..111111111', '..11111...1', '.111111.1.1', '11111111111', '11111111111'],
    crab: ['.......1111', '.....111111', '....1111111', '....111...1', '...1111.1.1', '..111111111', '11111111111', '11111111111'],
    octo: ['........111', '......11111', '.....111111', '....111...1', '....111.1.1', '..111111111', '11111111111', '11111111111'],
  };
  const legs = {
    squid: [['11.11.11.11', '11.11.11.11', '.1..1..11..'], ['.11.11.11.1', '..11.11.11.', '..1..11..1.']],
    crab: [['111..11....', '11...11..11', '.........11'], ['111...111..', '.11....11.1', '.......11..']],
    octo: [['11.11.11.11', '.11.11.11.1', '..1..1..1..'], ['.11.11.11.1', '11.11.11.11', '1..1..1..1.']],
  };
  const KINDS = ['squid', 'crab', 'octo'];
  const INKS = [4, 3, 5];
  const invader = (kind, step) => [...body[kind], ...legs[kind][step], ...Array(5).fill('...........')]
    .map((h) => `.${h}${[...h].reverse().join('')}.`);
  KINDS.forEach((kind, k) => [0, 1].forEach((step) => {
    const rows = invader(kind, step);
    for (let i = 0; i < 6; i++) {
      put(64 + k * 12 + step * 6 + i, i || step ? '' : kind, false, INKS[k], 2,
        rows.slice(i > 2 ? 8 : 0, i > 2 ? 16 : 8).map((r) => r.slice((i % 3) * 8, (i % 3) * 8 + 8)));
    }
  }));

  // 100..105: two cells hold three blocks of a shield, one above the other: which of the two in each are left
  const block = '11111111', gone = '........';
  for (let q = 1; q < 4; q++) {
    const a = q & 1 ? block : gone, b = q & 2 ? block : gone;
    put(99 + q, q > 1 ? '' : 'shield_top', false, 5, 5, [a, a, a, a, a, b, b, b]);
    put(102 + q, q > 1 ? '' : 'shield_low', false, 5, 5, [a, a, b, b, b, b, b, b]);
  }
  put(106, 'star', false, 1, 0, [gone, '....1...', gone, gone, gone, gone, gone, gone]);
  put(107, 'coin', false, 7, 0, COIN);
  put(108, 'heart', false, 2, 0, HEART);
  put(109, 'ground', false, 5, 1, [block, gone, gone, gone, gone, gone, gone, gone]);
  // The sky's blue lines, thin to thick
  const lines = (...at) => [...Array(8)].map((_, y) => (at.includes(y) ? block : gone));
  [lines(4), lines(1, 5), lines(1, 3, 5, 7), lines(0, 1, 3, 5, 6, 7)].forEach((l, i) => put(i < 2 ? 110 + i : 126 + i, i ? '' : 'sky', false, 6, 0, l));
  const sky = (y) => (y < 11 ? 32 : y < 14 ? 110 : y < 17 ? 111 : y < 19 ? 128 : 129);
  addLogoTiles(tiles, 112, 5);

  // A tile for each different picture, from the free ones
  const free = [...Array(28)].map((_, i) => 130 + i).concat([...Array(12)].map((_, i) => 244 + i));
  const seen = new Map();
  const tileFor = (name, color, list) => {
    const key = list.join();
    if (/^[.,]*$/.test(key)) return 32;
    if (!seen.has(key)) {
      if (!free.length) throw new Error('defender: no tile left');
      seen.set(key, free[0]);
      put(free.shift(), name, true, color, 0, list);
    }
    return seen.get(key);
  };
  const cell = (fn, cx, cy) => [...Array(8)].map((_, y) => [0, 1, 2, 3].map((x) => fn(cx * 8 + x * 2 + 1, cy * 8 + y)).join(''));

  // The moon: a crescent in two rings of blue
  const moon = (x, y) => {
    const px = x - 24, py = y - 15.5, d = Math.hypot(px, py);
    if (d < 9.5 && Math.hypot(px - 5, py + 3) > 8.5) return '1';
    if (d < 9.5) return '.';
    if (d < 15 && (y & 1)) return '2';
    return Math.hypot(px * 0.7, py) < 15.8 && (y & 3) === 1 ? '2' : '.';
  };
  // The city: black against the sky, with purple roofs and lit windows
  const ROOFS = [9, 9, 4, 4, 4, 13, 13, 7, 7, 7, 2, 2, 11, 11, 11, 5, 5, 14, 14, 8, 8, 8, 6, 6];
  const WIDE = 6; // cells, and round again
  const city = (x, y) => {
    const roof = ROOFS[(x >> 1) % ROOFS.length];
    if (y < roof) return (y & 7) === 2 || (y & 7) === 4 ? '.' : '2';
    if (y === roof) return '3';
    return y > roof + 2 && y % 4 === 2 && ((x >> 1) * 5 + y * 3) % 13 === 0 ? '1' : '.';
  };

  const map = { legend: { ' ': 32 }, rooms: [] };
  const ground = (room) => {
    for (let x = 0; x < COLS; x++) {
      for (let y = 0; y < 3; y++) setCell(map, room, x, 20 + y, tileFor('city', 7, cell(city, x % WIDE, y)));
      setCell(map, room, x, 23, 109);
    }
  };
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'DEFENDER', 3, 112);
  putText(map, title, 8, 9, 'STOP THE ALIEN INVASION');
  putText(map, title, 6, 11, 'HIT STREAKS RAISE MULTIPLIER');
  for (let k = 0; k < 3; k++) for (let i = 0; i < 6; i++) setCell(map, title, 11 + k * 7 + (i % 3), 14 + (i > 2 ? 1 : 0), 64 + k * 12 + i);
  ground(title);
  map.rooms.push(title);

  const stage = blankRoom(map, 'stage');
  for (let y = 1; y < 20; y++) {
    for (let x = 0; x < COLS; x++) {
      const star = Math.floor(Math.abs(Math.sin(x * 12.9898 + y * 78.233) * 43758.5453) % 1 * 40) === 0;
      setCell(map, stage, x, y, star && y < 14 ? 106 : sky(y));
    }
  }
  for (let y = 0; y < 4; y++) for (let x = 0; x < 6; x++) setCell(map, stage, 1 + x, 1 + y, tileFor('moon', 1, cell(moon, x, y)));
  ground(stage);
  map.rooms.push(stage);

  // Sprites
  const cannon = paint((x, y) => {
    if (x >= 7 && x <= 9 && y < 4) return '3';
    if (y > 9) return y < 11 && x < 17 ? '2' : '.';
    return Math.hypot((x - 8) / 8, (y - 10) / 7) < 1 ? '1' : '.';
  }, true);
  const laser = paint((x, y) => (x >= 1 && x <= 3 && y >= 0 && y <= 8 ? '1' : '.'), false);
  const bomb = paint((x, y) => { // a ball of fire in its own light, its middle at 8, 7
    const d = Math.hypot(x - 8, y - 7);
    return d < 3 || (d < 7 && (Math.floor(x) + Math.floor(y)) % 2 === 0 && (d < 5 || Math.floor(y) % 2)) ? '1' : '.';
  }, false);
  const saucer = paint((x, y) => {
    if (y < 5 && Math.hypot((x - 12) / 6, (y - 5) / 5) < 1) return x < 10 ? '3' : '1';
    if (y >= 5 && Math.hypot((x - 12) / 12, (y - 6.5) / 2.6) < 1) return y > 6 && y < 7 && (Math.floor(x / 2) % 3) === 0 ? '3' : '2';
    return '.';
  }, true);
  const burst = paint((x, y) => {
    const u = x - 12, v = y - 7, d = Math.hypot(u, v * 1.4), a = Math.atan2(v, u);
    return d < 11 && d > 3 && Math.cos(a * 9 + d) > 0.35 ? '1' : '.';
  }, false);
  const mother = paint((x, y) => {
    const hull = Math.hypot((x - 12) / 12, (y - 12) / 4.5);
    if (hull < 1) {
      if (y >= 11 && y < 13 && Math.floor(x / 2) % 3 === 0) return '3';
      return y > 14 ? '2' : '1';
    }
    if (y < 11 && Math.hypot((x - 12) / 6.5, (y - 10) / 7) < 1) return x < 9 && y > 4 ? '3' : '2';
    return y >= 15 && y < 19 && (x === 5 || x === 19 || x === 13) ? '2' : '.';
  }, true);
  const ray = paint((x, y) => (x >= 8 && x <= 15 && y < 21 ? '1' : '.'), false);

  return {
    sprites: {
      mc1: 2,
      mc2: 1,
      sprites: [
        mc('cannon', 3, cannon),
        hires('laser', 1, laser),
        hires('bomb', 8, bomb),
        mc('saucer', 3, saucer),
        ...KINDS.map((kind, k) => hires(`diver_${kind}`, INKS[k], [...invader(kind, 0), ...Array(5).fill('.'.repeat(24))])),
        mc('mother', 4, mother),
        hires('ray', 2, ray),
        hires('burst', 7, burst),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'bass', wave: 'saw', a: 0, d: 6, s: 0, r: 2, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'pew', wave: 'pulse', a: 0, d: 5, s: 0, r: 3, pw: 4, pwm: 0, vib: 0, arp: [0, 0], slide: -28, drum: false },
        { name: 'boom', wave: 'noise', a: 0, d: 9, s: 0, r: 6, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'ufo', wave: 'tri', a: 0, d: 8, s: 5, r: 4, pw: 8, pwm: 0, vib: 6, arp: [0, 0], slide: 0, drum: false },
        { name: 'chime', wave: 'pulse', a: 0, d: 6, s: 6, r: 5, pw: 4, pwm: 3, vib: 0, arp: [4, 7], slide: 0, drum: false },
        { name: 'kick', wave: 'tri', a: 0, d: 6, s: 0, r: 0, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -40, drum: true },
        { name: 'charge', wave: 'tri', a: 2, d: 10, s: 8, r: 4, pw: 8, pwm: 0, vib: 5, arp: [0, 0], slide: 24, drum: false },
        { name: 'beam', wave: 'saw', a: 0, d: 10, s: 4, r: 6, pw: 8, pwm: 0, vib: 7, arp: [0, 0], slide: -32, drum: false },
      ],
      patterns: [
        sfx('step 1', 1, ['E-2 0 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('step 2', 1, ['D-2 0 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('step 3', 1, ['C-2 0 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('step 4', 1, ['B-1 0 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('shoot', 1, ['C-6 1 ...', EMPTY, EMPTY, '=== . ...', EMPTY]),
        sfx('boom', 2, ['C-4 2 ...', EMPTY, EMPTY, EMPTY, '=== . ...', EMPTY]),
        sfx('ufo', 2, ['G-5 3 ...', 'C-6 3 ...', 'G-5 3 ...', '=== . ...', EMPTY]),
        sfx('clear', 3, ['C-5 4 ...', 'E-5 4 ...', 'G-5 4 ...', 'C-6 4 ...', '=== . ...', EMPTY]),
        // E minor invasion march (126 BPM, flat-6th F)
        { name: 'title lead', speed: 6, steps: [
          64, 0, 0, 67, 66, 0, 64, 0, 59, 0, 0, 0, -1, 0, 62, 64,
          65, 0, 0, 64, 62, 0, 60, 0, 59, 0, 0, 0, -1, 0, 0, 0,
        ].map((n) => (n > 0 ? note(n, 4) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'title bass', speed: 6, steps: [28, 28, 35, 28, 23, 23, 30, 23, 29, 29, 36, 29, 23, 23, 30, 23].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'title drums', speed: 6, steps: drumSteps(5, 2, 'march') },
        { name: 'title lead b', speed: 6, steps: [
          71, 0, 0, 69, 67, 0, 66, 0, 64, 0, 0, 0, 59, 0, -1, 0,
          69, 0, 0, 67, 65, 0, 64, 0, 62, 0, 0, 0, -1, 0, 0, 0,
        ].map((n) => (n > 0 ? note(n, 4) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'title bass b', speed: 6, steps: [31, 31, 26, 26, 28, 28, 35, 28, 29, 29, 36, 29, 31, 31, 38, 31].flatMap((n) => [note(n, 0), EMPTY]) },
        // Saucer death-ray charge & blast SFX
        sfx('charge', 3, ['A-3 6 ...', 'E-4 6 ...', 'A-4 6 ...', 'E-5 6 ...', '=== . ...', EMPTY]),
        sfx('beam', 2, ['A-5 7 ...', 'D-5 7 ...', 'A-4 7 ...', 'E-4 7 ...', '=== . ...', EMPTY]),
        // Fast A-minor mothership boss theme
        { name: 'boss lead', speed: 4, steps: [
          57, 0, 60, 57, 64, 0, 63, 64, 65, 0, 64, 62, 60, 0, 59, 0,
          57, 0, 60, 57, 64, 0, 67, 0, 65, 0, 64, 0, 63, 0, -1, 0,
        ].map((n) => (n > 0 ? note(n, 4) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'boss bass', speed: 4, steps: [33, 33, 45, 33, 29, 29, 28, 28, 33, 33, 45, 33, 29, 29, 28, 28].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'boss drums', speed: 4, steps: drumSteps(5, 2, 'drive') },
      ],
      songs: [
        { name: 'title', loop: 0, rows: [[8, 9, 10], [8, 9, 10], [11, 12, 10], [8, 9, 10]] },
        { name: 'boss', loop: 0, rows: [[15, 16, 17]] },
      ],
    },
  };
}

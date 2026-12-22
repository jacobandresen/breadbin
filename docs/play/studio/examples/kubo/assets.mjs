// Kubo assets - a stair of cubes to hop over, for one or two.
import {
  newTileset, blankRoom, setCell, EMPTY,
  mc, paint, putText, addLogoTiles, putBigWord, note, sfx, COIN, HEART,
} from '../_lib.mjs';

export function kuboAssets() {
  const tiles = newTileset();
  tiles.colors = { border: 0, bg: 0, mc1: 6, mc2: 11 };
  tiles.flags = ['solid', 'flag1', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];
  const put = (at, name, color, rows, multi = false) => { tiles.tiles[at] = { name, multi, color, flags: 0, rows }; };

  // The cubes. One is 32 pixels wide, its top a flat diamond, and the next row stands 16 lower and half a cube aside: so
  // the board is made of blocks of 2 x 2 tiles, each the left or the right half of a cube's top with the start of its
  // side, and over its edge the foot of the cube behind. '1' a top, '2' the left sides and '3' the right ones.
  const CUBES = 100;
  const SIDE = 14;
  const dot = (mark, x, y) => { // what a cube does, dark on its top; x and y from the top's middle
    const e = (rx, ry, cx = 0, cy = 0) => Math.hypot((x - cx) / rx, (y - cy) / ry);
    switch (mark) {
      case 1: return e(6, 3.6) < 1 && e(3.6, 2) > 1;                                  // a lamp: a ring
      case 2: return Math.abs(y - Math.sin(x / 2.2) * 1.4) < 0.8 && Math.abs(x) < 10;  // a crack
      case 3: return Math.abs(y - Math.sin(x / 1.8) * 2.4) < 1.3 && Math.abs(x) < 13;  // ... gaping
      case 4: return Math.abs(y) < 2 && Math.abs(x) < 7 && !(x > 1 && x < 5 && Math.abs(y) < 1); // a switch
      case 5: return Math.abs(x) < 6 && Math.round(y + 6) % 3 === 0 && Math.abs(y) < 5; // a spring
      default: return false;
    }
  };
  const block = (right, top, behind, mark) => (px, py) => {
    const x = right ? 15 - px : px; // the right half is the left one mirrored
    if (top) {
      const from = 7 - 6 * (x / 16);
      const to = 7 + 6 * (x / 16);
      if (py >= from && py <= to) return dot(mark, right ? 16 - x : x - 16, py - 7) ? '.' : '1';
      if (py > to) return right ? '3' : '2';
      if (py > from - 1.4) return '.';
    }
    if (behind && py < 13 - 16 + SIDE - 6 * (x / 16)) return right ? '2' : '3';
    return '.';
  };
  const cubeBlock = (at, name, top, behind, mark) => {
    for (let half = 0; half < 2; half++) {
      const color = block(half, top, behind, mark);
      for (let t = 0; t < 4; t++) {
        put(CUBES + at * 8 + half * 4 + t, t || half ? '' : name, 4, [...Array(8)].map((_, y) => [...Array(4)].map((__, x) => (
          color((t & 1) * 8 + x * 2 + 1, (t >> 1) * 8 + y))).join('')), true);
      }
    }
  };
  cubeBlock(0, 'cube', false, true, 0);
  for (let mark = 0; mark < 6; mark++) {
    cubeBlock(1 + mark, '', true, false, mark);
    cubeBlock(7 + mark, '', true, true, mark);
  }

  put(77, 'balloon', 2, ['...11111', '..111111', '.11..111', '.11.1111', '.1111111', '.1111111', '..111111', '...11111']);
  put(78, 'balloon r', 2, ['111.....', '1111....', '11111...', '11111...', '11111...', '11111...', '1111....', '111.....']);
  put(79, 'balloon string', 1, ['.....111', '.......1', '.......1', '......1.', '......1.', '.......1', '.......1', '......1.']);
  put(80, 'balloon end', 1, ['1.......', ...Array(7).fill('........')]);
  put(81, 'coin', 7, COIN);
  put(82, 'heart', 2, HEART);
  put(83, 'bar', 7, ['........', '........', ...Array(4).fill('11111111'), '........', '........']);
  addLogoTiles(tiles, 84, 7);
  put(64, 'star', 6, ['........', '........', '...1....', '........', '........', '........', '........', '........']);
  put(66, 'glow', 6, ['...1....', '........', '........', '........', '.1.....1', '........', '........', '........']);
  put(65, 'star 2', 6, ['........', '......1.', '........', '........', '........', '........', '.1......', '........']);

  const map = { legend: { ' ': 32 }, rooms: [] };
  const sky = (name) => {
    const room = blankRoom(map, name);
    for (let y = 3; y < 23; y++) for (let x = 3; x < 37; x++) if (Math.hypot((x - 19.5) / 16, (y - 12.5) / 9.5) < 1) setCell(map, room, x, y, 66);
    for (let i = 0; i < 46; i++) setCell(map, room, (i * 23 + 5) % 40, 2 + ((i * 13) % 21), 64 + (i & 1));
    map.rooms.push(room);
    return room;
  };
  const title = sky('title');
  putBigWord(map, title, 'KUBO', 3, 84);
  putText(map, title, 12, 8, 'LIGHT EVERY CUBE');
  putText(map, title, 5, 21, 'STICK: HOP TO THE NEAREST CORNER');
  putText(map, title, 7, 23, 'FIRE: STOMP, ONCE A STAGE');
  sky('board');

  // Sprites: the two heroes (round, an antenna light on top), the five dangers and the star
  const kubo = paint((x, y) => {
    if (Math.hypot(x - 13, y - 2) < 1.6) return '3'; // the antenna's light
    if (Math.abs(x - 12) < 1.1 && y < 7) return '2';
    if (y > 17.5 && y < 20 && (Math.abs(x - 8) < 2.2 || Math.abs(x - 16) < 2.2)) return '1'; // feet
    const d = Math.hypot((x - 12) / 8, (y - 12.3) / 6.7);
    if (d > 1.02) return '.';
    if (y > 9 && y < 12 && (x === 9 || x === 15)) return '3'; // eyes, looking ahead
    if (y > 9 && y < 12 && (x === 11 || x === 17)) return '2';
    if (Math.hypot((x - 12) / 3.2, (y - 16) / 1.6) < 1) return '3'; // the belly
    return '1';
  }, true);
  const shadow = paint((x, y) => {
    const d = Math.hypot((x - 12) / 6, (y - 11) / 6);
    if (d < 1) {
      if (Math.hypot(x - 10, y - 10) < 1.3 || Math.hypot(x - 14, y - 10) < 1.3) return '3';
      return '1';
    }
    if (y >= 16 && y <= 19 && (Math.floor(x / 3) & 1)) return '1';
    return '.';
  }, true);
  const die = paint((x, y) => {
    if (x < 6 || x > 18 || y < 5 || y > 17) return '.';
    if (Math.hypot(x - 9, y - 8) < 1.3 || Math.hypot(x - 15, y - 8) < 1.3 ||
        Math.hypot(x - 12, y - 11) < 1.3 ||
        Math.hypot(x - 9, y - 14) < 1.3 || Math.hypot(x - 15, y - 14) < 1.3) return '3';
    if (x < 7 || x > 17 || y < 6 || y > 16) return '2';
    return '1';
  }, true);
  const dimmer = paint((x, y) => {
    if (Math.hypot((x - 12) / 3, (y - 11) / 5) < 1) return '2';
    if (Math.hypot((x - 7) / 4.5, (y - 10) / 3.5) < 1 || Math.hypot((x - 17) / 4.5, (y - 10) / 3.5) < 1) return '1';
    if (Math.hypot(x - 11, y - 8) < 1 || Math.hypot(x - 13, y - 8) < 1) return '3';
    return '.';
  }, true);

  const glitch = paint((x, y) => {
    if (x < 6 || x > 17 || y < 5 || y > 17) return '.';
    if (y >= 9 && y <= 11 && ((x >= 8 && x <= 9) || (x >= 14 && x <= 15))) return '3';
    if (y === 15 && x > 7 && x < 16) return '3';
    return (Math.floor(x / 2) * 5 + y * 3) % 7 < 2 ? '.' : '1';
  }, true);
  const comet = paint((x, y) => {
    if (Math.hypot(x - 12, y - 14) < 3) return '3';
    if (Math.hypot(x - 12, y - 13) < 5) return '1';
    return y < 11 && Math.abs(x - 12) < (y - 1) / 2.4 && (x + y) % 3 ? '1' : '.';
  }, true);
  const star = paint((x, y) => {
    const a = Math.atan2(y - 10, x - 12) + Math.PI / 2, r = Math.hypot(x - 12, y - 10);
    return r < 4 + 4.5 * Math.abs(Math.cos(a * 2.5)) ** 2 ? (r < 3 ? '3' : '1') : '.';
  }, true);

  // Bouncy marimba-like tune
  const mel = [60, 64, 67, 72, 67, 64, 62, 65, 69, 74, 69, 65, 67, 71, 74, 72];
  const bas = [36, 43, 36, 43, 38, 45, 38, 45, 41, 48, 41, 48, 43, 50, 43, 48];
  const leadSteps = mel.flatMap((n) => [note(n - 12, 0), EMPTY]);
  const bassSteps = bas.flatMap((n) => [note(n, 1), EMPTY]);

  return {
    sprites: {
      mc1: 0,
      mc2: 1,
      sprites: [
        mc('kubo', 8, kubo),
        mc('kubo 2', 13, kubo),
        mc('shadow', 11, shadow),
        mc('die', 1, die),
        mc('dimmer', 4, dimmer),
        mc('glitch', 10, glitch),
        mc('comet', 8, comet),
        mc('star', 7, star),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'plip', wave: 'tri', a: 0, d: 7, s: 2, r: 3, pw: 8, pwm: 0, vib: 2, arp: [0, 0], slide: 0, drum: false },
        { name: 'bass', wave: 'pulse', a: 0, d: 6, s: 2, r: 2, pw: 5, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'boing', wave: 'tri', a: 0, d: 6, s: 0, r: 3, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 28, drum: false },
        { name: 'chime', wave: 'pulse', a: 0, d: 6, s: 5, r: 5, pw: 4, pwm: 3, vib: 0, arp: [4, 7], slide: 0, drum: false },
        { name: 'stomp', wave: 'noise', a: 0, d: 8, s: 0, r: 5, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'fall', wave: 'saw', a: 0, d: 10, s: 0, r: 4, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -26, drum: false },
      ],
      patterns: [
        { name: 'hop lead', speed: 6, steps: [
          60, 64, 0, 62, 65, 0, 64, 67, 65, 0, 64, 0, 62, 0, -1, 0,
          62, 65, 0, 64, 67, 0, 65, 69, 67, 0, 65, 0, 64, 0, -1, 0,
        ].map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'hop bass', speed: 6, steps: [36, 43, 36, 43, 38, 45, 31, 38, 38, 45, 38, 45, 31, 38, 36, 43].flatMap((n) => [note(n, 1), EMPTY]) },
        sfx('hop', 1, ['C-4 2 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('light', 1, ['C-5 3 ...', 'G-5 3 ...', '=== . ...', EMPTY]),
        sfx('stomp', 2, ['C-3 4 ...', EMPTY, EMPTY, '=== . ...', EMPTY]),
        sfx('fall', 2, ['C-5 5 ...', ...Array(10).fill(EMPTY), '=== . ...', EMPTY]),
        sfx('clear', 3, ['C-5 3 ...', 'E-5 3 ...', 'G-5 3 ...', 'C-6 3 ...', '=== . ...', EMPTY]),
        { name: 'hop beat', speed: 6, steps: [...Array(16)].flatMap((_, i) => [i % 4 === 0 ? note(36, 4) : (i % 2 === 1 ? note(72, 4) : EMPTY), EMPTY]) },
        { name: 'hop lead b', speed: 6, steps: [
          60, 64, 0, 62, 65, 0, 64, 67, 69, 0, 67, 65, 64, 0, 62, 0,
          65, 64, 62, 60, 62, 0, 59, 0, 60, 0, 0, 0, -1, 0, 0, 0,
        ].map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'hop bass b', speed: 6, steps: [36, 43, 36, 43, 29, 36, 36, 43, 38, 45, 31, 38, 36, 43, 36, 43].flatMap((n) => [note(n, 1), EMPTY]) },
        /* Stage track 2: G-major tropical groove */
        { name: 'tropic lead', speed: 6, steps: [
          67, 0, 71, 74, 0, 71, 69, 0, 67, 69, 71, 0, 69, 0, -1, 0,
          64, 0, 67, 71, 0, 69, 67, 0, 66, 0, 69, 0, 67, 0, -1, 0,
        ].map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'tropic bass', speed: 6, steps: [31, 38, 31, 38, 36, 43, 38, 45, 28, 35, 36, 43, 38, 45, 31, 38].flatMap((n) => [note(n, 1), EMPTY]) },
        /* Stage track 3: A-minor funky bassline */
        { name: 'funk lead', speed: 5, steps: [
          69, 0, 72, 0, 76, 72, 74, 0, 72, 0, 69, 67, 69, 0, -1, 0,
          65, 0, 69, 0, 72, 69, 71, 0, 67, 0, 71, 0, 69, 0, -1, 0,
        ].map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'funk bass', speed: 5, steps: [33, 40, 33, 45, 36, 43, 38, 45, 29, 36, 31, 38, 33, 40, 33, 45].flatMap((n) => [note(n, 1), EMPTY]) },
        /* Rising pentatonic chimes for consecutive cube lights */
        sfx('light 2', 1, ['D-5 3 ...', 'A-5 3 ...', '=== . ...', EMPTY]),
        sfx('light 3', 1, ['E-5 3 ...', 'B-5 3 ...', '=== . ...', EMPTY]),
        sfx('light 4', 1, ['G-5 3 ...', 'D-6 3 ...', '=== . ...', EMPTY]),
      ],
      songs: [
        { name: 'hop', loop: 0, rows: [[0, 1, 7], [0, 1, 7], [8, 9, 7], [0, 1, 7]] },
        { name: 'tropic', loop: 0, rows: [[10, 11, 7], [10, 11, 7], [8, 9, 7], [10, 11, 7]] },
        { name: 'funk', loop: 0, rows: [[12, 13, 7], [12, 13, 7], [10, 11, 7], [12, 13, 7]] },
      ],
    },
  };
}

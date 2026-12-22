// Rounds assets - Copenhagen dawn cargo-bike paper round (1P or 2P tandem).
import {
  newTileset, blankRoom, EMPTY,
  mc, hires, hiresOutline, paint, addLogoTiles, putBigWord, note, sfx, COIN, HEART,
} from '../_lib.mjs';

export function roundsAssets() {
  const tiles = newTileset();
  // The street seen from above: '.' the road's dark grey, '1' the tile's own colour, '2' light grey, '3' orange.
  tiles.colors = { border: 0, bg: 11, mc1: 15, mc2: 8 };
  const put = (n, name, color, rows, multi = true) => { tiles.tiles[n] = { name, multi, color, flags: 0, rows }; };
  const all = (row) => Array(8).fill(row);

  // 64-79: four kinds of wall, each with two windows, the line between two houses, and its foot along the pavement
  [['1', 2, '3', '2'], ['3', 7, '1', '.'], ['2', 6, '1', '3'], ['1', 7, '.', '3']].forEach(([w, color, glass, other], n) => {
    const win = (g) => [w.repeat(4), w + g + g + w, w + g + g + w, w + '.' + g + w, w + g + g + w, w + g + g + w, w.repeat(4), w.repeat(4)];
    put(64 + n * 4, n ? '' : 'window', color, win(glass));
    put(65 + n * 4, '', color, win(other));
    put(66 + n * 4, n ? '' : 'party wall', color, [...Array(6).fill(w.repeat(4)), '....', '2222']);
    put(67 + n * 4, n ? '' : 'wall', color, all(w.repeat(4)));
  });
  put(80, 'roof', 2, ['.1.1', '.1.1', '.1.1', '....', '1.1.', '1.1.', '1.1.', '....']);
  put(81, 'door', 6, ['1111', '1..1', '1111', '1..1', '1..1', '1.21', '1..1', '1111']);
  put(82, 'sub door', 7, ['1111', '1331', '1111', '1331', '1331', '1321', '1331', '1111']);
  put(83, 'done door', 5, ['1111', '1221', '1111', '1121', '1211', '1121', '1111', '1111']);
  put(84, 'glow', 7, ['2222', '1212', '1121', '1112', '1112', '1121', '1212', '2222']);
  put(85, 'love', 2, ['2222', '1212', '1112', '1112', '2122', '2222', '2222', '2222']);
  put(86, 'letterbox', 2, ['2222', '2112', '1111', '1221', '1111', '1111', '2..2', '2222']);
  put(87, 'bin', 6, ['2222', '2222', '1111', '1331', '1111', '1111', '....', '2222']);
  put(88, 'pave', 0, [...Array(7).fill('2222'), '2223']);
  put(89, 'fence', 0, ['2122', '1112', '2122', '2122', '1112', '2122', '2122', '1112']);
  put(90, 'awning', 2, ['1111', '1111', '1111', '1111', '2222', '2222', '2222', '2222']);
  put(91, 'lawn', 5, ['1111', '1111', '1121', '1111', '1111', '1.11', '1111', '1111']);
  put(92, 'bush', 5, ['1..1', '.11.', '1111', '1111', '1111', '.11.', '....', '1..1']);
  put(93, 'water', 6, ['1111', '1111', '1331', '1111', '1111', '1111', '1111', '1111'].map((r) => r.replace(/3/g, '2')));
  put(94, 'ripple', 6, ['1111', '1111', '1111', '1111', '1111', '1111', '1121', '1111']);
  put(95, 'dash', 1, ['111.....', '111.....', '111.....', '111.....', '111.....', '111.....', '........', '........'], false);
  put(96, 'side dash', 7, ['........', '........', '........', '1111....', '1111....', '........', '........', '........'], false);
  put(97, 'zebra', 1, ['........', '.111111.', '.111111.', '.111111.', '.111111.', '.111111.', '.111111.', '........'], false);
  put(98, 'crossing', 6, ['1111', '1111', '1111', '1111', '2222', '2222', '2222', '1111']);
  put(99, 'bike mark', 1, ['..111...', '..1.1...', '..111...', '...1....', '...1....', '..111...', '..1.1...', '..111...'], false);
  // 100-109: the left side's; the right side has the next one (n ^ 1)
  const pair = (n, name, color, rows, multi) => {
    put(n, name, color, rows, multi);
    put(n + 1, '', color, rows.map((r) => [...r].reverse().join('')), multi);
  };
  pair(100, 'kerb', 0, all('221.'));
  pair(102, 'lane', 1, all('.....11.'), false);
  const tree = (x, y) => {
    const d = Math.hypot(x - 7.5, y - 7);
    return d < 4 && x < 8 && y < 7 ? '1' : d < 7.4 ? ((x * 3 + y * 5) % 11 < 1 ? '.' : '1') : Math.hypot(x - 10, y - 10) < 6 ? '.' : '2';
  };
  const leaf = (x0, y0) => [...Array(8)].map((_, y) => [0, 1, 2, 3].map((x) => tree(x0 + x * 2 + 1, y0 + y)).join(''));
  put(104, 'tree', 5, leaf(0, 0));
  put(105, '', 5, leaf(8, 0));
  put(106, 'tree foot', 5, leaf(0, 8));
  put(107, '', 5, leaf(8, 8));
  pair(108, 'railing', 0, ['1122', '1122', '1122', '1122', '1112', '1112', '1122', '1122']);
  // The bars at the top and the bottom
  put(110, 'coin', 7, COIN, false);
  put(111, 'heart', 2, HEART, false);
  put(112, 'papers', 1, ['........', '111.111.', '1.1.1.1.', '111.111.', '1.1.1.1.', '111.111.', '........', '........'], false);
  put(113, 'homes', 2, ['........', '...1....', '..111...', '.11111..', '1111111.', '.11.11..', '.11.11..', '........'], false);
  put(114, 'way', 1, ['........', '........', '........', '11111111', '........', '........', '........', '........'], false);
  put(115, 'here', 1, ['........', '..111...', '.11111..', '1111111.', '.11111..', '..111...', '........', '........'], false);
  addLogoTiles(tiles, 116, 7);

  const map = { legend: { ' ': 32 }, rooms: [] };
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'ROUNDS', 2, 116);
  map.rooms.push(title);

  // Looking down on the traffic, everybody on the way up (or down: the picture after it)
  const at = (x, y, cx, cy, rx, ry) => Math.abs(x - cx) <= rx && Math.abs(y - cy) <= ry;
  const bike = paint((x, y) => {
    if (at(x, y, 12, 5, 7, 4)) return x > 6 && x < 18 && y > 1.6 && y < 8.4 && (y | 0) % 2 ? '3' : '1'; // the box, in stripes
    if (at(x, y, 12, 10, 9, 0.6) || at(x, y, 5, 6, 1, 2.5) || at(x, y, 19, 6, 1, 2.5)) return '2';
    if (Math.hypot(x - 12, y - 13) < 2.6) return '3'; // a white helmet
    if (Math.hypot((x - 12) / 1.5, y - 14.5) < 3.4) return '1';
    return at(x, y, 12, 19, 1, 2) ? '2' : '.';
  }, true);
  const cyclist = (up) => paint((x, y0) => {
    const y = up ? y0 : 21 - y0;
    if (Math.hypot(x - 12, y - 9) < 2.4) return '2';
    if (Math.hypot((x - 12) / 1.6, y - 11) < 3.2) return '1';
    return at(x, y, 12, 4, 1, 3) || at(x, y, 12, 17, 1, 3) ? '2' : at(x, y, 12, 7, 5, 0.6) ? '3' : '.';
  }, true);
  const auto = paint((x, y) => {
    if (!at(x, y, 12, 10.5, 8, 10)) return '.';
    if (at(x, y, 12, 6.5, 5, 1.6) || at(x, y, 12, 16.5, 5, 1.1)) return '2';
    if (at(x, y, 12, 11.5, 5, 2.5)) return at(x, y, 12, 11.5, 3, 1.5) ? '3' : '1';
    return (y < 1.6 || y > 19.6) && Math.abs(x - 12) > 4 ? '3' : '1';
  }, true);
  const across = paint((x, y) => {
    if (!at(x, y, 12, 10.5, 11, 6)) return '.';
    if (at(x, y, 18, 10.5, 1.5, 4) || at(x, y, 5, 10.5, 1, 4)) return '2';
    return at(x, y, 11, 10.5, 3, 2) ? '3' : '1';
  }, true);
  const bus = paint((x, y) => { // shown twice as tall
    if (!at(x, y, 12, 10.5, 10, 10.2)) return '.';
    if (at(x, y, 12, 1.5, 7, 0.6)) return '2';
    if (at(x, y, 12, 11, 5, 7)) return (y | 0) % 5 === 1 ? '2' : '3';
    return '1';
  }, true);
  const dog = paint((x, y) => (at(x, y, 12, 11, 3, 4) || at(x, y, 12, 5, 2, 2) ? '1' : at(x, y, 12, 17, 1, 2) || (at(x, y, 12, 11, 5, 5) && ((y | 0) === 7 || (y | 0) === 14)) ? '2' : '.'), true);
  const spray = (turn) => paint((x, y) => {
    const d = Math.hypot(x - 12, y - 10.5);
    return d < 2 ? '2' : d < 10 && (Math.floor(d) + turn) % 3 === 0 && Math.floor(Math.atan2(y - 10.5, x - 12) * 4) % 2 ? '1' : '.';
  }, true);
  const walker = paint((x, y) => (Math.hypot(x - 12, y - 9.5) < 2.6 ? '2' : Math.hypot((x - 12) / 1.8, y - 11) < 3 ? '1' : at(x, y, 9, 15, 1, 2) || at(x, y, 15, 7, 1, 2) ? '2' : '.'), true);
  const puddle = paint((x, y) => {
    const d = Math.hypot((x - 12) / 1.3, y - 10.5) + Math.sin(x) * 0.8;
    return d < 7.5 ? (d > 4 && d < 5 && x < 12 ? '3' : '1') : '.';
  }, true);
  const pigeons = paint((x, y) => ([[5, 5], [14, 4], [9, 10], [18, 11], [6, 16], [15, 17]].some(([px, py]) => at(x, y, px, py, 2, 1)) ? '1'
    : [[5, 3], [14, 2], [9, 8], [18, 9], [6, 14], [15, 15]].some(([px, py]) => at(x, y, px, py, 0.9, 0.6)) ? '3' : '.'), true);
  const stall = paint((x, y) => (at(x, y, 12, 10.5, 11, 9.5) ? (at(x, y, 12, 10.5, 9.5, 8.5) ? ((y | 0) % 6 < 3 ? '1' : '3') : '2') : '.'), true);
  const table = paint((x, y) => {
    const d = Math.hypot(x - 12, y - 10.5);
    return d < 1.5 ? '2' : d < 9 ? (Math.floor((Math.atan2(y - 10.5, x - 12) + 7) * 4 / Math.PI) % 2 ? '1' : '3') : '.';
  }, true);
  const boat = paint((x, y) => {
    const w = y < 7 ? 2 + y : 9;
    if (Math.abs(x - 12) > w || y > 19.5) return '.';
    return Math.abs(x - 12) > w - 2 || y > 18 ? '1' : at(x, y, 12, 13, 4, 3) ? '3' : '2';
  }, true);
  const paper = (wide) => paint((x, y) => (at(x, y, 12, 10.5, wide ? 5 : 2.5, wide ? 2.5 : 4.5) ? ((x + y | 0) % 4 === 0 ? '2' : '3') : '.'), true);

  return {
    sprites: {
      mc1: 0,
      mc2: 1,
      sprites: [
        mc('bike', 2, bike),
        hires('bike hi', 0, hiresOutline(bike)),
        mc('paper', 1, paper(true)),
        mc('paper 2', 1, paper(false)),
        mc('auto', 2, auto),
        mc('across', 5, across),
        mc('bus', 7, bus),
        mc('cyclist', 8, cyclist(true)),
        mc('cyclist down', 8, cyclist(false)),
        mc('dog', 9, dog),
        mc('spray', 14, spray(0)),
        mc('spray 2', 14, spray(1)),
        mc('walker', 10, walker),
        mc('puddle', 6, puddle),
        mc('pigeons', 12, pigeons),
        mc('stall', 2, stall),
        mc('table', 2, table),
        mc('boat', 9, boat),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'bell', wave: 'tri', a: 0, d: 7, s: 4, r: 4, pw: 8, pwm: 0, vib: 2, arp: [0, 0], slide: 0, drum: false },
        { name: 'bass', wave: 'pulse', a: 0, d: 6, s: 2, r: 2, pw: 5, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'throw', wave: 'noise', a: 0, d: 3, s: 0, r: 2, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'chime', wave: 'pulse', a: 0, d: 6, s: 5, r: 5, pw: 4, pwm: 3, vib: 0, arp: [4, 7], slide: 0, drum: false },
        { name: 'crash', wave: 'noise', a: 0, d: 9, s: 0, r: 5, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
      ],
      patterns: [
        // Copenhagen morning ride in G major
        { name: 'dawn lead', speed: 6, steps: [
          55, 0, 59, 62, 64, 0, 62, 59, 59, 0, 62, 59, 55, 0, -1, 55,
          60, 0, 64, 62, 60, 0, 59, 57, 62, 0, 0, 0, -1, 59, 60, 62,
        ].map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'dawn bass', speed: 6, steps: [31, 38, 31, 38, 28, 35, 28, 35, 36, 43, 36, 43, 38, 45, 38, 45].flatMap((n) => [note(n, 1), EMPTY]) },
        sfx('throw', 1, ['G-6 2 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('deliver', 2, ['G-5 3 ...', 'B-5 3 ...', 'D-6 3 ...', '=== . ...', EMPTY]),
        sfx('crash', 2, ['C-4 4 ...', EMPTY, EMPTY, '=== . ...', EMPTY]),
        { name: 'dawn shaker', speed: 6, steps: [...Array(16)].flatMap((_, i) => [i % 2 === 1 ? note(84, 2) : EMPTY, EMPTY]) },
        { name: 'dawn lead b', speed: 6, steps: [
          64, 0, 67, 64, 60, 0, 64, 67, 62, 0, 67, 62, 59, 0, 62, 0,
          60, 0, 64, 62, 60, 0, 57, 60, 62, 0, 66, 69, 67, 0, 66, 0,
        ].map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'dawn bass b', speed: 6, steps: [36, 43, 36, 43, 31, 38, 31, 38, 33, 40, 33, 40, 38, 45, 38, 45].flatMap((n) => [note(n, 1), EMPTY]) },
        // Mid-week upbeat Copenhagen rush in C major
        { name: 'rush lead', speed: 5, steps: [
          60, 0, 64, 67, 72, 0, 67, 64, 65, 0, 69, 67, 64, 0, -1, 0,
          62, 0, 65, 69, 67, 0, 64, 62, 60, 0, 64, 67, 60, 0, -1, 0,
        ].map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'rush bass', speed: 5, steps: [36, 43, 36, 43, 29, 36, 36, 43, 38, 45, 31, 38, 36, 43, 36, 43].flatMap((n) => [note(n, 1), EMPTY]) },
        // Weekend breezy D-major ride
        { name: 'sunday lead', speed: 6, steps: [
          62, 0, 66, 69, 74, 0, 69, 66, 67, 0, 71, 69, 66, 0, -1, 0,
          64, 0, 67, 71, 69, 0, 66, 64, 62, 0, 66, 69, 62, 0, -1, 0,
        ].map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'sunday bass', speed: 6, steps: [38, 45, 38, 45, 31, 38, 38, 45, 33, 40, 33, 40, 38, 45, 38, 45].flatMap((n) => [note(n, 1), EMPTY]) },
      ],
      songs: [
        { name: 'dawn', loop: 0, rows: [[0, 1, 5], [0, 1, 5], [6, 7, 5], [0, 1, 5]] },
        { name: 'rush', loop: 0, rows: [[8, 9, 5], [8, 9, 5], [6, 7, 5], [8, 9, 5]] },
        { name: 'sunday', loop: 0, rows: [[10, 11, 5], [10, 11, 5], [6, 7, 5], [10, 11, 5]] },
      ],
    },
  };
}

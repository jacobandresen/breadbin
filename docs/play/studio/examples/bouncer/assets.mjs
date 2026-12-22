// Bouncer assets - bricks, a bat, a ball and falling pickups.
import {
  newTileset, blankRoom, setCell, EMPTY, putText, addLogoTiles, putBigWord,
  mc, COIN, HEART,
} from '../_lib.mjs';

export function bouncerAssets() {
  const tiles = newTileset();
  tiles.colors = { border: 0, bg: 0, mc1: 14, mc2: 3 };
  tiles.flags = ['solid', 'brick', 'steel', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  // A brick is four cells. '3' its shine and '2' its body are the shared colours, which main.c changes on every row of
  // the wall; '1' its shade is the cell's own. The top line is the gap: the colours change in it.
  const put = (at, name, multi, color, flags, rows) => { tiles.tiles[at] = { name, multi, color, flags, rows }; };
  put(64, 'brick', true, 0, 3, ['....', '3333', '3222', '3222', '3222', '3222', '3222', '2111']);
  put(65, 'brick middle', true, 0, 3, ['....', '3333', '2222', '2222', '2222', '2222', '2222', '1111']);
  put(66, 'brick right', true, 0, 3, ['....', '333.', '221.', '221.', '221.', '221.', '221.', '111.']);
  put(67, 'crumb', true, 0, 0, ['....', '.3..', '...2', '22..', '.2.3', '....', '2..1', '.1..']);
  put(68, 'crumb small', true, 0, 0, ['....', '....', '.2..', '....', '...3', '....', '1...', '..2.']);
  // steel is white and black, plain hires; a crack runs through it after a hit
  const plate = (y, x) => (y === 1 || y === 7 || (x + y) % 2 ? '1' : '.');
  const steel = (right, crack) => [...Array(8)].map((_, y) => [...Array(8)].map((__, x) => (!y || (right && x > 5) || (crack && Math.abs(x - [0, 6, 5, 3, 4, 2, 1, 2][y]) < 1.5) ? '.' : plate(y, x))).join(''));
  put(69, 'steel', false, 1, 7, steel(false, false));
  put(70, 'steel right', false, 1, 7, steel(true, false));
  put(71, 'cracked', false, 1, 7, steel(false, true));
  // a bomb: black and yellow stripes
  const hazard = (right) => [...Array(8)].map((_, y) => [...Array(8)].map((__, x) => (!y || (right && x > 5) || (x + y) % 8 < 4 ? '.' : '1')).join(''));
  put(72, 'bomb', false, 7, 3, hazard(false));
  put(73, 'bomb right', false, 7, 3, hazard(true));

  put(91, 'line', false, 15, 1, ['11111111', ...Array(7).fill('........')]);
  put(92, 'coin', false, 7, 0, COIN);
  put(93, 'heart', false, 2, 0, HEART);

  // The floor: slabs of 4 x 4 cells with a diamond in the middle, lit by a lamp: 0 dark, 1 its edge, 2 its middle.
  const FLOOR = 96;
  const lit = (level, x, y) => (level ? y % 4 === 0 && (x + y / 2) % (level === 2 ? 2 : 4) === 0 : false);
  const slab = (level, cx, cy) => [...Array(8)].map((_, y) => [...Array(8)].map((__, x) => {
    const [px, py] = [cx * 8 + x, cy * 8 + y];
    if (Math.abs(px - 15.5) + Math.abs(py - 15.5) < 5) return '.';
    if (!px || !py) return !level && (px + py) % 8 === 0 ? '1' : '.';
    return px > 1 && py > 1 && px < 31 && py < 31 && lit(level, x, y) ? '1' : '.';
  }).join(''));
  const slabs = new Map();
  const floorTile = (level, cx, cy) => {
    const rows = slab(level, cx & 3, cy & 3);
    const key = rows.join();
    if (!slabs.has(key)) {
      put(FLOOR + slabs.size, `floor ${slabs.size}`, false, 6, 0, rows);
      slabs.set(key, FLOOR + slabs.size);
    }
    return slabs.get(key);
  };

  const map = { legend: { ' ': 32 }, rooms: [] };
  const court = (name) => {
    const room = blankRoom(map, name);
    for (let y = 1; y < 25; y++) {
      for (let x = 0; x < 40; x++) {
        const d = Math.hypot((x - 19.5) / 18.5, (y - 11.5) / 8.5);
        setCell(map, room, x, y, y === 1 ? 91 : floorTile(d < 0.62 ? 2 : d < 1 ? 1 : 0, x, y));
      }
    }
    map.rooms.push(room);
    return room;
  };
  court('court');
  addLogoTiles(tiles, 160, 3);
  const title = court('title');
  putBigWord(map, title, 'BOUNCER', 8, 160);
  ['LEFT RIGHT TO MOVE', 'DOUBLE TAP TO DASH'].forEach((s, i) => putText(map, title, 11, 17 + i, s));

  const ball = (rows) => [...rows.map((r) => r + '.......'), ...Array(21 - rows.length).fill('............')];
  const BALL = ['.113.', '11133', '11333', '13331', '33311', '33311', '33111', '33111', '.111.'];
  // a slab of light: white on top, blue below, its ends dark
  const bat = (left, right) => ball([]).map((r, y) => (y < 2 || y > 6 ? r : [...r].map((_, x) => {
    const end = (left && x === 0) || (right && x === 11);
    return y === 2 ? (end ? '.' : '3') : end || y > 4 ? '2' : '1';
  }).join('')));
  // a pill with a white sign on it
  const capsule = (name, colour, sign) => mc(`pickup ${name}`, colour, ball([]).map((_, y) => (y < 1 || y > 9 ? '............' : [...Array(12)].map((__, x) => {
    if (x > 10 || Math.hypot(Math.max(0, 3 - x, x - 7) * 1.4, y - 5) > 4.6) return '.';
    if (sign[y - 3]?.[x - 2] === '3') return '3';
    return y > 7 ? '2' : '1';
  }).join(''))));

  return {
    sprites: {
      mc1: 6,
      mc2: 1,
      sprites: [
        mc('bat l', 14, bat(true, false)), mc('bat m', 14, bat(false, false)), mc('bat r', 14, bat(false, true)),
        mc('ball', 2, ball(BALL)), mc('ball turned', 2, ball([...BALL].reverse())),
        capsule('w', 5, ['.3...3.', '3333333', '.3...3.']),
        capsule('n', 2, ['3.3.3.3', '.33.33.', '3.3.3.3']),
        capsule('s', 3, ['.3...3.', '..3.3..', '...3...']),
        capsule('m', 4, ['.......', '3..3..3', '.......', '.......']),
        capsule('f', 8, ['...3...', '..33...', '..333..', '...3...']),
        capsule('l', 10, ['.33.33.', '.33333.', '..333..', '...3...']),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'lead', wave: 'pulse', a: 0, d: 8, s: 6, r: 4, pw: 5, pwm: 3, vib: 2, arp: [0, 0], slide: 0, drum: false },
        { name: 'bass', wave: 'saw', a: 0, d: 6, s: 3, r: 2, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'kick', wave: 'tri', a: 0, d: 7, s: 0, r: 0, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -40, drum: true },
        { name: 'ping', wave: 'tri', a: 0, d: 6, s: 0, r: 4, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'thud', wave: 'noise', a: 0, d: 4, s: 0, r: 3, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'chime', wave: 'pulse', a: 0, d: 6, s: 6, r: 6, pw: 4, pwm: 3, vib: 0, arp: [4, 7], slide: 0, drum: false },
      ],
      patterns: [
        { name: 'march lead', speed: 6, steps: ['C-5 0 ...', 'C-6 0 ...', 'G-5 0 ...', EMPTY, 'E-5 0 ...', EMPTY, 'G-5 0 ...', EMPTY,
          'F-5 0 ...', EMPTY, 'E-5 0 ...', EMPTY, 'D-5 0 ...', EMPTY, '=== . ...', EMPTY,
          'B-4 0 ...', 'B-5 0 ...', 'G-5 0 ...', EMPTY, 'D-5 0 ...', EMPTY, 'F-5 0 ...', EMPTY,
          'E-5 0 ...', EMPTY, 'D-5 0 ...', EMPTY, 'C-5 0 ...', EMPTY, '=== . ...', EMPTY] },
        { name: 'march bass', speed: 6, steps: ['C-3 1 ...', EMPTY, 'C-4 1 ...', EMPTY, 'G-3 1 ...', EMPTY, 'C-4 1 ...', EMPTY,
          'F-2 1 ...', EMPTY, 'F-3 1 ...', EMPTY, 'G-2 1 ...', EMPTY, 'G-3 1 ...', EMPTY,
          'G-2 1 ...', EMPTY, 'G-3 1 ...', EMPTY, 'D-3 1 ...', EMPTY, 'G-3 1 ...', EMPTY,
          'C-3 1 ...', EMPTY, 'C-4 1 ...', EMPTY, 'G-3 1 ...', EMPTY, 'C-4 1 ...', EMPTY] },
        { name: 'march drums', speed: 6, steps: [...Array(8)].flatMap(() => ['C-3 2 ...', EMPTY, 'C-7 4 ...', EMPTY]) },
        { name: 'bat', speed: 1, steps: ['C-5 3 ...', EMPTY, EMPTY, '=== . ...', EMPTY, EMPTY] },
        { name: 'brick', speed: 1, steps: ['G-5 3 ...', EMPTY, '=== . ...', EMPTY, EMPTY] },
        { name: 'steel', speed: 1, steps: ['C-4 4 ...', EMPTY, EMPTY, '=== . ...', EMPTY] },
        { name: 'bomb', speed: 1, steps: ['C-3 4 ...', EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, '=== . ...', EMPTY] },
        { name: 'pickup', speed: 2, steps: ['C-5 5 ...', 'E-5 5 ...', 'G-5 5 ...', 'C-6 5 ...', '=== . ...', EMPTY] },
        { name: 'lost', speed: 2, steps: ['G-4 3 D18', ...Array(16).fill(EMPTY), '=== . ...', EMPTY] },
        { name: 'clear', speed: 5, steps: ['C-5 5 ...', 'E-5 5 ...', 'G-5 5 ...', 'C-6 5 ...', EMPTY, EMPTY, '=== . ...', EMPTY] },
        { name: 'march lead b', speed: 6, steps: ['A-5 0 ...', EMPTY, 'G-5 0 ...', EMPTY, 'F-5 0 ...', EMPTY, 'E-5 0 ...', EMPTY,
          'D-5 0 ...', EMPTY, 'E-5 0 ...', 'F-5 0 ...', 'G-5 0 ...', EMPTY, '=== . ...', EMPTY,
          'G-5 0 ...', EMPTY, 'F-5 0 ...', EMPTY, 'E-5 0 ...', EMPTY, 'D-5 0 ...', EMPTY,
          'C-5 0 ...', EMPTY, 'D-5 0 ...', 'E-5 0 ...', 'F-5 0 ...', EMPTY, '=== . ...', EMPTY] },
        { name: 'march bass b', speed: 6, steps: ['F-2 1 ...', EMPTY, 'F-3 1 ...', EMPTY, 'C-3 1 ...', EMPTY, 'F-3 1 ...', EMPTY,
          'G-2 1 ...', EMPTY, 'G-3 1 ...', EMPTY, 'D-3 1 ...', EMPTY, 'G-3 1 ...', EMPTY,
          'C-3 1 ...', EMPTY, 'G-2 1 ...', EMPTY, 'C-3 1 ...', EMPTY, 'G-2 1 ...', EMPTY,
          'A-2 1 ...', EMPTY, 'E-3 1 ...', EMPTY, 'F-2 1 ...', EMPTY, 'G-2 1 ...', EMPTY] },
        /* Song 2: G major synth-pop (levels 2, 5, 8...) */
        { name: 'pop lead', speed: 6, steps: ['G-5 0 ...', EMPTY, 'B-5 0 ...', 'D-6 0 ...', 'B-5 0 ...', EMPTY, 'A-5 0 ...', EMPTY,
          'G-5 0 ...', 'A-5 0 ...', 'B-5 0 ...', EMPTY, 'A-5 0 ...', EMPTY, '=== . ...', EMPTY,
          'E-5 0 ...', EMPTY, 'G-5 0 ...', 'B-5 0 ...', 'A-5 0 ...', EMPTY, 'G-5 0 ...', EMPTY,
          'F#5 0 ...', EMPTY, 'A-5 0 ...', EMPTY, 'G-5 0 ...', EMPTY, '=== . ...', EMPTY] },
        { name: 'pop bass', speed: 6, steps: ['G-2 1 ...', EMPTY, 'G-3 1 ...', EMPTY, 'D-3 1 ...', EMPTY, 'G-3 1 ...', EMPTY,
          'C-3 1 ...', EMPTY, 'C-4 1 ...', EMPTY, 'D-3 1 ...', EMPTY, 'D-4 1 ...', EMPTY,
          'E-2 1 ...', EMPTY, 'E-3 1 ...', EMPTY, 'C-3 1 ...', EMPTY, 'C-4 1 ...', EMPTY,
          'D-2 1 ...', EMPTY, 'D-3 1 ...', EMPTY, 'G-2 1 ...', EMPTY, 'G-3 1 ...', EMPTY] },
        /* Song 3: F major groove (levels 3, 6, 9...) */
        { name: 'groove lead', speed: 6, steps: ['F-5 0 ...', EMPTY, 'A-5 0 ...', EMPTY, 'C-6 0 ...', 'A-5 0 ...', 'G-5 0 ...', EMPTY,
          'A-5 0 ...', EMPTY, 'G-5 0 ...', EMPTY, 'F-5 0 ...', EMPTY, '=== . ...', EMPTY,
          'D-5 0 ...', EMPTY, 'F-5 0 ...', EMPTY, 'A-5 0 ...', 'G-5 0 ...', 'F-5 0 ...', EMPTY,
          'E-5 0 ...', EMPTY, 'G-5 0 ...', EMPTY, 'F-5 0 ...', EMPTY, '=== . ...', EMPTY] },
        { name: 'groove bass', speed: 6, steps: ['F-2 1 ...', EMPTY, 'F-3 1 ...', EMPTY, 'C-3 1 ...', EMPTY, 'F-3 1 ...', EMPTY,
          'A#2 1 ...', EMPTY, 'A#3 1 ...', EMPTY, 'C-3 1 ...', EMPTY, 'C-4 1 ...', EMPTY,
          'D-2 1 ...', EMPTY, 'D-3 1 ...', EMPTY, 'A#2 1 ...', EMPTY, 'A#3 1 ...', EMPTY,
          'C-2 1 ...', EMPTY, 'C-3 1 ...', EMPTY, 'F-2 1 ...', EMPTY, 'F-3 1 ...', EMPTY] },
      ],
      songs: [
        { name: 'march', loop: 0, rows: [[0, 1, 2], [0, 1, 2], [10, 11, 2], [0, 1, 2]] },
        { name: 'pop', loop: 0, rows: [[12, 13, 2], [12, 13, 2], [10, 11, 2], [12, 13, 2]] },
        { name: 'groove', loop: 0, rows: [[14, 15, 2], [14, 15, 2], [10, 11, 2], [14, 15, 2]] },
      ],
    },
  };
}

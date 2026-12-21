// Bouncer assets - bricks, a bat, a ball and falling pickups.
import {
  newTileset, blankRoom, setCell, EMPTY, glyph,
  mc, paint,
} from '../_lib.mjs';

export function bouncerAssets() {
  const tiles = newTileset();
  tiles.colors = { border: 0, bg: 0, mc1: 11, mc2: 1 };
  tiles.flags = ['solid', 'brick', 'steel', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  // Three-tile glossy segmented arcade brick with soft top shine, bottom shade, and crisp right gap
  const LEFT = ['1333', '3111', '1111', '1111', '1111', '1111', '2222', '....'];
  const MID = ['3333', '1111', '1111', '1111', '1111', '1111', '2222', '....'];
  const RIGHT = ['331.', '111.', '111.', '111.', '111.', '111.', '222.', '....'];
  const brickTiles = (at, name, color, flags, parts) => ['', ' middle', ' right'].forEach((part, k) => {
    tiles.tiles[at + k] = { name: name + part, multi: true, color, flags, rows: parts[k] };
  });

  const colours = [['red', 2], ['yellow', 7], ['green', 5], ['cyan', 3], ['blue', 6], ['purple', 4]];
  colours.forEach(([name, color], i) => brickTiles(64 + i * 3, `${name} brick`, color, 3, [LEFT, MID, RIGHT]));

  const swap = (rows, a, b) => rows.map((r) => r.replaceAll(a, b));
  const steel = [LEFT, MID, RIGHT].map((r) => swap(r, '1', '3'));
  brickTiles(82, 'steel', 1, 7, steel);
  brickTiles(85, 'cracked', 1, 7, [steel[0], ['3323', '3233', '3323', '3332', '3323', '3233', '2222', '....'], steel[2]]);
  brickTiles(88, 'bomb', 7, 3, [LEFT, ['3333', '1221', '2222', '2222', '2222', '1221', '2222', '....'], RIGHT]);

  // Sleek thin dark-purple top bar & subtle 1px side rail
  tiles.tiles[91] = { name: 'frame', multi: false, color: 4, flags: 1, rows: ['........', '........', '........', '11111111', '........', '........', '........', '........'] };
  tiles.tiles[94] = { name: 'rail l', multi: false, color: 6, flags: 1, rows: ['......1.', '......1.', '......1.', '......1.', '......1.', '......1.', '......1.', '......1.'] };
  tiles.tiles[95] = { name: 'rail r', multi: false, color: 6, flags: 1, rows: ['.1......', '.1......', '.1......', '.1......', '.1......', '.1......', '.1......', '.1......'] };
  tiles.tiles[92] = {
    name: 'coin', multi: false, color: 7, flags: 0,
    rows: ['........', '..1111..', '.11..11.', '.11.111.', '.111.11.', '.11..11.', '..1111..', '........'],
  };
  tiles.tiles[93] = {
    name: 'heart', multi: false, color: 2, flags: 0,
    rows: ['........', '.11..11.', '11111111', '11111111', '11111111', '.111111.', '..1111..', '...11...'],
  };

  const map = { legend: { ' ': 32 }, rooms: [] };
  const room = blankRoom(map, 'court');
  for (let x = 2; x < 38; x++) setCell(map, room, x, 1, 91);
  for (let y = 2; y < 25; y++) (setCell(map, room, 2, y, 94), setCell(map, room, 37, y, 95));
  map.rooms.push(room);

  const ball = paint((x, y) => {
    const d = Math.hypot(x - 4, y - 4);
    if (Math.hypot(x - 3, y - 2.8) < 1.1) return '3';
    if (d < 3.2) return '1';
    if (d < 4.1) return '2';
    return '.';
  }, true);
  const bat = (left, right) => paint((x, y) => {
    if (y < 2 || y > 7) return '.';
    if (y < 3) return '3';
    if (y > 6) return '2';
    return (left && x < 3) || (right && x > 20) ? '2' : '1';
  }, true);
  const capsule = (letter, colour) => {
    const g = glyph(letter.charCodeAt(0) - 64);
    return mc(`pickup ${letter.toLowerCase()}`, colour, paint((x, y) => {
      if (y < 1 || y > 10 || x > 21) return '.';
      const gx = Math.floor((x - 7) / 1.4);
      const gy = Math.floor(y - 1.5);
      if (gx >= 0 && gx < 8 && gy >= 0 && gy < 8 && g[gy]?.[gx + 1] === '1' && y > 2 && y < 9) return '3';
      if (y < 2 || y > 9) return '2';
      return '1';
    }, true));
  };

  return {
    sprites: {
      mc1: 0,
      mc2: 1,
      sprites: [
        mc('bat l', 14, bat(true, false)), mc('bat m', 14, bat(false, false)), mc('bat r', 14, bat(false, true)),
        mc('ball', 7, ball),
        capsule('W', 5), capsule('N', 2), capsule('S', 3), capsule('M', 4), capsule('F', 8), capsule('L', 13),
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

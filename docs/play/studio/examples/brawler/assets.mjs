// Brawler assets - 1-on-1 martial arts fighter (1P ladder, 2P versus, training).
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, hires, paint, putText, addLogoTiles, putBigWord, note, sfx, COIN, glyph, scene,
} from '../_lib.mjs';

export function brawlerAssets() {
  const tiles = newTileset();
  tiles.colors = { border: 0, bg: 4, mc1: 0, mc2: 10 };
  tiles.flags = ['solid', 'flag1', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  const put = (n, name, color, rows) => { tiles.tiles[n] = { name, multi: false, color, flags: 0, rows }; };
  put(64, 'hp', 7, ['11111111', '........', '11111111', '11111111', '11111111', '11111111', '11111111', '........']);
  put(65, 'hp empty', 2, ['11111111', '........', '11111111', '11111111', '11111111', '11111111', '11111111', '........']);
  put(66, 'coin', 7, COIN);
  put(67, 'won', 7, ['........', '..1111..', '.111111.', '.111111.', '.111111.', '.111111.', '..1111..', '........']);
  put(68, 'to win', 0, ['........', '..1111..', '.111111.', '.111111.', '.111111.', '.111111.', '..1111..', '........']);
  // 69-76: the two fighters' faces, which main.c puts there
  for (let n = 69; n < 77; n++) tiles.tiles[n] = { name: n === 69 ? 'face' : '', multi: true, color: 2, flags: 0, rows: Array(8).fill('....') };
  // 96-115: the clock's digits, two tiles high
  for (let d = 0; d < 10; d++) {
    const g = glyph(48 + d);
    for (const half of [0, 1]) put(96 + d * 2 + half, d + half ? '' : 'digit', 1, [...Array(8)].map((_, y) => g[half * 4 + (y >> 1)]));
  }
  addLogoTiles(tiles, 80, 7);

  const map = { legend: { ' ': 32 }, rooms: [] };
  const deck = (x, y) => { // planks from y 152 on, wider towards the front
    if (y === 152) return 1;
    const lines = [156, 162, 170, 180, 191];
    const row = lines.findIndex((l) => y < l), top = row < 0 ? 191 : lines[row - 1] ?? 152;
    if (lines.includes(y)) return 0;
    if (y > top + 1 && y < top + 4 && x % 80 === (row * 37 + 80) % 80) return 0; // a joint
    return y < 176 ? 8 : 9;
  };

  // THE DOCKS at sunset: the sky in bands, cranes, the sun behind the town and a ship, a crowd along the quay, more
  // people in front of the water, and the deck. main.c gives other stages other skies.
  const arena = blankRoom(map, 'arena');
  const SKY = [{ y: 4, bg: 4, mc1: 0, mc2: 2 }, { y: 6, bg: 2, mc1: 0, mc2: 4 }, { y: 9, bg: 10, mc1: 0, mc2: 2 }, { y: 12, bg: 10, mc1: 0, mc2: 9 },
    { y: 14, bg: 2, mc1: 0, mc2: 10 }, { y: 15, bg: 6, mc1: 0, mc2: 10 }, { y: 17, bg: 9, mc1: 0, mc2: 10 }, { y: 19, bg: 8, mc1: 0, mc2: 9 }, { y: 22, bg: 9, mc1: 0, mc2: 8 }];
  // Everything stands on the tiles' grid, so that what repeats takes no tiles of its own.
  const crane = (x, y, foot, top, way) => { // a mast in tile column `foot` with its arm at `top`
    const u = x - foot, v = y - top, a = u * way + (way < 0 ? 7 : 0);
    if (y > 95) return false;
    if (u > 0 && u < 7 && v >= 0) return u === 1 || u === 6 || Math.abs((v & 7) - u) < 1;
    if (a >= -16 && a < 48 && v >= 0 && v < 5) return v === 0 || v === 4 || (x & 3) === v % 4;
    if (v < 0 && v >= -8) return (u === 3 || u === 4) || (a > 3 && a < 28 && Math.abs(v + 8 - (a - 3) / 3) < 0.6) || (a < 4 && a > -14 && Math.abs(v + 8 - (3 - a) / 2) < 0.6);
    return (a === 35 && v > 0 && v < 16) || (a > 32 && a < 39 && v >= 16 && v < 21);
  };
  const TOWN = [[0, 24, 88], [24, 16, 84], [48, 32, 80], [88, 16, 88], [120, 24, 80], [288, 16, 80], [304, 16, 88]];
  // People watching from behind: hair, skin, and a shirt of any colour (S); some cheer.
  const WATCH = [
    ['........', '..00....', '.0000...', '.0999...', '..99....', '.SSSSS..', 'SSSSSSS.', 'SSSSSSS.', '9SSSSS9.', '9SSSSS9.', '9SSSSS9.'],
    ['9.....9.', '9.00..9.', '9.0000.9', '9.9999.9', 'S..99..S', 'SSSSSSSS', '.SSSSSS.', '.SSSSSS.', '.SSSSSS.', '.SSSSSS.', '.SSSSSS.'],
    ['........', '........', '...00...', '..0000..', '..9999..', '...99...', '..SSSS..', '.SSSSSS.', '.SSSSSS.', '.SSSSSS.', '.SSSSSS.'],
  ];
  // People in front, 8 double-wide pixels across: a hat (H), skin (a), a shirt (S) and trousers (T).
  const FRONT = [
    ['..HHHH..', '..HHHHH.', '..0aaa..', '..0aa0..', '...aa...', '..SSSS..', '.SSSSSS.', '0SSSSSS0', '0SaaSSS0', '0SSaaaS0', '.0SSSS0.', '.0SSSS0.', '..0000..', '..TTTT..', '..TTTT..', '..TTTT..', '..T00T..', '..T00T..', '..T00T..', '..T00T..', '.000000.'],
    ['a.0000.a', 'a.0000.a', 'S0aaaa0S', 'S.0aa0.S', 'SS.aa.SS', '.SSSSSS.', '..SSSS..', '.0SSSS0.', '.0SSSS0.', '.0SSSS0.', '.0SSSS0.', '..SSSS..', '..0000..', '..TTTT..', '..TTTT..', '..TTTT..', '..T00T..', '..T00T..', '..T00T..', '..T00T..', '.000000.'],
  ];
  const PEOPLE = [[8, 0, 6, 2, 6], [32, 1, 0, 5, 6], [56, 0, 2, 7, 6], [96, 0, 6, 2, 6], [136, 1, 0, 5, 6], [176, 0, 6, 2, 6], [216, 0, 2, 7, 6], [248, 0, 6, 2, 6], [272, 1, 0, 5, 6], [296, 0, 2, 7, 6]];
  scene(tiles, map, arena, 116, SKY, (x, y) => {
    if (y >= 152) return deck(x, y);
    if (y >= 112) { // the quay's edge, the water, the pier's side; the people before them
      for (const [px, kind, hat, shirt, trousers] of PEOPLE) {
        const u = (x - px) >> 1, v = (y - 110) >> 1;
        const c = FRONT[kind][v]?.[u] ?? '.';
        if (c !== '.') return c === 'H' ? hat : c === 'S' ? shirt : c === 'T' ? (y < 136 ? 0 : trousers) : c === 'a' ? 10 : 0;
      }
      if (y < 120) return y === 112 || y === 119 ? 0 : 2;
      if (y < 136) return (y === 124 && x % 16 < 9) || (y === 130 && (x + 8) % 16 < 7) ? 3 : 6;
      return y === 136 || y === 143 || (y === 151) || (x % 24 === 0) ? 0 : 9;
    }
    if (y >= 96) {
      const k = (x >> 3) % 10, c = WATCH[[0, 2, 1, 0, 2, 0, 1, 2, 0, 1][k]][y - 101 + (k % 3)]?.[x & 7] ?? '.';
      if (y > 100 && c !== '.') return c === 'S' ? [2, 6, 5, 4, 2, 7, 6, 5, 0, 4][k] : +c;
      if (y > 109) return 0;
            return 10;
    }
    if (crane(x, y, 24, 40, 1) || crane(x, y, 112, 56, 1) || crane(x, y, 304, 48, -1)) return 0;
    if (y >= 72) {
      if (x >= 176 && x < 208 && y >= 80 && y < 88) return y > 81 && y < 85 && x % 8 > 2 && x % 8 < 7 ? 7 : 4; // the ship
      if (x >= 200 && x < 206 && y >= 68 && y < 80) return y > 71 && y < 75 ? 2 : 0;
      if (x >= 208 && x < 248 && y >= 80 && y < 88) return x % 4 === 0 ? 0 : [2, 5, 7, 2, 5][(x - 208) >> 3];
      if (x >= 152 && x < 256 && y >= 88) return 4;
      for (const [tx, w, top] of TOWN) if (x >= tx && x < tx + w && y >= top && (y > top + 2 || x % 4 < 2)) return y > top + 3 && y % 8 > 3 && y % 8 < 7 && x % 8 > 2 && x % 8 < 5 && (x >> 3) % 2 ? 7 : 2;
    }
    if (Math.hypot(x - 263.5, y - 79.5) < 24) return 7;
    if (y >= 72) return y < 80 && y % 2 === 0 && y < 78 ? 2 : 10;
    if (y >= 48) return y < 54 && y % 2 === 0 ? 4 : y > 65 && y % 2 === 0 && y > 66 ? 10 : 2;
    return y > 41 && y % 2 === 0 ? 2 : 4;
  });
  map.rooms.push(arena);

    // The title: the same place, with room for the menu.
  const title = { ...arena, name: 'title', rows: [...arena.rows] };
  for (let y = 14; y < 19; y++) for (let x = 9; x < 31; x++) setCell(map, title, x, y, 32);
  putBigWord(map, title, 'BRAWLER', 5, 80);
  map.rooms.push(title);

  // The pictures a fighter takes come from src/poses.h: these images are where they go, two sets for each.
  const none = (n) => Array(21).fill('.'.repeat(n));
  const fighter = (n) => [hires(`p${n} over`, 0, none(24)), hires(`p${n} over 2`, 0, none(24)), mc(`p${n} under`, 1, none(12)), mc(`p${n} under 2`, 1, none(12))];
  const fireball = (turn) => paint((x, y) => {
    const d = Math.hypot(x - 14, y - 10.5), a = Math.atan2(y - 10.5, x - 14);
    if (d < 4) return '1';
    if (d < 6.5) return '3';
    return d < 9 && Math.cos(a * 5 + turn * Math.PI) > 0.2 ? '1' : x < 10 && Math.abs(y - 10.5) < x / 3 && Math.floor(y) % 2 === turn ? '1' : '.';
  }, true);
  const star = (turn) => paint((x, y) => {
    const d = Math.hypot(x - 12, y - 10.5), a = Math.atan2(y - 10.5, x - 12);
    const r = 6 + 4.5 * Math.cos(a * 8 + turn * Math.PI);
    return d < r * 0.45 ? '3' : d < r * 0.75 ? '1' : d < r ? '2' : '.';
  }, true);
  const barrel = paint((x, y) => {
    const w = 7.5 + 1.6 * Math.cos((y - 10.5) / 5);
    if (y < 2 || y > 20 || Math.abs(x - 12) > w) return '.';
    if (Math.floor(y) === 5 || Math.floor(y) === 16) return '2';
    return Math.abs(x - 12) > w - 2 ? '2' : (x + 1) % 8 < 2 ? '3' : '1';
  }, true);
  const apple = paint((x, y) => {
    if (y > 12 && y < 15 && Math.abs(x - 14) < 2) return '1';
    const d = Math.min(Math.hypot(x - 10, y - 17), Math.hypot(x - 14, y - 17));
    return d < 3.6 ? (x < 10 && y < 17 ? '3' : '2') : '.';
  }, true);

  // Energetic arcade fighting riff (A-minor)
  const mel = [57, 57, 60, 62, 64, 62, 60, 57, 55, 55, 57, 60, 62, 60, 57, 55];
  const bas = [33, 33, 45, 33, 33, 33, 45, 33, 31, 31, 43, 31, 29, 29, 41, 31];
  const leadSteps = mel.flatMap((n) => [note(n, 0), EMPTY]);
  const bassSteps = bas.flatMap((n) => [note(n, 1), EMPTY]);
  const drumSteps = [...Array(16)].flatMap((_, i) => [i % 4 === 0 ? note(36, 2) : (i % 4 === 2 ? note(60, 3) : EMPTY), EMPTY]);

  return {
    sprites: {
      mc1: 2,
      mc2: 10, // skin
      sprites: [
        ...fighter('1'), ...fighter('1b'), ...fighter('2'), ...fighter('2b'),
        mc('fireball', 7, fireball(0), true),
        mc('fireball 2', 7, fireball(1), true),
        mc('star', 7, star(0)),
        mc('star 2', 7, star(1)),
        mc('barrel', 8, barrel),
        mc('apple', 5, apple),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'guitar', wave: 'saw', a: 0, d: 8, s: 6, r: 4, pw: 6, pwm: 2, vib: 2, arp: [0, 0], slide: 0, drum: false },
        { name: 'bass', wave: 'pulse', a: 0, d: 6, s: 3, r: 2, pw: 4, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'kick', wave: 'tri', a: 0, d: 7, s: 0, r: 0, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -40, drum: true },
        { name: 'snare', wave: 'noise', a: 0, d: 6, s: 0, r: 4, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'hit', wave: 'noise', a: 0, d: 7, s: 0, r: 4, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'hadou', wave: 'pulse', a: 0, d: 8, s: 4, r: 4, pw: 4, pwm: 4, vib: 4, arp: [0, 0], slide: 20, drum: false },
        { name: 'ko', wave: 'saw', a: 0, d: 12, s: 4, r: 8, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -20, drum: false },
      ],
      patterns: [
        { name: 'fight lead', speed: 5, steps: leadSteps },
        { name: 'fight bass', speed: 5, steps: bassSteps },
        { name: 'fight drums', speed: 5, steps: drumSteps },
        sfx('hit', 1, ['C-4 4 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('block', 1, ['C-6 1 ...', '=== . ...', EMPTY]),
        sfx('spec', 2, ['C-4 5 ...', 'E-4 5 ...', 'G-4 5 ...', '=== . ...', EMPTY]),
        sfx('ko', 3, ['G-3 6 ...', 'E-3 6 ...', 'C-3 6 ...', '=== . ...', EMPTY]),
        { name: 'fight lead b', speed: 5, steps: [64, 64, 67, 64, 62, 60, 62, 64, 60, 60, 62, 60, 57, 55, 57, 60].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'fight bass b', speed: 5, steps: [29, 41, 29, 41, 31, 43, 31, 43, 33, 45, 33, 45, 31, 43, 28, 40].flatMap((n) => [note(n, 1), EMPTY]) },
        /* Stage theme 2: E-minor pentatonic dojo groove */
        { name: 'dojo lead', speed: 5, steps: [64, 67, 71, 67, 74, 71, 67, 64, 62, 64, 67, 64, 62, 59, 64, 64].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'dojo bass', speed: 5, steps: [28, 40, 28, 40, 31, 43, 31, 43, 26, 38, 26, 38, 23, 35, 28, 40].flatMap((n) => [note(n, 1), EMPTY]) },
        /* Stage theme 3: A-minor temple boss clash */
        { name: 'temple lead', speed: 4, steps: [69, 72, 76, 72, 77, 76, 72, 69, 68, 71, 76, 71, 69, 68, 69, 69].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'temple bass', speed: 4, steps: [33, 45, 33, 45, 29, 41, 29, 41, 28, 40, 28, 40, 33, 45, 33, 45].flatMap((n) => [note(n, 1), EMPTY]) },
      ],
      songs: [
        { name: 'fight', loop: 0, rows: [[0, 1, 2], [0, 1, 2], [7, 8, 2], [0, 1, 2]] },
        { name: 'dojo', loop: 0, rows: [[9, 10, 2], [9, 10, 2], [7, 8, 2], [9, 10, 2]] },
        { name: 'temple', loop: 0, rows: [[11, 12, 2], [11, 12, 2], [9, 10, 2], [11, 12, 2]] },
      ],
    },
  };
}

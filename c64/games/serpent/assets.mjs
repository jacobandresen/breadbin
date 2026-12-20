// Serpent assets - a snake in a sunny meadow, after blip's Serpent.
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, paint, BLOCK, putText, addLogoTiles, putBigWord, note, sfx,
} from '../_lib.mjs';

export function serpentAssets() {
  const tiles = newTileset();
  // Sunny green meadow palette matching Rust Serpent:
  // row 0 = black HUD via raster split; rows 1..24 = bright light-green lawn (bg=13)!
  tiles.colors = { border: 5, bg: 0, mc1: 0, mc2: 1 };
  tiles.flags = ['solid', 'wall', 'body', 'food', 'flag4', 'flag5', 'flag6', 'flag7'];

  // 64: crisp 320x200 hi-res leafy dark-green forest hedge border
  tiles.tiles[64] = {
    name: 'hedge', multi: false, color: 5, flags: 3,
    rows: [
      '.111111.',
      '11.11.11',
      '11111111',
      '1.1111.1',
      '11111111',
      '11.11.11',
      '11111111',
      '.111111.',
    ],
  };
  // 65: crisp 320x200 hi-res faceted meadow boulder
  tiles.tiles[65] = {
    name: 'rock', multi: false, color: 11, flags: 3,
    rows: [
      '..1111..',
      '.11..11.',
      '11.11111',
      '11111111',
      '11111111',
      '11111111',
      '.111111.',
      '..1111..',
    ],
  };
  // 66: emerald snake head with bright eyes (hires dark green on light-green lawn!)
  tiles.tiles[66] = {
    name: 'head', multi: false, color: 5, flags: 5,
    rows: ['.111111.', '11111111', '11.11.11', '11111111', '11111111', '11111111', '.111111.', '........'],
  };
  // 67: emerald snake body (hires green on light-green lawn!)
  tiles.tiles[67] = {
    name: 'body', multi: false, color: 5, flags: 5,
    rows: ['.111111.', '11111111', '11111111', '11111111', '11111111', '11111111', '.111111.', '........'],
  };
  // 68: red apple (hires red on light-green lawn!)
  tiles.tiles[68] = {
    name: 'apple', multi: false, color: 2, flags: 8,
    rows: ['....11..', '...1....', '.111111.', '11.11111', '11111111', '11111111', '.111111.', '..1111..'],
  };
  // 69: checkerboard darker-green lawn patch (subtle dither for sunny meadow depth!)
  tiles.tiles[69] = {
    name: 'grass', multi: false, color: 5, flags: 0,
    rows: ['1.1.1.1.', '.1.1.1.1', '1.1.1.1.', '.1.1.1.1', '1.1.1.1.', '.1.1.1.1', '1.1.1.1.', '.1.1.1.1'],
  };
  // 70: tiny white meadow wildflower
  tiles.tiles[70] = {
    name: 'flower', multi: false, color: 1, flags: 0,
    rows: ['........', '........', '...1....', '..1.1...', '...1....', '........', '........', '........'],
  };
  addLogoTiles(tiles, 80, 13);

  const map = { legend: { ' ': 32 }, rooms: [] };

  // Title room
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'SERPENT', 3, 80);
  putText(map, title, 9, 9, 'EAT APPLES  GROW LONG');
  putText(map, title, 5, 12, 'CATCH THE GOLDEN MOUSE FOR 50');
  putText(map, title, 5, 14, 'GRAB SHEARS TO TRIM YOUR TAIL');
  putText(map, title, 7, 16, 'EAT FAST FOR UP TO X5 STREAK');
  for (let x = 0; x < COLS; x++) {
    setCell(map, title, x, 1, 64);
    setCell(map, title, x, 24, 64);
  }
  map.rooms.push(title);

  // Meadow arena (rows 1..24 framed by hedge)
  const meadow = blankRoom(map, 'meadow');
  for (let x = 0; x < COLS; x++) {
    setCell(map, meadow, x, 1, 64);
    setCell(map, meadow, x, 24, 64);
  }
  for (let y = 1; y < 25; y++) {
    setCell(map, meadow, 0, y, 64);
    setCell(map, meadow, 39, y, 64);
  }
  // Sunny checkerboard lawn with tiny wildflowers
  for (let y = 2; y < 24; y++) {
    for (let x = 1; x < 39; x++) {
      if (((x + y) & 1) === 0) setCell(map, meadow, x, y, 69);
      else if ((x * 7 + y * 13) % 29 === 0) setCell(map, meadow, x, y, 70);
    }
  }
  map.rooms.push(meadow);

  // Sprites: golden mouse (yellow) & shears (cyan), drawn in top-left 10x10 of sprite
  const mouse = paint((x, y) => {
    if (x > 10 || y > 9) return '.';
    if (Math.hypot(x - 4, y - 5) < 3.0) return '1';
    if (Math.hypot(x - 2, y - 2.5) < 1.4 || Math.hypot(x - 6, y - 2.5) < 1.4) return '3';
    if (y > 5 && y < 7 && x >= 7 && x <= 10) return '2'; // tail
    return '.';
  }, true);
  const shears = paint((x, y) => {
    if (x > 9 || y > 9) return '.';
    if (Math.abs(x - y) < 1.2 && x < 7) return '3';
    if (Math.abs(x - (8 - y)) < 1.2 && x < 7) return '3';
    if ((Math.hypot(x - 7, y - 2) < 1.8) || (Math.hypot(x - 7, y - 7) < 1.8)) return '1';
    return '.';
  }, true);

  // Exact Rust Serpent stroll_song() melody (C major, 120 BPM, bars 1-8)
  const strollA = [
    55, 60, 0, 60, 62, 64, 0, 60,
    62, 0, 60, 0, 57, 0, 55, -1,
    55, 60, 0, 60, 62, 64, 0, 67,
    65, 0, 64, 0, 62, 0, 0, -1,
  ];
  const strollB = [
    55, 60, 0, 60, 62, 64, 0, 60,
    62, 0, 60, 0, 57, 0, 55, 0,
    57, 0, 60, 0, 62, 0, 64, 62,
    60, 0, 0, 0, -1, 0, 0, 0,
  ];
  const toSteps = (arr) => arr.map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY));
  const leadSteps = toSteps(strollA);
  const leadBSteps = toSteps(strollB);
  // Exact Rust Serpent stroll_song() chord bass: C, F/C, C, G | C, F/C, F/G, C
  const bas = [36, 43, 36, 43, 29, 36, 36, 43, 36, 43, 36, 43, 31, 38, 31, 38];
  const basB = [36, 43, 36, 43, 29, 36, 36, 43, 29, 36, 31, 38, 36, 43, 36, 43];
  const bassSteps = bas.flatMap((n) => [note(n, 1), EMPTY]);
  const bassBSteps = basB.flatMap((n) => [note(n, 1), EMPTY]);
  const drumSteps = [...Array(16)].flatMap((_, i) => [i % 2 === 0 ? note(36, 2) : note(72, 3), EMPTY]);

  return {
    sprites: {
      mc1: 0,
      mc2: 1,
      sprites: [
        mc('mouse', 7, mouse),
        mc('shears', 3, shears),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'flute', wave: 'tri', a: 0, d: 8, s: 6, r: 4, pw: 8, pwm: 0, vib: 3, arp: [0, 0], slide: 0, drum: false },
        { name: 'pluck', wave: 'pulse', a: 0, d: 6, s: 2, r: 3, pw: 5, pwm: 1, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'kick', wave: 'tri', a: 0, d: 6, s: 0, r: 0, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -38, drum: true },
        { name: 'hat', wave: 'noise', a: 0, d: 2, s: 0, r: 2, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'chime', wave: 'pulse', a: 0, d: 6, s: 5, r: 5, pw: 4, pwm: 3, vib: 0, arp: [4, 7], slide: 0, drum: false },
        { name: 'ouch', wave: 'saw', a: 0, d: 9, s: 0, r: 4, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -24, drum: false },
      ],
      patterns: [
        { name: 'stroll lead', speed: 6, steps: leadSteps },
        { name: 'stroll bass', speed: 6, steps: bassSteps },
        { name: 'stroll drums', speed: 6, steps: drumSteps },
        sfx('eat', 1, ['C-5 4 ...', 'G-5 4 ...', '=== . ...', EMPTY]),
        sfx('mouse', 2, ['E-5 4 ...', 'G-5 4 ...', 'B-5 4 ...', 'E-6 4 ...', '=== . ...', EMPTY]),
        sfx('snip', 1, ['C-6 3 ...', EMPTY, 'G-5 3 ...', '=== . ...', EMPTY]),
        sfx('level', 3, ['C-5 4 ...', 'E-5 4 ...', 'G-5 4 ...', 'C-6 4 ...', '=== . ...', EMPTY]),
        sfx('ouch', 2, ['C-4 5 D22', ...Array(10).fill(EMPTY), '=== . ...', EMPTY]),
        { name: 'stroll lead b', speed: 6, steps: leadBSteps },
        { name: 'stroll bass b', speed: 6, steps: bassBSteps },
      ],
      songs: [{ name: 'stroll', loop: 0, rows: [[0, 1, 2], [0, 1, 2], [8, 9, 2], [0, 1, 2]] }],
    },
  };
}

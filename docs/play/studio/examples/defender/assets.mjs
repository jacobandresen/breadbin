// Defender assets - marching alien fleet, crumbling shields, saucer, diver & mothership.
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, hires, paint, putText, addLogoTiles, putBigWord, note, sfx, drumSteps,
} from '../_lib.mjs';

function splitPair(rows16) {
  return [rows16.map((r) => r.slice(0, 8)), rows16.map((r) => r.slice(8, 16))];
}

export function defenderAssets() {
  const tiles = newTileset();
  // Night sky (black upper -> deep blue twilight via raster split), moon halo & dark skyline
  tiles.colors = { border: 0, bg: 0, mc1: 6, mc2: 11 };
  tiles.flags = ['solid', 'alien', 'shield', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  // 64..75: Bold 2-tile-wide (16x8) hires pixel-art invaders (colors 0..7 -> crisp hires!)
  const [sqAL, sqAR] = splitPair([
    '.....111111.....',
    '...1111111111...',
    '..111111111111..',
    '..111..11..111..',
    '..111111111111..',
    '....11.11.11....',
    '..11..1111..11..',
    '.11..........11.',
  ]);
  const [sqBL, sqBR] = splitPair([
    '.....111111.....',
    '...1111111111...',
    '..111111111111..',
    '..111..11..111..',
    '..111111111111..',
    '...11..11..11...',
    '..11.11..11.11..',
    '....11....11....',
  ]);
  const [crAL, crAR] = splitPair([
    '...1........1...',
    '....1......1....',
    '...1111111111...',
    '..11.111111.11..',
    '.11111111111111.',
    '.1.1111111111.1.',
    '.1.1........1.1.',
    '....11....11....',
  ]);
  const [crBL, crBR] = splitPair([
    '...1........1...',
    '.1..1......1..1.',
    '.1.1111111111.1.',
    '.111.111111.111.',
    '.11111111111111.',
    '..111111111111..',
    '...1........1...',
    '..1..........1..',
  ]);
  const [ocAL, ocAR] = splitPair([
    '....11111111....',
    '..111111111111..',
    '.11111111111111.',
    '.111..1111..111.',
    '.11111111111111.',
    '...111....111...',
    '..11..1111..11..',
    '.11..........11.',
  ]);
  const [ocBL, ocBR] = splitPair([
    '....11111111....',
    '..111111111111..',
    '.11111111111111.',
    '.111..1111..111.',
    '.11111111111111.',
    '....11....11....',
    '..11..1111..11..',
    '....11....11....',
  ]);

  tiles.tiles[64] = { name: 'squid a l', multi: false, color: 4, flags: 2, rows: sqAL };
  tiles.tiles[65] = { name: 'squid a r', multi: false, color: 4, flags: 2, rows: sqAR };
  tiles.tiles[66] = { name: 'squid b l', multi: false, color: 4, flags: 2, rows: sqBL };
  tiles.tiles[67] = { name: 'squid b r', multi: false, color: 4, flags: 2, rows: sqBR };
  tiles.tiles[68] = { name: 'crab a l', multi: false, color: 3, flags: 2, rows: crAL };
  tiles.tiles[69] = { name: 'crab a r', multi: false, color: 3, flags: 2, rows: crAR };
  tiles.tiles[70] = { name: 'crab b l', multi: false, color: 3, flags: 2, rows: crBL };
  tiles.tiles[71] = { name: 'crab b r', multi: false, color: 3, flags: 2, rows: crBR };
  tiles.tiles[72] = { name: 'octo a l', multi: false, color: 5, flags: 2, rows: ocAL };
  tiles.tiles[73] = { name: 'octo a r', multi: false, color: 5, flags: 2, rows: ocAR };
  tiles.tiles[74] = { name: 'octo b l', multi: false, color: 5, flags: 2, rows: ocBL };
  tiles.tiles[75] = { name: 'octo b r', multi: false, color: 5, flags: 2, rows: ocBR };

  // 76..78: Crumbling green shield tiles (hires green/yellow)
  tiles.tiles[76] = {
    name: 'shield 3', multi: false, color: 5, flags: 5,
    rows: ['11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111'],
  };
  tiles.tiles[77] = {
    name: 'shield 2', multi: false, color: 5, flags: 5,
    rows: ['11.111.1', '1111.111', '.111111.', '11.11.11', '11111111', '1.111.11', '111.111.', '.111111.'],
  };
  tiles.tiles[78] = {
    name: 'shield 1', multi: false, color: 7, flags: 5,
    rows: ['1..1.1..', '.11..1.1', '..1.11..', '1..1..1.', '.1..1..1', '..1..1..', '1.1..1.1', '..1....1'],
  };
  // 79: Ground grass horizon strip (split 2: bg=GREEN, mc1=DARKGREY, mc2=BROWN, fg=GREEN)
  tiles.tiles[79] = {
    name: 'ground', multi: true, color: 5, flags: 1,
    rows: ['....', '..2.', '....', '2...', '3333', '3233', '3333', '2323'],
  };
  // 80..82: Dark night city skyline silhouettes (split 1: bg=BLACK, mc1=BLUE, mc2=DARKGREY, fg=YELLOW/RED)
  tiles.tiles[80] = {
    name: 'city a', multi: true, color: 7, flags: 0,
    rows: ['.33.', '.33.', '2223', '2123', '2222', '2212', '2222', '2122'],
  };
  tiles.tiles[81] = {
    name: 'city b', multi: true, color: 7, flags: 0,
    rows: ['....', '..33', '3333', '2222', '2212', '2222', '2122', '2222'],
  };
  tiles.tiles[82] = {
    name: 'city top', multi: true, color: 2, flags: 0,
    rows: ['....', '....', '..1.', '..3.', '.333', '.333', '3333', '2233'],
  };
  // 83: Subtle twinkling star dot (hires white)
  tiles.tiles[83] = {
    name: 'star', multi: false, color: 1, flags: 0,
    rows: ['........', '....1...', '........', '........', '........', '........', '........', '........'],
  };
  // 84..87: 2x2 glowing crescent moon (bg=BLACK, mc1=BLUE outer halo, mc2=DARKGREY inner glow, fg=WHITE crescent)
  const moonAt = [84, 85, 86, 87];
  moonAt.forEach((at, k) => {
    const rows = [...Array(8)].map((_, y) => [...Array(4)].map((_, x) => {
      const px = (x + (k & 1) * 4) * 2 + 1 - 7.5, py = y + (k >> 1) * 8 - 7.5;
      const d = Math.hypot(px, py);
      if (d < 5.6 && Math.hypot(px - 3.2, py + 1.2) > 4.6) return '1';
      if (d < 7.0) return '3';
      if (d < 8.4) return '2';
      return '.';
    }).join(''));
    tiles.tiles[at] = { name: `moon ${k + 1}`, multi: true, color: 1, flags: 0, rows };
  });
  // 88: Subtle horizon light-pollution scanline glow (bg=BLACK, mc2=DARKGREY faint scanline)
  tiles.tiles[88] = {
    name: 'sky dither', multi: true, color: 6, flags: 0,
    rows: ['....', '....', '....', '3333', '....', '....', '....', '....'],
  };
  // 89..90: HUD gold coin & red heart
  tiles.tiles[89] = {
    name: 'coin', multi: false, color: 7, flags: 0,
    rows: ['........', '..1111..', '.11..11.', '.11.111.', '.111.11.', '.11..11.', '..1111..', '........'],
  };
  tiles.tiles[90] = {
    name: 'heart', multi: false, color: 2, flags: 0,
    rows: ['........', '.11..11.', '11111111', '11111111', '11111111', '.111111.', '..1111..', '...11...'],
  };
  // 91..95: Rounded green shield bunker edges
  tiles.tiles[91] = {
    name: 'shield tl', multi: false, color: 5, flags: 5,
    rows: ['........', '........', '........', '....1111', '..111111', '.1111111', '11111111', '11111111'],
  };
  tiles.tiles[92] = {
    name: 'shield tm', multi: false, color: 5, flags: 5,
    rows: ['........', '........', '........', '11111111', '11111111', '11111111', '11111111', '11111111'],
  };
  tiles.tiles[93] = {
    name: 'shield tr', multi: false, color: 5, flags: 5,
    rows: ['........', '........', '........', '1111....', '111111..', '1111111.', '11111111', '11111111'],
  };
  tiles.tiles[94] = {
    name: 'shield bl', multi: false, color: 5, flags: 5,
    rows: ['11111111', '11111111', '11111111', '1111....', '11......', '........', '........', '........'],
  };
  tiles.tiles[95] = {
    name: 'shield br', multi: false, color: 5, flags: 5,
    rows: ['11111111', '11111111', '11111111', '....1111', '......11', '........', '........', '........'],
  };
  addLogoTiles(tiles, 96, 13);

  const map = { legend: { ' ': 32 }, rooms: [] };
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'DEFENDER', 3, 96);
  putText(map, title, 8, 9, 'STOP THE ALIEN INVASION');
  putText(map, title, 6, 12, 'HIT STREAKS RAISE MULTIPLIER');
  putText(map, title, 6, 14, 'WATCH FOR DIVERS & DEATH RAYS');
  putText(map, title, 6, 16, 'MOTHERSHIP EVERY FIFTH WAVE');
  for (let x = 0; x < COLS; x++) setCell(map, title, x, 23, 79);
  map.rooms.push(title);

  const stage = blankRoom(map, 'stage');
  moonAt.forEach((at, k) => setCell(map, stage, 2 + (k & 1), 2 + (k >> 1), at));
  for (let y = 1; y <= 18; y++) {
    for (let x = 0; x < COLS; x++) {
      if ((y === 2 || y === 3) && (x === 2 || x === 3)) continue;
      if (y <= 17 && ((x * 7 + y * 13) & 31) === 0) setCell(map, stage, x, y, 83);
      else if (y >= 13 && y <= 18) setCell(map, stage, x, y, 88);
    }
  }
  for (let x = 0; x < COLS; x++) {
    const inShield = (x >= 5 && x <= 8) || (x >= 14 && x <= 17) || (x >= 23 && x <= 26) || (x >= 32 && x <= 35);
    if (!inShield && ((x % 6) === 1 || (x % 6) === 4)) setCell(map, stage, x, 21, 82);
    setCell(map, stage, x, 22, (x % 3 === 0) ? 80 : 81);
    setCell(map, stage, x, 23, 79);
  }
  map.rooms.push(stage);

  // Sprites
  const cannon = paint((x, y) => {
    if (x > 16 || y > 10) return '.';
    if (y >= 1 && y <= 3 && x >= 7 && x <= 9) return '3';
    if (y >= 4 && y <= 6 && x >= 3 && x <= 13) return '1';
    if (y >= 7 && y <= 10 && x >= 1 && x <= 15) return '1';
    return '.';
  }, true);
  const laser = paint((x, y) => (x >= 1 && x <= 2 && y >= 0 && y <= 7 ? '1' : '.'), false);
  const bomb = paint((x, y) => {
    if (y > 7 || x > 4) return '.';
    return ((y & 1) ? (x >= 1 && x <= 2) : (x >= 2 && x <= 3)) ? '1' : '.';
  }, false);
  const saucer = paint((x, y) => {
    const dome = Math.hypot((x - 12) / 5, (y - 6) / 3);
    if (dome < 1 && y < 7) return '3';
    const body = Math.hypot((x - 12) / 10, (y - 9) / 2.8);
    if (body < 1) return (y > 8 && (Math.floor(x / 3) & 1)) ? '3' : '1';
    return '.';
  }, true);
  const diver = paint((x, y) => {
    if (x > 16 || y > 12) return '.';
    if (Math.hypot(x - 8, y - 5) < 4) return '1';
    if (y >= 5 && y <= 9 && (x < 4 || x > 12)) return '3';
    if (y >= 9 && y <= 11 && x >= 6 && x <= 10) return '2';
    return '.';
  }, true);
  const mother = paint((x, y) => {
    const hull = Math.hypot((x - 12) / 11, (y - 10) / 7);
    if (hull < 1) {
      if (y >= 8 && y <= 12 && (Math.floor(x / 4) & 1)) return '3';
      if (y < 6) return '2';
      return '1';
    }
    return '.';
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
        mc('saucer', 2, saucer),
        mc('diver', 7, diver),
        mc('mother', 4, mother),
        hires('ray', 2, ray),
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

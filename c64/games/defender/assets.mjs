// Defender assets - marching alien fleet, crumbling shields, saucer, diver & mothership.
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, hires, paint, putText, addLogoTiles, putBigWord, note, sfx, drumSteps,
} from '../_lib.mjs';

export function defenderAssets() {
  const tiles = newTileset();
  tiles.colors = { border: 0, bg: 0, mc1: 11, mc2: 15 };
  tiles.flags = ['solid', 'alien', 'shield', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  // Aliens: 3 types x 2 frames (hires 8x8 tiles in bright arcade colours)
  tiles.tiles[64] = {
    name: 'squid a', multi: false, color: 4, flags: 2,
    rows: ['...11...', '..1111..', '.111111.', '11.11.11', '11111111', '..1..1..', '.1.11.1.', '1.1..1.1'],
  };
  tiles.tiles[65] = {
    name: 'squid b', multi: false, color: 4, flags: 2,
    rows: ['...11...', '..1111..', '.111111.', '11.11.11', '11111111', '.1.11.1.', '1......1', '.1....1.'],
  };
  tiles.tiles[66] = {
    name: 'crab a', multi: false, color: 3, flags: 2,
    rows: ['.1....1.', '..1..1..', '.111111.', '11.11.11', '11111111', '1.1111.1', '1.1..1.1', '..1..1..'],
  };
  tiles.tiles[67] = {
    name: 'crab b', multi: false, color: 3, flags: 2,
    rows: ['.1....1.', '1.1..1.1', '11111111', '11.11.11', '11111111', '.111111.', '..1..1..', '.1....1.'],
  };
  tiles.tiles[68] = {
    name: 'octo a', multi: false, color: 13, flags: 2,
    rows: ['..1111..', '11111111', '11111111', '11.11.11', '11111111', '..1111..', '.11..11.', '11....11'],
  };
  tiles.tiles[69] = {
    name: 'octo b', multi: false, color: 13, flags: 2,
    rows: ['..1111..', '11111111', '11111111', '11.11.11', '11111111', '.11..11.', '11.11.11', '..1..1..'],
  };

  // Crumbling shield tiles: 3 health states (full, chipped, cracked)
  tiles.tiles[70] = {
    name: 'shield 3', multi: false, color: 13, flags: 5,
    rows: ['11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111'],
  };
  tiles.tiles[71] = {
    name: 'shield 2', multi: false, color: 5, flags: 5,
    rows: ['11.111.1', '1111.111', '.111111.', '11.11.11', '11111111', '1.111.11', '111.11.1', '.111111.'],
  };
  tiles.tiles[72] = {
    name: 'shield 1', multi: false, color: 7, flags: 5,
    rows: ['1..1.1..', '.11..1.1', '..1.11..', '1..1..1.', '.1..1..1', '..1..1..', '1.1..1.1', '..1....1'],
  };
  // Ground grass strip + city skyline silhouettes with lit yellow windows + crescent moon!
  tiles.tiles[73] = {
    name: 'ground', multi: false, color: 5, flags: 1,
    rows: ['11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111'],
  };
  tiles.tiles[74] = {
    name: 'city a', multi: false, color: 7, flags: 0,
    rows: ['........', '.1..1...', '........', '....1...', '.1......', '........', '.1..1...', '........'],
  };
  tiles.tiles[75] = {
    name: 'city b', multi: false, color: 11, flags: 0,
    rows: ['11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111'],
  };
  // the moon is two cells each way: a disc with another taken out of it
  const moonAt = [76, 78, 79, 96];
  moonAt.forEach((at, k) => {
    const rows = [...Array(8)].map((_, y) => [...Array(8)].map((_, x) => {
      const px = x + (k & 1) * 8 - 7.5, py = y + (k >> 1) * 8 - 7.5;
      return Math.hypot(px, py) < 7.6 && Math.hypot(px - 4.5, py + 2) > 6.6 ? '1' : '.';
    }).join(''));
    tiles.tiles[at] = { name: `moon ${k + 1}`, multi: false, color: 1, flags: 0, rows };
  });
  tiles.tiles[77] = {
    name: 'star', multi: false, color: 14, flags: 0,
    rows: ['........', '....1...', '........', '........', '........', '.1......', '........', '........'],
  };
  addLogoTiles(tiles, 80, 13);

  const map = { legend: { ' ': 32 }, rooms: [] };
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'DEFENDER', 3, 80);
  putText(map, title, 8, 9, 'STOP THE ALIEN INVASION');
  putText(map, title, 6, 12, 'HIT STREAKS RAISE MULTIPLIER');
  putText(map, title, 6, 14, 'WATCH FOR DIVERS & DEATH RAYS');
  putText(map, title, 6, 16, 'MOTHERSHIP EVERY FIFTH WAVE');
  for (let x = 0; x < COLS; x++) setCell(map, title, x, 23, 73);
  map.rooms.push(title);

  const stage = blankRoom(map, 'stage');
  // Crescent moon in upper left sky + twinkling sky stars + lit city skyline silhouettes + green grass
  moonAt.forEach((at, k) => setCell(map, stage, 3 + (k & 1), 2 + (k >> 1), at));
  for (let i = 0; i < 18; i++) {
    const sx = (i * 11 + 5) % COLS;
    const sy = 1 + ((i * 3) % 4);
    if (sx < 3 || sx > 4) setCell(map, stage, sx, sy, 77);
  }
  for (let x = 0; x < COLS; x++) {
    if ((x % 5) === 1 || (x % 5) === 2) setCell(map, stage, x, 21, (x & 1) ? 74 : 75);
    setCell(map, stage, x, 22, (x % 3 === 0) ? 74 : 75);
    setCell(map, stage, x, 23, 73);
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
        hires('ray', 3, ray),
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
        /* Exact Rust Defender invasion_song() melody (E minor with flat-6th F, 126 BPM) */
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
      ],
      songs: [{ name: 'title', loop: 0, rows: [[8, 9, 10], [8, 9, 10], [11, 12, 10], [8, 9, 10]] }],
    },
  };
}

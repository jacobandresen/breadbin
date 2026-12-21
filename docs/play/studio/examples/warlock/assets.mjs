// Warlock assets - torchlit dungeon maze shooter (1P or 2P co-op).
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, hires, paint, BRICK, putText, addLogoTiles, putBigWord, note, sfx,
} from '../_lib.mjs';

const MAZES = [
  [
    '########################################',
    '#..................##..................#',
    '#..................##..................#',
    '#..######..######..##..######..######..#',
    '#..................R...................#',
    '#......................................#',
    '#..######..########..########..######..#',
    '#..........##..............##..........#',
    '#..........##..............##..........#',
    '#########..########..########..#########',
    '#..R................................R..#',
    '#......................................#',
    '#......................................#',
    '#########..########..########..#########',
    '#..........##..............##..........#',
    '#..........##..............##..........#',
    '#..######..########..########..######..#',
    '#......................................#',
    '#..................R...................#',
    '#..######..######..##..######..######..#',
    '#..................##..................#',
    '#..................##..................#',
    '########################################',
  ],
  [
    '########################################',
    '#..........##..............##..........#',
    '#..........##..............##..........#',
    '#..######..##..##########..##..######..#',
    '#..................R...................#',
    '#......................................#',
    '#####..##########..##..##########..#####',
    '#..................##..................#',
    '#..................##..................#',
    '#..######..######..##..######..######..#',
    '#..R................................R..#',
    '#......................................#',
    '#......................................#',
    '#..######..######..##..######..######..#',
    '#..................##..................#',
    '#..................##..................#',
    '#####..##########..##..##########..#####',
    '#......................................#',
    '#..................R...................#',
    '#..######..##..##########..##..######..#',
    '#..........##..............##..........#',
    '#..........##..............##..........#',
    '########################################',
  ],
];

export function warlockAssets() {
  const tiles = newTileset();
  tiles.colors = { border: 0, bg: 0, mc1: 11, mc2: 12 };
  tiles.flags = ['solid', 'rune', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  // 64: crisp 320x200 hi-res weathered cellar stone masonry wall (1px mortar lines!)
  tiles.tiles[64] = {
    name: 'wall', multi: false, color: 11, flags: 1,
    rows: [
      '.11111..',
      '1111111.',
      '111111..',
      '........',
      '11..111.',
      '111.1111',
      '11..111.',
      '........',
    ],
  };
  // 65: cursed rune stone (purple, unlit)
  tiles.tiles[65] = {
    name: 'rune', multi: false, color: 4, flags: 2,
    rows: ['.111111.', '1......1', '1.1111.1', '1..11..1', '1.1..1.1', '1.1111.1', '1......1', '.111111.'],
  };
  // 66: cleansed rune stone (bright glowing yellow)
  tiles.tiles[66] = {
    name: 'lit rune', multi: false, color: 7, flags: 0,
    rows: ['.111111.', '11111111', '11.11.11', '111..111', '11.11.11', '11111111', '11111111', '.111111.'],
  };
  // 67: subtle dark-stone cellar flagstone floor (broken stone mortar joints)
  tiles.tiles[67] = {
    name: 'cobble', multi: false, color: 11, flags: 0,
    rows: ['111..11.', '1.......', '........', '........', '....1...', '........', '........', '........'],
  };
  // 68: flickering wall torch (orange/yellow flame)
  tiles.tiles[68] = {
    name: 'torch', multi: false, color: 7, flags: 1,
    rows: ['...11...', '..1111..', '..1111..', '...11...', '...11...', '..1111..', '...11...', '........'],
  };
  // 69: red heart crest / dungeon banner (also used for HUD life hearts)
  tiles.tiles[69] = {
    name: 'banner', multi: false, color: 2, flags: 1,
    rows: ['.11..11.', '11111111', '11111111', '.111111.', '..1111..', '...11...', '........', '........'],
  };
  addLogoTiles(tiles, 80, 4);

  const map = { legend: { ' ': 32 }, rooms: [] };
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'WARLOCK', 3, 80);
  putText(map, title, 7, 9, 'CANDLELIT CELLAR MAZE SHOOTER');
  putText(map, title, 4, 16, 'TAP FIRE: BOLT   HOLD FIRE: REVEAL');
  putText(map, title, 4, 18, 'CLEANSE RUNES & SLAY THE WRAITHS');
  for (let x = 0; x < COLS; x++) {
    setCell(map, title, x, 1, 64);
    setCell(map, title, x, 24, 64);
  }
  map.rooms.push(title);

  MAZES.forEach((maze, idx) => {
    const r = blankRoom(map, `chm ${idx + 1}`);
    maze.forEach((line, y) => {
      [...line].forEach((ch, x) => {
        if (ch === '#') {
          if (y === 0 && (x === 9 || x === 30)) setCell(map, r, x, y + 1, 68); // wall torch
          else if ((y === 2 || y === 10) && (x === 10 || x === 29)) setCell(map, r, x, y + 1, 69); // red banner
          else setCell(map, r, x, y + 1, 64);
        } else if (ch === 'R') {
          setCell(map, r, x, y + 1, 65);
        } else {
          if ((x * 7 + y * 13) % 11 === 0) setCell(map, r, x, y + 1, 67); // a cobble here and there: the cellar is dark
        }
      });
    });
    map.rooms.push(r);
  });

  // Sprites (12x12 inside 24x21 so they navigate 16px corridors smoothly!)
  const wizard = paint((x, y) => {
    if (x > 12 || y > 13) return '.';
    if (y <= 4 && Math.abs(x - 6) <= y) return '1'; // pointy hat
    if (y === 5 && x >= 1 && x <= 11) return '1';   // hat brim
    if (y >= 6 && y <= 8 && x >= 4 && x <= 8) return (y === 7 && (x === 5 || x === 7)) ? '2' : '3';
    if (y >= 9 && y <= 12 && x >= 3 && x <= 9) return '1';
    return '.';
  }, true);
  const wraith = paint((x, y) => {
    if (x > 12 || y > 13) return '.';
    if (Math.hypot(x - 6, y - 5) < 4) return (y >= 4 && y <= 5 && (x === 4 || x === 8)) ? '3' : '1';
    if (y >= 8 && y <= 12 && x >= 2 && x <= 10 && ((x & 2) === 0)) return '1';
    return '.';
  }, true);
  const hound = paint((x, y) => {
    if (x > 12 || y > 11) return '.';
    if (y >= 3 && y <= 8 && x >= 2 && x <= 10) return (y === 4 && (x === 4 || x === 8)) ? '3' : '1';
    if (y >= 1 && y <= 3 && (x === 2 || x === 10)) return '1'; // ears
    if (y >= 9 && y <= 10 && (x === 3 || x === 9)) return '2';
    return '.';
  }, true);
  const whelp = paint((x, y) => {
    if (x > 14 || y > 12) return '.';
    if (Math.hypot(x - 7, y - 6) < 3.5) return '1';
    if (y >= 3 && y <= 7 && (x < 4 || x > 10)) return '3';
    return '.';
  }, true);
  const bolt = paint((x, y) => (x >= 1 && x <= 5 && y >= 1 && y <= 5 ? '1' : '.'), false);

  // Haunting D-minor cellar theme
  const mel = [50, 53, 57, 62, 60, 57, 55, 53, 50, 52, 53, 57, 55, 53, 52, 49];
  const bas = [26, 38, 26, 38, 29, 41, 29, 41, 31, 43, 31, 43, 33, 45, 33, 45];
  const leadSteps = mel.flatMap((n) => [note(n, 0), EMPTY]);
  const bassSteps = bas.flatMap((n) => [note(n, 1), EMPTY]);

  return {
    sprites: {
      mc1: 0,
      mc2: 1,
      sprites: [
        mc('wiz 1', 14, wizard),
        mc('wiz 2', 13, wizard),
        mc('wraith', 15, wraith),
        mc('hound', 2, hound),
        mc('whelp', 7, whelp),
        hires('bolt', 7, bolt),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'organ', wave: 'pulse', a: 0, d: 9, s: 7, r: 5, pw: 6, pwm: 2, vib: 3, arp: [0, 0], slide: 0, drum: false },
        { name: 'cellar', wave: 'saw', a: 0, d: 7, s: 3, r: 3, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'zap', wave: 'pulse', a: 0, d: 5, s: 0, r: 2, pw: 4, pwm: 0, vib: 0, arp: [0, 0], slide: -30, drum: false },
        { name: 'reveal', wave: 'tri', a: 0, d: 8, s: 6, r: 6, pw: 8, pwm: 0, vib: 4, arp: [3, 7], slide: 12, drum: false },
        { name: 'boom', wave: 'noise', a: 0, d: 9, s: 0, r: 5, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
      ],
      patterns: [
        { name: 'crypt lead', speed: 8, steps: leadSteps },
        { name: 'crypt bass', speed: 8, steps: bassSteps },
        sfx('bolt', 1, ['E-6 2 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('reveal', 2, ['D-5 3 ...', 'F-5 3 ...', 'A-5 3 ...', 'D-6 3 ...', '=== . ...', EMPTY]),
        sfx('boom', 2, ['C-4 4 ...', EMPTY, EMPTY, '=== . ...', EMPTY]),
        sfx('rune', 2, ['A-5 3 ...', 'D-6 3 ...', 'F-6 3 ...', '=== . ...', EMPTY]),
        { name: 'crypt pulse', speed: 8, steps: [...Array(16)].flatMap((_, i) => [i % 4 === 0 ? note(26, 4) : EMPTY, EMPTY]) },
        { name: 'crypt lead b', speed: 8, steps: [57, 60, 62, 65, 64, 62, 60, 57, 55, 57, 60, 62, 60, 57, 55, 52].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'crypt bass b', speed: 8, steps: [34, 46, 34, 46, 36, 48, 36, 48, 31, 43, 31, 43, 33, 45, 33, 45].flatMap((n) => [note(n, 1), EMPTY]) },
        /* Dragon Whelp / Boss urgent D-minor theme */
        { name: 'whelp lead', speed: 5, steps: [62, 65, 69, 65, 70, 69, 65, 62, 64, 67, 69, 67, 65, 64, 62, 61].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'whelp bass', speed: 5, steps: [26, 26, 38, 26, 34, 34, 46, 34, 31, 31, 43, 31, 33, 33, 45, 33].flatMap((n) => [note(n, 1), EMPTY]) },
        { name: 'whelp drums', speed: 5, steps: [...Array(16)].flatMap((_, i) => [i % 2 === 0 ? note(26, 4) : note(62, 4), EMPTY]) },
      ],
      songs: [
        { name: 'crypt', loop: 0, rows: [[0, 1, 6], [0, 1, 6], [7, 8, 6], [0, 1, 6]] },
        { name: 'whelp', loop: 0, rows: [[9, 10, 11], [9, 10, 11]] },
      ],
    },
  };
}

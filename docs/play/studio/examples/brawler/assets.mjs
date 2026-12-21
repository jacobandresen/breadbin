// Brawler assets - 1-on-1 martial arts fighter (1P ladder, 2P versus, training).
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, hires, hiresOutline, paint, putText, addLogoTiles, putBigWord, note, sfx,
} from '../_lib.mjs';

export function brawlerAssets() {
  const tiles = newTileset();
  tiles.colors = { border: 0, bg: 2, mc1: 11, mc2: 15 };
  tiles.flags = ['solid', 'flag1', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  // 64: weathered wooden dock planks (subtle grey plank lines over darkgrey dock deck)
  tiles.tiles[64] = {
    name: 'floor', multi: false, color: 12, flags: 1,
    rows: ['11111111', '........', '........', '........', '11111111', '........', '........', '........'],
  };
  // 65: harbour crane lattice silhouette
  tiles.tiles[65] = {
    name: 'crane', multi: false, color: 2, flags: 0,
    rows: ['11111111', '1.1..1.1', '1..11..1', '1.1..1.1', '11111111', '1.1..1.1', '1..11..1', '1.1..1.1'],
  };
  // 66: health bar full block (bright yellow)
  tiles.tiles[66] = {
    name: 'hp', multi: false, color: 7, flags: 0,
    rows: ['........', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '........'],
  };
  // 67: health bar empty block (dark red)
  tiles.tiles[67] = {
    name: 'hp empty', multi: false, color: 2, flags: 0,
    rows: ['........', '11111111', '1......1', '1......1', '1......1', '1......1', '11111111', '........'],
  };
  // 68: golden sunset sun disc
  tiles.tiles[68] = {
    name: 'sun', multi: false, color: 7, flags: 0,
    rows: ['11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111'],
  };
  // 69: cheering harbour crowd silhouettes (heads & raised fists)
  tiles.tiles[69] = {
    name: 'crowd', multi: false, color: 9, flags: 0,
    rows: ['..11....', '.1111.11', '..11.111', '.1111.11', '11111111', '11111111', '11111111', '11111111'],
  };
  // 70-73: the sun's round corners
  [0, 1, 2, 3].forEach((k) => {
    const rows = [...Array(8)].map((_, y) => [...Array(8)].map((_, x) => {
      const dx = (k & 1 ? x : 7 - x) + 0.5, dy = (k & 2 ? y : 7 - y) + 0.5;
      return Math.hypot(dx, dy) < 8 ? '1' : '.';
    }).join(''));
    tiles.tiles[70 + k] = { name: `sun corner ${k + 1}`, multi: false, color: 7, flags: 0, rows };
  });
  // 74: distant harbour warehouse & shipping containers
  tiles.tiles[74] = {
    name: 'warehouse', multi: false, color: 2, flags: 0,
    rows: ['....1111', '..111111', '11111111', '11.11.11', '11111111', '11.11.11', '11111111', '11111111'],
  };
  // 75: foreground spectator bodies along the dock rail
  tiles.tiles[75] = {
    name: 'crowd lo', multi: false, color: 11, flags: 0,
    rows: ['111.1111', '111.1111', '111.1111', '11111111', '11.11.11', '11.11.11', '11.11.11', '11111111'],
  };
  // 76: wooden pier beam / dock border
  tiles.tiles[76] = {
    name: 'rail', multi: false, color: 9, flags: 0,
    rows: ['11111111', '11111111', '........', '11111111', '11111111', '........', '11111111', '........'],
  };
  // 77: HUD gold coin
  tiles.tiles[77] = {
    name: 'coin', multi: false, color: 7, flags: 0,
    rows: ['........', '..1111..', '.11..11.', '.11.111.', '.111.11.', '.11..11.', '..1111..', '........'],
  };
  addLogoTiles(tiles, 80, 7);

  const map = { legend: { ' ': 32 }, rooms: [] };
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'BRAWLER', 3, 80);
  putText(map, title, 7, 9, 'ONE-ON-ONE MARTIAL ARTS  1P/2P');
  putText(map, title, 3, 17, 'FIRE:PUNCH  DN+F:LOW  UP+F:HI  FW+F:SPEC');
  putText(map, title, 6, 19, 'HOLD BACK: GUARD   DOWN: CROUCH');
  for (let x = 0; x < COLS; x++) setCell(map, title, x, 24, 64);
  map.rooms.push(title);

  const arena = blankRoom(map, 'arena');
  // THE DOCKS sunset harbour: cranes, golden sun, warehouses, cheering crowd, weathered wooden dock deck
  for (let y = 5; y < 13; y++) {
    setCell(map, arena, 5, y, 65);
    setCell(map, arena, 34, y, 65);
  }
  for (let x = 5; x < 14; x++) setCell(map, arena, x, 5, 65);
  for (let x = 27; x < 35; x++) setCell(map, arena, x, 6, 65);
  // Golden sunset sun disc on right
  for (let y = 7; y <= 11; y++) for (let x = 27; x <= 31; x++) setCell(map, arena, x, y, 68);
  [[27, 7], [31, 7], [27, 11], [31, 11]].forEach(([x, y], k) => setCell(map, arena, x, y, 70 + k));
  // Distant harbour skyline & warehouses along rows 11-12
  for (let x = 0; x < COLS; x++) {
    if (x < 26 || x > 32) {
      if ((x % 4) !== 2) setCell(map, arena, x, 11, 74);
      setCell(map, arena, x, 12, 74);
    }
    // Waterfront cheering spectators along rows 13-16
    setCell(map, arena, x, 13, 69);
    if (x < 10 || x > 29 || (x % 3) === 0) {
      setCell(map, arena, x, 14, 75);
      setCell(map, arena, x, 15, 75);
    }
    setCell(map, arena, x, 16, 75);
    // Pier edge beam + weathered wooden dock deck (rows 17..24)
    setCell(map, arena, x, 17, 76);
    for (let y = 18; y <= 24; y++) setCell(map, arena, x, y, 64);
  }
  map.rooms.push(arena);

  // Full 21-row tall muscular martial-arts fighters (12x21 multicolour, 2x2 = 48x42px!)
  // '1'=gi/outfit color, '2'=black outline/hair/belt, '3'=warm pink skin tone!
  const F_STAND = [
    '....2222....',
    '...222222...',
    '...233332...',
    '...232332...',
    '....2332....',
    '..22111122..',
    '.2111331112.',
    '.2111111132.',
    '.2311111132.',
    '..21111122..',
    '...222222...',
    '...211112...',
    '..21111112..',
    '..21122112..',
    '..211..112..',
    '..211..112..',
    '.2112..2112.',
    '.2112..2112.',
    '.2332..2332.',
    '.2222..2222.',
    '............',
  ];
  const F_PUNCH = [
    '....2222....',
    '...222222...',
    '...233332...',
    '...232332...',
    '....2332....',
    '..22111122..',
    '.21113311222',
    '.21111113332',
    '..2111112222',
    '..2111112...',
    '...222222...',
    '...211112...',
    '..21111112..',
    '..21122112..',
    '..211..112..',
    '..211..112..',
    '.2112..2112.',
    '.2112..2112.',
    '.2332..2332.',
    '.2222..2222.',
    '............',
  ];
  const F_KICK = [
    '...2222.....',
    '..222222....',
    '..233332....',
    '..232332....',
    '...2332.....',
    '.2211112....',
    '211133112...',
    '211111112...',
    '.2111112....',
    '..222222....',
    '..21111222..',
    '.2112111132.',
    '.21122111332',
    '.2112..2222.',
    '.2112.......',
    '.2112.......',
    '.2112.......',
    '.2332.......',
    '.2222.......',
    '............',
    '............',
  ];
  const F_CROUCH = [
    '............',
    '............',
    '............',
    '............',
    '............',
    '....2222....',
    '...222222...',
    '...233332...',
    '...232332...',
    '..22111122..',
    '.2111331132.',
    '.2111111132.',
    '..22222222..',
    '.2111221112.',
    '.2112..2112.',
    '.2112..2112.',
    '.2112..2112.',
    '.2332..2332.',
    '.2222..2222.',
    '............',
    '............',
  ];
  const F_GUARD = [
    '....2222....',
    '...222222...',
    '...233332...',
    '...2323322..',
    '....233332..',
    '..22111332..',
    '.211111332..',
    '.211111322..',
    '..2111112...',
    '...222222...',
    '...211112...',
    '..21111112..',
    '..21122112..',
    '..211..112..',
    '..211..112..',
    '.2112..2112.',
    '.2112..2112.',
    '.2332..2332.',
    '.2222..2222.',
    '............',
    '............',
  ];
  const F_HURT = [
    '............',
    '..2222......',
    '.222222.....',
    '.233332.....',
    '.232332.....',
    '..2332......',
    '..2211112...',
    '.211133112..',
    '.211111112..',
    '..2111112...',
    '...222222...',
    '...211112...',
    '..21122112..',
    '.2112..2112.',
    '.2112..2112.',
    '.2112..2112.',
    '.2332..2332.',
    '.2222..2222.',
    '............',
    '............',
    '............',
  ];
  const fireball = paint((x, y) => {
    const d = Math.hypot(x - 10, y - 10);
    if (d < 3.5) return '3';
    if (d < 6.5) return '1';
    if (x < 6 && Math.abs(y - 10) < 3) return '1';
    return '.';
  }, true);
  const barrel = paint((x, y) => {
    if (x < 4 || x > 20 || y < 3 || y > 19) return '.';
    if (y === 7 || y === 15) return '2';
    if (x < 6 || x > 18) return '2';
    return '1';
  }, true);
  const spark = paint((x, y) => {
    const d = Math.abs(x - 8) + Math.abs(y - 8);
    return (d < 6 && (Math.abs(x - 8) < 2 || Math.abs(y - 8) < 2)) ? '1' : '.';
  }, false);

  // Energetic arcade fighting riff (A-minor)
  const mel = [57, 57, 60, 62, 64, 62, 60, 57, 55, 55, 57, 60, 62, 60, 57, 55];
  const bas = [33, 33, 45, 33, 33, 33, 45, 33, 31, 31, 43, 31, 29, 29, 41, 31];
  const leadSteps = mel.flatMap((n) => [note(n, 0), EMPTY]);
  const bassSteps = bas.flatMap((n) => [note(n, 1), EMPTY]);
  const drumSteps = [...Array(16)].flatMap((_, i) => [i % 4 === 0 ? note(36, 2) : (i % 4 === 2 ? note(60, 3) : EMPTY), EMPTY]);

  return {
    sprites: {
      mc1: 0,
      mc2: 10, // warm skin tone for faces, fists & muscular arms!
      sprites: [
        mc('stand', 1, F_STAND, true),
        mc('punch', 1, F_PUNCH, true),
        mc('kick', 1, F_KICK, true),
        mc('crouch', 1, F_CROUCH, true),
        mc('guard', 1, F_GUARD, true),
        mc('hurt', 10, F_HURT, true),
        mc('fireball', 3, fireball),
        mc('barrel', 8, barrel),
        hires('spark', 7, spark),
        hires('stand hi', 0, hiresOutline(F_STAND), true),
        hires('punch hi', 0, hiresOutline(F_PUNCH), true),
        hires('kick hi', 0, hiresOutline(F_KICK), true),
        hires('crouch hi', 0, hiresOutline(F_CROUCH), true),
        hires('guard hi', 0, hiresOutline(F_GUARD), true),
        hires('hurt hi', 0, hiresOutline(F_HURT), true),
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

// Brawler assets - 1-on-1 martial arts fighter (1P ladder, 2P versus, training), after blip's Brawler.
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, hires, hiresOutline, paint, BLOCK, BRICK, putText, addLogoTiles, putBigWord, note, sfx,
} from '../_lib.mjs';

export function brawlerAssets() {
  const tiles = newTileset();
  tiles.colors = { border: 0, bg: 6, mc1: 11, mc2: 15 };
  tiles.flags = ['solid', 'flag1', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  // 64: wooden dock planks
  tiles.tiles[64] = {
    name: 'floor', multi: false, color: 9, flags: 1,
    rows: ['11111111', '11111111', '11111111', '........', '11111111', '11111111', '11111111', '........'],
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
  // 67: health bar empty block
  tiles.tiles[67] = {
    name: 'hp empty', multi: false, color: 2, flags: 0,
    rows: ['........', '11111111', '1......1', '1......1', '1......1', '1......1', '11111111', '........'],
  };
  // 68: golden sunset sun disc
  tiles.tiles[68] = {
    name: 'sun', multi: false, color: 7, flags: 0,
    rows: ['11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111'],
  };
  // 69: cheering harbour crowd silhouette
  tiles.tiles[69] = {
    name: 'crowd', multi: false, color: 0, flags: 0,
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
  // THE DOCKS sunset harbour: cranes, golden sun on right, cheering crowd along dock rail, wooden planks
  for (let y = 5; y < 15; y++) {
    setCell(map, arena, 4, y, 65);
    setCell(map, arena, 35, y, 65);
  }
  for (let x = 4; x < 12; x++) setCell(map, arena, x, 5, 65);
  for (let x = 28; x < 36; x++) setCell(map, arena, x, 6, 65);
  // Golden sunset sun disc on right
  for (let y = 8; y <= 12; y++) for (let x = 28; x <= 32; x++) setCell(map, arena, x, y, 68);
  [[28, 8], [32, 8], [28, 12], [32, 12]].forEach(([x, y], k) => setCell(map, arena, x, y, 70 + k));
  // Cheering crowd along harbour railing
  for (let x = 0; x < COLS; x++) {
    if ((x % 3) !== 1) setCell(map, arena, x, 14, 69);
    if (x < 9 || x > 30) setCell(map, arena, x, 15, 69);
    setCell(map, arena, x, 21, 64);
    setCell(map, arena, x, 22, 64);
    setCell(map, arena, x, 23, 64);
    setCell(map, arena, x, 24, 64);
  }
  map.rooms.push(arena);

  // Expressive martial arts fighter poses (12x21 multicolour, scaled 2x2 to 48x42!)
  const F_STAND = [
    '....2222....',
    '...233332...',
    '...232332...',
    '....2332....',
    '..22111122..',
    '.2111111112.',
    '.2111111132.',
    '..21111122..',
    '...222222...',
    '...211112...',
    '..21122112..',
    '..211..112..',
    '..211..112..',
    '.2112..2112.',
    '.2332..2332.',
    '.2222..2222.',
  ];
  const F_PUNCH = [
    '....2222....',
    '...233332...',
    '...232332...',
    '....2332....',
    '..221111222.',
    '.21111111332',
    '.21111111222',
    '..2111112...',
    '...222222...',
    '...211112...',
    '..21122112..',
    '..211..112..',
    '..211..112..',
    '.2112..2112.',
    '.2332..2332.',
    '.2222..2222.',
  ];
  const F_KICK = [
    '....2222....',
    '...233332...',
    '...232332...',
    '....2332....',
    '..2211112...',
    '.21111112...',
    '..2111112...',
    '...222222...',
    '...21111222.',
    '..2112111332',
    '..211..2222.',
    '..211.......',
    '.2112.......',
    '.2332.......',
    '.2222.......',
    '............',
  ];
  const F_CROUCH = [
    '............',
    '............',
    '............',
    '............',
    '....2222....',
    '...233332...',
    '...232332...',
    '..22111122..',
    '.2111111132.',
    '.2111111122.',
    '..2222222...',
    '.211122112..',
    '.2112..2112.',
    '.2332..2332.',
    '.2222..2222.',
  ];
  const F_GUARD = [
    '....2222....',
    '...233332...',
    '...232332...',
    '....23322...',
    '..22111332..',
    '.211111332..',
    '.211111122..',
    '..2111112...',
    '...222222...',
    '...211112...',
    '..21122112..',
    '..211..112..',
    '..211..112..',
    '.2112..2112.',
    '.2332..2332.',
    '.2222..2222.',
  ];
  const F_HURT = [
    '..2222......',
    '.233332.....',
    '.232332.....',
    '..2332......',
    '..2211112...',
    '.211111112..',
    '..21111112..',
    '...222222...',
    '...211112...',
    '..21122112..',
    '.2112..2112.',
    '.2332..2332.',
    '.2222..2222.',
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
      mc2: 1,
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
        /* C64 Trick: 24x21 hi-res 1px ink outline overlays for 320x200 sharp fighters! */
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
        sfx('block', 1, ['C-6 4 ...', '=== . ...', EMPTY]),
        sfx('spec', 2, ['E-4 5 ...', 'A-4 5 ...', 'C-5 5 ...', '=== . ...', EMPTY]),
        sfx('ko', 3, ['A-3 6 ...', EMPTY, EMPTY, EMPTY, '=== . ...', EMPTY]),
        { name: 'fight lead b', speed: 5, steps: [57, 60, 64, 67, 65, 64, 60, 57, 55, 59, 62, 65, 64, 62, 59, 55].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'fight bass b', speed: 5, steps: [29, 41, 29, 41, 31, 43, 31, 43, 33, 45, 33, 45, 31, 43, 28, 40].flatMap((n) => [note(n, 1), EMPTY]) },
      ],
      songs: [{ name: 'fight', loop: 0, rows: [[0, 1, 2], [0, 1, 2], [7, 8, 2], [0, 1, 2]] }],
    },
  };
}

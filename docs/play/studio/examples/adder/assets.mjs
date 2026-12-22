// Adder assets - free-angle vipers in a pit (bitmap mode).
import {
  newTileset, blankRoom, setCell, COLS, EMPTY, glyph,
  hires, paint, putText, addLogoTiles, putBigWord, note, sfx,
} from '../_lib.mjs';

export function adderAssets() {
  const tiles = newTileset();
  tiles.colors = { border: 11, bg: 0, mc1: 11, mc2: 15 };
  tiles.flags = ['solid', 'flag1', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  tiles.tiles[64] = {
    name: 'bar', multi: false, color: 3, flags: 1,
    rows: ['........', '11111111', '11111111', '........', '........', '........', '........', '........'],
  };
  addLogoTiles(tiles, 80, 3);

  const map = { legend: { ' ': 32 }, rooms: [] };
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'ADDER', 3, 80);
  putText(map, title, 2, 9, 'YOUR WAY STAYS BEHIND YOU AS A WALL');
  putText(map, title, 4, 17, 'LEFT/RIGHT TURNS  GO THROUGH GAPS');
  putText(map, title, 7, 19, 'PLAYER 2 JOINS WITH PORT 1');
  for (let x = 0; x < COLS; x++) {
    setCell(map, title, x, 1, 64);
    setCell(map, title, x, 24, 64);
  }
  map.rooms.push(title);

  // A viper's head in its glow, and the word over the first player's
  const head = paint((x, y) => {
    const d = Math.hypot(x - 12, y - 10);
    if (d < 2.7) return '1';
    if (d < 5.6) return (x + y) & 1 ? '.' : '1';
    return d < 9 && !(y & 1) && ((x + (y & 2)) & 3) === 0 ? '1' : '.';
  }, false);
  const word = ['Y', 'O', 'U'].map((ch) => glyph(ch.charCodeAt(0) - 64));
  const you = [...Array(21)].map((_, y) => word.map((w) => (w[y] ?? '').padEnd(8, '.').replace(/[^1]/g, '.')).join(''));

  // Exact Rust Adder hunt_song() melody (A minor pentatonic, 138 BPM)
  const huntA = [
    57, 60, 62, 60, 57, 60, 62, 64,
    67, 0, 62, 0, 60, 0, 62, 0,
    64, 62, 60, 62, 64, 67, 69, 0,
    67, 0, 0, 0, -1, 64, 62, 60,
  ];
  const huntB = [
    69, 67, 64, 67, 69, 72, 69, 0,
    67, 0, 64, 0, 62, 0, 60, 0,
    62, 64, 62, 60, 57, 60, 62, 0,
    64, 0, 0, 0, -1, 67, 69, 0,
  ];
  const toSteps = (arr) => arr.map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY));
  const leadSteps = toSteps(huntA);
  const leadBSteps = toSteps(huntB);
  // Chords: Am, Am/G, C, G | F, C, Am, Em
  const bass = [33, 33, 45, 33, 33, 33, 31, 31, 36, 36, 48, 36, 31, 31, 43, 31];
  const bassB = [29, 29, 41, 29, 36, 36, 48, 36, 33, 33, 45, 33, 28, 28, 40, 28];
  const bassSteps = bass.flatMap((n) => [note(n, 1), EMPTY]);
  const bassBSteps = bassB.flatMap((n) => [note(n, 1), EMPTY]);
  const drumSteps = [...Array(16)].flatMap((_, i) => [i % 4 === 0 ? note(36, 2) : (i % 4 === 2 ? note(60, 3) : EMPTY), EMPTY]);

  return {
    sprites: {
      mc1: 0,
      mc2: 1,
      sprites: [
        hires('head', 3, head),
        hires('you', 1, you),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'acid', wave: 'saw', a: 0, d: 7, s: 4, r: 3, pw: 6, pwm: 2, vib: 2, arp: [0, 0], slide: 0, drum: false },
        { name: 'bass', wave: 'pulse', a: 0, d: 6, s: 2, r: 2, pw: 4, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'kick', wave: 'tri', a: 0, d: 7, s: 0, r: 0, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -40, drum: true },
        { name: 'snare', wave: 'noise', a: 0, d: 6, s: 0, r: 4, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'chime', wave: 'tri', a: 0, d: 6, s: 5, r: 5, pw: 8, pwm: 0, vib: 0, arp: [4, 7], slide: 0, drum: false },
        { name: 'crash', wave: 'noise', a: 0, d: 10, s: 0, r: 6, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
      ],
      patterns: [
        { name: 'pit lead', speed: 5, steps: leadSteps },
        { name: 'pit bass', speed: 5, steps: bassSteps },
        { name: 'pit drums', speed: 5, steps: drumSteps },
        sfx('gap', 2, ['E-5 4 ...', 'G-5 4 ...', 'B-5 4 ...', '=== . ...', EMPTY]),
        sfx('crash', 2, ['C-4 5 ...', EMPTY, EMPTY, EMPTY, '=== . ...', EMPTY]),
        sfx('win', 3, ['A-4 4 ...', 'C-5 4 ...', 'E-5 4 ...', 'A-5 4 ...', '=== . ...', EMPTY]),
        { name: 'pit lead b', speed: 5, steps: leadBSteps },
        { name: 'pit bass b', speed: 5, steps: bassBSteps },
        { name: 'viper lead', speed: 4, steps: toSteps([65, 0, 68, 72, 0, 70, 68, 65, 63, 0, 67, 70, 0, 68, 67, 0, 61, 0, 65, 68, 0, 67, 65, 61, 60, 0, 64, 67, 0, -1, 0, 0]) },
        { name: 'viper bass', speed: 4, steps: [29, 41, 29, 41, 27, 39, 27, 39, 25, 37, 25, 37, 24, 36, 24, 36].flatMap((n) => [note(n, 1), EMPTY]) },
      ],
      songs: [
        { name: 'pit', loop: 0, rows: [[0, 1, 2], [0, 1, 2], [6, 7, 2], [0, 1, 2]] },
        { name: 'viper', loop: 0, rows: [[8, 9, 2], [8, 9, 2], [6, 7, 2], [8, 9, 2]] },
      ],
    },
  };
}

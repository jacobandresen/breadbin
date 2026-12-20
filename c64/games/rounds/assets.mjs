// Rounds assets - Copenhagen dawn cargo-bike paper round (1P or 2P tandem), after blip's Rounds.
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, hires, hiresOutline, paint, BRICK, putText, addLogoTiles, putBigWord, note, sfx,
} from '../_lib.mjs';

export function roundsAssets() {
  const tiles = newTileset();
  tiles.colors = { border: 6, bg: 11, mc1: 12, mc2: 15 };
  tiles.flags = ['solid', 'sub', 'door', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  // 64: Copenhagen brick facade (terracotta & yellow windows)
  tiles.tiles[64] = { name: 'house', multi: true, color: 2, flags: 1, rows: BRICK };
  // 65: lit subscriber door (yellow)
  tiles.tiles[65] = {
    name: 'sub door', multi: false, color: 7, flags: 2,
    rows: ['11111111', '1.1111.1', '1.1111.1', '11111111', '111111.1', '11111111', '11111111', '11111111'],
  };
  // 66: delivered door (light green)
  tiles.tiles[66] = {
    name: 'done door', multi: false, color: 5, flags: 0,
    rows: ['11111111', '1......1', '1..11..1', '1.1..1.1', '1..11..1', '1......1', '11111111', '11111111'],
  };
  // 67: dark neighbour door (cyan sample)
  tiles.tiles[67] = {
    name: 'door', multi: false, color: 3, flags: 4,
    rows: ['11111111', '1......1', '1......1', '1.....11', '1......1', '1......1', '1......1', '11111111'],
  };
  // 68: grey Copenhagen pavement, in the two greys all tiles share: a one-colour tile here can only have colours 0 to 7
  tiles.tiles[68] = {
    name: 'curb', multi: true, color: 0, flags: 0,
    rows: ['2222', '2222', '2222', '2222', '2222', '2222', '2222', '3333'],
  };
  // 69: dashed road centre line
  tiles.tiles[69] = {
    name: 'dash', multi: false, color: 1, flags: 0,
    rows: ['...11...', '...11...', '...11...', '...11...', '........', '........', '........', '........'],
  };
  // 70: lit Copenhagen apartment window (warm yellow)
  tiles.tiles[70] = {
    name: 'win', multi: false, color: 7, flags: 1,
    rows: ['........', '.11..11.', '.11..11.', '.11..11.', '........', '.11..11.', '.11..11.', '........'],
  };
  // 71: round green Copenhagen street tree
  tiles.tiles[71] = {
    name: 'tree', multi: false, color: 5, flags: 0,
    rows: ['..1111..', '.111111.', '11111111', '11111111', '11111111', '11111111', '.111111.', '..1111..'],
  };
  addLogoTiles(tiles, 80, 7);

  const map = { legend: { ' ': 32 }, rooms: [] };
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'ROUNDS', 3, 80);
  putText(map, title, 5, 9, 'COPENHAGEN CARGO-BIKE PAPER ROUND');
  putText(map, title, 4, 16, 'STEER  UP/DOWN PEDAL  FIRE THROWS');
  putText(map, title, 5, 18, 'HIT YELLOW DOORS  DODGE TRAFFIC');
  for (let x = 0; x < COLS; x++) setCell(map, title, x, 24, 64);
  map.rooms.push(title);

  const street = blankRoom(map, 'street');
  for (let y = 1; y < 25; y++) {
    for (let x = 0; x < 7; x++) setCell(map, street, x, y, (x === 2 || x === 4) && (y & 1) ? 70 : 64);
    for (let x = 33; x < 40; x++) setCell(map, street, x, y, (x === 35 || x === 37) && (y & 1) ? 70 : 64);
    setCell(map, street, 7, y, (y % 5 === 0) ? 71 : 68);
    setCell(map, street, 8, y, 68);
    setCell(map, street, 31, y, 68);
    setCell(map, street, 32, y, (y % 5 === 2) ? 71 : 68);
    setCell(map, street, 20, y, 69);
  }
  map.rooms.push(street);

  // Cargo bike (Christiania bike with wooden front box!)
  const bike = paint((x, y) => {
    if (x > 14 || y > 18) return '.';
    if (y >= 2 && y <= 8 && x >= 3 && x <= 11) return '1';  // front cargo box
    if (y >= 4 && y <= 6 && x >= 5 && x <= 9) return '3';   // stacked papers
    if (y >= 9 && y <= 10 && x >= 2 && x <= 12) return '2'; // handlebars
    if (y >= 11 && y <= 17 && x >= 5 && x <= 9) return '2'; // rider & rear wheel
    return '.';
  }, true);
  const paper = paint((x, y) => (x >= 1 && x <= 6 && y >= 1 && y <= 4 ? '1' : '.'), false);
  const car = paint((x, y) => {
    if (x > 18 || y > 19) return '.';
    if (x >= 2 && x <= 16 && y >= 2 && y <= 18) {
      if (y >= 5 && y <= 8 && x >= 4 && x <= 14) return '3'; // windshield
      if ((y === 2 || y === 18) && (x === 4 || x === 14)) return '3';
      return '1';
    }
    return '.';
  }, true);
  const bundle = paint((x, y) => {
    if (x > 10 || y > 9) return '.';
    if (x >= 1 && x <= 9 && y >= 1 && y <= 8) return (x === 5 || y === 4) ? '2' : '3';
    return '.';
  }, true);

  // Breezy dawn bicycle tune
  const mel = [55, 59, 62, 67, 64, 62, 59, 62, 60, 64, 67, 64, 62, 59, 57, 55];
  const bas = [31, 38, 31, 38, 36, 43, 36, 43, 33, 40, 33, 40, 38, 45, 31, 38];
  const leadSteps = mel.flatMap((n) => [note(n, 0), EMPTY]);
  const bassSteps = bas.flatMap((n) => [note(n, 1), EMPTY]);

  return {
    sprites: {
      mc1: 0,
      mc2: 1,
      sprites: [
        mc('bike', 8, bike),
        hires('bike hi', 0, hiresOutline(bike)),
        hires('paper', 1, paper),
        mc('car', 7, car),
        mc('bundle', 7, bundle),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'bell', wave: 'tri', a: 0, d: 7, s: 4, r: 4, pw: 8, pwm: 0, vib: 2, arp: [0, 0], slide: 0, drum: false },
        { name: 'bass', wave: 'pulse', a: 0, d: 6, s: 2, r: 2, pw: 5, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'throw', wave: 'noise', a: 0, d: 3, s: 0, r: 2, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'chime', wave: 'pulse', a: 0, d: 6, s: 5, r: 5, pw: 4, pwm: 3, vib: 0, arp: [4, 7], slide: 0, drum: false },
        { name: 'crash', wave: 'noise', a: 0, d: 9, s: 0, r: 5, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
      ],
      patterns: [
        /* Exact Rust Rounds MORNING melody (Copenhagen morning ride in G major, bars 1-4 & 9-12) */
        { name: 'dawn lead', speed: 6, steps: [
          55, 0, 59, 62, 64, 0, 62, 59, 59, 0, 62, 59, 55, 0, -1, 55,
          60, 0, 64, 62, 60, 0, 59, 57, 62, 0, 0, 0, -1, 59, 60, 62,
        ].map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'dawn bass', speed: 6, steps: [31, 38, 31, 38, 28, 35, 28, 35, 36, 43, 36, 43, 38, 45, 38, 45].flatMap((n) => [note(n, 1), EMPTY]) },
        sfx('throw', 1, ['G-6 2 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('deliver', 2, ['G-5 3 ...', 'B-5 3 ...', 'D-6 3 ...', '=== . ...', EMPTY]),
        sfx('crash', 2, ['C-4 4 ...', EMPTY, EMPTY, '=== . ...', EMPTY]),
        { name: 'dawn shaker', speed: 6, steps: [...Array(16)].flatMap((_, i) => [i % 2 === 1 ? note(84, 2) : EMPTY, EMPTY]) },
        { name: 'dawn lead b', speed: 6, steps: [
          64, 0, 67, 64, 60, 0, 64, 67, 62, 0, 67, 62, 59, 0, 62, 0,
          60, 0, 64, 62, 60, 0, 57, 60, 62, 0, 66, 69, 67, 0, 66, 0,
        ].map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'dawn bass b', speed: 6, steps: [36, 43, 36, 43, 31, 38, 31, 38, 33, 40, 33, 40, 38, 45, 38, 45].flatMap((n) => [note(n, 1), EMPTY]) },
      ],
      songs: [{ name: 'dawn', loop: 0, rows: [[0, 1, 5], [0, 1, 5], [6, 7, 5], [0, 1, 5]] }],
    },
  };
}

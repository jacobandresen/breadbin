// Rounds assets - Copenhagen dawn cargo-bike paper round (1P or 2P tandem).
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, hires, hiresOutline, paint, putText, addLogoTiles, putBigWord, note, sfx,
} from '../_lib.mjs';

export function roundsAssets() {
  const tiles = newTileset();
  // Copenhagen street palette: '.'=darkgrey asphalt, '2'=grey stone/shade, '3'=lightgrey pavement, '1'=tile color(0..7)
  tiles.colors = { border: 0, bg: 11, mc1: 12, mc2: 15 };
  tiles.flags = ['solid', 'sub', 'door', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  // 64: Warm Copenhagen brick/terracotta facade (smooth shaded courses, not noisy)
  tiles.tiles[64] = {
    name: 'house', multi: true, color: 2, flags: 1,
    rows: ['1111', '1111', '1111', '1211', '1111', '1111', '1111', '2222'],
  };
  // 65: Lit subscriber door (warm yellow doorway)
  tiles.tiles[65] = {
    name: 'sub door', multi: false, color: 7, flags: 2,
    rows: ['11111111', '1.1111.1', '1.1111.1', '11111111', '111111.1', '11111111', '11111111', '11111111'],
  };
  // 66: Delivered door (green checkmark)
  tiles.tiles[66] = {
    name: 'done door', multi: false, color: 5, flags: 0,
    rows: ['11111111', '1......1', '1..11..1', '1.1..1.1', '1..11..1', '1......1', '11111111', '11111111'],
  };
  // 67: Dark neighbour door (blue/cyan sample door)
  tiles.tiles[67] = {
    name: 'door', multi: false, color: 3, flags: 4,
    rows: ['11111111', '1......1', '1......1', '1.....11', '1......1', '1......1', '1......1', '11111111'],
  };
  // 68: Bright light-grey Copenhagen pavement slabs ('3'=lightgrey, '2'=grey joint)
  tiles.tiles[68] = {
    name: 'curb', multi: true, color: 0, flags: 0,
    rows: ['3333', '3333', '3333', '3333', '3333', '3333', '3333', '2332'],
  };
  // 69: Dashed white road centreline
  tiles.tiles[69] = {
    name: 'dash', multi: false, color: 1, flags: 0,
    rows: ['...11...', '...11...', '...11...', '...11...', '...11...', '........', '........', '........'],
  };
  // 70: Warm lit Copenhagen apartment window ('1'=yellow glass, '.'=dark frame, '2'=grey sill)
  tiles.tiles[70] = {
    name: 'win', multi: true, color: 7, flags: 1,
    rows: ['2222', '.11.', '.11.', '.11.', '....', '.11.', '.11.', '2222'],
  };
  // 71: Round green Copenhagen street tree on lightgrey pavement ('1'=green canopy, '3'=lightgrey pavement, '.'=shadow)
  tiles.tiles[71] = {
    name: 'tree', multi: true, color: 5, flags: 0,
    rows: ['3113', '1111', '1111', '1111', '1111', '111.', '311.', '33.3'],
  };
  // 72: Nyboder golden-ochre Copenhagen terrace facade ('1'=yellow, '3'=cream highlight, '2'=grey cornice)
  tiles.tiles[72] = {
    name: 'ochre', multi: true, color: 7, flags: 1,
    rows: ['1111', '1311', '1111', '1111', '1131', '1111', '1111', '2222'],
  };
  // 73: Left pavement kerb edge meeting cycle lane ('3'=lightgrey curb, '2'=grey shadow, '1'=black gutter)
  tiles.tiles[73] = {
    name: 'kerb l', multi: true, color: 0, flags: 0,
    rows: ['332.', '332.', '332.', '332.', '332.', '332.', '332.', '221.'],
  };
  // 74: Right pavement kerb edge meeting cycle lane
  tiles.tiles[74] = {
    name: 'kerb r', multi: true, color: 0, flags: 0,
    rows: ['.233', '.233', '.233', '.233', '.233', '.233', '.233', '.122'],
  };
  // 75: Cycle lane painted white edge line on asphalt
  tiles.tiles[75] = {
    name: 'lane l', multi: false, color: 1, flags: 0,
    rows: ['......1.', '......1.', '......1.', '......1.', '......1.', '......1.', '......1.', '......1.'],
  };
  // 76: Cycle lane right painted white edge line
  tiles.tiles[76] = {
    name: 'lane r', multi: false, color: 1, flags: 0,
    rows: ['.1......', '.1......', '.1......', '.1......', '.1......', '.1......', '.1......', '.1......'],
  };
  // 77: Zebra pedestrian crosswalk bars (white on asphalt)
  tiles.tiles[77] = {
    name: 'zebra', multi: false, color: 1, flags: 0,
    rows: ['........', '.111111.', '.111111.', '.111111.', '.111111.', '.111111.', '........', '........'],
  };
  // 78: Copenhagen blue cycle crossing strip ('1'=blue, '3'=white/lightgrey dashes)
  tiles.tiles[78] = {
    name: 'crossing', multi: true, color: 6, flags: 0,
    rows: ['3113', '1111', '1111', '3113', '1111', '1111', '3113', '1111'],
  };
  // 79: Road wear / subtle asphalt sheen ('2'=grey track)
  tiles.tiles[79] = {
    name: 'asphalt', multi: true, color: 0, flags: 0,
    rows: ['..2.', '..2.', '....', '..2.', '..2.', '....', '..2.', '....'],
  };
  // 80: HUD gold coin
  tiles.tiles[80] = {
    name: 'coin', multi: false, color: 7, flags: 0,
    rows: ['........', '..1111..', '.11..11.', '.11.111.', '.111.11.', '.11..11.', '..1111..', '........'],
  };
  // 81: HUD red heart
  tiles.tiles[81] = {
    name: 'heart', multi: false, color: 2, flags: 0,
    rows: ['........', '.11..11.', '11111111', '11111111', '11111111', '.111111.', '..1111..', '...11...'],
  };
  // 82: Green park lawn tile ('1'=green grass, '3'=path edge)
  tiles.tiles[82] = {
    name: 'lawn', multi: true, color: 5, flags: 0,
    rows: ['1111', '1111', '11.1', '1111', '1.11', '1111', '1111', '1111'],
  };
  // 83: Warm stone-grey & muted plaster Copenhagen facade ('2'=grey plaster, '3'=lightgrey trim, '1'=terracotta cornice)
  tiles.tiles[83] = {
    name: 'cream', multi: true, color: 2, flags: 1,
    rows: ['2222', '2322', '2222', '2222', '2232', '2222', '2222', '1111'],
  };
  addLogoTiles(tiles, 84, 7);

  const map = { legend: { ' ': 32 }, rooms: [] };
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'ROUNDS', 3, 84);
  putText(map, title, 5, 9, 'COPENHAGEN CARGO-BIKE PAPER ROUND');
  putText(map, title, 4, 16, 'STEER  UP/DOWN PEDAL  FIRE THROWS');
  putText(map, title, 5, 18, 'HIT YELLOW DOORS  DODGE TRAFFIC');
  for (let x = 0; x < COLS; x++) setCell(map, title, x, 24, x & 1 ? 64 : 72);
  map.rooms.push(title);

  const street = blankRoom(map, 'street');
  for (let y = 1; y < 24; y++) {
    const wallL = [64, 72, 83][(y >> 2) % 3];
    const wallR = [72, 83, 64][((y + 2) >> 2) % 3];
    for (let x = 0; x < 6; x++) setCell(map, street, x, y, (x === 2 || x === 4) && (y & 1) ? 70 : wallL);
    for (let x = 34; x < 40; x++) setCell(map, street, x, y, (x === 35 || x === 37) && (y & 1) ? 70 : wallR);
    // Wide lightgrey Copenhagen pavements + curb street trees + kerbs
    setCell(map, street, 6, y, 68);
    setCell(map, street, 7, y, 68);
    setCell(map, street, 8, y, (y % 5 === 0) ? 71 : 68);
    setCell(map, street, 9, y, 73);
    setCell(map, street, 30, y, 74);
    setCell(map, street, 31, y, (y % 5 === 2) ? 71 : 68);
    setCell(map, street, 32, y, 68);
    setCell(map, street, 33, y, 68);
    // Cycle track edge lines & road markings
    setCell(map, street, 11, y, 75);
    setCell(map, street, 28, y, 76);
    if (y === 10) {
      setCell(map, street, 10, y, 78);
      setCell(map, street, 29, y, 78);
      for (let x = 12; x <= 27; x++) if (x & 1) setCell(map, street, x, y, 77);
    } else {
      setCell(map, street, 15, y, 79);
      setCell(map, street, 24, y, 79);
      if (y & 1) setCell(map, street, 20, y, 69);
    }
  }
  map.rooms.push(street);

  // Cargo bike (Christiania bike with warm wooden front box + stacked white papers)
  const bike = paint((x, y) => {
    if (x > 14 || y > 18) return '.';
    if (y >= 2 && y <= 8 && x >= 3 && x <= 11) return '1';  // front cargo box
    if (y >= 4 && y <= 6 && x >= 5 && x <= 9) return '3';   // stacked papers
    if (y >= 9 && y <= 10 && x >= 2 && x <= 12) return '2'; // handlebars
    if (y >= 11 && y <= 17 && x >= 5 && x <= 9) return '2'; // rider & rear wheel
    return '.';
  }, true);
  const paper = paint((x, y) => (x >= 1 && x <= 6 && y >= 1 && y <= 4 ? '1' : '.'), false);
  // Copenhagen yellow bus / sedan sprite (dark windshield & wheels, bright roof shine)
  const car = paint((x, y) => {
    if (x > 18 || y > 19) return '.';
    if ((x === 1 || x === 17) && ((y >= 4 && y <= 7) || (y >= 13 && y <= 16))) return '2'; // wheels
    if (x >= 2 && x <= 16 && y >= 2 && y <= 18) {
      if (y >= 5 && y <= 7 && x >= 4 && x <= 14) return '2';  // front windshield
      if (y >= 14 && y <= 15 && x >= 5 && x <= 13) return '2'; // rear window
      if (y >= 9 && y <= 12 && x >= 5 && x <= 13) return '3';  // sunlit roof panel
      if ((y === 2 || y === 18) && (x === 4 || x === 14)) return '3'; // headlights / taillights
      return '1';
    }
    return '.';
  }, true);
  const bundle = paint((x, y) => {
    if (x > 10 || y > 9) return '.';
    if (x >= 1 && x <= 9 && y >= 1 && y <= 8) return (x === 5 || y === 4) ? '2' : '3';
    return '.';
  }, true);

  return {
    sprites: {
      mc1: 0,
      mc2: 1,
      sprites: [
        mc('bike', 2, bike),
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
        // Copenhagen morning ride in G major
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
        // Mid-week upbeat Copenhagen rush in C major
        { name: 'rush lead', speed: 5, steps: [
          60, 0, 64, 67, 72, 0, 67, 64, 65, 0, 69, 67, 64, 0, -1, 0,
          62, 0, 65, 69, 67, 0, 64, 62, 60, 0, 64, 67, 60, 0, -1, 0,
        ].map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'rush bass', speed: 5, steps: [36, 43, 36, 43, 29, 36, 36, 43, 38, 45, 31, 38, 36, 43, 36, 43].flatMap((n) => [note(n, 1), EMPTY]) },
        // Weekend breezy D-major ride
        { name: 'sunday lead', speed: 6, steps: [
          62, 0, 66, 69, 74, 0, 69, 66, 67, 0, 71, 69, 66, 0, -1, 0,
          64, 0, 67, 71, 69, 0, 66, 64, 62, 0, 66, 69, 62, 0, -1, 0,
        ].map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'sunday bass', speed: 6, steps: [38, 45, 38, 45, 31, 38, 38, 45, 33, 40, 33, 40, 38, 45, 38, 45].flatMap((n) => [note(n, 1), EMPTY]) },
      ],
      songs: [
        { name: 'dawn', loop: 0, rows: [[0, 1, 5], [0, 1, 5], [6, 7, 5], [0, 1, 5]] },
        { name: 'rush', loop: 0, rows: [[8, 9, 5], [8, 9, 5], [6, 7, 5], [8, 9, 5]] },
        { name: 'sunday', loop: 0, rows: [[10, 11, 5], [10, 11, 5], [6, 7, 5], [10, 11, 5]] },
      ],
    },
  };
}

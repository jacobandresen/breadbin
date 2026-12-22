// Blank starter project assets.
import { newTileset, blankRoom, setCell, COLS, ROWS, EMPTY, mc, BLOCK, BRICK } from '../_lib.mjs';

const HERO = [
  '....2222....', '..22111122..', '.2111113332.', '.2111113232.', '21211113332.', '21111111112.', '.2111111112.',
  '.2111122222.', '.21111111122', '.2211111112.', '2112111112..', '.2.21111112.', '...2111112..',
];

export function blankAssets() {
  const tiles = newTileset();
  tiles.colors = { border: 6, bg: 0, mc1: 11, mc2: 12 };
  tiles.tiles[64] = { name: 'ground', multi: true, color: 5, flags: 1, rows: BLOCK };
  tiles.tiles[65] = { name: 'brick', multi: true, color: 2, flags: 1, rows: BRICK };
  const map = { legend: { ' ': 32 }, rooms: [] };
  const room = blankRoom(map, 'start');
  for (let x = 0; x < COLS; x++) for (const y of [ROWS - 2, ROWS - 1]) setCell(map, room, x, y, 64);
  for (let x = 6; x < 14; x++) setCell(map, room, x, 17, 65);
  for (let x = 24; x < 34; x++) setCell(map, room, x, 13, 65);
  map.rooms.push(room);
  return {
    sprites: {
      mc1: 0,
      mc2: 1,
      sprites: [
        mc('hero', 13, [...HERO, '...2111112..', '..221..221..', '..222..222..'], true),
        mc('hero walk', 13, [...HERO, '..21111112..', '.221...2212.', '.222....222.'], true),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'lead', wave: 'pulse', a: 0, d: 9, s: 6, r: 4, pw: 8, pwm: 2, vib: 3, arp: [0, 0], slide: 0, drum: false },
        { name: 'bass', wave: 'saw', a: 0, d: 6, s: 4, r: 2, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'blip', wave: 'tri', a: 0, d: 6, s: 0, r: 4, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
      ],
      patterns: [
        { name: 'tune', speed: 8, steps: ['C-4 0 ...', EMPTY, 'E-4 0 ...', EMPTY, 'G-4 0 ...', EMPTY, 'E-4 0 ...', EMPTY, 'A-4 0 ...', EMPTY, 'G-4 0 ...', EMPTY, 'E-4 0 ...', EMPTY, '=== . ...', EMPTY] },
        { name: 'bass', speed: 8, steps: ['C-2 1 ...', EMPTY, 'C-3 1 ...', EMPTY, 'G-2 1 ...', EMPTY, 'C-3 1 ...', EMPTY, 'A-2 1 ...', EMPTY, 'A-3 1 ...', EMPTY, 'G-2 1 ...', EMPTY, 'G-3 1 ...', EMPTY] },
        { name: 'blip', speed: 1, steps: ['C-5 2 U20', EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, '=== . ...', EMPTY] },
      ],
      songs: [{ name: 'tune', loop: 0, rows: [[0, 1, -1]] }],
    },
  };
}

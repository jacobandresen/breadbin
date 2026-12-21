// Kubo assets - a stair of cubes to hop over, for one or two.
import {
  newTileset, blankRoom, COLS, EMPTY,
  mc, paint, putText, addLogoTiles, putBigWord, note, sfx,
} from '../_lib.mjs';

export function kuboAssets() {
  const tiles = newTileset();
  tiles.colors = { border: 6, bg: 0, mc1: 11, mc2: 15 };
  tiles.flags = ['solid', 'flag1', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  // Isometric cube tiles (hires so we can recolour each cube top freely with bb_set_tile_col!)
  tiles.tiles[64] = {
    name: 'top l', multi: false, color: 14, flags: 0,
    rows: ['.......1', '.....111', '...11111', '.1111111', '.1111111', '...11111', '.....111', '.......1'],
  };
  tiles.tiles[65] = {
    name: 'top m', multi: false, color: 14, flags: 0,
    rows: ['11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111'],
  };
  tiles.tiles[66] = {
    name: 'top r', multi: false, color: 14, flags: 0,
    rows: ['1.......', '111.....', '11111...', '1111111.', '1111111.', '11111...', '111.....', '1.......'],
  };
  tiles.tiles[67] = {
    name: 'side l', multi: false, color: 6, flags: 0,
    rows: ['11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '.1111111', '...11111'],
  };
  tiles.tiles[68] = {
    name: 'side r', multi: false, color: 11, flags: 0,
    rows: ['11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '1111111.', '11111...'],
  };
  tiles.tiles[69] = {
    name: 'crack', multi: false, color: 12, flags: 0,
    rows: ['111.1111', '11.11111', '111.11.1', '1111.111', '11.111.1', '111.1111', '1111.111', '11.11111'],
  };
  // What a cube does, drawn dark on its top: two tiles for a lamp, a switch and a spring.
  const top = (name, ...rows) => ({ name, multi: false, color: 14, flags: 0, rows });
  tiles.tiles[70] = top('crack 2', '11.1.111', '1.1.1.11', '.11.1.1.', '1.1.11.1', '11.1.1.1', '1.11.111', '11.1.1.1', '1.11.111');
  tiles.tiles[71] = top('lamp', '11111111', '111111..', '1111..11', '1111.111', '1111.111', '1111..11', '111111..', '11111111');
  tiles.tiles[72] = top('lamp r', '11111111', '..111111', '11..1111', '111.1111', '111.1111', '11..1111', '..111111', '11111111');
  tiles.tiles[73] = top('switch', '11111111', '1111....', '1111.111', '1111.1..', '1111.1..', '1111.111', '1111....', '11111111');
  tiles.tiles[74] = top('switch r', '11111111', '....1111', '111.1111', '111.1111', '111.1111', '111.1111', '....1111', '11111111');
  tiles.tiles[75] = top('spring', '11111111', '1111....', '11111111', '11111...', '1111.111', '11111...', '1111....', '11111111');
  tiles.tiles[76] = top('spring r', '11111111', '....1111', '111.1111', '...11111', '11111111', '...11111', '....1111', '11111111');
  tiles.tiles[77] = top('balloon', '...11111', '..111111', '.111..11', '.11.1111', '.1111111', '.1111111', '..111111', '...11111');
  tiles.tiles[78] = top('balloon r', '111.....', '1111....', '11111...', '11111...', '11111...', '11111...', '1111....', '111.....');
  tiles.tiles[79] = top('balloon string', '.....111', '.......1', '.......1', '......1.', '......1.', '.......1', '.......1', '......1.');
  tiles.tiles[80] = top('balloon end', '1.......', ...Array(7).fill('........'));
  tiles.tiles[81] = {
    name: 'coin', multi: false, color: 7, flags: 0,
    rows: ['........', '..1111..', '.11..11.', '.11.111.', '.111.11.', '.11..11.', '..1111..', '........'],
  };
  tiles.tiles[82] = {
    name: 'heart', multi: false, color: 2, flags: 0,
    rows: ['........', '.11..11.', '11111111', '11111111', '11111111', '.111111.', '..1111..', '...11...'],
  };
  addLogoTiles(tiles, 84, 7);

  const map = { legend: { ' ': 32 }, rooms: [] };
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'KUBO', 3, 84);
  putText(map, title, 7, 9, 'HOP EVERY CUBE TO LIGHT IT');
  putText(map, title, 4, 15, 'STICK: HOP TO THE NEAREST CORNER');
  putText(map, title, 4, 16, 'FIRE: STOMP, ONCE A STAGE');
  putText(map, title, 4, 17, 'A BALLOON TAKES YOU BACK TO THE TOP');
  putText(map, title, 4, 18, 'PORT 1: FIRE TO JOIN');
  for (let x = 0; x < COLS; x++) {
    // subtle stars
    if ((x & 3) === 1) title.rows[1] = `${title.rows[1].slice(0, x)}.${title.rows[1].slice(x + 1)}`;
  }
  map.rooms.push(title);

  const board = blankRoom(map, 'board');
  map.rooms.push(board);

  // Sprites: the two heroes (round, an antenna light on top), the five dangers and the star
  const kubo = paint((x, y) => {
    if (Math.hypot(x - 12, y - 3) < 2.2) return '3'; // antenna bulb
    if (x >= 11 && x <= 13 && y >= 4 && y <= 7) return '2';
    const d = Math.hypot((x - 12) / 6.5, (y - 12) / 5.5);
    if (d < 1) {
      if (Math.hypot(x - 10, y - 11) < 1.3 || Math.hypot(x - 14, y - 11) < 1.3) return '3';
      return '1';
    }
    if (y >= 17 && y <= 19 && ((x >= 8 && x <= 10) || (x >= 14 && x <= 16))) return '2';
    return '.';
  }, true);
  const shadow = paint((x, y) => {
    const d = Math.hypot((x - 12) / 6, (y - 11) / 6);
    if (d < 1) {
      if (Math.hypot(x - 10, y - 10) < 1.3 || Math.hypot(x - 14, y - 10) < 1.3) return '3';
      return '1';
    }
    if (y >= 16 && y <= 19 && (Math.floor(x / 3) & 1)) return '1';
    return '.';
  }, true);
  const die = paint((x, y) => {
    if (x < 6 || x > 18 || y < 5 || y > 17) return '.';
    if (Math.hypot(x - 9, y - 8) < 1.3 || Math.hypot(x - 15, y - 8) < 1.3 ||
        Math.hypot(x - 12, y - 11) < 1.3 ||
        Math.hypot(x - 9, y - 14) < 1.3 || Math.hypot(x - 15, y - 14) < 1.3) return '3';
    if (x < 7 || x > 17 || y < 6 || y > 16) return '2';
    return '1';
  }, true);
  const dimmer = paint((x, y) => {
    if (Math.hypot((x - 12) / 3, (y - 11) / 5) < 1) return '2';
    if (Math.hypot((x - 7) / 4.5, (y - 10) / 3.5) < 1 || Math.hypot((x - 17) / 4.5, (y - 10) / 3.5) < 1) return '1';
    if (Math.hypot(x - 11, y - 8) < 1 || Math.hypot(x - 13, y - 8) < 1) return '3';
    return '.';
  }, true);

  const glitch = paint((x, y) => {
    if (x < 6 || x > 17 || y < 5 || y > 17) return '.';
    if (y >= 9 && y <= 11 && ((x >= 8 && x <= 9) || (x >= 14 && x <= 15))) return '3';
    if (y === 15 && x > 7 && x < 16) return '3';
    return (Math.floor(x / 2) * 5 + y * 3) % 7 < 2 ? '.' : '1';
  }, true);
  const comet = paint((x, y) => {
    if (Math.hypot(x - 12, y - 14) < 3) return '3';
    if (Math.hypot(x - 12, y - 13) < 5) return '1';
    return y < 11 && Math.abs(x - 12) < (y - 1) / 2.4 && (x + y) % 3 ? '1' : '.';
  }, true);
  const star = paint((x, y) => {
    const a = Math.atan2(y - 10, x - 12) + Math.PI / 2, r = Math.hypot(x - 12, y - 10);
    return r < 4 + 4.5 * Math.abs(Math.cos(a * 2.5)) ** 2 ? (r < 3 ? '3' : '1') : '.';
  }, true);

  // Bouncy marimba-like tune
  const mel = [60, 64, 67, 72, 67, 64, 62, 65, 69, 74, 69, 65, 67, 71, 74, 72];
  const bas = [36, 43, 36, 43, 38, 45, 38, 45, 41, 48, 41, 48, 43, 50, 43, 48];
  const leadSteps = mel.flatMap((n) => [note(n - 12, 0), EMPTY]);
  const bassSteps = bas.flatMap((n) => [note(n, 1), EMPTY]);

  return {
    sprites: {
      mc1: 0,
      mc2: 1,
      sprites: [
        mc('kubo', 8, kubo),
        mc('kubo 2', 13, kubo),
        mc('shadow', 11, shadow),
        mc('die', 1, die),
        mc('dimmer', 4, dimmer),
        mc('glitch', 10, glitch),
        mc('comet', 8, comet),
        mc('star', 7, star),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'plip', wave: 'tri', a: 0, d: 7, s: 2, r: 3, pw: 8, pwm: 0, vib: 2, arp: [0, 0], slide: 0, drum: false },
        { name: 'bass', wave: 'pulse', a: 0, d: 6, s: 2, r: 2, pw: 5, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'boing', wave: 'tri', a: 0, d: 6, s: 0, r: 3, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 28, drum: false },
        { name: 'chime', wave: 'pulse', a: 0, d: 6, s: 5, r: 5, pw: 4, pwm: 3, vib: 0, arp: [4, 7], slide: 0, drum: false },
        { name: 'stomp', wave: 'noise', a: 0, d: 8, s: 0, r: 5, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'fall', wave: 'saw', a: 0, d: 10, s: 0, r: 4, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -26, drum: false },
      ],
      patterns: [
        { name: 'hop lead', speed: 6, steps: [
          60, 64, 0, 62, 65, 0, 64, 67, 65, 0, 64, 0, 62, 0, -1, 0,
          62, 65, 0, 64, 67, 0, 65, 69, 67, 0, 65, 0, 64, 0, -1, 0,
        ].map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'hop bass', speed: 6, steps: [36, 43, 36, 43, 38, 45, 31, 38, 38, 45, 38, 45, 31, 38, 36, 43].flatMap((n) => [note(n, 1), EMPTY]) },
        sfx('hop', 1, ['C-4 2 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('light', 1, ['C-5 3 ...', 'G-5 3 ...', '=== . ...', EMPTY]),
        sfx('stomp', 2, ['C-3 4 ...', EMPTY, EMPTY, '=== . ...', EMPTY]),
        sfx('fall', 2, ['C-5 5 ...', ...Array(10).fill(EMPTY), '=== . ...', EMPTY]),
        sfx('clear', 3, ['C-5 3 ...', 'E-5 3 ...', 'G-5 3 ...', 'C-6 3 ...', '=== . ...', EMPTY]),
        { name: 'hop beat', speed: 6, steps: [...Array(16)].flatMap((_, i) => [i % 4 === 0 ? note(36, 4) : (i % 2 === 1 ? note(72, 4) : EMPTY), EMPTY]) },
        { name: 'hop lead b', speed: 6, steps: [
          60, 64, 0, 62, 65, 0, 64, 67, 69, 0, 67, 65, 64, 0, 62, 0,
          65, 64, 62, 60, 62, 0, 59, 0, 60, 0, 0, 0, -1, 0, 0, 0,
        ].map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'hop bass b', speed: 6, steps: [36, 43, 36, 43, 29, 36, 36, 43, 38, 45, 31, 38, 36, 43, 36, 43].flatMap((n) => [note(n, 1), EMPTY]) },
        /* Stage track 2: G-major tropical groove */
        { name: 'tropic lead', speed: 6, steps: [
          67, 0, 71, 74, 0, 71, 69, 0, 67, 69, 71, 0, 69, 0, -1, 0,
          64, 0, 67, 71, 0, 69, 67, 0, 66, 0, 69, 0, 67, 0, -1, 0,
        ].map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'tropic bass', speed: 6, steps: [31, 38, 31, 38, 36, 43, 38, 45, 28, 35, 36, 43, 38, 45, 31, 38].flatMap((n) => [note(n, 1), EMPTY]) },
        /* Stage track 3: A-minor funky bassline */
        { name: 'funk lead', speed: 5, steps: [
          69, 0, 72, 0, 76, 72, 74, 0, 72, 0, 69, 67, 69, 0, -1, 0,
          65, 0, 69, 0, 72, 69, 71, 0, 67, 0, 71, 0, 69, 0, -1, 0,
        ].map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY)) },
        { name: 'funk bass', speed: 5, steps: [33, 40, 33, 45, 36, 43, 38, 45, 29, 36, 31, 38, 33, 40, 33, 45].flatMap((n) => [note(n, 1), EMPTY]) },
        /* Rising pentatonic chimes for consecutive cube lights */
        sfx('light 2', 1, ['D-5 3 ...', 'A-5 3 ...', '=== . ...', EMPTY]),
        sfx('light 3', 1, ['E-5 3 ...', 'B-5 3 ...', '=== . ...', EMPTY]),
        sfx('light 4', 1, ['G-5 3 ...', 'D-6 3 ...', '=== . ...', EMPTY]),
      ],
      songs: [
        { name: 'hop', loop: 0, rows: [[0, 1, 7], [0, 1, 7], [8, 9, 7], [0, 1, 7]] },
        { name: 'tropic', loop: 0, rows: [[10, 11, 7], [10, 11, 7], [8, 9, 7], [10, 11, 7]] },
        { name: 'funk', loop: 0, rows: [[12, 13, 7], [12, 13, 7], [10, 11, 7], [12, 13, 7]] },
      ],
    },
  };
}

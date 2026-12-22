// Warlock assets - torchlit dungeon maze shooter (1P or 2P co-op).
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, hires, paint, putText, addLogoTiles, putBigWord, note, sfx, COIN, HEART,
} from '../_lib.mjs';
import { FIGURES } from './figures.mjs';

/** A figure's two sprites, the black one that goes on top first; with `flip` each is followed by its mirror image. */
const figure = (key, flip = false) => {
  const { color, over, under } = FIGURES[key];
  const name = key.replaceAll('_', ' ');
  return [hires(name, 0, over, flip), mc(`${name} under`, color, under, flip)];
};

export function warlockAssets() {
  const tiles = newTileset();
  tiles.colors = { border: 0, bg: 0, mc1: 11, mc2: 12 };
  tiles.flags = ['solid', 'flag1', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];
  const put = (n, name, color, list) => { tiles.tiles[n] = { name, multi: false, color, flags: 0, rows: list }; };
  /** A picture of w by h tiles from n on, row by row, from what fn gives for each pixel. */
  const picture = (n, name, color, w, h, fn) => {
    for (let i = 0; i < w * h; i++) {
      put(n + i, i ? '' : name, color, [...Array(8)].map((_, y) => [...Array(8)].map((_, x) => (fn((i % w) * 8 + x, Math.floor(i / w) * 8 + y) ? '1' : '.')).join('')));
    }
  };

  // The floor's flagstones, 32 by 32 pixels that join up with themselves: lit, and as they show in the dark.
  const STONES = [[4, 3], [15, 5], [26, 2], [9, 13], [21, 14], [31, 12], [3, 21], [14, 23], [25, 22], [8, 30], [20, 31]];
  const stone = (x, y) => {
    const d = STONES.flatMap(([sx, sy]) => {
      const dx = ((x - sx + 48) % 32) - 16, dy = ((y - sy + 48) % 32) - 16;
      return [[Math.hypot(dx, dy * 1.15), dx + dy]];
    }).sort((a, b) => a[0] - b[0]);
    return { edge: d[1][0] - d[0][0], side: d[0][1] };
  };
  picture(96, 'floor', 9, 4, 4, (x, y) => {
    const { edge, side } = stone(x, y);
    if (edge < 1.7) return false;
    return (edge < 3.6 && side < 0) || (side > 4 ? (x + y * 2) % 4 === 0 : (x + y) % 2 === 0);
  });
  picture(112, 'dark_floor', 11, 4, 4, (x, y) => {
    const { edge, side } = stone(x, y);
    return edge >= 1.7 && ((edge < 3.4 && side < -1 && (x + y) % 2 === 0) || (x * 5 + y * 11) % 23 === 0);
  });

  // The walls from above: black, with a worn rim where they end. ledge_left + 1 has it at the top, + 2 at the side.
  for (let k = 0; k < 4; k++) {
    picture(128 + k, k ? '' : 'ledge_left', 12, 1, 1, (x, y) => (k & 1 && y === 0) || (k & 2 && x === 0));
    picture(132 + k, k ? '' : 'ledge_right', 12, 1, 1, (x, y) => (k & 1 && y === 0) || (k & 2 && x === 7));
  }
  picture(136, 'bricks', 12, 2, 1, (x, y) => y === 0 || (y > 1 && y < 5 ? x % 8 !== 7 && (y < 4 || x % 2) : y > 4 && (x + 4) % 8 !== 7 && (y < 7 && (y < 6 || x % 2))));
  picture(138, 'dark_bricks', 6, 2, 1, (x, y) => (y < 3 ? x % 8 !== 7 && (x + y) % 2 : y > 3 && y < 7 && (x + 4) % 8 !== 7 && (x + y) % 2));
  put(140, 'torch', 7, ['...1....', '..11....', '..111...', '.11111..', '.11111..', '..111...', '...1....', '...1....']);
  put(141, 'banner', 2, ['11111111', '.111111.', '.111111.', '.11..11.', '.1....1.', '.11..11.', '.1....1.', '.111111.']);
  put(142, 'banner_end', 2, ['.111111.', '.111111.', '.11..11.', '.1....1.', '........', '........', '........', '........']);

  // What stands on the floor, a cell of two by two tiles each.
  const cell = (n, name, color, list) => picture(n, name, color, 2, 2, (x, y) => list[y][x] === '1');
  cell(144, 'candles', 7, [
    '......1.........', '......1.........', '.....11..1......', '.....11..1......', '......1..11.....', '..1......11..1..', '..1...11..1..1..', '..1...11.....1..',
    '......11..11....', '..11..11..11.11.', '..11..11..11.11.', '..11.111..11.11.', '..11.1111111.11.', '.1111111111111..', '..1111111111111.', '....11111111....']);
  const slab = ['......111.......', '.....11111......', '....1111111.....', '...111111111....', '...1111.1111....', '...111...111....', '...11..1..11....', '...1111.1111....',
    '...111...111....', '...11..1..11....', '...1111.1111....', '...1111.1111....', '...111111111....', '...111111111....', '..11111111111...', '..11111111111...'];
  cell(148, 'cursed', 4, slab);
  cell(152, 'lit', 7, slab.map((r, y) => (y < 14 && y % 4 === 1 ? `1${r.slice(1, 14)}1.` : r)));
  picture(156, 'way_shut', 12, 2, 2, (x, y) => x < 1 || x > 14 || y < 1 || y > 14 || (x > 2 && x < 13 && y > 2 && y < 13 && (x % 3 === 0 || y === 7)));
  picture(160, 'way_down', 7, 2, 2, (x, y) => x < 1 || x > 14 || y < 1 || y > 14 || (x > 2 && x < 13 && y > 2 && y < 13 && y % 3 !== 2 && x > y - 8));
  picture(164, 'gate', 14, 2, 2, (x, y) => {
    const u = x - 7.5, v = y - 7.5, r = Math.hypot(u, v), a = Math.atan2(v, u) / (2 * Math.PI) * 3 + r / 7;
    return (r > 1 && r < 6 && ((a % 1) + 1) % 1 < 0.38) || (r > 6.7 && r < 8 && (x + y) % 4 === 0);
  });
  picture(168, 'circle', 4, 2, 2, (x, y) => {
    const u = x - 7.5, v = y - 7.5, r = Math.hypot(u, v);
    return (r > 6.6 && r < 7.7) || (r > 4 && r < 5) || r < 1.2 || (r > 5 && r < 6.6 && Math.abs(Math.atan2(v, u) * 4 / Math.PI % 1) < 0.3);
  });
  cell(172, 'flask', 7, [
    '................', '......1111......', '......1111......', '.......11.......', '......1..1......', '......1..1......', '.....1....1.....', '....1......1....',
    '...1.11....1....', '...1.1111.111...', '...1111111111...', '...1111111111...', '....11111111....', '.....111111.....', '................', '................']);
  picture(176, 'bones', 15, 2, 1, (x, y) => (Math.hypot(x - 10.5, y - 3) < 3.4 && !((x === 9 || x === 12) && (y === 2 || y === 3))) || Math.abs(y - 6 + x / 4) < 0.8 && x < 7 || (y === 6 && x > 8 && x < 13 && x % 2));
  const SKULL = [
    '..1.............................', '..111...........................', '...1111....1111111..............', '....111111111111111111..........',
    '......111111..1111111111........', '.......1111....111111111111.....', '.......11111..111111111111111...', '........1111111111111111111.11..',
    '....1111111111111111111111111111', '..111111111...........1111111111', '.1111..1111111111111.1.1.1.1.11.', '...11...11.1.1.1.1.1.1.1.1.1....',
    '........1111..................1.', '.........1111111111111111111111.', '...........1111111111111111111..', '................................'];
  picture(178, 'skull', 15, 4, 2, (x, y) => SKULL[y][x] === '1');

  // The panel: a gold frame, and small pictures.
  picture(186, 'edge', 8, 1, 1, (x) => x === 3 || x === 4);
  ['top_left', 'top', 'top_right', 'left', 'right', 'low_left', 'low', 'low_right'].forEach((name, k) => {
    const [px, py] = [[4, 4], [0, 4], [-4, 4], [4, 0], [-4, 0], [4, -4], [0, -4], [-4, -4]][k];
    picture(188 + k, `frame_${name}`, 8, 1, 1, (x, y) => {
      const u = px ? (px > 0 ? x : 7 - x) : 9, v = py ? (py > 0 ? y : 7 - y) : 9;
      return u >= 4 && v >= 4 && (u < 6 || v < 6);
    });
  });
  picture(196, 'hat', 14, 2, 1, (x, y) => (y < 6 ? Math.abs(x - 7 - (5 - y) / 2) < 0.6 + y / 1.7 : y === 7 || (x > 1 && x < 13)));
  put(198, 'imp', 2, ['1......1', '11.11.11', '.111111.', '11.11.11', '11111111', '1.1..1.1', '..1111..', '..1..1..']);
  put(199, 'slab', 4, ['..111...', '.11111..', '.11.11..', '.1...1..', '.11.11..', '.11.11..', '.11111..', '1111111.']);
  put(200, 'heart', 2, HEART);
  put(201, 'coin', 7, COIN);
  put(202, 'orb', 14, ['..1111..', '.1....1.', '1..11..1', '1.1111.1', '1.1111.1', '1..11..1', '.1....1.', '..1111..']);
  addLogoTiles(tiles, 80, 4); // also the panel's map, four cells to a tile

  // The title: the word over a cellar, which main.c lights.
  const map = { legend: { ' ': 32 }, rooms: [] };
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'WARLOCK', 2, 80);
  putText(map, title, 9, 7, 'CANDLELIT MAZE SHOOTER');
  for (let x = 0; x < COLS; x++) {
    setCell(map, title, x, 16, 138 + (x & 1));
    setCell(map, title, x, 17, x % 10 === 4 ? 140 : x % 10 === 9 ? 141 : 136 + (x & 1));
    for (let y = 18; y < 25; y++) setCell(map, title, x, y, 96 + (y & 3) * 4 + (x & 3));
    if (x % 10 === 9) setCell(map, title, x, 18, 142);
  }
  const place = (x, y, n, w, h) => { for (let i = 0; i < w * h; i++) setCell(map, title, x + (i % w), y + Math.floor(i / w), n + i); };
  place(1, 22, 144, 2, 2);
  place(37, 21, 144, 2, 2);
  place(5, 23, 178, 4, 2);
  place(20, 20, 148, 2, 2);
  map.rooms.push(title);

  const ball = (turn) => paint((x, y) => {
    const d = Math.hypot(x - 12, y - 10.5), a = Math.atan2(y - 10.5, x - 12);
    return d < 3 ? '3' : d < 5.2 || (d < 8.5 && Math.cos(a * 4 + turn * Math.PI) > 0.5) ? '1' : '.';
  }, true);
  const burst = (r) => paint((x, y) => {
    const d = Math.hypot(x - 12, y - 10.5), a = Math.atan2(y - 10.5, x - 12);
    return d < r && d > r - 6 && Math.cos(a * 8 + r) > 0 ? (d < r - 3 ? '3' : '1') : '.';
  }, true);

  // Haunting D-minor cellar theme
  const mel = [50, 53, 57, 62, 60, 57, 55, 53, 50, 52, 53, 57, 55, 53, 52, 49];
  const bas = [26, 38, 26, 38, 29, 41, 29, 41, 31, 43, 31, 43, 33, 45, 33, 45];
  const leadSteps = mel.flatMap((n) => [note(n, 0), EMPTY]);
  const bassSteps = bas.flatMap((n) => [note(n, 1), EMPTY]);

  return {
    sprites: {
      mc1: 8,
      mc2: 1,
      sprites: [
        ...figure('wizard'), ...figure('wizard_step'), ...figure('wizard_up'), ...figure('wizard_up_step'), ...figure('wizard_cast'),
        ...figure('wizard_right', true), ...figure('wizard_right_step', true), ...figure('wizard_right_cast', true),
        ...figure('imp'), ...figure('imp_flap'), ...figure('wraith'), ...figure('wraith_drift'),
        ...figure('hound', true), ...figure('hound_run', true), ...figure('hound_leap', true),
        ...figure('gargoyle'), ...figure('gargoyle_spread'), ...figure('warlock'), ...figure('warlock_cast'),
        ...figure('whelp', true), ...figure('whelp_flap', true),
        mc('bolt', 7, ball(0)),
        mc('bolt turned', 7, ball(1)),
        mc('burst', 7, burst(7)),
        mc('burst 2', 8, burst(10)),
        mc('burst 3', 2, burst(12)),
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

// Serpent assets - a snake in a sunny meadow.
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, paint, putText, addLogoTiles, putBigWord, note, sfx, COIN, HEART,
} from '../_lib.mjs';

export function serpentAssets() {
  const tiles = newTileset();
  // The lawn is the background colour (light green, set by the game); leaves and the snake are green with the shared
  // brown as their shade, and rocks the shared grey.
  tiles.colors = { border: 0, bg: 0, mc1: 9, mc2: 12 };
  tiles.flags = ['solid', 'wall', 'body', 'food', 'flag4', 'flag5', 'flag6', 'flag7'];
  const put = (n, name, multi, color, flags, list) => { tiles.tiles[n] = { name, multi, color, flags, rows: list }; };
  // Cell cx, cy of a multicolour picture given as a function of screen pixels
  const cell = (fn, cx = 0, cy = 0) => [...Array(8)].map((_, y) => [0, 1, 2, 3].map((x) => fn(cx * 8 + x * 2 + 1, cy * 8 + y + 0.5)).join(''));

  // Round leafy bushes, lit from the top left: three cells by two along the top and bottom, two by two at the sides
  const bush = (wide, rx, ry) => (x, y) => {
    let ink = '2';
    for (let i = 0; i < 3; i++) { // the one to the right lies over its neighbour
      const u = (x - (i - 0.5) * wide) / rx, v = (y - 8) / ry, up = 1 - u * u - v * v;
      if (up < 0) continue;
      const leaf = ((Math.floor(x / 2) * 7 + Math.floor(y / 2) * 5) % 9) / 9 - 0.5;
      const light = -0.55 * u - 0.65 * v + 0.45 * Math.sqrt(up) + leaf * 0.5;
      ink = light > 0.72 ? '.' : light > 0.02 ? '1' : '2';
    }
    return ink;
  };
  const side = (x, y) => bush(16, 9, 8.5)(y, x);
  for (let i = 0; i < 6; i++) put(100 + i, i ? '' : 'hedge', true, 5, 3, cell(bush(24, 14, 8.5), i % 3, i > 2 ? 1 : 0));
  for (let i = 0; i < 4; i++) put(106 + i, i ? '' : 'hedge_side', true, 5, 3, cell(side, i % 2, i >> 1));

  // A boulder: grey, lit white, in its own shadow
  put(65, 'rock', true, 1, 3, ['.33.', '3113', '3133', '3333', '3333', '3332', '2322', '.22.']);

  // The snake: a round body between the sides of its cell that it joins (0 up, 1 right, 2 down, 3 left)
  const TO = [[0, -1], [1, 0], [0, 1], [-1, 0]];
  const snake = (sides, tail) => {
    const inside = (x, y) => sides.some((s) => {
      const [dx, dy] = TO[s], u = x - 4, v = y - 4;
      const along = Math.max(0, u * dx + v * dy);
      return Math.hypot(u - along * dx, v - along * dy) < (tail ? 1.6 + along * 0.7 : 4.1);
    });
    return cell((x, y) => (!inside(x, y) ? '.' : !inside(x + 2, y) || !inside(x, y + 1) || (!tail && x === 3 && y === 3.5) ? '2' : '1'));
  };
  put(66, 'head', true, 5, 5, snake([1, 3]));
  put(67, 'body', true, 5, 5, snake([1, 3]));
  put(110, 'body_v', true, 5, 5, snake([0, 2]));
  for (let i = 0; i < 4; i++) {
    put(111 + i, i ? '' : 'turn', true, 5, 5, snake([i, (i + 1) & 3]));
    put(115 + i, i ? '' : 'tail', true, 5, 5, snake([i], true));
  }
  // 68: the apple, under its sprite
  put(68, 'apple', true, 2, 8, ['....', '.11.', '1111', '1111', '1111', '1111', '.11.', '....']);

  // The lawn: sunlight in two strengths, blades, flowers, and the shade under the hedge
  put(69, 'sun', false, 7, 0, ['1.1.1.1.', '........', '.1.1.1.1', '........', '1.1.1.1.', '........', '.1.1.1.1', '........']);
  put(75, 'sun_thin', false, 7, 0, ['1...1...', '........', '........', '........', '..1...1.', '........', '........', '........']);
  put(73, 'blades', false, 5, 0, ['........', '........', '......1.', '.1...1..', '.11.11..', '..111...', '........', '........']);
  put(70, 'flower', false, 1, 0, ['........', '..1.....', '.1.1....', '..1.....', '........', '......1.', '........', '........']);
  put(76, 'poppy', false, 2, 0, ['........', '........', '....11..', '....11..', '........', '........', '........', '........']);
  put(74, 'shade', false, 5, 0, ['11111111', '1.1.1.1.', '........', '........', '........', '........', '........', '........']);
  // 71: HUD gold coin
  tiles.tiles[71] = {
    name: 'coin', multi: false, color: 7, flags: 0,
    rows: COIN,
  };
  // 72: HUD red heart
  tiles.tiles[72] = {
    name: 'heart', multi: false, color: 2, flags: 0,
    rows: HEART,
  };
  addLogoTiles(tiles, 80, 5);

  const map = { legend: { ' ': 32 }, rooms: [] };

  // The hedge all round, two cells thick, under the line for the score
  const hedge = (room) => {
    for (let y = 1; y < 25; y++) {
      for (let x = 0; x < COLS; x++) {
        const row = y < 3 ? y - 1 : y > 22 ? y - 23 : -1;
        if (row >= 0) setCell(map, room, x, y, 100 + row * 3 + (x % 3));
        else if (x < 2 || x > 37) setCell(map, room, x, y, 106 + (x & 1) + ((y + 1) & 1) * 2);
      }
    }
  };
  // The lawn: soft patches of sun, with a few flowers and blades
  const lawn = (room, y0) => {
    for (let y = y0; y < 23; y++) {
      for (let x = 2; x < 38; x++) {
        const h = Math.floor(Math.abs(Math.sin(x * 12.9898 + y * 78.233) * 43758.5453) % 1 * 256);
        const light = Math.sin(x * 0.31 + y * 0.2) + Math.sin(y * 0.53 - x * 0.12 + 1) + Math.sin(x * 0.83 + y * 0.6) * 0.5 + h / 300 - 0.4;
        let t = light > 0.9 ? 69 : light > 0.1 ? 75 : 32;
        if (h < 9) t = 73;
        else if (h < 14) t = 70;
        else if (h < 17) t = 76;
        if (y === 3) t = 74;
        setCell(map, room, x, y, t);
      }
    }
  };
  const title = blankRoom(map, 'title');
  hedge(title);
  lawn(title, 17);
  for (let y = 4; y < 17; y++) for (let x = 0; x < COLS; x++) setCell(map, title, x, y, 32);
  putBigWord(map, title, 'SERPENT', 5, 80);
  putText(map, title, 9, 10, 'EAT APPLES  GROW LONG');
  putText(map, title, 5, 12, 'CATCH THE GOLDEN MOUSE FOR 50');
  map.rooms.push(title);
  const meadow = blankRoom(map, 'meadow');
  hedge(meadow);
  lawn(meadow, 3);
  map.rooms.push(meadow);

  // Sprites, the middle of each at 12, 10 of its picture: a head for each way, a link of the title's snake, and what
  // lies on the lawn. Black outlines, white lights.
  const art = (fn) => paint((x, y) => fn((x & ~1) - 11, y - 10), true);
  const disc = (x, y, r) => Math.hypot(x, y) < r;
  const face = ([dx, dy]) => art((x, y) => {
    const f = x * dx + y * dy, s = Math.abs(x * dy - y * dx); // forward and sideways
    if (disc(f - 3, s - 3, 1.2)) return '2';
    if (disc(f - 2, s - 3, 2.2)) return '3';
    return disc(x, y, 6) ? '1' : disc(x, y, 7.2) ? '2' : '.';
  });
  const link = art((x, y) => (disc(x, y, 5.6) ? (disc(x + 1, y + 2, 1.5) ? '3' : '1') : disc(x, y, 7) ? '2' : '.'));
  const apple = art((x, y) => {
    if (x >= -1 && x <= 1 && y >= -7 && y < -3) return '2';
    if (disc(x + 3, y + 1, 1.5)) return '3';
    return disc(x * 0.85, y, 4.8) ? '1' : disc(x * 0.85, y, 6) ? '2' : '.';
  });
  const mouse = art((x, y) => {
    if (x === 5 && y === -0.5) return '2';
    if (disc(x - 1, y + 4, 2)) return '3';
    if (disc(x * 0.65, y, 4)) return '1';
    if (x < -5 && y === 1.5) return '2';
    return disc(x * 0.65, y, 5) ? '2' : '.';
  });
  const shears = art((x, y) => {
    if (y < 1 && y > -8 && Math.abs(Math.abs(x) + y * 0.6 + 0.4) < 1.6) return '3';
    const r = Math.hypot(Math.abs(x) - 4, y - 4);
    return r < 3.4 && r > 1.4 ? '1' : r < 4.4 && r > 1.4 ? '2' : '.';
  });

  // Exact Rust Serpent stroll_song() melody (C major, 120 BPM, bars 1-8)
  const strollA = [
    55, 60, 0, 60, 62, 64, 0, 60,
    62, 0, 60, 0, 57, 0, 55, -1,
    55, 60, 0, 60, 62, 64, 0, 67,
    65, 0, 64, 0, 62, 0, 0, -1,
  ];
  const strollB = [
    55, 60, 0, 60, 62, 64, 0, 60,
    62, 0, 60, 0, 57, 0, 55, 0,
    57, 0, 60, 0, 62, 0, 64, 62,
    60, 0, 0, 0, -1, 0, 0, 0,
  ];
  const toSteps = (arr) => arr.map((n) => (n > 0 ? note(n, 0) : n < 0 ? '=== . ...' : EMPTY));
  const leadSteps = toSteps(strollA);
  const leadBSteps = toSteps(strollB);
  // Exact Rust Serpent stroll_song() chord bass: C, F/C, C, G | C, F/C, F/G, C
  const bas = [36, 43, 36, 43, 29, 36, 36, 43, 36, 43, 36, 43, 31, 38, 31, 38];
  const basB = [36, 43, 36, 43, 29, 36, 36, 43, 29, 36, 31, 38, 36, 43, 36, 43];
  const bassSteps = bas.flatMap((n) => [note(n, 1), EMPTY]);
  const bassBSteps = basB.flatMap((n) => [note(n, 1), EMPTY]);
  const drumSteps = [...Array(16)].flatMap((_, i) => [i % 2 === 0 ? note(36, 2) : note(72, 3), EMPTY]);

  return {
    sprites: {
      mc1: 0,
      mc2: 1,
      sprites: [
        ...['up', 'right', 'down', 'left'].map((way, i) => mc(`head_${way}`, 5, face(TO[i]))),
        mc('link', 5, link),
        mc('apple', 2, apple),
        mc('mouse', 7, mouse),
        mc('shears', 3, shears),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'flute', wave: 'tri', a: 0, d: 8, s: 6, r: 4, pw: 8, pwm: 0, vib: 3, arp: [0, 0], slide: 0, drum: false },
        { name: 'pluck', wave: 'pulse', a: 0, d: 6, s: 2, r: 3, pw: 5, pwm: 1, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'kick', wave: 'tri', a: 0, d: 6, s: 0, r: 0, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -38, drum: true },
        { name: 'hat', wave: 'noise', a: 0, d: 2, s: 0, r: 2, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'chime', wave: 'pulse', a: 0, d: 6, s: 5, r: 5, pw: 4, pwm: 3, vib: 0, arp: [4, 7], slide: 0, drum: false },
        { name: 'ouch', wave: 'saw', a: 0, d: 9, s: 0, r: 4, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -24, drum: false },
      ],
      patterns: [
        { name: 'stroll lead', speed: 6, steps: leadSteps },
        { name: 'stroll bass', speed: 6, steps: bassSteps },
        { name: 'stroll drums', speed: 6, steps: drumSteps },
        sfx('eat', 1, ['C-5 4 ...', 'G-5 4 ...', '=== . ...', EMPTY]),
        sfx('mouse', 2, ['E-5 4 ...', 'G-5 4 ...', 'B-5 4 ...', 'E-6 4 ...', '=== . ...', EMPTY]),
        sfx('snip', 1, ['C-6 3 ...', EMPTY, 'G-5 3 ...', '=== . ...', EMPTY]),
        sfx('level', 3, ['C-5 4 ...', 'E-5 4 ...', 'G-5 4 ...', 'C-6 4 ...', '=== . ...', EMPTY]),
        sfx('ouch', 2, ['C-4 5 D22', ...Array(10).fill(EMPTY), '=== . ...', EMPTY]),
        { name: 'stroll lead b', speed: 6, steps: leadBSteps },
        { name: 'stroll bass b', speed: 6, steps: bassBSteps },
        /* Level 2: G-major upbeat bounce */
        { name: 'bounce lead', speed: 6, steps: toSteps([67, 0, 71, 74, 0, 71, 69, 0, 67, 69, 71, 0, 69, 0, -1, 0, 64, 0, 67, 71, 0, 69, 67, 0, 66, 0, 69, 0, 67, 0, -1, 0]) },
        { name: 'bounce bass', speed: 6, steps: [31, 38, 31, 38, 36, 43, 38, 45, 28, 35, 36, 43, 38, 45, 31, 38].flatMap((n) => [note(n, 1), EMPTY]) },
        /* Level 3: F-major playful groove */
        { name: 'groove lead', speed: 6, steps: toSteps([65, 0, 69, 72, 0, 69, 67, 0, 69, 0, 67, 0, 65, 0, -1, 0, 62, 0, 65, 69, 0, 67, 65, 0, 64, 0, 67, 0, 65, 0, -1, 0]) },
        { name: 'groove bass', speed: 6, steps: [29, 36, 29, 36, 34, 41, 36, 43, 26, 33, 34, 41, 36, 43, 29, 36].flatMap((n) => [note(n, 1), EMPTY]) },
        /* Level 4: D-minor brisk sprint */
        { name: 'sprint lead', speed: 5, steps: toSteps([62, 65, 69, 0, 74, 72, 69, 0, 67, 69, 70, 0, 69, 0, -1, 0, 62, 65, 69, 0, 72, 70, 69, 0, 67, 65, 64, 0, 62, 0, -1, 0]) },
        { name: 'sprint bass', speed: 5, steps: [26, 38, 26, 38, 29, 41, 31, 43, 34, 46, 33, 45, 26, 38, 26, 38].flatMap((n) => [note(n, 1), EMPTY]) },
      ],
      songs: [
        { name: 'stroll', loop: 0, rows: [[0, 1, 2], [0, 1, 2], [8, 9, 2], [0, 1, 2]] },
        { name: 'bounce', loop: 0, rows: [[10, 11, 2], [10, 11, 2], [8, 9, 2], [10, 11, 2]] },
        { name: 'groove', loop: 0, rows: [[12, 13, 2], [12, 13, 2], [8, 9, 2], [12, 13, 2]] },
        { name: 'sprint', loop: 0, rows: [[14, 15, 2], [14, 15, 2], [10, 11, 2], [14, 15, 2]] },
      ],
    },
  };
}

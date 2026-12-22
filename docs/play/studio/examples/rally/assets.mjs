// Rally assets - table tennis for 1P vs CPU or 2P local.
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, hires, paint, putText, addLogoTiles, putBigWord, note, sfx,
} from '../_lib.mjs';

export function rallyAssets() {
  const tiles = newTileset();
  tiles.colors = { border: 6, bg: 0, mc1: 11, mc2: 15 };
  tiles.flags = ['solid', 'flag1', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  // Top/bottom court rail and dashed centre net (matching Rust Rally's sleek dark-ink look)
  tiles.tiles[64] = {
    name: 'rail', multi: false, color: 6, flags: 1,
    rows: ['11111111', '........', '........', '........', '........', '........', '........', '........'],
  };
  tiles.tiles[65] = {
    name: 'net', multi: false, color: 6, flags: 0,
    rows: ['...11...', '...11...', '...11...', '...11...', '........', '........', '........', '........'],
  };
  // Subtle dark-ink centre court circle tiles (8x8 hires arcs in darkgrey)
  const circleRows = (cx0, cy0) => Array.from({ length: 8 }, (_, py) => {
    let row = '';
    for (let px = 0; px < 8; px++) {
      const d = Math.hypot((cx0 * 8 + px) - 28, (cy0 * 8 + py) - 28);
      row += Math.abs(d - 22.5) < 0.85 ? '1' : '.';
    }
    return row;
  });
  let nextCircle = 66;
  const circleCells = [];
  for (let cy = 0; cy < 7; cy++) {
    for (let cx = 0; cx < 7; cx++) {
      const rows = circleRows(cx, cy);
      if (!rows.some((r) => r.includes('1'))) continue;
      // Merge with net on middle column (cx === 3)
      if (cx === 3) {
        for (let py = 0; py < 4; py++) {
          rows[py] = `${rows[py].slice(0, 3)}11${rows[py].slice(5)}`;
        }
      }
      tiles.tiles[nextCircle] = { name: `ring_${cx}_${cy}`, multi: false, color: 6, flags: 0, rows };
      circleCells.push([17 + cx, 10 + cy, nextCircle]);
      nextCircle++;
    }
  }
  // A faint blue glow over the middle of the court, in two strengths
  tiles.tiles[94] = {
    name: 'glow_far', multi: false, color: 6, flags: 0,
    rows: ['1.......', '........', '........', '........', '....1...', '........', '........', '........'],
  };
  tiles.tiles[95] = {
    name: 'glow', multi: false, color: 6, flags: 0,
    rows: ['1...1...', '........', '..1...1.', '........', '1...1...', '........', '..1...1.', '........'],
  };
  addLogoTiles(tiles, 96, 7);

  const map = { legend: { ' ': 32 }, rooms: [] };

  // Title room
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'RALLY', 3, 96);
  putText(map, title, 8, 9, 'TABLE TENNIS  FIRST TO 7');
  putText(map, title, 7, 19, 'P1: PORT 2   P2: PORT 1');
  putText(map, title, 12, 17, 'UP/DOWN TO PICK');
  for (let x = 0; x < COLS; x++) {
    setCell(map, title, x, 1, 64);
    setCell(map, title, x, 24, 64);
  }
  map.rooms.push(title);

  // Court room
  const court = blankRoom(map, 'court');
  for (let y = 3; y < 24; y++) {
    for (let x = 0; x < 40; x++) {
      const dx = (x - 20) * 0.62;
      const dy = y - 13;
      const d = dx * dx + dy * dy;
      if (d < 140) setCell(map, court, x, y, d < 60 ? 95 : 94);
    }
  }
  for (let x = 0; x < COLS; x++) {
    setCell(map, court, x, 2, 64);
    setCell(map, court, x, 24, 64);
  }
  for (let y = 3; y < 24; y++) setCell(map, court, 20, y, 65);
  for (const [x, y, t] of circleCells) setCell(map, court, x, y, t);
  map.rooms.push(court);

  // Bats, white with the player's colour on the side that hits; the ball; its halo; and the light of a hit
  const pad = (lit) => paint((x, y) => {
    if (x < 2 || x > 9 || y > 13) return '.';
    if (x === lit) return '1';
    return x === 12 - lit ? '2' : '3';
  }, true);
  const ball = paint((x, y) => (Math.hypot(x - 4, y - 4) <= 3.3 ? '1' : '.'), false);
  const glow = (r) => paint((x, y) => {
    const d = Math.hypot(x - 12, y - 10.5) / r, i = Math.floor(x), j = Math.floor(y);
    if (d > 1) return '.';
    return (d < 0.6 ? (i + j) % 2 === 0 : j % 2 === 0 && (i + j) % 4 === 0) ? '1' : '.';
  }, false);

  // Music: Rally's Em-Am four-on-the-floor hook (E4 G4 B4 G4 + galloping bass)
  const leadSteps = [];
  const hook = [52, 55, 59, 55]; // E4 G4 B4 G4
  for (let bar = 0; bar < 4; bar++) {
    for (let s = 0; s < 16; s++) {
      if (s % 4 === 0) leadSteps.push(note(hook[(s / 4) | 0] + (bar >= 2 ? 12 : 0), 0));
      else if (s % 4 === 3) leadSteps.push('=== . ...');
      else leadSteps.push(EMPTY);
    }
  }
  const bassHit = [1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1];
  const bassSteps = [];
  for (let bar = 0; bar < 4; bar++) {
    const root = bar < 2 ? 28 : 33; // E2, A2
    for (let s = 0; s < 16; s++) bassSteps.push(bassHit[s] ? note(root, 1) : EMPTY);
  }
  const drumSteps = [];
  for (let bar = 0; bar < 4; bar++) {
    for (let s = 0; s < 16; s++) {
      if (s % 4 === 0) drumSteps.push(note(36, 2));
      else if (s === 4 || s === 12) drumSteps.push(note(60, 3));
      else if (s & 1) drumSteps.push(note(84, 4));
      else drumSteps.push(EMPTY);
    }
  }

  return {
    sprites: {
      mc1: 15,
      mc2: 1,
      sprites: [
        mc('pad l', 3, pad(9)),
        mc('pad r', 10, pad(3)),
        hires('ball', 1, ball),
        hires('halo', 12, glow(9)),
        hires('hit', 2, glow(10.5)),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'lead', wave: 'saw', a: 0, d: 8, s: 5, r: 4, pw: 6, pwm: 2, vib: 2, arp: [0, 0], slide: 0, drum: false },
        { name: 'bass', wave: 'pulse', a: 0, d: 6, s: 2, r: 2, pw: 4, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'kick', wave: 'tri', a: 0, d: 7, s: 0, r: 0, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -42, drum: true },
        { name: 'clap', wave: 'noise', a: 0, d: 6, s: 0, r: 5, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'hat', wave: 'noise', a: 0, d: 2, s: 0, r: 2, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'ping', wave: 'pulse', a: 0, d: 5, s: 0, r: 3, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'chime', wave: 'tri', a: 0, d: 6, s: 6, r: 6, pw: 8, pwm: 0, vib: 2, arp: [4, 7], slide: 0, drum: false },
      ],
      patterns: [
        { name: 'rally lead', speed: 4, steps: leadSteps },
        { name: 'rally bass', speed: 4, steps: bassSteps },
        { name: 'rally drums', speed: 4, steps: drumSteps },
        sfx('hit l', 1, ['C-5 5 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('hit r', 1, ['G-5 5 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('wall', 1, ['E-4 5 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('point', 3, ['G-4 6 ...', 'B-4 6 ...', 'E-5 6 ...', '=== . ...', EMPTY]),
        sfx('win', 4, ['E-5 6 ...', 'G-5 6 ...', 'B-5 6 ...', 'E-6 6 ...', EMPTY, '=== . ...', EMPTY]),
        { name: 'rally lead b', speed: 4, steps: [...Array(4)].flatMap((_, bar) => {
          const h = bar < 2 ? [55, 59, 62, 64] : [57, 60, 64, 67];
          return [...Array(16)].map((__, s) => (s % 4 === 0 ? note(h[(s / 4) | 0], 0) : s % 4 === 3 ? '=== . ...' : EMPTY));
        }) },
        { name: 'rally bass b', speed: 4, steps: [...Array(4)].flatMap((_, bar) => {
          const root = bar < 2 ? 31 : 33; // G2, A2
          return bassHit.map((hit) => (hit ? note(root, 1) : EMPTY));
        }) },
        { name: 'match lead', speed: 3, steps: leadSteps },
        { name: 'match bass', speed: 3, steps: bassSteps },
        { name: 'match drums', speed: 3, steps: drumSteps },
      ],
      songs: [
        { name: 'theme', loop: 0, rows: [[0, 1, 2], [0, 1, 2], [8, 9, 2], [0, 1, 2]] },
        { name: 'match', loop: 0, rows: [[10, 11, 12], [10, 11, 12]] },
      ],
    },
  };
}

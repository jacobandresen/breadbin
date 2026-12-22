// Orbit assets - Gyruss-style tube shooter (1P or 2P co-op).
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, hires, paint, putText, addLogoTiles, putBigWord, note, sfx,
} from '../_lib.mjs';

export function orbitAssets() {
  const tiles = newTileset();
  tiles.colors = { border: 0, bg: 0, mc1: 11, mc2: 15 };
  tiles.flags = ['solid', 'flag1', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  tiles.tiles[64] = {
    name: 'rule', multi: false, color: 14, flags: 0,
    rows: ['........', '11111111', '........', '........', '........', '........', '........', '........'],
  };
  addLogoTiles(tiles, 80, 3);

  const map = { legend: { ' ': 32 }, rooms: [] };
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'ORBIT', 3, 80);
  putText(map, title, 5, 9, '100 LIGHT-HOURS HOME ON ONE COIN');
  putText(map, title, 4, 16, 'STICK: FLY THE RIM   FIRE: SHOOT');
  putText(map, title, 4, 17, 'HOLD FIRE: CANNON, WHEN IT IS FULL');
  for (let x = 0; x < COLS; x++) {
    setCell(map, title, x, 1, 64);
    setCell(map, title, x, 24, 64);
  }
  map.rooms.push(title);

  // The rocket, on 16 places round the rim: it points to the middle. Along it u, across it v.
  const rocket = (i) => paint((x, y) => {
    const a = ((i + 8) * Math.PI * 2) / 16;
    const [dx, dy] = [x - 12, y - 10.5];
    const u = dx * Math.cos(a) + dy * Math.sin(a);
    const v = Math.abs(dy * Math.cos(a) - dx * Math.sin(a));
    if (u > 9.5 || u < -9.5) return '.';
    if (u < -5.5 && v < 1.6) return '2'; // its flame
    if (u < -1 && u > -8 && v < 7.2 + u * 0.35 && v > 2.4) return '2'; // fins
    if (v > 3.4 - Math.max(0, u - 2) * 0.42 || u < -6) return '.';
    return u > 6 ? '2' : u > 0.5 && u < 4 && v < 1.7 ? '3' : '1';
  }, true);
  // A round beetle, a rock and an explosion, each in three sizes
  const foe = (r) => paint((x, y) => {
    const [dx, dy] = [x - 12, y - 10.5];
    const d = Math.hypot(dx / (r * 1.25), dy / r);
    if (d < 1) {
      if (dy < -r * 0.25 && Math.abs(Math.abs(dx) - r * 0.5) < Math.max(1, r * 0.24)) return '3';
      return dy > -r * 0.2 && (Math.abs(dx) < 1 || Math.abs(dy - r * 0.35) < 0.6) ? '2' : '1';
    }
    return d < 1.4 && Math.abs(dx) > r * 0.8 && Math.round(dy + r) % 4 === 0 ? '2' : '.';
  }, true);
  const rock = (r) => paint((x, y) => {
    const [dx, dy] = [x - 12, y - 10.5];
    const a = Math.atan2(dy, dx);
    if (Math.hypot(dx / 1.2, dy) > r * (0.88 + 0.13 * Math.sin(a * 5 + 1))) return '.';
    return Math.hypot(dx / 1.2 - r * 0.3, dy + r * 0.2) < r * 0.28 || dx + dy > r * 0.95 ? '2' : '1';
  }, true);
  const boom = (r0, r1) => paint((x, y) => {
    const d = Math.hypot(x - 12, (y - 10.5) * 1.1);
    const a = Math.atan2(y - 10.5, x - 12);
    if (d < r0 * 0.55 && r0 > 3) return (x + y) % 4 < 2 ? '1' : '.';
    if (d > r0 && d < r1) return d > r1 - 1.6 ? '2' : '1';
    return d < r1 + 2.6 && d > r1 + 0.6 && Math.abs(Math.sin(a * 5)) < 0.35 ? '2' : '.';
  }, true);
  const bolt = paint((x, y) => (Math.hypot(x - 12, y - 10.5) < 2.6 ? '1' : '.'), false);
  const shot = paint((x, y) => (x >= 1 && x <= 3 && y >= 1 && y <= 3 ? '1' : '.'), false);

  // Driving D-minor Toccata-inspired SID arpeggio
  const mel = [62, 60, 62, 57, 55, 57, 53, 55, 57, 62, 65, 64, 62, 60, 58, 57];
  const bas = [26, 38, 26, 38, 29, 41, 29, 41, 31, 43, 31, 43, 33, 45, 33, 45];
  const leadSteps = mel.flatMap((n) => [note(n, 0), EMPTY]);
  const bassSteps = bas.flatMap((n) => [note(n, 1), EMPTY]);
  const drumSteps = [...Array(16)].flatMap((_, i) => [i % 2 === 0 ? note(36, 2) : note(72, 3), EMPTY]);

  return {
    sprites: {
      mc1: 2,
      mc2: 3,
      sprites: [
        ...[...Array(16)].map((_, i) => mc(`ship ${i}`, 1, rocket(i))),
        ...[3, 5.5, 8].map((r, i) => mc(`foe ${['far', 'mid', 'near'][i]}`, 8, foe(r))),
        ...[3, 5.5, 8.5].map((r, i) => mc(`rock ${['far', 'mid', 'near'][i]}`, 15, rock(r))),
        mc('boom 1', 7, boom(0, 5)),
        mc('boom 2', 8, boom(4, 7.5)),
        mc('boom 3', 8, boom(7, 8.6)),
        hires('bolt', 10, bolt),
        hires('shot', 7, shot),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'toccata', wave: 'pulse', a: 0, d: 7, s: 5, r: 3, pw: 4, pwm: 3, vib: 2, arp: [0, 0], slide: 0, drum: false },
        { name: 'bass', wave: 'saw', a: 0, d: 6, s: 3, r: 2, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'kick', wave: 'tri', a: 0, d: 7, s: 0, r: 0, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -40, drum: true },
        { name: 'hat', wave: 'noise', a: 0, d: 2, s: 0, r: 2, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'pew', wave: 'pulse', a: 0, d: 4, s: 0, r: 2, pw: 4, pwm: 0, vib: 0, arp: [0, 0], slide: -28, drum: false },
        { name: 'boom', wave: 'noise', a: 0, d: 9, s: 0, r: 5, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'cannon', wave: 'saw', a: 0, d: 10, s: 6, r: 6, pw: 8, pwm: 0, vib: 6, arp: [4, 7], slide: -18, drum: false },
      ],
      patterns: [
        { name: 'orbit lead', speed: 4, steps: leadSteps },
        { name: 'orbit bass', speed: 4, steps: bassSteps },
        { name: 'orbit drums', speed: 4, steps: drumSteps },
        sfx('pew', 1, ['E-6 4 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('boom', 2, ['C-4 5 ...', EMPTY, EMPTY, '=== . ...', EMPTY]),
        sfx('cannon', 2, ['D-5 6 ...', EMPTY, EMPTY, EMPTY, '=== . ...', EMPTY]),
        { name: 'orbit lead b', speed: 4, steps: [55, 58, 62, 67, 65, 62, 58, 55, 53, 57, 60, 65, 64, 60, 57, 52].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'orbit bass b', speed: 4, steps: [31, 43, 31, 43, 29, 41, 29, 41, 26, 38, 26, 38, 28, 40, 28, 40].flatMap((n) => [note(n, 1), EMPTY]) },
        /* High-energy C-minor warp drive for alternating stops */
        { name: 'warp lead', speed: 4, steps: [60, 63, 67, 72, 70, 67, 63, 60, 58, 62, 65, 70, 67, 65, 62, 58].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'warp bass', speed: 4, steps: [24, 36, 24, 36, 22, 34, 22, 34, 20, 32, 20, 32, 19, 31, 19, 31].flatMap((n) => [note(n, 1), EMPTY]) },
      ],
      songs: [
        { name: 'orbit', loop: 0, rows: [[0, 1, 2], [0, 1, 2], [6, 7, 2], [0, 1, 2]] },
        { name: 'warp', loop: 0, rows: [[8, 9, 2], [8, 9, 2], [6, 7, 2], [8, 9, 2]] },
      ],
    },
  };
}

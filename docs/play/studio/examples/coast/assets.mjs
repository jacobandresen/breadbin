// Coast assets - OutRun-style summer road trip with 3 radio SID tunes.
import {
  newTileset, blankRoom,
  mc, hires, paint, scene, putText, addLogoTiles, putBigWord, note, sfx, EMPTY, COIN,
} from '../_lib.mjs';

/**
 * The road's edges and lane lines as multicolour tiles ('.' road, '1' land, '2' shoulder, '3' white line). The road is
 * 14 rows of lines that all start at the horizon's middle and move a whole number `s` of pixels per screen line, so a
 * line crosses every row with the same s + 1 tiles. src/main.c finds them by this order.
 */
function addRoadTiles(tiles, first) {
  let next = first;
  const cross = (slopes, wides, spare, ink) => [false, true].forEach((left) => wides.forEach((wide) => slopes.forEach((s) => {
    for (let k = 0; k <= s + (wide && spare); k++) {
      const row = (y) => [0, 1, 2, 3].map((x) => ink((left ? k * 8 + 7 - x * 2 : k * 8 + x * 2) - s * y, wide)).join('');
      tiles.tiles[next++] = { name: '', multi: true, color: 5, flags: 0, rows: [...Array(8)].map((_, y) => row(y)) };
    }
  })));
  cross([1, 2, 3, 4, 5], [0, 1], 1, (x, wide) => (x < 0 ? '.' : x < (wide ? 4 : 2) ? '3' : x < (wide ? 16 : 6) ? '2' : '1'));
  cross([0, 1, 2, 3], [0, 1], 0, (x, wide) => (x >= 0 && x < (wide ? 5 : 2) ? '3' : '.'));
  return next;
}

export function coastAssets() {
  const tiles = newTileset();
  tiles.colors = { border: 0, bg: 3, mc1: 15, mc2: 1 };
  tiles.flags = ['solid', 'flag1', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];
  const tile = (n, name, color, rows) => { tiles.tiles[n] = { name, multi: rows[0].length === 4, color, flags: 0, rows }; };
  tile(64, 'land', 5, ['1111', '1121', '1111', '1111', '1111', '2111', '1111', '1111']);
  tile(65, 'coin', 7, COIN);
  tile(66, 'bottle', 3, ['...11...', '...11...', '..1111..', '..1111..', '..1111..', '..1111..', '..1111..', '........']);
  addLogoTiles(tiles, 67, 7);
  const sky = addRoadTiles(tiles, 83);

  const map = { legend: { ' ': 32 }, rooms: [] };
  // The sky: clouds, a far ridge, the shore with its houses
  const puffs = [[18, 47, 9], [32, 41, 11], [46, 45, 10], [258, 47, 9], [272, 41, 11], [286, 45, 10], [66, 53, 5], [75, 51, 6], [84, 53, 5]];
  const homes = [[232, 6], [256, 2], [288, 2], [208, 6]];
  const view = (x, y) => {
    if (y > 71) return 11;
    if (puffs.some(([cx, cy, r]) => Math.hypot(x - cx, y - cy) < r && y < 54)) return puffs.some(([cx, cy, r]) => Math.hypot(x - cx + 3, y - cy + 3) < r) ? 1 : 15;
    const home = homes.find(([hx]) => x >= hx && x < hx + 16);
    if (home && y >= 58) {
      const dx = Math.abs(x - home[0] - 7.5);
      if (y < 64) return dx < y - 54 ? home[1] : 3;
      return dx < 7 ? (y > 65 && y < 69 && (x & 7) > 2 && (x & 7) < 5 ? home[1] : 1) : 3;
    }
    if (y > 68) return 5;
    return y > 65 - 3 * Math.sin(x * Math.PI / 16) ? 15 : 3;
  };
  const title = blankRoom(map, 'title');
  const drive = blankRoom(map, 'drive');
  const bands = [{ y: 0, bg: 3, mc1: 15, mc2: 1 }, { y: 9, bg: 11 }];
  scene(tiles, map, title, sky, bands, view);
  scene(tiles, map, drive, sky, bands, view);
  putBigWord(map, title, 'COAST', 1, 67);
  map.rooms.push(title, drive);

  // Our open car: its body from two wide sprites, and above it the windscreen and two heads
  const body = (half) => paint((x, y) => {
    const u = Math.abs(x + half - 23) / 2;
    if (y > 16) return u > 4 && u < 7 ? '2' : '.';
    if (u > (y < 2 ? 7.6 : 8.6)) return '.';
    if (y < 1 || y === 16) return '2';
    if (y > 13) return '3';
    if (u < 2.1 && y > 8 && y < 13) return y > 9 && y < 12 && (x & 3) < 2 ? '2' : '3';
    return y === 2 || (y < 9 && u < 1) ? '3' : y > 11 ? '2' : '1';
  }, true);
  const cabin = (half) => paint((x, y) => {
    const at = x + half;
    const u = Math.abs(at - 23.5);
    const head = Math.hypot(at - (half ? 36 : 12), (y - 9) * 0.9);
    if (head < 5) return '2';
    if (y > 13 && Math.abs(at - (half ? 36 : 12)) < 9) return '3';
    const edge = 17 + y / 4;
    if (y < 3 || u > edge) return '.';
    return y < 5 || u > edge - 2.5 ? '3' : y > 18 ? '2' : '1';
  }, true);
  const trim = paint((x, y) => {
    if (y > 10) return y > 12 && y < 16 && (x < 4 || x > 19) ? '1' : '.';
    return Math.hypot((x - 17) / 2.6, (y - 4.5) / 3) < 1 || (y > 3 && y < 7 && x > 17 && x < 23) ? '1' : '.';
  }, false);

  // What stands or drives on the road, in four sizes: fn(u, v) with u -1..1 across and v 0..1 down
  const sizes = (name, color, tall, fn) => [8, 12, 18, 24].map((w) => {
    const h = Math.round(w * tall);
    return mc(name + ' ' + w, color, paint((x, y) => {
      const u = (x - 11) / (w / 2);
      const v = (y - 20.5 + h) / h;
      return Math.abs(u) > 1 || v < 0 ? '.' : fn(Math.abs(u), v, u);
    }, true));
  });
  const wheels = (u, v, rest) => (v > 0.85 ? (u > 0.4 && u < 0.9 ? '2' : '.') : v > 0.77 ? '2' : v > 0.52 && v < 0.67 && (u > 0.7 || u < 0.25) ? '3' : rest);
  const hatch = (u, v) => (v < 0.4 ? (u > 0.6 + v * 0.8 ? '.' : v > 0.1 && u < 0.45 + v * 0.8 ? '2' : '1') : wheels(u, v, '1'));
  const van = (u, v) => (v < 0.12 ? (u < 0.85 ? '3' : '.') : v < 0.4 ? (u < 0.7 ? '2' : '3') : wheels(u, v, '1'));
  const truck = (u, v) => (v < 0.25 ? '3' : v < 0.45 ? '1' : wheels(u, v, u < 0.08 ? '2' : '3'));
  const house = (u, v) => (v < 0.42 ? (u < 0.55 + v ? '1' : '.') : u > 0.88 ? '.' : (v > 0.55 && v < 0.75 && u > 0.4 && u < 0.7) || (v > 0.6 && u < 0.2) ? '2' : '3');
  const tree = (u, v) => (Math.hypot(u, (v - 0.36) / 0.36) < 1 ? '1' : v > 0.6 && u < 0.2 ? '2' : '.');
  const bottle = (u, v) => (v < 0.25 ? (u < 0.25 ? '3' : '.') : u < 0.6 ? (v > 0.5 && v < 0.7 ? '3' : '1') : '.');
  const card = (u, v, x) => (v < 0.3 ? '.' : u > 0.85 || v > 0.92 || v < 0.38 ? '3' : x < 0 ? '1' : v < 0.6 && x > 0.4 ? '2' : '3');

  // 3 sunny radio stations!
  // Station 1: Calypso Breeze (F major)
  const calLead = [53, 57, 60, 65, 64, 60, 57, 60, 58, 62, 65, 62, 60, 57, 55, 53].flatMap((n) => [note(n, 0), EMPTY]);
  const calBass = [29, 36, 29, 36, 34, 41, 34, 41, 31, 38, 31, 38, 36, 43, 29, 36].flatMap((n) => [note(n, 1), EMPTY]);
  // Station 2: Surf Highway (E major)
  const surfLead = [52, 56, 59, 64, 64, 63, 59, 56, 57, 61, 64, 61, 59, 56, 54, 52].flatMap((n) => [note(n, 0), EMPTY]);
  const surfBass = [28, 35, 28, 35, 33, 40, 33, 40, 35, 42, 35, 42, 28, 35, 28, 35].flatMap((n) => [note(n, 1), EMPTY]);
  // Station 3: Sunset Bossa (C major)
  const bosLead = [60, 64, 67, 71, 69, 67, 64, 62, 60, 62, 64, 67, 64, 62, 60, 59].flatMap((n) => [note(n - 12, 0), EMPTY]);
  const bosBass = [36, 43, 36, 43, 33, 40, 33, 40, 29, 36, 29, 36, 31, 38, 36, 43].flatMap((n) => [note(n, 1), EMPTY]);
  const drums = [...Array(16)].flatMap((_, i) => [i % 4 === 0 ? note(36, 2) : (i % 4 === 2 ? note(60, 3) : note(84, 4)), EMPTY]);

  return {
    sprites: {
      mc1: 0,
      mc2: 1,
      sprites: [
        mc('body', 3, body(0)),
        mc('body r', 3, body(24)),
        mc('cabin', 14, cabin(0)),
        mc('cabin r', 14, cabin(24)),
        hires('trim', 2, trim),
        ...sizes('hatch', 8, 0.66, hatch),
        ...sizes('van', 2, 0.84, van),
        ...sizes('truck', 7, 0.875, truck),
        ...sizes('house', 2, 0.86, house),
        ...sizes('tree', 5, 0.875, tree),
        ...sizes('bottle', 3, 0.8, bottle),
        ...sizes('card', 7, 0.8, card),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'steel', wave: 'pulse', a: 0, d: 8, s: 5, r: 4, pw: 5, pwm: 3, vib: 2, arp: [0, 0], slide: 0, drum: false },
        { name: 'bass', wave: 'saw', a: 0, d: 6, s: 3, r: 2, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'kick', wave: 'tri', a: 0, d: 7, s: 0, r: 0, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -40, drum: true },
        { name: 'snare', wave: 'noise', a: 0, d: 5, s: 0, r: 4, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'hat', wave: 'noise', a: 0, d: 2, s: 0, r: 2, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'boost', wave: 'saw', a: 0, d: 9, s: 6, r: 5, pw: 8, pwm: 0, vib: 4, arp: [4, 7], slide: 24, drum: false },
        { name: 'bump', wave: 'noise', a: 0, d: 8, s: 0, r: 4, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
      ],
      patterns: [
        { name: 'cal lead', speed: 6, steps: calLead },
        { name: 'cal bass', speed: 6, steps: calBass },
        { name: 'surf lead', speed: 5, steps: surfLead },
        { name: 'surf bass', speed: 5, steps: surfBass },
        { name: 'bos lead', speed: 7, steps: bosLead },
        { name: 'bos bass', speed: 7, steps: bosBass },
        { name: 'coast drums', speed: 6, steps: drums },
        sfx('boost', 2, ['C-4 5 ...', 'E-4 5 ...', 'G-4 5 ...', '=== . ...', EMPTY]),
        sfx('bump', 2, ['C-4 6 ...', EMPTY, EMPTY, '=== . ...', EMPTY]),
        { name: 'cal lead b', speed: 6, steps: [58, 62, 65, 69, 67, 65, 62, 58, 60, 64, 67, 65, 64, 60, 57, 53].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'surf lead b', speed: 5, steps: [57, 61, 64, 68, 66, 64, 61, 57, 59, 63, 66, 64, 63, 59, 56, 52].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'bos lead b', speed: 7, steps: [65, 69, 72, 71, 69, 65, 64, 60, 62, 65, 69, 67, 64, 62, 60, 55].flatMap((n) => [note(n - 12, 0), EMPTY]) },
      ],
      songs: [
        { name: 'calypso', loop: 0, rows: [[0, 1, 6], [0, 1, 6], [9, 1, 6], [0, 1, 6]] },
        { name: 'surf', loop: 0, rows: [[2, 3, 6], [2, 3, 6], [10, 3, 6], [2, 3, 6]] },
        { name: 'bossa', loop: 0, rows: [[4, 5, 6], [4, 5, 6], [11, 5, 6], [4, 5, 6]] },
      ],
    },
  };
}

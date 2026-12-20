// Raider assets - vertical carrier-launched shooter (1P or 2P wingman), after blip's Raider.
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, hires, paint, putText, addLogoTiles, putBigWord, note, sfx,
} from '../_lib.mjs';

export function raiderAssets() {
  const tiles = newTileset();
  // Pacific blue ocean background!
  tiles.colors = { border: 6, bg: 6, mc1: 14, mc2: 5 };
  tiles.flags = ['solid', 'flag1', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  // 64: white ocean wave crest (matching Rust Raider's bright blue sea!)
  tiles.tiles[64] = {
    name: 'wave', multi: false, color: 14, flags: 0,
    rows: ['........', '........', '.11..11.', '1..11..1', '........', '........', '........', '........'],
  };
  // 65: lush green island land
  tiles.tiles[65] = {
    name: 'island', multi: false, color: 5, flags: 0,
    rows: ['11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111'],
  };
  // 66: sandy beach shore
  tiles.tiles[66] = {
    name: 'sand', multi: false, color: 7, flags: 0,
    rows: ['..1111..', '.111111.', '11111111', '11111111', '11111111', '11111111', '.111111.', '..1111..'],
  };
  // 67: carrier deck
  tiles.tiles[67] = {
    name: 'deck', multi: false, color: 11, flags: 0,
    rows: ['11111111', '11111111', '111..111', '111..111', '11111111', '11111111', '111..111', '111..111'],
  };
  // 68: fluffy white cloud puff drifting over the Pacific
  tiles.tiles[68] = {
    name: 'cloud', multi: false, color: 1, flags: 0,
    rows: ['..1111..', '.111111.', '11111111', '11111111', '11111111', '11111111', '.111111.', '..1111..'],
  };
  tiles.tiles[69] = {
    name: 'cloud middle', multi: false, color: 1, flags: 0,
    rows: ['11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111'],
  };
  addLogoTiles(tiles, 80, 7);

  const map = { legend: { ' ': 32 }, rooms: [] };
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'RAIDER', 3, 80);
  putText(map, title, 7, 9, 'CARRIER FIGHTER SWEEP  1P/2P');
  putText(map, title, 4, 16, 'UP/DOWN: THROTTLE (DO NOT STALL!)');
  putText(map, title, 5, 18, 'CATCH AMMO CRATES & RESCUE RAFTS');
  for (let x = 0; x < COLS; x++) setCell(map, title, x, 24, 64);
  map.rooms.push(title);

  const sea = blankRoom(map, 'sea');
  // Carrier deck at bottom center on launch
  for (let y = 17; y < 25; y++) {
    for (let x = 16; x < 24; x++) setCell(map, sea, x, y, 67);
  }
  map.rooms.push(sea);

  // P-38 twin-boom fighter
  const p38 = paint((x, y) => {
    if (x > 18 || y > 16) return '.';
    if (x >= 8 && x <= 10 && y >= 2 && y <= 11) return '1'; // cockpit pod
    if (x >= 8 && x <= 10 && y >= 4 && y <= 6) return '3';
    if (y >= 6 && y <= 8 && x >= 1 && x <= 17) return '1';  // main wing
    if ((x === 5 || x === 13) && y >= 4 && y <= 14) return '2'; // twin booms
    if (y === 14 && x >= 5 && x <= 13) return '1';          // tailplane
    return '.';
  }, true);
  // Enemy fighter (pointing down)
  const foe = paint((x, y) => {
    if (x > 16 || y > 14) return '.';
    if (x >= 7 && x <= 9 && y >= 1 && y <= 13) return '1';
    if (y >= 5 && y <= 7 && x >= 1 && x <= 15) return '1';
    if (y === 2 && x >= 5 && x <= 11) return '2';
    if (x === 8 && y >= 7 && y <= 9) return '3';
    return '.';
  }, true);
  // Heavy bomber boss (scaled 2x with bb_spr_size!)
  const boss = paint((x, y) => {
    if (x >= 9 && x <= 14 && y >= 2 && y <= 19) return '1';
    if (y >= 7 && y <= 11 && x >= 1 && x <= 22) return '1';
    if ((x === 5 || x === 18) && y >= 6 && y <= 14) return '2';
    if (y >= 3 && y <= 5 && x >= 6 && x <= 17) return '2';
    if (x >= 10 && x <= 13 && y >= 13 && y <= 15) return '3';
    return '.';
  }, true);
  const bullet = paint((x, y) => (x >= 1 && x <= 2 && y >= 0 && y <= 6 ? '1' : '.'), false);
  const crate = paint((x, y) => {
    if (x > 12 || y > 12) return '.';
    if (y <= 4 && Math.hypot(x - 6, y - 5) < 5) return '3'; // parachute
    if (y >= 7 && y <= 11 && x >= 3 && x <= 9) return '1';  // crate
    return '.';
  }, true);

  // Driving military march theme
  const mel = [52, 52, 55, 59, 64, 62, 59, 55, 57, 57, 60, 64, 62, 59, 57, 55];
  const bas = [28, 35, 28, 35, 28, 35, 28, 35, 33, 40, 33, 40, 31, 38, 31, 38];
  const leadSteps = mel.flatMap((n) => [note(n, 0), EMPTY]);
  const bassSteps = bas.flatMap((n) => [note(n, 1), EMPTY]);
  const drumSteps = [...Array(16)].flatMap((_, i) => [i % 2 === 0 ? note(36, 2) : note(60, 3), EMPTY]);

  return {
    sprites: {
      mc1: 0,
      mc2: 1,
      sprites: [
        mc('p38', 15, p38),
        mc('wingman', 3, p38),
        mc('foe', 2, foe),
        mc('boss', 10, boss),
        hires('shot', 7, bullet),
        mc('crate', 7, crate),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'brass', wave: 'saw', a: 0, d: 8, s: 6, r: 4, pw: 6, pwm: 2, vib: 2, arp: [0, 0], slide: 0, drum: false },
        { name: 'bass', wave: 'pulse', a: 0, d: 6, s: 3, r: 2, pw: 4, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'kick', wave: 'tri', a: 0, d: 7, s: 0, r: 0, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -40, drum: true },
        { name: 'snare', wave: 'noise', a: 0, d: 6, s: 0, r: 4, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'gun', wave: 'noise', a: 0, d: 3, s: 0, r: 2, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'boom', wave: 'noise', a: 0, d: 10, s: 0, r: 6, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'chime', wave: 'tri', a: 0, d: 6, s: 5, r: 5, pw: 8, pwm: 0, vib: 2, arp: [4, 7], slide: 0, drum: false },
      ],
      patterns: [
        { name: 'raid lead', speed: 6, steps: leadSteps },
        { name: 'raid bass', speed: 6, steps: bassSteps },
        { name: 'raid drums', speed: 6, steps: drumSteps },
        sfx('gun', 1, ['C-6 4 ...', EMPTY, '=== . ...', EMPTY]),
        sfx('boom', 2, ['C-4 5 ...', EMPTY, EMPTY, EMPTY, '=== . ...', EMPTY]),
        sfx('pickup', 2, ['E-5 6 ...', 'G-5 6 ...', 'B-5 6 ...', '=== . ...', EMPTY]),
        { name: 'raid lead b', speed: 6, steps: [57, 60, 62, 64, 67, 64, 62, 60, 59, 62, 64, 67, 64, 62, 59, 57].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'raid bass b', speed: 6, steps: [29, 41, 29, 41, 31, 43, 31, 43, 33, 45, 33, 45, 31, 43, 31, 43].flatMap((n) => [note(n, 1), EMPTY]) },
      ],
      songs: [{ name: 'raid', loop: 0, rows: [[0, 1, 2], [0, 1, 2], [6, 7, 2], [0, 1, 2]] }],
    },
  };
}

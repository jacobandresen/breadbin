// Raider assets - vertical carrier-launched shooter (1P or 2P wingman).
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, hires, paint, putText, addLogoTiles, putBigWord, note, sfx, drumSteps,
} from '../_lib.mjs';

export function raiderAssets() {
  const tiles = newTileset();
  // Steel-blue Pacific ocean palette: darkgrey sea base, blue deep swells, lightblue crests & cloud shade
  // Multicolour map: '.'=bg(darkgrey), '2'=mc1(blue), '3'=mc2(lightblue), '1'=tile color(0..7)
  tiles.colors = { border: 0, bg: 11, mc1: 6, mc2: 14 };
  tiles.flags = ['solid', 'flag1', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  // 64: calm Pacific ocean wave swell (smooth 2-row blue band + soft lightblue crest on darkgrey sea)
  tiles.tiles[64] = {
    name: 'wave', multi: true, color: 0, flags: 0,
    rows: ['....', '..33', '2222', '2222', '....', '....', '.22.', '....'],
  };
  // 65: lush green island foliage interior ('1'=green, '2'=blue shadow, '3'=cyan rim)
  tiles.tiles[65] = {
    name: 'island', multi: true, color: 5, flags: 0,
    rows: ['1111', '1.11', '1111', '11.1', '1111', '.111', '1121', '1111'],
  };
  // 66: sandy/brown earth terrain (used over land on final level)
  tiles.tiles[66] = {
    name: 'sand', multi: false, color: 7, flags: 0,
    rows: ['..1111..', '.111111.', '111.1111', '111111.1', '1.111111', '1111.111', '.111111.', '..1111..'],
  };
  // 67: carrier flight deck (darkgrey/black with white/cyan runway markings)
  tiles.tiles[67] = {
    name: 'deck', multi: true, color: 1, flags: 0,
    rows: ['....', '....', '..1.', '..1.', '....', '....', '..1.', '..1.'],
  };
  // 68: fluffy white cumulus cloud edge ('1'=white crown, '3'=cyan soft underside, '2'=blue base)
  tiles.tiles[68] = {
    name: 'cloud', multi: true, color: 1, flags: 0,
    rows: ['....', '.11.', '1111', '1111', '1113', '3333', '.22.', '....'],
  };
  // 69: fluffy white cumulus cloud interior (bright white crown, soft cyan/blue underside)
  tiles.tiles[69] = {
    name: 'cloud middle', multi: true, color: 1, flags: 0,
    rows: ['.11.', '1111', '1111', '1111', '1111', '1133', '3322', '....'],
  };
  // 70: gentle sunlit ocean swell (smooth lightblue crest over blue trough)
  tiles.tiles[70] = {
    name: 'sea swell', multi: true, color: 0, flags: 0,
    rows: ['....', '33..', '2222', '....', '....', '..33', '222.', '....'],
  };
  // 71: broad deep-blue horizontal ocean band (keeps darkgrey dominant)
  tiles.tiles[71] = {
    name: 'sea band', multi: true, color: 0, flags: 0,
    rows: ['....', '2332', '2222', '2222', '....', '....', '2222', '....'],
  };
  // 72: smooth dark cloud shadow on the water ('1'=black soft shadow, '2'=deep blue)
  tiles.tiles[72] = {
    name: 'sea shadow', multi: true, color: 0, flags: 0,
    rows: ['....', '222.', '2112', '2112', '.22.', '....', '....', '....'],
  };
  // 73: turquoise coral lagoon island coastline ('1'=green land, '3'=cyan shallow reef, '2'=blue water)
  tiles.tiles[73] = {
    name: 'island shore', multi: true, color: 5, flags: 0,
    rows: ['.33.', '3113', '3113', '1111', '1111', '3113', '3333', '.22.'],
  };
  // 74: HUD life heart (red)
  tiles.tiles[74] = {
    name: 'heart', multi: false, color: 2, flags: 0,
    rows: ['........', '.11..11.', '11111111', '11111111', '11111111', '.111111.', '..1111..', '...11...'],
  };
  // 75: HUD gauge filled bar segment (tinted orange for AM, green for HP)
  tiles.tiles[75] = {
    name: 'gauge bar', multi: false, color: 8, flags: 0,
    rows: ['........', '........', '11111111', '11111111', '11111111', '11111111', '........', '........'],
  };
  // 76: HUD gauge top border line
  tiles.tiles[76] = {
    name: 'gauge top', multi: false, color: 0, flags: 0,
    rows: ['........', '........', '........', '........', '........', '........', '11111111', '11111111'],
  };
  // 77: HUD gauge side frame cap
  tiles.tiles[77] = {
    name: 'gauge side', multi: false, color: 0, flags: 0,
    rows: ['11111111', '11....11', '11....11', '11....11', '11....11', '11....11', '11....11', '11111111'],
  };
  // 78: HUD gauge empty track
  tiles.tiles[78] = {
    name: 'gauge empty', multi: false, color: 0, flags: 0,
    rows: ['11111111', '11111111', '........', '........', '........', '........', '11111111', '11111111'],
  };
  // 79: HUD score medal icon
  tiles.tiles[79] = {
    name: 'coin', multi: false, color: 7, flags: 0,
    rows: ['........', '..1111..', '.11..11.', '.11.111.', '.111.11.', '.11..11.', '..1111..', '........'],
  };
  addLogoTiles(tiles, 80, 7);

  const map = { legend: { ' ': 32 }, rooms: [] };
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'RAIDER', 3, 80);
  putText(map, title, 7, 9, 'CARRIER FIGHTER SWEEP  1P/2P');
  putText(map, title, 4, 16, 'UP/DOWN: THROTTLE (DO NOT STALL!)');
  putText(map, title, 5, 18, 'CATCH AMMO CRATES & RESCUE RAFTS');
  for (let x = 0; x < COLS; x++) {
    setCell(map, title, x, 23, x % 3 === 0 ? 71 : 64);
    setCell(map, title, x, 24, x % 2 === 0 ? 70 : 64);
  }
  map.rooms.push(title);

  const sea = blankRoom(map, 'sea');
  // Pre-populate smooth horizontal Pacific wave bands (~65% drawn ocean texture)
  for (let y = 1; y < 25; y++) {
    for (let x = 0; x < COLS; x++) {
      const h = (x * 7 + y * 13 + ((x >> 2) ^ (y >> 1)) * 5) & 15;
      let t = 32;
      if (h < 4) t = 64;
      else if (h < 7) t = 71;
      else if (h < 9) t = 70;
      else if (h === 9 || h === 10) t = 72;
      if (t !== 32) setCell(map, sea, x, y, t);
    }
  }
  // A couple of initial clouds & a surf-ringed island so frame 1 looks alive
  const stampCloud = (cx, cy, w) => {
    for (let dx = 0; dx < w; dx++) {
      setCell(map, sea, cx + dx, cy, (dx === 0 || dx === w - 1) ? 68 : 69);
      if (dx > 0 && dx < w - 1) setCell(map, sea, cx + dx, cy - 1, (dx === 1 || dx === w - 2) ? 68 : 69);
    }
  };
  stampCloud(3, 5, 6);
  stampCloud(26, 3, 5);
  stampCloud(10, 12, 6);
  // Surf-ringed island on right
  for (let dx = 1; dx <= 4; dx++) setCell(map, sea, 27 + dx, 13, 73);
  setCell(map, sea, 27, 14, 73);
  for (let dx = 1; dx <= 4; dx++) setCell(map, sea, 27 + dx, 14, 65);
  setCell(map, sea, 32, 14, 73);
  for (let dx = 1; dx <= 4; dx++) setCell(map, sea, 27 + dx, 15, 73);

  // Carrier deck at bottom center on launch
  for (let y = 17; y < 25; y++) {
    for (let x = 16; x < 24; x++) setCell(map, sea, x, y, 67);
  }
  map.rooms.push(sea);

  // P-38 twin-boom fighter (silver/white with dark engine booms & bright cockpit)
  const p38 = paint((x, y) => {
    const iy = y | 0;
    if (x > 20 || iy > 18) return '.';
    if (x >= 9 && x <= 11 && iy >= 1 && iy <= 11) return (iy >= 4 && iy <= 6) ? '3' : '1'; // cockpit pod
    if (iy >= 6 && iy <= 8 && x >= 1 && x <= 19) return (iy === 6) ? '3' : '1';            // main wing
    if ((x === 5 || x === 15) && iy >= 4 && iy <= 16) return (iy <= 6) ? '2' : '1';        // twin booms
    if (iy >= 15 && iy <= 16 && x >= 5 && x <= 15) return '1';                             // tailplane
    if ((x === 7 || x === 13) && iy >= 9 && iy <= 10) return '2';                          // wing root shadow
    return '.';
  }, true);
  // Enemy fighter (pointing down, distinct wing silhouette + bright canopy)
  const foe = paint((x, y) => {
    const iy = y | 0;
    if (x > 18 || iy > 16) return '.';
    if (x >= 9 && x <= 11 && iy >= 1 && iy <= 14) return (iy >= 7 && iy <= 9) ? '3' : '1';
    if (iy >= 5 && iy <= 7 && x >= 1 && x <= 19) return (iy === 7) ? '2' : '1';
    if (iy === 2 && x >= 7 && x <= 13) return '2';
    return '.';
  }, true);
  // Heavy bomber boss (scaled 2x with bb_spr_size!)
  const boss = paint((x, y) => {
    const iy = y | 0;
    if (x >= 9 && x <= 15 && iy >= 2 && iy <= 19) return (iy >= 13 && iy <= 15) ? '3' : '1';
    if (iy >= 7 && iy <= 11 && x >= 1 && x <= 23) return (iy === 11) ? '2' : '1';
    if ((x === 5 || x === 9 || x === 15 || x === 19) && iy >= 6 && iy <= 13) return '2';
    if (iy >= 3 && iy <= 5 && x >= 7 && x <= 17) return '2';
    if (iy === 8 && (x === 3 || x === 21)) return '3';
    return '.';
  }, true);
  // Twin parallel tracer bolts
  const bullet = paint((x, y) => (((x >= 1 && x <= 2) || (x >= 6 && x <= 7)) && y >= 0 && y <= 7 ? '1' : '.'), false);
  const crate = paint((x, y) => {
    if (x > 14 || y > 14) return '.';
    if (y <= 5 && Math.hypot(x - 7, y - 5) < 5.5) return '3'; // parachute canopy
    if ((x === 5 || x === 9) && y >= 5 && y <= 7) return '2'; // shroud lines
    if (y >= 8 && y <= 12 && x >= 4 && x <= 10) return '1';   // supply crate
    return '.';
  }, true);

  // Driving military march theme
  const mel = [52, 52, 55, 59, 64, 62, 59, 55, 57, 57, 60, 64, 62, 59, 57, 55];
  const bas = [28, 40, 28, 40, 28, 40, 28, 40, 33, 45, 33, 45, 31, 43, 31, 43];
  const leadSteps = mel.flatMap((n) => [note(n, 0), EMPTY]);
  const bassSteps = bas.flatMap((n) => [note(n, 1), EMPTY]);
  const raidDrums = drumSteps(2, 3, 'march');

  return {
    sprites: {
      mc1: 0,
      mc2: 1,
      sprites: [
        mc('p38', 15, p38),
        mc('wingman', 3, p38),
        mc('foe', 8, foe),
        mc('boss', 10, boss),
        hires('shot', 7, bullet),
        mc('crate', 7, crate),
      ],
    },
    tiles,
    map,
    music: {
      instruments: [
        { name: 'brass', wave: 'saw', a: 0, d: 8, s: 7, r: 4, pw: 6, pwm: 2, vib: 2, arp: [0, 0], slide: 0, drum: false },
        { name: 'bass', wave: 'pulse', a: 0, d: 6, s: 4, r: 2, pw: 4, pwm: 1, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'kick', wave: 'tri', a: 0, d: 7, s: 0, r: 0, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -40, drum: true },
        { name: 'snare', wave: 'noise', a: 0, d: 6, s: 0, r: 4, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: 0, drum: false },
        { name: 'gun', wave: 'noise', a: 0, d: 4, s: 0, r: 2, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -12, drum: false },
        { name: 'boom', wave: 'noise', a: 0, d: 11, s: 2, r: 7, pw: 8, pwm: 0, vib: 0, arp: [0, 0], slide: -20, drum: false },
        { name: 'chime', wave: 'tri', a: 0, d: 6, s: 5, r: 5, pw: 8, pwm: 0, vib: 2, arp: [4, 7], slide: 0, drum: false },
      ],
      patterns: [
        { name: 'raid lead', speed: 6, steps: leadSteps },
        { name: 'raid bass', speed: 6, steps: bassSteps },
        { name: 'raid drums', speed: 6, steps: raidDrums },
        sfx('gun', 1, ['C-6 4 ...', 'G-5 4 ...', '=== . ...', EMPTY]),
        sfx('boom', 2, ['C-3 5 ...', 'G-2 5 ...', EMPTY, EMPTY, '=== . ...', EMPTY]),
        sfx('pickup', 2, ['E-5 6 ...', 'G-5 6 ...', 'B-5 6 ...', 'E-6 6 ...', '=== . ...', EMPTY]),
        { name: 'raid lead b', speed: 6, steps: [57, 60, 62, 64, 67, 64, 62, 60, 59, 62, 64, 67, 64, 62, 59, 57].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'raid bass b', speed: 6, steps: [29, 41, 29, 41, 31, 43, 31, 43, 33, 45, 33, 45, 31, 43, 31, 43].flatMap((n) => [note(n, 1), EMPTY]) },
        /* Urgent A-minor giant bomber boss theme */
        { name: 'boss lead', speed: 4, steps: [69, 69, 72, 69, 76, 72, 71, 69, 68, 68, 71, 68, 76, 71, 69, 68].flatMap((n) => [note(n, 0), EMPTY]) },
        { name: 'boss bass', speed: 4, steps: [33, 45, 33, 45, 29, 41, 29, 41, 28, 40, 28, 40, 33, 45, 28, 40].flatMap((n) => [note(n, 1), EMPTY]) },
      ],
      songs: [
        { name: 'raid', loop: 0, rows: [[0, 1, 2], [0, 1, 2], [6, 7, 2], [0, 1, 2]] },
        { name: 'boss', loop: 0, rows: [[8, 9, 2], [8, 9, 2]] },
      ],
    },
  };
}

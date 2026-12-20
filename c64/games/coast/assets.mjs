// Coast assets - OutRun-style summer road trip with 3 radio SID tunes, after blip's Coast.
import {
  newTileset, blankRoom, setCell, COLS, EMPTY,
  mc, hires, paint, putText, addLogoTiles, putBigWord, note, sfx,
} from '../_lib.mjs';

export function coastAssets() {
  const tiles = newTileset();
  // Summer sky blue background!
  tiles.colors = { border: 14, bg: 14, mc1: 7, mc2: 1 };
  tiles.flags = ['solid', 'flag1', 'flag2', 'flag3', 'flag4', 'flag5', 'flag6', 'flag7'];

  // 64: asphalt road (dark grey solid)
  tiles.tiles[64] = {
    name: 'road', multi: false, color: 11, flags: 0,
    rows: ['11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111'],
  };
  // 65: road with centre dash (white on dark grey? In hires bg=14, so use solid white stripe tile!)
  tiles.tiles[65] = {
    name: 'stripe', multi: false, color: 1, flags: 0,
    rows: ['11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111'],
  };
  // 66: red/white rumble curb
  tiles.tiles[66] = {
    name: 'curb r', multi: false, color: 2, flags: 0,
    rows: ['11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111'],
  };
  // 67: sandy beach / grass shoulder
  tiles.tiles[67] = {
    name: 'sand', multi: false, color: 7, flags: 0,
    rows: ['11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111', '11111111'],
  };
  // 68: sea horizon with subtle wave sparkle (animated via bb_char_scroll_left!)
  tiles.tiles[68] = {
    name: 'sea', multi: false, color: 6, flags: 0,
    rows: ['11111111', '11111111', '11.11111', '11111111', '11111111', '11111.11', '11111111', '11111111'],
  };
  // 69: distant green hills along the coast
  tiles.tiles[69] = {
    name: 'hill', multi: false, color: 5, flags: 0,
    rows: ['...11...', '..1111..', '.111111.', '11111111', '11111111', '11111111', '11111111', '11111111'],
  };
  // 70: fluffy white summer cloud
  tiles.tiles[70] = {
    name: 'cloud', multi: false, color: 1, flags: 0,
    rows: ['..1111..', '.111111.', '11111111', '11111111', '.111111.', '........', '........', '........'],
  };
  addLogoTiles(tiles, 80, 7);

  const map = { legend: { ' ': 32 }, rooms: [] };
  const title = blankRoom(map, 'title');
  putBigWord(map, title, 'COAST', 3, 80);
  putText(map, title, 6, 9, 'SUMMER ROAD TRIP FROM SALTHAVEN');
  putText(map, title, 4, 17, 'LEFT/RIGHT: STEER   UP: GAS  DN: BRAKE');
  putText(map, title, 5, 19, 'FIRE: NITROUS   CHOOSE FORKS L / R');
  for (let x = 0; x < COLS; x++) {
    setCell(map, title, x, 23, 68);
    setCell(map, title, x, 24, 67);
  }
  map.rooms.push(title);

  const drive = blankRoom(map, 'drive');
  // Fluffy white clouds in summer sky, green coast hills on row 9, horizon sea on row 10
  for (const cx of [3, 4, 5, 13, 14, 15, 29, 30, 31, 32]) setCell(map, drive, cx, 3 + (cx & 1), 70);
  for (let x = 0; x < COLS; x++) {
    setCell(map, drive, x, 9, 69);
    setCell(map, drive, x, 10, x < 20 ? 68 : 69);
  }
  map.rooms.push(drive);

  // Iconic cyan/light-blue open-top roadster with white racing stripe & red taillights!
  const roadster = paint((x, y) => {
    if (y < 4 || y > 19 || x < 1 || x > 22) return '.';
    // driver & dog ears above windshield
    if (y >= 4 && y <= 7 && ((x >= 6 && x <= 9) || (x >= 14 && x <= 17))) return '2';
    if (y >= 8 && y <= 10 && x >= 4 && x <= 19) return '3'; // windshield frame
    if (y >= 11 && y <= 16 && x >= 2 && x <= 21) {
      if (x >= 10 && x <= 13) return '3'; // white centre racing stripe!
      if (y >= 13 && y <= 14 && (x <= 5 || x >= 18)) return '2'; // dark/red taillights
      return '1';
    }
    if (y >= 17 && y <= 19 && (x <= 6 || x >= 17)) return '2'; // fat rear tyres
    return '.';
  }, true);
  // C64 Trick: 24x21 Hi-Res red taillights, wing mirrors & crisp rear trim overlay (320x200!)
  const roadsterHi = paint((x, y) => {
    if (y >= 12.5 && y <= 15 && ((x >= 2.5 && x <= 6.5) || (x >= 17.5 && x <= 21.5))) return '1';
    if (y >= 9 && y <= 10 && (x === 2.5 || x === 21.5)) return '1';
    if (y === 15.5 && x >= 8 && x <= 16) return '1';
    return '.';
  }, false);
  // Traffic sedan (rear view)
  const traffic = paint((x, y) => {
    if (y < 5 || y > 18 || x < 3 || x > 20) return '.';
    if (y >= 5 && y <= 9 && x >= 6 && x <= 17) return '3';
    if (y >= 10 && y <= 15 && x >= 3 && x <= 20) return '1';
    if (y >= 16 && y <= 18 && (x <= 7 || x >= 16)) return '2';
    return '.';
  }, true);
  // Roadside palm tree
  const palm = paint((x, y) => {
    if (y <= 7 && Math.hypot((x - 12) / 9, (y - 5) / 3.5) < 1) return '1';
    if (y >= 7 && y <= 19 && x >= 10 && x <= 13) return '2';
    return '.';
  }, true);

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
        mc('roadster', 3, roadster),
        hires('roadster hi', 2, roadsterHi),
        mc('traffic', 8, traffic),
        mc('palm', 5, palm),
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

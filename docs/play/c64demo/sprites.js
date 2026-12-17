// sprites - the C64 Demo's sprite shapes, drawn as text: 24 columns of hires
// pixels ('.' clear) or 12 of multicolour pairs ('.' clear, 'A' $D025, 'B' the
// sprite's own colour, 'C' $D026), 21 rows. Shape n lands at SPRITES + n * 64.

// The unicorn of the browser demo's Unicorn sled (demo.rs UNICORN, LEGS):
// a hires body (coat, eye a hole, hooves) and, over it, a second sprite with
// the mane and horn, which the demo colours through a rainbow.
const UNICORN = [
  '...................Y....',
  '..................Y.....',
  '.................YY.....',
  '..............PWWWW.....',
  '.............PPWWKWW....',
  '.............PPWWWWWWW..',
  '............PPPWWWWWWW..',
  '............PPWWW.......',
  '...........PPWWWW.......',
  '..PPWWWWWWWWWWWWW.......',
  '.PP.WWWWWWWWWWWWW.......',
  '.P..WWWWWWWWWWWWW.......',
  '.P..WWWWWWWWWWWW........',
];
const LEGS = [
  ['....W..W.....W..W.......', '...W....W...W....W......', '...G....G...G....G......'],
  ['....W.W......W.W........', '.....WW.......WW........', '.....GG.......GG........'],
];

// A sled with a rack of six 1U servers and a storage shelf: dark grey frame and drive slots
// ($D025), light grey faceplates, bed, traces and runners (the sprite's own
// colour), status LEDs ($D026, a new colour on the beat). The traces run
// from the rack's front post to the right edge, under the unicorn's flank (its sprite is
// in front): hitched. Two shapes, the LEDs in other places: they blink.
const RACK = (leds) => [
  'AAAAAA......',
  ...[0, 1, 2, 3, 4, 5].flatMap((u) => [leds[u] ? 'ABABCA......' : 'ABABBA......', 'AAAAAA......']),
  'ABBBBA......',               // a storage shelf at the bottom (3U)
  'ABCBBA......',
  'ABBBBA......',
  'AAAAAABBBBBB',               // the traces, off the rack's foot
  'BBBBBB......',
  '.A..A.......',
  '.A..A..B....',
  'BBBBBBB.....',
];
const SLED = RACK([1, 0, 1, 1, 0, 1]);
const SLED_B = RACK([0, 1, 1, 0, 1, 0]);

// The moon: a hires disc with a few dark craters.
const MOON = [
  '........XXXXXXX.........',
  '.....XXXXXXXXXXXXX......',
  '....XXXXXXXXXXXXXXX.....',
  '...XXXXXX..XXXXXXXXX....',
  '..XXXXXX....XXXXXXXXX...',
  '..XXXXXXX..XXXXXXXXXX...',
  '.XXXXXXXXXXXXXXXXXXXXX..',
  '.XXXXXXXXXXXXXXX..XXXX..',
  '.XXXXXXXXXXXXXX....XXX..',
  '.XXXXXXXXXXXXXXX..XXXX..',
  '.XXXXXXXXXXXXXXXXXXXXX..',
  '.XXXX..XXXXXXXXXXXXXXX..',
  '.XXX....XXXXXXXXXXXXXX..',
  '..XXX..XXXXXXXXXXXXXX...',
  '..XXXXXXXXXXXXXXXXXXX...',
  '...XXXXXXXXXXX.XXXXX....',
  '....XXXXXXXXXXXXXXX.....',
  '.....XXXXXXXXXXXXX......',
  '........XXXXXXX.........',
  '........................',
  '........................',
];

/** 63 bytes (and a pad) of a hires shape: `on(ch)` says which characters are set. */
function hires(rows, on) {
  const out = new Array(64).fill(0);
  rows.forEach((line, r) => {
    for (let c = 0; c < 24; c++) if (on(line[c] || '.')) out[r * 3 + (c >> 3)] |= 0x80 >> (c & 7);
  });
  return out;
}

/** The same for a multicolour shape (12 pairs a row). */
function multi(rows) {
  const out = new Array(64).fill(0);
  const bits = { '.': 0, A: 1, B: 2, C: 3 };
  rows.forEach((line, r) => {
    for (let c = 0; c < 12; c++) out[r * 3 + (c >> 2)] |= bits[line[c] || '.'] << (6 - 2 * (c & 3));
  });
  return out;
}

const pad = (rows) => [...rows, ...Array(21 - rows.length).fill('.'.repeat(24))];

/** A ball, multicolour: lit from the top left ('C' highlight), its body the sprite's colour, a dark rim at the bottom right ('A'). */
function ball() {
  const rows = [];
  for (let r = 0; r < 21; r++) {
    let line = '';
    for (let c = 0; c < 12; c++) {
      const [x, y] = [(c * 2 + 1 - 12) / 11.5, (r + 0.5 - 10.5) / 10.5];
      const d = Math.hypot(x, y);
      const light = Math.hypot(x + 0.45, y + 0.45);
      line += d > 1 ? '.' : light < 0.35 ? 'C' : d > 0.78 && x + y > 0.35 ? 'A' : 'B';
    }
    rows.push(line);
  }
  return multi(rows);
}

// Zoner3d's pixel shades (demo.rs SHADES): two multicolour sprites, each
// twelve cells wide, shown double width; '#' black (the sprite's colour),
// 'W' a glint ($D025). Each row of the drawing is five sprite rows.
const SHADES = [
  '########################',
  '.##W#######..##W#######.',
  '..#W######.....#W######.',
  '...######.......######..',
];
const shadeHalf = (from) => multi(SHADES.flatMap((row) => Array(5).fill(row.slice(from, from + 12).replace(/#/g, 'B').replace(/W/g, 'A'))));

// A gull over the harbour, wings up and down.
const GULL = [
  ['XX.....XX', '..X...X..', '...X.X...', '....X....'],
  ['.........', '....X....', '.XXX.XXX.', 'X.......X'],
];

/** Every shape, in order: the demo names them by number (demo.asm SPR_*). */
export function shapes() {
  const body = (step) => hires(pad([...UNICORN, ...LEGS[step]]), (ch) => 'WG'.includes(ch));
  const mane = (step) => hires(pad([...UNICORN, ...LEGS[step]]), (ch) => 'PY'.includes(ch));
  // facing left (the carousel's far side): the same, mirrored
  const flip = (rows) => rows.map((r) => r.padEnd(24, '.').split('').reverse().join(''));
  const bodyL = (step) => hires(flip(pad([...UNICORN, ...LEGS[step]])), (ch) => 'WG'.includes(ch));
  const maneL = (step) => hires(flip(pad([...UNICORN, ...LEGS[step]])), (ch) => 'PY'.includes(ch));
  return [body(0), body(1), mane(0), mane(1), multi(SLED), hires(MOON, (ch) => ch === 'X'), ball(), bodyL(0), bodyL(1), maneL(0), maneL(1), multi(SLED_B),
    shadeHalf(0), shadeHalf(12), hires(pad(GULL[0].map((r) => r.padEnd(24, '.'))), (ch) => ch === 'X'), hires(pad(GULL[1].map((r) => r.padEnd(24, '.'))), (ch) => ch === 'X')];
}

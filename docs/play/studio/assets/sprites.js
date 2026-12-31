// sprites - the SPRITES editor's images (assets/sprites.json) and their C64
// form: 24x21 pixels, 63 bytes, padded to 64 for the VIC's sprite pointers.
//
//   { "mc1": 11, "mc2": 1,                     // the shared multicolours
//     "sprites": [ { "name": "player", "multi": true, "color": 5, "flip": true,
//                    "rows": ["....1111....", ...21 rows] } ] }
//
// A hires sprite's rows are 24 pixels: '.' see-through, '1' its colour. A
// multicolour sprite's are 12 double-wide pixels: '1' its colour, '2' and '3'
// the shared multicolours ($D025, $D026). With "flip", the game also gets the
// image mirrored, as SPR_<NAME>_FLIP (the C64 can't mirror a sprite itself).
//
// A figure can be more than one image, still drawn as one:
//
//   "size": [1, 2]      images across and down: 42 rows here
//   "outline": [rows]   a second drawing over it, always hires and black, for
//                       sharp lines over the double-wide pixels
//   "load": true        not one of the 64 images: kept in the program, for the
//                       game to put into an image while it runs (bb_spr_load)
//
// Its images follow each other, SPR_<NAME> (or PIC_<NAME>, loaded) being the
// first: the outline's, then the drawing's, each left to right, top to bottom.

export const W = 24;
export const H = 21;

/** Images across and down. */
export const size = (s) => s.size || [1, 1];
/** Pixels per row: 24 hires, 12 multicolour, for each image across. */
export const width = (s) => (s.multi ? 12 : 24) * size(s)[0];
export const height = (s) => H * size(s)[1];

/** `rows` cut or filled up to w x h pixels. */
const fitRows = (rows, w, h) => Array.from({ length: h }, (_, y) => (rows?.[y] || '').slice(0, w).padEnd(w, '.'));

/** `s`, `across` by `down` images big. */
export function resize(s, across, down) {
  const { size: _, ...out } = s;
  if (across > 1 || down > 1) out.size = [across, down];
  out.rows = fitRows(s.rows, width(out), height(out));
  if (s.outline) out.outline = fitRows(s.outline, W * across, height(out));
  return out;
}

/** `s` with an outline layer, or without. */
export function withOutline(s, on) {
  const { outline, ...out } = s;
  return on ? { ...out, outline: outline || fitRows([], W * size(s)[0], height(s)) } : out;
}

/** A new, empty sprite. */
export const blankSprite = (name = 'sprite', multi = true) => ({ name, multi, color: 1, flip: false, rows: Array(H).fill('.'.repeat(multi ? 12 : 24)) });

// multicolour bit pairs: '1' -> %10 (sprite colour), '2' -> %01 ($D025), '3' -> %11 ($D026)
const PAIR = { '.': 0, 1: 2, 2: 1, 3: 3 };
const UNPAIR = ['.', '2', '1', '3'];

function encodeByte(row, b, multi) {
  let v = 0;
  if (multi) {
    for (let i = 0; i < 4; i++) v |= (PAIR[row[b * 4 + i]] ?? 0) << (6 - 2 * i);
  } else {
    for (let i = 0; i < 8; i++) if (row[b * 8 + i] !== '.' && row[b * 8 + i] !== undefined) v |= 0x80 >> i;
  }
  return v;
}

/** The 64 bytes the VIC reads for `s`. */
export function encodeSprite(s) {
  const out = new Uint8Array(64);
  for (let y = 0; y < H; y++) {
    const row = (s.rows[y] || '').padEnd(width(s), '.');
    for (let b = 0; b < 3; b++) out[y * 3 + b] = encodeByte(row, b, s.multi);
  }
  return out;
}

/** The sprite in 63 or 64 VIC bytes, back as rows (for importing .spr/.bin files). */
export function decodeSprite(bytes, multi, name = 'sprite') {
  const rows = [];
  for (let y = 0; y < H; y++) {
    let row = '';
    for (let b = 0; b < 3; b++) {
      const v = bytes[y * 3 + b] || 0;
      if (multi) for (let i = 0; i < 4; i++) row += UNPAIR[(v >> (6 - 2 * i)) & 3];
      else for (let i = 0; i < 8; i++) row += v & (0x80 >> i) ? '1' : '.';
    }
    rows.push(row);
  }
  return { name, multi, color: 1, flip: false, rows };
}

/** `s` mirrored left to right. */
export const mirror = (s) => {
  const turn = (rows) => rows.map((r) => [...r].reverse().join(''));
  return { ...s, rows: turn(s.rows), ...(s.outline && { outline: turn(s.outline) }) };
};

/** The single images `s` is made of. */
export function parts(s) {
  const [across, down] = size(s);
  const out = [];
  const cut = (rows, w, look) => {
    for (let y = 0; y < down; y++) {
      for (let x = 0; x < across; x++) out.push({ ...look, rows: fitRows(rows.slice(y * H).map((r) => r.slice(x * w)), w, H) });
    }
  };
  if (s.outline) cut(s.outline, W, { name: `${s.name} outline`, multi: false, color: 0 });
  cut(s.rows, s.multi ? 12 : 24, { name: s.name, multi: !!s.multi, color: s.color });
  return out;
}

/** `s` in the other mode: hires pairs become one multicolour pixel and back. */
export function convert(s, multi) {
  if (multi === s.multi) return s;
  const rows = s.rows.map((r) => (multi
    ? [...Array(12)].map((_, i) => (r[2 * i] !== '.' || r[2 * i + 1] !== '.' ? '1' : '.')).join('')
    : [...r].map((p) => (p === '.' ? '..' : '11')).join('')));
  return { ...s, multi, rows };
}

/** The images of `sprites`, in order: each sprite's, then its mirror's if flipped. The first of each has its name. */
const imagesOf = (sprites) => sprites.flatMap((s) => (s.flip ? [s, { ...mirror(s), name: `${s.name}_flip` }] : [s])
  .flatMap((f) => parts(f).map((p, i) => ({ ...p, constName: i ? null : f.name }))));

/** The images in the C64's sprite memory, for bb_spr(). */
export const images = (sheet) => imagesOf(sheet.sprites.filter((s) => !s.load));
/** Those kept in the program, for bb_spr_load(). */
export const pictures = (sheet) => imagesOf(sheet.sprites.filter((s) => s.load));

/** Pack an image's 63 bytes for bb_picture(): for each 8, a byte with a bit for each that is not as the one above it (in
 * the line before; above the first is 0), and then those. A drawing's lines are much alike: Brawler's take 5/9. */
export function packPicture(bytes) {
  const out = [];
  for (let i = 0; i < 63; i += 8) {
    const flags = out.push(0) - 1;
    for (let k = i; k < Math.min(63, i + 8); k++) {
      if (bytes[k] === (k < 3 ? 0 : bytes[k - 3])) continue;
      out[flags] |= 1 << (k - i);
      out.push(bytes[k]);
    }
  }
  return out;
}

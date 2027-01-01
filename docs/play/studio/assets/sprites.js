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
//   "load": "more"      loaded as well, and always after the one before it: it
//                       has no PIC_ of its own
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

/** The images of `sprites`, in order: each sprite's, then its mirror's if flipped. The first of each has its name, but not
 * of one that only goes on from the one before. */
const imagesOf = (sprites) => sprites.flatMap((s) => (s.flip ? [s, { ...mirror(s), name: `${s.name}_flip` }] : [s])
  .flatMap((f) => parts(f).map((p, i) => ({ ...p, constName: i || f.load === 'more' ? null : f.name }))));

/** The images in the C64's sprite memory, for bb_spr(). */
export const images = (sheet) => imagesOf(sheet.sprites.filter((s) => !s.load));
/** Those kept in the program, for bb_spr_load(). */
export const pictures = (sheet) => imagesOf(sheet.sprites.filter((s) => s.load));

/* Loaded pictures, packed for bb_picture(). An image goes line by line: which of its 3 bytes are not as the line above has
 * them (3 bits), then those bytes, each in two halves. What comes is a Huffman code from the tree for what was there: for
 * the 3 bits the line above's, for half a byte the half above it, and outlines (hires) have trees of their own, so there are
 * 2 x (8 + 16). Those much alike share one. Brawler's pictures take a third of their size. */
const PLACES = 48;
/** A tree's node is a byte: from here on a leaf, its symbol after it, and below it where its two nodes are. */
const LEAF = 240;

/** Call `use(place, symbol)` for everything that is packed of an image. */
function walk(bytes, multi, use) {
  const base = multi ? 24 : 0;
  let mask = 0;
  for (let i = 0; i < 63; i += 3) {
    const above = [0, 1, 2].map((k) => (i ? bytes[i + k - 3] : 0));
    const was = base + mask;
    mask = above.reduce((m, v, k) => m | (bytes[i + k] !== v ? 1 << k : 0), 0);
    use(was, mask);
    above.forEach((v, k) => {
      if (!(mask >> k & 1)) return;
      use(base + 8 + (v >> 4), bytes[i + k] >> 4);
      use(base + 8 + (v & 15), bytes[i + k] & 15);
    });
  }
}

/** The Huffman tree for how often each of 16 symbols comes, its size and that of what it packs, in bits. */
function huffman(counts) {
  let list = [...counts].flatMap((n, symbol) => (n ? [{ n, symbol }] : []));
  if (!list.length) list = [{ n: 0, symbol: 0 }];
  let bits = 0, nodes = 0;
  while (list.length > 1) {
    list.sort((a, b) => a.n - b.n);
    const [a, b] = list.splice(0, 2);
    bits += a.n + b.n;
    nodes++;
    list.push({ n: a.n + b.n, kids: [a, b] });
  }
  return { counts, root: list[0], nodes, cost: bits + nodes * 16 };
}

/** One tree for several places where that makes all smaller, and until they fit: [{ places, root }] */
function shareTrees(counts) {
  let trees = counts.map((c, place) => ({ ...huffman(c), places: [place] }));
  const kind = (t) => t.places[0] % 24 < 8; // 3 bits or 4
  const known = new Map();
  const together = (a, b) => {
    const key = `${a.places}+${b.places}`;
    if (!known.has(key)) known.set(key, { ...huffman(a.counts.map((n, i) => n + b.counts[i])), places: [...a.places, ...b.places] });
    return known.get(key);
  };
  for (;;) {
    let best = null;
    trees.forEach((a, i) => trees.slice(i + 1).forEach((b) => {
      if (kind(a) !== kind(b)) return;
      const c = together(a, b), gain = a.cost + b.cost - c.cost;
      if (!best || gain > best.gain) best = { a, b, c, gain };
    }));
    if (!best || (best.gain < 0 && trees.reduce((n, t) => n + t.nodes, 0) <= LEAF)) return trees;
    trees = [...trees.filter((t) => t !== best.a && t !== best.b), best.c];
  }
}

/** Pack `pics`, the images of pictures(): { trees: where each place's tree begins, left, right: its nodes, drawings: the
 * bytes of each that has a name, with what goes on from it }. */
export function packPictures(pics) {
  const images = pics.map((p) => ({ ...p, bytes: encodeSprite(p) }));
  const counts = Array.from({ length: PLACES }, () => Array(16).fill(0));
  for (const p of images) walk(p.bytes, p.multi, (place, symbol) => counts[place][symbol]++);
  const trees = Array(PLACES).fill(LEAF), left = [], right = [], codes = [];
  const lay = (node, code, table) => {
    if (!node.kids) {
      table[node.symbol] = code;
      return LEAF + node.symbol;
    }
    const at = left.push(0) - 1;
    right.push(0);
    left[at] = lay(node.kids[0], `${code}0`, table);
    right[at] = lay(node.kids[1], `${code}1`, table);
    return at;
  };
  for (const { root, places } of shareTrees(counts)) {
    const table = [], at = lay(root, '', table);
    for (const p of places) [trees[p], codes[p]] = [at, table];
  }
  const drawings = []; // (as bits)
  for (const p of images) {
    if (p.constName) drawings.push('');
    walk(p.bytes, p.multi, (place, symbol) => { drawings[drawings.length - 1] += codes[place][symbol]; });
  }
  return { trees, left, right, drawings: drawings.map((bits) => (bits.match(/.{1,8}/g) || []).map((b) => parseInt(b.padEnd(8, '0'), 2))) };
}

/** The bytes of `kinds.length` images (true for a multicolour one) out of a drawing, as bb_picture() gets them. */
export function unpackPicture({ trees, left, right }, drawing, kinds) {
  let at = 0;
  const symbol = (place) => {
    let node = trees[place];
    for (; node < LEAF; at++) node = (drawing[at >> 3] >> (7 - (at & 7)) & 1 ? right : left)[node];
    return node - LEAF;
  };
  return kinds.map((multi) => {
    const out = [], base = multi ? 24 : 0;
    for (let i = 0, mask = 0; i < 63; i += 3) {
      mask = symbol(base + mask);
      for (let k = 0; k < 3; k++) {
        const above = i ? out[i + k - 3] : 0;
        out.push(mask >> k & 1 ? symbol(base + 8 + (above >> 4)) << 4 | symbol(base + 8 + (above & 15)) : above);
      }
    }
    return out;
  });
}

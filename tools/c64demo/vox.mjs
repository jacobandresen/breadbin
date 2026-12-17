// vox - the flyover in the multicolour bitmap's own resolution: 160
// pixels across, a row every two lines (72 rows below the sky's picture).
// The JS reference of demo.asm's renderer: the same tables, the same steps.
//
// Colours. Every cell of a row of cells has the same three (the screen and
// colour RAM set once): the far rows hazier. A pixel's code says which:
//   00 the line's background (the raster): the sky above the horizon, the sea
//      below it (so the sea darkens towards the camera by itself)
//   01 roofs (red near, pink far)   10 grass (green)   11 stone (light grey, white)
// The world's materials are pairs of codes, checkered (shade, fog, glint).
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { PAL, yuv, dist, mix, rand, convert, render, picFile, W, H, ROWS } from './pics.mjs';

export const SKY_CELLS = 5;              // (5: 40 lines, ny1's cloudy sky; the scene 8 lines lower)              // (3: 24 lines, the caption and a sliver of sky: the houses higher, as the photo)              // the sky's picture: the top rows of cells
const SKY_ROWS = 16;
export const TOP = SKY_CELLS * 8;       // the first line drawn (40)
export const RR = (H - TOP) / 2;        // 72 rows
export const MW = 256, MH = 16;         // the map: a byte a cell, material (3 bits) | height (5); a cell
                                         // half a step across, a whole one deep (the 17 depths sample no finer deep)
export const DEPTHS = 17;                // (18 cost 10% more: a far depth samples every pixel)
export const NEAR = 16;                  // the nearest depths: one sample a byte (4 pixels), whole bytes drawn
const H0 = 20;                          // the horizon's row (eye level low, the boats' decks: the houses rise over it, as the photo)
const D0 = 10, DMAX = 128, FOVK = 0.02;  // (in cells: half the old size, so twice the old numbers)
const depth = (i) => D0 * (DMAX / D0) ** (i / (DEPTHS - 1));
const CAMH = 7;                         // (low: from the far quay, as the photo)
const SCALE = ((RR - H0) * D0) / CAMH;  // flat ground at the nearest depth: the bottom row

// materials: [code even, code odd] (checkered by column + row)
// Nyhavn (the photo "Classic Nyhavn I", Commons): the houses' fronts each a colour,
// terracotta roofs, white awnings and masts, the quays' stone, the canal
export const MAT = {
  water: [2, 0], quay: [1, 0], roof: [1, 1], fY: [2, 2],   // (water: 2, dark grey in the canal's rows, dithered with the blue: the photo's grey-blue; quay: the crowd: dark)          // (fY, fR, fW, fB: yellow, red, white, light blue fronts: the sky's line colour behind, white windows)
  fR: [1, 0], fW: [3, 3], fB: [0, 0], mast: [3, 3],   // (mast: the awnings, white)
};
const MATS = Object.keys(MAT);
const M = Object.fromEntries(MATS.map((k, i) => [k, i]));

// the colours of each row of cells: [01, 10, 11], the far rows hazier
// (each cell its own: the screen and colour memory are per cell; between the
// levels the cells dithered, ordered, so no seam runs across the land)
const LEVELS = [[10, 7, 15], [10, 7, 15], [10, 7, 15], [10, 7, 15]]; // (terracotta, yellow, white: Nyhavn's; the far a little hazier) // (the far: light grey, not white: hazy, as the photos' horizon)
const B4 = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]];
export function bandColours(cr, c = 0) {
  // Nyhavn's: terracotta, yellow, and white on the left (the north row's fronts, its
  // awnings), light grey on the right (the south quay's paving): the camera keeps to the
  // canal, so the left of the screen is always the row, the right the quay
  // (the camera at a fixed distance: the screen's rows show fixed rows of the world; from
  // line 104, cell row 13 (the crowd under the awnings, line 102, too), the canal and its ships: their hulls black (01), the cabins white)
  return cr >= 14 ? [0, 11, 1] : [10, 7, 1];
}// the line backgrounds: dusk above the horizon, the sea below, dithered line by line where they change
export function lineBackgrounds() {
  // [the line it ends before, colour]: the sky grey to the glow, the horizon's yellow; the water
  // grey far (the sky in it), light blue, darker blue the nearest third (as the photos')
  const bands = [[66, 14], [999, 6]]; // (light blue down to the awnings (line 98): the sky, the blue fronts, the white fronts' glass; below, the quay and the canal dark blue)
  const at = (y) => bands.find(([e]) => y < e)[1];
  return Array.from({ length: H - TOP }, (_, y) => (bands.some(([e]) => y >= e - 2 && y < e + 2) && y & 1 ? at(y + 4) : at(y)));
}

/** The world: 256 x 32 (repeating as the camera flies on), a byte a cell: material (top 3 bits), height (low 5). */
export function world() {
  // (built in rows half as deep, 32, then every other kept: the shapes as drawn)
  const FH = MH * 2;
  const mat = new Uint8Array(MW * FH), hgt = new Uint8Array(MW * FH), bld = new Uint8Array(MW * FH); // (bld: a building's cell)
  const at = (x, y) => (y & (FH - 1)) * MW + (x & (MW - 1));
  const set = (x, y, m, h) => { mat[at(x, y)] = M[m]; hgt[at(x, y)] = Math.max(0, Math.min(31, Math.round(h))); };
  const hash = (a, b) => { let n = (a * 374761393 + b * 668265263) | 0; n = Math.imul(n ^ (n >>> 13), 1274126177); return ((n ^ (n >>> 16)) >>> 0) / 4294967296; };
  // Nyhavn as the photo sees it: across the canal, the camera gliding along it (x). Away
  // from the camera, by rows (r: two of the fine rows, the odd one kept): the water; the
  // ships moored, masts; the quay; the cafés' awnings; the fronts, each house 8 cells
  // wide, a colour, 5-7 floors; its body; its roof, gabled (a triangle over the front:
  // the ridge highest over the house's middle); the rows behind, lower (hidden)
  const FRONTS = ['fY', 'fR', 'fW', 'fB', 'fY', 'fR', 'fB', 'fW', 'fY', 'fB', 'fR', 'fY'];
  // the ships moored along the quay: [first cell, length] (masts at a quarter and a half)
  const SHIP = new Int8Array(MW).fill(-1), SHIPLEN = new Uint8Array(MW);
  for (const [s, l] of [[1, 11], [15, 9], [26, 13], [43, 10], [55, 12], [70, 11], [84, 9], [95, 13], [112, 10], [124, 12], [139, 11], [153, 9], [164, 13], [181, 10], [193, 12], [208, 11], [222, 9], [233, 13]]) for (let k = 0; k < l; k++) { SHIP[s + k] = k; SHIPLEN[s + k] = l; }
  // houses 6 or 7 cells wide (about five windows, as the photo's), 40 of them round the map
  const HOUSE = []; for (let h = 0, x0 = 0; x0 < MW; h++) { const w = [6, 7, 6, 7, 6][h % 5]; for (let k = 0; k < w && x0 + k < MW; k++) HOUSE[x0 + k] = [h, k, w]; x0 += w; }
  for (let y = 0; y < FH; y++) for (let x = 0; x < MW; x++) {
    const r = y >> 1, [house, hx, hw] = HOUSE[x];   // (the house, the cell in it, its width)
    const hh = 2 * (4 + ((house * 7 + 2) % 3)) + ((house * 5) % 2);   // (4-6 floors with the roof, uneven)
    const front = FRONTS[house % FRONTS.length];
    // (the camera at a fixed distance: rows 5, 6, 8, 9, 11, 12, 15.. the ones sampled)
    if (r < 6) set(x, y, 'water', 0);
    else if (r === 6 || r === 7) { const k = SHIP[x];   // (ships: long black hulls, the bow and stern raised, a white cabin aft)
      const n = SHIPLEN[x], white = n === 9;   // (the shortest: white motorboats, a dark cabin; as the photo's on the right)
      const [m, h] = k < 0 || (white && (k === 0 || k > 6)) ? ['water', 0]
        : white ? (k === 3 || k === 4 ? ['roof', 2] : ['mast', 1])
        : k === 0 || k === n - 1 ? ['roof', 2] : k >= 6 && k < 8 && n > 9 ? ['mast', 2] : ['roof', 1];
      set(x, y, m, h); } // (low: a hull a cell high)
    else if (r === 8) set(x, y, 'quay', 4);                          // the quay under the awnings: the crowd in shade (black and blue, dithered)
    else if (r === 9) set(x, y, 'mast', 4);                           // the awnings (white)
    else if (r === 10 || r === 11) set(x, y, front, hh);
    else if (r === 12 || r === 13) set(x, y, house % 4 === 3 ? 'quay' : 'roof', Math.min(15, hh - 1)); // the gable (15 at most: higher, over the picture's top): steep (a third of the house), one in four slate (dark) (two rows: one, the samples can skip)
    else set(x, y, 'roof', hh - 6);
  }
  // masts: on the ships, tall (wood)
  for (let x = 0; x < MW; x++) if ((SHIP[x] === 3 && SHIPLEN[x] !== 9) || (SHIPLEN[x] > 11 && SHIP[x] === 10)) set(x, 13, 'quay', 28); // (the masts: dark) // (dark, as the photo's)
  // every other row (the odd: streets, towers, the dome all on it)
  const cm = new Uint8Array(MW * MH), ch = new Uint8Array(MW * MH), cb = new Uint8Array(MW * MH);
  for (let y = 0; y < MH; y++) for (let x = 0; x < MW; x++) { const f = at(x, 2 * y + 1); cm[y * MW + x] = mat[f]; ch[y * MW + x] = hgt[f]; cb[y * MW + x] = bld[f]; }
  mat.set(cm); hgt.set(ch); bld.set(cb);
  {
  const at = (x, y) => (y & (MH - 1)) * MW + (x & (MW - 1));
  // fronts (the sun ahead): buildings' walls, grass slopes in shade
  for (let y = MH - 1; y >= 0; y--) for (let x = 0; x < MW; x++) {
    const i = at(x, y), f = at(x, y - 1);
    // (grass by its slope over two cells, not each rounding step of its height: no streaks)
    // (a building's front or side, higher than its neighbour that way: its wall, the
    // windows lit; the camera to the city's right sees the sides too)
    if (false && bld[i] && (hgt[i] > hgt[f] + 1 || hgt[i] > Math.min(hgt[at(x - 1, y)], hgt[at(x + 1, y)]) + 1)) mat[i] = M.facade;

  }
  }
  return Uint8Array.from(mat.subarray(0, MW * MH), (m, i) => (m << 5) | hgt[i]);
}

// textures: the near spans of walls, roofs, copper and stone drawn from a strip (a byte a
// row, its 4 pixels), from the span's top down, not a flat checker: windows in floors,
// tile courses, seams; the strip's rows a screen row each (the 6502: (strip - top),y)
export const TEXN = 72, TEXMAT = ['fY', 'fR', 'fW', 'fB', 'roof', 'crowd', 'mastx', 'boat', 'ripple'],
  // each strip as long as its longest span (setup() checks): packed, 201 bytes, not 8 x 72 (the masts': the rigging's rows, by the pixels from the mast) (the asm's vtexl/vtexh: the same)
  TEXLEN = [32, 28, 24, 32, 20, 24, 21, 20, 8], TEXO = TEXLEN.map((_, t) => TEXLEN.slice(0, t).reduce((a, b) => a + b, 0)), TEXD = 11; // (roofs and copper flat: textured, busy; water: its spans a
                                         // few rows each, a strip from each top a grid) // (TEXD: the depths textured)
export function texStrip(t) {
  const ROOF = 6;   // (rows of roof: 12 lines)
  const code = (rr, p) => {
    switch (TEXMAT[t]) {
      // the ships' hulls (and what else is 'roof', near: the back roofs): a white rail, then black (01)
      case 'roof': return rr < 2 ? 3 : 1;
      // the crowd under the awnings (the quay, as depth CROWD_D sees it: with the camera at a fixed
      // distance it sees only that row): the awnings' white valance, scalloped, then people
      // (heads, shirts: white, grey, black, the shade between), their legs in shade
      // the masts (the quay's material as depth MAST_D sees it: only the ships' row): a pixel wide,
      // a yard across near the top (the strip from the screen's top: the masts are clipped there)
      case 'mastx': return 0;   // (a marker: frame() / vmast draw the masts over what's behind; its rows: tables())
      // the white boats and the cabins (white, as depth BOAT_D sees it: only the ships' row): a
      // row of portholes, the waterline dark
      case 'boat': return rr === 3 && (p & 1) ? 1 : 3;
      // the canal near (the water as depths 0-2 see it): ripples, dashes of dark grey, a glint
      case 'ripple': return ((rr, p) => rr % 2 === 0 ? (((rr >> 1) + p) % 4 < 2 ? 2 : 0) : (p === ((rr * 3) & 3) && rr % 4 === 1 ? 3 : 0))(rr, p);
      case 'crowd': {
        if (rr === 0) return 3;
        if (rr <= 2) return p < 2 ? 3 : 0;
        if (rr >= 14) return (rr + p) & 1 ? 1 : 0;
        return [0, 1, 2, 3, 1, 0, 2][(rr * 5 + p * 3 + ((rr >> 2) & 1) * p) % 7];
      }
      // a front: its colour, a row of windows (the glass: the line's colour, 00) each floor
      default: { const [a, b] = MAT[TEXMAT[t]]; const c = a;
        // the roof on top of the front (the strip runs from the span's top, whatever the depth):
        // terracotta tiles, a dormer in each cell (white, its glass the sky's), then the white cornice
        if (rr < ROOF) return rr >= 2 && rr <= 4 && (p === 1 || p === 2) ? (rr === 3 && p === 1 ? 0 : 3) : 1;
        if (rr === ROOF) return 3;
        rr -= ROOF + 1;
        // (the windows white, as the photo's frames; on a white front, the glass: 00)
        return rr % 4 >= 1 && rr % 4 <= 2 && (p === 1 || p === 2) ? (TEXMAT[t] === 'fW' || TEXMAT[t] === 'fY' ? 0 : 3) : c; }   // (tall windows, two rows of four: the old houses')
    }
  };
  return Uint8Array.from({ length: TEXN }, (_, rr) => [0, 1, 2, 3].reduce((b, sub) => b | (code(rr, sub) << (6 - 2 * sub)), 0));
}

const CROWD_D = 3, MAST_D = 2;
const MASTX = 6;   // (TEXMAT's 'mastx')
const MASTCELL = (MATS.indexOf('quay') << 5) | 28;   // (a mast's map byte)
const RIG = 20;    // (the rigging: the stays reach the deck 20 pixels from the mast)   // (the depth that sees the quay's row, 8)
export function tables() {
  // proj: the row each height shows at, by depth (clamped to the screen)
  const proj = new Uint8Array(DEPTHS * 32);
  for (let i = 0; i < DEPTHS; i++) for (let h = 0; h < 32; h++) proj[i * 32 + h] = Math.max(0, Math.min(RR, Math.round(H0 + ((CAMH - h) * SCALE) / depth(i))));
  // the codes of each material by depth: fog turns them to 00 (the haze), checkered;
  // twice: the far half of a cell its variant (roofs' ridges, waves, furrows),
  // so the ground has lines that come towards the camera
  const VARIANT = {};                  // (the lights' streaks: broken by the waves)
  const fogc = new Uint8Array(2 * DEPTHS * 8 * 2);
  const texi = new Int8Array(2 * DEPTHS * 8).fill(-1);  // (a textured material's strip, by depth)
  for (let v = 0; v < 2; v++) for (let i = 0; i < DEPTHS; i++) for (let m = 0; m < 8; m++) {
    const name = v ? VARIANT[MATS[m]] ?? MATS[m] : MATS[m];
    const [a, b] = MAT[name] ?? [0, 0];
    const f = Math.max(0, (i - 11) / 6);
    // (glints: the far sea's glitter only; near, a cell is a big square: clean water)
    const glint = false;
    // (facades: near, a wall in shade, brick on dusk; far, the lit windows sparkle)
    const brick = false;
    if (i < TEXD && TEXMAT.includes(name)) texi[(v * DEPTHS + i) * 8 + m] = TEXMAT.indexOf(name);
    if (i === MAST_D && name === 'mast') texi[(v * DEPTHS + i) * 8 + m] = TEXMAT.indexOf('boat');
    if (i === MAST_D && name === 'quay') texi[(v * DEPTHS + i) * 8 + m] = TEXMAT.indexOf('mastx');
    if (i <= MAST_D && name === 'water') texi[(v * DEPTHS + i) * 8 + m] = TEXMAT.indexOf('ripple');
    if (i === CROWD_D && name === 'quay') texi[(v * DEPTHS + i) * 8 + m] = TEXMAT.indexOf('crowd');
    fogc[((v * DEPTHS + i) * 8 + m) * 2] = glint ? 0 : brick ? 1 : a;
    fogc[((v * DEPTHS + i) * 8 + m) * 2 + 1] = f > 0.5 || glint || brick ? 0 : b;
  }
  const dz = [], dx = [], left = [];
  for (let i = 0; i < DEPTHS; i++) {
    const d = depth(i);
    dz.push(Math.round(d * 256));
    const step = Math.round(d * FOVK * 256);
    dx.push(step);
    left.push(step * 80);
  }
  const tex = Uint8Array.from(TEXMAT.flatMap((_, t) => [...texStrip(t)].slice(0, TEXLEN[t])));
  // (the masts' strip: the rigging's rows, by the pixels from the mast: from the top (0) to the deck)
  for (let d = 0; d <= RIG; d++) tex[TEXO[MASTX] + d] = Math.round(d * proj[MAST_D * 32 + 1] / RIG);
  return { proj, fogc, texi, tex, dz, dx, left };
}

export function setup() {
  return { map: world(), ...tables(), bg: lineBackgrounds() };
}

/** One picture: the bitmap's bytes for the drawn lines (TOP..H), as the 6502 makes them. */
export function frame(s, camx, camy) {
  const bm = new Uint8Array(40 * (H - TOP));     // [line][byte column]
  // the masts on the screen (depth MAST_D's samples, a byte each): their pixels, for the rigging
  const masts = [];
  { const i = MAST_D, y = ((camy + s.dz[i]) >> 9) & (MH - 1);
    for (let bc = 0; bc < 40; bc++) if (s.map[y * MW + (((camx - s.left[i] + 2 * s.dx[i] + bc * 4 * s.dx[i]) >> 8) & 255)] === MASTCELL) masts.push(bc * 4 + 1); }
  for (let bc = 0; bc < 40; bc++) {
    const bufs = [0, 1, 2, 3].map(() => new Uint8Array(RR));
    // the near depths: once for the byte (its middle), all four columns drawn
    let ynear = RR, mastEnd = -1;   // (a mast in this byte: its pixel ored in at the end, down to mastEnd)
    for (let i = 0; i < NEAR; i++) {
      const x = ((camx - s.left[i] + 2 * s.dx[i] + bc * 4 * s.dx[i]) >> 8) & 255;
      const y = ((camy + s.dz[i]) >> 9) & (MH - 1);
      const v = ((camy + s.dz[i]) >> 8) & 1;
      const m = s.map[y * MW + x];
      const row0 = s.proj[i * 32 + (m & 31)];
      if (row0 < ynear) {
        const k = ((v * DEPTHS + i) * 8 + (m >> 5)) * 2;
        let t = s.texi[k >> 1], row = row0;
        // a mast (its strip a marker): see-through above the deck (what's behind drawn there,
        // the mast's pixel ored in once the byte is done), the hull below (the hulls' strip)
        if (t === MASTX) { mastEnd = row = s.proj[i * 32 + 1]; t = TEXMAT.indexOf('roof'); if (row >= ynear) continue; }
        if (t >= 0) for (let r = row; r < ynear; r++) for (let sub = 0; sub < 4; sub++) { if (r - row >= TEXLEN[t]) throw new Error(`strip ${t}: a span of ${ynear - row} rows`); bufs[sub][r] = (s.tex[TEXO[t] + r - row] >> (6 - 2 * sub)) & 3; }
        else for (let r = row; r < ynear; r++) for (let sub = 0; sub < 4; sub++) bufs[sub][r] = s.fogc[k + ((sub + r) & 1)];
        ynear = row;
      }
    }
    for (let sub = 0; sub < 4; sub++) {
      const col = bc * 4 + sub;
      const buf = bufs[sub];
      let ymin = ynear;
      for (let i = NEAR; i < DEPTHS; i++) {
        const x = ((camx - s.left[i] + col * s.dx[i]) >> 8) & 255;
        const y = ((camy + s.dz[i]) >> 9) & (MH - 1);
        const v = ((camy + s.dz[i]) >> 8) & 1;
        const m = s.map[y * MW + x];
        const row = s.proj[i * 32 + (m & 31)];
        if (row < ymin) {
          const k = ((v * DEPTHS + i) * 8 + (m >> 5)) * 2;
          for (let r = row; r < ymin; r++) buf[r] = s.fogc[k + ((col + r) & 1)];
          ymin = row;
        }
      }
      // above: the sky (00)
    }
    // the mast: pixel 1 (01) down to the deck, a yard across pixels 0-2 at rows 9-10
    // the rigging: a stay each way from each mast's top down to its deck, RIG pixels off
    for (const mx of masts) for (let sub = 0; sub < 4; sub++) {
      const d = Math.abs(bc * 4 + sub - mx);
      if (d >= 1 && d <= RIG) for (let r = s.tex[TEXO[MASTX] + d - 1]; r < s.tex[TEXO[MASTX] + d]; r++) bufs[sub][r] = 1;
    }
    for (let r = 0; r < mastEnd; r++) for (let sub = 0; sub < 4; sub++) if (sub === 1 || ((r === 9 || r === 10) && sub < 3)) bufs[sub][r] = 1;
    for (let r = 0; r < RR; r++) {
      const b = (bufs[0][r] << 6) | (bufs[1][r] << 4) | (bufs[2][r] << 2) | bufs[3][r];
      bm[(2 * r) * 40 + bc] = b;
      bm[(2 * r + 1) * 40 + bc] = b;
    }
  }
  return bm;
}

/** What the C64 shows (RGB 320 x 184): the sky's picture, then the drawn lines. */
let skyShown = null;
export function show(s, bm) {
  skyShown ??= render(voxel().pic);
  const out = new Uint8Array(320 * H * 3);
  out.set(skyShown.subarray(0, 320 * TOP * 3));
  for (let y = TOP; y < H; y++) {
    for (let x = 0; x < 160; x++) {
      const cols = bandColours(y >> 3, x >> 2);
      const k = (bm[(y - TOP) * 40 + (x >> 2)] >> (6 - 2 * (x & 3))) & 3;
      const c = k ? cols[k - 1] : s.bg[y - TOP];
      for (const xx of [2 * x, 2 * x + 1]) out.set(PAL[c], (y * 320 + xx) * 3);
    }
  }
  return out;
}

// fog in the bin: a byte for each depth and material, its two codes (even | odd << 2)
export const OFS = { map: 0, proj: MW * MH, fog: MW * MH + DEPTHS * 32, dz: MW * MH + DEPTHS * 48, dx: MW * MH + DEPTHS * 50, left: MW * MH + DEPTHS * 52, tex: MW * MH + DEPTHS * 54, pic: MW * MH + DEPTHS * 54 + TEXO.at(-1) + TEXLEN.at(-1) }; // (fog: 8 materials a depth, twice)

/**
 * The sky, painted in the C64's own colours (no conversion): the dusk in
 * bands, line by line the background (00), each band dithering into the
 * next over its last lines (the next band's colour in a cell colour, a
 * checkerboard thinning out); stars; long clouds, lit from below; the sun,
 * yellow to orange, sliced below its middle. Each cell's colours: the few it
 * needs besides the line's background.
 */
export const SKYBANDS = [[0, 6], [8, 14]]; // [first line, colour]: a summer's day, as the photo: blue, lighter down // [first line, colour]: the blue hour, as the harbour photo at dusk: blue-grey, paler down // [first line, colour]: the blue hour, as the harbour photo at dusk: night above, blue, pale, the glow
export const SUN = { x: 44, y: 99, r: 1 };   // (set: its rim over the horizon, the glow above it)
const STARS = (() => { const r = rand(4242); return new Set(Array.from({ length: 24 }, () => Math.floor(r() * 12) * 160 + Math.floor(r() * 160))); })();
// "COPENHAGEN" over the sky: a 4 x 5 font of its own (no ROM's), centred, a shadow below right
const FONT45 = {
  C: ['.###', '#...', '#...', '#...', '.###'], O: ['.##.', '#..#', '#..#', '#..#', '.##.'],
  P: ['###.', '#..#', '###.', '#...', '#...'], E: ['####', '#...', '###.', '#...', '####'],
  N: ['#..#', '##.#', '#.##', '#..#', '#..#'], H: ['#..#', '#..#', '####', '#..#', '#..#'],
  A: ['.##.', '#..#', '####', '#..#', '#..#'], G: ['.###', '#...', '#.##', '#..#', '.###'],
};
const CAPTION = new Set(), CAPTION_SHADOW = new Set();
{
  const text = 'COPENHAGEN', x0 = 80 - (text.length * 5 - 1) / 2 | 0, y0 = 1;
  [...text].forEach((ch, i) => FONT45[ch].forEach((row, dy) => [...row].forEach((p, dx) => {
    if (p === '#') CAPTION.add((y0 + dy) * 160 + x0 + i * 5 + dx);
  })));
  for (const k of CAPTION) if (!CAPTION.has(k + 161)) CAPTION_SHADOW.add(k + 161);
}
const rgbDist = (a, b) => (a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2;
// value noise for the clouds: a lattice of hashed values, smoothed, two octaves (wide: puffs
// longer than high, as seen from below)
const lat = (i, j) => { let h = (i * 374761393 + j * 668265263) >>> 0; h = ((h ^ (h >>> 13)) * 1274126177) >>> 0; return (h & 0xffff) / 0xffff; };
const vnoise = (x, y) => { const i = Math.floor(x), j = Math.floor(y), fx = x - i, fy = y - j, sx = fx * fx * (3 - 2 * fx), sy = fy * fy * (3 - 2 * fy);
  const a = lat(i, j) + (lat(i + 1, j) - lat(i, j)) * sx, b = lat(i, j + 1) + (lat(i + 1, j + 1) - lat(i, j + 1)) * sx; return a + (b - a) * sy; };
const cloud = (x, y) => 0.8 * vnoise(x / 16, y / 6) + 0.2 * vnoise(x / 8, y / 3 + 17);
export function skyPic() {
  const band = (y) => SKYBANDS.filter(([l]) => y >= l).at(-1)[1];
  const next = (y) => SKYBANDS.find(([l]) => l > y);
  const BAYER4 = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]];
  const px = (x, y) => {
    // the sun
    const dx = (x - SUN.x) * 2 / 2, dy = y - SUN.y;
    if (dx * dx + dy * dy <= SUN.r * SUN.r && !(dy > 2 && (dy % 4 === 0 || (dy > 8 && dy % 4 === 3)))) {
      const t = (dy + SUN.r) / (2 * SUN.r);
      return t * 24 > BAYER4[y & 3][x & 3] + 10 ? 8 : t < 0.25 && BAYER4[y & 3][x & 3] > 9 ? 1 : 7;
    }
    // clouds: puffs, flat below and lumpy above (a row of bumps), purple, lit
    // pink from below by the sun
    // ny1's sky: a field of fair-weather clouds, white, their undersides light grey, the blue between
    { const v = cloud(x, y);
      const th = 0.56 + Math.max(0, y - 20) * 0.04;   // (thinning to none by the picture's foot: no edge where the scene's sky begins)
      if (y > 7 && v > th) return cloud(x, y + 2) <= th || cloud(x, y + 1) <= th ? 15 : 1; }
    for (const [cx, cy, w, hh] of []) {
      const ddy = y - cy, ddx = x - cx;
      if (ddy > 0 || ddy < -hh - 1 || Math.abs(ddx) > w) continue;
      const top = -hh * Math.sqrt(1 - (ddx / w) ** 2) * (0.55 + 0.45 * Math.abs(Math.sin((ddx + cx) / 4.1)));
      // (the body darker than the sky behind it, a silhouette; the underside lit)
      const body = 1; // (white: a summer's day) // (one a cloud: the band at its base)
      if (ddy >= Math.round(top)) return ddy === 0 ? 10 : ddy === -1 && BAYER4[y & 3][x & 3] < 8 ? 10 : body;
    }
    // the caption, and the stars
    if (CAPTION.has(y * 160 + x)) return 1;
    if (CAPTION_SHADOW.has(y * 160 + x)) return 0;
    if (STARS.has(y * 160 + x)) return y < 6 ? 1 : 15;
    // the bands, dithering into the next
    const n = next(y);
    if (n) {
      const toGo = n[0] - y; // lines left in this band
      if (toGo <= 3 && BAYER4[y & 3][x & 3] < (4 - toGo) * 4) return n[1];
    }
    return band(y);
  };
  const bitmap = new Uint8Array(40 * SKY_CELLS * 8), screen = new Uint8Array(40 * SKY_CELLS), colour = new Uint8Array(40 * SKY_CELLS);
  const bg = Array.from({ length: SKY_CELLS * 8 }, (_, y) => band(y));
  for (let r = 0; r < SKY_CELLS; r++) for (let c = 0; c < 40; c++) {
    const count = new Map();
    for (let y = r * 8; y < r * 8 + 8; y++) for (let x = c * 4; x < c * 4 + 4; x++) {
      const k = px(x, y);
      if (k !== bg[y]) count.set(k, (count.get(k) ?? 0) + 1);
    }
    // the three most used; a fourth or more (a cloud's edge on a band's dither): each
    // pixel of it the nearest of the line's background and the three
    const cols = [...count.entries()].sort((a, b) => b[1] - a[1]).map(([k]) => k).slice(0, 3);
    while (cols.length < 3) cols.push(0);
    screen[r * 40 + c] = (cols[0] << 4) | cols[1];
    colour[r * 40 + c] = cols[2];
    const near = (k, b) => [b, ...cols].reduce((best, o) => (rgbDist(PAL[o], PAL[k]) < rgbDist(PAL[best], PAL[k]) ? o : best), b);
    for (let y = 0; y < 8; y++) {
      let b = 0;
      for (let x = 0; x < 4; x++) {
        let k = px(c * 4 + x, r * 8 + y);
        if (k !== bg[r * 8 + y] && !cols.includes(k)) k = near(k, bg[r * 8 + y]);
        b = (b << 2) | (k === bg[r * 8 + y] ? 0 : cols.indexOf(k) + 1);
      }
      bitmap[(r * 40 + c) * 8 + y] = b;
    }
  }
  return { bitmap, screen, colour, bg };
}

/** All of cphvox.bin: the map, the tables, the picture (the sky; below it the band colours, black). */
export function voxel() {
  const s = setup();
  const sky = skyPic();
  const pic = { bitmap: new Uint8Array(ROWS * 320), screen: new Uint8Array(ROWS * 40), colour: new Uint8Array(ROWS * 40), bg: new Uint8Array(H) };
  pic.bitmap.set(sky.bitmap);
  pic.screen.set(sky.screen);
  pic.colour.set(sky.colour);
  pic.bg.set(sky.bg);
  for (let cell = SKY_CELLS * 40; cell < ROWS * 40; cell++) {
    for (let y = 0; y < 8; y++) pic.bitmap[cell * 8 + y] = 0;
    const [c1, c2, c3] = bandColours(Math.floor(cell / 40), cell % 40);
    pic.screen[cell] = (c1 << 4) | c2;
    pic.colour[cell] = c3;
  }
  for (let y = TOP; y < H; y++) pic.bg[y] = s.bg[y - TOP];
  const lohi = (a) => [...a.map((v) => v & 255), ...a.map((v) => (v >> 8) & 255)];
  const fog = [];
  // (a textured one: $80 | its strip; the 6502 draws it from the strip)
  for (let k = 0; k < 2 * DEPTHS * 8; k++) fog.push(s.texi[k] >= 0 ? 0x80 | s.texi[k] : s.fogc[k * 2] | (s.fogc[k * 2 + 1] << 2));
  const head = [...s.map, ...s.proj, ...fog, ...lohi(s.dz), ...lohi(s.dx), ...lohi(s.left), ...s.tex];
  if (head.length !== OFS.pic) throw new Error('vox layout: ' + head.length + ' != ' + OFS.pic);
  return { bytes: Uint8Array.from([...head, ...picFile(pic)]), s, pic };
}

// run: write cphvox.bin next to demo.asm
if (process.argv[1] && fileURLToPath(import.meta.url) === path.resolve(process.argv[1])) {
  const { bytes } = voxel();
  fs.writeFileSync(new URL('../../docs/play/c64demo/cphvox.bin', import.meta.url), bytes);
  console.log('cphvox.bin', bytes.length, 'bytes; picture from', OFS.pic);
}

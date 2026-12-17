// pics - the C64 demo's pictures: painted or taken from breadbin's own
// assets, converted to multicolour bitmaps (160x184, the top 23 rows of the
// screen) and packed for the demo (demo.asm unpack). Run once; the .pic files
// are committed next to demo.asm.
//   node tools/c64demo/pics.mjs [preview dir]
//
// A .pic is four packed streams, in this order: the bitmap (7360 bytes),
// the screen (920: colours 01 and 10 of each cell), the colour RAM (920:
// colour 11) and the background of each line (184: $D021, changed by the
// raster interrupt line by line, so the picture has more than one colour 00).
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const HERE = path.dirname(new URL(import.meta.url).pathname);
const ROOT = path.join(HERE, '../..');
export const W = 160, H = 184, COLS = 40, ROWS = 23;

/** The C64's colours (Pepto's palette, as the browser demo has them). */
export const PAL = [[0, 0, 0], [255, 255, 255], [136, 57, 50], [103, 182, 189], [139, 63, 150], [85, 160, 73], [64, 49, 141], [191, 206, 114],
  [139, 84, 41], [87, 66, 0], [184, 105, 98], [80, 80, 80], [120, 120, 120], [148, 224, 137], [120, 105, 196], [159, 159, 159]];
export const yuv = ([r, g, b]) => [0.299 * r + 0.587 * g + 0.114 * b, -0.147 * r - 0.289 * g + 0.436 * b, 0.615 * r - 0.515 * g - 0.1 * b];
const PYUV = PAL.map(yuv);
const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];
/** How far apart two colours look: brightness counts most (the eye's way). */
export const dist = (a, b) => 2 * (a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2;

/**
 * An RGB picture (W x H, [r,g,b] per pixel; each pixel two hires pixels wide)
 * as a multicolour bitmap. `bg`: a colour per line, or null to choose them
 * (each line's commonest nearest colour); `useBg(col,row)`: may that cell
 * show colour 00 (the line's background)? `only`: colours a cell may use.
 */
export function convert(rgb, { bg = null, useBg = () => true, only = null, dither = 0.8, ordered = 0 } = {}) {
  const px = rgb.map(yuv);
  const allowed = only ?? [...Array(16).keys()];
  const near = (p, set) => set.reduce((b, c) => (dist(p, PYUV[c]) < dist(p, PYUV[b]) ? c : b), set[0]);
  if (!bg) {
    bg = [];
    for (let y = 0; y < H; y++) {
      const n = new Array(16).fill(0);
      for (let x = 0; x < W; x++) n[near(px[y * W + x], allowed)]++;
      bg.push(n.indexOf(Math.max(...n)));
    }
  }
  // each cell's three colours: the triple that leaves the least error, each
  // pixel taking the nearest of them (and of its line's background)
  const triples = [];
  for (let a = 0; a < allowed.length; a++) for (let b = a + 1; b < allowed.length; b++) for (let c = b + 1; c < allowed.length; c++) triples.push([allowed[a], allowed[b], allowed[c]]);
  const cells = [];
  for (let r = 0; r < ROWS; r++) {
    for (let c = 0; c < COLS; c++) {
      const withBg = useBg(c, r);
      // each pixel's distance to every colour, once
      const d = [];
      for (let y = 0; y < 8; y++) for (let x = 0; x < 4; x++) {
        const p = px[(r * 8 + y) * W + c * 4 + x];
        d.push({ to: PYUV.map((q) => dist(p, q)), bg: withBg ? dist(p, PYUV[bg[r * 8 + y]]) : Infinity });
      }
      let best = null, bestErr = Infinity;
      for (const t of triples) {
        let e = 0;
        for (const q of d) e += Math.min(q.bg, q.to[t[0]], q.to[t[1]], q.to[t[2]]);
        if (e < bestErr) (bestErr = e), (best = t);
      }
      cells.push({ cols: best, withBg });
    }
  }
  // Floyd-Steinberg, serpentine, each pixel to the nearest colour its cell
  // and line allow; the error damped (dither) so flat areas stay calm
  const err = px.map((p) => [...p]);
  if (ordered) dither = 0;
  const code = new Uint8Array(W * H);
  for (let y = 0; y < H; y++) {
    const ltr = y % 2 === 0;
    for (let i = 0; i < W; i++) {
      const x = ltr ? i : W - 1 - i;
      const cell = cells[(y >> 3) * COLS + (x >> 2)];
      const opts = [[0, bg[y]], [1, cell.cols[0]], [2, cell.cols[1]], [3, cell.cols[2]]].filter(([k]) => k || cell.withBg);
      const p = ordered ? err[y * W + x].map((v, j) => (j ? v : v + ordered * (BAYER[(y & 3) * 4 + (x & 3)] / 16 - 0.47))) : err[y * W + x];
      let k = opts[0];
      for (const o of opts) if (dist(p, PYUV[o[1]]) < dist(p, PYUV[k[1]])) k = o;
      code[y * W + x] = k[0];
      const e = p.map((v, j) => (v - PYUV[k[1]][j]) * dither);
      const spread = (dx, dy, f) => {
        const xx = x + (ltr ? dx : -dx), yy = y + dy;
        if (xx >= 0 && xx < W && yy < H) err[yy * W + xx].forEach((v, j, a) => (a[j] = v + e[j] * f));
      };
      spread(1, 0, 7 / 16), spread(-1, 1, 3 / 16), spread(0, 1, 5 / 16), spread(1, 1, 1 / 16);
    }
  }
  const bitmap = new Uint8Array(COLS * ROWS * 8), screen = new Uint8Array(COLS * ROWS), colour = new Uint8Array(COLS * ROWS);
  for (let r = 0; r < ROWS; r++) for (let c = 0; c < COLS; c++) {
    const cell = cells[r * COLS + c];
    screen[r * COLS + c] = (cell.cols[0] << 4) | cell.cols[1];
    colour[r * COLS + c] = cell.cols[2];
    for (let y = 0; y < 8; y++) {
      let b = 0;
      for (let x = 0; x < 4; x++) b = (b << 2) | code[(r * 8 + y) * W + c * 4 + x];
      bitmap[(r * COLS + c) * 8 + y] = b;
    }
  }
  return { bitmap, screen, colour, bg: Uint8Array.from(bg) };
}

/** What the C64 shows for a converted picture: RGB, 320x184 (each pixel doubled). */
export function render({ bitmap, screen, colour, bg }) {
  const out = new Uint8Array(320 * H * 3);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const r = y >> 3, c = x >> 2;
    const k = (bitmap[(r * COLS + c) * 8 + (y & 7)] >> (6 - 2 * (x & 3))) & 3;
    const s = screen[r * COLS + c];
    const col = [bg[y], s >> 4, s & 15, colour[r * COLS + c] & 15][k];
    for (const xx of [2 * x, 2 * x + 1]) out.set(PAL[col], (y * 320 + xx) * 3);
  }
  return out;
}

/**
 * Pack `bytes` (demo.asm unpack): a byte `t` then
 *   t < $7f: t + 1 bytes as they are;
 *   t = $7f: the end;
 *   t >= $80: (t & $7f) + 3 bytes copied from `off` bytes back (off: the next two bytes, low first).
 * Greedy, the longest match in the last 8 KB.
 */
export function pack(bytes) {
  const out = [];
  let lit = [];
  const flush = () => {
    while (lit.length) {
      const n = Math.min(lit.length, 127);
      out.push(n - 1, ...lit.slice(0, n));
      lit = lit.slice(n);
    }
  };
  for (let i = 0; i < bytes.length;) {
    let bestLen = 0, bestOff = 0;
    for (let j = Math.max(0, i - 8192); j < i; j++) {
      let n = 0;
      while (n < 130 && i + n < bytes.length && bytes[j + n] === bytes[i + n]) n++;
      if (n > bestLen) (bestLen = n), (bestOff = i - j);
    }
    if (bestLen >= 3) {
      flush();
      out.push(0x80 | (bestLen - 3), bestOff & 255, bestOff >> 8);
      i += bestLen;
    } else lit.push(bytes[i++]);
  }
  flush();
  out.push(0x7f);
  return out;
}

/** The inverse of pack (for the tests). */
export function unpack(data, at = 0) {
  const out = [];
  for (;;) {
    const t = data[at++];
    if (t === 0x7f) return { bytes: Uint8Array.from(out), at };
    if (t < 0x7f) for (let k = 0; k <= t; k++) out.push(data[at++]);
    else {
      const off = data[at] | (data[at + 1] << 8);
      at += 2;
      for (let k = 0; k < (t & 0x7f) + 3; k++) out.push(out[out.length - off]);
    }
  }
}

/** A converted picture as a .pic (the four streams). */
export const picFile = (p) => Uint8Array.from([...pack(p.bitmap), ...pack(p.screen), ...pack(p.colour), ...pack(p.bg)]);

// ── Copenhagen: Nyhavn at sunset ─────────────────────────────────────────
// Painted here (breadbin's own, no photo): Nyhavn's gabled houses on the
// left with lit windows and a moored ship; across the harbour Christiansborg's
// tower, Vor Frelsers Kirke's spiral spire and the Marble Church's dome
// against a low sun; the harbour mirrors it all, rippled.

export const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * t);
const clamp = (v) => Math.max(0, Math.min(255, v));
export function rand(seed) {
  let s = seed >>> 0;
  return () => ((s = (Math.imul(s, 1664525) + 1013904223) >>> 0) / 4294967296);
}

/** The painting, 320x184 hires pixels; then each pair of them as one multicolour pixel. */
export function copenhagen() {
  const WW = 320;
  const img = Array.from({ length: WW * H }, () => [0, 0, 0]);
  const at = (x, y) => img[y * WW + x];
  const set = (x, y, c) => x >= 0 && x < WW && y >= 0 && y < H && (img[y * WW + x] = c);
  const HORIZON = 120, QUAY = 140;
  // the sky: night blue overhead to a glowing horizon
  const stops = [[0, [12, 14, 50]], [38, [44, 34, 100]], [70, [120, 60, 120]], [96, [210, 100, 80]], [HORIZON, [255, 186, 96]]];
  const sky = (y) => {
    for (let i = 1; i < stops.length; i++) if (y <= stops[i][0]) return mix(stops[i - 1][1], stops[i][1], (y - stops[i - 1][0]) / (stops[i][0] - stops[i - 1][0]));
    return stops.at(-1)[1];
  };
  const SUN = [206, 112, 12];
  for (let y = 0; y <= HORIZON; y++) for (let x = 0; x < WW; x++) {
    const d = Math.hypot((x - SUN[0]) / 2, y - SUN[1]);
    let c = sky(y);
    c = mix(c, [255, 220, 150], Math.max(0, 1 - d / 70) ** 2 * 0.8); // the glow
    if (d < SUN[2]) c = mix([255, 250, 210], [255, 200, 110], d / SUN[2]);
    img[y * WW + x] = c;
  }
  // stars in the night blue
  const r = rand(7);
  for (let i = 0; i < 40; i++) {
    const x = Math.floor(r() * WW), y = Math.floor(r() * 34);
    set(x, y, mix(at(x, y), [230, 230, 255], 0.5 + r() * 0.5));
  }
  // long clouds, lit from below by the sun
  for (const [cx, cy, w, h] of [[60, 28, 90, 3], [250, 22, 70, 2], [140, 50, 120, 4], [290, 60, 60, 3], [30, 70, 80, 3], [180, 84, 100, 2]]) {
    for (let y = cy - h; y <= cy + h; y++) for (let x = cx - w; x <= cx + w; x++) {
      const e = ((x - cx) / w) ** 2 + ((y - cy) / h) ** 2;
      if (e > 1 || x < 0 || x >= WW) continue;
      const lit = (y - cy + h) / (2 * h); // 0 top, 1 underside
      const glow = Math.max(0, 1 - Math.abs(x - SUN[0]) / 260);
      set(x, y, mix(at(x, y), mix([70, 44, 100], [255, 140 + 60 * glow, 100], lit * (0.5 + 0.5 * glow)), (1 - e) * 0.85));
    }
  }
  // across the harbour: the city's roofs, dark against the sky
  const SIL = [38, 26, 54];
  const fill = (x0, x1, y0, y1, c) => { for (let y = Math.max(0, y0); y < y1; y++) for (let x = Math.max(0, x0); x < Math.min(WW, x1); x++) set(x, y, c); };
  let x = 120;
  const rr = rand(11);
  while (x < WW) {
    const w = 8 + Math.floor(rr() * 16), h = 5 + Math.floor(rr() * 10);
    fill(x, x + w, HORIZON - h, HORIZON + 1, SIL);
    if (rr() < 0.5) for (let k = 0; k < w / 2; k++) fill(x + k, x + w - k, HORIZON - h - k, HORIZON - h - k + 1, SIL); // a gable
    for (let k = 0; k < w; k += 3) if (rr() < 0.25) fill(x + k, x + k + 1, HORIZON - h + 3, HORIZON - h + 4, [255, 200, 110]); // a window lit
    x += w;
  }
  // Christiansborg's tower: a square body, a pyramid roof and the crowns' spire
  fill(150, 162, 84, HORIZON, SIL);
  for (let k = 0; k < 8; k++) fill(150 + k * 0.75, 162 - k * 0.75, 76 + k, 77 + k, SIL);
  fill(155, 157, 58, 76, SIL);
  fill(154, 158, 66, 68, SIL);
  // Vor Frelsers Kirke: a brick tower, its spire wound by a golden stair
  fill(254, 268, 88, HORIZON, [60, 30, 40]);
  for (let y = 40; y < 88; y++) {
    const half = 1 + (y - 40) * 5 / 48;
    fill(Math.round(261 - half), Math.round(261 + half), y, y + 1, SIL);
    const s = Math.sin(y * 0.9) * half; // the stair winds round
    if (Math.cos(y * 0.9) > 0) fill(Math.round(261 + s - 1), Math.round(261 + s + 1), y, y + 1, [240, 190, 80]);
  }
  fill(260, 262, 30, 40, [240, 190, 80]);
  // the Marble Church's dome, green copper catching the light on the right
  for (let y = 78; y <= 98; y++) for (let xx = 284; xx <= 316; xx++) {
    const e = ((xx - 300) / 16) ** 2 + ((y - 98) / 20) ** 2;
    if (e <= 1) set(xx, y, mix([30, 50, 50], [110, 160, 120], Math.max(0, (xx - 296) / 20) * 0.8));
  }
  fill(298, 302, 70, 78, SIL);
  fill(286, 314, 98, HORIZON, SIL);
  // Nyhavn's houses on the left: tall, narrow, every one its own colour
  const FACADES = [8, 2, 14, 7, 10, 3, 8, 15].map((c) => PAL[c]); // (the C64's own colours: they stay vivid)
  const rh = rand(5);
  x = -4;
  let n = 0;
  while (x < 138) {
    const w = 18 + Math.floor(rh() * 8), top = 64 + Math.floor(rh() * 26);
    const c = FACADES[n++ % FACADES.length];
    const roof = top - Math.floor(w / 2);
    for (let y = roof; y < QUAY; y++) for (let xx = x; xx < x + w && xx < 138; xx++) {
      if (y < top && Math.abs(xx - (x + w / 2)) > y - roof) continue; // the gable
      const shade = y < top ? 0.35 : 0.75 + 0.3 * ((xx - x) / w); // the sun on the right of each
      set(xx, y, y < top ? mix([60, 26, 30], c, 0.25) : c.map((v) => v * shade));
    }
    // windows: rows of four-panes, some lit warm
    for (let wy = top + 6; wy < QUAY - 12; wy += 12) for (let wx = x + 3; wx < x + w - 4 && wx < 134; wx += 7) {
      const lit = rh() < 0.4;
      fill(wx, wx + 4, wy, wy + 6, lit ? [255, 214, 130] : [36, 28, 44]);
    }
    fill(x + Math.floor(w / 2) - 2, x + Math.floor(w / 2) + 2, QUAY - 9, QUAY, [30, 20, 24]); // a door
    x += w;
  }
  fill(0, 138, QUAY, QUAY + 3, [74, 64, 76]); // the quay's edge
  // a wooden ship moored at the quay: masts, rigging, a dark hull
  for (const mx of [46, 96]) fill(mx, mx + 2, 52, QUAY + 2, [40, 26, 22]);
  for (let k = 0; k < 40; k++) {
    set(47 + k, 58 + k * 2, [60, 40, 34]);
    set(97 - k, 58 + k * 2, [60, 40, 34]);
  }
  for (let y = QUAY + 2; y < QUAY + 10; y++) fill(24 + (y - QUAY - 2) * 2, 128 - (y - QUAY - 2), y, y + 1, y === QUAY + 4 ? [200, 190, 160] : [44, 26, 24]);
  // the harbour: everything mirrored, darker and bluer, rippled
  const water = (y, axis) => y > axis;
  for (let y = HORIZON + 1; y < H; y++) for (let xx = 0; xx < WW; xx++) {
    const axis = xx < 138 ? QUAY + 9 : HORIZON;
    if (!water(y, axis)) continue;
    const ripple = Math.round(Math.sin(y * 0.8 + xx * 0.05) * (y - axis) * 0.08);
    const sy = Math.max(0, 2 * axis - y - (xx < 138 ? 8 : 0));
    const sx = Math.max(0, Math.min(WW - 1, xx + ripple));
    let c = mix(at(sx, Math.min(sy, H - 1)), [18, 30, 70], 0.35 + (y - axis) / 200);
    // the sun's path on the water: glints
    if (Math.abs(xx - SUN[0]) < 10 + (y - HORIZON) * 0.5 && Math.sin(y * 2.1 + xx * 0.3) > 0.55) c = mix(c, [255, 220, 140], 0.7);
    img[y * WW + xx] = c;
  }
  const out = [];
  for (let y = 0; y < H; y++) for (let xx = 0; xx < W; xx++) out.push(mix(at(2 * xx, y), at(2 * xx + 1, y), 0.5).map(clamp));
  return out;
}

// ── Zoner3d: the portrait (demo.rs's zoner3d.bin, put in breadbin at their request) ──
// 96x96, each pixel a C64 colour (high nibble) and the photo's brightness
// (low nibble); here in the middle of the screen, rows 2-20 and columns 10-29
// (80 x 152: the photo's shape on a PAL screen), smoothed as it is enlarged,
// in the warm colours of a face and the greys of the blinds behind.
export const PORTRAIT = { col: 10, cols: 20, row: 2, rows: 19 };
export function zoner() {
  const z = fs.readFileSync(path.join(ROOT, 'crates/breadbin/src/viz/zoner3d.bin'));
  // a pixel: its C64 colour, brightened or darkened half way to the photo's
  // own brightness (the low nibble), so the face keeps its shading
  const src = (u, v) => {
    const p = z[Math.min(95, v) * 96 + Math.min(95, u)];
    const c = PAL[p >> 4];
    const L = 255 * ((p & 15) / 15) ** 0.8;
    const k = (L + 10) / (0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2] + 10);
    return c.map((v) => Math.min(255, v * (1 + (k - 1) * 0.5)));
  };
  const bil = (fu, fv) => {
    const u = Math.floor(fu), v = Math.floor(fv), a = fu - u, b = fv - v;
    const p = [src(u, v), src(u + 1, v), src(u, v + 1), src(u + 1, v + 1)];
    return [0, 1, 2].map((j) => p[0][j] * (1 - a) * (1 - b) + p[1][j] * a * (1 - b) + p[2][j] * (1 - a) * b + p[3][j] * a * b);
  };
  const { col, cols, row, rows } = PORTRAIT;
  const [x0, y0, w, h] = [col * 4, row * 8, cols * 4, rows * 8];
  const rgb = [];
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const inside = x >= x0 && x < x0 + w && y >= y0 && y < y0 + h;
    rgb.push(inside ? bil((x - x0) * 95 / (w - 1), (y - y0) * 95 / (h - 1)) : [0, 0, 0]);
  }
  // the photo's cells never show colour 00: the copper bars run behind the rest
  return convert(rgb, { bg: new Array(H).fill(0), only: [0, 1, 2, 7, 8, 9, 10, 11, 12, 15], dither: 0, ordered: 36,
    useBg: (c, r) => !(c >= col && c < col + cols && r >= row && r < row + rows) });
}

export const ppm = (rgb, w, h) => Buffer.concat([Buffer.from(`P6 ${w} ${h} 255\n`), Buffer.from(rgb)]);

// run: write the .pic files (and, given a folder, previews of what the C64 shows)
if (process.argv[1] && fileURLToPath(import.meta.url) === path.resolve(process.argv[1])) {
  const preview = process.argv[2];
  for (const [name, pic] of [['cph', convert(copenhagen(), { dither: 0, ordered: 40 })], ['zoner', zoner()]]) {
    const bytes = picFile(pic);
    fs.writeFileSync(path.join(HERE, '../../docs/play/c64demo', name + '.pic'), bytes);
    if (preview) fs.writeFileSync(path.join(preview, name + '.ppm'), ppm(render(pic), 320, H));
    console.log(name + '.pic', bytes.length, 'bytes');
  }
}

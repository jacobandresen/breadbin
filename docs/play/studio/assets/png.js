// png - small PNG files read and written without a canvas, so the Studio, its
// tests and the tools in Node share them: the game card (card.js).
//
//   encode(rows, colors) -> bytes: rows of indexes into colors ([r, g, b], or [r, g, b, 0] for see-through)
//   await decode(bytes)  -> { width, height, rgba }: any PNG that isn't interlaced

import { crc32 } from '../zip.js';

const SIGN = [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a];
const u32 = (n) => [n >>> 24, (n >>> 16) & 255, (n >>> 8) & 255, n & 255];

export function encode(rows, colors) {
  const chunk = (type, data) => {
    const body = Uint8Array.from([...[...type].map((c) => c.charCodeAt(0)), ...data]);
    return [...u32(data.length), ...body, ...u32(crc32(body))];
  };
  const raw = rows.flatMap((r) => [0, ...r]); // (each line unfiltered)
  let [a, b] = [1, 0];
  for (const v of raw) b = (b + (a = (a + v) % 65521)) % 65521; // Adler-32
  // zlib's wrapping round one stored block: a card is 4 KB, not worth waiting for a compressor
  const n = raw.length;
  if (n > 65535) throw new Error('too large a picture');
  return Uint8Array.from([...SIGN, ...chunk('IHDR', [...u32(rows[0].length), ...u32(rows.length), 8, 3, 0, 0, 0]),
    ...chunk('PLTE', colors.flatMap((c) => c.slice(0, 3))), ...chunk('tRNS', colors.map((c) => c[3] ?? 255)),
    ...chunk('IDAT', [0x78, 0x01, 1, n & 255, n >> 8, ~n & 255, (~n >> 8) & 255, ...raw, ...u32(((b << 16) | a) >>> 0)]), ...chunk('IEND', [])]);
}

export async function decode(bytes) {
  if (!SIGN.every((v, i) => bytes[i] === v)) throw new Error('not a PNG');
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.length);
  const parts = { IDAT: [] };
  for (let at = 8; at + 12 <= bytes.length; at += 12 + view.getUint32(at)) {
    const type = String.fromCharCode(...bytes.subarray(at + 4, at + 8));
    const data = bytes.subarray(at + 8, at + 8 + view.getUint32(at));
    if (type === 'IDAT') parts.IDAT.push(data);
    else parts[type] = data;
  }
  const head = new DataView(parts.IHDR.buffer, parts.IHDR.byteOffset, 13);
  const [width, height, depth, kind] = [head.getUint32(0), head.getUint32(4), parts.IHDR[8], parts.IHDR[9]];
  if (parts.IHDR[12]) throw new Error('an interlaced PNG');
  const raw = new Uint8Array(await new Response(new Blob(parts.IDAT).stream().pipeThrough(new DecompressionStream('deflate'))).arrayBuffer());
  const channels = { 0: 1, 2: 3, 3: 1, 4: 2, 6: 4 }[kind];
  const step = Math.max(1, (channels * depth) >> 3); // bytes from a pixel to the next
  const stride = Math.ceil((width * channels * depth) / 8);
  const rgba = new Uint8ClampedArray(width * height * 4);
  let above = new Uint8Array(stride);
  for (let y = 0; y < height; y++) {
    const from = y * (stride + 1);
    const line = raw.slice(from + 1, from + 1 + stride);
    // what the line's filter took off, put back: the byte left of it, above it, both, or the nearer (Paeth)
    for (let i = 0; i < stride; i++) {
      const l = i < step ? 0 : line[i - step];
      const u = above[i];
      const c = i < step ? 0 : above[i - step];
      const p = l + u - c;
      const [pl, pu, pc] = [Math.abs(p - l), Math.abs(p - u), Math.abs(p - c)];
      line[i] += [0, l, u, (l + u) >> 1, pl <= pu && pl <= pc ? l : pu <= pc ? u : c][raw[from]];
    }
    above = line;
    /** Sample `n` of the line, as it is stored (16 bits: the upper 8). */
    const sample = (n) => (depth >= 8 ? line[(n * depth) >> 3] : (line[(n * depth) >> 3] >> (8 - depth - ((n * depth) & 7))) & ((1 << depth) - 1));
    for (let x = 0; x < width; x++) {
      const s = Array.from({ length: channels }, (_, i) => sample(x * channels + i));
      const grey = depth < 8 ? (s[0] * 255) / ((1 << depth) - 1) : s[0];
      rgba.set({
        0: () => [grey, grey, grey, 255],
        2: () => [...s, 255],
        3: () => [...parts.PLTE.subarray(s[0] * 3, s[0] * 3 + 3), parts.tRNS?.[s[0]] ?? 255],
        4: () => [grey, grey, grey, s[1]],
        6: () => s,
      }[kind](), (y * width + x) * 4);
    }
  }
  return { width, height, rgba };
}

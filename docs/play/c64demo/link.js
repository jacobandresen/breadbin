// link - one C64 program from blocks of memory: the demo's code and screens
// and the tune, each with the address it must end up at (stub.asm moves them
// there and starts the demo). The layout is checked by simulating the
// stub's own two steps before anything is built.

/** The blocks sorted, merged where they touch, checked for overlaps and the zero page. */
export function arrange(blocks) {
  const sorted = blocks.filter((b) => b.bytes.length).map((b) => ({ addr: b.addr, bytes: Uint8Array.from(b.bytes), name: b.name })).sort((a, b) => a.addr - b.addr);
  const out = [];
  for (const b of sorted) {
    if (b.addr < 0x200) throw new Error(`${b.name || 'a block'} at $${b.addr.toString(16)}: the loader runs in the zero page`);
    if (b.addr + b.bytes.length > 0x10000) throw new Error(`${b.name || 'a block'} runs past $FFFF`);
    const last = out.at(-1);
    if (last && b.addr < last.addr + last.bytes.length) throw new Error(`${b.name} overlaps ${last.name} at $${b.addr.toString(16)}`);
    if (last && b.addr === last.addr + last.bytes.length) {
      const joined = new Uint8Array(last.bytes.length + b.bytes.length);
      joined.set(last.bytes);
      joined.set(b.bytes, last.bytes.length);
      out[out.length - 1] = { addr: last.addr, bytes: joined, name: `${last.name}+${b.name}` };
    } else out.push(b);
  }
  return out;
}

/** blocks.asm for the stub: destination and length of each block. */
export const table = (blocks) => blocks.map((b) => `        !word $${b.addr.toString(16)}, ${b.bytes.length}`).join('\n') + '\n';

/** The payload: the blocks back to back, after zeros that make it whole pages (so it ends at $FFFF once moved up). */
export function payload(blocks) {
  const len = blocks.reduce((n, b) => n + b.bytes.length, 0);
  const p = new Uint8Array(Math.ceil(len / 256) * 256);
  let at = p.length - len;
  for (const b of blocks) p.set(b.bytes, at), (at += b.bytes.length);
  return p;
}

/**
 * Run the stub's two steps on a 64 KB array: the PRG loaded at $0801 (the
 * payload at `base`), moved to the top, the blocks copied down. Returns the
 * memory, for checking that every block ended up whole where it belongs.
 */
export function simulate(prg, base, blocks) {
  const m = new Uint8Array(0x10000);
  m.set(prg.subarray(2), 0x801);
  const len = blocks.reduce((n, b) => n + b.bytes.length, 0);
  const pages = Math.ceil(len / 256);
  for (let p = pages - 1; p >= 0; p--) m.copyWithin(0xff00 - (pages - 1 - p) * 256, base + p * 256, base + p * 256 + 256);
  let src = 0x10000 - len;
  for (const b of blocks) for (let i = 0; i < b.bytes.length; i++) m[b.addr + i] = m[src++];
  return m;
}

// blip-playtests.mjs - bridges Blip's Rust PLAYTHROUGHS (crates/*/src/bot.rs)
// to Breadbin's C64 emulator (breadbin.wasm) via VIC-II hardware registers,
// C64 Screen RAM ($C000-$C3E7), and cc65 linker maps (game.map).
//
// Zero changes to /opt/Projects/blip (read-only) and zero overhead in C64 .prgs.

import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const _here = path.dirname(fileURLToPath(import.meta.url));
const _siblingBlip = path.resolve(_here, '../../../../../blip');
export const DEFAULT_BLIP_ROOT = process.env.BLIP_ROOT || (fs.existsSync(_siblingBlip) ? _siblingBlip : '/opt/Projects/blip');

/** Parse Blip's `pub const PLAYTHROUGHS: &[Playthrough]` from crates/<game>/src/bot.rs. */
export function loadBlipPlaythroughs(game, blipRoot = DEFAULT_BLIP_ROOT) {
  const botPath = path.join(blipRoot, 'crates', game, 'src', 'bot.rs');
  if (!fs.existsSync(botPath)) return [];
  const src = fs.readFileSync(botPath, 'utf8');
  const start = src.indexOf('pub const PLAYTHROUGHS');
  if (start < 0) return [];
  const end = src.indexOf('];', start);
  const block = end > start ? src.slice(start, end) : src.slice(start);
  const out = [];
  const entryRe = /Playthrough\s*\{([\s\S]*?)\}/g;
  for (const m of block.matchAll(entryRe)) {
    const body = m[1];
    const name = /name:\s*"([^"]+)"/.exec(body)?.[1];
    if (!name) continue;
    const seconds = Number(/seconds:\s*([\d.]+)/.exec(body)?.[1] || 60);
    const goals = [];
    for (const g of body.matchAll(/(AtLeast|AtMost|Ends)\(\s*"([^"]+)"(?:,\s*([^)]+))?\)/g)) {
      const val = g[3] ? Number(g[3].trim()) : null;
      goals.push({ kind: g[1], metric: g[2], value: Number.isFinite(val) ? val : g[3]?.trim() || null });
    }
    out.push({ name, seconds, goals });
  }
  return out;
}

/** Parse cc65 ld65 `game.map` export addresses into `{ _sym: addr }`. */
export function loadSymbols(mapPath) {
  const syms = {};
  if (!fs.existsSync(mapPath)) return syms;
  const text = fs.readFileSync(mapPath, 'utf8');
  const idx = text.indexOf('Exports list by name:');
  if (idx < 0) return syms;
  const end = text.indexOf('Exports list by value:', idx);
  const block = end > idx ? text.slice(idx, end) : text.slice(idx);
  for (const m of block.matchAll(/\b(_[A-Za-z0-9_]+)\s+([0-9A-Fa-f]{6})\s+[A-Z]+/g)) {
    syms[m[1]] = parseInt(m[2], 16);
  }
  return syms;
}

/** White-box C64 RAM & VIC-II inspector over a running breadbin.wasm Machine handle. */
export class C64Probe {
  constructor(w, m, syms = {}) {
    this.w = w;
    this.m = m;
    this.syms = syms;
  }

  peek(addr) {
    return this.w.bb_machine_peek(this.m, addr & 0xffff) & 0xff;
  }

  peek16(addr) {
    return this.peek(addr) | (this.peek(addr + 1) << 8);
  }

  sym(name) {
    return name in this.syms ? this.peek(this.syms[name]) : null;
  }

  sym16(name) {
    return name in this.syms ? this.peek16(this.syms[name]) : null;
  }

  /** Hardware sprite `n` (0..7) in C64 screen coordinates (0..319, 0..199) + enabled flag. */
  sprite(n) {
    const vic = (r) => this.w.bb_machine_vic(this.m, r) & 0xff;
    const en = (vic(0x15) >> n) & 1;
    const msb = (vic(0x10) >> n) & 1;
    const x = (vic(n * 2) | (msb << 8)) - 24;
    const y = vic(n * 2 + 1) - 50;
    return { en: !!en, x, y };
  }

  /** Tile screen code at cell (cx, cy) in bb.h's $C000 screen RAM. */
  tile(cx, cy) {
    return this.peek(0xc000 + cy * 40 + cx);
  }

  /** Count tiles matching `pred(tileCode, cx, cy)` across rows r0..r1. */
  countTiles(r0, r1, pred) {
    let n = 0;
    for (let cy = r0; cy <= r1; cy++) {
      for (let cx = 0; cx < 40; cx++) {
        if (pred(this.tile(cx, cy), cx, cy)) n++;
      }
    }
    return n;
  }

  /** Read an integer printed in HUD screen RAM (digits 48..57) at (cx, cy, len). */
  hudNumber(cx, cy, len) {
    let v = 0;
    for (let i = 0; i < len; i++) {
      const c = this.tile(cx + i, cy);
      if (c >= 48 && c <= 57) v = v * 10 + (c - 48);
    }
    return v;
  }
}

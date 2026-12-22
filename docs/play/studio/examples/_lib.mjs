// _lib.mjs - shared helpers for Studio example asset generators
// (sprites, tiles, rooms, big title text, and SID tracker patterns).

import { newTileset } from '../assets/tiles.js';
import { blankRoom, setCell, COLS, ROWS } from '../assets/map.js';
import { EMPTY } from '../assets/music.js';
import { glyph } from '../assets/font.js';

export { newTileset, blankRoom, setCell, COLS, ROWS, EMPTY, glyph };

/** Check an image's rows: 21 rows of 12 (multicolour) or 24 (hires) pixels. */
export function rows(name, list, w) {
  const out = [...list];
  while (out.length < 21) out.unshift('.'.repeat(w));
  out.forEach((r, i) => {
    if (r.length !== w) throw new Error(`${name}: row ${i} is ${r.length} pixels, not ${w}: "${r}"`);
  });
  if (out.length !== 21) throw new Error(`${name}: ${out.length} rows`);
  return out;
}

export const mc = (name, color, list, flip = false) => ({ name, multi: true, color, flip, rows: rows(name, list, 12) });
export const hires = (name, color, list, flip = false) => ({ name, multi: false, color, flip, rows: rows(name, list, 24) });

/**
 * C64 Trick: Hi-Res + Multicolour Sprite Layering (classic C64 arcade technique
 * used in Mayhem in Monsterland & Turrican; documented on C64-Wiki).
 * Generates a crisp 24x21 1px hi-res outline sprite from a 12x21 multicolour sprite
 * so a lower-numbered VIC-II sprite slot overlays 320x200 sharp edges on 4-colour fill.
 */
export function hiresOutline(mcList) {
  const src = rows('outline', mcList, 12);
  const solid = (x, y) => {
    if (y < 0 || y >= 21 || x < 0 || x >= 24) return false;
    return src[y][x >> 1] !== '.';
  };
  return [...Array(21)].map((_, y) => [...Array(24)].map((__, x) => {
    if (!solid(x, y)) return '.';
    return (!solid(x - 1, y) || !solid(x + 1, y) || !solid(x, y - 1) || !solid(x, y + 1)) ? '1' : '.';
  }).join(''));
}

/** A 24x21 picture from fn(x, y) -> '.', '1', '2' or '3', at hires or (multi) 12x21. */
export function paint(fn, multi) {
  const w = multi ? 12 : 24;
  return [...Array(21)].map((_, y) => [...Array(w)].map((_, x) => fn(multi ? x * 2 + 1 : x + 0.5, y + 0.5)).join(''));
}

export const ring = (cx, cy, r0, r1) => (x, y) => {
  const d = Math.hypot(x - cx, y - cy);
  return d >= r0 && d <= r1;
};

/** Bevelled multicolour block & brick tiles. */
export const BLOCK = ['3333', '3112', '3112', '3112', '3112', '3112', '3112', '2222'];
export const BRICK = ['3332', '1112', '1112', '2222', '3233', '1211', '1211', '2222'];
export const MARK = (letter) => glyph(letter.charCodeAt(0) - 64).map((r) => r);

/** The coin and the heart of every game's top line. */
export const COIN = ['........', '..111...', '.11111..', '.111.1..', '.111.1..', '.11111..', '..111...', '........'];
export const HEART = ['........', '.11.11..', '1111111.', '1111111.', '.11111..', '..111...', '...1....', '........'];

/** Write ASCII text into a room using font screen codes (tiles 0..63). */
export function putText(map, room, x, y, s) {
  [...s].forEach((ch, i) => {
    const c = ch.charCodeAt(0);
    setCell(map, room, x + i, y, c >= 64 ? c - 64 : c);
  });
}

/** Add quarter-block logo tiles (base+1 .. base+15) in `color` to `tiles`. */
export function addLogoTiles(tiles, base, color) {
  for (let q = 1; q < 16; q++) {
    const r = [...Array(8)].map((_, y) => [...Array(8)].map((_, x) => (q & (1 << ((y >= 4 ? 2 : 0) + (x >= 4 ? 1 : 0))) ? '1' : '.')).join(''));
    tiles.tiles[base + q] = { name: q === 15 ? 'logo' : '', multi: false, color, flags: 0, rows: r };
  }
}

/**
 * A painted picture as tiles: fn(x, y) gives the colour (0..15) of each pixel of the rows `bands` cover, and the tiles
 * it takes go into `tiles` from `first` on (like ones once) and into `room`. Each band is { y, bg, mc1, mc2 }: from
 * row y on, these are the shared colours (the game sets them with bb_split_mc). A tile whose pixels are the background
 * and one colour of 0..7 is hires; others are multicolour, of the shared ones and one of 0..7. Returns the next free tile.
 */
export function scene(tiles, map, room, first, bands, fn) {
  const seen = new Map();
  let next = first;
  bands.forEach((band, b) => {
    const { bg, mc1, mc2 } = band;
    for (let cy = band.y; cy < (bands[b + 1]?.y ?? 25); cy++) {
      for (let cx = 0; cx < COLS; cx++) {
        const px = [...Array(8)].map((_, y) => [...Array(8)].map((__, x) => fn(cx * 8 + x, cy * 8 + y)));
        const inks = [...new Set(px.flat())].filter((c) => c !== bg);
        let tile;
        if (!inks.length) { setCell(map, room, cx, cy, 32); continue; }
        if (inks.length === 1 && inks[0] < 8) {
          tile = { multi: false, color: inks[0], rows: px.map((r) => r.map((c) => (c === bg ? '.' : '1')).join('')) };
        } else {
          const count = Array(16).fill(0);
          px.forEach((r) => r.forEach((c, x) => { if (!(x & 1)) count[c]++; }));
          const own = [0, 1, 2, 3, 4, 5, 6, 7].filter((c) => c !== bg && c !== mc1 && c !== mc2).sort((p, q) => count[q] - count[p])[0];
          const digit = (c) => (c === bg ? '.' : c === mc1 ? '2' : c === mc2 ? '3' : c === own ? '1' : count[own] ? '1' : '.');
          tile = { multi: true, color: own, rows: px.map((r) => [0, 2, 4, 6].map((x) => digit(r[x])).join('')) };
        }
        const key = `${tile.multi} ${tile.color} ${tile.rows.join()}`;
        if (!seen.has(key)) {
          if (next > 255) throw new Error(`${room.name}: the picture takes more tiles than there are`);
          seen.set(key, next);
          tiles.tiles[next++] = { name: '', flags: 0, ...tile };
        }
        setCell(map, room, cx, cy, seen.get(key));
      }
    }
  });
  return next;
}

/** Draw a centered 2x-scaled word using quarter-block tiles at `base`. */
export function putBigWord(map, room, word, y0, base) {
  const x0 = Math.floor((COLS - (word.length * 3 + word.length - 1)) / 2);
  [...word].forEach((ch, k) => {
    const g = glyph(ch.charCodeAt(0) - 64);
    for (let ty = 0; ty < 4; ty++) {
      for (let tx = 0; tx < 3; tx++) {
        let q = 0;
        for (let dy = 0; dy < 2; dy++) for (let dx = 0; dx < 2; dx++) if (g[ty * 2 + dy]?.[1 + tx * 2 + dx] === '1') q |= 1 << (dy * 2 + dx);
        if (q) setCell(map, room, x0 + k * 4 + tx, y0 + ty, base + q);
      }
    }
  });
}

const NAMES = ['C-', 'C#', 'D-', 'D#', 'E-', 'F-', 'F#', 'G-', 'G#', 'A-', 'A#', 'B-'];
/** Format a tracker note step: `n` is MIDI-12 (C-4 = 48), `ins` is 0..15. */
export const note = (n, ins, fx = '...') => `${NAMES[((n % 12) + 12) % 12]}${Math.floor(n / 12)} ${ins.toString(16).toUpperCase()} ${fx}`;
export const sfx = (name, speed, steps) => ({ name, speed, steps });

/** Build a 32-step 3rd-voice SID drum pattern (kick/snare/hat) for full 3-voice tracks. */
export function drumSteps(kickIns, hatIns, style = 'rock') {
  const K = note(36, kickIns);
  const S = note(60, hatIns);
  const H = note(72, hatIns);
  const out = [];
  for (let i = 0; i < 32; i++) {
    if (style === 'march') {
      out.push(i % 8 === 0 ? K : i % 8 === 4 ? S : (i % 4 === 2 ? H : EMPTY));
    } else if (style === 'drive') {
      out.push(i % 4 === 0 ? K : i % 4 === 2 ? H : (i % 8 === 5 ? S : EMPTY));
    } else {
      out.push(i % 8 === 0 || i === 10 || i === 26 ? K : i % 8 === 4 ? S : (i % 2 === 0 ? H : EMPTY));
    }
  }
  return out;
}

/** Build a 32-step melodic pattern from 16 note numbers (0/null = rest, -1 = release). */
export function melSteps(notes, ins) {
  return notes.flatMap((n) => [n > 0 ? note(n, ins) : (n < 0 ? '=== . ...' : EMPTY), EMPTY]);
}

/** Build a 32-step octave-pumping C64 SID bassline from 4 bar-root notes. */
export function bassSteps4(roots, ins) {
  const out = [];
  for (const r of roots) {
    for (let i = 0; i < 4; i++) out.push(note(r, ins), note(r + 12, ins));
  }
  return out;
}

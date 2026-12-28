// card - a project's game card (assets/card.png), drawn in the CARD editor or
// any paint program: 64x64 pixels, each in any of the C64's 16 colours. It is
// the project's face in Projects, and the game's icon: on Linux, on a web page.
//
// In the Studio a card is 64 rows of 64 characters, a pixel's colour 0-9 a-f
// or "." for see-through. A project without one gets a card made of its first
// sprite (autoCard).

import { nearest } from './image.js';
import { rgb } from './palette.js';
import { encode, decode } from './png.js';

export const CARD_PATH = 'assets/card.png';
export const SIZE = 64;
/** For drawRows and PaintCanvas (pixels.js): each pixel says its own colour. */
export const CARD_COLORS = { bg: null, all: true };

const digit = (c) => (c & 15).toString(16);

/** The pixels of `sprite` (from `set`, sprites.json) put on the card `rows`, its left top at `[x, y]`, each `k` pixels wide and high. */
export function putSprite(rows, set, sprite, [x, y], k = 1) {
  const grid = rows.map((r) => [...r]);
  const layer = (pixels, wide, colors) => pixels.forEach((row, j) => [...row].forEach((v, i) => {
    if (colors[v] == null) return;
    for (let b = 0; b < k; b++) for (let a = 0; a < wide * k; a++) {
      const [px, py] = [x + i * wide * k + a, y + j * k + b];
      if (px >= 0 && px < SIZE && py >= 0 && py < SIZE) grid[py][px] = digit(colors[v]);
    }
  }));
  layer(sprite.rows, sprite.multi ? 2 : 1, { 1: sprite.color, 2: set.mc1, 3: set.mc2 });
  if (sprite.outline) layer(sprite.outline, 1, { 1: 0 });
  return grid.map((r) => r.join(''));
}

/** A card for a project that has none: its first sprite, large, on a colour its name gives. */
export function autoCard(name, sprites) {
  const [back, frame] = [[6, 14], [2, 10], [5, 13], [4, 14], [9, 8], [11, 15]][[...String(name)].reduce((n, c) => n + c.charCodeAt(0), 0) % 6];
  const rows = Array.from({ length: SIZE }, (_, y) => {
    const edge = y < 4 || y >= SIZE - 4;
    return edge ? digit(frame).repeat(SIZE) : digit(frame).repeat(4) + digit(back).repeat(SIZE - 8) + digit(frame).repeat(4);
  });
  const hero = sprites?.sprites?.find((s) => s?.rows?.some((r) => /[^.]/.test(r)));
  if (!hero) return rows.map((r, y) => (y > 11 && y < 52 && y % 8 > 3 ? digit(frame).repeat(4) + digit(y % 16 > 7 ? 1 : frame).repeat(SIZE - 8) + digit(frame).repeat(4) : r));
  const [w, h] = [hero.rows[0].length * (hero.multi ? 2 : 1), hero.rows.length];
  const k = Math.max(1, Math.floor(Math.min(56 / w, 56 / h)));
  return putSprite(rows, sprites, hero, [Math.round((SIZE - w * k) / 2), Math.round((SIZE - h * k) / 2)], k);
}

/** Card `rows` as a PNG file's bytes: the C64's 16 colours its palette, see-through the 17th. */
export const cardPng = (rows) => encode(rows.map((r) => [...r].map((v) => (v === '.' ? 16 : parseInt(v, 16)))), [...Array.from({ length: 16 }, (_, c) => rgb(c)), [0, 0, 0, 0]]);

/** The card of a project's `files` (a picture of another size is stretched to it), or the one made for it. */
export async function cardOf(files, name = '') {
  if (files[CARD_PATH]) {
    try {
      const { width, height, rgba } = await decode(files[CARD_PATH]);
      const scaled = Uint8ClampedArray.from({ length: SIZE * SIZE * 4 }, (_, i) => {
        const sx = Math.floor(((i >> 2) % SIZE) * width / SIZE);
        const sy = Math.floor(((i >> 2) / SIZE | 0) * height / SIZE);
        return rgba[(sy * width + sx) * 4 + (i & 3)];
      });
      return cardRows(scaled);
    } catch (e) {
      console.warn(`${CARD_PATH}: ${e.message}`);
    }
  }
  try {
    return autoCard(name, JSON.parse(files['assets/sprites.json']));
  } catch {
    return autoCard(name);
  }
}

/** 64x64 pixels (RGBA) as card rows: each the nearest C64 colour, the clear ones see-through. */
export const cardRows = (rgba) => Array.from({ length: SIZE }, (_, y) => Array.from({ length: SIZE }, (_, x) => {
  const i = (y * SIZE + x) * 4;
  return rgba[i + 3] < 128 ? '.' : digit(nearest([rgba[i], rgba[i + 1], rgba[i + 2]]));
}).join(''));

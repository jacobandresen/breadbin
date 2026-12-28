// The game card (assets/card.js) and the PNG it is kept in (assets/png.js).

import test from 'node:test';
import assert from 'node:assert/strict';
import zlib from 'node:zlib';
import { decode } from '../../../../docs/play/studio/assets/png.js';
import { CARD_PATH, SIZE, autoCard, cardOf, cardPng, putSprite } from '../../../../docs/play/studio/assets/card.js';
import { EXAMPLES } from '../../../../docs/play/studio/examples.js';
import { resource } from '../../../../docs/play/studio/resource.js';

const whole = (rows) => rows.length === SIZE && rows.every((r) => /^[0-9a-f.]{64}$/.test(r));

test('a card comes back from its PNG as it was drawn, see-through and all', async () => {
  const rows = Array.from({ length: SIZE }, (_, y) => Array.from({ length: SIZE }, (_, x) => '0123456789abcdef.'[(x + y * 3) % 17]).join(''));
  assert.deepEqual(await cardOf({ [CARD_PATH]: cardPng(rows) }), rows);
});

test('PNGs of other programs: every filter, true colour, a palette of 4 bits', async () => {
  // 3x5 pixels in RGB, a line for each of the five filters
  const px = Array.from({ length: 5 }, (_, y) => Array.from({ length: 9 }, (_, i) => (y * 61 + i * 47) & 255));
  const lines = px.map((line, y) => [y, ...line.map((v, i) => {
    const l = i < 3 ? 0 : line[i - 3], u = y ? px[y - 1][i] : 0, c = y && i >= 3 ? px[y - 1][i - 3] : 0, p = l + u - c;
    const near = [l, u, c].reduce((a, b) => (Math.abs(p - b) < Math.abs(p - a) ? b : a));
    return (v - [0, l, u, (l + u) >> 1, near][y]) & 255;
  })]);
  const chunk = (type, data) => {
    const b = Buffer.alloc(12 + data.length);
    b.writeUInt32BE(data.length);
    b.write(type, 4, 'latin1');
    b.set(data, 8);
    return b; // (decode() doesn't look at the checksum)
  };
  const png = ([depth, kind], [w, h], raw, ...more) => Buffer.concat([
    Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]),
    chunk('IHDR', [0, 0, 0, w, 0, 0, 0, h, depth, kind, 0, 0, 0]),
    ...more, chunk('IDAT', zlib.deflateSync(Buffer.from(raw))), chunk('IEND', []),
  ]);
  const rgb = await decode(png([8, 2], [3, 5], lines.flat()));
  assert.deepEqual([...rgb.rgba].filter((_, i) => i % 4 !== 3), px.flat());
  const small = await decode(png([4, 3], [3, 1], [0, 0x12, 0x00], chunk('PLTE', [9, 9, 9, 10, 20, 30, 40, 50, 60])));
  assert.deepEqual([...small.rgba], [10, 20, 30, 255, 40, 50, 60, 255, 9, 9, 9, 255]);
  await assert.rejects(decode(new TextEncoder().encode('{ "not": "a picture" }')), /not a PNG/);
});

test('a project without a card gets one with its first sprite on it', async () => {
  const sprites = { mc1: 2, mc2: 3, sprites: [{ name: 'empty', multi: false, color: 1, rows: Array(21).fill('.'.repeat(24)) }, { name: 'hero', multi: true, color: 7, rows: Array(21).fill('123.'.repeat(3)) }] };
  const rows = await cardOf({ 'assets/sprites.json': JSON.stringify(sprites) }, 'Cave');
  assert.ok(whole(rows));
  assert.ok(['7', '2', '3'].every((c) => rows[30].includes(c)));
  assert.ok(whole(autoCard('An intro')), 'and without sprites');
  assert.ok(whole(await cardOf({ [CARD_PATH]: new Uint8Array(9) }, 'x')), 'and with a broken file');
});

test('a sprite stamped half off the card is cut at its edge', () => {
  const clear = Array(SIZE).fill('.'.repeat(SIZE));
  const rows = putSprite(clear, { mc1: 2, mc2: 3 }, { multi: false, color: 5, rows: ['11', '11'], outline: ['1.', '..'] }, [-1, 62], 2);
  assert.equal(rows[62], `055${'.'.repeat(61)}`);
  assert.ok(whole(rows));
});

test('every C example has its card, 64x64', async () => {
  for (const { id, lang } of EXAMPLES.filter((e) => e.lang === 'c')) {
    const { width, height } = await decode(await resource(`examples/${id}/${CARD_PATH}`));
    assert.deepEqual([id, lang, width, height], [id, 'c', SIZE, SIZE]);
  }
});

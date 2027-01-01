// The asset formats and their C64 encodings: sprites, tiles, the font, rooms.
import test from 'node:test';
import fs from 'node:fs';
import assert from 'node:assert/strict';
import { encodeSprite, decodeSprite, mirror, convert, images, pictures, packPictures, unpackPicture, parts, resize, withOutline, blankSprite } from '../../../../docs/play/studio/assets/sprites.js';
import { encodeTile, decodeTile, encodeCharset, tileColors, tileFlags, newTileset, blankTile, FONT } from '../../../../docs/play/studio/assets/tiles.js';
import { glyph, screenChar, fontTiles } from '../../../../docs/play/studio/assets/font.js';
import { newMusic } from '../../../../docs/play/studio/assets/music.js';
import { generateAssets } from '../../../../docs/play/studio/codegen.js';
import { pack, unpack, roomTiles, setCell, charFor, blankRoom, propValues } from '../../../../docs/play/studio/assets/map.js';

const rows = (first, w, fill = '.') => [first, ...Array(20).fill(fill.repeat(w))];

test('a hires sprite row is three bytes, leftmost pixel in bit 7', () => {
  const s = { multi: false, rows: rows('1.......' + '........' + '.......1', 24) };
  const b = encodeSprite(s);
  assert.equal(b.length, 64);
  assert.deepEqual([...b.subarray(0, 3)], [0x80, 0x00, 0x01]);
  assert.ok(b.subarray(3).every((v) => v === 0));
});

test('multicolour sprite pixels: 1 = its colour (%10), 2 = $D025 (%01), 3 = $D026 (%11)', () => {
  const s = { multi: true, rows: rows('1230' + '....' + '...3', 12) };
  assert.deepEqual([...encodeSprite(s).subarray(0, 3)], [0b10011100, 0, 0b00000011]);
});

test('sprites decode back to the same rows', () => {
  for (const multi of [false, true]) {
    const w = multi ? 12 : 24;
    const chars = multi ? '.123' : '.1';
    const s = { multi, rows: [...Array(21)].map((_, y) => [...Array(w)].map((_, x) => chars[(x * 7 + y * 3) % chars.length]).join('')) };
    assert.deepEqual(decodeSprite(encodeSprite(s), multi).rows, s.rows);
  }
});

test('mirror reverses rows; flip adds an image named _flip right after', () => {
  const s = { name: 'hero', multi: true, color: 5, flip: true, rows: rows('12..........', 12) };
  assert.equal(mirror(s).rows[0], '..........21');
  const list = images({ sprites: [s, { ...s, name: 'enemy', flip: false }] });
  assert.deepEqual(list.map((i) => i.constName), ['hero', 'hero_flip', 'enemy']);
  assert.equal(list[1].rows[0], '..........21');
});

test('converting between hires and multicolour keeps the shape', () => {
  const hires = { multi: false, rows: rows('11..11' + '.'.repeat(18), 24) };
  const multi = convert(hires, true);
  assert.equal(multi.rows[0], '1.1.........');
  assert.equal(convert(multi, false).rows[0], '11..11' + '.'.repeat(18));
  assert.equal(blankSprite('x').rows.length, 21);
});

test('tiles: hires bits, multicolour pairs 1 = colour RAM (%11), 2 = $D022 (%01), 3 = $D023 (%10)', () => {
  assert.equal(encodeTile({ multi: false, rows: ['1......1'] })[0], 0x81);
  assert.equal(encodeTile({ multi: true, rows: ['123.'] })[0], 0b11011000);
  assert.deepEqual(decodeTile(encodeTile({ multi: true, rows: ['123.', '3..1'] }), true).rows.slice(0, 2), ['123.', '3..1']);
});

test('tile colours: multicolour tiles get +8 and only colours 0-7', () => {
  const set = { tiles: [{ multi: false, color: 14, rows: [] }, { multi: true, color: 13, rows: [] }, null] };
  const c = tileColors(set);
  assert.deepEqual(c.slice(0, 3), [14, 13 & 7 | 8, 1]);
  assert.equal(c.length, 256);
  assert.equal(encodeCharset(set).length, 2048);
  assert.deepEqual(tileFlags({ tiles: [{ flags: 3 }, null] }).slice(0, 2), [3, 0]);
});

test('the font: 64 distinct glyphs in screen-code order, space empty', () => {
  assert.equal(screenChar(1), 'A');
  assert.equal(screenChar(48), '0');
  const all = [...Array(64)].map((_, n) => glyph(n).join('/'));
  assert.equal(new Set(all).size, 64);
  assert.ok(glyph(32).every((r) => r === '........'));
  assert.ok(glyph(1).some((r) => r.includes('1')));
  // glyphs keep column 0, columns 6-7 and row 7 clear: letters never touch
  for (let n = 0; n < 64; n++) {
    const g = glyph(n);
    assert.equal(g[7], '........', screenChar(n));
    assert.ok(g.every((r) => r[0] === '.' && r[6] === '.' && r[7] === '.'), screenChar(n));
  }
  const set = newTileset();
  assert.equal(set.tiles.length, 256);
  assert.equal(set.tiles.slice(0, FONT).filter(Boolean).length, 64);
  assert.equal(fontTiles()[1].name, 'font A');
});

test('rooms are packed and unpacked again', () => {
  const tiles = new Uint8Array(1000);
  for (let i = 0; i < 1000; i++) tiles[i] = i < 400 ? 32 : i % 7 === 0 ? 0xff : (i * 13) % 5;
  assert.deepEqual([...unpack(pack(tiles))], [...tiles]);
  const random = Uint8Array.from({ length: 1000 }, (_, i) => (i * i * 31 + (i >> 3)) % 256);
  assert.deepEqual([...unpack(pack(random))], [...random]);
  assert.deepEqual([...pack(Uint8Array.of(1, 1, 1, 1, 1))], [0xff, 5, 1]);
  assert.deepEqual([...pack(Uint8Array.of(2, 2, 2))], [2, 2, 2]);
  assert.deepEqual([...pack(Uint8Array.of(0xff))], [0xff, 1, 0xff], 'a lone $FF tile is escaped');
  assert.deepEqual([...pack(Uint8Array.of(1, 2, 3, 4, 5, 1, 2, 3, 4, 5))], [1, 2, 3, 4, 5, 0xff, 0, 5, 5], 'what was there comes again');
  const long = new Uint8Array(1000).fill(9);
  assert.deepEqual([...unpack(pack(long))], [...long], 'runs longer than 255 split');
});

test('map cells go through the legend, which grows as tiles are used', () => {
  const map = { legend: {}, rooms: [] };
  const room = blankRoom(map, 'start');
  assert.deepEqual(map.legend, { ' ': 32 });
  setCell(map, room, 3, 2, 65);
  assert.equal(charFor(map, 65), '#');
  assert.equal(room.rows[2][3], '#');
  const t = roomTiles(map, room);
  assert.equal(t[2 * 40 + 3], 65);
  assert.equal(t[0], 32);
  assert.equal(roomTiles(map, { rows: ['?'] })[0], 32, 'unknown characters are spaces');
});

test('the legend has a character for every one of the 256 tiles', async () => {
  const { LEGEND_CHARS } = await import('../../../../docs/play/studio/assets/map.js');
  assert.ok(new Set(LEGEND_CHARS).size >= 256);
  assert.equal(new Set(LEGEND_CHARS).size, LEGEND_CHARS.length, 'no character twice');
  const map = { legend: {}, rooms: [] };
  const room = blankRoom(map, 'all');
  for (let t = 0; t < 256; t++) setCell(map, room, t % 40, Math.floor(t / 40), t);
  const tiles = roomTiles(JSON.parse(JSON.stringify(map)), JSON.parse(JSON.stringify(room)));
  for (let t = 0; t < 256; t++) assert.equal(tiles[Math.floor(t / 40) * 40 + (t % 40)], t);
});

test('a figure of several images with an outline: the outline\'s images, then the drawing\'s, left to right and down; one name', () => {
  let s = withOutline(resize({ ...blankSprite('hero'), flip: true }, 2, 2), true);
  assert.deepEqual([s.rows.length, s.rows[0].length, s.outline.length, s.outline[0].length], [42, 24, 42, 48]);
  const put = (rows, x, y) => rows.map((r, i) => (i === y ? r.slice(0, x) + '1' + r.slice(x + 1) : r));
  s = { ...s, rows: put(s.rows, 12, 21), outline: put(s.outline, 24, 0) }; // the drawing's 4th image, the outline's 2nd
  const p = parts(s);
  assert.deepEqual(p.map((i) => encodeSprite(i)[0]), [0, 0x80, 0, 0, 0, 0, 0, 0x80]);
  assert.deepEqual(p.map((i) => i.multi), [false, false, false, false, true, true, true, true]);
  assert.deepEqual(images({ sprites: [s] }).map((i) => i.constName).filter(Boolean), ['hero', 'hero_flip']);
  assert.equal(mirror(s).outline[0][23], '1');
  assert.deepEqual(resize(s, 1, 1).rows.length, 21);
});

test('loaded pictures come out of their packing as they were, also one that goes on from the one before', () => {
  const rows = (of) => Array.from({ length: 21 }, (_, y) => Array.from({ length: 12 }, (_, x) => of(x, y)).join(''));
  const noise = { ...blankSprite('noise'), load: true, rows: rows((x, y) => '.123'[(x * 7 + y * y * 5) % 4]) };
  const more = { ...blankSprite('more', false), load: 'more', rows: rows((x) => (x === 5 ? '11' : '..')) };
  const column = { ...more, name: 'column', load: true };
  const pics = pictures({ sprites: [noise, more, column] });
  assert.deepEqual(pics.map((p) => p.constName), ['noise', null, 'column']);
  const packed = packPictures(pics), [first, last] = packed.drawings;
  const bytes = (p) => [...encodeSprite(p).subarray(0, 63)];
  assert.deepEqual(unpackPicture(packed, first, [true, false]), [bytes(noise), bytes(more)]);
  assert.deepEqual(unpackPicture(packed, last, [false]), [bytes(column)]);
  assert.ok(last.length < 6, 'a line like the one above takes a bit');
});

test('loaded sprites and tiles after the 256th are kept in the program, by name, out of the 64 images and the tile set', () => {
  const tiles = newTileset();
  tiles.tiles.push(...Array(16).fill(null));
  tiles.tiles[257] = { ...blankTile('face', true), color: 2 };
  const sheet = { mc1: 0, mc2: 1, sprites: [blankSprite('one'), { ...blankSprite('kick'), load: true }] };
  assert.equal(images(sheet).length, 1);
  assert.equal(pictures(sheet).length, 1);
  const g = generateAssets({ sprites: sheet, tiles, map: { legend: {}, rooms: [] }, music: newMusic() });
  const [c, hdr] = ['gen/assets.c', 'gen/assets.h'].map((f) => g[f]);
  assert.match(hdr, /PIC_KICK +0\b/);
  assert.match(hdr, /MORE_FACE +1\b/);
  assert.match(hdr, /\*const bb_pictures\[1\];/);
  assert.match(hdr, /bb_more_tiles\[16\]\[8\]/);
  assert.doesNotMatch(hdr, /TILE_FACE/);
  assert.match(c, /bb_more_color\[16\] = \{\s*1, ?10|bb_more_color\[16\] = \{\s*0x01, ?0x0A/i);
});

test('the rooms\' own values: a table by room; a song by its name; 0 where a room has none', () => {
  const props = [{ name: 'Wall colour', kind: 'color' }, { name: 'tune', kind: 'song' }, { name: 'says', kind: 'text' }];
  const map = { legend: { ' ': 32 }, props, rooms: [{ name: 'a', rows: [], props: { 'Wall colour': 4, tune: 'two', says: 'GO "ON"' } }, { name: 'b', rows: [] }] };
  const music = { ...newMusic(), songs: ['one', 'two'].map((name) => ({ ...newMusic().songs[0], name })) };
  assert.deepEqual(props.map((p) => propValues(map, p, music.songs)), [[4, 0], [1, 0], ['GO "ON"', '']]);
  const g = generateAssets({ sprites: { mc1: 0, mc2: 1, sprites: [] }, tiles: newTileset(), map, music });
  assert.match(g['gen/assets.h'], /extern const unsigned char room_wall_colour\[2\];\nextern const unsigned char room_tune\[2\];/);
  assert.match(g['gen/assets.c'], /room_tune\[2\] = \{1, 0\};/);
  assert.match(g['gen/assets.c'], /char \*const room_says\[2\] = \{"GO \\"ON\\"",\s*""\};/);
});

test('assets.c says which file every table is made from', () => {
  const read = (p) => JSON.parse(fs.readFileSync(new URL(`../../../../docs/play/studio/examples/brawler/assets/${p}.json`, import.meta.url), 'utf8'));
  const lines = generateAssets({ sprites: read('sprites'), tiles: read('tiles'), map: read('map'), music: read('music') })['gen/assets.c'].split('\n');
  const from = Object.fromEntries(lines.flatMap((l, i) => {
    const name = l.match(/^(?:static )?const .*?(\w+)(?:\[.*?\])* = /)?.[1];
    if (!name) return [];
    const said = lines.slice(0, i).findLast((x) => x.includes('/* assets/')); // (the nearest comment above)
    return [[name, said?.match(/assets\/(\w+)\.json/)?.[1]]];
  }));
  for (const [name, file] of Object.entries(from)) assert.equal(file, /^bb_(sprite|picture)/.test(name) ? 'sprites' : /^(bb_)?room/.test(name) ? 'map' : 'tiles', name);
  assert.ok(Object.keys(from).length > 12);
});

test('a number over 255 makes its value a table of ints, and only its own', () => {
  const props = [{ name: 'kills', kind: 'number' }, { name: 'burst', kind: 'number' }];
  const map = { legend: { ' ': 32 }, props, rooms: [{ name: 'a', rows: [], props: { kills: 350, burst: 255 } }] };
  const gen = generateAssets({ sprites: { shared: [0, 1], sprites: [] }, tiles: newTileset(), map, music: newMusic() });
  assert.match(gen['gen/assets.h'], /extern const unsigned int room_kills\[1\];/);
  assert.match(gen['gen/assets.c'], /unsigned int room_kills\[1\] = \{\s*350\s*\}/);
  assert.match(gen['gen/assets.h'], /extern const unsigned char room_burst\[1\];/);
});

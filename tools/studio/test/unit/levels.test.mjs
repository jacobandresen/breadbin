// The levels of a project as text (assets/levels.md): into the rooms of its map, and back.

import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { readLevels, withLevels, splitLevels, useVersion, levelsPath, levelVersions } from '../../../../docs/play/studio/assets/levels.js';
import { roomTiles, setCell, blankRoom } from '../../../../docs/play/studio/assets/map.js';

const FENCE = '```';
const level = (name, ...rows) => [`### ${name}`, '', 'What it is like.', '', FENCE, ...rows, FENCE, ''].join('\n');
const LEVELS = ['# Hop', '', '| Sign | Means |', '|------|-------|', '| `=`  | wall  |', '| `w`  | walker |', '', level('One', '=w', '', ' ='), level('Two: a wall', '==')].join('\n');
const tiles = { tiles: Object.assign(Array(80).fill(null), { 64: { name: 'wall' }, 65: { name: 'grass' } }) };
const map = { legend: { ' ': 32, g: 65 }, levels: { x: 1, y: 1 }, rooms: [{ name: 'title', rows: [] }, { name: 'one', level: 'One', rows: ['', 'g', 'g g'] }, { name: 'two', level: 'Two: a wall' }] };
const files = { 'assets/levels.md': LEVELS };
const at = (m, room, x, y) => roomTiles(m, m.rooms[room])[y * 40 + x];

test('a level is drawn in the room that names it: a sign is the tile named as it means, or else its letter', () => {
  const m = withLevels(map, files, tiles);
  assert.deepEqual([at(m, 1, 1, 1), at(m, 1, 2, 1), at(m, 1, 2, 3), at(m, 2, 2, 1)], [64, 23, 64, 64]);
  assert.deepEqual([at(m, 1, 0, 1), at(m, 1, 2, 2)], [65, 65], "the room's own tiles lie under it");
});

test('unpainted, both files stay as they were; painted, only the drawing changes, and other tiles stay in the room', () => {
  const m = withLevels(map, files, tiles);
  const [same, text] = splitLevels(m, files, tiles, map);
  assert.deepEqual([same.rooms.slice(1), text], [map.rooms.slice(1), files]);
  setCell(m, m.rooms[1], 4, 1, 64);
  setCell(m, m.rooms[1], 5, 1, 65);
  const [own, now] = splitLevels(m, files, tiles, map);
  assert.equal(now['assets/levels.md'], LEVELS.replace('=w\n', '=w =\n'));
  assert.deepEqual(own.rooms[1].rows, ['', 'g    g', 'g g']);
});

test('a new room gets a level at the end of the file, and a room that goes takes its level along', () => {
  const m = withLevels(map, files, tiles), three = { ...blankRoom(m, 'three'), level: 'Three' };
  setCell(m, three, 1, 1, 64);
  const [own, now] = splitLevels({ ...m, rooms: [m.rooms[0], m.rooms[1], three] }, files, tiles, map);
  assert.deepEqual([...readLevels(now['assets/levels.md']).drawings].map(([name, d]) => [name, d.rows]), [['One', ['=w', '', ' =']], ['Three', ['=']]]);
  assert.deepEqual(own.rooms.map((r) => r.name), ['title', 'one', 'three']);
});

test('a version of your own is played instead, with a room more for a level more; the first is as it was', () => {
  const mine = levelsPath('mine'), all = { ...files, [mine]: `${LEVELS.replace('### One', '### Uno')}${level('Three: more', '=')}` };
  assert.deepEqual(levelVersions(all), ['mine']);
  const played = useVersion(map, all, 'mine'), m = withLevels(played, all, tiles);
  assert.deepEqual(m.rooms.map((r) => r.name), ['title', 'two', 'uno', 'three'], 'what this version has');
  setCell(m, m.rooms[1], 1, 1, 32);
  const [own, now] = splitLevels(m, all, tiles, played);
  assert.deepEqual(Object.keys(now), [mine]);
  assert.deepEqual(own.rooms.map((r) => r.name), ['title', 'one', 'two', 'uno', 'three'], 'a room this version leaves out stays');
  assert.deepEqual(withLevels(useVersion(own, { ...all, ...now }, ''), all, tiles).rooms.map((r) => r.name), ['title', 'one', 'two']);
});

test("the games' rooms show all the levels of their file", () => {
  const examples = new URL('../../../../docs/play/studio/examples/', import.meta.url);
  const linked = fs.readdirSync(examples).filter((game) => fs.existsSync(new URL(`${game}/assets/levels.md`, examples)));
  assert.ok(linked.length > 5);
  for (const game of linked) {
    const { rooms } = JSON.parse(fs.readFileSync(new URL(`${game}/assets/map.json`, examples), 'utf8'));
    const named = readLevels(fs.readFileSync(new URL(`${game}/assets/levels.md`, examples), 'utf8')).drawings.keys();
    assert.deepEqual(rooms.flatMap((r) => r.level ?? []), [...named], game);
  }
});

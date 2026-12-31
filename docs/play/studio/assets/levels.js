// levels - a game's levels as text (assets/levels.md), the way blip-spec has them: Markdown, in which each level is a
// heading with a drawing under it, one character a cell, and a table says what each sign means:
//
//   | Sign | Means    |          ### Round 1: Cushion Nursery
//   |------|----------|
//   | `=`  | platform |          ```
//   | `w`  | walker   |          = w ====   =
//                                ```
//
// A room of the MAP that names one shows it, and paints into it:
//
//   "levels": { "x": 0, "y": 1 },  where on the screen every drawing begins
//   "rooms": [ { "name": "round 1", "level": "Round 1: Cushion Nursery" } ]
//
// A project can keep versions of its own beside the one it came with: assets/levels-<name>.md. "levels" says which one is
// played: { "x": 0, "y": 1, "version": "mine" }. A room whose level that version hasn't is left out while it is.
//
// A sign is the tile named as it means ("platform", or "map platform"), else the font's own character. What is painted
// with other tiles, and what lies under a sign, is the room's own rows'.

import { COLS, ROWS, charFor } from './map.js';

/** The file of a version of the levels; without a name, of the one the project came with. */
export const levelsPath = (version) => `assets/levels${version ? `-${version}` : ''}.md`;
/** The project's own versions of its levels, by name. */
export const levelVersions = (files) => Object.keys(files).flatMap((p) => /^assets\/levels-(.+)\.md$/.exec(p)?.[1] ?? []).sort();
const SPACE = 32;
const FENCE = '```';

/** { signs: [[sign, meaning]], drawings: Map(name -> { rows, from: the line it begins on }) } of a levels.md. */
export function readLevels(text = '') {
  const signs = [], drawings = new Map();
  let name = '', drawing = null;
  for (const [i, line] of text.split(/\r?\n/).entries()) {
    if (line.startsWith(FENCE)) {
      drawing = drawing ? null : { rows: [], from: i + 1 };
      if (drawing && name && !drawings.has(name)) drawings.set(name, drawing);
    } else if (drawing) drawing.rows.push(line);
    else if (line.startsWith('### ')) name = line.slice(4).trim();
    else {
      const [, sign, meaning] = /^\|\s*`(.)`\s*\|\s*(.*?)\s*\|\s*$/.exec(line) || [];
      if (sign) signs.push([sign, meaning]);
    }
  }
  return { signs, drawings };
}

/** `text` with the drawing of level `name` made of `rows`; a level it doesn't have is added at its end. */
export function drawLevel(text, name, rows) {
  const lines = text.split('\n'), was = readLevels(text).drawings.get(name);
  const drawn = rows.map((r) => r.trimEnd());
  while (drawn.length > (was?.rows.length ?? 1) && !drawn.at(-1)) drawn.pop();
  if (was) lines.splice(was.from, was.rows.length, ...drawn);
  else lines.splice(lines.at(-1) ? lines.length : lines.length - 1, 0, '', `### ${name}`, '', FENCE, ...drawn, FENCE);
  return lines.join('\n');
}

/** `text` without level `name`: from its heading to the next. */
function dropLevel(text, name) {
  const lines = text.split('\n'), from = lines.findIndex((l) => l.startsWith('### ') && l.slice(4).trim() === name);
  const next = lines.findIndex((l, i) => i > from && /^##/.test(l));
  lines.splice(from, (next < 0 ? lines.length : next) - from);
  return `${lines.join('\n').trimEnd()}\n`;
}

/** The font's tile of a character. */
const letter = (ch) => ch.toUpperCase().charCodeAt(0) & 63;

/** Which tile each sign is: Map(sign -> its number). */
export function signTiles(signs, tiles) {
  const names = (tiles?.tiles ?? []).map((t) => t?.name);
  return new Map(signs.map(([sign, meaning]) => {
    const own = [`map ${meaning}`, meaning].map((name) => names.indexOf(name)).find((i) => i >= 0);
    return [sign, own ?? letter(sign)];
  }));
}

const tilesOf = (rows, legend) => Array.from({ length: ROWS }, (_, y) => Array.from({ length: COLS }, (_, x) => legend[rows?.[y]?.[x] ?? ' '] ?? SPACE));
const rowOf = (map, tiles) => tiles.map((t) => charFor(map, t)).join('');

/** map.json with the drawings that its rooms name laid over their rows, as the editor and the build want it. */
export function withLevels(map, files, tiles) {
  if (!map?.rooms?.some((r) => r.level)) return map;
  const { signs, drawings } = readLevels(files[levelsPath(map.levels?.version)]);
  const tile = signTiles(signs, tiles), { x: left = 0, y: top = 0 } = map.levels ?? {};
  const out = { ...map, legend: { ' ': SPACE, ...map.legend } };
  out.rooms = map.rooms.filter((r) => !r.level || drawings.has(r.level)).map((room) => {
    if (!room.level) return room;
    const { rows } = drawings.get(room.level), under = tilesOf(room.rows, map.legend);
    return { ...room, rows: under.map((row, y) => rowOf(out, row.map((t, x) => {
      const sign = rows[y - top]?.[x - left] ?? ' ';
      return sign === ' ' ? t : tile.get(sign) ?? letter(sign);
    }))) };
  });
  return out;
}

/** The two again, from the map as the editor has it: [map.json, { the levels' file: its text }]. `was`: map.json before. */
export function splitLevels(map, files, tiles, was) {
  if (![...map.rooms, ...(was?.rooms ?? [])].some((r) => r.level)) return [map, {}];
  const path = levelsPath(map.levels?.version), { x: left = 0, y: top = 0 } = map.levels ?? {};
  let text = files[path] ?? '';
  const { signs, drawings } = readLevels(text);
  const signOf = new Map([...signTiles(signs, tiles)].map(([sign, t]) => [t, sign]).reverse());
  const out = { ...map, legend: { ' ': SPACE, ...(was ?? map).legend } };
  out.rooms = map.rooms.map(({ rows, ...room }) => {
    const now = tilesOf(rows, map.legend);
    if (!room.level) return { ...room, rows: now.map((row) => rowOf(out, row)) };
    const under = tilesOf(was?.rooms.find((r) => r.level === room.level)?.rows, was?.legend ?? {});
    const sign = (t, x, y) => (x >= left && y >= top && t !== SPACE && signOf.get(t)) || ' ';
    text = drawLevel(text, room.level, now.slice(top).map((row, y) => row.map((t, x) => sign(t, x, y + top)).slice(left).join('')));
    const own = now.map((row, y) => rowOf(out, row.map((t, x) => (sign(t, x, y) === ' ' ? t : under[y][x]))).trimEnd());
    while (own.length && !own.at(-1)) own.pop();
    return own.length ? { ...room, rows: own } : room;
  });
  // a room that is gone takes its level along; one that this version leaves out stays where it was
  for (const [i, room] of (was?.rooms ?? []).entries()) {
    if (!room.level || out.rooms.some((r) => r.level === room.level)) continue;
    if (drawings.has(room.level)) text = dropLevel(text, room.level);
    else out.rooms.splice(1 + out.rooms.findIndex((r) => r.name === was.rooms[i - 1]?.name), 0, room);
  }
  const used = new Set(out.rooms.flatMap((r) => (r.rows ?? []).join('').split('')));
  out.legend = Object.fromEntries(Object.entries(out.legend).filter(([ch]) => ch === ' ' || used.has(ch)));
  return [out, { [path]: text }];
}

/** `map` (map.json) with version `version` of its levels in play, and a room for each level that has none yet. */
export function useVersion(map, files, version) {
  const { version: _, ...at } = map.levels ?? {}, rooms = [...map.rooms];
  for (const level of readLevels(files[levelsPath(version)]).drawings.keys()) {
    if (rooms.some((r) => r.level === level)) continue;
    const last = rooms.findLastIndex((r) => r.level), { props } = rooms[last] ?? {};
    rooms.splice(last < 0 ? rooms.length : last + 1, 0, { name: level.split(':')[0].toLowerCase(), level, ...(props && { props: { ...props } }) });
  }
  return { ...map, levels: { ...at, ...(version && { version }) }, rooms };
}

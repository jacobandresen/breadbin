// map - the MAP editor's rooms (assets/map.json): screens of 40x25 tiles,
// written as text, one character per cell, through a legend:
//
//   { "legend": { " ": 32, "#": 64, "=": 65 },
//     "rooms": [ { "name": "round 1", "rows": ["########...", ...25 rows] } ] }
//
// The game gets each room packed (pack, below), and bb_room unpacks it.

// Each room can carry values of its own, for the game to look up: its wall's
// colour, its song, how many monsters...
//
//   "props": [ { "name": "wall", "kind": "color" }, { "name": "tune", "kind": "song" } ],
//   "rooms": [ { "name": "round 1", "props": { "wall": 4, "tune": "theme" }, "rows": ... } ]
//
// The game has them as tables by room number: room_wall[ROOM_ROUND_1].

export const COLS = 40;
export const ROWS = 25;

/** The legend's characters, in the order the editor hands them out. */
// The printable ASCII ones first (easy to read and type), then Latin-1 and
// Latin Extended-A letters, so all 256 tiles can have one.
export const LEGEND_CHARS = ' #=-+*%&@$o0123456789abcdefghijklmnpqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ!?<>[]{}()/\\|^~:;,._`\'"' +
  String.fromCharCode(...Array.from({ length: 0x17f - 0xa1 + 1 }, (_, i) => 0xa1 + i).filter((c) => c !== 0xad)); // (not the soft hyphen, which hides)

/** The tiles of room `room` as a 1000-entry array (unknown characters are tile 32, a space). */
export function roomTiles(map, room) {
  const out = new Uint8Array(COLS * ROWS).fill(32);
  for (let y = 0; y < ROWS; y++) {
    const row = room.rows[y] || '';
    for (let x = 0; x < COLS; x++) {
      const t = map.legend[row[x] ?? ' '];
      out[y * COLS + x] = t ?? 32;
    }
  }
  return out;
}

/** The legend character for tile `t`, adding one if the legend lacks it. */
export function charFor(map, t) {
  for (const [ch, v] of Object.entries(map.legend)) if (v === t) return ch;
  const ch = [...LEGEND_CHARS].find((c) => !(c in map.legend));
  if (!ch) throw new Error('the map uses more different tiles than its legend can name');
  map.legend[ch] = t;
  return ch;
}

/** Put tile `t` at x, y of `room` (mutates the room's rows and maybe the legend). */
export function setCell(map, room, x, y, t) {
  const ch = charFor(map, t);
  const row = (room.rows[y] || '').padEnd(COLS, ' ');
  room.rows[y] = row.slice(0, x) + ch + row.slice(x + 1);
}

export const blankRoom = (map, name = 'room') => ({ name, rows: Array(ROWS).fill(charFor(map, 32).repeat(COLS)) });

/** What a room's value can be: a colour, a number up to 65535, a song (kept by its name), a line of text. */
export const PROP_KINDS = { color: 'colour', number: 'number', song: 'song', text: 'text' };

/** The table a value is in, in the code. */
export const propTable = (name) => `room_${name.toLowerCase().replace(/[^a-z0-9]+/g, '_').replace(/^_|_$/g, '')}`;

/** The value of `prop` in each room, as the game gets them; 0 (or no text) where a room has none. */
export const propValues = (map, prop, songs) => map.rooms.map((r) => {
  const v = r.props?.[prop.name];
  if (prop.kind === 'text') return String(v ?? '');
  return prop.kind === 'song' ? Math.max(0, songs.findIndex((s) => s.name === v)) : (v ?? 0) & 65535;
});

/** Pack rooms, characters or sprites, as small as bb_unpack can read them: a byte is itself, but $FF is followed by a
 * count and the byte to repeat, or by 0, a distance and a count: that many bytes again from so far back. */
export function pack(bytes) {
  const size = bytes.length;
  const cost = new Uint32Array(size + 1); // from here to the end
  const step = []; // what to write here
  const same = new Uint8Array(256); // how far the bytes ahead repeat those `distance` back; 1: a run, from the next byte
  for (let i = size - 1; i >= 0; i--) {
    const lone = bytes[i] === 0xff;
    cost[i] = cost[i + 1] + (lone ? 3 : 1);
    step[i] = { n: 1, out: lone ? [0xff, 1, 0xff] : [bytes[i]] };
    const take = (n, out) => {
      if (cost[i + n] + out.length >= cost[i]) return;
      cost[i] = cost[i + n] + out.length;
      step[i] = { n, out };
    };
    take(Math.min(255, same[1] + 1), [0xff, Math.min(255, same[1] + 1), bytes[i]]);
    for (let back = 1; back < 256; back++) {
      same[back] = back <= i && bytes[i] === bytes[i - back] ? Math.min(255, same[back] + 1) : 0;
      if (same[back] > 3) take(same[back], [0xff, 0, back, same[back]]);
    }
  }
  const out = [];
  for (let i = 0; i < size; i += step[i].n) out.push(...step[i].out);
  return Uint8Array.from(out);
}

/** The inverse of pack() (what bb_unpack does on the C64), for the tests. */
export function unpack(bytes, size = COLS * ROWS) {
  const out = [];
  for (let i = 0; out.length < size; ) {
    if (bytes[i] !== 0xff) out.push(bytes[i++]);
    else if (bytes[i + 1]) {
      for (let k = 0; k < bytes[i + 1]; k++) out.push(bytes[i + 2]);
      i += 3;
    } else {
      for (let k = 0; k < bytes[i + 3]; k++) out.push(out[out.length - bytes[i + 2]]);
      i += 4;
    }
  }
  return Uint8Array.from(out);
}

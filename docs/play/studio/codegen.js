// codegen - the gen/ folder of a C project, written before every build from
// the asset editors' files and the runtime library:
//
//   gen/assets.h   SPR_, TILE_, FLAG_, ROOM_, SONG_ and SFX_ names for the code
//   gen/assets.c   the sprite images, the character set, tile colours and
//                  flags, and the rooms, run-length coded
//   gen/music.s    the instruments, patterns and songs for the player
//   gen/bb.h ...   the runtime (bb.h, bb.c, bbfast.s, bbirq.s, bbsound.s; the points
//                  that rise, bbpop.h, and the screens' common parts, bbgame.h, for a game that includes them; and the pixels,
//                  bbpixel.c and bbdraw.s, and square root and angle, bbmath.c, the tiles' flags, bbflags.s, and the parts of blip-ai, ai_*.c, for a project that calls them)
//
// gen/ is output, like a build folder: the editors are where assets change.
// It is written to the project folder too, so `make` with a native cc65
// builds the same program.

import { images, pictures, encodeSprite } from './assets/sprites.js';
import { encodeCharset, encodeTile, tileColor, tileColors, tileFlags, moreTiles, FONT, COUNT } from './assets/tiles.js';
import { roomTiles, rle, propTable, propValues } from './assets/map.js';
import { musicSource } from './assets/music.js';
import { resourceText } from './resource.js';

const RUNTIME = ['bb.h', 'bbshared.h', 'bbdigits.h', 'bbpop.h', 'bbgame.h', 'ai/ai.h', 'bb.c', 'bbfast.s', 'bbirq.s', 'bbsound.s'];
/** The pixel code: in gen/ for a project that draws pixels, else empty stand-ins (see generate). */
export const PIXELS = ['bbpixel.c', 'bbdraw.s'];
/** The flags of the tiles: this file, and their table in assets.c. */
const FLAGS = 'bbflags.s';
/** Single files that come only with a project that calls them: what calculates in 32 bits, the tiles' flags, and the parts of blip-ai
 * (runtime/ai/ is a release of it, unaltered; those that throw its dice need them). */
const PARTS = {
  'bbmath.c': /\bbb_(isqrt|num32)\b/,
  [FLAGS]: /\bbb_(flags_at|fget)\b/,
  'ai/ai_dice.c': /\bai_(dice|plan|learn|pick|tune_\w+)\b/,
  'ai/ai_way.c': /\b(ai_way|bb_atan2)\b/,
  'ai/ai_steer.c': /\bai_steer\b/,
  'ai/ai_map.c': /\bai_map_\w+/,
  'ai/ai_plan.c': /\bai_plan\b/,
  'ai/ai_learn.c': /\bai_(learn|pick)\b/,
  'ai/ai_draw.c': /\bai_draw\b/,
  'ai/ai_notice.c': /\bai_notice\b/,
  'ai/ai_tune.c': /\bai_tune_\w+/,
};
/** Where a runtime file goes in a project: gen/ has no folders. */
const inGen = (file) => `gen/${file.replace('ai/', '')}`;
const PIXEL_CALLS = /\bbb_(bitmap|textmode|plot|pget|ray|line|rect|fill|circle|disc|ink|btext|bnum|blit|grab|pen)\b/;

/** Does the project's code (not gen/) use the pixel functions? */
const calls = (files, names) => Object.entries(files).some(([p, t]) => /\.(c|h)$/.test(p) && !/^gen\//.test(p) && typeof t === 'string' && names.test(t));
export const drawsPixels = (files) => calls(files, PIXEL_CALLS);
/** Which of PARTS it calls. */
export const usedParts = (files) => Object.keys(PARTS).filter((part) => calls(files, PARTS[part]));
export { ASSET_PATHS as ASSET_FILES } from './project.js';
import { ASSET_PATHS as ASSET_FILES } from './project.js';

/** "player run" -> "PLAYER_RUN", unique within `taken`. */
export function constName(prefix, name, taken) {
  let base = `${prefix}_${String(name || 'unnamed').toUpperCase().replace(/[^A-Z0-9]+/g, '_').replace(/^_+|_+$/g, '') || 'UNNAMED'}`;
  let n = base;
  for (let i = 2; taken.has(n); i++) n = `${base}_${i}`;
  taken.add(n);
  return n;
}

const cbytes = (b, cols = 12) => {
  const out = [];
  for (let i = 0; i < b.length; i += cols) {
    out.push(`  ${[...b.subarray(i, i + cols)].map((v) => `0x${v.toString(16).padStart(2, '0')}`).join(', ')},`);
  }
  return out.join('\n');
};
const cnums = (arr, cols = 12) => {
  if (!arr.length) return '0';
  if (arr.length <= cols) return arr.join(', ');
  const out = [];
  for (let i = 0; i < arr.length; i += cols) out.push(`  ${arr.slice(i, i + cols).join(', ')},`);
  return `\n${out.join('\n')}\n`;
};
const alignDefines = (pairs) => {
  const width = pairs.reduce((m, [k]) => Math.max(m, k.length), 0);
  return pairs.map(([k, v]) => `#define ${k.padEnd(width)} ${v}`);
};
/** The names of `imgs` (assets/sprites.js: the first image of each sprite has one) and their numbers. */
const nameds = (imgs, prefix, taken) => imgs.flatMap((s, i) => (s.constName ? [[constName(prefix, s.constName, taken), i]] : []));
const comment = (s) => String(s ?? '').replace(/\*\//g, '* /').replace(/[^\x20-\x7e]/g, '?');

function emitSprites(sprites, taken, h, c) {
  const imgs = images(sprites);
  if (imgs.length > 64) throw new Error(`${imgs.length} sprite images: the runtime has room for 64 (at $D000)`);
  const sprDefs = [...nameds(imgs, 'SPR', taken), ['SPR_COUNT', imgs.length]];
  h.push('/* assets/sprites.json: sprite images, for bb_spr() */', ...alignDefines(sprDefs), '');

  const data = new Uint8Array(Math.max(1, imgs.length) * 64);
  imgs.forEach((s, i) => data.set(encodeSprite(s), i * 64));
  if (imgs.length) {
    c.push('/* assets/sprites.json: the sprites\' images, 64 bytes each before they are run-length coded:');
    imgs.forEach((s, i) => c.push(` *   [${i}] ${comment(s.constName || s.name) || '(the one before, more of it)'}`));
    c.push(' */');
  }
  c.push(`const unsigned char bb_sprite_count = ${imgs.length};`);
  c.push('const unsigned char bb_sprite_rle[] = {', cbytes(rle(data)), '};');
  c.push('/* assets/sprites.json: each image\'s own colour, and if it is multicolour */');
  c.push(`const unsigned char bb_sprite_color[${Math.max(1, imgs.length)}] = {${cnums(imgs.map((s) => s.color & 15))}};`);
  c.push(`const unsigned char bb_sprite_multi[${Math.max(1, imgs.length)}] = {${cnums(imgs.map((s) => (s.multi ? 1 : 0)))}};`);
  c.push('/* assets/sprites.json: the two colours all sprites share, mc1 and mc2 */');
  c.push(`const unsigned char bb_sprite_mc[2] = {${sprites.mc1 & 15}, ${sprites.mc2 & 15}};`, '');

  const pics = pictures(sprites);
  if (!pics.length) return;
  h.push('/* assets/sprites.json: pictures, for bb_spr_load(): bb_pictures[PIC_...] */', ...alignDefines(nameds(pics, 'PIC', taken)));
  h.push(`extern const unsigned char bb_pictures[${pics.length}][63];`, '');
  c.push('/* assets/sprites.json: the images loaded while the game runs ("load"), 63 bytes each */', `const unsigned char bb_pictures[${pics.length}][63] = {`);
  pics.forEach((s, i) => c.push(`/* [${i}] ${comment(s.name)} */ {`, cbytes(encodeSprite(s).subarray(0, 63)), '},'));
  c.push('};', '');
}

function emitTiles(tiles, taken, h, c, flags) {
  const tileDefs = [];
  tiles.tiles.forEach((t, i) => {
    if (i >= FONT && i < COUNT && t && t.name) tileDefs.push([constName('TILE', t.name, taken), i]);
  });
  h.push('/* assets/tiles.json: tiles (0..63 are the font, in screen-code order), for bb_set_tile() */', ...alignDefines(tileDefs), '');
  const flagDefs = (tiles.flags || []).slice(0, 8).map((f, i) => [constName('FLAG', f, taken), `0x${(1 << i).toString(16).padStart(2, '0')}`]);
  h.push('/* assets/tiles.json: tile flags, for bb_fget() and bb_flags_at() */', ...alignDefines(flagDefs), '');
  const col = tiles.colors || {};
  c.push('/* assets/tiles.json: the screen\'s colours, border, background, mc1 and mc2 */');
  c.push(`const unsigned char bb_screen_colors[4] = {${col.border & 15}, ${col.bg & 15}, ${col.mc1 & 15}, ${col.mc2 & 15}};`);
  c.push(`const unsigned char bb_multicolor_tiles = ${tiles.tiles.some((t) => t?.multi) ? 1 : 0};`);
  c.push('/* assets/tiles.json: the 256 tiles\' pixels, 8 bytes each before they are run-length coded */');
  c.push('const unsigned char bb_charset_rle[] = {', cbytes(rle(encodeCharset(tiles))), '};');
  c.push('/* assets/tiles.json: each tile\'s colour (+8: multicolour) */');
  c.push('const unsigned char bb_tile_color[256] = {', cbytes(Uint8Array.from(tileColors(tiles))), '};');
  if (flags) {
    c.push(`/* assets/tiles.json: each tile's flags${(tiles.flags || []).length ? `, from bit 0: ${comment(tiles.flags.join(', '))}` : ''} */`);
    c.push('const unsigned char bb_tile_flags[256] = {', cbytes(Uint8Array.from(tileFlags(tiles))), '};');
  }
  c.push('');
  const more = moreTiles(tiles);
  if (!more.length) return;
  const defs = more.flatMap((t, i) => (t?.name ? [[constName('MORE', t.name, taken), i]] : []));
  h.push('/* assets/tiles.json: more tiles than the 256, for bb_tile_load(): bb_more_tiles[MORE_...], bb_more_color[MORE_...] */', ...alignDefines(defs));
  h.push(`extern const unsigned char bb_more_tiles[${more.length}][8], bb_more_color[${more.length}];`, '');
  c.push('/* assets/tiles.json: the tiles from 256 on, and their colours */');
  c.push(`const unsigned char bb_more_tiles[${more.length}][8] = {`, ...more.map((t) => `{${cbytes(encodeTile(t))}},`), '};');
  c.push(`const unsigned char bb_more_color[${more.length}] = {`, cbytes(Uint8Array.from(more.map(tileColor))), '};', '');
}

function emitRooms(map, music, taken, h, c) {
  const rooms = map.rooms || [];
  h.push('/* assets/map.json: rooms, for bb_room() */', ...alignDefines([...rooms.map((r, i) => [constName('ROOM', r.name, taken), i]), ['ROOM_COUNT', rooms.length]]), '');
  rooms.forEach((r, i) => {
    c.push(`/* assets/map.json: room ${i}, "${comment(r.name)}", its 1000 tiles run-length coded */`,
      `static const unsigned char room${i}[] = {`, cbytes(rle(roomTiles(map, r))), '};');
  });
  c.push('/* assets/map.json: all the rooms */', `const unsigned char bb_room_count = ${rooms.length};`);
  c.push(`const unsigned char *const bb_rooms[${Math.max(1, rooms.length)}] = {${cnums(rooms.map((_, i) => `room${i}`), 8)}};`, '');
  if (!map.props?.length) return;
  h.push('/* assets/map.json: the rooms\' own values, by room */');
  for (const p of map.props) {
    const text = p.kind === 'text';
    const values = propValues(map, p, music.songs || []);
    const type = text ? 'char *const' : Math.max(...values) > 255 ? 'unsigned int' : 'unsigned char';
    const table = `const ${type} ${propTable(p.name)}[${Math.max(1, rooms.length)}]`;
    h.push(`extern ${table};`);
    c.push(`/* assets/map.json: the rooms' value "${comment(p.name)}", by room */`);
    c.push(`${table} = {${text ? values.map((v) => JSON.stringify(v.replace(/[^\x20-\x7e]/g, '?'))).join(',\n') : cnums(values)}};`);
  }
  h.push('');
  c.push('');
}

/** Does the project ask for the tiles' flags? */
export const usesFlags = (files) => usedParts(files).includes(FLAGS);

/** { 'gen/assets.h': text, 'gen/assets.c': text, 'gen/music.s': text } from parsed asset JSON. */
export function generateAssets({ sprites, tiles, map, music }, flags = true) {
  const taken = new Set();
  const warnings = [];
  tiles.tiles.forEach((t, i) => {
    if (t?.multi && t.color > 7) {
      warnings.push(`tile ${i}${t.name ? ` (${t.name})` : ''}: a multicolour tile's own colour can only be 0-7; ${t.color} shows as ${t.color & 7}`);
    }
  });
  const h = [
    '/* gen/assets.h - written by the Breadbin Studio from the assets/ folder.',
    ' * Change the assets in the Studio\'s editors: this file is made again on every build. */',
    '#ifndef ASSETS_H',
    '#define ASSETS_H',
    '',
  ];
  const c = [
    '/* gen/assets.c - written by the Breadbin Studio, again on every build: change the',
    ' * assets in its editors, not here. What is made from which file:',
    ' *',
    ' *   assets/sprites.json (SPRITES)  bb_sprite_..., bb_pictures',
    ' *   assets/tiles.json   (TILES)    bb_screen_colors, bb_multicolor_tiles, bb_charset_rle, bb_tile_..., bb_more_...',
    ' *   assets/map.json     (MAP)      the rooms, bb_room..., room_...',
    ' *',
    ' * assets/music.json (MUSIC) becomes gen/music.s. */',
    '',
  ];
  emitSprites(sprites, taken, h, c);
  emitTiles(tiles, taken, h, c, flags);
  emitRooms(map, music, taken, h, c);
  h.push('/* assets/music.json: songs, for bb_music() */', ...alignDefines((music.songs || []).map((s, i) => [constName('SONG', s.name, taken), i])), '');
  h.push('/* assets/music.json: patterns, for bb_sfx() */', ...alignDefines((music.patterns || []).map((p, i) => [constName('SFX', p.name, taken), i])), '');
  h.push('#endif /* ASSETS_H */', '');

  const out = { 'gen/assets.h': h.join('\n'), 'gen/assets.c': c.join('\n'), 'gen/music.s': musicSource(music) };
  Object.defineProperty(out, 'warnings', { value: warnings, enumerable: false });
  return out;
}

/**
 * The bytes the running game holds for the sprites and tiles, as a build
 * writes them (gen/assets.c): for the Studio's live editing, which writes a
 * change in the SPRITES or TILES editor straight into the running game.
 */
export function assetBytes({ sprites, tiles }) {
  const imgs = images(sprites);
  const spriteData = new Uint8Array(Math.max(1, imgs.length) * 64);
  imgs.forEach((s, i) => spriteData.set(encodeSprite(s), i * 64));
  const pics = pictures(sprites);
  const pictureData = new Uint8Array(pics.length * 63);
  pics.forEach((s, i) => pictureData.set(encodeSprite(s).subarray(0, 63), i * 63));
  const more = moreTiles(tiles);
  return {
    count: `${imgs.length} ${pics.length} ${more.length}`,
    moreData: more.flatMap((t) => [...encodeTile(t)]),
    moreColor: more.map(tileColor),
    pictureData,
    spriteData,
    spriteColor: imgs.map((s) => s.color & 15),
    spriteMulti: imgs.map((s) => (s.multi ? 1 : 0)),
    mc: [sprites.mc1 & 15, sprites.mc2 & 15],
    charset: encodeCharset(tiles),
    tileColor: tileColors(tiles),
  };
}

let runtime = null;
/** The runtime library's files, as gen/<name>. */
async function runtimeFiles(pixels, parts) {
  runtime ??= Promise.all([...RUNTIME, ...PIXELS, ...Object.keys(PARTS)].map(async (f) => [inGen(f), await resourceText(`runtime/${f}`)])).then(Object.fromEntries);
  const out = { ...await runtime };
  // what a project doesn't call is left out (the pixels are 4 KB of program), and
  // gen/ still holds the same files (a native make builds alike)
  if (!pixels) {
    out['gen/bbpixel.c'] = '/* gen/bbpixel.c - empty: this project calls none of the pixel functions\n * (bb_bitmap, bb_plot, bb_blit...), so the Studio leaves their code out. */\ntypedef int bb_no_pixels;\n';
    out['gen/bbdraw.s'] = '; gen/bbdraw.s - empty: this project calls none of the pixel functions, so the\n; Studio leaves their code out (see gen/bbpixel.c).\n';
  }
  for (const part of Object.keys(PARTS).filter((p) => !parts.includes(p))) {
    const why = `${inGen(part)} - empty: this project calls nothing in it.`;
    out[inGen(part)] = part.endsWith('.s') ? `; ${why}\n` : `/* ${why} */\ntypedef int no_${part.replace(/^ai\/|\.c$/g, '')};\n`;
  }
  return out;
}

/** Parse a project's asset files (path -> text); a missing or broken one is reported by name. */
function readAssets(files) {
  const out = {};
  for (const path of ASSET_FILES) {
    const key = path.replace(/^assets\/|\.json$/g, '');
    if (!(path in files)) throw new Error(`${path} is missing`);
    try {
      out[key] = JSON.parse(files[path]);
    } catch (e) {
      throw new Error(`${path}: ${e.message}`);
    }
  }
  return out;
}

/** Everything gen/ holds for the project `files`. */
export async function generate(files) {
  const assets = generateAssets(readAssets(files), usesFlags(files));
  const out = { ...(await runtimeFiles(drawsPixels(files), usedParts(files))), ...assets };
  Object.defineProperty(out, 'warnings', { value: assets.warnings, enumerable: false });
  return out;
}

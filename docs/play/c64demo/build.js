// build - a tune's C64 demo as one program: analyse the tune (analyse.js),
// plan the memory around it, assemble the demo (demo.asm, ACME) for that plan,
// and link the demo and the tune into a PRG (link.js, stub.asm) that vc64web
// runs, the music on its SID.

import { header, analyse } from './analyse.js';
import { arrange, table, payload, simulate } from './link.js';
import { shapes } from './sprites.js';

export const SOURCES = ['demo.asm', 'stub.asm', 'scenes.c', 'demo.h', 'cstart.s'];
/** The pictures (binary): packed multicolour bitmaps (tools/c64demo/pics.mjs). */
export const ASSETS = ['cph.pic', 'zoner.pic', 'cphvox.bin'];
/** The bitmap's pages: the picture's 23 rows (7360 bytes). */
const BITMAP_PAGES = 29;
const C_SOURCES = ['scenes.c', 'demo.h', 'cstart.s'];
const C_ZP = 26; // cc65's runtime zero page (sp, sreg, regsave, ptr1-4, tmp1-4, regbank)
/** cc65's runtime zero page, piece by piece (its own zeropage.s lays them out in one run). */
const C_ZP_PIECES = [['regbank', 6], ['regsave', 4], ['c_sp', 2], ['sreg', 2], ['ptr1', 2], ['ptr2', 2], ['ptr3', 2], ['ptr4', 2], ['tmp1', 1], ['tmp2', 1], ['tmp3', 1], ['tmp4', 1]];

/** The pieces scenes.c has never needed (no register variables, no long
 * arithmetic): left out when the probe links without them, 12 bytes less. */
const C_ZP_SPARE = ['regbank', 'regsave', 'tmp3', 'tmp4'];
const zpAt = (pieces) => Object.fromEntries(pieces.reduce((o, [k, n]) => (o.list.push([k, o.at]), (o.at += n), o), { list: [], at: 0x80 }).list);

/** czp.s: the runtime's zero-page symbols at the planner's bytes (so cc65's zeropage.o is never linked). */
const czpSource = (czp) => '; cc65\'s runtime zero page, scattered where the tune leaves room (build.js)\n' +
  Object.entries(czp).map(([k, v]) => `        .exportzp ${k}\n${k} = $${v.toString(16)}\n`).join('') +
  '        .exportzp sp\nsp = c_sp\n';
const FRAME = 19656; // cycles in a PAL frame
const ZP_NEED = 20; // the demo's zero-page variables: ZP (C reads frame, flash, beats there) ...
const ZP2_NEED = 12; // ... and ZP2, a second run (so a tune with no 32 free together still fits)

const hex = (n) => '$' + n.toString(16);

/** The ld65 layout of the C block: at `base`, no load address (the zero page: czp.s). */
const cConfig = (base) => `MEMORY {
  ZP:   file = "", start = $2, size = $0, type = rw;
  MAIN: file = %O, start = $${base.toString(16)}, size = $${(0x10000 - base).toString(16)}, type = rw;
}
SEGMENTS {
  ZEROPAGE: load = ZP, type = zp, optional = yes;
  STARTUP:  load = MAIN, type = ro;
  CODE:     load = MAIN, type = ro;
  ONCE:     load = MAIN, type = ro, optional = yes;
  RODATA:   load = MAIN, type = ro;
  DATA:     load = MAIN, type = rw;
  BSS:      load = MAIN, type = bss, define = yes;
  CSTACK:   load = MAIN, type = bss;
}
`;

/**
 * Build the C scenes (cc65 in `cc`, the Studio's Toolchain) at `base`:
 * resolves { bytes, end } (end: past the C stack, the last byte it needs).
 */
async function compileC(cc, sources, base, czp, defines) {
  const files = { ...Object.fromEntries(C_SOURCES.map((f) => [f, sources[f]])), 'czp.s': czpSource(czp) };
  const r = await cc.build(files, { config: cConfig(base), defines });
  if (!r.ok) throw Object.assign(new Error(`cc65: ${r.diagnostics.map((d) => `${d.file}:${d.line}: ${d.message}`).join('\n') || r.log}`), { diagnostics: r.diagnostics });
  const end = r.labels.cstack_end ?? r.labels['.cstack_end'];
  if (end === undefined) throw new Error('cc65: no cstack_end in the labels');
  return { bytes: r.prg, end };
}

/** Run ACME (`acme`: a fresh module per call, as callMain runs once) on `files`; resolves the output bytes and labels. */
async function assemble(acme, files, entry, defines) {
  const log = [];
  const a = await acme({ print: (s) => log.push(s), printErr: (s) => log.push(s) });
  for (const [name, text] of Object.entries(files)) a.FS.writeFile('/' + name, text);
  a.FS.chdir('/');
  const args = ['-f', 'plain', '-o', '/out.bin', '-l', '/labels.txt', ...Object.entries(defines).map(([k, v]) => `-D${k}=${v}`), entry];
  const rc = a.callMain(args);
  if (rc !== 0 || !a.FS.analyzePath('/out.bin').exists) throw new Error(`ACME (${entry}):\n${log.join('\n')}`);
  const labels = {};
  for (const m of new TextDecoder().decode(a.FS.readFile('/labels.txt')).matchAll(/^\s*(\w+)\s*=\s*\$([0-9a-f]+)/gim)) labels[m[1]] = parseInt(m[2], 16);
  return { bytes: a.FS.readFile('/out.bin'), labels };
}

/**
 * Where everything goes. `busy`: per page, the tune's. Returns the VIC bank
 * and its screen, charset and sprite pages, the code's first page and the
 * zero-page base, or throws when the tune leaves no room.
 */
export function plan(busy, zpBusy, codePages, notePages = 0, cPages = 0, cPieces = C_ZP_PIECES, picPages = 0) {
  // the pictures: `picPages` a number, or the sizes of the sets to try, the
  // biggest first (all three scenes, then without the flyover's world). The
  // first set the C scenes still fit beside wins; else the biggest that fits
  // at all; else none. (`picSet`: which.)
  const sets = [picPages].flat().filter(Boolean);
  const tries = [];
  for (const [picSet, n] of sets.entries()) {
    try {
      const [pics, world, vcode] = [n].flat(); // (a set: its pictures' pages; the flyover's world's and its code's, runs of their own)
      const p = planOnce(busy, zpBusy, codePages, notePages, cPages, cPieces, pics, world ?? 0, vcode ?? 0);
      if (p.pix) tries.push({ ...p, picSet });
    } catch {}
  }
  const best = tries.find((p) => p.c) ?? tries[0];  return best ?? { ...planOnce(busy, zpBusy, codePages, notePages, cPages, cPieces, 0), picSet: -1 };
}

function planOnce(busy, zpBusy, codePages, notePages, cPages, cPieces, picPages, worldPages = 0, vcodePages = 0) {
  const taken = Uint8Array.from(busy);
  for (const p of [0, 1, 2, 3, 0xff]) taken[p] = 1; // zero page, stack, KERNAL vectors, the IRQ vectors
  for (let p = 0xd0; p < 0xe0; p++) taken[p] = 1; // I/O
  const free = (from, n) => from + n <= 256 && taken.subarray(from, from + n).every((v) => !v);
  const claim = (from, n) => taken.fill(1, from, from + n);
  // a bank: the charset (2 KB) and the screen (1 KB), sprites (1 KB) after it,
  // and (for the pictures, when `withBitmap`) a bitmap in the bank's other
  // half; banks 0 and 2 see the character ROM at $1000-$1FFF, not RAM
  const findVic = (withBitmap) => {
    for (const bank of [3, 2, 1, 0]) {
      const base = bank * 64;
      const romFree = (p, n = 1) => (bank === 0 || bank === 2) ? !(p < base + 32 && p + n > base + 16) : true;
      for (let c = 0; c < 8; c++) {
        const charset = base + c * 8;
        if (!free(charset, 8) || !romFree(charset, 8)) continue;
        const bitmap = withBitmap ? [base + 32, base].find((b) => free(b, BITMAP_PAGES) && romFree(b, BITMAP_PAGES) && (charset >= b + BITMAP_PAGES || charset + 8 <= b)) : 0;
        if (bitmap === undefined) continue;
        const clear = (p, n) => free(p, n) && romFree(p, n) && !(withBitmap && p < bitmap + BITMAP_PAGES && p + n > bitmap);
        for (let s = 0; s < 16; s++) {
          const screen = base + s * 4;
          if (s >> 1 === c || !clear(screen, 4)) continue;
          const sprites = [...Array(16).keys()].map((k) => base + k * 4).find((p) => p !== screen && (p < charset || p >= charset + 8) && clear(p, 4));
          if (sprites === undefined) continue;
          return { bank, charset: charset * 256, screen: screen * 256, sprites: sprites * 256, bitmap: bitmap * 256 };
        }
      }
    }
    return null;
  };
  let vic = picPages ? findVic(true) : null;
  if (!vic) vic = findVic(false);
  if (!vic) throw new Error('the tune leaves no 16 KB bank with room for a screen');
  claim(vic.charset >> 8, 8);
  claim(vic.screen >> 8, 4);
  claim(vic.sprites >> 8, 4);
  if (vic.bitmap) claim(vic.bitmap >> 8, BITMAP_PAGES);
  // the runs, each where it fits: the code (one big run), the notes, the packed
  // pictures (only with a bitmap to show them on), the flyover's world, the C
  // scenes (scenes.c). In this order when all fit; else the first other order
  // that fits them all (two gaps around a tune: the big pieces packed, not
  // the first ones taking the room the last needed)
  const runs = { code: codePages, notes: notePages, pics: vic.bitmap ? picPages : 0, world: vic.bitmap && picPages ? worldPages : 0, vcode: vic.bitmap && picPages ? vcodePages : 0, cscenes: cPages };
  const place = (order) => {
    const t = Uint8Array.from(taken), at = {};
    for (const k of order) {
      const n = runs[k];
      at[k] = -1;
      for (let p = 4; p + n <= 256 && at[k] < 0 && n; p++) if (t.subarray(p, p + n).every((v) => !v)) at[k] = p;
      if (at[k] >= 0) t.fill(1, at[k], at[k] + n);
    }
    return at;
  };
  const all = (at) => Object.keys(runs).every((k) => !runs[k] || at[k] >= 0);
  const orders = (ks) => (ks.length < 2 ? [ks] : ks.flatMap((k, i) => orders([...ks.slice(0, i), ...ks.slice(i + 1)]).map((o) => [k, ...o])));
  const first = ['code', 'notes', 'pics', 'world', 'vcode', 'cscenes'];
  let at = place(first);
  if (!all(at)) at = orders(first).map(place).find(all) ?? at;
  const { code, notes, pics, world, vcode, cscenes } = at;
  if (code < 0) throw new Error(`the tune leaves no room for the demo's ${codePages} pages of code`);
  if (notePages && notes < 0) throw new Error(`the tune leaves no room for its ${notePages} pages of notes`);
  if ((runs.world && world < 0) || (runs.vcode && vcode < 0)) if (pics >= 0) throw new Error('no room for the flyover\'s world');
  for (const k of first) if (at[k] >= 0) claim(at[k], runs[k]);
  const zpTaken = Uint8Array.from(zpBusy);
  const zpRun = (n) => {
    for (let a = 2; a + n <= 0xfa; a++) {
      if (zpTaken.subarray(a, a + n).every((v) => !v)) {
        zpTaken.fill(1, a, a + n);
        return a;
      }
    }
    return -1;
  };
  const zp = zpRun(ZP_NEED);
  const zp2 = zpRun(ZP2_NEED);
  if (zp < 0 || zp2 < 0) throw new Error('the tune uses the whole zero page');
  // cc65's runtime zero page (scenes.c), each piece wherever it fits: a
  // pointer needs its two bytes together, not the whole 26
  let czp = null;
  if (cscenes >= 0) {
    czp = {};
    for (const [name, n] of cPieces) {
      const at = zpRun(n);
      if (at < 0) {
        czp = null;
        break;
      }
      czp[name] = at;
    }
  }
  // the C scenes only when they and their zero page fit (else the demo goes without them)
  const c = cscenes >= 0 && !!czp;
  const pix = pics >= 0;
  return { ...vic, bitmap: pix ? vic.bitmap : 0, code: code * 256, notes: Math.max(notes, 0) * 256, cscenes: c ? cscenes * 256 : 0, zp, zp2, czp: c ? czp : null, c, pix, pics: pix ? pics * 256 : 0, world: pix && world >= 0 ? world * 256 : 0, vcode: pix && vcode >= 0 ? vcode * 256 : 0 };
}

/** The tune's notes as events: a byte per event, the frames since the last (bits 3-7) and the voices that started a note (bits 0-2). */
export function noteEvents(notes, max = 8000) {
  const out = [];
  let gap = 0;
  for (const n of notes) {
    const voices = n & 7;
    if (voices) {
      while (gap > 31) out.push(31 << 3), (gap -= 31);
      out.push((gap << 3) | voices);
      gap = 0;
      if (out.length >= max) break;
    }
    gap++;
  }
  out.push(0);
  return out;
}

/** The notes per play call as notes per video frame (CIA-timed and multispeed tunes call play more or less often). */
export function perFrame(notes, period) {
  if (Math.abs(period - FRAME) < 64) return notes;
  const out = new Uint8Array(Math.ceil((notes.length * period) / FRAME) + 1);
  notes.forEach((n, i) => (out[Math.floor((i * period) / FRAME)] |= n & 7));
  return out;
}

/**
 * The tune's beat: { period, phase } in frames, from the notes per frame. The
 * onsets (voice 1 counted double, as the bass or drums often sit there) are
 * autocorrelated over 15-60 frames (200-50 beats a minute at 50 Hz); the
 * strongest lag is the period, preferring the one nearest 120 bpm among close
 * scores; the phase is where beats land on the most onsets.
 */
export function tempo(notes) {
  const n = Math.min(notes.length, 50 * 120);
  const s = new Float32Array(n);
  for (let i = 0; i < n; i++) s[i] = (notes[i] & 1) * 2 + ((notes[i] >> 1) & 1) + ((notes[i] >> 2) & 1);
  let best = { lag: 25, score: -1 };
  for (let lag = 15; lag <= 60; lag++) {
    let sum = 0;
    for (let i = lag; i < n; i++) sum += s[i] * s[i - lag];
    const score = sum / (n - lag) * (1 - Math.abs(lag - 25) / 200); // (a light pull toward 120 bpm)
    if (score > best.score) best = { lag, score };
  }
  const period = best.lag;
  let phase = 0;
  let most = -1;
  for (let p = 0; p < period; p++) {
    let sum = 0;
    for (let i = p; i < n; i += period) sum += s[i];
    if (sum > most) (most = sum), (phase = p);
  }
  return { period, phase, bpm: Math.round(3000 / period) };
}

const bytesSource = (label, bytes) => {
  let s = `${label}\n`;
  for (let i = 0; i < bytes.length; i += 16) s += '        !byte ' + [...bytes.slice(i, i + 16)].join(',') + '\n';
  return s;
};

/** PETSCII screen codes for the scroller (letters, digits, punctuation; accents dropped, the rest a space). */
export function screenCodes(text) {
  const out = [];
  const plain = text.normalize('NFD').replace(/[\u0300-\u036f]/g, '')
    .replace(/ß/g, 'ss').replace(/[æÆ]/g, 'ae').replace(/[øØ]/g, 'o').replace(/[đĐ]/g, 'd').replace(/[łŁ]/g, 'l');
  for (const ch of plain.toUpperCase()) {
    const c = ch.charCodeAt(0);
    if (c >= 65 && c <= 90) out.push(c - 64);
    else if (c >= 32 && c <= 63) out.push(c);
    else out.push(32);
  }
  return out;
}

/** A line of 40 screen codes with `s` in the middle. */
const centred = (s) => {
  const c = screenCodes(s.slice(0, 40));
  const left = Math.floor((40 - c.length) / 2);
  return [...Array(left).fill(32), ...c, ...Array(40 - left - c.length).fill(32)];
};

/**
 * The demo for `sid` (bytes), song `song` (0: the tune's own): `engine` the
 * breadbin wasm exports, `acme` the ACME module factory, `sources` the
 * c64demo files by name, `text` what the scroller says.
 */
/** The plasma's ramps (16 colours round, black to white and back), one a palette. */
const RAMPS = [
  [0, 6, 11, 4, 14, 3, 13, 1, 1, 7, 15, 10, 8, 2, 9, 0], // rainbow
  [0, 9, 2, 8, 10, 15, 7, 1, 1, 7, 15, 10, 8, 2, 9, 0], // fire
  [0, 6, 6, 14, 14, 3, 3, 1, 1, 3, 3, 14, 14, 6, 6, 0], // ocean
  [0, 11, 5, 5, 13, 13, 15, 1, 1, 15, 13, 13, 5, 5, 11, 0], // emerald
  [0, 6, 4, 4, 10, 10, 15, 1, 1, 15, 10, 10, 4, 4, 6, 0], // purple haze
];
/** The raster bars' gradients (16 lines each, 5 bars), in palette order. */
const BARS = [
  [6, 11, 4, 14, 3, 13, 1, 1, 1, 13, 3, 14, 4, 11, 6, 0], // blue
  [9, 2, 8, 10, 15, 7, 1, 1, 1, 7, 15, 10, 8, 2, 9, 0], // red-yellow
  [11, 5, 12, 13, 15, 13, 1, 1, 1, 13, 15, 13, 12, 5, 11, 0], // green
  [6, 4, 10, 14, 15, 3, 1, 1, 1, 3, 15, 14, 10, 4, 6, 0], // purple
  [9, 8, 12, 10, 15, 7, 1, 1, 1, 7, 15, 10, 12, 8, 9, 0], // orange
];
const BAR_FOR = [[0, 1, 2, 3, 4], [1, 4, 1, 4, 1], [0, 3, 0, 3, 0], [2, 0, 2, 0, 2], [3, 0, 3, 4, 3]];

/** The palette for a tune (a hash of `seed`: 0-4) as palette.asm: plasmacol (256) and bargrad (80). */
export function palette(seed) {
  let h = 2166136261;
  for (const ch of seed + '#palette') h = Math.imul(h ^ ch.charCodeAt(0), 16777619) >>> 0;
  const n = h % RAMPS.length;
  const plasmacol = Array.from({ length: 256 }, (_, i) => RAMPS[n][((i * 3) >> 4) & 15]);
  return { n, plasmacol, bargrad: BAR_FOR[n].flatMap((b) => BARS[b]) };
}

/**
 * The order of the demo's parts for a tune: the five other parts shuffled by
 * a hash of the title and composer (each tune its own), and the unicorn sled
 * (part 2) after every second one. Starting from `first` when it is given;
 * without the C scenes (parts 5-7: scenes.c) when they don't fit (`withC`).
 */
export function order(seed, first, withC = true, withPix = false, withVox = withPix) {
  let h = 2166136261;
  for (const ch of seed) h = Math.imul(h ^ ch.charCodeAt(0), 16777619) >>> 0;
  const rest = [0, 1, 3, 4, 8, 11, ...(withC ? [5, 6, 7, 9, 10, 12] : []), ...(withPix ? [13, 14] : []), ...(withPix && withVox ? [15] : [])];
  for (let i = rest.length - 1; i > 0; i--) {
    h = Math.imul(h ^ (h >>> 15), 2246822507) >>> 0;
    const j = h % (i + 1);
    [rest[i], rest[j]] = [rest[j], rest[i]];
  }
  // the flyover early: the second part, whatever the shuffle
  if (rest.includes(15)) rest.splice(1, 0, ...rest.splice(rest.indexOf(15), 1));
  const seq = [];
  rest.forEach((part, k) => seq.push(part, ...(k % 2 ? [2] : [])));
  if (first === undefined) return seq;
  const at = Math.max(seq.indexOf(first), 0);
  return [...seq.slice(at), ...seq.slice(0, at)];
}

export async function build({ sid, song = 0, engine, acme, cc, sources, text = '', title = '', author = '', first, pix = true }) {
  const h = header(sid);
  if (h.rsid) throw new Error('an RSID tune runs the whole machine itself: it has no room for a demo');
  if (!h.play) throw new Error('this tune has no play routine of its own: it installs its own interrupt');
  song ||= h.start;
  const a = analyse(engine, sid, song);
  if (a.error) throw new Error(a.error);
  const busy = new Uint8Array(256);
  for (let p = h.load >> 8; p <= (h.end - 1) >> 8; p++) busy[p] = 1;
  a.touched.forEach((v, p) => v && (busy[p] = 1));
  const maxCycles = Math.max(...a.cycles.slice(1)); // (the first call may set up)
  const data = {
    'bigtext.asm': bytesSource('bigtext', [...screenCodes(`${title || h.name} by ${author || h.author}   *   `), 0xff]),
    'text.asm': bytesSource('scrolltext', [...screenCodes(text + '       '), 0xff]) + bytesSource('title', centred(title || h.name)) + bytesSource('author', centred(author || h.author)),
  };
  const pal = palette(`${title || h.name}/${author || h.author}`);
  data['palette.asm'] = `; the tune's palette (build.js palette): ${['rainbow', 'fire', 'ocean', 'emerald', 'purple haze'][pal.n]}\n` + bytesSource('plasmacol', pal.plasmacol) + bytesSource('bargrad', pal.bargrad);
  const withOrder = (c, pix, vox = pix) => ({ ...sources, ...data, 'order.asm': bytesSource('order', [...order(`${title || h.name}/${author || h.author}`, first, c, pix, vox), 0xff]) });
  const files = withOrder(true, true);
  // the pictures, one block (Copenhagen, then Zoner3d), and the flyover's world, a block of its own
  // (two sets: with the world, or the two pictures alone when it doesn't fit)
  const picBytes = ASSETS.map((f) => Uint8Array.from(sources[f]));
  const twoPics = Uint8Array.from([...picBytes[0], ...picBytes[1]]);
  const picSets = [{ pics: twoPics, world: picBytes[2] }, { pics: twoPics, world: null }];
  const meme = palette(`${title || h.name}/${author || h.author}#meme`).n; // (0-4: which of five)
  const notes = Uint8Array.from(noteEvents(perFrame(a.notes, a.period)));
  const beat = tempo(perFrame(a.notes, a.period));
  const defines = (p) => ({
    CODE: hex(p.code), NOTES: hex(p.notes), CSCENES: hex(p.cscenes), HAVE_C: p.c ? 1 : 0, SCREEN: hex(p.screen), CHARSET: hex(p.charset), SPRITES: hex(p.sprites), VICBANK: p.bank, ZP: hex(p.zp), ZP2: hex(p.zp2),
    INIT: hex(h.init), PLAY: hex(h.play), SONG: song - 1, PERIOD: a.period, MULTI: a.period < FRAME - 500 ? 1 : 0,
    PLAYLINES: Math.ceil(maxCycles / 63) + 2,
    BEAT_PERIOD: beat.period, BEAT_PHASE: beat.phase,
    HAVE_PIX: p.pix ? 1 : 0, BITMAP: hex(p.bitmap || 0xe000), PIX_CPH: hex(p.pics || 0), PIX_ZONER: hex((p.pics || 0) + picBytes[0].length), PIX_VOX: hex(p.world || 0), VOX_CODE: hex(p.vcode || 0), MEME: meme,
    HAVE_VOX: p.pix && p.picSet === 0 ? 1 : 0,
  });
  // the code's size first (assembled anywhere), then for real where it fits
  const probe = await assemble(acme, files, 'demo.asm', defines({ c: true, pix: true, code: 0x1000, notes: 0x8000, cscenes: 0x9000, screen: 0x400, charset: 0x2000, sprites: 0x2800, bank: 0, zp: 2, zp2: 0x16, bitmap: 0x6000, pics: 0xa000, world: 0x4000, vcode: 0x5000, picSet: 0 }));
  const cdefs = (p, labels) => ({ ZP: p.zp, SCREEN: p.screen, COLTAB: labels.coltab, SINE: labels.sine, STARS_INIT: labels.stars_init, STARS_FRAME: labels.stars_frame, SPR_BASE: (p.sprites & 0x3fff) / 64 });
  // the C runtime's zero page: without the spare pieces when it links so
  const lean = C_ZP_PIECES.filter(([k]) => !C_ZP_SPARE.includes(k));
  const cdefs0 = cdefs({ zp: 2, screen: 0x400, sprites: 0x2800 }, { coltab: 0x1000, sine: 0x1100, stars_init: 0x1200, stars_frame: 0x1300 });
  let cPieces = lean;
  let cprobe = await compileC(cc, sources, 0x9000, zpAt(lean), cdefs0).catch(() => null);
  if (!cprobe) {
    cPieces = C_ZP_PIECES;
    cprobe = await compileC(cc, sources, 0x9000, zpAt(C_ZP_PIECES), cdefs0);
  }
  // (the flyover's code: the end of the output, from vox_code_at: in the world's run, not the demo's)
  const voxCode = (code) => (code.labels.vox_code_at === undefined ? 0 : code.bytes.length - (code.labels.vox_code_at - 0x1000));
  const planFor = (code, sets) => plan(busy, a.zp, Math.ceil((code.bytes.length - voxCode(code)) / 256) + 1, Math.ceil(notes.length / 256), Math.ceil((cprobe.end - 0x9000) / 256) + 1, cPieces, pix ? sets.map((s) => (s.world ? [Math.ceil(s.pics.length / 256), Math.ceil(s.world.length / 256), Math.ceil(voxCode(code) / 256)] : Math.ceil(s.pics.length / 256))) : 0);
  let p0;
  try {
    p0 = planFor(probe, picSets);
  } catch (e) {
    if (!/no room for the demo's/.test(e.message)) throw e;
  }
  // no flyover in the plan (or no room for the code): once more without its
  // code too, the room it took for the rest (the C scenes, the pictures)
  if (!p0 || !(p0.pix && p0.picSet === 0)) {
    const lean = await assemble(acme, files, 'demo.asm', defines({ c: true, pix: true, code: 0x1000, notes: 0x8000, cscenes: 0x9000, screen: 0x400, charset: 0x2000, sprites: 0x2800, bank: 0, zp: 2, zp2: 0x16, bitmap: 0x6000, pics: 0xa000, picSet: 1 }));
    try {
      const p = planFor(lean, picSets.slice(1));
      p0 = { ...p, picSet: p.picSet < 0 ? -1 : p.picSet + 1 };
    } catch (e) {
      if (!p0) throw e;
    }
  }
  // with the C scenes when they fit; when the whole is too big for one
  // program with them, once more without
  // (the pictures first to go when the whole is too big: then the C scenes)
  const link = (p) => linkUp({ p, h, a, acme, cc, sources, files: withOrder(p.c, p.pix, p.pix && p.picSet === 0), notes, defines, cdefs, pics: picSets[p.picSet] });
  const noPix = (p) => ({ ...p, pix: false, pics: 0, world: 0, vcode: 0, bitmap: 0, picSet: -1 });
  const noC = (p) => ({ ...p, c: false, cscenes: 0, czp: null });
  let out;
  const tries = [p0, ...(p0.pix ? [noPix(p0)] : []), ...(p0.c ? [noC(noPix(p0))] : [])];
  for (const [i, p] of tries.entries()) {
    try {
      out = await link(p);
      break;
    } catch (e) {
      if (!/too big/.test(e.message) || i === tries.length - 1) throw e;
    }
  }
  return { ...out, header: h, analysis: a, beat };
}

/** Assemble and link the demo for the plan `p` into the PRG: { prg, plan, labels }. */
async function linkUp({ p, h, acme, cc, sources, files, notes, defines, cdefs, pics }) {
  const demo = await assemble(acme, files, 'demo.asm', defines(p));
  // the flyover's code off the end, to go after its world
  const cut = demo.labels.vox_code_at === undefined ? demo.bytes.length : demo.labels.vox_code_at - p.code;
  const voxCode = demo.bytes.slice(cut);
  demo.bytes = demo.bytes.slice(0, cut);
  const scenes = p.c ? await compileC(cc, sources, p.cscenes, p.czp, cdefs(p, demo.labels)) : null;
  const blocks = arrange([
    ...(scenes ? [{ name: 'C scenes', addr: p.cscenes, bytes: scenes.bytes }] : []),
    { name: 'demo', addr: p.code, bytes: demo.bytes },
    { name: 'notes', addr: p.notes, bytes: notes },
    { name: 'sprites', addr: p.sprites, bytes: Uint8Array.from(shapes().flat()) },
    ...(p.pix ? [{ name: 'pictures', addr: p.pics, bytes: pics.pics }] : []),
    ...(p.pix && p.world ? [{ name: 'world', addr: p.world, bytes: pics.world }, { name: 'flyover code', addr: p.vcode, bytes: voxCode }] : []),
    { name: 'tune', addr: h.load, bytes: h.body },
  ]);
  const pay = payload(blocks);
  const stubFiles = { 'stub.asm': sources['stub.asm'], 'blocks.asm': table(blocks) };
  const len = blocks.reduce((n, b) => n + b.bytes.length, 0);
  const stubDefs = { PAGES: pay.length / 256, SRC0: hex(0x10000 - len), ENTRY: hex(demo.labels.entry ?? p.code) };
  const stub = await assemble(acme, stubFiles, 'stub.asm', stubDefs);
  const base = stub.labels.payload;
  if (0x801 + stub.bytes.length !== base) throw new Error('the stub does not end at its payload');
  if (base + pay.length > 0xd000) throw new Error('the demo and the tune are too big for one program');
  const prg = new Uint8Array(2 + stub.bytes.length + pay.length);
  prg.set([0x01, 0x08]);
  prg.set(stub.bytes, 2);
  prg.set(pay, 2 + stub.bytes.length);
  // prove it: every block whole where it belongs after the stub's two steps
  const m = simulate(prg, base, blocks);
  for (const b of blocks) if (!b.bytes.every((v, i) => m[b.addr + i] === v)) throw new Error(`the loader would not put ${b.name} in place`);
  return { prg, plan: p, labels: demo.labels };
}

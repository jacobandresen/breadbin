// playtest - find out which demos and tunes actually work in breadbin's
// browser version, so the web UI only offers those (docs/play/verified.json).
// (breadbin's own games have their playtest in docs/play/studio/test.)
//
//   node playtest.mjs demos [--workers 2] [--retest] [--ids a,b]   # the demos in demos.txt
//   node playtest.mjs demos --scout [--top 60]            # CSDb's best that the Archive has, to pick from
//   node playtest.mjs tunes [--retest]                    # the tunes in tunes.txt
//   node playtest.mjs write            # results.json -> docs/play/verified.json
//   node playtest.mjs demo-candidates  # show the demos.txt matches (Archive item, sides)
//
// Demos are played in headless Chromium against a local copy of the site
// (`make serve-web`, or --base URL): the harness opens one, waits for the boot,
// answers a still screen as a viewer would, and classifies screenshots: a BASIC
// screen or an error means failure. A demo passes when it moves and makes
// sound; a listed one that fails is written to verified.json as "wip". Tunes run in
// the engine's SID player (breadbin.wasm) and must produce sound. Downloads are
// cached in cache/; results are kept in results.json, so runs resume and only
// new titles are tested.

import fs from 'fs';
import os from 'os';
import path from 'path';
import { fileURLToPath } from 'url';
import puppeteer from 'puppeteer-core';
import { audioTap, loudness, KEYS } from './c64.mjs';
import { PNG } from 'pngjs';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const { sources } = await import('../../docs/play/hvsc.js');
const REPO = path.resolve(HERE, '../..');
const RESULTS = path.join(HERE, 'results.json');
const VERIFIED = path.join(REPO, 'docs/play/verified.json');
const CACHE = path.join(HERE, 'cache');
const UA = { 'user-agent': 'breadbin-playtest (+https://github.com/jacobandresen/breadbin)' };

const [cmd = 'help', ...rest] = process.argv.slice(2);
const flag = (name, fallback) => {
  const i = rest.indexOf(`--${name}`);
  return i < 0 ? fallback : rest[i + 1] ?? true;
};
/** A 1541 ROM the playtest installs for trackmos (ROM1541=<file>) instead of breadbin's free one (tools/drive). */
const ROM1541 = process.env.ROM1541 || '';
const TOP = Number(flag('top', cmd === 'tunes' ? 200 : 150));
/** demos.txt and tunes.txt: the handpicked demos (CSDb release ids) and tunes (HVSC paths), in shelf order. */
const listed = (file) => fs.readFileSync(path.join(HERE, file), 'utf8').split('\n').filter((l) => l.includes(' = ') && !l.startsWith('#'))
  .map((l) => l.split(' = ').map((x) => x.trim()));
// "[1541]" after a demo's id: a trackmo, run on the emulated drive (tools/drive)
const DEMO_PICKS = listed('demos.txt').map(([title, id]) => ({ title, csdb: Number(id.replace(/\s*\[1541\]$/, '')), ...(/\[1541\]$/.test(id) && { rom1541: 1 }) }));
// tunes.txt: "## Shelf" starts a shelf (the Tunes tab's groups); "[csdb 123]" after a path: the scene release it is
const TUNE_PICKS = [];
for (let shelf = '', lines = fs.readFileSync(path.join(HERE, 'tunes.txt'), 'utf8').split('\n'), i = 0; i < lines.length; i++) {
  const l = lines[i];
  if (l.startsWith('## ')) shelf = l.slice(3).trim();
  else if (l.includes(' = ') && !l.startsWith('#')) {
    const [name, where] = l.split(' = ').map((x) => x.trim());
    const csdb = /\[csdb (\d+)\]$/.exec(where)?.[1];
    TUNE_PICKS.push({ name, hvsc: where.replace(/\s*\[csdb \d+\]$/, ''), shelf, ...(csdb && { csdb: Number(csdb) }) });
  }
}
const WORKERS = Number(flag('workers', 2));
const RETEST = rest.includes('--retest');
const IDS = flag('ids', '') ? String(flag('ids')).split(',') : null;
const BASE = flag('base', 'http://localhost:8064/play/');
const SHOTS = flag('shots', null);
const CHROME = process.env.CHROME || '/usr/bin/chromium';

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const results = fs.existsSync(RESULTS) ? JSON.parse(fs.readFileSync(RESULTS, 'utf8')) : {};
for (const k of ['demos', 'tunes']) results[k] ??= {};
/** Write back `kind`'s results only: other runs may be saving theirs. */
const saveResults = (kind) => {
  const onDisk = fs.existsSync(RESULTS) ? JSON.parse(fs.readFileSync(RESULTS, 'utf8')) : {};
  fs.writeFileSync(RESULTS, JSON.stringify({ ...onDisk, [kind]: results[kind] }, null, 1));
};

/** GET `url`, keeping a copy in cache/ for `days`. */
async function cached(name, url, days, transform = (b) => b) {
  const file = path.join(CACHE, name);
  if (fs.existsSync(file) && Date.now() - fs.statSync(file).mtimeMs < days * 864e5) return fs.readFileSync(file);
  const res = await fetch(url, { headers: UA });
  if (!res.ok) throw new Error(`${url}: ${res.status}`);
  const data = transform(Buffer.from(await res.arrayBuffer()));
  fs.mkdirSync(CACHE, { recursive: true });
  fs.writeFileSync(file, data);
  await sleep(1000); // go easy on csdb.dk, hvsc.de and the archive
  return data;
}

// ── candidates ───────────────────────────────────────────────────────────────

/** A CSDb toplist: [{ id, name, group, rating }] in rank order. */
// CSDb's HTML entities: numeric ones, accented letters (&eacute; -> é) and a few more
const MARKS = { acute: '\u0301', grave: '\u0300', circ: '\u0302', uml: '\u0308', tilde: '\u0303', ring: '\u030a', cedil: '\u0327' };
const NAMED = { amp: '&', quot: '"', apos: "'", lt: '<', gt: '>', nbsp: ' ', szlig: 'ß', aelig: 'æ', AElig: 'Æ', oslash: 'ø', Oslash: 'Ø' };
const unescape = (s) =>
  s
    .replace(/&#x([0-9a-f]+);/gi, (_, h) => String.fromCodePoint(parseInt(h, 16)))
    .replace(/&#(\d+);/g, (_, d) => String.fromCodePoint(Number(d)))
    .replace(/&([a-z])(acute|grave|circ|uml|tilde|ring|cedil);/gi, (_, c, m) => c + MARKS[m])
    .replace(/&(\w+);/g, (e, n) => NAMED[n] ?? e)
    .normalize('NFC')
    .trim();

async function csdbToplist(subtype) {
  const html = (await cached(`csdb-top-${subtype}.html`, `https://csdb.dk/toplist.php?type=release&subtype=(${subtype})`, 1)).toString();
  const out = [];
  for (const tr of html.split('<tr>')) {
    const m = /\/release\/\?id=(\d+)"[^>]*>([^<]+)<\/a>/.exec(tr);
    if (!m || out.some((r) => r.id === Number(m[1]))) continue;
    const by = tr.slice(tr.indexOf('</a>')).split('</td>')[0];
    const group = [...by.matchAll(/>([^<]+)<\/a>/g)].map((g) => unescape(g[1])).join(', ');
    const rating = Number(/<font size="?1"?>\s*([\d.]+)/.exec(tr)?.[1]) || 0;
    out.push({ id: Number(m[1]), name: unescape(m[2]), group, rating });
  }
  return out;
}

/** A CSDb release document (depth 2), cached for a month. */
const csdbRelease = async (id) =>
  (await cached(`csdb-${id}.xml`, `https://csdb.dk/webservice/?type=release&id=${id}&depth=2`, 30)).toString();
const field = (xml, tag) => new RegExp(`<${tag}>([^<]*)</${tag}>`).exec(xml)?.[1]?.trim() || '';
const party = (xml) => (xml.includes('<ReleasedAt>') ? field(xml.slice(xml.indexOf('<ReleasedAt>')), 'Name') : '');

/** An Archive identifier for a second or later disk side. */
const laterSide = (id) => /side_?[b-z](_|$)|_b$|_s[2-9]$|disk_[2-9]_of/i.test(id);
/** How many words of a demo's title an Archive identifier has. */
function nameScore(id, title) {
  const words = title.toUpperCase().split(/[^A-Z0-9]+/).filter((w) => w.length > 1 || /\d/.test(w));
  return words.filter((w) => new RegExp(`(^|_)${w}(_|$)`, 'i').test(id)).length;
}
/** The sides of a release, from its first side's identifier: the Archive's items named like it up to the side (Side_A, Disk_1_of_3, _s1), in order. */
async function otherSides(first) {
  const m = /^(.*?)(side_?a|disk_1_of_\d|_s1)(?=_|$)/i.exec(first);
  if (!m) return [first];
  const params = new URLSearchParams({ q: `identifier:${m[1]}*`, rows: '20', output: 'json' });
  params.append('fl[]', 'identifier');
  const docs = (await (await fetch(`https://archive.org/advancedsearch.php?${params}`, { headers: UA })).json().catch(() => ({}))).response?.docs || [];
  // the same naming after the side marker (a later side of the same release, not another version)
  const tail = first.slice(m[0].length);
  const same = docs.map((x) => x.identifier).filter((id) => id === first || (laterSide(id) && id.endsWith(tail)));
  return [first, ...same.filter((id) => id !== first).sort()];
}

/** CSDb's top demos and one-file demos that the Internet Archive has, with party and year. */
async function demoCandidates() {
  // --scout: CSDb's all-time toplists (demos and one-file demos) instead of
  // demos.txt, to find the ones worth picking
  const picks = rest.includes('--scout')
    ? [...(await csdbToplist(1)), ...(await csdbToplist(2))].sort((a, b) => b.rating - a.rating).map((d) => ({ title: d.name, csdb: d.id }))
    : DEMO_PICKS;
  const out = [];
  for (let i = 0; i < picks.length && out.length < (rest.includes('--scout') ? TOP : picks.length); i += 40) {
    const chunk = picks.slice(i, i + 40);
    const q = `collection:softwarelibrary_c64_demos AND csdb:(${chunk.map((d) => `"https://csdb.dk/release/?id=${d.csdb}"`).join(' OR ')})`;
    const params = new URLSearchParams({ q, rows: '200', output: 'json' });
    for (const f of ['identifier', 'csdb', 'downloads']) params.append('fl[]', f);
    const docs = (await (await fetch(`https://archive.org/advancedsearch.php?${params}`, { headers: UA })).json()).response.docs;
    for (const d of chunk) {
      const items = docs.filter((x) => x.csdb === `https://csdb.dk/release/?id=${d.csdb}`);
      // multi-disk demos are several items, and the archive links some to the
      // wrong release: the first side of the one named like the demo boots
      items.sort((a, b) => Number(laterSide(a.identifier)) - Number(laterSide(b.identifier)) ||
        nameScore(b.identifier, d.title) - nameScore(a.identifier, d.title) || b.downloads - a.downloads);
      if (!items[0]) {
        if (!rest.includes('--scout')) console.log(`not on the Internet Archive: ${d.title}`);
        continue;
      }
      const xml = await csdbRelease(d.csdb);
      const group = [...xml.matchAll(/<ReleasedBy>[\s\S]*?<\/ReleasedBy>/g)].flatMap((b) => [...b[0].matchAll(/<Group>[\s\S]*?<Name>([^<]+)<\/Name>/g)].map((g) => g[1]));
      // a trackmo gets every side, for the Disk button
      const all = d.rom1541 ? await otherSides(items[0].identifier) : [];
      const parts = all.length > 1 ? { parts: all } : {};
      out.push({ ...d, ...parts, id: items[0].identifier, group: [...new Set(group)].join(', '), rating: Number(field(xml, 'Rating')) || 0,
        onefile: /One-File Demo/i.test(field(xml, 'Type')) ? 1 : 0, party: party(xml), year: Number(field(xml, 'ReleaseYear')) || 0 });
    }
  }
  return out;
}

// ── screenshot analysis ─────────────────────────────────────────────────────

const decode = (buf) => PNG.sync.read(Buffer.from(buf));

/** Fraction of pixels close to an RGB colour. */
function share(img, [r, g, b], tol = 10) {
  let n = 0;
  const d = img.data;
  for (let i = 0; i < d.length; i += 16) {
    if (Math.abs(d[i] - r) <= tol && Math.abs(d[i + 1] - g) <= tol && Math.abs(d[i + 2] - b) <= tol) n++;
  }
  return n / (d.length / 16);
}

/** Fraction of pixels that changed between two frames. */
function change(a, b) {
  let n = 0;
  for (let i = 0; i < a.data.length; i += 16) {
    if (Math.abs(a.data[i] - b.data[i]) + Math.abs(a.data[i + 1] - b.data[i + 1]) + Math.abs(a.data[i + 2] - b.data[i + 2]) > 40) n++;
  }
  return n / (a.data.length / 16);
}

const BASIC_BLUE = [54, 51, 165];

// ── demos in the browser ──────────────────────────────────────────

/** Play one demo; returns { ok, reason, ... }. */
async function playtest(browser, item) {
  const page = await browser.newPage();
  await page.setViewport({ width: 1100, height: 860 });
  await page.setCacheEnabled(false); // always the current page code
  const drive = [];
  await page.evaluateOnNewDocument(() =>
    addEventListener('message', (e) => e.data?.msg === 'breadbin_drive' && console.log('DRIVE ' + JSON.stringify(e.data))),
  );
  await page.evaluateOnNewDocument(audioTap); // what the emulator plays, for the sound check
  page.on('console', (m) => m.text().startsWith('DRIVE ') && drive.push(JSON.parse(m.text().slice(6))));
  if (process.env.DEBUG) page.on('pageerror', (e) => console.log('pageerror:', e.message));
  if (process.env.DEBUG) page.on('console', (m) => m.type() === 'error' && console.log('console:', m.text().slice(0, 200)));
  const shots = {};
  const r = { drive: [] };
  // vc64web reports a jammed CPU with alert(), which would block its frame
  let jammed = false;
  page.on('dialog', (d) => ((jammed ||= /jammed/.test(d.message())), d.dismiss().catch(() => {})));
  try {
    // a [1541] item runs on the emulated drive with breadbin's free DOS, or
    // with ROM1541 as a visitor would install it in Settings
    const rom = item.rom1541 && ROM1541 ? [...fs.readFileSync(ROM1541)] : null;
    await page.goto(BASE, { waitUntil: 'domcontentloaded' });
    await page.evaluate(async (rom) => {
      const store = await import('./store.js');
      await (rom ? store.putBlob('rom-floppy', new Uint8Array(rom)) : store.deleteBlob('rom-floppy'));
    }, rom);
    const query = new URLSearchParams(Object.entries({ boot: item.boot, parts: item.parts?.join(','), rom1541: item.rom1541 }).filter(([, v]) => v));
    const run = query.size ? `?${query}` : '';
    await page.goto(`${BASE}${run}#demos/${encodeURIComponent(item.id)}`, { waitUntil: 'domcontentloaded' });
    await page.waitForFunction(
      () => /running|loaded|warp/.test(document.querySelector('#emu-status')?.textContent || '') || document.querySelector('.emu-error'),
      { timeout: 120000 },
    );
    const error = await page.$eval('#emu-stage', (e) => e.querySelector('.emu-error')?.innerText || null);
    if (error) return { ok: false, reason: error.replace(/\s+/g, ' ') };
    await sleep(30000);

    const frame = page.frames().find((f) => f.url().includes('vc64web'));
    // a stuck emulator thread would otherwise hang the test for the full protocol timeout
    const inFrame = (label, fn, ...args) =>
      Promise.race([frame.evaluate(fn, ...args), sleep(15000).then(() => Promise.reject(new Error(`emulator stopped answering (${label})`)))]);
    const el = await page.$('.emu-frame');
    const shot = async (name) => {
      const buf = await el.screenshot();
      shots[name] = decode(buf);
      if (SHOTS) fs.writeFileSync(path.join(SHOTS, `demos-${item.id.replace(/[^\w.-]/g, '_')}-${name}.png`), buf);
    };
    const screenText = () =>
      inFrame('screen', () => {
        // wherever the VIC shows the screen
        const base = (3 - (wasm_peek(0xdd00) & 3)) * 0x4000 + (wasm_peek(0xd018) >> 4) * 0x400;
        let s = '';
        for (let a = base; a < base + 1000; a++) {
          const c = wasm_peek(a) & 0x7f;
          s += c < 32 ? String.fromCharCode(c + 64) : String.fromCharCode(c);
        }
        return s;
      });
    const joy = (c) => inFrame(c, (x) => emit_joystick_cmd(x), c);
    const key = (row, col) =>
      inFrame(`key ${row},${col}`, async (row, col) => {
        wasm_key(row, col, 1);
        await new Promise((res) => setTimeout(res, 150));
        wasm_key(row, col, 0);
      }, row, col);

    // a tape keeps loading for minutes, and loads again between levels: wait
    // while its motor runs ($01 bit 5 low), until it has stopped for 10 s; a
    // real drive likewise while vc64web warps for it
    const tape = await inFrame('tape', () => /\.tap$/i.test(file_slot_file_name || ''));
    const busy = () => inFrame('busy', (tape) => Module._wasm_is_warping() || (tape && (wasm_peek(0) & 0x20) !== 0 && (wasm_peek(1) & 0x20) === 0), tape);
    const settle = async (limit = 420) => {
      let t = 0;
      for (let quiet = 0; (tape || item.rom1541) && quiet < 5 && t < limit; t += 2) (await busy()) ? (quiet = 0) : quiet++, await sleep(2000);
      if (process.env.DEBUG && t > 10) console.log(`  waited ${t} s for the ${tape ? 'tape' : 'drive'}`);
    };
    await settle();

    await shot('boot');
    await sleep(2500);
    await shot('idle');
    // A screen that stands still gets what a viewer would give it, in turn,
    // up to four times (a demo can ask twice), watching for up to twelve looks:
    // - SPACE when it asks for it (Lunatico's "designed for the new SID chip...
    //   SPACE to run anyway"), after the Disk button if it asks for the other
    //   side ("insert diskside 2 and press space", Tower Power by Camelot);
    // - else fire on port 2 (Ice Cream Castle's flavour menu), then 1 (Cycle by
    //   Booze Design: "1. Live forever"), then SPACE (The Megademo by HIC, whose
    //   first picture waits for it without saying so).
    // Never on a blank screen, where a trackmo is loading and a press could
    // break into it.
    for (let look = 0, acts = 0, tried = 0, still = 0; look < 12 && acts < 4; look++) {
      await sleep(2500);
      await shot('still');
      // moving: watch a while longer (an intro before "insert side 2")
      if (change(shots.idle, shots.still) >= 0.001) {
        shots.idle = shots.still;
        still = 0;
        continue;
      }
      still++;
      const text = await screenText();
      // SPACE when the text asks, at once, even on a dark screen (Tower Power's
      // prompt is a few lines on black)
      if (/SPACE/.test(text)) {
        if (/INSERT|TURN|FLIP|SIDE/.test(text)) await page.click('#emu-disk').catch(() => {}), await sleep(1500);
        await key(7, 4);
      } else {
        // blind presses only after ~7 s of a still picture: a pause in an intro
        // (Krestology's verse, Krestage's) is not a menu, and fire quits some;
        // never on a blank screen (a trackmo loading) or at BASIC's READY
        const blank = share(shots.still, [0, 0, 0], 12) >= 0.985;
        if (still < 3 || blank || /READY\./.test(text)) continue;
        if (tried === 0) tried++, await joy('2PRESS_FIRE'), await sleep(250), await joy('2RELEASE_FIRE');
        else if (tried === 1) tried++, await key(...KEYS[1]);
        else await key(7, 4);
      }
      acts++;
      still = 0;
      await sleep(2000);
      await settle();
      await shot('idle');
    }
    await sleep(8000);
    await shot('fire');
    // a demo must be heard: the RMS of what reaches the speakers, ~3 s
    let levels = await frame.evaluate(loudness, 20, 150);
    // some keep quiet for a minute while their intro plays (Parapsykolog by
    // Panoramic Designs starts its music some 55 s in): listen again, twice
    for (let i = 0; i < 2 && levels.filter((v) => v > 0.004).length < 5; i++) await sleep(20000), (levels = await frame.evaluate(loudness, 20, 150));
    r.sound = Number(Math.max(...levels).toFixed(3));
    r.loud = levels.filter((v) => v > 0.004).length;
    await sleep(1000);
    await shot('play');
    const text = (await screenText()).replace(/\s+/g, ' ');

    jammed ||= /jammed/.test(await page.$eval('#emu-note', (e) => e.textContent));
    if (jammed) return { ...r, ok: false, reason: 'CPU jammed' };
    const { boot, idle, fire, play } = shots;
    // a blue screen is only BASIC if it says so (trainer menus are blue too)
    const basic = share(play, BASIC_BLUE) > 0.45 && /READY\.|ERROR|BRK AT/.test(text);
    const dark = share(play, [0, 0, 0], 12) > 0.985;
    const moving = Math.max(change(boot, idle), change(idle, fire), change(fire, play));
    r.drive = drive.filter((d) => d.event !== 'ready').map((d) => (d.event === 'load' ? `${d.name.trim()}@${d.addr.toString(16)}` : `${d.event}:${d.name}`));
    r.moving = Number(moving.toFixed(4));
    if (basic && /ERROR|BRK AT/.test(text)) return { ...r, ok: false, reason: (/\?[A-Z' ]*ERROR( IN \d+)?|BRK AT \$[0-9A-F]+/.exec(text) || ['error'])[0] };
    if (basic) return { ...r, ok: false, reason: drive.some((d) => d.event === 'missing') ? 'asked for a file not on the disk' : 'stayed at BASIC' };
    if (dark && moving < 0.001) return { ...r, ok: false, reason: 'blank screen (likely a fast loader)' };
    if (moving < 0.0005) return { ...r, ok: false, reason: 'picture never changed' };
    if (r.loud < 5) return { ...r, ok: false, reason: 'no sound' };
    return { ...r, ok: true };
  } catch (e) {
    return { ...r, ok: false, ...(jammed ? { reason: 'CPU jammed' } : { harness: true, reason: `harness: ${e.message.split('\n')[0]}` }) };
  } finally {
    await page.close().catch(() => {});
  }
}

async function testDemos(candidates) {
  // --fresh <hours>: with --retest, skip what was tested that recently
  const fresh = Number(flag('fresh', 0)) * 3600e3;
  const recent = (c) => fresh && Date.now() - Date.parse(results.demos[c.id]?.testedAt || 0) < fresh;
  const todo = candidates.filter((c) => (IDS ? IDS.some((i) => c.id.includes(i)) : (RETEST && !recent(c)) || !results.demos[c.id] || results.demos[c.id].harness));
  console.log(`demos: ${candidates.length} candidates, ${todo.length} to test`);
  if (SHOTS) fs.mkdirSync(SHOTS, { recursive: true });
  let next = 0;
  const launch = (w) =>
    puppeteer.launch({
      executablePath: CHROME,
      headless: 'new',
      protocolTimeout: 180000,
      userDataDir: path.join(os.tmpdir(), `breadbin-playtest-demos-${w}`),
      args: ['--no-sandbox', '--autoplay-policy=no-user-gesture-required', '--mute-audio'],
    });
  await Promise.all(
    Array.from({ length: WORKERS }, async (_, w) => {
      let browser = await launch(w);
      while (next < todo.length) {
        const item = todo[next++];
        // a crashed browser is replaced and the title tried once more
        let res;
        for (let attempt = 0; attempt < 2; attempt++) {
          if (!browser.connected) browser = await launch(w);
          res = await playtest(browser, item);
          if (!res.harness) break;
        }
        results.demos[item.id] = { ...item, ...res, testedAt: new Date().toISOString() };
        saveResults('demos');
        console.log(`${res.ok ? 'PASS' : 'FAIL'}  ${item.title.slice(0, 40).padEnd(40)} ${res.reason || ''} ${res.drive?.join(' ') || ''}`);
      }
      await browser.close().catch(() => {});
    }),
  );
}

// ── tunes in Node ───────────────────────────────────────────────────────────


/** A SID file's header text (name, author, released), PSID/RSID offsets $16, $36, $56. */
const sidText = (sid, at) => sid.subarray(at, at + 32).toString('latin1').replace(/\0.*$/s, '').trim();

async function testTunes() {
  const wasmFile = path.join(REPO, 'docs/play/breadbin.wasm');
  if (!fs.existsSync(wasmFile)) throw new Error('docs/play/breadbin.wasm is missing: run `make web`');
  const env = { host_peek: () => 0, host_poke() {}, host_event() {} };
  const { instance } = await WebAssembly.instantiate(fs.readFileSync(wasmFile), { env });
  const w = instance.exports;
  const todo = TUNE_PICKS.filter((t) => RETEST || !results.tunes[t.hvsc]);
  console.log(`tunes: ${todo.length} to test`);
  for (const t of todo) {
    let res;
    try {
      const hvsc = t.hvsc;
      // from where the page gets it (hvsc.js: the Archive's HVSC, then hvsc.de)
      let sid = null;
      for (const [i, url] of sources(hvsc).entries()) {
        const got = await cached(`sid-${hvsc.replace(/\W+/g, '_')}-${i}.sid`, url, 365).catch(() => null);
        if (got && /^[PR]SID/.test(got.subarray(0, 4).toString('latin1'))) {
          sid = got;
          break;
        }
      }
      if (!sid) throw new Error('no HVSC source the page uses returned it');
      const ptr = w.bb_alloc(sid.length);
      new Uint8Array(w.memory.buffer, ptr, sid.length).set(sid);
      const p = w.bb_player_new(ptr, sid.length, 0, 44100, 0);
      w.bb_free(ptr, sid.length);
      if (!p) throw new Error('the player rejected it');
      // 20 seconds: some tunes open with a long quiet intro
      const n = 44100;
      const out = w.bb_alloc(n * 4); // stereo i16
      const regs = w.bb_alloc(32);
      let loud = 0;
      // a crashed tune leaves a drone: no more interrupts, SID registers frozen
      const states = new Set();
      const frames = [];
      for (let s = 0; s < 20; s++) {
        w.bb_player_render(p, out, n);
        const pcm = new Int16Array(w.memory.buffer, out, n * 2);
        let sum = 0;
        for (const v of pcm) sum += v * v;
        if (Math.sqrt(sum / (n * 2)) > 250) loud++;
        const frame = w.bb_player_regs(p, regs);
        if (s >= 10) {
          states.add(new Uint8Array(w.memory.buffer, regs, 25).join());
          frames.push(frame);
        }
      }
      w.bb_free(out, n * 4);
      w.bb_free(regs, 32);
      w.bb_player_free(p);
      if (loud < 3) throw new Error('silent in our player');
      if (states.size < 3 && frames[0] === frames.at(-1)) throw new Error('stopped playing in our player');
      // "1986 Ocean": the year, then the publisher
      const released = sidText(sid, 0x56);
      res = { ok: true, composer: sidText(sid, 0x36), group: released.replace(/^\d{4}(-\d+)?\s*/, ''), year: Number(/^\d{4}/.exec(released)?.[0]) || 0, party: '' };
    } catch (e) {
      res = { ok: false, reason: e.message };
    }
    results.tunes[t.hvsc] = { id: t.hvsc, name: t.name, hvsc: t.hvsc, rating: 0, ...res, testedAt: new Date().toISOString() };
    saveResults('tunes');
    console.log(`${res.ok ? 'PASS' : 'FAIL'}  ${t.name.slice(0, 40).padEnd(40)} ${res.reason || `${res.composer} · ${res.year}`}`);
  }
}

// ── verified.json ───────────────────────────────────────────────────────────

/** Drop empty fields to keep verified.json small. */
const compact = (o) => Object.fromEntries(Object.entries(o).filter(([, v]) => v !== '' && v !== 0 && v != null));

/** A demo's most telling Archive capture: the biggest screenshot JPEG (a loader or a black screen packs small). */
async function bestShot(id) {
  const meta = await (await fetch(`https://archive.org/metadata/${id}/files`, { headers: UA })).json().catch(() => ({}));
  const shots = (meta.result || []).filter((f) => /^screenshot_\d+\.jpg$/.test(f.name));
  return shots.sort((a, b) => Number(b.size) - Number(a.size))[0]?.name.replace('.jpg', '') || '';
}

/** Write the allowlist the web UI reads: working items only, best first. */
async function writeVerified() {
  // each demo's current Archive item, with its sides (older results may be of another item)
  const demoItems = new Map((await demoCandidates()).map((d) => [d.id, d]));
  // what passed, and what demos.txt lists but didn't (yet): those
  // go on the shelf marked "wip", with the reason
  const ok = (k) => Object.values(results[k]).filter((r) => r.ok || (r.reason && !r.harness)).map((r) => (r.ok ? r : { ...r, wip: r.reason }));
  const out = {
    note: 'Generated by tools/playtest from playtests of the browser version. Only these are offered in docs/play; "wip" marks one that failed its playtest, with the reason.',
    demos: ok('demos')
      .filter((d) => demoItems.has(d.id))
      .map((d) => ({ ...d, parts: demoItems.get(d.id).parts }))
      // one item per release, a passing one first
      .sort((a, b) => Number(!!a.wip) - Number(!!b.wip))
      .filter((d, i, all) => all.findIndex((x) => x.csdb === d.csdb) === i)
      .sort((a, b) => DEMO_PICKS.findIndex((p) => p.csdb === a.csdb) - DEMO_PICKS.findIndex((p) => p.csdb === b.csdb))
      .map(({ id, title, group, rating, party, year, csdb, onefile, rom1541, parts, wip }) =>
        compact({ id, title, group, rating, party, year, csdb, onefile, rom1541, parts, wip })),
    // one per tune: a scene tune's older result (under its CSDb id: party, rating) and newer one (composer) merged
    tunes: [...Map.groupBy(ok('tunes').filter((t) => TUNE_PICKS.some((p) => p.hvsc === t.hvsc)), (t) => t.hvsc).values()]
      .map((same) => Object.assign({}, ...same.toSorted((a, b) => Number(!!a.composer) - Number(!!b.composer)), ...same.map((t) => compact({ party: t.party, rating: t.rating }))))
      .sort((a, b) => TUNE_PICKS.findIndex((p) => p.hvsc === a.hvsc) - TUNE_PICKS.findIndex((p) => p.hvsc === b.hvsc))
      .map(({ name, composer, group, rating, year, party, hvsc }) => {
        const pick = TUNE_PICKS.find((p) => p.hvsc === hvsc);
        // a scene release's CSDb id is its id (the card fetches its details); else the HVSC path
        return compact({ id: pick.csdb ?? hvsc, name, composer, group, rating, year, party, hvsc, shelf: pick.shelf });
      }),
  };
  // each demo's card shows its most telling capture
  for (const d of out.demos) {
    const shot = await bestShot(d.id);
    if (shot) d.shot = shot;
  }
  fs.writeFileSync(VERIFIED, JSON.stringify(out, (_, v) => (typeof v === 'string' ? unescape(v) : v)));
  console.log(`wrote ${path.relative(REPO, VERIFIED)}: ${out.demos.length} demos, ${out.tunes.length} tunes`);
}

if (cmd === 'demos') await testDemos(await demoCandidates());
else if (cmd === 'tunes') await testTunes();
else if (cmd === 'write') await writeVerified();
else if (cmd === 'demo-candidates') console.table((await demoCandidates()).map(({ id, title, csdb, parts }) => ({ id: id.slice(0, 50), title, csdb, sides: parts?.length || '' })));
else console.log(fs.readFileSync(fileURLToPath(import.meta.url), 'utf8').split('\n').slice(0, 10).join('\n'));

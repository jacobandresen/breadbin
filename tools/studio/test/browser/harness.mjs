// The browser tests' harness: serves docs/ on a free port, starts headless
// Chromium (CHROME, else /usr/bin/chromium) and opens the Studio in a fresh
// profile. A folder on disk is played by the browser's origin-private file
// system, which hands out the same FileSystemDirectoryHandle a real folder
// picker does.

import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { after, afterEach } from 'node:test';
import puppeteer from 'puppeteer-core';

// every Studio page runs the full code editor (a whole workbench): each test's pages are closed when it
// ends, or they pile up and the C64 in the next test starves
const opened = new Set();
afterEach(async () => {
  for (const ctx of opened) await ctx.close().catch(() => {});
  opened.clear();
});

// STUDIO_DOCS: another copy to serve, e.g. a deploy stamped by tools/stamp.mjs
// BLIP_DECK: a local build of blip-deck (its dist/blip-deck.js) to use in place of the
// released one from jsDelivr, to try a new deck here before it is tagged
const DOCS = process.env.STUDIO_DOCS ? path.resolve(process.env.STUDIO_DOCS) + path.sep : fileURLToPath(new URL('../../../../docs/', import.meta.url));
const DECK = process.env.BLIP_DECK && fs.readFileSync(process.env.BLIP_DECK, 'utf8');
const wantsDeck = (r) => DECK && /\/blip-deck@[^/]+\/dist\/blip-deck\.js$/.test(r.url());
const answerDeck = (r) => r.respond({ status: 200, contentType: 'text/javascript', body: DECK });
const TYPES = { '.html': 'text/html', '.js': 'text/javascript', '.mjs': 'text/javascript', '.css': 'text/css', '.json': 'application/json', '.wasm': 'application/wasm', '.svg': 'image/svg+xml', '.png': 'image/png', '.gz': 'application/gzip' };

export const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

/** Serve docs/ on a free port; resolves to { url, close }. */
export function serve() {
  const server = http.createServer((req, res) => {
    let p = path.join(DOCS, decodeURIComponent(new URL(req.url, 'http://x').pathname));
    if (!p.startsWith(DOCS)) return (res.writeHead(403), res.end());
    if (p.endsWith('/')) p = path.join(p, 'index.html');
    fs.readFile(p, (err, data) => {
      if (err) return (res.writeHead(404), res.end());
      res.writeHead(200, { 'content-type': TYPES[path.extname(p)] || 'application/octet-stream', 'cache-control': 'no-store' });
      res.end(data);
    });
  });
  return new Promise((resolve) => server.listen(0, '127.0.0.1', () => resolve({ url: `http://127.0.0.1:${server.address().port}/play/`, close: () => server.close() })));
}

/** Are the MEGA65 Open ROMs (the emulator's charset, on the internet) reachable? Tests that run a game skip without them. */
export async function online() {
  try {
    const r = await fetch('https://mega65.github.io/open-roms/bin/chargen_openroms.rom', { method: 'HEAD', signal: AbortSignal.timeout(5000) });
    return r.ok;
  } catch {
    return false;
  }
}

/** `sound`: 'held' until a tap or a key, as on a phone. */
export async function launch({ sound = 'free' } = {}) {
  return puppeteer.launch({
    executablePath: process.env.CHROME || '/usr/bin/chromium',
    headless: 'new',
    protocolTimeout: 120000,
    args: ['--no-sandbox', `--autoplay-policy=${sound === 'held' ? 'document-user-activation' : 'no-user-gesture'}-required`, '--mute-audio'],
  });
}

/**
 * Open breadbin (the player site, docs/play) at `hash` in a new, empty profile,
 * the network cut off but for the test server (and the fonts): no game, cover or
 * tune is downloaded in a test (no commercial software, and no flakes from out
 * there). `page.errors` collects the page's errors; `page.blocked` what it
 * tried to fetch from outside.
 */
export async function openSite(browser, base, { hash = '', width = 1500, height = 920, touch = false, missing = null, fake = [], allow = [], slow = null } = {}) {
  const ctx = await browser.createBrowserContext();
  opened.add(ctx);
  const page = await ctx.newPage();
  page.errors = [];
  page.blocked = [];
  page.on('pageerror', (e) => page.errors.push(e.message));
  await page.setViewport({ width, height, hasTouch: touch, isMobile: touch });
  await page.setRequestInterception(true);
  page.on('request', async (r) => {
    const u = new URL(r.url());
    if (wantsDeck(r)) return answerDeck(r);
    // `slow`: [pattern, ms], a local file that takes its time (a slow line)
    if (slow && slow[0].test(u.pathname)) await sleep(slow[1]);
    // `missing`: local files that are not there (a deploy without them, a server hiccup)
    if (missing && missing.test(u.pathname)) return r.respond({ status: 404, body: '' });
    // `fake`: [pattern, bytes] pairs answering for the internet (a tune for HVSC, a program for archive.org)
    const f = fake.find(([re]) => re.test(r.url()));
    if (f) return r.respond({ status: 200, contentType: 'application/octet-stream', headers: { 'access-control-allow-origin': '*' }, body: Buffer.from(f[1]) });
    if (u.hostname === '127.0.0.1' || allow.includes(u.hostname) || /^fonts\.(googleapis|gstatic)\.com$/.test(u.hostname) || u.protocol === 'data:' || u.protocol === 'blob:') return r.continue();
    page.blocked.push(r.url());
    r.abort();
  });
  await page.goto(`${base}${hash ? `#${hash}` : ''}`);
  return page;
}

/**
 * Open the Studio in a new page (a new, empty profile each browser). Errors
 * on the page are collected in `page.errors`. With `folder`, the folder
 * picker returns an OPFS directory instead of asking; with `touch`, it is a phone.
 */
export async function openStudio(browser, base, { folder = true, width = 1500, height = 920, touch = false, keepPlace = false, ctx = null } = {}) {
  ctx ??= await browser.createBrowserContext();
  opened.add(ctx);
  const page = await ctx.newPage();
  page.errors = [];
  page.on('pageerror', (e) => page.errors.push(e.message));
  await page.setViewport({ width, height, hasTouch: touch, isMobile: touch });
  if (DECK) {
    await page.setRequestInterception(true);
    page.on('request', (r) => (wantsDeck(r) ? answerDeck(r) : r.continue()));
  }
  // Keep my place (a Run plays the last run's joystick again) off, but in the tests that are about it:
  // the others expect a Run to start the game from its beginning
  await page.evaluateOnNewDocument((on) => localStorage.setItem('breadbin.studio.keepPlace', JSON.stringify(on)), keepPlace);
  if (folder) {
    await page.evaluateOnNewDocument(() => {
      window.showDirectoryPicker = async () => {
        const root = await navigator.storage.getDirectory();
        return root.getDirectoryHandle(window.__pickName || 'picked', { create: true });
      };
    });
  } else {
    // a browser without folder access (Firefox, Safari)
    await page.evaluateOnNewDocument(() => delete window.showDirectoryPicker);
  }
  await page.goto(`${base}#studio`, { waitUntil: 'domcontentloaded' });
  await page.waitForFunction(() => window.breadbinStudio?.files?.['project.json'], { timeout: 30000 });
  return page;
}

/** Press ▶ Run and wait for its build to finish; resolves to the build's info line. */
export async function run(page) {
  await page.$eval('.studio-buildinfo', (e) => (e.textContent = ''));
  await page.click('.studio-run');
  return built(page);
}

/** Wait until the Studio's last build finished; resolves to its info line. */
export async function built(page) {
  await page.waitForFunction(() => /^(Built|Didn't build|The build failed)/.test(document.querySelector('.studio-buildinfo')?.textContent || ''), { timeout: 60000 });
  // a failed build brings its problems along, so a failing assert says why
  return page.evaluate(() => {
    const info = document.querySelector('.studio-buildinfo').textContent;
    return /^Built/.test(info) ? info : `${info} — ${document.querySelector('.studio-problems')?.textContent.trim().slice(0, 400)}`;
  });
}

/** The vc64web frame in the Studio's C64 panel (or, with `where`, another stage), once the emulator runs. */
export async function c64(page, where = '.studio-stage') {
  await page.waitForFunction((w) => document.querySelector(`${w} iframe`), { timeout: 60000 }, where); // (60 s: a busy machine, a whole suite running)
  let frame;
  for (let i = 0; i < 120 && !frame; i++) {
    frame = page.frames().find((f) => f.url().includes('vc64web'));
    if (!frame) await sleep(250);
  }
  const api = {
    frame,
    peek: (a, n = 1) => frame.evaluate((a, n) => Array.from({ length: n }, (_, i) => wasm_peek(a + i)), a, n),
    /**
     * `n` bytes of RAM at `a`, also where ROM covers it (the bitmap at $E000,
     * under the KERNAL): the CPU port switches the ROMs out for the read, in
     * one call, so the C64 doesn't run meanwhile. (peek() sees what the CPU
     * sees: the ROM there.)
     */
    ram: (a, n = 1) => frame.evaluate((a, n) => {
      const port = wasm_peek(1);
      wasm_poke(1, (port & 0xf8) | 4);
      const out = Array.from({ length: n }, (_, i) => wasm_peek(a + i));
      wasm_poke(1, port);
      return out;
    }, a, n),
    /** Row `y` of the Studio runtime's screen ($C000), as text. */
    row: async (y) => (await api.peek(0xc000 + y * 40, 40)).map((c) => String.fromCharCode(c < 32 ? c + 64 : c < 128 ? c : 46)).join(''),
    joy: (cmd) => frame.evaluate((c) => emit_joystick_cmd(c), `2${cmd}`),
    /**
     * Write memory: [[address, [bytes...]], ...], all in one go. The emulator
     * runs between calls, not during one, so the game sees all of it or none
     * (separate pokes can be half-seen: the game may rewrite one from another).
     */
    poke: (writes) => frame.evaluate((w) => w.forEach(([a, b]) => b.forEach((v, i) => wasm_poke(a + i, v))), writes),
    /**
     * poke(), again until the memory reads back as written: the C64 may be in
     * the middle of code that copied a variable and writes the copy back
     * (a game's "take, change, put back"), undoing a single poke.
     */
    async pokeHeld(writes, tries = 10) {
      for (let i = 0; i < tries; i++) {
        await api.poke(writes);
        await sleep(60);
        const ok = await frame.evaluate((w) => w.every(([a, b]) => b.every((v, j) => wasm_peek(a + j) === v)), writes);
        if (ok) return;
      }
      throw new Error('the C64 kept changing what was poked');
    },
    async press(cmd, ms = 300) {
      await api.joy(`PRESS_${cmd}`);
      await sleep(ms);
      await api.joy(`RELEASE_${cmd}`);
    },
    /** Sprite n's VIC position (x, y), or null if it is off. */
    async sprite(n) {
      const [regs] = [await api.peek(0xd000, 0x16)];
      if (!(regs[0x15] & (1 << n))) return null;
      return [regs[n * 2] + ((regs[0x10] >> n) & 1) * 256, regs[n * 2 + 1]];
    },
    /** Wait until `fn()` (async) is truthy, polling. */
    async until(fn, ms = 20000) {
      const t = Date.now();
      for (;;) {
        try {
          const v = await fn();
          if (v) return v;
        } catch {}
        if (Date.now() - t > ms) throw new Error('timed out waiting on the C64');
        await sleep(200);
      }
    },
  };
  return api;
}

/**
 * The Studio's Share link for the built game (Share, then its first card,
 * "A link"; the clipboard caught), pointing at `base` (the test server).
 */
export async function sharedLink(page, base) {
  await page.evaluate(() => (navigator.clipboard.writeText = async (t) => (window.__copied = t)));
  await page.$eval('.studio-share', (b) => b.click()); // (not by the mouse: the panel over it still grows as the C64 starts)
  await (await page.waitForSelector('.studio-export[open] .studio-card')).click();
  const link = await page.waitForFunction(() => window.__copied, { timeout: 20000 }).then((h) => h.jsonValue());
  return link.replace(/^https?:\/\/[^/]+/, new URL(base).origin);
}

/** The open file's whole text replaced, as an edit in the code editor would. */
export async function setCode(page, text) {
  await page.evaluate((t) => window.breadbinStudio.applyFiles({ [window.breadbinStudio.path]: t }), text);
}

/** A test file's server and browser, both closed after its tests. */
export async function setup(opts) {
  const server = await serve();
  const browser = await launch(opts);
  after(async () => {
    await browser.close();
    server.close();
  });
  return { server, browser };
}

/** What the C64 fetches from outside (scripts, the MEGA65 project's free Open ROMs): openSite's `allow` for a test that runs one. */
export const EMULATOR = ['cdn.jsdelivr.net', 'mega65.github.io'];

/** archive.org, for openSite's `fake`: every game's metadata lists `files` (name: bytes), and each file downloads as its bytes. */
export function fakeArchive(files) {
  const names = Object.keys(files);
  return [
    [/archive\.org\/metadata\//, new TextEncoder().encode(JSON.stringify({ files: names.map((name) => ({ name })), metadata: {} }))],
    ...names.map((n) => [new RegExp(`archive\\.org/cors/[^/]+/${n.replace(/\./g, '\\.')}$`), files[n]]),
  ];
}

/** Where `text` is on the C64's text screen ($0400), or -1. */
export async function onScreen(c, text) {
  const codes = [...text].map((ch) => (ch === ' ' ? 32 : ch.charCodeAt(0) - 64)); // (screen codes: A is 1)
  const screen = await c.peek(0x0400, 1000);
  return screen.findIndex((_, i) => codes.every((v, j) => screen[i + j] === v));
}

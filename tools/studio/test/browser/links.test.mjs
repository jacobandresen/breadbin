// Links into breadbin, as people share them: a Studio game inside the link
// (#play/<Title>/<data>, and the old #games/prg:… form), a tune, and broken
// ones; the toasts that answer them; the boot screen on a slow line.
import test from 'node:test';
import assert from 'node:assert/strict';
import zlib from 'node:zlib';
import { openSite, online, c64, sleep, setup, EMULATOR, fakeArchive, onScreen } from './harness.mjs';
import { tinyPrg, tinySid } from './fixtures.mjs';

const offline = !(await online()) && 'the Open ROMs (on the internet) are not reachable';
const { server, browser } = await setup();
const b64url = (bytes) => Buffer.from(bytes).toString('base64url');
/** cart.js's link: #play/<words>/<base64url(deflate-raw(prg))>. */
const cartLink = (prg, words) => `play/${words}/${b64url(zlib.deflateRawSync(prg))}`;
/** The old one: #games/prg:<base64url(gzip([title length, title, prg]))>/play. */
const oldLink = (prg, title) => `games/prg:${b64url(zlib.gzipSync(Buffer.concat([Buffer.from([title.length]), Buffer.from(title), Buffer.from(prg)])))}/play`;
const toastSays = (page, re, timeout = 10000) => page.waitForFunction((src) => new RegExp(src).test(document.querySelector('#toast').textContent), { timeout }, re.source);

test('a Studio game\'s link (#play/Title/data): the player starts it, named, and the address is the shelf\'s', { skip: offline, timeout: 90000 }, async () => {
  const page = await openSite(browser, server.url, { hash: cartLink(tinyPrg(), 'Breadbin-Test'), allow: EMULATOR });
  await page.waitForFunction(() => !document.querySelector('#emu').hidden, { timeout: 10000 });
  assert.match(await page.$eval('#emu-title', (e) => e.textContent), /breadbin test/i);
  assert.equal(await page.evaluate(() => location.hash), '#games');
  const c = await c64(page, '#emu-stage');
  await c.until(async () => (await onScreen(c, 'BREADBIN TEST')) >= 0, 45000);
});

test('the old form of a game link (#games/prg:…/play) still opens', { skip: offline, timeout: 90000 }, async () => {
  const page = await openSite(browser, server.url, { hash: oldLink(tinyPrg(), 'Old Link'), allow: EMULATOR });
  await page.waitForFunction(() => !document.querySelector('#emu').hidden, { timeout: 10000 });
  const c = await c64(page, '#emu-stage');
  await c.until(async () => (await onScreen(c, 'BREADBIN TEST')) >= 0, 45000);
});

test('Share on a Studio game gives its #play/ link back, the game inside it', { skip: offline, timeout: 90000 }, async () => {
  const link = cartLink(tinyPrg(), 'Breadbin-Test');
  const page = await openSite(browser, server.url, { hash: link, allow: EMULATOR });
  await page.evaluate(() => (navigator.clipboard.writeText = async (t) => (window.__copied = t)));
  await page.waitForFunction(() => !document.querySelector('#emu').hidden, { timeout: 10000 });
  await page.click('#emu-share');
  await page.waitForFunction(() => window.__copied || document.querySelector('dialog[open] input'), { timeout: 5000 });
  const shared = await page.evaluate(() => window.__copied || document.querySelector('dialog[open] input').value);
  assert.ok(shared.endsWith(`#${link}`), `the same link: ${shared.slice(0, 80)}…`);
});

test('a broken game link says it can\'t open the game, and leaves the shelf usable', async () => {
  const page = await openSite(browser, server.url, { hash: 'play/Broken/not~base64!!' });
  await toastSays(page, /Couldn't open the game in this link/);
  await page.waitForSelector('#games .card:not(.skeleton)', { visible: true });
  assert.deepEqual(page.errors, []);
});

test('a link to a tune that isn\'t on the list says so', async () => {
  const page = await openSite(browser, server.url, { hash: 'tunes/no-such-tune/play' });
  await toastSays(page, /That tune isn't on the list: no-such-tune/);
});

test('toasts: a newer one takes the place of the last, and it goes by itself', async () => {
  const page = await openSite(browser, server.url, { hash: 'tunes', fake: [[/C64Music\//, tinySid()]] });
  await page.waitForSelector('#tunes .tune', { visible: true });
  // every message the toast shows, in order (one can follow another within a frame)
  await page.evaluate(() => {
    window.__toasts = [];
    new MutationObserver(() => window.__toasts.push(document.querySelector('#toast').textContent)).observe(document.querySelector('#toast'), { childList: true, characterData: true, subtree: true });
  });
  await page.click('#btn-radio'); // "Radio on…", and a tune starts (its row scrolled into view: the page may move)
  await page.waitForFunction(() => window.__toasts.some((t) => /Radio on/.test(t)) && document.querySelector('#tunes .tune.current:not(.loading)'));
  await page.click('#btn-radio'); // "Radio off."
  await page.waitForFunction(() => window.__toasts.some((t) => /Radio off/.test(t)));
  const said = await page.evaluate(() => window.__toasts);
  assert.ok(said.findIndex((t) => /Radio on/.test(t)) < said.findIndex((t) => /Radio off/.test(t)), `in order: ${said}`);
  assert.match(await page.$eval('#toast', (t) => t.textContent), /Radio off/, 'the newer one shows');
  assert.ok(await page.$eval('#toast', (t) => t.classList.contains('show')));
  await page.waitForFunction(() => !document.querySelector('#toast').classList.contains('show'), { timeout: 8000 });
});

test('on a slow line (the list takes 6 s) the boot screen still goes after a few seconds, and the shelf follows', async () => {
  const t0 = Date.now();
  const page = await openSite(browser, server.url, { slow: [/verified\.json$/, 6000] });
  await page.waitForSelector('#boot.done', { timeout: 5000 });
  assert.ok(Date.now() - t0 < 5000, 'the boot screen didn\'t wait for the list');
  await page.waitForSelector('#games .card:not(.skeleton)', { visible: true, timeout: 15000 });
  await sleep(100);
  assert.deepEqual(page.errors, []);
});

test('a demo on a phone: no joystick pad over it, and no Pad or Port buttons (a demo is watched)', { skip: offline, timeout: 60000 }, async () => {
  const fake = fakeArchive({ 'test.prg': tinyPrg() });
  const page = await openSite(browser, server.url, { hash: 'demos', width: 390, height: 844, touch: true, allow: EMULATOR, fake });
  await (await page.waitForSelector('#demos .card:not(.skeleton)', { visible: true })).tap();
  await page.waitForFunction(() => !document.querySelector('#emu').hidden);
  await page.waitForSelector('#emu-stage iframe', { timeout: 30000 });
  await sleep(500);
  assert.equal(await page.$('#emu.touch .pad'), null, 'no pad for a demo');
  assert.ok(await page.$eval('#emu-pad', (b) => b.hidden) && await page.$eval('#emu-port', (b) => b.hidden), 'no Pad or Port button');
});

// breadbin on a phone, outside the Studio (that is phone.test.mjs): a browser that holds the sound back until
// a tap, every page's keys a finger's size, and the way back always in sight.
import test from 'node:test';
import assert from 'node:assert/strict';
import { openSite, online, setup, EMULATOR, fakeArchive, c64, sleep } from './harness.mjs';
import { tinyPrg, tinyD64, tinySid } from './fixtures.mjs';

const offline = !(await online()) && 'the Open ROMs (on the internet) are not reachable';
const { server, browser } = await setup({ sound: 'held' });
const phone = (opts) => openSite(browser, server.url, { width: 390, height: 844, touch: true, ...opts });

/** The keys on the screen too small for a finger, or off its side. */
const small = (page) => page.evaluate(() => {
  const emu = document.querySelector('#emu');
  const root = document.querySelector('dialog[open]') ?? (emu.hidden ? document.body : emu);
  const out = document.documentElement.scrollWidth > innerWidth ? ['the page scrolls sideways'] : [];
  for (const e of root.querySelectorAll('button, a:not(p a), select, summary, label.check, input:not([type=checkbox], [type=file])')) {
    const r = e.getBoundingClientRect();
    if (!r.width || !e.checkVisibility({ visibilityProperty: true })) continue;
    if (r.height < 43.5 || r.width < 43.5 || (r.right > innerWidth + 1 && !e.closest('.row'))) out.push(`${e.id || e.className} "${e.textContent.trim().slice(0, 16)}" ${Math.round(r.width)}x${Math.round(r.height)}`);
  }
  return out;
});

for (const [what, tap] of [['the C64', '.emu-frame'], ['FIRE', 'blip-deck'], ['the words', '.emu-sound']]) {
  test(`"Tap for sound" goes away at a tap on ${what}, with the sound on`, { skip: offline, timeout: 90000 }, async () => {
    const page = await phone({ allow: EMULATOR });
    // (puppeteer's evaluate counts as a tap: until the real one, the page tells about the popup itself)
    let asks = false;
    page.on('console', (m) => /^popup /.test(m.text()) && (asks = m.text() === 'popup true'));
    await page.evaluateOnNewDocument(() => addEventListener('DOMContentLoaded', () => {
      const e = document.querySelector('#emu-sound');
      if (e) new MutationObserver(() => console.log(`popup ${!e.hidden}`)).observe(e, { attributes: true });
    }));
    await page.goto(`${server.url}?cold#games/defender`);
    for (let i = 0; i < 90 && !asks; i++) await sleep(500);
    await sleep(6000); // (the game in, and nobody has touched anything)
    assert.ok(asks, 'it asks until then');
    const c = await c64(page, '#emu-stage');
    const r = await page.$eval(`#emu ${tap}`, (e) => e.getBoundingClientRect().toJSON());
    await page.touchscreen.tap(r.left + r.width * 0.8, r.top + r.height / 2);
    await page.waitForFunction(() => document.querySelector('#emu-sound').hidden, { timeout: 500 });
    await sleep(2500);
    assert.ok(await page.$eval('#emu-sound', (e) => e.hidden), 'and stays away');
    assert.equal(await c.frame.evaluate('audioContext.state'), 'running');
    // the sound stopped from outside (a phone call): it asks again
    await c.frame.evaluate('audioContext.suspend()');
    await page.waitForFunction(() => !document.querySelector('#emu-sound').hidden, { timeout: 5000 });
    assert.deepEqual(await small(page), []);
    assert.deepEqual(page.errors, []);
  });
}

test('the shelves, Settings and Tunes: every key a finger\'s size, at three widths', async () => {
  for (const width of [320, 390, 430]) {
    for (const hash of ['games', 'demos', 'tunes']) {
      const page = await phone({ hash, width });
      await page.waitForSelector(`#${hash} .card:not(.skeleton), #${hash} .tune`, { visible: true });
      assert.deepEqual(await small(page), [], `${hash}, ${width} wide`);
      if (hash !== 'games') continue;
      await page.tap('#open-settings');
      assert.deepEqual(await small(page), [], `Settings, ${width} wide`);
      await page.$eval('#settings', (d) => (d.scrollTop = d.scrollHeight));
      await page.tap('#settings .close'); // (still there at the end of the sheet)
      await page.waitForFunction(() => !document.querySelector('#settings').open);
    }
  }
});

test('Tunes: a tune tapped plays, its row and the buttons both in sight; Pause under the thumb', async () => {
  const page = await phone({ hash: 'tunes', fake: [[/C64Music\//, tinySid({ songs: 3 })]] });
  await (await page.waitForSelector('#tunes .tune', { visible: true })).tap();
  await page.waitForFunction(() => !document.querySelector('#btn-pause').disabled && !document.querySelector('.tune.loading'), { timeout: 10000 });
  await sleep(300);
  const [row, buttons] = await page.evaluate(() => ['.tune.current', '#tunes .buttons'].map((s) => document.querySelector(s).getBoundingClientRect().toJSON()));
  assert.ok(row.top >= 0 && row.bottom <= buttons.top + 1, `the row ${row.top}-${row.bottom}, the buttons at ${buttons.top}`);
  assert.ok(buttons.bottom <= 844);
  assert.deepEqual(await small(page), []);
  await page.tap('#btn-pause');
  await page.waitForFunction(() => document.querySelector('#btn-pause').textContent === 'Resume');
  assert.deepEqual(page.errors, []);
});

test('a game in the player: one row of keys, More for the rest; turned round, or away and back, it waits for a tap', { skip: offline, timeout: 90000 }, async () => {
  const page = await phone({ hash: 'games/defender', allow: EMULATOR });
  const c = await c64(page, '#emu-stage');
  await c.until(async () => (await c.peek(0xd01a))[0] & 1, 45000); // (the game runs)
  const shown = () => page.$$eval('.emu-bar .key', (l) => l.filter((e) => e.offsetParent).map((e) => e.id.slice(4)));
  for (const [width, height] of [[320, 568], [390, 844], [740, 360]]) {
    await page.setViewport({ width, height, hasTouch: true, isMobile: true });
    await sleep(200);
    const waits = await page.$eval('#emu-paused', (e) => !e.hidden);
    assert.equal(waits, width > height, 'turned round, it waits for a tap');
    if (waits) await page.tap('#emu-paused');
    assert.deepEqual(await shown(), ['close', 'share', 'more', 'full']);
    assert.ok(await page.$eval('.emu-bar', (e) => e.getBoundingClientRect().height < 60), 'one row');
    assert.deepEqual(await page.$$eval('.emu-bar .key', (l) => l.filter((e) => e.offsetParent && e.scrollWidth > e.clientWidth + 1).map((e) => e.id)), [], 'no word cut');
    await page.tap('#emu-more');
    assert.deepEqual((await shown()).sort(), ['close', 'full', 'more', 'pad', 'port', 'share', 'tools']);
    assert.deepEqual(await small(page), []);
    await page.tap('#emu-tools');
    await sleep(200);
    const [game, tools] = await page.evaluate(() => ['.emu-frame', '#emu .emu-tools'].map((s) => document.querySelector(s).getBoundingClientRect().toJSON()));
    assert.ok(game.width > 200 && game.bottom <= height && tools.height >= 100 && tools.bottom <= height, `${width}x${height}: the game and the Tools both in sight: ${JSON.stringify([game, tools])}`);
    assert.ok(tools.top >= game.bottom || tools.left >= game.right, 'neither over the other');
    await page.tap('#emu-tools');
    await page.tap('#emu-more');
  }
  // the saucer over the title moves, or not
  const moves = async () => { const at = JSON.stringify(await c.peek(0xd000, 17)); await sleep(700); return JSON.stringify(await c.peek(0xd000, 17)) !== at; };
  const away = (on) => page.evaluate((x) => { Object.defineProperty(document, 'hidden', { configurable: true, get: () => x }); document.dispatchEvent(new Event('visibilitychange')); }, on);
  await c.until(moves);
  await away(true);
  await sleep(1200);
  await away(false);
  assert.ok(await page.$eval('#emu-paused', (e) => !e.hidden));
  assert.equal(await moves(), false, 'paused');
  await page.tap('#emu-paused');
  await c.until(moves, 5000);
  assert.ok(await page.$eval('#emu-paused', (e) => e.hidden));
  // stopped in the Tools: it stays so
  await page.evaluate(() => [...document.querySelectorAll('#emu .emu-tools button')].find((b) => /Pause/.test(b.textContent)).click());
  await page.waitForFunction(() => document.querySelector('#emu .emu-tools .stopped'), { timeout: 5000 });
  await away(true);
  await sleep(1200);
  await away(false);
  assert.ok(await page.$eval('#emu-paused', (e) => e.hidden), 'no second pause over the Tools\' own');
  assert.equal(await moves(), false, 'still stopped');
  assert.deepEqual(page.errors, []);
});

test('a demo in fullscreen: SPACE and the way back stay in sight, upright and sideways', { skip: offline, timeout: 90000 }, async () => {
  const page = await phone({ hash: 'demos', fake: fakeArchive({ 'demo.d64': tinyD64(tinyPrg()) }), allow: EMULATOR });
  await (await page.waitForSelector('#demos .card:not(.skeleton)', { visible: true })).tap();
  const c = await c64(page, '#emu-stage');
  await page.waitForSelector('#emu-space', { visible: true });
  await c.until(() => c.frame.evaluate(() => !!window.breadbinPad), 45000);
  await c.frame.evaluate(() => { const key = wasm_key; window.keys = []; wasm_key = (...a) => (window.keys.push(a), key(...a)); }); // eslint-disable-line no-global-assign
  await page.tap('#emu-space');
  await sleep(300);
  assert.deepEqual(await c.frame.evaluate(() => window.keys), [[7, 4, 1], [7, 4, 0]]);
  assert.deepEqual(await small(page), []);
  await page.setViewport({ width: 844, height: 390, hasTouch: true, isMobile: true });
  await sleep(300);
  assert.deepEqual(await small(page), []);
  assert.equal(await page.$eval('#emu-close', (b) => b.checkVisibility({ opacityProperty: true })), true);
  await page.tap('#emu-close');
  await page.waitForFunction(() => document.querySelector('#emu').hidden);
});

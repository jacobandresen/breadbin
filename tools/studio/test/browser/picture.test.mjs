// The C64's picture is whole and nothing lies over it: not the control deck, the sound's hint, a key or a notice,
// at any size of screen, in the player and in the Studio.
import test from 'node:test';
import assert from 'node:assert/strict';
import { openSite, openStudio, online, setup, EMULATOR, run, sleep } from './harness.mjs';

const offline = !(await online()) && 'the Open ROMs (on the internet) are not reachable';
const { server, browser } = await setup();
const PHONES = [[320, 568], [390, 664], [430, 932], [568, 320], [667, 375], [844, 390], [932, 430]];
const TABLETS = [[768, 1024], [820, 1180], [880, 740], [1024, 600], [1024, 768], [1180, 820], [1366, 1024]];

/** What is painted over the picture, or keeps part of it out of sight: [] when all is well. The hint is shown first, or not. */
const over = (page, hint) => page.evaluate((hint) => {
  const root = document.querySelector('#emu:not([hidden])') ?? document.querySelector('.studio');
  root.querySelector('.emu-sound').hidden = !hint;
  // (in full view nothing gives a notice: Share and the Tools are away)
  document.querySelector('#toast').classList.toggle('show', hint && !root.matches('.always-full'));
  document.querySelector('#toast').textContent = 'Link copied';
  const frame = root.querySelector('.emu-frame');
  const f = frame.getBoundingClientRect();
  const bad = [];
  if (f.left < 0 || f.top < 0 || f.right > innerWidth + 1 || f.bottom > innerHeight + 1) bad.push('off the screen');
  if (f.width < 200) bad.push(`only ${Math.round(f.width)} wide`);
  const look = (from) => {
    for (const e of from.querySelectorAll('*')) {
      if (e.shadowRoot) look(e.shadowRoot);
      if (e.contains(frame) || !e.checkVisibility({ visibilityProperty: true, opacityProperty: true })) continue;
      const s = getComputedStyle(e), r = e.getBoundingClientRect();
      const x = Math.min(r.right, f.right) - Math.max(r.left, f.left), y = Math.min(r.bottom, f.bottom) - Math.max(r.top, f.top);
      const seen = s.backgroundImage !== 'none' || s.backgroundColor !== 'rgba(0, 0, 0, 0)' || e instanceof SVGElement || [...e.childNodes].some((n) => n.nodeType === 3 && n.data.trim());
      if (seen && x > 1 && y > 1) bad.push(`${e.id || e.getAttribute('class') || e.tagName}: ${Math.round(x)}x${Math.round(y)}`);
    }
  };
  look(root);
  look({ querySelectorAll: () => [document.querySelector('#toast')] });
  return bad;
}, hint);

/** The same at each of `sizes`, with the hint and a notice, and without. */
async function check(page, sizes, touch, what) {
  const bad = [];
  for (const [width, height] of sizes) {
    await page.setViewport({ width, height, hasTouch: touch, isMobile: touch });
    await sleep(100);
    if (await page.$eval('#emu-paused', (e) => !e.hidden)) await page.tap('#emu-paused'); // (turned round, it waits)
    for (const hint of [false, true]) {
      await sleep(350); // (a notice slides in for 200 ms)
      await over(page, hint);
      await sleep(250);
      bad.push(...(await over(page, hint)).map((b) => `${what} ${width}x${height}${hint ? ', hint' : ''}: ${b}`));
    }
  }
  assert.deepEqual(bad, []);
}

test('a game on a phone or a tablet, upright and sideways', { skip: offline, timeout: 120000 }, async () => {
  const page = await openSite(browser, server.url, { hash: 'games/rally', width: 390, height: 844, touch: true, allow: EMULATOR });
  await page.waitForSelector('#emu blip-deck');
  await check(page, [...PHONES, ...TABLETS], true, 'touch');
  // an iPhone, which has no fullscreen: the player to the edges, clear of the notch
  await page.evaluate(() => document.querySelector('#emu').classList.add('always-full'));
  const cdp = await page.createCDPSession();
  await cdp.send('Emulation.setSafeAreaInsetsOverride', { insets: { left: 47, right: 47, bottom: 21 } });
  await check(page, PHONES.filter(([w, h]) => w > h), true, 'a notch');
  await cdp.send('Emulation.setSafeAreaInsetsOverride', { insets: {} });
  await page.evaluate(() => document.querySelector('#emu').classList.remove('always-full'));
  await page.evaluate(() => document.querySelector('#emu-tools').click());
  await check(page, TABLETS, true, 'the Tools');
  assert.deepEqual(page.errors, []);
});

test('a game at a desk, in a window and in fullscreen', { skip: offline, timeout: 120000 }, async () => {
  const page = await openSite(browser, server.url, { hash: 'games/rally', allow: EMULATOR });
  await page.waitForSelector('#emu .emu-frame');
  await check(page, [[1500, 920], [1024, 700], [800, 900]], false, 'a window');
  await page.click('#emu-full');
  await page.waitForFunction(() => document.fullscreenElement);
  // the bar at the start, away, and back with the mouse at the top
  for (const [y, wait, there] of [[500, 300, true], [500, 4500, false], [0, 300, true]]) {
    await page.mouse.move(700, y);
    await sleep(wait);
    assert.equal(await page.$eval('.emu-bar', (e) => e.checkVisibility({ opacityProperty: true }) && e.getBoundingClientRect().height > 20), there, `the bar, the mouse at ${y}`);
    assert.deepEqual(await over(page, false), [], `fullscreen, the mouse at ${y}`);
  }
  assert.deepEqual(page.errors, []);
});

test('the Studio\'s C64, at a desk, on a tablet and on a phone', { skip: offline, timeout: 180000 }, async () => {
  for (const [touch, sizes] of [[false, [[1500, 920], [1100, 700]]], [true, [[1180, 820], [1024, 768]]], [true, [...PHONES, [768, 1024]]]]) {
    const [width, height] = sizes[0];
    const page = await openStudio(browser, server.url, { width, height, touch });
    if (await page.$('.studio[data-phone]')) await page.tap('.studio-fkey[data-key=run]');
    else await run(page);
    await page.waitForFunction(() => window.breadbinStudio.session?.started, { timeout: 60000 });
    await check(page, sizes, touch, touch ? 'the Studio, touch' : 'the Studio');
    assert.deepEqual(page.errors, []);
  }
});

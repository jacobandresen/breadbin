// The Tunes tab playing: every tune's download (HVSC, on the internet) is
// answered with breadbin's own tiny three-song PSID (fixtures.mjs), so the SID
// player runs for real, offline, with nothing of anyone else's.
import test from 'node:test';
import assert from 'node:assert/strict';
import { openSite, sleep, setup } from './harness.mjs';
import { tinySid } from './fixtures.mjs';

const { server, browser } = await setup();

const fake = [[/C64Music\//, tinySid({ songs: 3 })]];
const open = async () => {
  const page = await openSite(browser, server.url, { hash: 'tunes', fake });
  await page.evaluate(() => (navigator.clipboard.writeText = async (t) => (window.__copied = t)));
  await page.waitForSelector('#tunes .tune', { visible: true, timeout: 10000 });
  return page;
};
const buttons = (page) => page.evaluate(() => Object.fromEntries(['btn-pause', 'btn-stop', 'btn-share', 'btn-skip', 'btn-radio'].map((id) => {
  const b = document.getElementById(id);
  return [id, { text: b.textContent.trim(), disabled: b.disabled, pressed: b.getAttribute('aria-pressed') }];
})));

test('before a tune: the card asks for one; Pause, Stop and Share wait', async () => {
  const page = await open();
  assert.match(await page.$eval('#now-playing', (e) => e.textContent), /Pick a tune/);
  const b = await buttons(page);
  assert.ok(b['btn-pause'].disabled && b['btn-stop'].disabled && b['btn-share'].disabled, JSON.stringify(b));
  assert.ok(await page.$eval('#subtune', (e) => e.hidden), 'no songs to step through yet');
});

test('a tune clicked plays: its row is the current one, the card shows it, Pause and Resume, Stop ends it', async () => {
  const page = await open();
  const first = await page.$('#tunes .tune');
  const name = await first.evaluate((r) => r.querySelector('.tune-name').textContent);
  await first.click();
  await page.waitForFunction(() => !document.querySelector('#btn-pause').disabled, { timeout: 10000 });
  assert.ok(await first.evaluate((r) => r.classList.contains('current')), 'the row is marked');
  assert.ok((await page.$eval('#now-playing', (e) => e.textContent)).includes(name), `the card says ${name}`);
  await page.click('#btn-pause');
  await page.waitForFunction(() => document.querySelector('#btn-pause').textContent.trim() === 'Resume');
  await page.click('#btn-pause');
  await page.waitForFunction(() => document.querySelector('#btn-pause').textContent.trim() === 'Pause');
  await page.click('#btn-stop');
  await page.waitForFunction(() => document.querySelector('#btn-stop').disabled && /Pick a tune/.test(document.querySelector('#now-playing').textContent));
  assert.equal(await page.$('#tunes .tune.current'), null, 'no row is current');
  assert.deepEqual(page.errors, []);
});

test('a tune with three songs: the song stepper goes 1, 2, 3 and round again, both ways', async () => {
  const page = await open();
  await page.click('#tunes .tune');
  await page.waitForFunction(() => !document.querySelector('#subtune').hidden, { timeout: 10000 });
  const label = () => page.$eval('#sub-label', (e) => e.textContent);
  assert.match(await label(), /Song 1 of 3/);
  for (const want of [2, 3, 1]) {
    await page.click('#sub-next');
    await page.waitForFunction((w) => document.querySelector('#sub-label').textContent.includes(`Song ${w} of 3`), {}, want);
  }
  await page.click('#sub-prev');
  await page.waitForFunction(() => document.querySelector('#sub-label').textContent.includes('Song 3 of 3'));
});

test('Skip plays the next row; a filter limits Skip to what shows; Radio says it is on and picks one itself', async () => {
  const page = await open();
  const rows = await page.$$('#tunes .tune');
  await rows[0].click();
  await page.waitForFunction(() => !document.querySelector('#btn-pause').disabled, { timeout: 10000 });
  await page.click('#btn-skip');
  await page.waitForFunction((r) => r.classList.contains('current'), {}, rows[1]);
  // filtered: Skip only lands on rows that show
  await page.type('.tune-search', 'hubbard');
  await page.waitForFunction(() => [...document.querySelectorAll('#tunes .tune')].some((r) => r.hidden));
  for (let i = 0; i < 3; i++) {
    await page.click('#btn-skip');
    await sleep(300);
    const cur = await page.$eval('#tunes .tune.current', (r) => ({ hidden: r.hidden, text: r.textContent }));
    assert.ok(!cur.hidden && /hubbard/i.test(cur.text), `skip stays in the filter: ${cur.text}`);
  }
  await page.click('.tune-search', { count: 3 });
  await page.keyboard.press('Backspace');
  await page.click('#btn-stop');
  await page.click('#btn-radio');
  assert.equal((await buttons(page))['btn-radio'].pressed, 'true');
  await page.waitForFunction(() => document.querySelector('#toast').textContent.includes('Radio on'));
  await page.waitForSelector('#tunes .tune.current', { timeout: 10000 });
  await page.click('#btn-radio');
  assert.equal((await buttons(page))['btn-radio'].pressed, 'false');
});

test('Share gives a link to the tune; the link plays it (after a tap where the browser holds the sound back)', async () => {
  const page = await open();
  const row = (await page.$$('#tunes .tune'))[2];
  const name = await row.evaluate((r) => r.querySelector('.tune-name').textContent);
  await row.click();
  // (playing, not just picked: the card above renders then, moving the buttons)
  await page.waitForFunction(() => !document.querySelector('#btn-pause').disabled && !document.querySelector('#tunes .tune.loading'), { timeout: 10000 });
  await page.click('#btn-share');
  await page.waitForFunction(() => window.__copied || document.querySelector('dialog[open]'), { timeout: 5000 });
  const link = await page.evaluate(() => window.__copied || document.querySelector('dialog[open] input')?.value || '');
  assert.match(link, /#tunes\/[^/]+/, `a link to the tune: ${link}`);
  const friend = await openSite(browser, server.url, { hash: link.split('#')[1], fake });
  await friend.waitForFunction((n) => document.querySelector('#tunes .tune.current .tune-name')?.textContent === n, { timeout: 10000 }, name);
});

test('the visualiser: every kind in the list can be picked, and the pick is kept after a reload', async () => {
  const page = await open();
  const kinds = await page.$$eval('#viz-kind option', (l) => l.map((o) => o.value));
  assert.ok(kinds.length >= 2, `kinds: ${kinds}`);
  for (const k of kinds) {
    await page.select('#viz-kind', k);
    await sleep(150);
  }
  const last = kinds.at(-1);
  await page.reload();
  await page.waitForSelector('#tunes .tune', { visible: true });
  assert.equal(await page.$eval('#viz-kind', (s) => s.value), last);
  assert.deepEqual(page.errors, []);
});

test('a tune that can\'t be fetched (offline): it says so, nothing is left half-playing', async () => {
  const page = await openSite(browser, server.url, { hash: 'tunes' }); // (no fake: HVSC is cut off)
  await page.waitForSelector('#tunes .tune', { visible: true });
  await page.click('#tunes .tune');
  await page.waitForFunction(() => document.querySelector('#toast').textContent.trim().length > 0, { timeout: 15000 });
  await sleep(500);
  assert.ok(await page.$eval('#btn-pause', (b) => b.disabled), 'nothing playing');
  assert.equal(await page.$('#tunes .tune.loading'), null, 'no row left loading');
  assert.deepEqual(page.errors, []);
});

test('✦ Demo: the visualiser takes the screen, Radio starts, the demo draws and captions its scene; Esc gives the page back', async () => {
  const page = await open();
  await page.click('#btn-demo');
  await page.waitForFunction(() => !document.querySelector('#btn-pause').disabled, { timeout: 10000 });
  const s = await page.evaluate(() => {
    const r = document.querySelector('#viz').getBoundingClientRect();
    return { w: r.width, h: r.height, vw: innerWidth, vh: innerHeight, radio: document.querySelector('#btn-radio').getAttribute('aria-pressed'), demo: document.querySelector('#btn-demo').getAttribute('aria-pressed') };
  });
  assert.ok(s.w === s.vw && s.h === s.vh, `the visualiser fills the window: ${JSON.stringify(s)}`);
  assert.equal(s.radio, 'true');
  assert.equal(s.demo, 'true');
  await page.waitForFunction(() => /\S · \S/.test(document.querySelector('#demo-hud .demo-scene').textContent), { timeout: 5000 });
  // the demo draws: many colours on the screen
  await sleep(1500);
  const colours = await page.evaluate(() => {
    const c = document.querySelector('#viz');
    const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
    const seen = new Set();
    for (let i = 0; i < d.length; i += 4 * 97) seen.add((d[i] << 16) | (d[i + 1] << 8) | d[i + 2]);
    return seen.size;
  });
  assert.ok(colours >= 4, `colours on screen: ${colours}`);
  await page.screenshot({ path: process.env.DEMO_SHOT || '/dev/null' }).catch(() => {});
  // S cuts to another scene, captioned
  const before = await page.$eval('#demo-hud .demo-scene', (e) => e.textContent);
  await page.keyboard.press('s');
  await page.waitForFunction((b) => document.querySelector('#demo-hud .demo-scene').textContent !== b, { timeout: 3000 }, before);
  await page.keyboard.press('Escape');
  await page.waitForFunction(() => !document.querySelector('#viz-stage').classList.contains('demo'));
  assert.deepEqual(page.errors, []);
});

test('a #tunes/demo link opens straight into Demo mode, on Radio', async () => {
  const page = await openSite(browser, server.url, { hash: 'tunes/demo', fake });
  await page.waitForFunction(() => document.querySelector('#viz-stage').classList.contains('demo') && document.querySelector('#tunes .tune.current'), { timeout: 10000 });
  assert.equal(await page.$eval('#btn-radio', (b) => b.getAttribute('aria-pressed')), 'true');
  assert.deepEqual(page.errors, []);
});

test('Demo mode on a touch screen: a tap brings the caption with ⏭ and ✕; ✕ leaves', async () => {
  const page = await openSite(browser, server.url, { hash: 'tunes', fake, width: 390, height: 844, touch: true });
  await page.waitForSelector('#tunes .tune', { visible: true });
  await page.tap('#btn-demo');
  await page.waitForFunction(() => document.querySelector('#tunes .tune.current'), { timeout: 10000 });
  await page.tap('#viz');
  await page.waitForSelector('#demo-exit', { visible: true });
  await page.tap('#demo-exit');
  await page.waitForFunction(() => !document.querySelector('#viz-stage').classList.contains('demo'));
  assert.deepEqual(page.errors, []);
});

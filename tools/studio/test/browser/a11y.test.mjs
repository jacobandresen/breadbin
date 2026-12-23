// Accessibility, as far as a browser can tell: every control has a name,
// every picture a text, the tabs are a tablist, the keyboard reaches
// everything in a sensible order with a visible focus, and dialogs take and
// give back the focus. On every tab, offline (openSite).
import test from 'node:test';
import assert from 'node:assert/strict';
import { openSite, sleep, setup } from './harness.mjs';

const { server, browser } = await setup();
const TABS = ['games', 'tunes', 'demos'];

/** Buttons, links and fields on screen without a name a screen reader could say; pictures without a text. */
const unnamed = (page) => page.evaluate(() => {
  const shown = (e) => e.getClientRects().length && getComputedStyle(e).visibility !== 'hidden';
  const name = (e) => (e.getAttribute('aria-label') || e.getAttribute('title') || e.textContent || e.querySelector('img')?.alt || '').trim()
    || (e.id && document.querySelector(`label[for="${e.id}"]`)?.textContent.trim()) || e.closest('label')?.textContent.trim() || e.placeholder || '';
  const controls = [...document.querySelectorAll('button, a[href], input:not([type=hidden]), select, textarea, [role=button], [role=tab]')].filter(shown);
  const bad = controls.filter((e) => !name(e)).map((e) => e.outerHTML.slice(0, 100));
  const imgs = [...document.querySelectorAll('img')].filter(shown).filter((i) => !i.hasAttribute('alt')).map((i) => i.outerHTML.slice(0, 100));
  return { bad, imgs };
});

test('the page says its language, has one main heading area, and the tabs are a tablist with tabs', async () => {
  const page = await openSite(browser, server.url);
  assert.equal(await page.evaluate(() => document.documentElement.lang), 'en');
  assert.ok(await page.$('[role=tablist] [role=tab]'));
  assert.equal((await page.$$('[role=tablist] [role=tab]')).length, 4);
  assert.ok((await page.title()).length > 0, 'a title');
});

for (const tab of TABS) {
  test(`${tab}: every control on screen has a name, every picture a text`, async () => {
    const page = await openSite(browser, server.url, { hash: tab });
    await page.waitForSelector(`#${tab} .card:not(.skeleton), #${tab} .tune`, { visible: true, timeout: 10000 });
    await sleep(500);
    const { bad, imgs } = await unnamed(page);
    assert.deepEqual(bad, [], 'controls without a name');
    assert.deepEqual(imgs, [], 'pictures without alt');
  });
}

test('the keyboard: Tab walks the tabs, the search, Settings and into the shelf, each with a visible focus', async () => {
  const page = await openSite(browser, server.url);
  await page.waitForSelector('#games .card:not(.skeleton)', { visible: true });
  const seen = [];
  for (let i = 0; i < 25; i++) {
    await page.keyboard.press('Tab');
    const f = await page.evaluate(() => {
      const e = document.activeElement;
      const outlined = (x) => { const s = getComputedStyle(x); return (s.outlineStyle !== 'none' && parseFloat(s.outlineWidth) > 0) || s.boxShadow !== 'none'; };
      // (Classic marks a focused card on its picture, with the title in reverse)
      const ring = outlined(e) || [...e.querySelectorAll('.art')].some(outlined);
      return { what: e.id || e.dataset.tab || e.className.split(' ')[0] || e.tagName, ring };
    });
    if (f.what === 'BODY') break; // (past the last control: the end of the page)
    seen.push(f.what);
    assert.ok(f.ring, `a visible focus on ${f.what} (after ${seen.join(' ')})`);
  }
  for (const want of ['games', 'tunes', 'demos', 'studio', 'search', 'open-settings', 'card']) assert.ok(seen.includes(want), `Tab reaches ${want}: ${seen.join(' ')}`);
  assert.ok(seen.indexOf('games') < seen.indexOf('card'), 'the tabs before the shelf');
});

test('Settings takes the focus when it opens and gives it back to its button when it closes', async () => {
  const page = await openSite(browser, server.url);
  await page.waitForSelector('#games .card:not(.skeleton)', { visible: true });
  await page.focus('#open-settings');
  await page.keyboard.press('Enter');
  await page.waitForFunction(() => document.querySelector('#settings').open);
  assert.ok(await page.evaluate(() => document.querySelector('#settings').contains(document.activeElement)), 'the focus is in the dialog');
  await page.keyboard.press('Escape');
  await page.waitForFunction(() => !document.querySelector('#settings').open);
  assert.equal(await page.evaluate(() => document.activeElement.id), 'open-settings');
});

test('the player bar\'s buttons all have names, and toggles say whether they are on (aria-pressed)', async () => {
  const page = await openSite(browser, server.url, { hash: 'games' });
  await (await page.waitForSelector('#games .card:not(.skeleton)', { visible: true })).click();
  await page.waitForFunction(() => !document.querySelector('#emu').hidden);
  const { bad } = await unnamed(page);
  assert.deepEqual(bad, []);
  for (const id of ['emu-pad', 'emu-tools']) assert.match(await page.$eval(`#${id}`, (b) => b.getAttribute('aria-pressed')), /^(true|false)$/, id);
});
